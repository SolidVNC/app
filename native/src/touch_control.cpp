// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#include "touch_control.h"

#include <algorithm>
#include <cmath>

#include "solidvnc/base/session.h"

namespace solidvnc::mobile {
namespace {

// Times in milliseconds.
constexpr std::int64_t kHoldTime = 450;
constexpr std::int64_t kTapTime = 350;        ///< The maximum for a tap with more than one finger.
constexpr std::int64_t kDoubleTapTime = 400;  ///< The maximum between two taps.

// Distances in units of 1/160 inch.
constexpr float kSlop = 8;            ///< A smaller movement is not intentional.
constexpr float kDoubleTapSlop = 24;  ///< The maximum between two taps.
constexpr float kWheelStep = 18;      ///< The movement for one step of the wheel.

/** The mouse pointer moves this much more than the finger on the trackpad. */
constexpr float kTrackpadSpeed = 1.4F;

/** The maximum steps of the wheel for one movement. */
constexpr int kMaxWheelSteps = 20;

}  // namespace

void TouchControl::setMode(TouchMode mode) {
    cancel();
    mode_ = mode;
}

void TouchControl::center(Size remote) noexcept {
    pointer_ = {static_cast<float>(remote.width / 2), static_cast<float>(remote.height / 2)};
}

void TouchControl::down(std::int64_t finger, PointF position, std::int64_t time) {
    fingers_.push_back({finger, position});
    count_ = std::max(count_, fingers_.size());
    switch (phase_) {
        case Phase::Idle:
            phase_ = Phase::Tap;
            start_ = position;
            startTime_ = time;
            canTap_ = true;
            break;
        case Phase::Move:
            canTap_ = false;
            [[fallthrough]];
        case Phase::Tap:
        case Phase::Several:
            startSeveral();
            break;
        default: break;  // One more finger does not change the other gestures.
    }
}

void TouchControl::move(std::int64_t finger, PointF position) {
    const auto found = std::ranges::find(fingers_, finger, &Finger::number);
    if (found == fingers_.end()) return;
    const PointF distance = position - found->position;
    const bool first = found == fingers_.begin();
    if (phase_ == Phase::Tap || phase_ == Phase::Hold) {
        // Keep the last position, then a slow movement also goes over the limit.
        if (length(position - start_) < kSlop * unit_) return;
        found->position = position;
        if (phase_ == Phase::Hold) {
            phase_ = Phase::Drag;
            send(kLeftButton);
            movePointer(position, position - start_, kLeftButton);
            return;
        }
        phase_ = Phase::Move;
        if (mode_ == TouchMode::Direct) viewport_.pan(position - start_);
        else movePointer(position, distance, 0);
        return;
    }
    found->position = position;
    switch (phase_) {
        case Phase::Move:
            if (mode_ == TouchMode::Direct) viewport_.pan(distance);
            else movePointer(position, distance, 0);
            break;
        case Phase::Drag:
            if (first) movePointer(position, distance, kLeftButton);
            break;
        case Phase::Several:
        case Phase::Pinch:
        case Phase::Scroll: moveSeveral(); break;
        default: break;
    }
}

void TouchControl::up(std::int64_t finger, std::int64_t time) {
    if (std::erase_if(fingers_, [finger](const Finger& item) { return item.number == finger; }) == 0) return;
    switch (phase_) {
        case Phase::Tap: tap(time); break;
        case Phase::Hold: click(kRightButton); break;
        case Phase::Drag:
            send(0);
            phase_ = Phase::Ignore;
            break;
        case Phase::Several:
            if (fingers_.empty() && canTap_ && time - startTime_ <= kTapTime) {
                // start_ is the middle of the fingers.
                if (mode_ == TouchMode::Direct) pointer_ = viewport_.toRemote(start_);
                if (count_ == 2) click(kRightButton);
                if (count_ == 3) click(kMiddleButton);
            }
            break;
        case Phase::Pinch:
        case Phase::Scroll: phase_ = Phase::Ignore; break;
        default: break;
    }
    if (!fingers_.empty()) return;
    phase_ = Phase::Idle;
    count_ = 0;
}

void TouchControl::cancel() {
    if (phase_ == Phase::Drag) send(0);
    fingers_.clear();
    phase_ = Phase::Idle;
    count_ = 0;
}

std::optional<std::int64_t> TouchControl::nextTick(std::int64_t time) const noexcept {
    if (phase_ != Phase::Tap) return std::nullopt;
    return std::max<std::int64_t>(startTime_ + kHoldTime - time, 0);
}

void TouchControl::tick(std::int64_t time) {
    if (phase_ != Phase::Tap || time - startTime_ < kHoldTime) return;
    phase_ = Phase::Hold;
    if (mode_ == TouchMode::Direct) {
        pointer_ = viewport_.toRemote(start_);
        send(0);
    }
    actions_.onHold();
}

void TouchControl::mouse(PointF position, std::uint8_t buttons) {
    pointer_ = viewport_.toRemote(position);
    send(buttons);
}

void TouchControl::scroll(PointF distance) {
    wheel_ = wheel_ + distance;
    const float step = kWheelStep * unit_;
    const auto turn = [&](float& rest, std::uint8_t forward, std::uint8_t back) {
        const int steps = static_cast<int>(rest / step);
        rest -= static_cast<float>(steps) * step;
        for (int i = 0; i < std::min(std::abs(steps), kMaxWheelSteps); ++i) click(steps > 0 ? forward : back);
    };
    // The contents follow the fingers, as in all other apps.
    turn(wheel_.y, kWheelUp, kWheelDown);
    turn(wheel_.x, kWheelLeft, kWheelRight);
}

PointF TouchControl::middle() const noexcept {
    PointF sum;
    for (const Finger& finger : fingers_) sum = sum + finger.position;
    return sum * (1 / static_cast<float>(std::max<std::size_t>(fingers_.size(), 1)));
}

float TouchControl::spread() const noexcept {
    return fingers_.size() < 2 ? 0 : length(fingers_[0].position - fingers_[1].position);
}

void TouchControl::startSeveral() {
    phase_ = Phase::Several;
    start_ = lastMiddle_ = middle();
    startSpread_ = lastSpread_ = spread();
    wheel_ = {};
}

void TouchControl::moveSeveral() {
    if (fingers_.size() < count_) return;  // The user lifts the fingers one after the other.
    const PointF now = middle();
    const float wide = spread();
    if (phase_ == Phase::Several) {
        // A pinch also moves the middle a little, thus examine it first.
        if (std::abs(wide - startSpread_) > 2 * kSlop * unit_) phase_ = Phase::Pinch;
        else if (length(now - start_) > kSlop * unit_) phase_ = Phase::Scroll;
        else return;
        if (phase_ == Phase::Scroll && mode_ == TouchMode::Direct) {
            pointer_ = viewport_.toRemote(start_);
            send(0);
        }
    }
    if (phase_ == Phase::Pinch) {
        if (lastSpread_ > 0 && wide > 0) viewport_.zoom(wide / lastSpread_, now);
        viewport_.pan(now - lastMiddle_);
    } else {
        scroll(now - lastMiddle_);
    }
    lastMiddle_ = now;
    lastSpread_ = wide;
}

void TouchControl::movePointer(PointF position, PointF distance, std::uint8_t buttons) {
    if (mode_ == TouchMode::Direct) {
        pointer_ = viewport_.toRemote(position);
    } else {
        pointer_ = viewport_.limit(pointer_ + distance * (kTrackpadSpeed / viewport_.scale()));
        viewport_.reveal(pointer_);
    }
    send(buttons);
}

void TouchControl::tap(std::int64_t time) {
    if (mode_ == TouchMode::Direct) {
        // The two taps of a double click are never at the same position, but the server needs this.
        const bool again = lastTap_ && time - *lastTap_ <= kDoubleTapTime &&
                           length(start_ - lastTapPosition_) <= kDoubleTapSlop * unit_;
        if (!again) {
            pointer_ = viewport_.toRemote(start_);
            lastTapPosition_ = start_;
        }
        lastTap_ = time;
    }
    click(kLeftButton);
}

void TouchControl::click(std::uint8_t button) {
    send(0);
    send(button);
    send(0);
}

void TouchControl::send(std::uint8_t buttons) {
    actions_.sendPointer({static_cast<int>(pointer_.x), static_cast<int>(pointer_.y)}, buttons);
}

}  // namespace solidvnc::mobile
