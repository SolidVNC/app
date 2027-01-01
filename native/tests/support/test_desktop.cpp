// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#include "test_desktop.h"

#include <algorithm>
#include <cstdio>
#include <utility>

namespace solidvnc::test {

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
    while (auto stream = listener_.accept()) {
        {
            const std::scoped_lock lock(mutex_);
            session_ = std::make_unique<rfb::ServerSession>(std::move(stream), screen_, credentials_, events);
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
    constexpr int kSide = 24;
    const Size size = picture_.size();
    const Rect mark = Rect{position.x - kSide / 2, position.y - kSide / 2, kSide, kSide}.intersect({0, 0, size.width, size.height});
    picture_.fill(mark, (buttons & kLeftButton) != 0 ? 0xFF7A59 : 0x2459E0);
    screen_.update(picture_, {&mark, 1});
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
