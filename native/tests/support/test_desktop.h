// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#pragma once

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "solidvnc/base/tcp_listener.h"
#include "solidvnc/rfb/server_session.h"
#include "solidvnc/video/video_codec.h"

namespace solidvnc::test {

/** The password that TestDesktop accepts. */
inline constexpr const char* kPassword = "secret";

/** The H.264 functions of this computer. It counts the frames that the server sends. */
class CountingCodec final : public video::VideoCodec {
public:
    std::unique_ptr<video::VideoEncoder> makeEncoder(const video::VideoFormat& format) const override;
    std::unique_ptr<video::VideoDecoder> makeDecoder(Size size) const override;
    bool canDecode() const override;

    mutable std::atomic<int> frames = 0;

private:
    const video::VideoCodec* const system_ = video::systemCodec();
};

/**
 * A remote computer with an encrypted VNC server, for one client after the other.
 *
 * It keeps a log of its input, and draws a mark at each click. Thus a test
 * of an app can see that the touches came to the correct position.
 */
class TestDesktop final : private rfb::ServerListener {
public:
    /** Receives each line of the log. */
    using Log = std::function<void(const std::string&)>;

    /**
     * Start the server.
     * @param picture   The picture of the screen.
     * @param port      The port, or 0 for any free port.
     * @param askCode   True to ask for the code 123456 after the password.
     * @param log       Receives each line of the log, or null.
     */
    explicit TestDesktop(Framebuffer picture, std::uint16_t port = 0, bool askCode = false, Log log = {});
    ~TestDesktop() override;

    /** Get the address for a viewer. */
    std::string address() const { return "127.0.0.1::" + std::to_string(listener_.port()); }

    /** Get the catchphrase of the server. */
    std::string catchphrase() const { return credentials_.identity().catchphrase; }

    /**
     * Wait for a line in the log.
     * @param line  The line.
     * @return False if it did not come in 10 seconds.
     */
    bool waitFor(const std::string& line);

    /** Get the log. */
    std::vector<std::string> log() const;

    /**
     * Move a picture with many colors in the right bottom quarter of the screen. Then show the usual picture.
     * At the end, the log has the line "video" with the number of H.264 frames for the client.
     * @param count  The number of pictures. There are 30 each second.
     * @return The number of H.264 frames.
     */
    int playVideo(int count);

    /** Send text to the clipboard of the client. @param text  The text. */
    void sendClipboard(const std::string& text);

private:
    rfb::Decision onSignIn(const rfb::SignInAttempt& attempt) override;
    void onConnected(bool) override { add("connected"); }
    void onKey(std::uint32_t keysym, bool down) override;
    void onPointer(Point position, std::uint8_t buttons) override;
    void onClipboard(const std::string& text) override { add("clipboard " + text); }

    /** Accept clients until the end. */
    void serve();

    /** Add a line to the log. @param line  The line. */
    void add(const std::string& line);

    CountingCodec codec_;
    std::mutex drawing_;  ///< Only one thread can change the picture of the screen.
    Framebuffer picture_;
    const bool askCode_;
    const Log output_;
    rfb::ServerScreen screen_;
    tls::Credentials credentials_;
    TcpListener listener_;
    std::uint8_t buttons_ = 0;
    mutable std::mutex mutex_;
    std::condition_variable changed_;
    std::vector<std::string> log_;
    std::unique_ptr<rfb::ServerSession> session_;
    std::thread thread_;  ///< The last member, because the thread uses the others.
};

}  // namespace solidvnc::test
