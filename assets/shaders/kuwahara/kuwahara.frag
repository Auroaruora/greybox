#version 330 core

in vec2 uvCoord;

uniform sampler2D sourceTexture;
uniform sampler2D structureTexture;
uniform vec2 texelSize;
uniform float radius;
uniform float sharpness;
uniform float alignment;

out vec4 fragColor;

const int Sectors = 8;
const float Pi = 3.14159265;
const float EnvelopeAngle = 1.5 * Pi / float(Sectors);
const float MaxStretch = 3.0;

void getEllipse(out mat2 shape, out ivec2 reach) {
    vec3 tensor = texture(structureTexture, uvCoord).xyz;
    float e = tensor.x;
    float g = tensor.y;
    float f = tensor.z;
    float root = sqrt((e - g) * (e - g) + 4.0 * f * f);
    float major = 0.5 * (e + g + root);
    float minor = 0.5 * (e + g - root);

    vec2 direction = vec2(major - e, -f);
    direction = length(direction) > 0.0 ? normalize(direction) : vec2(0.0, 1.0);
    float anisotropy = major + minor > 0.0 ? (major - minor) / (major + minor) : 0.0;

    float factor = clamp((alignment + anisotropy) / max(alignment, 0.0001), 1.0, MaxStretch);
    float a = radius * factor;
    float b = radius / factor;
    float c = direction.x;
    float s = direction.y;
    shape = mat2(1.0 / a, 0.0, 0.0, 1.0 / b) * mat2(c, -s, s, c);
    reach = ivec2(ceil(sqrt(a * a * c * c + b * b * s * s)), ceil(sqrt(a * a * s * s + b * b * c * c)));
}

void addWeights(vec2 v, float zeta, float eta, inout float weights[Sectors], int first) {
    float across = zeta - eta * v.x * v.x;
    float along = zeta - eta * v.y * v.y;
    float z = max(0.0, v.y + across);
    weights[first] = z * z;
    z = max(0.0, -v.x + along);
    weights[first + 2] = z * z;
    z = max(0.0, -v.y + across);
    weights[first + 4] = z * z;
    z = max(0.0, v.x + along);
    weights[first + 6] = z * z;
}

void main() {
    vec3 center = texture(sourceTexture, uvCoord).rgb;
    if (radius <= 0.0) {
        fragColor = vec4(center, 1.0);
        return;
    }
    mat2 shape;
    ivec2 reach;
    getEllipse(shape, reach);

    float zeta = 2.0 / radius;
    float eta = (zeta + cos(EnvelopeAngle)) / (sin(EnvelopeAngle) * sin(EnvelopeAngle));

    float centerWeight = 1.0 / float(Sectors);
    vec4 means[Sectors];
    vec3 squares[Sectors];
    for (int k = 0; k < Sectors; k++) {
        means[k] = vec4(center * centerWeight, centerWeight);
        squares[k] = center * center * centerWeight;
    }

    for (int y = 0; y <= reach.y; y++) {
        for (int x = -reach.x; x <= reach.x; x++) {
            if (y == 0 && x <= 0) {
                continue;
            }
            vec2 v = shape * vec2(x, y);
            float distance = dot(v, v);
            if (distance > 1.0) {
                continue;
            }
            float weights[Sectors];
            addWeights(v, zeta, eta, weights, 0);
            addWeights(0.70710678 * vec2(v.x - v.y, v.x + v.y), zeta, eta, weights, 1);
            float sum = 0.0;
            for (int k = 0; k < Sectors; k++) {
                sum += weights[k];
            }
            float falloff = exp(-Pi * distance) / max(sum, 0.0001);

            vec2 offset = vec2(x, y) * texelSize;
            vec3 colorA = texture(sourceTexture, uvCoord + offset).rgb;
            vec3 colorB = texture(sourceTexture, uvCoord - offset).rgb;
            for (int k = 0; k < Sectors; k++) {
                float wA = weights[k] * falloff;
                float wB = weights[(k + 4) % Sectors] * falloff;
                means[k] += vec4(colorA * wA + colorB * wB, wA + wB);
                squares[k] += colorA * colorA * wA + colorB * colorB * wB;
            }
        }
    }

    vec3 result = vec3(0.0);
    float total = 0.0;
    for (int k = 0; k < Sectors; k++) {
        vec3 mean = means[k].rgb / means[k].w;
        vec3 variance = abs(squares[k] / means[k].w - mean * mean);
        float deviation = dot(sqrt(variance), vec3(1.0));
        float w = 1.0 / pow(max(0.02, deviation), sharpness);
        result += mean * w;
        total += w;
    }
    fragColor = vec4(result / total, 1.0);
}
