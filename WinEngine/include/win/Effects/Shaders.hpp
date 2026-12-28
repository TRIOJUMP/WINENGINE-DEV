// win/Effects/Shaders.hpp
#pragma once
#include <SFML/Graphics.hpp>
#include <algorithm>
#include <string>

namespace win {
namespace Effects {
namespace Shaders {

// =========================================================
// QUALITÉ SHADERS & HELPERS SFML 3 (GLSL 120 COMPATIBLE)
// =========================================================
enum class ShaderQuality {
    Low,
    Medium,
    High,
    Ultra
};

inline float qualityToScale(ShaderQuality q) {
    switch (q) {
        case ShaderQuality::Low:    return 0.50f;
        case ShaderQuality::Medium: return 0.75f;
        case ShaderQuality::High:   return 1.00f;
        case ShaderQuality::Ultra:  return 1.50f;
    }
    return 1.00f;
}

inline int qualityToBlurSamples(ShaderQuality q) {
    switch (q) {
        case ShaderQuality::Low:    return 3;
        case ShaderQuality::Medium: return 5;
        case ShaderQuality::High:   return 9;
        case ShaderQuality::Ultra:  return 13;
    }
    return 9;
}

inline bool loadFragment(sf::Shader& shader, const std::string& frag) {
    if (!sf::Shader::isAvailable()) return false;
    return shader.loadFromMemory(frag, sf::Shader::Type::Fragment);
}

inline bool loadPair(sf::Shader& shader, const std::string& vert, const std::string& frag) {
    if (!sf::Shader::isAvailable()) return false;
    return shader.loadFromMemory(vert, frag);
}

inline const std::string HASH_FN = R"(
float hash(vec2 p) {
    return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453123);
}
vec2 hash2(vec2 p) {
    return vec2(hash(p), hash(p + vec2(17.3, 91.1)));
}
)";

// =========================================================
// VERTEX PASSTHROUGH (Compatible SFML 3 / OpenGL 2.1+)
// =========================================================
inline const std::string VERTEX_PASSTHROUGH = R"(
#version 120
varying vec2 vTexCoord;
varying vec4 vColor;

void main() {
    gl_Position = gl_ModelViewProjectionMatrix * gl_Vertex;
    gl_TexCoord[0] = gl_TextureMatrix[0] * gl_MultiTexCoord0;
    vTexCoord = gl_TexCoord[0].xy;
    vColor = gl_Color;
}
)";

// =========================================================
// SHAKE
// =========================================================
inline const std::string SHAKE = R"(
#version 120
uniform sampler2D u_texture;
uniform float u_progress;
uniform float u_intensity;
uniform float u_time;

void main() {
    vec2 uv = gl_TexCoord[0].xy;
    float decay = 1.0 - u_progress;
    vec2 offset = vec2(
        sin(u_time * 55.0) * 0.004,
        cos(u_time * 47.0) * 0.004
    ) * u_intensity * decay;

    gl_FragColor = texture2D(u_texture, clamp(uv + offset, vec2(0.001), vec2(0.999))) * gl_Color;
}
)";

// =========================================================
// FLASH
// =========================================================
inline const std::string FLASH = R"(
#version 120
uniform sampler2D u_texture;
uniform float u_progress;
uniform vec4 u_color;

void main() {
    vec2 uv = gl_TexCoord[0].xy;
    vec4 base = texture2D(u_texture, uv);
    float amount = 1.0 - u_progress;
    gl_FragColor = mix(base, vec4(u_color.rgb, base.a), clamp(amount * u_color.a, 0.0, 1.0));
}
)";

// =========================================================
// HIT_FLASH (Flash blanc/coloré sur sprite lors d'un impact)
// =========================================================
inline const std::string HIT_FLASH = R"(
#version 120
uniform sampler2D u_texture;
uniform float u_intensity;
uniform vec4 u_color;

void main() {
    vec2 uv = gl_TexCoord[0].xy;
    vec4 base = texture2D(u_texture, uv) * gl_Color;
    vec3 mixed = mix(base.rgb, u_color.rgb, clamp(u_intensity, 0.0, 1.0));
    gl_FragColor = vec4(mixed, base.a);
}
)";

// =========================================================
// CHROMATIC
// =========================================================
inline const std::string CHROMATIC = R"(
#version 120
uniform sampler2D u_texture;
uniform float u_progress;
uniform float u_intensity;

void main() {
    vec2 uv = gl_TexCoord[0].xy;
    float amount = u_intensity * 0.01 * (1.0 - u_progress);
    vec2 dir = uv - vec2(0.5);

    float r = texture2D(u_texture, clamp(uv - dir * amount, vec2(0.001), vec2(0.999))).r;
    float g = texture2D(u_texture, uv).g;
    float b = texture2D(u_texture, clamp(uv + dir * amount, vec2(0.001), vec2(0.999))).b;
    float a = texture2D(u_texture, uv).a;

    gl_FragColor = vec4(r, g, b, a) * gl_Color;
}
)";

// =========================================================
// PIXELATE
// =========================================================
inline const std::string PIXELATE = R"(
#version 120
uniform sampler2D u_texture;
uniform float u_intensity;
uniform float u_progress;
uniform vec2 u_resolution;

void main() {
    vec2 uv = gl_TexCoord[0].xy;
    vec2 res = max(u_resolution, vec2(1.0));
    float size = mix(1.0, max(u_intensity, 1.0), 1.0 - u_progress);
    vec2 blockSize = size / res;
    vec2 snapped = floor(uv / blockSize) * blockSize + blockSize * 0.5;
    gl_FragColor = texture2D(u_texture, clamp(snapped, vec2(0.001), vec2(0.999))) * gl_Color;
}
)";

// =========================================================
// VIGNETTE
// =========================================================
inline const std::string VIGNETTE = R"(
#version 120
uniform sampler2D u_texture;
uniform float u_intensity;
uniform float u_progress;

void main() {
    vec2 uv = gl_TexCoord[0].xy;
    vec4 base = texture2D(u_texture, uv);
    float dist = distance(uv, vec2(0.5));
    float vig = smoothstep(0.2, 0.75, dist) * clamp(u_intensity, 0.0, 1.0) * (1.0 - u_progress);
    gl_FragColor = vec4(base.rgb * (1.0 - vig), base.a) * gl_Color;
}
)";

// =========================================================
// GAUSSIAN_BLUR
// =========================================================
inline const std::string GAUSSIAN_BLUR = R"(
#version 120
uniform sampler2D u_texture;
uniform vec2 u_direction;
uniform float u_intensity;
uniform vec2 u_resolution;

void main() {
    vec2 uv = gl_TexCoord[0].xy;
    vec2 texSize = max(u_resolution, vec2(1.0));
    vec2 texelStep = (u_direction / texSize) * u_intensity;

    float w0 = 0.227027;
    float w1 = 0.1945946;
    float w2 = 0.1216216;
    float w3 = 0.054054;
    float w4 = 0.016216;

    vec4 result = texture2D(u_texture, uv) * w0;
    result += texture2D(u_texture, clamp(uv + texelStep * 1.0, vec2(0.001), vec2(0.999))) * w1;
    result += texture2D(u_texture, clamp(uv - texelStep * 1.0, vec2(0.001), vec2(0.999))) * w1;
    result += texture2D(u_texture, clamp(uv + texelStep * 2.0, vec2(0.001), vec2(0.999))) * w2;
    result += texture2D(u_texture, clamp(uv - texelStep * 2.0, vec2(0.001), vec2(0.999))) * w2;
    result += texture2D(u_texture, clamp(uv + texelStep * 3.0, vec2(0.001), vec2(0.999))) * w3;
    result += texture2D(u_texture, clamp(uv - texelStep * 3.0, vec2(0.001), vec2(0.999))) * w3;
    result += texture2D(u_texture, clamp(uv + texelStep * 4.0, vec2(0.001), vec2(0.999))) * w4;
    result += texture2D(u_texture, clamp(uv - texelStep * 4.0, vec2(0.001), vec2(0.999))) * w4;

    gl_FragColor = result * gl_Color;
}
)";

// =========================================================
// BLOOM_COMBINE
// =========================================================
inline const std::string BLOOM_COMBINE = R"(
#version 120
uniform sampler2D u_texture;
uniform sampler2D u_mask;
uniform float u_intensity;

void main() {
    vec2 uv = gl_TexCoord[0].xy;
    vec4 base = texture2D(u_texture, uv);
    vec4 glow = texture2D(u_mask, uv);
    gl_FragColor = vec4(base.rgb + glow.rgb * u_intensity, base.a) * gl_Color;
}
)";

// =========================================================
// BLOOM_THRESHOLD
// =========================================================
inline const std::string BLOOM_THRESHOLD = R"(
#version 120
uniform sampler2D u_texture;
uniform float u_intensity;
uniform float u_progress;

void main() {
    vec2 uv = gl_TexCoord[0].xy;
    vec4 c = texture2D(u_texture, uv);
    float brightness = dot(c.rgb, vec3(0.2126, 0.7152, 0.0722));
    gl_FragColor = (brightness > u_intensity) ? c : vec4(0.0, 0.0, 0.0, c.a);
}
)";

// =========================================================
// GLOW (Lueur sprite/particule)
// =========================================================
inline const std::string GLOW = R"(
#version 120
uniform sampler2D u_texture;
uniform float u_intensity;

void main() {
    vec2 uv = gl_TexCoord[0].xy;
    vec4 c = texture2D(u_texture, uv) * gl_Color;
    gl_FragColor = vec4(c.rgb * (1.0 + u_intensity), c.a);
}
)";

// =========================================================
// OUTLINE (Contour sprite)
// =========================================================
inline const std::string OUTLINE = R"(
#version 120
uniform sampler2D u_texture;
uniform vec2 u_resolution;
uniform float u_thickness;
uniform vec4 u_color;

void main() {
    vec2 uv = gl_TexCoord[0].xy;
    vec4 center = texture2D(u_texture, uv) * gl_Color;
    if (center.a > 0.1) {
        gl_FragColor = center;
        return;
    }
    vec2 stepUv = u_thickness / max(u_resolution, vec2(1.0));
    float a = 0.0;
    a = max(a, texture2D(u_texture, uv + vec2( stepUv.x,  0.0)).a);
    a = max(a, texture2D(u_texture, uv + vec2(-stepUv.x,  0.0)).a);
    a = max(a, texture2D(u_texture, uv + vec2( 0.0,  stepUv.y)).a);
    a = max(a, texture2D(u_texture, uv + vec2( 0.0, -stepUv.y)).a);
    a = max(a, texture2D(u_texture, uv + vec2( stepUv.x,  stepUv.y) * 0.75).a);
    a = max(a, texture2D(u_texture, uv + vec2(-stepUv.x,  stepUv.y) * 0.75).a);
    a = max(a, texture2D(u_texture, uv + vec2( stepUv.x, -stepUv.y) * 0.75).a);
    a = max(a, texture2D(u_texture, uv + vec2(-stepUv.x, -stepUv.y) * 0.75).a);
    gl_FragColor = (a > 0.1) ? u_color : vec4(0.0);
}
)";

// =========================================================
// DISSOLVE
// =========================================================
inline const std::string DISSOLVE = R"(
#version 120
uniform sampler2D u_texture;
uniform sampler2D u_mask;
uniform float u_progress;
uniform float u_intensity;
uniform vec4 u_color;

void main() {
    vec2 uv = gl_TexCoord[0].xy;
    vec4 base = texture2D(u_texture, uv) * gl_Color;
    float noise = texture2D(u_mask, uv).r;

    float edge = u_intensity > 0.0 ? u_intensity : 0.05;
    float diff = noise - u_progress;

    if (diff < 0.0) discard;

    float edgeGlow = smoothstep(0.0, edge, diff);
    vec3 col = mix(u_color.rgb, base.rgb, edgeGlow);

    gl_FragColor = vec4(col, base.a);
}
)";

// =========================================================
// SHATTER
// =========================================================
inline const std::string SHATTER = std::string("#version 120\n") + R"(
uniform sampler2D u_texture;
uniform float u_progress;
uniform float u_intensity;
uniform vec2 u_origin;
)" + HASH_FN + R"(
void main() {
    vec2 uv = gl_TexCoord[0].xy;
    float cellCount = 14.0;
    vec2 cellUV = uv * cellCount;
    vec2 cellId = floor(cellUV);

    vec2 cellCenter = cellId + 0.5 + (hash2(cellId) - 0.5) * 0.6;
    vec2 cellCenterUV = cellCenter / cellCount;
    vec2 dirFromOrigin = normalize(cellCenterUV - u_origin + 0.0001);
    float distFromOrigin = distance(cellCenterUV, u_origin);

    float randDelay = hash(cellId) * 0.3;
    float localProgress = clamp((u_progress - randDelay) / (1.0 - randDelay), 0.0, 1.0);

    float speed = (0.5 + hash(cellId + 3.1)) * u_intensity;
    vec2 offset = dirFromOrigin * localProgress * localProgress * speed * (0.3 + distFromOrigin);

    float angle = (hash(cellId + 7.7) - 0.5) * localProgress * 2.0;
    vec2 local = fract(cellUV) - 0.5;
    float c = cos(angle), s = sin(angle);
    local = mat2(c, -s, s, c) * local;

    vec2 sampleUV = (cellId + 0.5 + local) / cellCount - offset;
    float fade = 1.0 - smoothstep(0.7, 1.0, localProgress);

    if (sampleUV.x < 0.0 || sampleUV.x > 1.0 || sampleUV.y < 0.0 || sampleUV.y > 1.0) {
        gl_FragColor = vec4(0.0);
        return;
    }

    vec4 col = texture2D(u_texture, sampleUV);
    vec2 edgeDist = abs(fract(cellUV) - 0.5);
    float crack = smoothstep(0.48, 0.5, max(edgeDist.x, edgeDist.y)) * (1.0 - localProgress);
    col.rgb = mix(col.rgb, vec3(0.0), crack * 0.6);
    gl_FragColor = vec4(col.rgb, col.a * fade) * gl_Color;
}
)";

// =========================================================
// PIXEL_EXPLOSION
// =========================================================
inline const std::string PIXEL_EXPLOSION = std::string("#version 120\n") + R"(
uniform sampler2D u_texture;
uniform float u_progress;
uniform float u_intensity;
uniform vec2 u_origin;
)" + HASH_FN + R"(
void main() {
    vec2 uv = gl_TexCoord[0].xy;
    float gridSize = 24.0;
    vec2 blockId = floor(uv * gridSize);
    vec2 blockCenter = (blockId + 0.5) / gridSize;

    vec2 dir = normalize(blockCenter - u_origin + 0.0001);
    float dist = distance(blockCenter, u_origin);
    float rnd = hash(blockId);

    float delay = dist * 0.15;
    float localProgress = clamp((u_progress * (1.0 + delay) - delay), 0.0, 1.0);

    vec2 offset = dir * localProgress * localProgress * u_intensity * (0.4 + rnd);
    vec4 col = texture2D(u_texture, clamp(blockCenter - offset, vec2(0.001), vec2(0.999)));

    float shrink = 1.0 - localProgress * 0.6;
    vec2 localInBlock = fract(uv * gridSize) - 0.5;
    float inBounds = step(length(localInBlock), shrink * 0.9);
    float fade = 1.0 - smoothstep(0.6, 1.0, localProgress);

    gl_FragColor = vec4(col.rgb, col.a * fade * inBounds) * gl_Color;
}
)";

// =========================================================
// RIPPLE & SHOCKWAVE
// =========================================================
inline const std::string RIPPLE = R"(
#version 120
uniform sampler2D u_texture;
uniform float u_progress;
uniform float u_intensity;
uniform vec2 u_origin;

void main() {
    vec2 uv = gl_TexCoord[0].xy;
    float dist = distance(uv, u_origin);
    float wave = sin(dist * 40.0 - u_progress * 15.0) * u_intensity * 0.01;
    wave *= (1.0 - u_progress);

    vec2 dir = normalize(uv - u_origin + 0.0001);
    gl_FragColor = texture2D(u_texture, clamp(uv + dir * wave, vec2(0.001), vec2(0.999))) * gl_Color;
}
)";

inline const std::string SHOCKWAVE = R"(
#version 120
uniform sampler2D u_texture;
uniform float u_progress;
uniform float u_intensity;
uniform vec2 u_origin;

void main() {
    vec2 uv = gl_TexCoord[0].xy;
    float dist = distance(uv, u_origin);
    float radius = u_progress * 0.85;
    float band = exp(-pow((dist - radius) * 18.0, 2.0));
    vec2 dir = normalize(uv - u_origin + 0.0001);
    vec2 offset = dir * band * u_intensity * 0.03 * (1.0 - u_progress);
    gl_FragColor = texture2D(u_texture, clamp(uv - offset, vec2(0.001), vec2(0.999))) * gl_Color;
}
)";

// =========================================================
// WATER_WAVE
// =========================================================
inline const std::string WATER_WAVE = R"(
#version 120
uniform sampler2D u_texture;
uniform float u_time;
uniform float u_intensity;

void main() {
    vec2 uv = gl_TexCoord[0].xy;
    float dx = sin(uv.y * 24.0 + u_time * 3.5) * 0.004 * u_intensity;
    float dy = cos(uv.x * 18.0 + u_time * 2.7) * 0.003 * u_intensity;
    gl_FragColor = texture2D(u_texture, clamp(uv + vec2(dx, dy), vec2(0.001), vec2(0.999))) * gl_Color;
}
)";

// =========================================================
// CRT (Scanlines rétro)
// =========================================================
inline const std::string CRT = R"(
#version 120
uniform sampler2D u_texture;
uniform vec2 u_resolution;
uniform float u_intensity;

void main() {
    vec2 uv = gl_TexCoord[0].xy;
    vec4 base = texture2D(u_texture, uv);
    float scan = sin(uv.y * max(u_resolution.y, 1.0) * 1.5) * 0.5 + 0.5;
    float factor = 1.0 - (1.0 - scan) * 0.25 * clamp(u_intensity, 0.0, 2.0);
    gl_FragColor = vec4(base.rgb * factor, base.a) * gl_Color;
}
)";

// =========================================================
// GRAYSCALE / SEPIA / INVERT / RADIAL_BLUR
// =========================================================
inline const std::string GRAYSCALE = R"(
#version 120
uniform sampler2D u_texture;
uniform float u_intensity;
uniform float u_progress;

void main() {
    vec2 uv = gl_TexCoord[0].xy;
    vec4 c = texture2D(u_texture, uv);
    float gray = dot(c.rgb, vec3(0.299, 0.587, 0.114));
    gl_FragColor = vec4(mix(c.rgb, vec3(gray), u_intensity * (1.0 - u_progress)), c.a) * gl_Color;
}
)";

inline const std::string SEPIA = R"(
#version 120
uniform sampler2D u_texture;
uniform float u_intensity;
uniform float u_progress;

void main() {
    vec2 uv = gl_TexCoord[0].xy;
    vec4 c = texture2D(u_texture, uv);
    vec3 sepia = vec3(
        dot(c.rgb, vec3(0.393, 0.769, 0.189)),
        dot(c.rgb, vec3(0.349, 0.686, 0.168)),
        dot(c.rgb, vec3(0.272, 0.534, 0.131))
    );
    gl_FragColor = vec4(mix(c.rgb, sepia, u_intensity * (1.0 - u_progress)), c.a) * gl_Color;
}
)";

inline const std::string INVERT = R"(
#version 120
uniform sampler2D u_texture;
uniform float u_intensity;
uniform float u_progress;

void main() {
    vec2 uv = gl_TexCoord[0].xy;
    vec4 c = texture2D(u_texture, uv);
    gl_FragColor = vec4(mix(c.rgb, 1.0 - c.rgb, u_intensity * (1.0 - u_progress)), c.a) * gl_Color;
}
)";

inline const std::string RADIAL_BLUR = R"(
#version 120
uniform sampler2D u_texture;
uniform float u_intensity;
uniform float u_progress;
uniform vec2 u_origin;

void main() {
    vec2 uv = gl_TexCoord[0].xy;
    vec2 dir = u_origin - uv;
    vec4 result = vec4(0.0);
    const int SAMPLES = 8;

    for (int i = 0; i < SAMPLES; i++) {
        float t = float(i) / float(SAMPLES) * u_intensity * (1.0 - u_progress) * 0.04;
        result += texture2D(u_texture, clamp(uv + dir * t, vec2(0.001), vec2(0.999)));
    }
    gl_FragColor = (result / float(SAMPLES)) * gl_Color;
}
)";

} // namespace Shaders
} // namespace Effects
} // namespace win