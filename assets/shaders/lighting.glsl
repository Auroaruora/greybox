const int MAX_LIGHTS = 8;
const int LIGHT_POINT = 0;
const int LIGHT_DIRECTIONAL = 1;
const int LIGHT_SPOT = 2;

struct Light {
    int type;
    vec3 color;
    vec3 pos;
    vec3 dir;
    vec3 function;
    float angle;
    float penumbra;
};

uniform int lightCount;
uniform Light lights[MAX_LIGHTS];

float attenuation(Light light, float distance) {
    float denom = light.function.x
                + light.function.y * distance
                + light.function.z * distance * distance;
    if (denom <= 0.0) {
        return 1.0;
    }
    return 1.0 / max(denom, 0.0001);
}

float spotFalloff(Light light, vec3 lightToPoint) {
    float outer = light.angle;
    float inner = light.angle - light.penumbra;
    float x = acos(clamp(dot(lightToPoint, normalize(light.dir)), -1.0, 1.0));

    if (x <= inner) {
        return 1.0;
    }
    if (x >= outer) {
        return 0.0;
    }
    float t = (x - inner) / (outer - inner);
    return 1.0 - (-2.0 * t * t * t + 3.0 * t * t);
}

vec3 directionToLight(Light light, vec3 position) {
    if (light.type == LIGHT_DIRECTIONAL) {
        return -normalize(light.dir);
    }
    return normalize(light.pos - position);
}

vec3 intensityAt(Light light, vec3 L, vec3 position) {
    float distance = length(light.pos - position);

    switch (light.type) {
    case LIGHT_DIRECTIONAL:
        return light.color;
    case LIGHT_POINT:
        return light.color * attenuation(light, distance);
    case LIGHT_SPOT:
        return light.color * attenuation(light, distance) * spotFalloff(light, -L);
    }
    return vec3(0.0);
}

const int MAX_SHADOW_VIEWS = 16;

uniform sampler2DArray shadowMaps;
uniform mat4 lightSpaceMatrices[MAX_SHADOW_VIEWS];
uniform int shadowFirstView[MAX_LIGHTS];
uniform vec2 shadowClip[MAX_LIGHTS];
uniform float shadowTexel[MAX_LIGHTS];
uniform float shadowBias;
uniform int shadowSoftness;

// A point light has six views: +x -x +y -y +z -z.
int shadowFace(vec3 fromLight) {
    vec3 a = abs(fromLight);
    if (a.x >= a.y && a.x >= a.z) {
        return fromLight.x > 0.0 ? 0 : 1;
    }
    if (a.y >= a.z) {
        return fromLight.y > 0.0 ? 2 : 3;
    }
    return fromLight.z > 0.0 ? 4 : 5;
}

// A stored depth (0 to 1) as a distance in front of the light.
float shadowDistance(float depth, vec2 clip, bool isBox) {
    if (isBox) {
        return mix(clip.x, clip.y, depth);
    }
    return clip.x * clip.y / (clip.y - depth * (clip.y - clip.x));
}

// 1: the light reaches the point. 0: something is in the way.
// N is the normal of the real surface, L points from the surface to the light.
float shadowVisibility(int index, Light light, vec3 position, vec3 N, vec3 L) {
    int view = shadowFirstView[index];
    if (view < 0) {
        return 1.0;
    }
    if (light.type == LIGHT_POINT) {
        view += shadowFace(position - light.pos);
    }

    vec4 seen = lightSpaceMatrices[view] * vec4(position, 1.0);
    if (seen.w <= 0.0) {
        return 1.0;
    }
    vec3 p = seen.xyz / seen.w * 0.5 + 0.5;
    if (p.z > 1.0) {
        return 1.0;
    }

    bool isBox = light.type == LIGHT_DIRECTIONAL;
    vec2 clip = shadowClip[index];
    float current = shadowDistance(p.z, clip, isBox);

    // The bias in scene units: texels x the size of a texel x the slope of the surface x the reach of the filter.
    float texelSize = isBox ? shadowTexel[index] : shadowTexel[index] * current;
    float facing = max(dot(N, L), 0.001);
    float slope = clamp(sqrt(max(1.0 - facing * facing, 0.0)) / facing, 1.0, 10.0);
    float bias = shadowBias * texelSize * slope * (float(shadowSoftness) + 1.0);

    vec2 texel = 1.0 / vec2(textureSize(shadowMaps, 0).xy);
    float lit = 0.0;
    for (int x = -shadowSoftness; x <= shadowSoftness; x++) {
        for (int y = -shadowSoftness; y <= shadowSoftness; y++) {
            float stored = texture(shadowMaps, vec3(p.xy + vec2(x, y) * texel, float(view))).r;
            if (current - bias <= shadowDistance(stored, clip, isBox)) {
                lit += 1.0;
            }
        }
    }
    float side = float(2 * shadowSoftness + 1);
    return lit / (side * side);
}
