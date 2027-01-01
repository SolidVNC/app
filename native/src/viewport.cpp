// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#include "viewport.h"

#include <algorithm>
#include <cmath>

namespace solidvnc::mobile {
namespace {

/** The user can zoom in to this scale, or to kMaxZoom times the smallest scale. */
constexpr float kMaxScale = 4;
constexpr float kMaxZoom = 4;

/** The part of the view around the mouse pointer that reveal() keeps visible. */
constexpr float kMargin = 0.15F;

/**
 * Get a permitted offset in one direction.
 * @param offset   The wanted offset.
 * @param picture  The length of the picture.
 * @param view     The length of the visible part of the view.
 */
float permitted(float offset, float picture, float view) noexcept {
    if (picture <= view) return (view - picture) / 2;
    return std::clamp(offset, view - picture, 0.0F);
}

/**
 * Get the offset that makes a position visible in one direction.
 * @param offset    The current offset.
 * @param position  The position in the picture.
 * @param view      The length of the visible part of the view.
 */
float revealing(float offset, float position, float view) noexcept {
    const float margin = view * kMargin;
    return std::clamp(offset, margin - position, view - margin - position);
}

}  // namespace

float length(PointF distance) noexcept { return std::hypot(distance.x, distance.y); }

void Viewport::setRemote(Size size) {
    if (size == remote_) return;
    remote_ = size;
    fitted_ = true;
    scale_ = fittingScale();
    place();
}

void Viewport::setView(PointF size, float covered) {
    view_ = size;
    covered_ = std::clamp(covered, 0.0F, size.y);
    scale_ = fitted_ ? fittingScale() : std::max(scale_, fittingScale());
    place();
}

bool Viewport::movable() const noexcept {
    // Half a pixel permits the rounding of the fitting scale.
    return static_cast<float>(remote_.width) * scale_ > view_.x + 0.5F ||
           static_cast<float>(remote_.height) * scale_ > view_.y - covered_ + 0.5F;
}

void Viewport::zoom(float factor, PointF focus) {
    const float fitting = fittingScale();
    const float next = std::clamp(scale_ * factor, fitting, std::max(kMaxScale, fitting * kMaxZoom));
    offset_ = focus - (focus - offset_) * (next / scale_);
    scale_ = next;
    fitted_ = next <= fitting;
    place();
}

void Viewport::pan(PointF distance) {
    offset_ = offset_ + distance;
    place();
}

void Viewport::reveal(PointF remote) {
    offset_.x = revealing(offset_.x, remote.x * scale_, view_.x);
    offset_.y = revealing(offset_.y, remote.y * scale_, view_.y - covered_);
    place();
}

PointF Viewport::toRemote(PointF view) const noexcept { return limit((view - offset_) * (1 / scale_)); }

PointF Viewport::limit(PointF remote) const noexcept {
    return {std::clamp(remote.x, 0.0F, static_cast<float>(std::max(remote_.width - 1, 0))),
            std::clamp(remote.y, 0.0F, static_cast<float>(std::max(remote_.height - 1, 0)))};
}

float Viewport::fittingScale() const noexcept {
    if (remote_.width <= 0 || remote_.height <= 0 || view_.x <= 0 || view_.y <= 0) return 1;
    return std::min(view_.x / static_cast<float>(remote_.width), view_.y / static_cast<float>(remote_.height));
}

void Viewport::place() noexcept {
    offset_.x = permitted(offset_.x, static_cast<float>(remote_.width) * scale_, view_.x);
    offset_.y = permitted(offset_.y, static_cast<float>(remote_.height) * scale_, view_.y - covered_);
}

}  // namespace solidvnc::mobile
