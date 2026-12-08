#version 330 core

in vec2 uvCoord;

uniform sampler2D sourceTexture;
uniform sampler2DArray shadowMaps;
uniform int layer;
uniform vec2 clip;
uniform bool isBox;

out vec4 fragColor;

// One layer of the shadow map as its light sees the scene: near is dark, far is light.
void main() {
    vec4 source = texture(sourceTexture, uvCoord);
    if (layer < 0) {
        fragColor = source;
        return;
    }

    float depth = texture(shadowMaps, vec3(uvCoord, float(layer))).r;
    float distance = isBox ? mix(clip.x, clip.y, depth)
                           : clip.x * clip.y / (clip.y - depth * (clip.y - clip.x));
    fragColor = vec4(vec3(distance / clip.y), source.a);
}
