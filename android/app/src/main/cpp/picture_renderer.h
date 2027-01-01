// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#pragma once

#include <GLES3/gl3.h>

#include <cstdint>
#include <mutex>
#include <vector>

#include "solidvnc_mobile.h"

namespace solidvnc::android {

/** A picture in the memory of the graphics processor. */
class Texture {
public:
    /** Make the texture in the current context. The texture of an old context does not exist anymore. */
    void create();

    /**
     * Copy the changed areas of a picture.
     * @param pixels   The pixels, as 32-bit values in rows.
     * @param width    The width.
     * @param height   The height.
     * @param changes  The areas. A new size copies the full picture.
     * @param count    The number of areas.
     */
    void update(const std::uint32_t* pixels, int width, int height, const sv_rect* changes, std::size_t count);

    /** Use the texture for the next drawing. */
    void bind() const { glBindTexture(GL_TEXTURE_2D, name_); }

    int width() const noexcept { return width_; }
    int height() const noexcept { return height_; }

private:
    GLuint name_ = 0;
    int width_ = 0;
    int height_ = 0;
};

/**
 * Draws the remote picture and the mouse pointer with OpenGL ES 3.
 *
 * The graphics processor changes the size. Thus a zoom needs no new pixels
 * from the network thread. The functions with the word "surface" are for the
 * thread of OpenGL, and the other functions are for the interface thread.
 */
class PictureRenderer {
public:
    /**
     * Select the connection. After the call, the renderer does not use the connection before.
     * @param viewer  The connection, or null.
     */
    void setViewer(sv_viewer* viewer);

    /** Get the mouse pointer from the connection. */
    void updateCursor();

    /** Make the objects of a new OpenGL context. */
    void surfaceCreated();

    /**
     * Draw the picture.
     * @param width        The width of the surface.
     * @param height       The height of the surface.
     * @param layout       The position of the picture.
     * @param cursorScale  The smallest size of one pixel of the mouse pointer.
     */
    void surfaceDraw(int width, int height, const sv_layout& layout, float cursorScale);

private:
    /**
     * Draw a texture.
     * @param texture  The texture.
     * @param x        The left side on the surface.
     * @param y        The top on the surface.
     * @param scale    The size of one pixel.
     * @param opaque   True to ignore the transparency.
     */
    void drawTexture(const Texture& texture, float x, float y, float scale, bool opaque) const;

    std::mutex mutex_;  ///< Protects the members below until the empty line.
    sv_viewer* viewer_ = nullptr;
    std::vector<std::uint32_t> cursorPixels_;
    sv_cursor cursor_{};
    bool cursorChanged_ = false;
    bool newPicture_ = true;

    // Only the thread of OpenGL uses these.
    Texture picture_;
    Texture pointer_;
    GLuint program_ = 0;
    GLint area_ = -1;
    GLint opaque_ = -1;
    int surfaceWidth_ = 1;
    int surfaceHeight_ = 1;
};

}  // namespace solidvnc::android
