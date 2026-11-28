#version 330 core

in vec2 uvCoord;

uniform sampler2D sourceTexture;
uniform vec2 sourceTexel;
uniform int scale;

out vec4 fragColor;

void main() {
    int taps = max(scale / 2, 1);
    vec3 sum = vec3(0.0);
    for (int y = 0; y < taps; y++) {
        for (int x = 0; x < taps; x++) {
            vec2 offset = vec2(2 * x - (taps - 1), 2 * y - (taps - 1));
            sum += texture(sourceTexture, uvCoord + offset * sourceTexel).rgb;
        }
    }
    fragColor = vec4(sum / float(taps * taps), 1.0);
}
