// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#include "picture_renderer.h"

#include <android/log.h>

#include <algorithm>

namespace solidvnc::android {
namespace {

/** The rectangle comes from the number of the vertex, thus the program needs no other data. */
constexpr const char* kVertexShader = R"(#version 300 es
uniform vec4 area;  // The left side, the top, the width and the height, from -1 to 1.
out vec2 position;
void main() {
    position = vec2(gl_VertexID & 1, gl_VertexID >> 1);
    gl_Position = vec4(area.xy + position * area.zw, 0.0, 1.0);
})";

/** The pixels are 0xAARRGGBB numbers, thus blue is the first byte. */
constexpr const char* kFragmentShader = R"(#version 300 es
precision mediump float;
uniform sampler2D picture;
uniform bool opaque;
in highp vec2 position;
out vec4 color;
void main() {
    // A small negative value keeps small text sharp.
    vec4 pixel = texture(picture, position, -0.5).bgra;
    float alpha = opaque ? 1.0 : pixel.a;
    color = vec4(pixel.rgb * alpha, alpha);
})";

/**
 * Compile a shader.
 * @param type    The type.
 * @param source  The source.
 */
GLuint compile(GLenum type, const char* source) {
    const GLuint shader = glCreateShader(type);
    glShaderSource(shader, 1, &source, nullptr);
    glCompileShader(shader);
    GLint correct = 0;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &correct);
    if (!correct) {
        char text[512] = "";
        glGetShaderInfoLog(shader, sizeof text, nullptr, text);
        __android_log_print(ANDROID_LOG_ERROR, "SolidVNC", "Cannot compile a shader: %s", text);
    }
    return shader;
}

}  // namespace

void Texture::create() {
    glGenTextures(1, &name_);
    width_ = height_ = 0;
    bind();
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
}

void Texture::update(const std::uint32_t* pixels, int width, int height, const sv_rect* changes, std::size_t count) {
    bind();
    if (width != width_ || height != height_) {
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
        width_ = width;
        height_ = height;
    } else {
        glPixelStorei(GL_UNPACK_ROW_LENGTH, width);
        for (const sv_rect* area = changes; area != changes + count; ++area) {
            glPixelStorei(GL_UNPACK_SKIP_PIXELS, area->x);
            glPixelStorei(GL_UNPACK_SKIP_ROWS, area->y);
            glTexSubImage2D(GL_TEXTURE_2D, 0, area->x, area->y, area->width, area->height, GL_RGBA, GL_UNSIGNED_BYTE,
                            pixels);
        }
        for (const GLenum name : {GL_UNPACK_ROW_LENGTH, GL_UNPACK_SKIP_PIXELS, GL_UNPACK_SKIP_ROWS}) {
            glPixelStorei(name, 0);
        }
    }
    // The smaller copies keep text legible when the full desktop is on a small screen.
    glGenerateMipmap(GL_TEXTURE_2D);
}

void PictureRenderer::setViewer(sv_viewer* viewer) {
    const std::scoped_lock lock(mutex_);
    viewer_ = viewer;
    newPicture_ = true;
}

void PictureRenderer::updateCursor() {
    const std::scoped_lock lock(mutex_);
    if (viewer_ == nullptr) return;
    cursor_ = sv_viewer_cursor(viewer_);
    cursorPixels_.assign(cursor_.pixels, cursor_.pixels + cursor_.width * cursor_.height);
    cursorChanged_ = true;
}

void PictureRenderer::surfaceCreated() {
    picture_.create();
    pointer_.create();
    program_ = glCreateProgram();
    glAttachShader(program_, compile(GL_VERTEX_SHADER, kVertexShader));
    glAttachShader(program_, compile(GL_FRAGMENT_SHADER, kFragmentShader));
    glLinkProgram(program_);
    area_ = glGetUniformLocation(program_, "area");
    opaque_ = glGetUniformLocation(program_, "opaque");
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    glClearColor(0, 0, 0, 1);
    const std::scoped_lock lock(mutex_);
    newPicture_ = cursorChanged_ = true;
}

void PictureRenderer::surfaceDraw(int width, int height, const sv_layout& layout, float cursorScale) {
    surfaceWidth_ = std::max(width, 1);
    surfaceHeight_ = std::max(height, 1);
    glViewport(0, 0, width, height);
    glClear(GL_COLOR_BUFFER_BIT);
    const std::scoped_lock lock(mutex_);
    if (viewer_ == nullptr) return;
    const auto copy = [](void* self, const std::uint32_t* pixels, int pictureWidth, int pictureHeight,
                         const sv_rect* changes, std::size_t count) {
        auto& renderer = *static_cast<PictureRenderer*>(self);
        renderer.picture_.update(pixels, pictureWidth, pictureHeight, changes, count);
        renderer.newPicture_ = false;
    };
    sv_viewer_draw(viewer_, newPicture_, copy, this);
    if (newPicture_) return;  // There is no picture yet.
    drawTexture(picture_, layout.x, layout.y, layout.scale, true);

    if (cursorPixels_.empty()) return;
    if (cursorChanged_) {
        const sv_rect all{0, 0, cursor_.width, cursor_.height};
        pointer_.update(cursorPixels_.data(), cursor_.width, cursor_.height, &all, 1);
        cursorChanged_ = false;
    }
    const float scale = std::max(layout.scale, cursorScale);
    drawTexture(pointer_, layout.x + layout.pointer_x * layout.scale - static_cast<float>(cursor_.hotspot_x) * scale,
                layout.y + layout.pointer_y * layout.scale - static_cast<float>(cursor_.hotspot_y) * scale, scale, false);
}

void PictureRenderer::drawTexture(const Texture& texture, float x, float y, float scale, bool opaque) const {
    const float right = 2 / static_cast<float>(surfaceWidth_);
    const float down = -2 / static_cast<float>(surfaceHeight_);
    glUseProgram(program_);
    glUniform4f(area_, x * right - 1, y * down + 1, static_cast<float>(texture.width()) * scale * right,
                static_cast<float>(texture.height()) * scale * down);
    glUniform1i(opaque_, opaque);
    if (opaque) glDisable(GL_BLEND);
    else glEnable(GL_BLEND);
    texture.bind();
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
}

}  // namespace solidvnc::android
