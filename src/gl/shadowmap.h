#pragma once

#ifdef __APPLE__
#define GL_SILENCE_DEPRECATION
#endif
#include <GL/glew.h>

class ShadowMap {
public:
    ShadowMap() = default;
    ShadowMap(const ShadowMap &) = delete;
    ShadowMap &operator=(const ShadowMap &) = delete;

    void create(int resolution, int layers);
    void bindLayer(int layer) const;
    void unbind() const;
    void bindTexture(int slot) const;
    void unbindTexture(int slot) const;
    void cleanup();

    bool isValid() const;
    int getResolution() const;
    int getLayers() const;

private:
    GLuint m_fbo = 0;
    GLuint m_texture = 0;
    int m_resolution = 0;
    int m_layers = 0;
};
