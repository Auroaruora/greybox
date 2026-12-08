#version 330 core

in vec2 uvCoord;

uniform sampler2D sourceTexture;
uniform sampler2D sceneDepth;
uniform mat4 inverseViewProjection;
uniform vec3 cameraPos;
uniform int mode;
uniform vec3 color;
uniform float density;
uniform float start;
uniform float end;
uniform float falloff;
uniform float baseHeight;

out vec4 fragColor;

const int FOG_LINEAR = 0;
const int FOG_EXPONENTIAL = 1;
const int FOG_SQUARED = 2;
const float Infinity = 1.0e9;
const float MaxExponent = 60.0;

vec3 worldAt(vec2 uv, float depth) {
    vec4 point = inverseViewProjection * vec4(vec3(uv, depth) * 2.0 - 1.0, 1.0);
    return point.xyz / point.w;
}

// The fog between the camera and a point, when the density falls off with height:
// density * exp(-falloff * (y - baseHeight)), summed along the ray.
float fogAlong(float dist, vec3 direction) {
    float atCamera = density * exp(clamp(-falloff * (cameraPos.y - baseHeight), -MaxExponent, MaxExponent));
    float k = falloff * direction.y;
    float path = dist;
    if (abs(k) > 1.0e-5) {
        path = (1.0 - exp(clamp(-dist * k, -MaxExponent, MaxExponent))) / k;
    }
    return atCamera * path;
}

// 1 shows the surface as it is, 0 shows only fog.
float visibility(float dist, vec3 direction) {
    if (mode == FOG_LINEAR) {
        return clamp((end - dist) / max(end - start, 0.0001), 0.0, 1.0);
    }
    if (mode == FOG_EXPONENTIAL) {
        return exp(-density * dist);
    }
    if (mode == FOG_SQUARED) {
        return exp(-pow(density * dist, 2.0));
    }
    return exp(-fogAlong(dist, direction));
}

void main() {
    vec4 scene = texture(sourceTexture, uvCoord);
    float depth = texture(sceneDepth, uvCoord).r;
    vec3 toPoint = worldAt(uvCoord, depth) - cameraPos;
    float dist = depth >= 1.0 ? Infinity : length(toPoint);
    float f = visibility(dist, normalize(toPoint));
    fragColor = vec4(mix(color, scene.rgb, f), scene.a);
}
