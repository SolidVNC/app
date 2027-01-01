// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#pragma once

#include <atomic>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

#include "app_data.h"
#include "key_input.h"
#include "touch_control.h"
#include "viewer/viewer_connection.h"
#include "viewport.h"

namespace solidvnc::mobile {

/**
 * Examine the address of a computer.
 * @param address  The address.
 * @throws std::invalid_argument  It is not correct, or the apps cannot use it. The message is for a person.
 */
void checkAddress(std::string_view address);

/**
 * One connection on the screen of the telephone.
 *
 * It joins the connection of the desktop client with the touch control and
 * the keyboard of the apps. All functions are for the interface thread, but
 * the thread that draws can use picture().
 */
class Viewer final : private TouchActions {
public:
    /** The functions of the app. */
    struct Callbacks {
        std::function<void()> wake;  ///< There are new events or pixels. The call comes from a different thread.
        std::function<void()> held;  ///< Refer to TouchActions::onHold().
    };

    /**
     * Start to connect.
     * @param data       The files of the app. They must exist longer than this object.
     * @param target     The name of a saved computer, or an address.
     * @param screen     The size of the screen of the telephone, in 1/160 inch.
     * @param callbacks  The functions of the app.
     * @throws std::invalid_argument  The address is not correct. The message is for a person.
     */
    Viewer(AppData& data, std::string_view target, Size screen, Callbacks callbacks);

    /** End the connection, and keep a small picture for the list of computers. */
    ~Viewer() override;

    /** Get the new events, after the object used its own part of them. */
    std::vector<viewer::Event> takeEvents();

    /** Get the connection, for the answers to the events. */
    viewer::ViewerConnection& connection() noexcept { return connection_; }

    /** Get the remote picture. */
    viewer::SharedPicture& picture() noexcept { return connection_.picture(); }

    /**
     * Use new clipboard text of the telephone.
     * @param text  The UTF-8 text.
     */
    void sendClipboard(std::string text);

    /** Get the settings of this connection. */
    const viewer::ViewerOptions& options() const noexcept { return target_.options; }

    /** Get the name or the address of the computer. */
    const std::string& label() const noexcept { return target_.label(); }

    /** Get the encryption. It is empty until the server answers. */
    const SecurityInfo& security() const noexcept { return security_; }

    /** Get the identity of the server. It is empty if the server has none. */
    const ServerIdentity& identity() const noexcept { return identity_; }

    /** Get the mouse pointer that the server sent, or an arrow. An empty size hides it. */
    const CursorImage& cursor() const noexcept { return cursor_; }

    Viewport& viewport() noexcept { return viewport_; }
    TouchControl& touch() noexcept { return touch_; }
    KeyInput& keys() noexcept { return keys_; }

private:
    void sendPointer(Point position, std::uint8_t buttons) override { connection_.sendPointer(position, buttons); }
    void onHold() override { callbacks_.held(); }

    AppData& data_;
    const viewer::SavedConnection target_;
    const Callbacks callbacks_;
    std::atomic<bool> awake_{false};  ///< The app knows about events that it did not take yet.
    bool connected_ = false;
    Size remote_;
    SecurityInfo security_;
    ServerIdentity identity_;
    CursorImage cursor_;
    Viewport viewport_;
    TouchControl touch_;
    KeyInput keys_;
    viewer::ViewerConnection connection_;  ///< The last member, because its threads use the others.
};

}  // namespace solidvnc::mobile
