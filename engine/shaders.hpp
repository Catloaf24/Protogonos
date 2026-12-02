#pragma once
// engine/shaders.hpp — built-in GLSL (desktop OpenGL 3.3, i.e. raylib's default desktop backend).
// Uniform names follow raylib's conventions (mvp, matModel, matNormal, viewPos, colDiffuse, texture0)
// so raylib fills them automatically; everything else is set by the engine.

namespace pro::shaders {

// ---- Lit (Blinn-Phong) ----
inline constexpr const char* litVS = R"GLSL(
#version 330
in vec3 vertexPosition;
in vec2 vertexTexCoord;
in vec3 vertexNormal;
in vec4 vertexColor;

uniform mat4 mvp;
uniform mat4 matModel;
uniform mat4 matNormal;

out vec3 fragPosition;
out vec2 fragTexCoord;
out vec4 fragColor;
out vec3 fragNormal;

void main() {
    fragPosition = vec3(matModel * vec4(vertexPosition, 1.0));
    fragTexCoord = vertexTexCoord;
    fragColor = vertexColor;
    fragNormal = normalize(vec3(matNormal * vec4(vertexNormal, 1.0)));
    gl_Position = mvp * vec4(vertexPosition, 1.0);
}
)GLSL";

inline constexpr const char* litFS = R"GLSL(
#version 330
#define MAX_LIGHTS 8

in vec3 fragPosition;
in vec2 fragTexCoord;
in vec4 fragColor;
in vec3 fragNormal;

struct Light {
    int type;          // 0 directional, 1 point, 2 spot
    vec3 position;
    vec3 direction;    // normalized; directional + spot
    vec3 color;        // already multiplied by nothing: intensity is separate
    float intensity;
    float range;
    float cosInner;
    float cosOuter;
};

uniform sampler2D texture0;
uniform vec4 colDiffuse;
uniform vec3 viewPos;

uniform vec3 ambient;
uniform int lightCount;
uniform Light lights[MAX_LIGHTS];

uniform float specularStrength;
uniform float shininess;
uniform vec3 emissive;
uniform int lit;

out vec4 finalColor;

void main() {
    vec4 base = texture(texture0, fragTexCoord) * colDiffuse * fragColor;

    // No lights in the scene, or an unlit material: flat colour (+ emissive).
    if (lit == 0 || lightCount == 0) {
        finalColor = vec4(base.rgb + emissive, base.a);
        return;
    }

    vec3 N = normalize(fragNormal);
    vec3 V = normalize(viewPos - fragPosition);
    vec3 diffuseSum = vec3(0.0);
    vec3 specSum = vec3(0.0);

    for (int i = 0; i < lightCount; i++) {
        vec3 L;
        float att = 1.0;
        if (lights[i].type == 0) {
            L = normalize(-lights[i].direction);
        } else {
            vec3 d = lights[i].position - fragPosition;
            float dist = length(d);
            L = d / max(dist, 0.0001);
            float r = max(lights[i].range, 0.0001);
            float x = clamp(1.0 - (dist * dist) / (r * r), 0.0, 1.0);
            att = x * x;
            if (lights[i].type == 2) {
                float cd = dot(-L, lights[i].direction);
                att *= clamp((cd - lights[i].cosOuter) / max(lights[i].cosInner - lights[i].cosOuter, 0.0001), 0.0, 1.0);
            }
        }
        float NdotL = max(dot(N, L), 0.0);
        vec3 radiance = lights[i].color * lights[i].intensity * att;
        diffuseSum += radiance * NdotL;
        if (NdotL > 0.0) {
            vec3 H = normalize(L + V);
            specSum += radiance * pow(max(dot(N, H), 0.0), max(shininess, 1.0)) * specularStrength;
        }
    }

    vec3 color = base.rgb * (ambient + diffuseSum) + specSum + emissive;
    finalColor = vec4(color, base.a);
}
)GLSL";

// ---- Post-processing (fragment only; raylib's default vertex shader is used) ----
inline constexpr const char* postHead = R"GLSL(
#version 330
in vec2 fragTexCoord;
in vec4 fragColor;
uniform sampler2D texture0;
uniform vec4 colDiffuse;
uniform vec2 resolution;
uniform float time;
out vec4 finalColor;
)GLSL";

inline constexpr const char* postPixelate = R"GLSL(
uniform float blockSize = 4.0;   // block edge in screen pixels
void main() {
    vec2 px = vec2(max(blockSize, 1.0)) / resolution;
    vec2 uv = (floor(fragTexCoord / px) + 0.5) * px;
    finalColor = texture(texture0, uv) * colDiffuse;
}
)GLSL";

inline constexpr const char* postPosterize = R"GLSL(
uniform float levels = 6.0;      // colour levels per channel (>= 2)
void main() {
    vec4 c = texture(texture0, fragTexCoord) * colDiffuse;
    float n = max(levels, 2.0) - 1.0;
    finalColor = vec4(floor(c.rgb * n + 0.5) / n, c.a);
}
)GLSL";

inline constexpr const char* postVignette = R"GLSL(
uniform float strength = 0.6;    // 0..1 darkness at the corners
uniform float radius = 0.5;      // 0..1 where darkening starts
void main() {
    vec4 c = texture(texture0, fragTexCoord) * colDiffuse;
    float d = length(fragTexCoord - vec2(0.5)) * 1.41421356;
    float v = smoothstep(min(radius, 0.99), 1.0, d);
    finalColor = vec4(c.rgb * (1.0 - v * strength), c.a);
}
)GLSL";

inline constexpr const char* postGrayscale = R"GLSL(
uniform float amount = 1.0;      // 0 = colour, 1 = grayscale
void main() {
    vec4 c = texture(texture0, fragTexCoord) * colDiffuse;
    float g = dot(c.rgb, vec3(0.299, 0.587, 0.114));
    finalColor = vec4(mix(c.rgb, vec3(g), amount), c.a);
}
)GLSL";

inline constexpr const char* postScanlines = R"GLSL(
uniform float intensity = 0.25;  // 0..1
uniform float density = 1.0;     // 1 = alternating pixel rows
void main() {
    vec4 c = texture(texture0, fragTexCoord) * colDiffuse;
    float s = 0.5 + 0.5 * sin(fragTexCoord.y * resolution.y * 3.14159265 * density);
    finalColor = vec4(c.rgb * (1.0 - intensity * (1.0 - s)), c.a);
}
)GLSL";

}  // namespace pro::shaders
