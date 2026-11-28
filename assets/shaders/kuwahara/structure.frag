#version 330 core

in vec2 uvCoord;

uniform sampler2D sourceTexture;
uniform vec2 texelSize;

out vec4 fragColor;

const float Corner = 0.182;
const float Center = 1.0 - 2.0 * Corner;

vec3 sampleColor(float x, float y) {
    return texture(sourceTexture, uvCoord + vec2(x, y) * texelSize).rgb;
}

void main() {
    vec3 gx = Corner * (sampleColor(1.0, -1.0) + sampleColor(1.0, 1.0) - sampleColor(-1.0, -1.0) - sampleColor(-1.0, 1.0))
            + Center * (sampleColor(1.0, 0.0) - sampleColor(-1.0, 0.0));
    vec3 gy = Corner * (sampleColor(-1.0, 1.0) + sampleColor(1.0, 1.0) - sampleColor(-1.0, -1.0) - sampleColor(1.0, -1.0))
            + Center * (sampleColor(0.0, 1.0) - sampleColor(0.0, -1.0));

    fragColor = vec4(dot(gx, gx), dot(gy, gy), dot(gx, gy), 1.0);
}
