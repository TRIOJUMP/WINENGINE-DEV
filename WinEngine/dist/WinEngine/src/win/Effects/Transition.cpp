#include <win/Effects/Transition.hpp>
#include <win/Audio/AudioManager.hpp>
#include <cmath>
#include <cstdlib>
#include <algorithm>
#include <chrono>

namespace win {
namespace Effects {

// =========================================================
// EASING
// =========================================================
float Transition::ease(float t, EasingType type) const {
    t = std::max(0.f, std::min(1.f, t));
    switch (type) {
        case EasingType::Linear: return t;
        case EasingType::QuadIn: return t * t;
        case EasingType::QuadOut: return t * (2.f - t);
        case EasingType::QuadInOut:
            if (t < 0.5f) return 2.f * t * t;
            return -1.f + (4.f - 2.f * t) * t;
        case EasingType::CubicIn: return t * t * t;
        case EasingType::CubicOut: {
            float t1 = t - 1.f;
            return t1 * t1 * t1 + 1.f;
        }
        case EasingType::CubicInOut: {
            if (t < 0.5f) return 4.f * t * t * t;
            float t1 = t - 1.f;
            return t1 * (2.f * t - 2.f) * (2.f * t - 2.f) + 1.f;
        }
        case EasingType::SineIn: return 1.f - std::cos(t * 3.14159265f / 2.f);
        case EasingType::SineOut: return std::sin(t * 3.14159265f / 2.f);
        case EasingType::SineInOut: return (1.f - std::cos(3.14159265f * t)) / 2.f;
        case EasingType::BackIn: return t * t * ((1.70158f + 1.f) * t - 1.70158f);
        case EasingType::BackOut: {
            float t1 = t - 1.f;
            return t1 * t1 * ((1.70158f + 1.f) * t1 + 1.70158f) + 1.f;
        }
        case EasingType::BackInOut: {
            float s = 1.70158f;
            float t2 = t * 2.f;
            if (t2 < 1.f) return 0.5f * (t2 * t2 * ((s + 1.f) * t2 - s));
            t2 -= 2.f;
            return 0.5f * (t2 * t2 * ((s + 1.f) * t2 + s) + 2.f);
        }
        case EasingType::BounceOut: {
            if (t < (1.f / 2.75f)) return 7.5625f * t * t;
            if (t < (2.f / 2.75f)) { float t2 = t - 1.5f / 2.75f; return 7.5625f * t2 * t2 + 0.75f; }
            if (t < (2.5f / 2.75f)) { float t2 = t - 2.25f / 2.75f; return 7.5625f * t2 * t2 + 0.9375f; }
            float t2 = t - 2.625f / 2.75f;
            return 7.5625f * t2 * t2 + 0.984375f;
        }
        case EasingType::ElasticOut: {
            if (t == 0.f || t == 1.f) return t;
            float p = 0.3f;
            float s = p / 4.f;
            return std::pow(2.f, -10.f * t) * std::sin((t - s) * (2.f * 3.14159265f) / p) + 1.f;
        }
        default: return t;
    }
}

// =========================================================
// CONSTRUCTEUR / DESTRUCTEUR / INIT
// =========================================================
Transition::Transition() {}
Transition::~Transition() {}

bool Transition::init(unsigned int width, unsigned int height) {
    m_size = {std::max(1u, width), std::max(1u, height)};
    unsigned int rw = std::max(1u, static_cast<unsigned int>(std::lround(m_size.x * m_resolutionScale)));
    unsigned int rh = std::max(1u, static_cast<unsigned int>(std::lround(m_size.y * m_resolutionScale)));
    if (!m_screenCapture.resize({rw, rh})) return false;
    m_screenCapture.setSmooth(true);
    // Pré-allocation pour éviter le mini-freeze GPU à la première capture
    (void)m_rawCaptureTex.resize(m_size);
    initShaders();
    return true;
}

void Transition::setResolutionScale(float scale) {
    m_resolutionScale = std::max(0.25f, std::min(2.0f, scale));
    if (m_size.x > 0 && m_size.y > 0) {
        unsigned int rw = std::max(1u, static_cast<unsigned int>(std::lround(m_size.x * m_resolutionScale)));
        unsigned int rh = std::max(1u, static_cast<unsigned int>(std::lround(m_size.y * m_resolutionScale)));
        (void)m_screenCapture.resize({rw, rh});
        m_screenCapture.setSmooth(true);
    }
}

void Transition::initShaders() {
    if (!sf::Shader::isAvailable()) return;

    const std::string blurFragment = R"(
        #version 120
        uniform sampler2D u_texture;
        uniform float u_radius;
        uniform vec2 u_resolution;
        void main() {
            vec2 uv = gl_TexCoord[0].xy;
            vec2 stepUv = (u_radius / max(u_resolution, vec2(1.0))) * 0.45;
            vec4 col = texture2D(u_texture, uv) * 0.24;
            col += texture2D(u_texture, clamp(uv + vec2(stepUv.x, 0.0), 0.001, 0.999)) * 0.12;
            col += texture2D(u_texture, clamp(uv - vec2(stepUv.x, 0.0), 0.001, 0.999)) * 0.12;
            col += texture2D(u_texture, clamp(uv + vec2(0.0, stepUv.y), 0.001, 0.999)) * 0.12;
            col += texture2D(u_texture, clamp(uv - vec2(0.0, stepUv.y), 0.001, 0.999)) * 0.12;
            col += texture2D(u_texture, clamp(uv + vec2(stepUv.x, stepUv.y) * 1.4, 0.001, 0.999)) * 0.07;
            col += texture2D(u_texture, clamp(uv + vec2(-stepUv.x, stepUv.y) * 1.4, 0.001, 0.999)) * 0.07;
            col += texture2D(u_texture, clamp(uv + vec2(stepUv.x, -stepUv.y) * 1.4, 0.001, 0.999)) * 0.07;
            col += texture2D(u_texture, clamp(uv + vec2(-stepUv.x, -stepUv.y) * 1.4, 0.001, 0.999)) * 0.07;
            gl_FragColor = col;
        }
    )";

    const std::string circleWipeFragment = R"(
        #version 120
        uniform vec2 u_resolution;
        uniform float u_radius;
        uniform vec4 u_color;
        void main() {
            vec2 pos = gl_TexCoord[0].xy * u_resolution;
            float dist = distance(pos, u_resolution * 0.5);
            float alpha = smoothstep(u_radius - 2.0, u_radius + 2.0, dist);
            gl_FragColor = vec4(u_color.rgb, u_color.a * alpha);
        }
    )";

    const std::string mosaicFragment = R"(
        #version 120
        uniform sampler2D u_texture;
        uniform vec2 u_resolution;
        uniform float u_tileSize;
        uniform float u_fade;
        uniform vec4 u_color;
        void main() {
            vec2 uv = gl_TexCoord[0].xy;
            vec2 stepUv = max(vec2(1.0), vec2(u_tileSize)) / max(u_resolution, vec2(1.0));
            vec2 snapped = floor(uv / stepUv) * stepUv + stepUv * 0.5;
            vec4 tex = texture2D(u_texture, clamp(snapped, 0.001, 0.999));
            gl_FragColor = mix(tex, vec4(u_color.rgb, 1.0), u_fade);
        }
    )";

    m_shadersReady = m_blurShader.loadFromMemory(blurFragment, sf::Shader::Type::Fragment);
    m_circleWipeReady = m_circleWipeShader.loadFromMemory(circleWipeFragment, sf::Shader::Type::Fragment);
    m_mosaicReady = m_mosaicShader.loadFromMemory(mosaicFragment, sf::Shader::Type::Fragment);

    // Texture de bruit FBM 256x256 tileable (4 octaves) pour Dissolve haute qualite
    {
        constexpr unsigned int S = 256;
        sf::Image img({S, S}, sf::Color::Black);
        auto hash2u = [](unsigned int x, unsigned int y) -> float {
            unsigned int h = x * 374761393u + y * 668265263u + 1442695041u;
            h = (h ^ (h >> 13)) * 1274126177u;
            h ^= (h >> 16);
            return static_cast<float>(h & 0xFFFFu) / 65535.f;
        };
        auto tileNoise = [&](float u, float v, unsigned int period) -> float {
            float fx = u * period;
            float fy = v * period;
            int x0 = static_cast<int>(std::floor(fx));
            int y0 = static_cast<int>(std::floor(fy));
            float tx = fx - x0;
            float ty = fy - y0;
            tx = tx * tx * (3.f - 2.f * tx);
            ty = ty * ty * (3.f - 2.f * ty);
            unsigned int ix0 = static_cast<unsigned int>((x0 % static_cast<int>(period) + static_cast<int>(period)) % static_cast<int>(period));
            unsigned int iy0 = static_cast<unsigned int>((y0 % static_cast<int>(period) + static_cast<int>(period)) % static_cast<int>(period));
            unsigned int ix1 = (ix0 + 1u) % period;
            unsigned int iy1 = (iy0 + 1u) % period;
            float n00 = hash2u(ix0, iy0);
            float n10 = hash2u(ix1, iy0);
            float n01 = hash2u(ix0, iy1);
            float n11 = hash2u(ix1, iy1);
            float nx0 = n00 + (n10 - n00) * tx;
            float nx1 = n01 + (n11 - n01) * tx;
            return nx0 + (nx1 - nx0) * ty;
        };
        for (unsigned int y = 0; y < S; ++y) {
            float v = static_cast<float>(y) / S;
            for (unsigned int x = 0; x < S; ++x) {
                float u = static_cast<float>(x) / S;
                float n = tileNoise(u, v, 8u)  * 0.50f
                        + tileNoise(u, v, 16u) * 0.25f
                        + tileNoise(u, v, 32u) * 0.15f
                        + tileNoise(u, v, 64u) * 0.10f;
                uint8_t b = static_cast<uint8_t>(std::clamp(n, 0.f, 1.f) * 255.f);
                img.setPixel({x, y}, sf::Color(b, b, b, 255));
            }
        }
        (void)m_dissolveNoiseTex.loadFromImage(img);
        m_dissolveNoiseTex.setSmooth(true);
        m_dissolveNoiseTex.setRepeated(true);
    }

    const char* dissolveVert = R"(
        #version 120
        varying vec2 vTexCoord;
        void main() {
            gl_Position = gl_ModelViewProjectionMatrix * gl_Vertex;
            gl_TexCoord[0] = gl_TextureMatrix[0] * gl_MultiTexCoord0;
            vTexCoord = gl_TexCoord[0].xy;
        }
    )";

    const char* dissolveFrags[9] = {
        // 0 : RunicFlux (flux runique cyan fluide + particules ascendantes, 0 artefact au depart)
        R"(#version 120
        varying vec2 vTexCoord;
        uniform sampler2D u_texture;
        uniform sampler2D u_mask;
        uniform float u_progress;
        uniform float u_time;
        uniform float u_aspect;
        uniform vec4 u_color;
        float hash21(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453); }
        void main() {
            vec4 base = texture2D(u_texture, vTexCoord);
            float p = clamp(u_progress, 0.0, 1.0);
            float startMask = smoothstep(0.0, 0.08, p);
            float endFade = 1.0 - smoothstep(0.86, 1.0, p);
            vec2 uvA = vec2(vTexCoord.x * u_aspect, vTexCoord.y);
            vec3 rimCol = (u_color.a > 0.05) ? u_color.rgb : vec3(0.18, 0.90, 1.0);
            float noise = texture2D(u_mask, uvA * 1.4).r * 0.65 + texture2D(u_mask, uvA * 3.1).r * 0.35;
            float sweep = (1.0 - vTexCoord.y) * 0.72 + noise * 0.28;
            float thresh = p * 1.26 - 0.10;
            float diff = sweep - thresh;
            if (diff < 0.0) {
                float colId = floor(uvA.x * 52.0);
                float colRnd = hash21(vec2(colId, 3.7));
                float stream = step(0.45, colRnd) * smoothstep(-0.26, 0.0, diff);
                float spark = step(0.80, hash21(vec2(colId, floor(uvA.y * 42.0 + u_time * 12.0))));
                float alpha = base.a * (stream * 0.42 + spark * stream * 0.58) * startMask * endFade;
                vec3 energy = mix(rimCol, vec3(0.90, 0.99, 1.0), spark * 0.75);
                gl_FragColor = vec4(energy * 1.25, alpha);
                return;
            }
            float edge = (1.0 - smoothstep(0.0, 0.08, diff)) * startMask;
            float hot = (1.0 - smoothstep(0.0, 0.025, diff)) * startMask;
            vec3 glowCol = mix(rimCol, vec3(0.92, 0.99, 1.0), hot);
            gl_FragColor = vec4(mix(base.rgb, glowCol * 1.3, edge), base.a * endFade);
        })",
        // 1 : PrismShatter (facettes Voronoi cristallines 16:9 sans damier rigide)
        R"(#version 120
        varying vec2 vTexCoord;
        uniform sampler2D u_texture;
        uniform sampler2D u_mask;
        uniform float u_progress;
        uniform float u_aspect;
        uniform vec4 u_color;
        vec2 hash22(vec2 p) {
            return vec2(fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453),
                        fract(sin(dot(p, vec2(269.5, 183.3))) * 43758.5453));
        }
        float hash21(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453); }
        void main() {
            vec4 base = texture2D(u_texture, vTexCoord);
            float p = clamp(u_progress, 0.0, 1.0);
            float startMask = smoothstep(0.0, 0.08, p);
            float endFade = 1.0 - smoothstep(0.86, 1.0, p);
            vec2 uvA = vec2(vTexCoord.x * u_aspect, vTexCoord.y) * 9.5;
            vec2 iSt = floor(uvA);
            vec2 fSt = fract(uvA);
            float d1 = 8.0;
            float d2 = 8.0;
            float cellId = 0.0;
            for (int y = -1; y <= 1; ++y) {
                for (int x = -1; x <= 1; ++x) {
                    vec2 nb = vec2(float(x), float(y));
                    vec2 pt = nb + hash22(iSt + nb) * 0.82 + vec2(0.09) - fSt;
                    float d = length(pt);
                    if (d < d1) {
                        d2 = d1;
                        d1 = d;
                        cellId = hash21(iSt + nb);
                    } else if (d < d2) {
                        d2 = d;
                    }
                }
            }
            float edgeDist = d2 - d1;
            float facetLine = 1.0 - smoothstep(0.0, 0.07, edgeDist);
            vec3 rimCol = (u_color.a > 0.05) ? u_color.rgb : vec3(0.45, 0.92, 1.0);
            float thresh = p * 1.24 - 0.10;
            float diff = ((1.0 - vTexCoord.y) * 0.42 + cellId * 0.58) - thresh;
            if (diff < 0.0) {
                float shard = smoothstep(-0.18, 0.0, diff) * step(0.35, cellId) * startMask * endFade;
                vec3 shardCol = mix(rimCol, vec3(1.0), 0.45 + 0.45 * facetLine);
                gl_FragColor = vec4(shardCol, base.a * shard * 0.88);
                return;
            }
            float edgeGlow = (1.0 - smoothstep(0.0, 0.09, diff)) * startMask;
            vec3 prismCol = mix(rimCol, vec3(0.96, 0.99, 1.0), 0.4 + 0.5 * facetLine);
            gl_FragColor = vec4(mix(base.rgb, prismCol * 1.2, edgeGlow), base.a * endFade);
        })",
        // 2 : BlightVapor (vapeur sombre magenta/violette organique)
        R"(#version 120
        varying vec2 vTexCoord;
        uniform sampler2D u_texture;
        uniform sampler2D u_mask;
        uniform float u_progress;
        uniform float u_time;
        uniform float u_aspect;
        uniform vec4 u_color;
        float hash21(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453); }
        void main() {
            vec4 base = texture2D(u_texture, vTexCoord);
            float p = clamp(u_progress, 0.0, 1.0);
            float startMask = smoothstep(0.0, 0.08, p);
            float endFade = 1.0 - smoothstep(0.85, 1.0, p);
            vec2 uvA = vec2(vTexCoord.x * u_aspect, vTexCoord.y);
            vec3 rimCol = (u_color.a > 0.05) ? u_color.rgb : vec3(0.95, 0.22, 0.92);
            vec2 swirlUv = uvA * 1.5 + vec2(sin(uvA.y * 6.0 + u_time * 2.5) * 0.05, -u_time * 0.16);
            float fbm = texture2D(u_mask, swirlUv).r * 0.65 + texture2D(u_mask, swirlUv * 2.3).r * 0.35;
            float n = fbm * 0.65 + (1.0 - vTexCoord.y) * 0.35;
            float thresh = p * 1.28 - 0.10;
            float diff = n - thresh;
            if (diff < 0.0) {
                float spark = step(0.88, hash21(floor(uvA * 46.0 + vec2(0.0, u_time * 5.0))));
                float wisp = smoothstep(-0.22, 0.0, diff) * startMask * endFade;
                vec3 smoke = mix(vec3(0.08, 0.03, 0.14), rimCol * 1.35, spark);
                gl_FragColor = vec4(smoke, base.a * wisp * (0.40 + 0.60 * spark));
                return;
            }
            float darkBand = (1.0 - smoothstep(0.0, 0.13, diff)) * startMask;
            float hotEdge = (1.0 - smoothstep(0.0, 0.04, diff)) * startMask;
            vec3 darkPurple = mix(base.rgb, vec3(0.10, 0.04, 0.18), darkBand * 0.86);
            gl_FragColor = vec4(mix(darkPurple, rimCol * 1.35, hotEdge), base.a * endFade);
        })",
        // 3 : EmberAsh (braises organiques + cendres)
        R"(#version 120
        varying vec2 vTexCoord;
        uniform sampler2D u_texture;
        uniform sampler2D u_mask;
        uniform float u_progress;
        uniform float u_aspect;
        uniform vec4 u_color;
        float hash21(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453); }
        void main() {
            vec4 base = texture2D(u_texture, vTexCoord);
            float p = clamp(u_progress, 0.0, 1.0);
            float startMask = smoothstep(0.0, 0.08, p);
            float endFade = 1.0 - smoothstep(0.88, 1.0, p);
            vec2 uvA = vec2(vTexCoord.x * u_aspect, vTexCoord.y);
            vec3 rimCol = (u_color.a > 0.05) ? u_color.rgb : vec3(1.0, 0.42, 0.08);
            float n = texture2D(u_mask, uvA * 1.5).r * 0.60 + texture2D(u_mask, uvA * 3.8).r * 0.40;
            float thresh = p * 1.22 - 0.10;
            float diff = n - thresh;
            if (diff < 0.0) {
                float ash = step(0.88, hash21(floor(uvA * 68.0))) * smoothstep(-0.14, 0.0, diff) * startMask * endFade;
                gl_FragColor = vec4(vec3(1.0, 0.65, 0.25), base.a * ash * 0.85);
                return;
            }
            float outerChar = smoothstep(0.0, 0.055, diff);
            float hotRim = (1.0 - smoothstep(0.008, 0.042, diff)) * startMask;
            vec3 ember = mix(rimCol, vec3(1.0, 0.92, 0.55), hotRim);
            gl_FragColor = vec4(mix(ember, base.rgb, mix(1.0, outerChar, startMask)), base.a * endFade);
        })",
        // 4 : VoidRift (faille circulaire centree 16:9 sans ovalisation)
        R"(#version 120
        varying vec2 vTexCoord;
        uniform sampler2D u_texture;
        uniform sampler2D u_mask;
        uniform float u_progress;
        uniform float u_time;
        uniform float u_aspect;
        uniform vec4 u_color;
        void main() {
            vec4 base = texture2D(u_texture, vTexCoord);
            float p = clamp(u_progress, 0.0, 1.0);
            float startMask = smoothstep(0.0, 0.08, p);
            float endFade = 1.0 - smoothstep(0.88, 1.0, p);
            vec2 uvA = vec2(vTexCoord.x * u_aspect, vTexCoord.y);
            vec2 centerA = vec2(0.5 * u_aspect, 0.5);
            vec3 rimCol = (u_color.a > 0.05) ? u_color.rgb : vec3(0.75, 0.25, 1.0);
            float n = texture2D(u_mask, uvA * 1.6 + vec2(u_time * 0.07, -u_time * 0.05)).r;
            float distC = distance(uvA, centerA) / max(0.5 * u_aspect, 0.5);
            float thresh = p * 1.24 - 0.10;
            float diff = (distC * 0.55 + n * 0.45) - thresh;
            if (diff < 0.0) { gl_FragColor = vec4(0.0); return; }
            float edge = (1.0 - smoothstep(0.0, 0.065, diff)) * startMask;
            gl_FragColor = vec4(mix(base.rgb, rimCol * 1.35, edge), base.a * endFade);
        })",
        // 5 : FrostCrystal (veines de givre et cristaux nets sans trous ronds)
        R"(#version 120
        varying vec2 vTexCoord;
        uniform sampler2D u_texture;
        uniform sampler2D u_mask;
        uniform float u_progress;
        uniform float u_aspect;
        uniform vec4 u_color;
        vec2 hash22(vec2 p) {
            return vec2(fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453),
                        fract(sin(dot(p, vec2(269.5, 183.3))) * 43758.5453));
        }
        void main() {
            vec4 base = texture2D(u_texture, vTexCoord);
            float p = clamp(u_progress, 0.0, 1.0);
            float startMask = smoothstep(0.0, 0.08, p);
            float endFade = 1.0 - smoothstep(0.88, 1.0, p);
            vec2 uvA = vec2(vTexCoord.x * u_aspect, vTexCoord.y);
            vec3 rimCol = (u_color.a > 0.05) ? u_color.rgb : vec3(0.72, 0.94, 1.0);
            vec2 stUv = uvA * 11.0;
            vec2 iSt = floor(stUv);
            vec2 fSt = fract(stUv);
            float d1 = 8.0;
            float d2 = 8.0;
            for (int y = -1; y <= 1; ++y) {
                for (int x = -1; x <= 1; ++x) {
                    vec2 nb = vec2(float(x), float(y));
                    float d = length(nb + hash22(iSt + nb) - fSt);
                    if (d < d1) { d2 = d1; d1 = d; }
                    else if (d < d2) { d2 = d; }
                }
            }
            float vein = clamp((d2 - d1) * 1.4, 0.0, 1.0);
            float fbm = texture2D(u_mask, uvA * 1.8).r;
            float thresh = p * 1.25 - 0.10;
            float diff = (vein * 0.45 + fbm * 0.55) - thresh;
            if (diff < 0.0) { gl_FragColor = vec4(0.0); return; }
            float iceRim = (1.0 - smoothstep(0.0, 0.075, diff)) * startMask;
            gl_FragColor = vec4(mix(base.rgb, mix(rimCol, vec3(1.0), 0.55), iceRim), base.a * endFade);
        })",
        // 6 : CyberSweep (bandes cybernetiques asymetriques + faisceau laser)
        R"(#version 120
        varying vec2 vTexCoord;
        uniform sampler2D u_texture;
        uniform sampler2D u_mask;
        uniform float u_progress;
        uniform float u_time;
        uniform float u_aspect;
        uniform vec4 u_color;
        float hash21(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453); }
        void main() {
            vec4 base = texture2D(u_texture, vTexCoord);
            float p = clamp(u_progress, 0.0, 1.0);
            float startMask = smoothstep(0.0, 0.08, p);
            float endFade = 1.0 - smoothstep(0.88, 1.0, p);
            vec2 uvA = vec2(vTexCoord.x * u_aspect, vTexCoord.y);
            vec3 rimCol = (u_color.a > 0.05) ? u_color.rgb : vec3(0.0, 1.0, 0.85);
            float rowId = floor(uvA.y * 42.0);
            float colId = floor(uvA.x * (12.0 + hash21(vec2(rowId, 1.3)) * 22.0));
            float rnd = hash21(vec2(colId, rowId) + vec2(floor(u_time * 8.0) * 0.01));
            float thresh = p * 1.22 - 0.10;
            float diff = (vTexCoord.x * 0.72 + rnd * 0.28) - thresh;
            if (diff < 0.0) {
                float scan = smoothstep(-0.10, 0.0, diff) * step(0.55, rnd) * startMask * endFade;
                gl_FragColor = vec4(rimCol * 1.35, base.a * scan * 0.85);
                return;
            }
            float laser = (1.0 - smoothstep(0.0, 0.055, diff)) * startMask;
            gl_FragColor = vec4(mix(base.rgb, rimCol * 1.3, laser), base.a * endFade);
        })",
        // 7 : GoldenDust (poussiere d'or fine + eclats scintillants)
        R"(#version 120
        varying vec2 vTexCoord;
        uniform sampler2D u_texture;
        uniform sampler2D u_mask;
        uniform float u_progress;
        uniform float u_aspect;
        uniform vec4 u_color;
        float hash21(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453); }
        void main() {
            vec4 base = texture2D(u_texture, vTexCoord);
            float p = clamp(u_progress, 0.0, 1.0);
            float startMask = smoothstep(0.0, 0.08, p);
            float endFade = 1.0 - smoothstep(0.85, 1.0, p);
            vec2 uvA = vec2(vTexCoord.x * u_aspect, vTexCoord.y);
            vec3 rimCol = (u_color.a > 0.05) ? u_color.rgb : vec3(1.0, 0.86, 0.32);
            float speck = hash21(floor(uvA * 72.0));
            float n = texture2D(u_mask, uvA * 1.6).r * 0.72 + speck * 0.28;
            float thresh = p * 1.24 - 0.10;
            float diff = n - thresh;
            if (diff < 0.0) {
                float sparkle = smoothstep(-0.18, 0.0, diff) * step(0.82, speck) * startMask * endFade;
                gl_FragColor = vec4(vec3(1.0, 0.95, 0.72), base.a * sparkle);
                return;
            }
            float goldRim = (1.0 - smoothstep(0.0, 0.07, diff)) * startMask;
            gl_FragColor = vec4(mix(base.rgb, rimCol * 1.25, goldRim), base.a * endFade);
        })",
        // 8 : AcidMelt (fonte organique FBM sans onde sinusoidale artificielle)
        R"(#version 120
        varying vec2 vTexCoord;
        uniform sampler2D u_texture;
        uniform sampler2D u_mask;
        uniform float u_progress;
        uniform float u_aspect;
        uniform vec4 u_color;
        void main() {
            vec4 base = texture2D(u_texture, vTexCoord);
            float p = clamp(u_progress, 0.0, 1.0);
            float startMask = smoothstep(0.0, 0.08, p);
            float endFade = 1.0 - smoothstep(0.88, 1.0, p);
            vec2 uvA = vec2(vTexCoord.x * u_aspect, vTexCoord.y);
            vec3 rimCol = (u_color.a > 0.05) ? u_color.rgb : vec3(0.28, 0.96, 0.55);
            float drip = texture2D(u_mask, vec2(uvA.x * 2.6, uvA.y * 0.45)).r * 0.34
                       + texture2D(u_mask, vec2(uvA.x * 6.5, uvA.y * 0.8)).r * 0.14;
            float thresh = p * 1.28 - 0.10;
            float diff = ((1.0 - vTexCoord.y) * 0.56 + drip) - thresh;
            if (diff < 0.0) { gl_FragColor = vec4(0.0); return; }
            float glow = (1.0 - smoothstep(0.0, 0.065, diff)) * startMask;
            gl_FragColor = vec4(mix(base.rgb, rimCol * 1.3, glow), base.a * endFade);
        })"
    };

    for (int i = 0; i < 9; ++i) {
        m_dissolveReady[i] = m_dissolveShaders[i].loadFromMemory(dissolveVert, dissolveFrags[i]);
    }
}

// =========================================================
// AUDIO
// =========================================================
void Transition::setAudioManager(win::AudioManager& audioManager) {
    m_audioManager = &audioManager;
}

void Transition::setTransitionSound(const std::string& soundName, float volume) {
    m_defaultSoundName = soundName;
    m_defaultSoundVolume = std::clamp(volume, 0.f, 1.f);
}

void Transition::setTransitionSound(TransitionType type, const std::string& soundName, float volume) {
    m_typeSounds[static_cast<int>(type)] = {soundName, std::clamp(volume, 0.f, 1.f)};
}

void Transition::setVideoManager(win::Video::VideoManager& videos) {
    m_videoManager = &videos;
    m_videoAlive = videos.lifetimeToken();
}

win::Video::VideoPlayer* Transition::videoPlayer() const {
    return m_videoAlive.expired() ? nullptr : m_videoManager->get(m_video.video);
}

bool Transition::playVideo(const VideoTransition& transition, std::function<void()> onCut,
                           std::function<void()> onComplete) {
    if (m_current.active) return false;   // comme play() : une seule transition a la fois
    m_video = transition;
    win::Video::VideoPlayer* player = videoPlayer();
    if (!player || m_videoManager->currentCutscene() == transition.video) {
        if (onCut) onCut();
        if (onComplete) onComplete();
        return false;
    }

    m_current = TransitionData();
    m_current.type = TransitionType::Video;
    m_current.state = TransitionState::FadeOut;
    m_current.duration = static_cast<float>(player->duration());
    m_current.active = true;
    m_current.freezeUpdate = transition.freezeGame;
    m_current.onComplete = std::move(onComplete);
    m_onCut = std::move(onCut);
    m_hasCapture = false;
    ++m_videoSerial;

    m_savedVolume = player->volume();
    m_savedMuted = player->isMuted();
    m_savedLoop = player->isLoop();
    m_videoManager->setExternallyDriven(transition.video, true);
    player->stop();
    player->setLoop(false);
    player->setVolume(m_savedVolume * transition.videoVolume);
    player->setMuted(m_savedMuted || !transition.videoSound || !m_soundEnabled);
    player->play();
    m_videoRunning = true;

    if (m_soundEnabled && m_audioManager) {
        std::string name = transition.sound;
        float volume = transition.soundVolume;
        if (name.empty()) {   // sinon le son defini par setTransitionSound(TransitionType::Video, ...)
            auto it = m_typeSounds.find(static_cast<int>(TransitionType::Video));
            if (it != m_typeSounds.end()) { name = it->second.first; volume = it->second.second; }
        }
        if (!name.empty() && m_audioManager->isLoaded(name)) m_audioManager->playSFX(name, volume);
    }
    return true;
}

void Transition::releaseVideo() {
    if (!m_videoRunning) return;
    m_videoRunning = false;
    if (auto* player = videoPlayer()) {
        player->stop();
        player->setLoop(m_savedLoop);
        player->setVolume(m_savedVolume);
        player->setMuted(m_savedMuted);
        m_videoManager->setExternallyDriven(m_video.video, false);
    }
}

void Transition::updateVideo(float dt) {
    win::Video::VideoPlayer* player = videoPlayer();
    if (player) player->update(dt);

    using State = win::Video::VideoState;
    const bool ended = !player || (player->state() != State::Playing && player->state() != State::Paused);
    const double duration = player ? player->duration() : 0.0;
    const double time = player ? player->time() : 0.0;
    const double cut = m_video.cutTime >= 0.f ? m_video.cutTime : duration * 0.5;
    if (!ended && duration > 0.0)
        m_current.progress = m_current.easedProgress = static_cast<float>(std::min(1.0, time / duration));

    const unsigned int serial = m_videoSerial;
    if (!m_current.midpointCalled && (ended || time >= cut)) {
        m_current.midpointCalled = true;
        auto callback = std::move(m_onCut);
        m_onCut = nullptr;
        if (callback) callback();
        // le callback a pu arreter cette transition ou en lancer une autre
        if (!m_current.active || serial != m_videoSerial) return;
    }
    if (!ended) return;

    releaseVideo();
    m_current.progress = m_current.easedProgress = 1.f;
    m_current.active = false;
    m_current.state = TransitionState::Idle;
    auto callback = std::move(m_current.onComplete);
    m_current.onComplete = nullptr;
    if (callback) callback();
}

void Transition::renderVideo(sf::RenderWindow& window) {
    if (auto* player = videoPlayer()) {
        const sf::Vector2u size = window.getSize();
        player->draw(window, sf::FloatRect({0.f, 0.f}, {static_cast<float>(size.x), static_cast<float>(size.y)}),
                     m_video.fit);
    }
}

void Transition::playStartSound(TransitionType type) {
    if (!m_soundEnabled || !m_audioManager) return;
    auto it = m_typeSounds.find(static_cast<int>(type));
    if (it != m_typeSounds.end() && !it->second.first.empty()) {
        if (m_audioManager->isLoaded(it->second.first)) {
            m_audioManager->playSFX(it->second.first, it->second.second);
        }
        return;
    }
    if (!m_defaultSoundName.empty() && m_audioManager->isLoaded(m_defaultSoundName)) {
        m_audioManager->playSFX(m_defaultSoundName, m_defaultSoundVolume);
    }
}

void Transition::captureScreen(sf::RenderWindow& window) {
    sf::Vector2u size = window.getSize();
    if (size.x == 0 || size.y == 0) return;

    unsigned int rw = std::max(1u, static_cast<unsigned int>(std::lround(size.x * m_resolutionScale)));
    unsigned int rh = std::max(1u, static_cast<unsigned int>(std::lround(size.y * m_resolutionScale)));
    if (m_screenCapture.getSize() != sf::Vector2u{rw, rh}) {
        (void)m_screenCapture.resize({rw, rh});
        m_screenCapture.setSmooth(true);
    }

    if (m_rawCaptureTex.getSize() != size) {
        (void)m_rawCaptureTex.resize(size);
    }
    m_rawCaptureTex.update(window);

    m_screenCapture.setView(m_screenCapture.getDefaultView());
    m_screenCapture.clear(sf::Color::Transparent);
    sf::Sprite screenSprite(m_rawCaptureTex);
    screenSprite.setScale({static_cast<float>(rw) / size.x, static_cast<float>(rh) / size.y});
    m_screenCapture.draw(screenSprite, sf::BlendNone);
    m_screenCapture.display();

    m_hasCapture = true;
}

// =========================================================
// TRANSITIONS DE BASE
// =========================================================
void Transition::playFadeOut(float duration, std::function<void()> onComplete) {
    if (m_current.active) return;
    m_current = TransitionData();
    m_current.type = TransitionType::Fade;
    m_current.state = TransitionState::FadeOut;
    m_current.duration = duration;
    m_current.active = true;
    m_current.onComplete = onComplete;
    m_current.color = sf::Color::Black;
    m_hasCapture = false;
    m_shatterShards.clear();
    playStartSound(TransitionType::Fade);
}

void Transition::playFadeIn(float duration, std::function<void()> onComplete) {
    if (m_current.active) return;
    m_current = TransitionData();
    m_current.type = TransitionType::Fade;
    m_current.state = TransitionState::FadeIn;
    m_current.duration = duration;
    m_current.active = true;
    m_current.onComplete = onComplete;
    m_current.color = sf::Color::Black;
    playStartSound(TransitionType::Fade);
}

void Transition::play(TransitionType type, float duration, std::function<void()> onComplete) {
    if (m_current.active) return;
    m_current = TransitionData();
    m_current.type = type;
    m_current.state = TransitionState::FadeOut;
    m_current.duration = duration;
    m_current.active = true;
    m_current.onComplete = onComplete;
    m_current.color = sf::Color::Black;
    m_hasCapture = false;
    m_shatterShards.clear();
    if (type == TransitionType::Shatter) {
        m_shatterSeed = static_cast<unsigned int>(
            std::chrono::steady_clock::now().time_since_epoch().count() & 0xFFFFFFFFu);
        if (m_shatterPattern == ShatterPattern::Random) {
            static const ShatterPattern pool[] = {
                ShatterPattern::Radial, ShatterPattern::Diagonal,
                ShatterPattern::Explosion, ShatterPattern::ShatterDown
            };
            m_activeShatterPattern = pool[m_shatterSeed % 4u];
        } else {
            m_activeShatterPattern = m_shatterPattern;
        }
    }
    playStartSound(type);
}

void Transition::playAdvanced(TransitionType type, float duration, EasingType easing,
                              std::function<void(float)> onProgress,
                              std::function<void()> onComplete,
                              const sf::Color& startColor, const sf::Color& endColor) {
    if (m_current.active) return;
    m_current = TransitionData();
    m_current.type = type;
    m_current.state = TransitionState::FadeOut;
    m_current.duration = duration;
    m_current.easing = easing;
    m_current.startColor = startColor;
    m_current.endColor = endColor;
    m_current.useCustomColors = true;
    m_current.active = true;
    m_current.onProgress = onProgress;
    m_current.onComplete = onComplete;
    m_hasCapture = false;
    m_shatterShards.clear();
    if (type == TransitionType::Shatter) {
        m_shatterSeed = static_cast<unsigned int>(
            std::chrono::steady_clock::now().time_since_epoch().count() & 0xFFFFFFFFu);
        if (m_shatterPattern == ShatterPattern::Random) {
            static const ShatterPattern pool[] = {
                ShatterPattern::Radial, ShatterPattern::Diagonal,
                ShatterPattern::Explosion, ShatterPattern::ShatterDown
            };
            m_activeShatterPattern = pool[m_shatterSeed % 4u];
        } else {
            m_activeShatterPattern = m_shatterPattern;
        }
    }
    playStartSound(type);
}

// =========================================================
// TRANSITIONS PRÉDÉFINIES
// =========================================================
void Transition::playSlideFromLeft(float duration, std::function<void()> onComplete)   { play(TransitionType::SlideLeft, duration, onComplete); }
void Transition::playSlideFromRight(float duration, std::function<void()> onComplete)  { play(TransitionType::SlideRight, duration, onComplete); }
void Transition::playSlideFromTop(float duration, std::function<void()> onComplete)    { play(TransitionType::SlideUp, duration, onComplete); }
void Transition::playSlideFromBottom(float duration, std::function<void()> onComplete) { play(TransitionType::SlideDown, duration, onComplete); }
void Transition::playZoomIn(float duration, std::function<void()> onComplete)          { play(TransitionType::ZoomIn, duration, onComplete); }
void Transition::playZoomOut(float duration, std::function<void()> onComplete)         { play(TransitionType::ZoomOut, duration, onComplete); }
void Transition::playFlipHorizontal(float duration, std::function<void()> onComplete)  { play(TransitionType::FlipHorizontal, duration, onComplete); }
void Transition::playFlipVertical(float duration, std::function<void()> onComplete)    { play(TransitionType::FlipVertical, duration, onComplete); }
void Transition::playRotate(float duration, float rotations, std::function<void()> onComplete) {
    play(TransitionType::Rotate, duration, onComplete);
    m_current.customParam1 = rotations;
}
void Transition::playBlur(float duration, std::function<void()> onComplete)            { play(TransitionType::Blur, duration, onComplete); }
void Transition::playMosaic(float duration, int startSize, int endSize, std::function<void()> onComplete) {
    play(TransitionType::Mosaic, duration, onComplete);
    m_current.customIntParam = startSize;
    m_current.customParam1 = static_cast<float>(endSize);
}
void Transition::playRadialWipe(float duration, std::function<void()> onComplete)      { play(TransitionType::RadialWipe, duration, onComplete); }
void Transition::playCrossFade(float duration, std::function<void()> onComplete)       { play(TransitionType::CrossFade, duration, onComplete); }
void Transition::playCircleReveal(float duration, std::function<void()> onComplete)    { play(TransitionType::CircleWipe, duration, onComplete); }

void Transition::playShatter(float duration, int cols, int rows, std::function<void()> onComplete) {
    play(TransitionType::Shatter, duration, onComplete);
    m_current.customIntParam = cols;
    m_current.customParam1 = static_cast<float>(rows);
}

void Transition::playShatter(float duration, ShatterPattern pattern, int cols, int rows, std::function<void()> onComplete) {
    m_shatterPattern = pattern;
    playShatter(duration, cols, rows, onComplete);
}

void Transition::playCurtains(float duration, std::function<void()> onComplete) {
    play(TransitionType::Curtains, duration, onComplete);
}

void Transition::playBlinds(float duration, int count, std::function<void()> onComplete) {
    play(TransitionType::Blinds, duration, onComplete);
    m_current.customIntParam = count;
}

void Transition::playGlitchTear(float duration, std::function<void()> onComplete) {
    play(TransitionType::GlitchTear, duration, onComplete);
}
void Transition::playDiamondWipe(float duration, std::function<void()> onComplete) {
    play(TransitionType::DiamondWipe, duration, onComplete);
}
void Transition::playSplitHorizontal(float duration, std::function<void()> onComplete) {
    play(TransitionType::SplitHorizontal, duration, onComplete);
}
void Transition::playSplitVertical(float duration, std::function<void()> onComplete) {
    play(TransitionType::SplitVertical, duration, onComplete);
}
void Transition::playTVShutdown(float duration, std::function<void()> onComplete) {
    play(TransitionType::TVShutdown, duration, onComplete);
}
void Transition::playIrisBox(float duration, std::function<void()> onComplete) {
    play(TransitionType::IrisBox, duration, onComplete);
}
void Transition::playDissolve(float duration, DissolveStyle style, sf::Color edgeColor, std::function<void()> onComplete) {
    m_dissolveStyle = style;
    m_dissolveColor = edgeColor;
    play(TransitionType::Dissolve, duration, std::move(onComplete));
}

void Transition::registerCustom(const std::string& name, std::function<void(sf::RenderWindow&, float, const TransitionData&)> renderFunc) {
    m_customTransitions[name] = renderFunc;
}

float Transition::directionalProgress() const {
    if (m_current.state == TransitionState::FadeIn) {
        return 1.f - m_current.easedProgress;
    }
    return m_current.easedProgress;
}

void Transition::playOut(TransitionType type, float duration, std::function<void()> onComplete) {
    play(type, duration, std::move(onComplete));
    m_current.state = TransitionState::FadeOut;
}

void Transition::playIn(TransitionType type, float duration, std::function<void()> onComplete) {
    play(type, duration, std::move(onComplete));
    m_current.state = TransitionState::FadeIn;
}

void Transition::playCustom(const std::string& name, float duration, std::function<void()> onComplete) {
    playCustom(name, duration, TransitionState::FadeOut, std::move(onComplete));
}

void Transition::playCustom(const std::string& name, float duration, TransitionState state, std::function<void()> onComplete) {
    play(TransitionType::Custom, duration, std::move(onComplete));
    m_current.state = (state == TransitionState::FadeIn) ? TransitionState::FadeIn : TransitionState::FadeOut;
    m_current.customName = name;
}

void Transition::playCustomOut(const std::string& name, float duration, std::function<void()> onComplete) {
    playCustom(name, duration, TransitionState::FadeOut, std::move(onComplete));
}

void Transition::playCustomIn(const std::string& name, float duration, std::function<void()> onComplete) {
    playCustom(name, duration, TransitionState::FadeIn, std::move(onComplete));
}

// =========================================================
// SETTERS / GETTERS & VRAI ZOOM CAMÉRA
// =========================================================
bool Transition::isPlaying() const { return m_current.active; }
bool Transition::isIdle() const { return !m_current.active; }
float Transition::getProgress() const { return m_current.progress; }
float Transition::getEasedProgress() const { return m_current.easedProgress; }
void Transition::setColor(const sf::Color& color) { m_current.color = color; }
void Transition::setCustomParam(float param1, float param2) { m_current.customParam1 = param1; m_current.customParam2 = param2; }
void Transition::setCustomIntParam(int param) { m_current.customIntParam = param; }
void Transition::setHoldDuration(float seconds) { m_current.holdDuration = std::max(0.f, seconds); }
float Transition::getHoldDuration() const { return m_current.holdDuration; }
bool Transition::isHolding() const {
    return m_current.active && m_current.progress >= 1.f && m_current.holdTimer < m_current.holdDuration;
}
void Transition::stop() { releaseVideo(); m_current.active = false; }
void Transition::reset() {
    releaseVideo();
    m_current.active = false;
    m_current.progress = 0.f;
    m_current.timer = 0.f;
    m_current.holdTimer = 0.f;
    m_current.state = TransitionState::Idle;
    m_hasCapture = false;
    m_shatterShards.clear();
}

float Transition::getCameraZoomFactor() const {
    if (!m_current.active) return 1.0f;
    float p = directionalProgress();
    if (m_current.type == TransitionType::ZoomOut) {
        // Recule la caméra : la vue s'élargit (1x -> 2.8x)
        return 1.0f + p * 1.8f;
    }
    if (m_current.type == TransitionType::ZoomIn) {
        // Avance la caméra : la vue se resserre (1x -> 0.35x)
        return 1.0f / (1.0f + p * 1.8f);
    }
    return 1.0f;
}

void Transition::applyCameraView(sf::RenderWindow& window, const sf::View& baseView) const {
    float z = getCameraZoomFactor();
    if (std::fabs(z - 1.0f) < 0.0001f) return;
    sf::View v = baseView;
    v.zoom(z);
    window.setView(v);
}

// =========================================================
// UPDATE
// =========================================================
void Transition::update(float dt) {
    if (!m_current.active) return;
    if (m_current.type == TransitionType::Video && m_videoRunning) { updateVideo(dt); return; }

    m_dissolveTime += dt;
    m_current.timer += dt;
    float dur = std::max(0.001f, m_current.duration);
    m_current.progress = std::min(1.f, m_current.timer / dur);
    m_current.easedProgress = ease(m_current.progress, m_current.easing);

    if (m_current.onProgress) m_current.onProgress(m_current.easedProgress);

    if (m_current.progress >= 1.f || m_current.duration <= 0.f) {
        m_current.progress = 1.f;
        m_current.easedProgress = ease(1.f, m_current.easing);
        if (m_current.holdDuration > 0.f && m_current.holdTimer < m_current.holdDuration) {
            m_current.holdTimer += dt;
            if (m_current.holdTimer < m_current.holdDuration) {
                return;
            }
        }

        m_current.active = false;
        m_current.state = TransitionState::Idle;
        m_current.holdTimer = 0.f;
        m_hasCapture = false;

        auto callback = m_current.onComplete;
        m_current.onComplete = nullptr;
        if (callback) callback();
    }
}

// =========================================================
// RENDER (TOUJOURS EN ESPACE ÉCRAN 0..w, 0..h)
// =========================================================
void Transition::render(sf::RenderWindow& window) {
    if (!m_current.active) return;

    sf::Vector2u winSize = window.getSize();
    if (winSize.x == 0 || winSize.y == 0) return;

    if (m_size != winSize) {
        m_size = winSize;
    }

    // Ne capturer l'écran que pour les effets qui utilisent réellement m_screenCapture
    const bool needsCapture = (m_current.type == TransitionType::Shatter ||
                               m_current.type == TransitionType::Blur ||
                               m_current.type == TransitionType::Mosaic ||
                               m_current.type == TransitionType::GlitchTear ||
                               m_current.type == TransitionType::TVShutdown ||
                               m_current.type == TransitionType::Dissolve);
    if (needsCapture && m_current.state == TransitionState::FadeOut && (!m_hasCapture || !m_current.freezeUpdate) && m_current.progress > 0.f) {
        captureScreen(window);
    }

    sf::View savedView = window.getView();
    sf::View screenView(sf::FloatRect({0.f, 0.f}, {static_cast<float>(winSize.x), static_cast<float>(winSize.y)}));
    window.setView(screenView);

    switch (m_current.type) {
        case TransitionType::Fade: renderFade(window); break;
        case TransitionType::SlideLeft:
        case TransitionType::SlideRight:
        case TransitionType::SlideUp:
        case TransitionType::SlideDown:
            renderSlide(window, m_current.type);
            break;
        case TransitionType::ZoomIn:
        case TransitionType::ZoomOut:
            renderZoom(window, m_current.type);
            break;
        case TransitionType::Wipe: renderWipe(window); break;
        case TransitionType::CircleWipe: renderCircleWipe(window); break;
        case TransitionType::Flash: renderFlash(window); break;
        case TransitionType::FlipHorizontal:
        case TransitionType::FlipVertical:
            renderFlip(window, m_current.type);
            break;
        case TransitionType::Rotate: renderRotate(window); break;
        case TransitionType::Blur: renderBlur(window); break;
        case TransitionType::Mosaic: renderMosaic(window); break;
        case TransitionType::RadialWipe: renderRadialWipe(window); break;
        case TransitionType::CrossFade: renderCrossFade(window); break;
        case TransitionType::Shatter: renderShatter(window); break;
        case TransitionType::Curtains: renderCurtains(window); break;
        case TransitionType::Blinds: renderBlinds(window); break;
        case TransitionType::GlitchTear: renderGlitchTear(window); break;
        case TransitionType::DiamondWipe: renderDiamondWipe(window); break;
        case TransitionType::SplitHorizontal: renderSplit(window, true); break;
        case TransitionType::SplitVertical: renderSplit(window, false); break;
        case TransitionType::TVShutdown: renderTVShutdown(window); break;
        case TransitionType::IrisBox: renderIrisBox(window); break;
        case TransitionType::Dissolve: renderDissolve(window); break;
        case TransitionType::Video: renderVideo(window); break;
        case TransitionType::Custom:
            if (m_customTransitions.count(m_current.customName)) {
                m_customTransitions[m_current.customName](window, m_current.easedProgress, m_current);
            }
            break;
        default: renderFade(window); break;
    }

    window.setView(savedView);
}

void Transition::renderFade(sf::RenderWindow& window) {
    sf::Vector2u ws = window.getSize();
    sf::RectangleShape rect({static_cast<float>(ws.x), static_cast<float>(ws.y)});
    float alpha = directionalProgress() * 255.f;
    sf::Color c = m_current.color;
    c.a = static_cast<uint8_t>(std::min(255.f, std::max(0.f, alpha)));
    rect.setFillColor(c);
    window.draw(rect);
}

void Transition::renderSlide(sf::RenderWindow& window, TransitionType type) {
    sf::Vector2u ws = window.getSize();
    float w = static_cast<float>(ws.x), h = static_cast<float>(ws.y);
    float p = directionalProgress();

    sf::RectangleShape rect({w, h});
    rect.setFillColor(m_current.color);
    switch (type) {
        case TransitionType::SlideLeft:  rect.setPosition({-w + w * p, 0.f}); break;
        case TransitionType::SlideRight: rect.setPosition({w - w * p, 0.f}); break;
        case TransitionType::SlideUp:    rect.setPosition({0.f, -h + h * p}); break;
        case TransitionType::SlideDown:  rect.setPosition({0.f, h - h * p}); break;
        default: break;
    }
    window.draw(rect);
}

void Transition::renderZoom(sf::RenderWindow& window, TransitionType /*type*/) {
    // Le vrai zoom est appliqué à la caméra de la scène via applyCameraView(window, baseView).
    // Ici on applique uniquement un fondu progressif propre en fin de zoom (sans capturer de photo).
    sf::Vector2u ws = window.getSize();
    float w = static_cast<float>(ws.x), h = static_cast<float>(ws.y);
    float p = directionalProgress();
    float fadeP = std::clamp((p - 0.35f) / 0.65f, 0.f, 1.f);

    sf::RectangleShape rect({w, h});
    sf::Color c = m_current.color;
    c.a = static_cast<uint8_t>(fadeP * 255.f);
    rect.setFillColor(c);
    window.draw(rect);
}

void Transition::renderWipe(sf::RenderWindow& window) {
    sf::Vector2u ws = window.getSize();
    float w = static_cast<float>(ws.x), h = static_cast<float>(ws.y);
    float p = directionalProgress();

    sf::RectangleShape rect({w * p, h});
    rect.setFillColor(m_current.color);
    window.draw(rect);
}

void Transition::renderCircleWipe(sf::RenderWindow& window) {
    sf::Vector2u ws = window.getSize();
    float w = static_cast<float>(ws.x), h = static_cast<float>(ws.y);
    float p = directionalProgress();
    float maxR = std::sqrt(w * w + h * h) * 0.5f;
    float radius = maxR * (1.f - p);

    if (m_circleWipeReady) {
        sf::VertexArray quad(sf::PrimitiveType::TriangleStrip, 4);
        quad[0] = sf::Vertex{{0.f, 0.f}, sf::Color::White, {0.f, 0.f}};
        quad[1] = sf::Vertex{{w,   0.f}, sf::Color::White, {1.f, 0.f}};
        quad[2] = sf::Vertex{{0.f, h  }, sf::Color::White, {0.f, 1.f}};
        quad[3] = sf::Vertex{{w,   h  }, sf::Color::White, {1.f, 1.f}};
        m_circleWipeShader.setUniform("u_resolution", sf::Glsl::Vec2(w, h));
        m_circleWipeShader.setUniform("u_radius", radius);
        m_circleWipeShader.setUniform("u_color", sf::Glsl::Vec4(m_current.color));
        window.draw(quad, &m_circleWipeShader);
        return;
    }

    constexpr int segs = 64;
    sf::VertexArray ring(sf::PrimitiveType::TriangleStrip, (segs + 1) * 2);
    float outerR = maxR * 1.25f;
    sf::Vector2f center{w * 0.5f, h * 0.5f};
    for (int i = 0; i <= segs; ++i) {
        float a = i * 2.f * 3.14159265f / segs;
        sf::Vector2f dir{std::cos(a), std::sin(a)};
        ring[i * 2] = sf::Vertex{center + dir * radius, m_current.color};
        ring[i * 2 + 1] = sf::Vertex{center + dir * outerR, m_current.color};
    }
    window.draw(ring);
}

void Transition::renderFlash(sf::RenderWindow& window) {
    sf::Vector2u ws = window.getSize();
    sf::RectangleShape rect({static_cast<float>(ws.x), static_cast<float>(ws.y)});
    float alpha = (m_current.progress <= 0.5f)
        ? (m_current.progress * 2.f)
        : (1.f - (m_current.progress - 0.5f) * 2.f);
    sf::Color c = m_current.color;
    c.a = static_cast<uint8_t>(std::max(0.f, std::min(1.f, alpha)) * 255.f);
    rect.setFillColor(c);
    window.draw(rect);
}

void Transition::renderFlip(sf::RenderWindow& window, TransitionType type) {
    sf::Vector2u ws = window.getSize();
    float w = static_cast<float>(ws.x), h = static_cast<float>(ws.y);
    float p = directionalProgress();

    sf::RectangleShape rect({w, h});
    rect.setOrigin({w * 0.5f, h * 0.5f});
    rect.setPosition({w * 0.5f, h * 0.5f});
    rect.setFillColor(m_current.color);
    if (type == TransitionType::FlipHorizontal) {
        float scaleX = (p < 0.5f) ? (p * 2.f) : 1.f;
        rect.setScale({scaleX, 1.f});
    } else {
        float scaleY = (p < 0.5f) ? (p * 2.f) : 1.f;
        rect.setScale({1.f, scaleY});
    }
    window.draw(rect);
}

void Transition::renderRotate(sf::RenderWindow& window) {
    sf::Vector2u ws = window.getSize();
    float w = static_cast<float>(ws.x), h = static_cast<float>(ws.y);
    float p = directionalProgress();
    float rotations = m_current.customParam1 > 0.f ? m_current.customParam1 : 1.f;
    float angle = 360.f * rotations * p;

    sf::RectangleShape rect({w * (1.f - p), h * (1.f - p)});
    rect.setOrigin({rect.getSize().x * 0.5f, rect.getSize().y * 0.5f});
    rect.setPosition({w * 0.5f, h * 0.5f});
    rect.setRotation(sf::degrees(angle));
    sf::Color c = m_current.color;
    c.a = static_cast<uint8_t>((1.f - p) * 255.f);
    rect.setFillColor(c);
    window.draw(rect);
}

void Transition::renderBlur(sf::RenderWindow& window) {
    if (!m_shadersReady || !m_hasCapture) {
        renderFade(window);
        return;
    }
    sf::Vector2u ws = window.getSize();
    float w = static_cast<float>(ws.x), h = static_cast<float>(ws.y);
    float p = directionalProgress();
    float radius = 16.f * p;

    sf::Sprite capturedSprite(m_screenCapture.getTexture());
    auto cs = m_screenCapture.getSize();
    capturedSprite.setScale({w / cs.x, h / cs.y});
    m_blurShader.setUniform("u_texture", m_screenCapture.getTexture());
    m_blurShader.setUniform("u_radius", radius);
    m_blurShader.setUniform("u_resolution", sf::Glsl::Vec2(static_cast<float>(cs.x), static_cast<float>(cs.y)));
    window.draw(capturedSprite, &m_blurShader);

    sf::RectangleShape dim({w, h});
    sf::Color c = m_current.color;
    c.a = static_cast<uint8_t>(p * 180.f);
    dim.setFillColor(c);
    window.draw(dim);
}

void Transition::renderMosaic(sf::RenderWindow& window) {
    sf::Vector2u ws = window.getSize();
    float w = static_cast<float>(ws.x), h = static_cast<float>(ws.y);
    float p = directionalProgress();
    int startSize = m_current.customIntParam > 0 ? m_current.customIntParam : 4;
    int endSize = static_cast<int>(m_current.customParam1);
    if (endSize <= 0) endSize = 64;
    float tileSize = static_cast<float>(startSize) + (static_cast<float>(endSize - startSize) * p);

    if (m_mosaicReady && m_hasCapture) {
        sf::Sprite capturedSprite(m_screenCapture.getTexture());
        auto cs = m_screenCapture.getSize();
        capturedSprite.setScale({w / cs.x, h / cs.y});
        m_mosaicShader.setUniform("u_texture", m_screenCapture.getTexture());
        m_mosaicShader.setUniform("u_resolution", sf::Glsl::Vec2(w, h));
        m_mosaicShader.setUniform("u_tileSize", tileSize);
        m_mosaicShader.setUniform("u_fade", p * 0.85f);
        m_mosaicShader.setUniform("u_color", sf::Glsl::Vec4(m_current.color));
        window.draw(capturedSprite, &m_mosaicShader);
        return;
    }

    renderFade(window);
}

void Transition::renderRadialWipe(sf::RenderWindow& window) {
    sf::Vector2u ws = window.getSize();
    float w = static_cast<float>(ws.x), h = static_cast<float>(ws.y);
    float p = directionalProgress();
    float angle = 360.f * p;

    sf::Vector2f center{w * 0.5f, h * 0.5f};
    float maxR = std::sqrt(w * w + h * h);
    constexpr int segs = 64;
    sf::VertexArray fan(sf::PrimitiveType::TriangleFan, segs + 2);
    fan[0] = sf::Vertex{center, m_current.color};
    for (int i = 0; i <= segs; ++i) {
        float rad = ((angle * i / segs) - 90.f) * 3.14159265f / 180.f;
        fan[i + 1] = sf::Vertex{center + sf::Vector2f{std::cos(rad) * maxR, std::sin(rad) * maxR}, m_current.color};
    }
    window.draw(fan);
}

void Transition::renderCrossFade(sf::RenderWindow& window) {
    sf::Vector2u ws = window.getSize();
    float p = directionalProgress();
    sf::RectangleShape rect({static_cast<float>(ws.x), static_cast<float>(ws.y)});
    sf::Color finalColor(
        static_cast<uint8_t>(m_current.startColor.r + (m_current.endColor.r - m_current.startColor.r) * p),
        static_cast<uint8_t>(m_current.startColor.g + (m_current.endColor.g - m_current.startColor.g) * p),
        static_cast<uint8_t>(m_current.startColor.b + (m_current.endColor.b - m_current.startColor.b) * p),
        static_cast<uint8_t>(m_current.startColor.a + (m_current.endColor.a - m_current.startColor.a) * p)
    );
    rect.setFillColor(finalColor);
    window.draw(rect);
}

void Transition::buildShatterShards(float w, float h, int cols, int rows) {
    m_shatterShards.clear();
    int gx = std::clamp(cols, 4, 24);
    int gy = std::clamp(rows, 3, 16);

    auto cs = m_screenCapture.getSize();
    float tw = static_cast<float>(cs.x);
    float th = static_cast<float>(cs.y);

    const unsigned int seedBase = m_shatterSeed;
    auto hash2 = [seedBase](int x, int y) -> sf::Vector2f {
        unsigned int h1 = static_cast<unsigned int>(x * 374761393u + y * 668265263u) ^ seedBase;
        h1 = (h1 ^ (h1 >> 13)) * 1274126177u;
        unsigned int h2 = static_cast<unsigned int>(x * 1597334677u + y * 3812015801u) ^ (seedBase * 2654435761u);
        h2 = (h2 ^ (h2 >> 13)) * 1274126177u;
        return {((h1 & 0xFFFFu) / 65535.f) - 0.5f, ((h2 & 0xFFFFu) / 65535.f) - 0.5f};
    };

    // Point de référence directionnel (uniquement pour la direction de projection, jamais pour concentrer des fissures)
    sf::Vector2f impact{w * 0.5f, h * 0.5f};
    if (m_activeShatterPattern == ShatterPattern::Explosion) {
        sf::Vector2f off = hash2(99, 77);
        impact = {w * (0.5f + off.x * 0.35f), h * (0.5f + off.y * 0.35f)};
    } else if (m_activeShatterPattern == ShatterPattern::ShatterDown) {
        impact = {w * 0.5f, h * 0.2f};
    } else if (m_activeShatterPattern == ShatterPattern::Diagonal) {
        impact = {w * 0.3f, h * 0.3f};
    }

    // Grille irrégulière uniforme sur tout l'écran (aucun centre sur-fissuré)
    float cellW = w / static_cast<float>(gx);
    float cellH = h / static_cast<float>(gy);
    std::vector<std::vector<sf::Vector2f>> pts(gy + 1, std::vector<sf::Vector2f>(gx + 1));
    for (int r = 0; r <= gy; ++r) {
        for (int c = 0; c <= gx; ++c) {
            float x = c * cellW;
            float y = r * cellH;
            sf::Vector2f jit = hash2(c * 19 + r, r * 31 + c);
            if (c > 0 && c < gx) x += jit.x * cellW * 0.72f;
            if (r > 0 && r < gy) y += jit.y * cellH * 0.72f;
            pts[r][c] = {x, y};
        }
    }

    auto pushShardTri = [&](sf::Vector2f p0, sf::Vector2f p1, sf::Vector2f p2,
                            sf::Vector2f shardCenter, sf::Vector2f shardVel, float angVel, float delay) {
        ShatterShard s;
        s.p0 = p0; s.p1 = p1; s.p2 = p2;
        s.t0 = {(p0.x / w) * tw, (p0.y / h) * th};
        s.t1 = {(p1.x / w) * tw, (p1.y / h) * th};
        s.t2 = {(p2.x / w) * tw, (p2.y / h) * th};
        s.center = shardCenter;
        s.velocity = shardVel;
        s.angularVel = angVel;
        s.delay = delay;
        m_shatterShards.push_back(s);
    };

    int seed = 1;
    auto emitTriShard = [&](sf::Vector2f p0, sf::Vector2f p1, sf::Vector2f p2) {
        sf::Vector2f center = (p0 + p1 + p2) / 3.f;
        sf::Vector2f rnd = hash2(seed, seed * 7 + 3);
        seed++;

        sf::Vector2f vel{0.f, 0.f};
        float angVel = 0.f;
        float delay = 0.f;

        switch (m_activeShatterPattern) {
            case ShatterPattern::Diagonal: {
                float diagU = (center.x / w) * 0.5f + (center.y / h) * 0.5f;
                float side = ((center.x / w) - (center.y / h)) >= 0.f ? 1.f : -1.f;
                vel = {side * (240.f + std::fabs(rnd.x) * 260.f), -side * 120.f + rnd.y * 180.f - 90.f};
                angVel = side * (180.f + std::fabs(rnd.x) * 280.f);
                delay = std::clamp(diagU * 0.25f + std::fabs(rnd.y) * 0.04f, 0.f, 0.30f);
                break;
            }
            case ShatterPattern::Explosion: {
                sf::Vector2f dir = center - impact;
                float dist = std::sqrt(dir.x * dir.x + dir.y * dir.y);
                if (dist > 0.001f) dir /= dist; else dir = {rnd.x, rnd.y};
                float speed = 580.f + (1.f - std::min(1.f, dist / (w * 0.7f))) * 460.f + std::fabs(rnd.x) * 260.f;
                vel = {dir.x * speed, dir.y * speed - 100.f};
                angVel = rnd.x * 680.f;
                delay = std::clamp((dist / (std::max(w, h) * 0.9f)) * 0.14f, 0.f, 0.16f);
                break;
            }
            case ShatterPattern::ShatterDown: {
                float rowU = center.y / std::max(1.f, h);
                vel = {rnd.x * 130.f, 50.f + std::fabs(rnd.y) * 120.f};
                angVel = rnd.x * 220.f;
                delay = std::clamp((1.f - rowU) * 0.24f + std::fabs(rnd.y) * 0.04f, 0.f, 0.28f);
                break;
            }
            case ShatterPattern::Radial:
            default: {
                sf::Vector2f dir = center - impact;
                float dist = std::sqrt(dir.x * dir.x + dir.y * dir.y);
                if (dist > 0.001f) dir /= dist; else dir = {0.f, -1.f};
                float speed = 200.f + (dist / (w * 0.5f)) * 380.f + std::fabs(rnd.x) * 220.f;
                vel = {dir.x * speed + rnd.x * 130.f, dir.y * speed - 150.f + rnd.y * 100.f};
                angVel = rnd.x * 460.f;
                delay = std::clamp((dist / (std::max(w, h) * 0.7f)) * 0.16f + std::fabs(rnd.y) * 0.06f, 0.f, 0.24f);
                break;
            }
        }

        pushShardTri(p0, p1, p2, center, vel, angVel, delay);
    };

    for (int r = 0; r < gy; ++r) {
        for (int c = 0; c < gx; ++c) {
            sf::Vector2f a = pts[r][c];
            sf::Vector2f b = pts[r][c + 1];
            sf::Vector2f d = pts[r + 1][c + 1];
            sf::Vector2f e = pts[r + 1][c];
            float splitRnd = hash2(r * 41 + c, c * 59 + r).x;
            if (splitRnd >= 0.f) {
                emitTriShard(a, b, d);
                emitTriShard(a, d, e);
            } else {
                emitTriShard(a, b, e);
                emitTriShard(b, d, e);
            }
        }
    }
}

void Transition::renderShatter(sf::RenderWindow& window) {
    if (!m_hasCapture) { renderFade(window); return; }

    sf::Vector2u ws = window.getSize();
    float w = static_cast<float>(ws.x), h = static_cast<float>(ws.y);

    if (m_shatterShards.empty()) {
        int cols = m_current.customIntParam > 0 ? m_current.customIntParam : m_shatterCols;
        int rows = m_current.customParam1 > 0.f ? static_cast<int>(m_current.customParam1) : m_shatterRows;
        if (m_shatterRandomGrid) {
            cols = 6 + static_cast<int>(m_shatterSeed % 11u);
            rows = 4 + static_cast<int>((m_shatterSeed >> 5) % 6u);
        }
        buildShatterShards(w, h, cols, rows);
    }

    float p = m_current.progress;
    float dur = std::max(0.1f, m_current.duration);
    const float crackPhase = std::clamp(m_shatterCrackDelay, 0.f, 0.75f);

    // Légère secousse de la vitre fissurée juste avant l'éclatement
    sf::Vector2f impactTremor{0.f, 0.f};
    if (crackPhase > 0.01f && p < crackPhase) {
        float holdU = p / crackPhase;
        float amp = (1.f - holdU * 0.65f) * 2.2f;
        impactTremor = {std::sin(p * 190.f) * amp, std::cos(p * 230.f) * amp};
    }

    sf::VertexArray tris(sf::PrimitiveType::Triangles);
    tris.resize(m_shatterShards.size() * 3);
    sf::VertexArray cracks(sf::PrimitiveType::Lines);

    for (size_t i = 0; i < m_shatterShards.size(); ++i) {
        const auto& s = m_shatterShards[i];
        float rem = std::max(0.05f, 1.f - crackPhase - s.delay * (1.f - crackPhase));
        float localP = std::clamp((p - crackPhase - s.delay * (1.f - crackPhase)) / rem, 0.f, 1.f);
        float tSec = localP * dur;

        sf::Vector2f disp{
            s.velocity.x * tSec + impactTremor.x,
            s.velocity.y * tSec + 0.5f * 1500.f * tSec * tSec + impactTremor.y
        };

        float rad = (s.angularVel * tSec) * 3.14159265f / 180.f;
        float ca = std::cos(rad), sa = std::sin(rad);
        float scale = 1.f - localP * 0.22f;

        auto xform = [&](const sf::Vector2f& pt) -> sf::Vector2f {
            sf::Vector2f rel = (pt - s.center) * scale;
            return {
                s.center.x + disp.x + rel.x * ca - rel.y * sa,
                s.center.y + disp.y + rel.x * sa + rel.y * ca
            };
        };

        uint8_t alpha = static_cast<uint8_t>(std::clamp((1.f - std::pow(localP, 1.6f)) * 255.f, 0.f, 255.f));
        sf::Color col(255, 255, 255, alpha);

        sf::Vector2f q0 = xform(s.p0);
        sf::Vector2f q1 = xform(s.p1);
        sf::Vector2f q2 = xform(s.p2);

        tris[i * 3 + 0] = sf::Vertex{q0, col, s.t0};
        tris[i * 3 + 1] = sf::Vertex{q1, col, s.t1};
        tris[i * 3 + 2] = sf::Vertex{q2, col, s.t2};

        // Fissures radiales et circulaires nettes pendant l'attente et le début de l'éclatement
        float crackEnd = std::max(0.18f, crackPhase + 0.14f);
        if (p < crackEnd) {
            float fadeOut = (p <= crackPhase) ? 1.f : (1.f - (p - crackPhase) / (crackEnd - crackPhase));
            uint8_t crackA = static_cast<uint8_t>(std::clamp(fadeOut * 165.f, 0.f, 165.f));
            sf::Color cc(225, 245, 255, crackA);
            cracks.append(sf::Vertex{q0, cc}); cracks.append(sf::Vertex{q1, cc});
            cracks.append(sf::Vertex{q1, cc}); cracks.append(sf::Vertex{q2, cc});
        }
    }

    sf::RenderStates st(sf::BlendAlpha);
    st.texture = &m_screenCapture.getTexture();
    window.draw(tris, st);
    if (cracks.getVertexCount() > 0) {
        window.draw(cracks, sf::BlendAlpha);
    }
}

void Transition::renderCurtains(sf::RenderWindow& window) {
    sf::Vector2u ws = window.getSize();
    float w = static_cast<float>(ws.x), h = static_cast<float>(ws.y);
    float p = directionalProgress();
    float halfW = (w * 0.5f) * p;

    sf::RectangleShape left({halfW, h});
    left.setPosition({0.f, 0.f});
    left.setFillColor(m_current.color);

    sf::RectangleShape right({halfW, h});
    right.setPosition({w - halfW, 0.f});
    right.setFillColor(m_current.color);

    window.draw(left);
    window.draw(right);
}

void Transition::renderBlinds(sf::RenderWindow& window) {
    sf::Vector2u ws = window.getSize();
    float w = static_cast<float>(ws.x), h = static_cast<float>(ws.y);
    float p = directionalProgress();
    int count = m_current.customIntParam > 0 ? m_current.customIntParam : 12;
    float slatH = h / count;

    sf::VertexArray batch(sf::PrimitiveType::Triangles);
    for (int i = 0; i < count; ++i) {
        float y0 = i * slatH;
        float curH = slatH * p;
        batch.append(sf::Vertex{{0.f, y0}, m_current.color});
        batch.append(sf::Vertex{{w,   y0}, m_current.color});
        batch.append(sf::Vertex{{w,   y0 + curH}, m_current.color});
        batch.append(sf::Vertex{{0.f, y0}, m_current.color});
        batch.append(sf::Vertex{{w,   y0 + curH}, m_current.color});
        batch.append(sf::Vertex{{0.f, y0 + curH}, m_current.color});
    }
    window.draw(batch);
}

void Transition::renderGlitchTear(sf::RenderWindow& window) {
    if (!m_hasCapture) { renderFade(window); return; }
    sf::Vector2u ws = window.getSize();
    float w = static_cast<float>(ws.x), h = static_cast<float>(ws.y);
    auto cs = m_screenCapture.getSize();
    float tw = static_cast<float>(cs.x), th = static_cast<float>(cs.y);
    float p = m_current.progress;

    constexpr int strips = 24;
    float stripH = h / strips;
    float texStripH = th / strips;

    sf::VertexArray batch(sf::PrimitiveType::Triangles);
    for (int i = 0; i < strips; ++i) {
        float y0 = i * stripH;
        float y1 = y0 + stripH;
        float ty0 = i * texStripH;
        float ty1 = ty0 + texStripH;

        float wave = std::sin(i * 3.7f + p * 35.f);
        float shift = wave * p * 140.f;
        uint8_t alpha = static_cast<uint8_t>(std::clamp((1.f - p * 0.85f) * 255.f, 0.f, 255.f));
        sf::Color col(255, 255, 255, alpha);

        batch.append(sf::Vertex{{shift,     y0}, col, {0.f, ty0}});
        batch.append(sf::Vertex{{shift + w, y0}, col, {tw,  ty0}});
        batch.append(sf::Vertex{{shift + w, y1}, col, {tw,  ty1}});
        batch.append(sf::Vertex{{shift,     y0}, col, {0.f, ty0}});
        batch.append(sf::Vertex{{shift + w, y1}, col, {tw,  ty1}});
        batch.append(sf::Vertex{{shift,     y1}, col, {0.f, ty1}});
    }
    sf::RenderStates st(sf::BlendAlpha);
    st.texture = &m_screenCapture.getTexture();
    window.draw(batch, st);
}

void Transition::renderDiamondWipe(sf::RenderWindow& window) {
    sf::Vector2u ws = window.getSize();
    float w = static_cast<float>(ws.x), h = static_cast<float>(ws.y);
    float p = directionalProgress();
    const int cols = 16, rows = 9;
    float cw = w / cols, ch = h / rows;
    sf::VertexArray batch(sf::PrimitiveType::Triangles);
    for (int r = 0; r < rows; ++r) {
        for (int c = 0; c < cols; ++c) {
            float delay = ((c / static_cast<float>(cols)) + (r / static_cast<float>(rows))) * 0.25f;
            float lp = std::clamp((p - delay * 0.5f) / 0.65f, 0.f, 1.f);
            if (lp <= 0.f) continue;
            float cx = (c + 0.5f) * cw;
            float cy = (r + 0.5f) * ch;
            float rx = cw * 1.10f * lp;
            float ry = ch * 1.10f * lp;
            sf::Vector2f top{cx, cy - ry}, right{cx + rx, cy}, bot{cx, cy + ry}, left{cx - rx, cy};
            batch.append(sf::Vertex{top, m_current.color});
            batch.append(sf::Vertex{right, m_current.color});
            batch.append(sf::Vertex{bot, m_current.color});
            batch.append(sf::Vertex{top, m_current.color});
            batch.append(sf::Vertex{bot, m_current.color});
            batch.append(sf::Vertex{left, m_current.color});
        }
    }
    window.draw(batch);
}

void Transition::renderSplit(sf::RenderWindow& window, bool horizontal) {
    sf::Vector2u ws = window.getSize();
    float w = static_cast<float>(ws.x), h = static_cast<float>(ws.y);
    float p = directionalProgress();
    if (horizontal) {
        float hh = (h * 0.5f) * p;
        sf::RectangleShape top({w, hh}); top.setPosition({0.f, 0.f}); top.setFillColor(m_current.color);
        sf::RectangleShape bot({w, hh}); bot.setPosition({0.f, h - hh}); bot.setFillColor(m_current.color);
        window.draw(top); window.draw(bot);
    } else {
        float hw = (w * 0.5f) * p;
        sf::RectangleShape left({hw, h}); left.setPosition({0.f, 0.f}); left.setFillColor(m_current.color);
        sf::RectangleShape right({hw, h}); right.setPosition({w - hw, 0.f}); right.setFillColor(m_current.color);
        window.draw(left); window.draw(right);
    }
}

void Transition::renderTVShutdown(sf::RenderWindow& window) {
    sf::Vector2u ws = window.getSize();
    float w = static_cast<float>(ws.x), h = static_cast<float>(ws.y);
    float p = m_current.progress;

    sf::RectangleShape bg({w, h});
    bg.setFillColor(m_current.color);
    window.draw(bg);

    // Helper : faisceau horizontal doux à bords dégradés (alpha=0 en haut/bas/gauche/droite -> zéro bord rigide)
    auto drawSoftBeam = [&](float cx, float cy, float halfW, float halfH, sf::Color coreCol, sf::Color outerCol) {
        sf::VertexArray v(sf::PrimitiveType::Triangles);
        float xL = cx - halfW, xR = cx + halfW;
        float xInL = cx - halfW * 0.72f, xInR = cx + halfW * 0.72f;
        float yT = cy - halfH, yB = cy + halfH;
        sf::Color zero(outerCol.r, outerCol.g, outerCol.b, 0);
        // Bande centrale (xInL..xInR) : haut->centre et centre->bas
        auto quad = [&](sf::Vector2f a, sf::Color ca, sf::Vector2f b, sf::Color cb,
                        sf::Vector2f c, sf::Color cc, sf::Vector2f d, sf::Color cd) {
            v.append({a, ca}); v.append({b, cb}); v.append({c, cc});
            v.append({a, ca}); v.append({c, cc}); v.append({d, cd});
        };
        // Centre : dégradé vertical doux
        quad({xInL, yT}, zero, {xInR, yT}, zero, {xInR, cy}, coreCol, {xInL, cy}, coreCol);
        quad({xInL, cy}, coreCol, {xInR, cy}, coreCol, {xInR, yB}, zero, {xInL, yB}, zero);
        // Pointes gauche et droite : s'effilent en transparence
        quad({xL, cy}, zero, {xInL, yT}, zero, {xInL, cy}, coreCol, {xL, cy}, zero);
        quad({xL, cy}, zero, {xInL, cy}, coreCol, {xInL, yB}, zero, {xL, cy}, zero);
        quad({xInR, yT}, zero, {xR, cy}, zero, {xR, cy}, zero, {xInR, cy}, coreCol);
        quad({xInR, cy}, coreCol, {xR, cy}, zero, {xR, cy}, zero, {xInR, yB}, zero);
        window.draw(v, sf::BlendAdd);
    };

    // Phase 1 (0.00 -> 0.46) : la scène réelle s'écrase verticalement avec un halo doux au centre
    if (p < 0.46f) {
        float t = p / 0.46f;
        float easeT = t * t * (2.f - t);
        float scaleY = std::max(0.004f, 1.f - easeT * 0.996f);
        float scaleX = 1.f + easeT * 0.03f;

        if (m_hasCapture) {
            sf::Sprite spr(m_screenCapture.getTexture());
            auto cs = m_screenCapture.getSize();
            spr.setOrigin({cs.x * 0.5f, cs.y * 0.5f});
            spr.setPosition({w * 0.5f, h * 0.5f});
            spr.setScale({(w / cs.x) * scaleX, (h / cs.y) * scaleY});
            window.draw(spr);
        }

        uint8_t glowA = static_cast<uint8_t>(std::clamp(easeT * 210.f, 0.f, 210.f));
        float beamHalfH = std::max(4.f, h * scaleY * 0.55f);
        drawSoftBeam(w * 0.5f, h * 0.5f, w * 0.5f * scaleX, beamHalfH,
                     sf::Color(235, 250, 255, glowA), sf::Color(120, 210, 255, 0));
        return;
    }

    // Phase 2 (0.46 -> 0.82) : faisceau fin et effilé qui se rétracte vers le centre
    if (p < 0.82f) {
        float t = (p - 0.46f) / 0.36f;
        float easeT = t * t * (3.f - 2.f * t);
        float halfW = std::max(4.f, (w * 0.5f) * (1.f - easeT));
        float haloH = 14.f * (1.f - easeT * 0.45f);
        float coreH = 2.5f * (1.f - easeT * 0.3f);

        drawSoftBeam(w * 0.5f, h * 0.5f, halfW + 18.f, haloH,
                     sf::Color(110, 210, 255, 110), sf::Color(80, 180, 255, 0));
        drawSoftBeam(w * 0.5f, h * 0.5f, halfW, coreH,
                     sf::Color(255, 255, 255, 245), sf::Color(200, 245, 255, 0));
        return;
    }

    // Phase 3 (0.82 -> 1.00) : point de phosphore radial dégradé qui s'éteint doucement
    float t = (p - 0.82f) / 0.18f;
    float fade = (1.f - t) * (1.f - t);
    float rOuter = 38.f * (0.35f + 0.65f * fade);
    sf::Vector2f c{w * 0.5f, h * 0.5f};

    constexpr int segs = 28;
    sf::VertexArray fan(sf::PrimitiveType::TriangleFan, segs + 2);
    fan[0] = sf::Vertex{c, sf::Color(255, 255, 255, static_cast<uint8_t>(255.f * fade))};
    for (int i = 0; i <= segs; ++i) {
        float a = (i * 2.f * 3.14159265f) / segs;
        fan[i + 1] = sf::Vertex{c + sf::Vector2f{std::cos(a) * rOuter, std::sin(a) * rOuter},
                                sf::Color(120, 220, 255, 0)};
    }
    window.draw(fan, sf::BlendAdd);
}

void Transition::renderIrisBox(sf::RenderWindow& window) {
    sf::Vector2u ws = window.getSize();
    float w = static_cast<float>(ws.x), h = static_cast<float>(ws.y);
    float p = directionalProgress();
    float bw = (w * 0.5f) * p;
    float bh = (h * 0.5f) * p;
    sf::RectangleShape top({w, bh}); top.setFillColor(m_current.color);
    sf::RectangleShape bot({w, bh}); bot.setPosition({0.f, h - bh}); bot.setFillColor(m_current.color);
    sf::RectangleShape left({bw, h}); left.setFillColor(m_current.color);
    sf::RectangleShape right({bw, h}); right.setPosition({w - bw, 0.f}); right.setFillColor(m_current.color);
    window.draw(top); window.draw(bot); window.draw(left); window.draw(right);
}


void Transition::renderDissolve(sf::RenderWindow& window) {
    int idx = std::max(0, std::min(8, static_cast<int>(m_dissolveStyle)));
    if (!m_hasCapture || !m_dissolveReady[idx]) {
        renderFade(window);
        return;
    }

    sf::Vector2u ws = window.getSize();
    float w = static_cast<float>(ws.x), h = static_cast<float>(ws.y);
    float p = directionalProgress();

    sf::RectangleShape backdrop({w, h});
    sf::Color bgCol = (m_current.color.a > 0) ? m_current.color : sf::Color(8, 10, 18);
    bgCol.a = 255;
    backdrop.setFillColor(bgCol);
    window.draw(backdrop);

    sf::Sprite capturedSprite(m_screenCapture.getTexture());
    auto cs = m_screenCapture.getSize();
    capturedSprite.setScale({w / static_cast<float>(cs.x), h / static_cast<float>(cs.y)});

    sf::Shader& shader = m_dissolveShaders[idx];
    shader.setUniform("u_texture", m_screenCapture.getTexture());
    shader.setUniform("u_progress", p);
    shader.setUniform("u_aspect", w / std::max(1.f, h));
    shader.setUniform("u_color", sf::Glsl::Vec4(
        m_dissolveColor.r / 255.f, m_dissolveColor.g / 255.f,
        m_dissolveColor.b / 255.f, m_dissolveColor.a / 255.f));

    if (idx == 0 || idx == 2 || idx == 4 || idx == 6) {
        shader.setUniform("u_time", m_dissolveTime);
    }
    if (idx == 0 || idx == 2 || idx == 3 || idx == 4 || idx == 5 || idx == 7 || idx == 8) {
        shader.setUniform("u_mask", m_dissolveNoiseTex);
    }

    window.draw(capturedSprite, &shader);
}

} // namespace Effects
} // namespace win