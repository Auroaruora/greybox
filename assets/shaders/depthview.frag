#version 330 core

in vec2 uvCoord;

uniform sampler2D sourceTexture;
uniform sampler2D sceneDepth;
uniform int mode;
uniform float nearPlane;
uniform float farPlane;
uniform float range;

out vec4 fragColor;

float toMeters(float depth) {
    return nearPlane * farPlane / (farPlane - depth * (farPlane - nearPlane));
}

void main() {
    float depth = texture(sceneDepth, uvCoord).r;
    float grey = mode == 0 ? depth : toMeters(depth) / range;
    fragColor = vec4(vec3(grey), texture(sourceTexture, uvCoord).a);
}
