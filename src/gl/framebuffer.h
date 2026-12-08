#pragma once

#include "gl/texture2d.h"

enum class DepthMode {
    None,
    Renderbuffer,
    Texture,
};

class Framebuffer {
public:
    Framebuffer() = default;
    Framebuffer(const Framebuffer &) = delete;
    Framebuffer &operator=(const Framebuffer &) = delete;

    void create(int width, int height, TextureFormat format = TextureFormat::Rgba8, bool hasDepth = false);
    void create(int width, int height, DepthMode depth, TextureFormat format = TextureFormat::Rgba8);
    void bind() const;
    void unbind() const;
    void cleanup();

    bool isValid() const;
    int getWidth() const;
    int getHeight() const;
    const Texture2D &getTexture() const;
    const Texture2D &getDepthTexture() const;

private:
    GLuint m_fbo = 0;
    Texture2D m_texture;
    Texture2D m_depthTexture;
    GLuint m_renderbuffer = 0;
};
