// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#pragma once

#include "solidvnc/base/geometry.h"

namespace solidvnc::mobile {

/** A position or a distance on the screen of the telephone, in its pixels. */
struct PointF {
    float x = 0;
    float y = 0;

    PointF operator+(PointF other) const noexcept { return {x + other.x, y + other.y}; }
    PointF operator-(PointF other) const noexcept { return {x - other.x, y - other.y}; }
    PointF operator*(float factor) const noexcept { return {x * factor, y * factor}; }
};

/** Get the length of a distance. */
float length(PointF distance) noexcept;

/**
 * Calculates where the remote picture is on the screen of the telephone.
 *
 * The user can zoom in from the size that shows the full picture. The
 * on-screen keyboard covers the bottom of the view. Then the picture keeps
 * its size, and the user can move it above the keyboard.
 */
class Viewport {
public:
    /**
     * Set the size of the remote picture.
     * @param size  The size.
     */
    void setRemote(Size size);

    /**
     * Set the size of the view.
     * @param size     The full size.
     * @param covered  The height at the bottom that the keyboard covers.
     */
    void setView(PointF size, float covered);

    /** Get the size of one remote pixel on the screen. */
    float scale() const noexcept { return scale_; }

    /** Get the position of the top left corner of the picture. */
    PointF offset() const noexcept { return offset_; }

    /** Tell if the user can move the picture. */
    bool movable() const noexcept;

    /**
     * Change the size of the picture.
     * @param factor  The change, for example 2 for the double size.
     * @param focus   The position in the view that does not move.
     */
    void zoom(float factor, PointF focus);

    /**
     * Move the picture.
     * @param distance  The distance. The function limits it.
     */
    void pan(PointF distance);

    /**
     * Move the picture so that a remote position is visible.
     * @param remote  The position.
     */
    void reveal(PointF remote);

    /**
     * Get the remote position at a position in the view.
     * @param view  The position. A position outside of the picture gives the nearest one in it.
     */
    PointF toRemote(PointF view) const noexcept;

    /**
     * Limit a position to the remote picture.
     * @param remote  The position.
     */
    PointF limit(PointF remote) const noexcept;

private:
    /** Get the largest scale that shows the full picture. */
    float fittingScale() const noexcept;

    /** Put the picture at a permitted position. */
    void place() noexcept;

    Size remote_;
    PointF view_;
    float covered_ = 0;
    float scale_ = 1;
    PointF offset_;
    bool fitted_ = true;  ///< The user did not zoom in, thus the picture follows the size of the view.
};

}  // namespace solidvnc::mobile
