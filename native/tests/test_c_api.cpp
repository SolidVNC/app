// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
//
// The C interface with a server of the core, as the two apps use it.
#include <doctest/doctest.h>

#include <condition_variable>
#include <cstdlib>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "solidvnc/video/video_codec.h"
#include "solidvnc_mobile.h"
#include "temporary_directory.h"
#include "test_desktop.h"

using namespace solidvnc;

namespace {

/** Make a picture with one color. */
Framebuffer plainPicture() {
    Framebuffer picture;
    picture.resize({640, 480});
    picture.fill({0, 0, 640, 480}, 0x336699);
    return picture;
}

/** The part of an app that waits for the events. */
class App {
public:
    explicit App(const std::string& directory) {
        char* error = nullptr;
        app_ = sv_app_open(directory.c_str(), &error);
        REQUIRE(app_ != nullptr);
    }
    ~App() {
        close();
        sv_app_close(app_);
    }

    /** Connect. @param target  The computer. */
    void open(const std::string& target) {
        char* error = nullptr;
        const sv_callbacks callbacks{this, [](void* self) { static_cast<App*>(self)->wake(); }, [](void*) {}};
        viewer = sv_viewer_open(app_, target.c_str(), 400, 800, callbacks, &error);
        REQUIRE(viewer != nullptr);
        sv_viewer_set_view(viewer, 640, 960, 0, 1);
    }

    /** End the connection. */
    void close() {
        sv_viewer_close(viewer);
        viewer = nullptr;
    }

    /** Wait for an event, and ignore all events before it. @param kind  The type. */
    sv_event waitFor(sv_event_kind kind) {
        while (true) {
            sv_event event;
            while (sv_viewer_next_event(viewer, &event)) {
                if (event.kind == kind) return event;
                INFO("The connection ended: " << event.text);
                REQUIRE(event.kind != SV_EVENT_ENDED);
            }
            std::unique_lock lock(mutex_);
            REQUIRE(changed_.wait_for(lock, std::chrono::seconds(10), [this] { return awake_; }));
            awake_ = false;
        }
    }

    /** Accept the server, and sign in with the correct password. */
    void signIn() {
        waitFor(SV_EVENT_TRUST);
        sv_viewer_answer_trust(viewer, true);
        CHECK(waitFor(SV_EVENT_CREDENTIALS).value == 1);
        sv_viewer_sign_in(viewer, "sydney", test::kPassword);
    }

    sv_app* files() { return app_; }

    sv_viewer* viewer = nullptr;

private:
    void wake() {
        const std::scoped_lock lock(mutex_);
        awake_ = true;
        changed_.notify_all();
    }

    sv_app* app_;
    std::mutex mutex_;
    std::condition_variable changed_;
    bool awake_ = false;
};

/** The data that draw() receives. */
struct Drawing {
    int width = 0;
    std::uint32_t pixel = 0;
    std::uint32_t corner = 0;  ///< In the area of TestDesktop::playVideo().
    std::size_t changes = 0;
};

/** Refer to sv_draw. */
void draw(void* context, const std::uint32_t* pixels, int width, int, const sv_rect*, std::size_t count) {
    *static_cast<Drawing*>(context) = {width, pixels[100 * width + 100], pixels[400 * width + 500], count};
}

}  // namespace

TEST_CASE("An app connects, shows the picture, and sends its input") {
    const test::TemporaryDirectory directory;
    test::TestDesktop desktop(plainPicture());
    App app(directory.path());
    const std::string address = desktop.address();
    const sv_computer saved{"Office", address.c_str(), "", SV_DEFAULT_OPTIONS};
    REQUIRE(sv_app_put(app.files(), &saved, "") == nullptr);
    app.open("Office");

    CHECK(app.waitFor(SV_EVENT_TRUST).value == 0);
    CHECK(sv_viewer_security(app.viewer).catchphrase == desktop.catchphrase());
    CHECK(sv_viewer_security(app.viewer).bits >= 128);
    sv_viewer_answer_trust(app.viewer, true);
    app.waitFor(SV_EVENT_CREDENTIALS);
    sv_viewer_sign_in(app.viewer, "sydney", test::kPassword);
    app.waitFor(SV_EVENT_CONNECTED);
    CHECK(desktop.waitFor("user sydney"));

    Drawing drawing;
    while (drawing.width == 0) {
        sv_event event;
        while (sv_viewer_next_event(app.viewer, &event)) {}
        sv_viewer_draw(app.viewer, false, draw, &drawing);
    }
    CHECK(drawing.width == 640);
    sv_viewer_draw(app.viewer, true, draw, &drawing);
    CHECK(drawing.pixel == 0x336699);
    CHECK(drawing.changes == 1);

    // The picture is in the middle of the view, 240 pixels from the top.
    CHECK(sv_viewer_layout(app.viewer).y == doctest::Approx(240));
    CHECK(sv_viewer_touch(app.viewer, SV_TOUCH_DOWN, 1, 200, 340, 0) == 450);
    CHECK(sv_viewer_touch(app.viewer, SV_TOUCH_UP, 1, 200, 340, 60) == -1);
    CHECK(desktop.waitFor("pointer 200 100 1"));
    sv_viewer_type(app.viewer, "a");
    CHECK(desktop.waitFor("key 61 up"));
    CHECK(sv_viewer_key(app.viewer, 1, "esc", true));
    sv_viewer_release_keys(app.viewer);
    CHECK(desktop.waitFor("key ff1b up"));
    sv_viewer_send_clipboard(app.viewer, "hello");
    CHECK(desktop.waitFor("clipboard hello"));
    desktop.sendClipboard("answer");
    CHECK(std::string(app.waitFor(SV_EVENT_CLIPBOARD).text) == "answer");

    // The list of computers now has a small picture.
    app.close();
    CHECK(desktop.waitFor("disconnected"));
    std::vector<std::uint32_t> pixels(SV_PICTURE_WIDTH * SV_PICTURE_HEIGHT);
    REQUIRE(sv_app_picture(app.files(), desktop.address().c_str(), pixels.data()));
    CHECK(pixels[SV_PICTURE_WIDTH * 90 + 50] == 0xFF336699);

    // The second connection does not ask about the server again.
    app.open("Office");
    while (true) {
        sv_event event;
        if (!sv_viewer_next_event(app.viewer, &event)) continue;
        CHECK(event.kind != SV_EVENT_TRUST);
        if (event.kind == SV_EVENT_CREDENTIALS) break;
    }
}

TEST_CASE("A wrong password gives the reason of the server") {
    const test::TemporaryDirectory directory;
    test::TestDesktop desktop(plainPicture());
    App app(directory.path());
    app.open(desktop.address());
    app.waitFor(SV_EVENT_TRUST);
    sv_viewer_answer_trust(app.viewer, true);
    app.waitFor(SV_EVENT_CREDENTIALS);
    SUBCASE("The password is wrong") {
        sv_viewer_sign_in(app.viewer, "sydney", "wrong");
        CHECK(std::string(app.waitFor(SV_EVENT_ENDED).text).find("password is not correct") != std::string::npos);
    }
    SUBCASE("The user stops") {
        sv_viewer_sign_in(app.viewer, "", nullptr);
        CHECK(std::string(app.waitFor(SV_EVENT_ENDED).text).empty());
    }
}

TEST_CASE("The user can refuse a server") {
    const test::TemporaryDirectory directory;
    test::TestDesktop desktop(plainPicture());
    App app(directory.path());
    app.open(desktop.address());
    app.waitFor(SV_EVENT_TRUST);
    sv_viewer_answer_trust(app.viewer, false);
    app.waitFor(SV_EVENT_ENDED);
}

TEST_CASE("The server can ask for a code") {
    const test::TemporaryDirectory directory;
    test::TestDesktop desktop(plainPicture(), 0, true);
    App app(directory.path());
    app.open(desktop.address());
    app.signIn();
    const sv_event event = app.waitFor(SV_EVENT_QUESTIONS);
    REQUIRE(event.question_count == 1);
    CHECK(std::string(event.text) == "Two-factor sign-in");
    CHECK(std::string(event.questions[0]) == "Code from your telephone");
    CHECK(event.secret[0]);
    const char* answers[] = {"123456"};
    sv_viewer_answer_questions(app.viewer, answers, 1);
    app.waitFor(SV_EVENT_CONNECTED);
}

TEST_CASE("The view-only setting sends no input") {
    const test::TemporaryDirectory directory;
    test::TestDesktop desktop(plainPicture());
    App app(directory.path());
    const std::string address = desktop.address();
    const sv_computer saved{"Office", address.c_str(), "", SV_DEFAULT_OPTIONS | SV_VIEW_ONLY};
    REQUIRE(sv_app_put(app.files(), &saved, "") == nullptr);
    app.open("Office");
    app.signIn();
    app.waitFor(SV_EVENT_CONNECTED);
    CHECK(sv_viewer_option(app.viewer, SV_VIEW_ONLY));
    sv_viewer_type(app.viewer, "a");
    std::this_thread::sleep_for(std::chrono::milliseconds(300));  // A different thread sends the keys.
    sv_viewer_set_view_only(app.viewer, false);
    sv_viewer_type(app.viewer, "b");
    CHECK(desktop.waitFor("key 62 up"));
    for (const std::string& line : desktop.log()) CHECK(line != "key 61 down");
}

TEST_CASE("A change in the app keeps the settings of the desktop client") {
    const test::TemporaryDirectory directory;
    App app(directory.path());
    const sv_computer computer{"Office", "office-pc", "Work", SV_DEFAULT_OPTIONS};
    REQUIRE(sv_app_put(app.files(), &computer, "") == nullptr);
    REQUIRE(sv_app_find(app.files(), "off") == 1);
    const sv_computer found = sv_app_computer(app.files(), 0);
    CHECK(std::string(found.name) == "Office");
    CHECK(std::string(found.group) == "Work");
    CHECK(found.options == SV_DEFAULT_OPTIONS);
    char* error = sv_app_put(app.files(), &computer, "");
    REQUIRE(error != nullptr);
    CHECK(std::string(error).find("already") != std::string::npos);
    sv_free(error);
    CHECK(std::string(sv_app_target(app.files(), " OFF")) == "Office");
    CHECK(std::string(sv_app_target(app.files(), "10.0.0.5")) == "10.0.0.5");
    CHECK(sv_app_remove(app.files(), "Office") == nullptr);
    CHECK(sv_app_find(app.files(), "") == 0);
}

// Set SOLIDVNC_NEEDS_VIDEO on a computer that must have the functions.
TEST_CASE("Moving pictures come as video, and the user can switch it off") {
    const video::VideoCodec* const system = video::systemCodec();
    if (system == nullptr || !system->canDecode() || !system->makeEncoder({{320, 240}, 30, 200'000})) {
        MESSAGE("This computer has no H.264 functions, thus there is no video to test.");
        const char* const needed = std::getenv("SOLIDVNC_NEEDS_VIDEO");
        CHECK((needed == nullptr || *needed == '\0'));
        return;
    }
    for (const bool permitted : {true, false}) {
        CAPTURE(permitted);
        const test::TemporaryDirectory directory;
        test::TestDesktop desktop(plainPicture());
        App app(directory.path());
        const std::string address = desktop.address();
        const std::uint32_t options = permitted ? SV_DEFAULT_OPTIONS : SV_DEFAULT_OPTIONS & ~SV_VIDEO;
        const sv_computer saved{"Office", address.c_str(), "", options};
        REQUIRE(sv_app_put(app.files(), &saved, "") == nullptr);
        app.open("Office");
        app.signIn();
        app.waitFor(SV_EVENT_CONNECTED);
        // If the app cannot decode a frame, it tells the server to send no more.
        const int frames = desktop.playVideo(60);
        CHECK(frames >= (permitted ? 10 : 0));
        CHECK((frames > 0) == permitted);
        // After the video, the picture is exact again.
        Drawing drawing;
        for (int i = 0; i < 200 && drawing.corner != 0x336699; ++i) {
            sv_viewer_draw(app.viewer, true, draw, &drawing);
            std::this_thread::sleep_for(std::chrono::milliseconds(20));
        }
        CHECK(drawing.corner == 0x336699);
    }
}

TEST_CASE("Wrong texts give an error for a person") {
    CHECK(sv_check_address("office-pc:1") == nullptr);
    CHECK(sv_check_address("rdp://office-pc") == nullptr);
    char* error = sv_check_address("office-pc:99999");
    REQUIRE(error != nullptr);
    sv_free(error);
    error = sv_check_address("123-456-789");  // The apps have no gateway.
    REQUIRE(error != nullptr);
    sv_free(error);
    char* address = sv_parse_link("vnc://office-pc:5901", &error);
    REQUIRE(address != nullptr);
    CHECK(std::string(address) == "office-pc::5901");
    sv_free(address);
    CHECK(sv_parse_link("http://office-pc", &error) == nullptr);
    REQUIRE(error != nullptr);
    sv_free(error);
    CHECK(std::string(sv_notices()).find("Mbed TLS") != std::string::npos);
}
