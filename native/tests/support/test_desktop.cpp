// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#include "test_desktop.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <utility>

namespace solidvnc::test {
namespace {

/** Encodes as the system does, and counts the frames. */
class CountingEncoder final : public video::VideoEncoder {
public:
    /**
     * Use an encoder.
     * @param encoder  The encoder.
     * @param frames   Receives the number of frames.
     */
    CountingEncoder(std::unique_ptr<video::VideoEncoder> encoder, std::atomic<int>& frames)
        : encoder_(std::move(encoder)), frames_(frames) {}

    bool encode(const Pixel* pixels, std::ptrdiff_t stride, bool keyFrame, std::vector<std::uint8_t>& out) override {
        ++frames_;
        return encoder_->encode(pixels, stride, keyFrame, out);
    }

    void setBitRate(int bitRate) override { encoder_->setBitRate(bitRate); }

private:
    std::unique_ptr<video::VideoEncoder> encoder_;
    std::atomic<int>& frames_;
};

/** Get a picture with many colors, as a photo has. @param size  The size. */
Framebuffer colorfulPicture(Size size) {
    Framebuffer picture;
    picture.resize(size);
    const auto wave = [](double value) { return static_cast<Pixel>(128 + 100 * std::sin(value)); };
    for (int y = 0; y < size.height; ++y) {
        for (int x = 0; x < size.width; ++x) {
            picture.row(y)[x] = wave(x / 23.0 + y / 41.0) << 16 | wave(x / 37.0 - y / 19.0) << 8 | wave((x + y) / 29.0);
        }
    }
    return picture;
}

}  // namespace

std::unique_ptr<video::VideoEncoder> CountingCodec::makeEncoder(const video::VideoFormat& format) const {
    auto encoder = system_ == nullptr ? nullptr : system_->makeEncoder(format);
    return encoder ? std::make_unique<CountingEncoder>(std::move(encoder), frames) : nullptr;
}

std::unique_ptr<video::VideoDecoder> CountingCodec::makeDecoder(Size size) const {
    return system_ == nullptr ? nullptr : system_->makeDecoder(size);
}

bool CountingCodec::canDecode() const { return system_ != nullptr && system_->canDecode(); }

TestDesktop::TestDesktop(Framebuffer picture, std::uint16_t port, bool askCode, Log log)
    : picture_(std::move(picture)), askCode_(askCode), output_(std::move(log)), screen_(picture_.size(), "Test computer"),
      credentials_(tls::Credentials::generate("test")), listener_({"127.0.0.1", port}) {
    const Rect all[] = {{0, 0, picture_.size().width, picture_.size().height}};
    screen_.update(picture_, all);
    thread_ = std::thread([this] { serve(); });
}

TestDesktop::~TestDesktop() {
    listener_.stop();
    {
        const std::scoped_lock lock(mutex_);
        if (session_) session_->stop();
    }
    thread_.join();
}

void TestDesktop::serve() {
    rfb::ServerListener& events = *this;
    rfb::ServerOptions options;
    options.video = &codec_;
    while (auto stream = listener_.accept()) {
        {
            const std::scoped_lock lock(mutex_);
            session_ = std::make_unique<rfb::ServerSession>(std::move(stream), screen_, credentials_, events, options);
        }
        session_->run();
        add("disconnected");
    }
}

rfb::Decision TestDesktop::onSignIn(const rfb::SignInAttempt& attempt) {
    add("user " + attempt.userName());
    if (!attempt.matches(kPassword)) return rfb::Decision::refuse("The password is not correct.");
    if (!askCode_) return rfb::Decision::accept();
    const auto answers = attempt.ask({"Two-factor sign-in", {{"Code from your telephone", true}}});
    return answers && answers->front() == "123456" ? rfb::Decision::accept()
                                                   : rfb::Decision::refuse("The code is not correct.");
}

void TestDesktop::onKey(std::uint32_t keysym, bool down) {
    char line[32];
    std::snprintf(line, sizeof line, "key %x %s", static_cast<unsigned>(keysym), down ? "down" : "up");
    add(line);
}

void TestDesktop::onPointer(Point position, std::uint8_t buttons) {
    if (buttons == std::exchange(buttons_, buttons)) return;  // Only the buttons are important for the tests.
    add("pointer " + std::to_string(position.x) + " " + std::to_string(position.y) + " " + std::to_string(buttons));
    if (buttons == 0) return;
    const std::scoped_lock lock(drawing_);
    constexpr int kSide = 24;
    const Size size = picture_.size();
    const Rect mark = Rect{position.x - kSide / 2, position.y - kSide / 2, kSide, kSide}.intersect({0, 0, size.width, size.height});
    picture_.fill(mark, (buttons & kLeftButton) != 0 ? 0xFF7A59 : 0x2459E0);
    screen_.update(picture_, {&mark, 1});
}

int TestDesktop::playVideo(int count) {
    const Size size = picture_.size();
    const Rect area{size.width / 2, size.height / 2, size.width / 2, size.height / 2};
    const Framebuffer video = colorfulPicture({area.width + 2 * count, area.height});
    codec_.frames = 0;
    for (int i = 0; i <= count; ++i) {
        {
            const std::scoped_lock lock(drawing_);
            Framebuffer frame = picture_;
            for (int y = 0; i < count && y < area.height; ++y) {
                std::copy_n(video.row(y) + 2 * i, area.width, frame.row(area.y + y) + area.x);
            }
            screen_.update(frame, {&area, 1});
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(33));
    }
    const int frames = codec_.frames;
    add("video " + std::to_string(frames));
    return frames;
}

void TestDesktop::add(const std::string& line) {
    const std::scoped_lock lock(mutex_);
    log_.push_back(line);
    if (output_) output_(line);
    changed_.notify_all();
}

bool TestDesktop::waitFor(const std::string& line) {
    std::unique_lock lock(mutex_);
    return changed_.wait_for(lock, std::chrono::seconds(10), [&] { return std::ranges::find(log_, line) != log_.end(); });
}

std::vector<std::string> TestDesktop::log() const {
    const std::scoped_lock lock(mutex_);
    return log_;
}

void TestDesktop::sendClipboard(const std::string& text) {
    const std::scoped_lock lock(mutex_);
    session_->sendClipboard(text);
}

}  // namespace solidvnc::test
