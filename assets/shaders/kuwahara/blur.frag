#version 330 core

in vec2 uvCoord;

uniform sampler2D sourceTexture;
uniform vec2 texelStep;
uniform float smoothing;

out vec4 fragColor;

void main() {
    if (smoothing <= 0.0) {
        fragColor = texture(sourceTexture, uvCoord);
        return;
    }
    int reach = int(ceil(2.0 * smoothing));
    vec3 sum = vec3(0.0);
    float total = 0.0;
    for (int i = -reach; i <= reach; i++) {
        float weight = exp(-float(i * i) / (2.0 * smoothing * smoothing));
        sum += weight * texture(sourceTexture, uvCoord + float(i) * texelStep).rgb;
        total += weight;
    }
    fragColor = vec4(sum / total, 1.0);
}
