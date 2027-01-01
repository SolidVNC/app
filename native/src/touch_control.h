// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#pragma once

#include <cstdint>
#include <optional>
#include <vector>

#include "viewport.h"

namespace solidvnc::mobile {

/** What one finger does. */
enum class TouchMode {
    Direct,    ///< A tap clicks at the finger. A movement moves the picture.
    Trackpad,  ///< A movement moves the mouse pointer, as on the trackpad of a laptop.
};

/** Receives the results of the gestures. */
class TouchActions {
public:
    virtual ~TouchActions() = default;

    /**
     * Send the mouse data.
     * @param position  The position in the remote picture.
     * @param buttons   The PointerButton values of the buttons that are down.
     */
    virtual void sendPointer(Point position, std::uint8_t buttons) = 0;

    /** A finger was down for a long time. The telephone can vibrate. */
    virtual void onHold() = 0;
};

/**
 * Changes touches to mouse data and to movements of the picture.
 *
 * docs/gestures.md has the list of the gestures. The time of all calls is in
 * milliseconds, from any start. The positions are in the pixels of the view.
 */
class TouchControl {
public:
    /**
     * Make the control.
     * @param viewport  The position of the picture. The control changes it.
     * @param actions   Receives the results.
     */
    TouchControl(Viewport& viewport, TouchActions& actions) : viewport_(viewport), actions_(actions) {}

    /**
     * Set the size of a distance unit.
     * @param pixels  The pixels in 1/160 inch.
     */
    void setUnit(float pixels) noexcept { unit_ = pixels; }

    /**
     * Select what one finger does.
     * @param mode  The mode.
     */
    void setMode(TouchMode mode);

    /** Get the mode. */
    TouchMode mode() const noexcept { return mode_; }

    /**
     * A finger touched the view.
     * @param finger    The number of the finger.
     * @param position  The position.
     * @param time      The time.
     */
    void down(std::int64_t finger, PointF position, std::int64_t time);

    /**
     * A finger moved.
     * @param finger    The number of the finger.
     * @param position  The new position.
     */
    void move(std::int64_t finger, PointF position);

    /**
     * The user lifted a finger.
     * @param finger  The number of the finger.
     * @param time    The time.
     */
    void up(std::int64_t finger, std::int64_t time);

    /** The system used the touches for a different purpose. Forget them. */
    void cancel();

    /**
     * Get the delay until the next call of tick().
     * @param time  The time now.
     * @return The delay in milliseconds, or nothing if no call is necessary.
     */
    std::optional<std::int64_t> nextTick(std::int64_t time) const noexcept;

    /**
     * Examine if a finger is down for a long time.
     * @param time  The time now.
     */
    void tick(std::int64_t time);

    /**
     * Use the data of a real mouse.
     * @param position  The position in the view.
     * @param buttons   The PointerButton values of the buttons that are down.
     */
    void mouse(PointF position, std::uint8_t buttons);

    /**
     * Turn the mouse wheel.
     * @param distance  The distance that the contents move, in pixels of the view.
     */
    void scroll(PointF distance);

    /** Get the position of the mouse pointer in the remote picture. */
    PointF pointer() const noexcept { return pointer_; }

    /** Put the mouse pointer in the middle of a new picture, without a message to the server. */
    void center(Size remote) noexcept;

private:
    /** The steps of a gesture. */
    enum class Phase {
        Idle,     ///< No finger is down.
        Tap,      ///< One finger is down and did not move.
        Move,     ///< One finger moves.
        Hold,     ///< One finger was down for a long time.
        Drag,     ///< One finger moves with the left mouse button down.
        Several,  ///< More than one finger is down, and the gesture is not clear.
        Pinch,
        Scroll,
        Ignore,  ///< Wait until the user lifts all fingers.
    };
    struct Finger {
        std::int64_t number;
        PointF position;
    };

    /** Get the middle of the fingers. */
    PointF middle() const noexcept;

    /** Get the distance between the first two fingers. */
    float spread() const noexcept;

    /** Start a gesture with more than one finger from the current positions. */
    void startSeveral();

    /** Use the movement of more than one finger. */
    void moveSeveral();

    /**
     * Move the mouse pointer with one finger.
     * @param position  The position of the finger.
     * @param distance  The distance from its last position.
     * @param buttons   The buttons that are down.
     */
    void movePointer(PointF position, PointF distance, std::uint8_t buttons);

    /** End a tap with one finger. */
    void tap(std::int64_t time);

    /** Push and release a button at the position of the mouse pointer. */
    void click(std::uint8_t button);

    /** Send the position of the mouse pointer. */
    void send(std::uint8_t buttons);

    Viewport& viewport_;
    TouchActions& actions_;
    TouchMode mode_ = TouchMode::Direct;
    float unit_ = 1;
    PointF pointer_;

    Phase phase_ = Phase::Idle;
    std::vector<Finger> fingers_;  ///< The fingers that are down, with the first one at the start.
    PointF start_;                 ///< The position of the finger, or of the middle, at the start.
    std::int64_t startTime_ = 0;
    std::size_t count_ = 0;       ///< The maximum number of fingers in this gesture.
    bool canTap_ = false;         ///< The gesture can still become a tap.
    PointF lastMiddle_;
    float startSpread_ = 0;
    float lastSpread_ = 0;
    PointF wheel_;  ///< The distance that did not turn the wheel yet.

    std::optional<std::int64_t> lastTap_;  ///< The time of the last tap.
    PointF lastTapPosition_;
};

}  // namespace solidvnc::mobile
