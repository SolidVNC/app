// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
//
// The C interface. Each function calls one function of the C++ classes. No
// exception goes to the caller. include/solidvnc_mobile.h has the descriptions.
#include "solidvnc_mobile.h"

#include <cstdlib>
#include <cstring>
#include <deque>
#include <exception>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "app_data.h"
#include "notices.h"
#include "viewer.h"
#include "viewer/server_address.h"
#include "viewer/server_link.h"

using namespace solidvnc;
using mobile::AppData;
using mobile::Viewer;

struct sv_app {
    AppData data;
    std::vector<viewer::SavedConnection> found;  ///< The result of sv_app_find().
    std::vector<std::string> recent;
    std::string target;
};

struct sv_viewer {
    Viewer viewer;
    std::deque<viewer::Event> events{};  ///< The events that the app did not get yet.

    // The data of the last event.
    std::string text{};
    std::vector<std::string> questions{};
    std::vector<const char*> questionTexts{};
    std::unique_ptr<bool[]> secret{};
};

namespace {

/** One setting of a computer in the C interface. */
struct OptionBit {
    std::uint32_t bit;
    bool viewer::ViewerOptions::* member;
};

constexpr OptionBit kOptions[] = {
    {SV_VIEW_ONLY, &viewer::ViewerOptions::viewOnly},
    {SV_CLIPBOARD, &viewer::ViewerOptions::clipboard},
    {SV_SOUND, &viewer::ViewerOptions::sound},
    {SV_REQUIRE_256_BIT, &viewer::ViewerOptions::require256Bit},
    {SV_PREVIEW, &viewer::ViewerOptions::preview},
    {SV_VIDEO, &viewer::ViewerOptions::video},
};

/** Get the settings as a number. @param options  The settings. */
std::uint32_t optionBits(const viewer::ViewerOptions& options) {
    std::uint32_t result = 0;
    for (const OptionBit& option : kOptions) {
        if (options.*option.member) result |= option.bit;
    }
    return result;
}

/** Make a text that sv_free() releases. @param text  The text. */
char* newText(const std::string& text) {
    auto* const result = static_cast<char*>(std::malloc(text.size() + 1));
    if (result != nullptr) std::memcpy(result, text.c_str(), text.size() + 1);
    return result;
}

/**
 * Do an action that can fail.
 * @param action  The function.
 * @return Null, or the error.
 */
template <class Action>
char* attempt(Action action) {
    try {
        action();
        return nullptr;
    } catch (const std::exception& error) {
        return newText(error.what());
    }
}

/** Get the delay for the caller of sv_viewer_touch(). @param viewer  The viewer. @param time  The time now. */
int delay(Viewer& viewer, std::int64_t time) {
    return static_cast<int>(viewer.touch().nextTick(time).value_or(-1));
}

/** Changes an event of the connection to an event of the C interface. */
struct EventWriter {
    sv_viewer& owner;
    sv_event& out;

    /** Write an event. @param kind  The type. @param value  The number. @param text  The text. */
    bool write(sv_event_kind kind, int value = 0, std::string text = {}) {
        owner.text = std::move(text);
        out = {kind, value, owner.text.c_str(), nullptr, nullptr, 0};
        return true;
    }

    bool operator()(const viewer::event::Connected&) { return write(SV_EVENT_CONNECTED); }
    bool operator()(const viewer::event::TrustNeeded& event) {
        return write(SV_EVENT_TRUST, event.question != viewer::TrustQuestion::New, viewer::trustText(event.question));
    }
    bool operator()(const viewer::event::CredentialsNeeded& event) {
        return write(SV_EVENT_CREDENTIALS, event.request.needsUserName);
    }
    bool operator()(const viewer::event::QuestionsNeeded& event) {
        const std::size_t count = event.request.questions.size();
        owner.questions.clear();
        owner.questionTexts.clear();
        owner.secret = std::make_unique<bool[]>(count);
        for (const SignInQuestion& question : event.request.questions) {
            owner.secret[owner.questions.size()] = question.secret;
            owner.questions.push_back(question.text);
        }
        for (const std::string& question : owner.questions) owner.questionTexts.push_back(question.c_str());
        write(SV_EVENT_QUESTIONS, 0, event.request.text);
        out.questions = owner.questionTexts.data();
        out.secret = owner.secret.get();
        out.question_count = count;
        return true;
    }
    bool operator()(const viewer::event::NameChanged& event) { return write(SV_EVENT_NAME, 0, event.name); }
    bool operator()(const viewer::event::SizeChanged&) { return write(SV_EVENT_SIZE); }
    bool operator()(const viewer::event::CursorChanged&) { return write(SV_EVENT_CURSOR); }
    bool operator()(const viewer::event::ClipboardChanged& event) { return write(SV_EVENT_CLIPBOARD, 0, event.text); }
    bool operator()(const viewer::event::OtherRecording& event) { return write(SV_EVENT_RECORDING, event.on); }
    bool operator()(const viewer::event::Bell&) { return write(SV_EVENT_BELL); }
    bool operator()(const viewer::event::Ended& event) { return write(SV_EVENT_ENDED, 0, endText(event.result)); }

    /** The apps do not have the functions of the other events yet. */
    template <class Other>
    bool operator()(const Other&) {
        return false;
    }

    /** Get the sentence that tells the user why a connection ended. @param result  The end. */
    static std::string endText(const SessionResult& result) {
        if (result.reason == EndReason::Stopped || result.reason == EndReason::Cancelled) return {};
        return result.message.empty() ? "The other computer closed the connection." : result.message;
    }
};

}  // namespace

void sv_free(char* text) { std::free(text); }
const char* sv_version() { return SOLIDVNC_VERSION; }
const char* sv_notices() { return mobile::kNotices; }

const char* sv_address_examples() {
    return "Examples: office-pc:1, rdp://windows-pc for Windows, or ica://citrix-pc for Citrix";
}

char* sv_check_address(const char* address) {
    return attempt([&] { mobile::checkAddress(address); });
}

char* sv_parse_link(const char* link, char** error) {
    char* result = nullptr;
    *error = attempt([&] { result = newText(viewer::formatServerAddress(viewer::parseLink(link))); });
    return result;
}

sv_app* sv_app_open(const char* directory, char** error) {
    sv_app* result = nullptr;
    *error = attempt([&] { result = new sv_app{AppData(directory), {}, {}, {}}; });
    return result;
}

void sv_app_close(sv_app* app) { delete app; }

size_t sv_app_find(sv_app* app, const char* text) {
    app->found.clear();
    for (const viewer::SavedConnection* computer : app->data.find(text)) app->found.push_back(*computer);
    return app->found.size();
}

sv_computer sv_app_computer(const sv_app* app, size_t index) {
    const viewer::SavedConnection& computer = app->found.at(index);
    return {computer.name.c_str(), computer.address.c_str(), computer.group.c_str(), optionBits(computer.options)};
}

const char* sv_app_target(sv_app* app, const char* text) {
    app->target = app->data.target(text);
    return app->target.c_str();
}

char* sv_app_put(sv_app* app, const sv_computer* computer, const char* old_name) {
    return attempt([&] {
        // Keep the settings that only the desktop client has.
        viewer::SavedConnection next = app->data.connection(old_name);
        next.name = computer->name;
        next.address = computer->address;
        next.group = computer->group;
        for (const OptionBit& option : kOptions) next.options.*option.member = (computer->options & option.bit) != 0;
        app->data.put(std::move(next), old_name);
    });
}

char* sv_app_remove(sv_app* app, const char* name) {
    return attempt([&] { app->data.remove(name); });
}

const char* sv_app_recent(sv_app* app, size_t index) {
    if (index == 0) app->recent = app->data.recent();
    return index < app->recent.size() ? app->recent[index].c_str() : nullptr;
}

char* sv_app_clear_recent(sv_app* app) {
    return attempt([&] { app->data.clearRecent(); });
}

bool sv_app_picture(const sv_app* app, const char* address, uint32_t* pixels) {
    static_assert(viewer::kThumbnailSize == Size{SV_PICTURE_WIDTH, SV_PICTURE_HEIGHT});
    const auto picture = app->data.picture(address);
    if (!picture) return false;
    const Pixel* const first = picture->row(0);
    for (std::size_t i = 0; i < picture->size().area(); ++i) pixels[i] = 0xFF000000 | first[i];
    return true;
}

sv_viewer* sv_viewer_open(sv_app* app, const char* target, int width, int height, sv_callbacks callbacks,
                          char** error) {
    sv_viewer* result = nullptr;
    *error = attempt([&] {
        result = new sv_viewer{{app->data, target, {width, height},
                                {[callbacks] { callbacks.wake(callbacks.context); },
                                 [callbacks] { callbacks.held(callbacks.context); }}}};
    });
    return result;
}

void sv_viewer_close(sv_viewer* viewer) { delete viewer; }

bool sv_viewer_next_event(sv_viewer* viewer, sv_event* event) {
    while (true) {
        if (viewer->events.empty()) {
            auto events = viewer->viewer.takeEvents();
            if (events.empty()) return false;
            viewer->events.assign(std::make_move_iterator(events.begin()), std::make_move_iterator(events.end()));
        }
        const viewer::Event next = std::move(viewer->events.front());
        viewer->events.pop_front();
        if (std::visit(EventWriter{*viewer, *event}, next)) return true;
    }
}

sv_security sv_viewer_security(const sv_viewer* viewer) {
    const SecurityInfo& security = viewer->viewer.security();
    const ServerIdentity& identity = viewer->viewer.identity();
    return {security.name.c_str(), security.encryptionBits, identity.catchphrase.c_str(), identity.fingerprint.c_str()};
}

void sv_viewer_answer_trust(sv_viewer* viewer, bool accept) { viewer->viewer.connection().answerTrust(accept); }

void sv_viewer_sign_in(sv_viewer* viewer, const char* user, const char* password) {
    std::optional<Credentials> credentials;
    if (password != nullptr) credentials = Credentials{user, password};
    viewer->viewer.connection().answerCredentials(std::move(credentials));
}

void sv_viewer_answer_questions(sv_viewer* viewer, const char* const* answers, size_t count) {
    std::optional<std::vector<std::string>> result;
    if (answers != nullptr) result.emplace(answers, answers + count);
    viewer->viewer.connection().answerQuestions(std::move(result));
}

void sv_viewer_set_view_only(sv_viewer* viewer, bool on) { viewer->viewer.connection().setViewOnly(on); }

bool sv_viewer_option(const sv_viewer* viewer, uint32_t option) {
    return (optionBits(viewer->viewer.options()) & option) != 0;
}

void sv_viewer_send_clipboard(sv_viewer* viewer, const char* text) { viewer->viewer.sendClipboard(text); }

void sv_viewer_draw(sv_viewer* viewer, bool all, sv_draw draw, void* context) {
    viewer::SharedPicture& picture = viewer->viewer.picture();
    std::vector<sv_rect> changes;
    for (const Rect& area : picture.takeDamage()) changes.push_back({area.x, area.y, area.width, area.height});
    if (changes.empty() && !all) return;
    picture.read([&](const Framebuffer& pixels) {
        const Size size = pixels.size();
        if (size.area() == 0) return;
        if (all) changes.assign(1, {0, 0, size.width, size.height});
        // The size can change after takeDamage(). The next call then gets the full picture.
        std::erase_if(changes, [size](const sv_rect& area) {
            return !Rect{area.x, area.y, area.width, area.height}.fitsIn(size);
        });
        draw(context, pixels.row(0), size.width, size.height, changes.data(), changes.size());
    });
}

sv_cursor sv_viewer_cursor(const sv_viewer* viewer) {
    const CursorImage& cursor = viewer->viewer.cursor();
    return {cursor.pixels.data(), cursor.size.width, cursor.size.height, cursor.hotspot.x, cursor.hotspot.y};
}

sv_layout sv_viewer_layout(sv_viewer* viewer) {
    const mobile::Viewport& viewport = viewer->viewer.viewport();
    const mobile::PointF pointer = viewer->viewer.touch().pointer();
    return {viewport.scale(), viewport.offset().x, viewport.offset().y, pointer.x, pointer.y};
}

void sv_viewer_set_view(sv_viewer* viewer, float width, float height, float covered, float unit) {
    viewer->viewer.touch().setUnit(unit);
    viewer->viewer.viewport().setView({width, height}, covered);
}

void sv_viewer_set_trackpad(sv_viewer* viewer, bool on) {
    viewer->viewer.touch().setMode(on ? mobile::TouchMode::Trackpad : mobile::TouchMode::Direct);
}

int sv_viewer_touch(sv_viewer* viewer, sv_touch_step step, int64_t finger, float x, float y, int64_t time) {
    mobile::TouchControl& touch = viewer->viewer.touch();
    switch (step) {
        case SV_TOUCH_DOWN: touch.down(finger, {x, y}, time); break;
        case SV_TOUCH_MOVE: touch.move(finger, {x, y}); break;
        case SV_TOUCH_UP: touch.up(finger, time); break;
        case SV_TOUCH_CANCEL: touch.cancel(); break;
    }
    return delay(viewer->viewer, time);
}

int sv_viewer_tick(sv_viewer* viewer, int64_t time) {
    viewer->viewer.touch().tick(time);
    return delay(viewer->viewer, time);
}

void sv_viewer_mouse(sv_viewer* viewer, float x, float y, uint8_t buttons) {
    viewer->viewer.touch().mouse({x, y}, buttons);
}

void sv_viewer_scroll(sv_viewer* viewer, float dx, float dy) { viewer->viewer.touch().scroll({dx, dy}); }
void sv_viewer_type(sv_viewer* viewer, const char* text) {
    viewer->viewer.keys().endComposition();
    viewer->viewer.keys().type(text);
}
void sv_viewer_compose(sv_viewer* viewer, const char* text) { viewer->viewer.keys().compose(text); }
void sv_viewer_end_composition(sv_viewer* viewer) { viewer->viewer.keys().endComposition(); }
void sv_viewer_press(sv_viewer* viewer, const char* keys) { viewer->viewer.keys().press(keys); }

void sv_viewer_toggle(sv_viewer* viewer, sv_modifier modifier) {
    viewer->viewer.keys().toggle(static_cast<mobile::Modifier>(modifier));
}

int sv_viewer_modifier(sv_viewer* viewer, sv_modifier modifier) {
    return static_cast<int>(viewer->viewer.keys().state(static_cast<mobile::Modifier>(modifier)));
}

bool sv_viewer_key(sv_viewer* viewer, int key, const char* name, bool down) {
    mobile::KeyInput& keys = viewer->viewer.keys();
    if (!down) {
        keys.keyUp(key);
        return true;
    }
    const std::uint32_t symbol = mobile::KeyInput::symbolOf(name);
    keys.keyDown(key, symbol);
    return symbol != 0;
}

void sv_viewer_release_keys(sv_viewer* viewer) { viewer->viewer.keys().releaseAll(); }
