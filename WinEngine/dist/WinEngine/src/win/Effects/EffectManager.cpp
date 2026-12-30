#include "win/Effects/EffectManager.hpp"
#include <win/Utils/Logger.hpp>
#include <algorithm>
#include <cmath>

namespace win {
namespace Effects {

namespace {

const std::string SFML_VERTEX_SHADER = R"(
    #version 120
    varying vec2 vTexCoord;
    void main() {
        gl_Position = gl_ModelViewProjectionMatrix * gl_Vertex;
        gl_TexCoord[0] = gl_TextureMatrix[0] * gl_MultiTexCoord0;
        vTexCoord = gl_TexCoord[0].xy;
    }
)";

// =========================================================
// SHADERS GLSL 120 STRICTS
// =========================================================

const char* s_shakeFrag = R"(#version 120
varying vec2 vTexCoord;
uniform sampler2D u_texture;
uniform float u_progress;
uniform float u_intensity;
uniform float u_time;

void main() {
    float decay = 1.0 - u_progress;
    float strength = clamp(u_intensity, 0.0, 5.0) * decay;
    vec2 centered = vTexCoord - vec2(0.5);
    centered *= (1.0 - 0.012 * min(strength, 1.5));
    vec2 offset = vec2(
        sin(u_time * 62.0) * 0.0045 + cos(u_time * 97.0) * 0.002,
        cos(u_time * 53.0) * 0.0045 + sin(u_time * 83.0) * 0.002
    ) * strength;
    vec2 uv = clamp(centered + vec2(0.5) + offset, vec2(0.001), vec2(0.999));
    gl_FragColor = texture2D(u_texture, uv);
}
)";

const char* s_flashFrag = R"(#version 120
varying vec2 vTexCoord;
uniform sampler2D u_texture;
uniform float u_progress;
uniform vec4 u_color;

void main() {
    vec4 base = texture2D(u_texture, vTexCoord);
    float amount = (1.0 - u_progress) * u_color.a;
    gl_FragColor = vec4(mix(base.rgb, u_color.rgb, amount), base.a);
}
)";

const char* s_chromaticFrag = R"(#version 120
varying vec2 vTexCoord;
uniform sampler2D u_texture;
uniform float u_progress;
uniform float u_intensity;

void main() {
    float env = sin(u_progress * 3.14159265);
    float amount = u_intensity * 0.012 * env;
    vec2 dir = vTexCoord - vec2(0.5);
    float r = texture2D(u_texture, clamp(vTexCoord - dir * amount, vec2(0.001), vec2(0.999))).r;
    float g = texture2D(u_texture, vTexCoord).g;
    float b = texture2D(u_texture, clamp(vTexCoord + dir * amount, vec2(0.001), vec2(0.999))).b;
    float a = texture2D(u_texture, vTexCoord).a;
    gl_FragColor = vec4(r, g, b, a);
}
)";

const char* s_pixelateFrag = R"(#version 120
varying vec2 vTexCoord;
uniform sampler2D u_texture;
uniform float u_intensity;
uniform float u_progress;
uniform vec2 u_resolution;

void main() {
    float env = sin(u_progress * 3.14159265);
    float px = mix(1.0, max(u_intensity, 2.0), env);
    vec2 block = vec2(px) / max(u_resolution, vec2(1.0));
    vec2 snapped = clamp(floor(vTexCoord / block) * block + block * 0.5, vec2(0.001), vec2(0.999));
    gl_FragColor = texture2D(u_texture, snapped);
}
)";

const char* s_vignetteFrag = R"(#version 120
varying vec2 vTexCoord;
uniform sampler2D u_texture;
uniform float u_intensity;

void main() {
    vec4 base = texture2D(u_texture, vTexCoord);
    float dist = distance(vTexCoord, vec2(0.5));
    float vig = smoothstep(0.32, 0.92, dist) * clamp(u_intensity, 0.0, 1.0);
    gl_FragColor = vec4(base.rgb * (1.0 - vig), base.a);
}
)";

const char* s_blurFrag = R"(#version 120
varying vec2 vTexCoord;
uniform sampler2D u_texture;
uniform vec2 u_direction;
uniform float u_intensity;
uniform vec2 u_resolution;

void main() {
    vec2 stepUv = (u_direction / max(u_resolution, vec2(1.0))) * max(u_intensity, 0.5);
    vec4 res = texture2D(u_texture, vTexCoord) * 0.227027;
    res += texture2D(u_texture, clamp(vTexCoord + stepUv * 1.0, vec2(0.001), vec2(0.999))) * 0.1945946;
    res += texture2D(u_texture, clamp(vTexCoord - stepUv * 1.0, vec2(0.001), vec2(0.999))) * 0.1945946;
    res += texture2D(u_texture, clamp(vTexCoord + stepUv * 2.0, vec2(0.001), vec2(0.999))) * 0.1216216;
    res += texture2D(u_texture, clamp(vTexCoord - stepUv * 2.0, vec2(0.001), vec2(0.999))) * 0.1216216;
    res += texture2D(u_texture, clamp(vTexCoord + stepUv * 3.0, vec2(0.001), vec2(0.999))) * 0.054054;
    res += texture2D(u_texture, clamp(vTexCoord - stepUv * 3.0, vec2(0.001), vec2(0.999))) * 0.054054;
    res += texture2D(u_texture, clamp(vTexCoord + stepUv * 4.0, vec2(0.001), vec2(0.999))) * 0.016216;
    res += texture2D(u_texture, clamp(vTexCoord - stepUv * 4.0, vec2(0.001), vec2(0.999))) * 0.016216;
    gl_FragColor = res;
}
)";

const char* s_bloomThreshFrag = R"(#version 120
varying vec2 vTexCoord;
uniform sampler2D u_texture;
uniform float u_intensity;

void main() {
    vec4 c = texture2D(u_texture, vTexCoord);
    float lum = dot(c.rgb, vec3(0.2126, 0.7152, 0.0722));
    float mask = smoothstep(u_intensity * 0.5, u_intensity + 0.35, lum);
    gl_FragColor = vec4(c.rgb * mask, c.a);
}
)";

const char* s_bloomCombineFrag = R"(#version 120
varying vec2 vTexCoord;
uniform sampler2D u_texture;
uniform sampler2D u_mask;
uniform float u_intensity;

void main() {
    vec4 base = texture2D(u_texture, vTexCoord);
    vec4 glow = texture2D(u_mask, vTexCoord);
    gl_FragColor = vec4(base.rgb + glow.rgb * u_intensity, base.a);
}
)";

// =========================================================
// 9 SHADERS DISSOLVE SEPARES (terminaison 100% propre a p=1.0)
// =========================================================

// 0 : RunicFlux (teleportation/dematerialisation cyan lumineuse a fils d'energie montants)
const char* s_dissolve0Frag = R"(#version 120
varying vec2 vTexCoord;
uniform sampler2D u_texture;
uniform sampler2D u_mask;
uniform float u_progress;
uniform float u_time;
uniform vec4 u_color;

float hash21(vec2 p) {
    return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453);
}

void main() {
    vec4 base = texture2D(u_texture, vTexCoord);
    if (base.a < 0.01) { gl_FragColor = vec4(0.0); return; }

    float p = clamp(u_progress, 0.0, 1.0);
    float endFade = 1.0 - smoothstep(0.86, 1.0, p);
    vec3 rimCol = (u_color.a > 0.05) ? u_color.rgb : vec3(0.18, 0.88, 1.0);

    // Balayage de bas en haut (en UV SFML/OpenGL, y=1 est en bas ou en haut selon FBO; on utilise abs + bruit doux)
    float noise = texture2D(u_mask, vTexCoord * 2.5).r;
    float sweep = (1.0 - vTexCoord.y) * 0.78 + noise * 0.22;
    float front = p * 1.28 - 0.04;
    float diff = sweep - front;

    // Fils d'energie verticaux et particules montantes derriere le front
    if (diff < 0.0) {
        float colId = floor(vTexCoord.x * 80.0);
        float colRnd = hash21(vec2(colId, 3.7));
        float stream = step(0.45, colRnd) * smoothstep(-0.32, 0.0, diff);
        float spark = step(0.82, hash21(vec2(colId, floor(vTexCoord.y * 40.0 + u_time * 12.0))));
        float alpha = base.a * (stream * 0.55 + spark * stream * 0.45) * endFade;
        vec3 energy = mix(rimCol, vec3(0.85, 0.98, 1.0), spark * 0.7);
        gl_FragColor = vec4(energy * 1.25, alpha);
        return;
    }

    float edge = 1.0 - smoothstep(0.0, 0.11, diff);
    float hot = 1.0 - smoothstep(0.0, 0.035, diff);
    vec3 glowCol = mix(rimCol, vec3(0.9, 0.99, 1.0), hot);
    vec3 col = mix(base.rgb, glowCol * 1.35, edge);
    gl_FragColor = vec4(col, base.a * endFade);
}
)";

// 1 : PrismShatter (eclats triangulaires bleus/blancs)
const char* s_dissolve1Frag = R"(#version 120
varying vec2 vTexCoord;
uniform sampler2D u_texture;
uniform float u_progress;
uniform vec4 u_color;

float hash21(vec2 p) {
    return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453);
}

void main() {
    vec4 base = texture2D(u_texture, vTexCoord);
    if (base.a < 0.01) { gl_FragColor = vec4(0.0); return; }

    float p = clamp(u_progress, 0.0, 1.0);
    float endFade = 1.0 - smoothstep(0.86, 1.0, p);
    vec3 rimCol = (u_color.a > 0.05) ? u_color.rgb : vec3(0.45, 0.90, 1.0);
    vec2 grid = vTexCoord * vec2(22.0, 22.0);
    vec2 cell = floor(grid);
    vec2 f = fract(grid);
    float tri = (f.x + f.y > 1.0) ? 1.0 : 0.0;
    float id = hash21(cell + vec2(tri * 13.7, tri * 5.3));
    float thresh = (1.0 - vTexCoord.y) * 0.55 + id * 0.45;
    float diff = thresh - p * 1.25;
    if (diff < 0.0) {
        float shard = smoothstep(-0.22, 0.0, diff) * step(0.35, id) * endFade;
        gl_FragColor = vec4(mix(rimCol, vec3(1.0), 0.55), base.a * shard * 0.9);
        return;
    }
    float edgeGlow = 1.0 - smoothstep(0.0, 0.10, diff);
    vec3 col = mix(base.rgb, vec3(0.95, 0.98, 1.0) * 0.6 + rimCol * 0.7, edgeGlow);
    gl_FragColor = vec4(col, base.a * endFade);
}
)";

// 2 : BlightVapor (mort d'ennemi : noircissement + fumee violet/magenta + braises ascendantes)
const char* s_dissolve2Frag = R"(#version 120
varying vec2 vTexCoord;
uniform sampler2D u_texture;
uniform sampler2D u_mask;
uniform float u_progress;
uniform float u_time;
uniform vec4 u_color;

float hash21(vec2 p) {
    return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453);
}

void main() {
    vec4 base = texture2D(u_texture, vTexCoord);
    if (base.a < 0.01) { gl_FragColor = vec4(0.0); return; }

    float p = clamp(u_progress, 0.0, 1.0);
    float endFade = 1.0 - smoothstep(0.85, 1.0, p);
    vec3 rimCol = (u_color.a > 0.05) ? u_color.rgb : vec3(0.95, 0.20, 0.92);

    vec2 swirlUv = vTexCoord * 2.4 + vec2(sin(vTexCoord.y * 12.0 + u_time * 3.0) * 0.08, -u_time * 0.22);
    float n = texture2D(u_mask, swirlUv).r * 0.62 + (1.0 - vTexCoord.y) * 0.38;
    float diff = n - p * 1.28;
    if (diff < 0.0) {
        float spark = step(0.86, hash21(floor(vTexCoord * 56.0 + vec2(0.0, u_time * 5.0))));
        float wisp = smoothstep(-0.26, 0.0, diff) * endFade;
        vec3 smoke = mix(vec3(0.08, 0.03, 0.14), rimCol * 1.4, spark);
        gl_FragColor = vec4(smoke, base.a * wisp * (0.45 + 0.55 * spark));
        return;
    }
    float darkBand = 1.0 - smoothstep(0.0, 0.16, diff);
    float hotEdge = 1.0 - smoothstep(0.0, 0.05, diff);
    vec3 darkPurple = mix(base.rgb, vec3(0.10, 0.04, 0.18), darkBand * 0.88);
    gl_FragColor = vec4(mix(darkPurple, rimCol * 1.4, hotEdge), base.a * endFade);
}
)";

// 3 : EmberAsh (braise & cendre fine)
const char* s_dissolve3Frag = R"(#version 120
varying vec2 vTexCoord;
uniform sampler2D u_texture;
uniform sampler2D u_mask;
uniform float u_progress;
uniform vec4 u_color;

void main() {
    vec4 base = texture2D(u_texture, vTexCoord);
    if (base.a < 0.01) { gl_FragColor = vec4(0.0); return; }

    float p = clamp(u_progress, 0.0, 1.0);
    float endFade = 1.0 - smoothstep(0.88, 1.0, p);
    vec3 rimCol = (u_color.a > 0.05) ? u_color.rgb : vec3(1.0, 0.42, 0.08);
    float n = texture2D(u_mask, vTexCoord * 2.5).r * 0.7 + texture2D(u_mask, vTexCoord * 6.0).r * 0.3;
    float diff = n - p * 1.15;
    if (diff < 0.0) { gl_FragColor = vec4(0.0); return; }
    float outerChar = smoothstep(0.0, 0.065, diff);
    float hotRim = 1.0 - smoothstep(0.01, 0.05, diff);
    vec3 ember = mix(rimCol, vec3(1.0, 0.92, 0.55), hotRim);
    gl_FragColor = vec4(mix(ember, base.rgb, outerChar), base.a * endFade);
}
)";

// 4 : VoidRift (faille du neant)
const char* s_dissolve4Frag = R"(#version 120
varying vec2 vTexCoord;
uniform sampler2D u_texture;
uniform sampler2D u_mask;
uniform float u_progress;
uniform float u_time;
uniform vec4 u_color;

void main() {
    vec4 base = texture2D(u_texture, vTexCoord);
    if (base.a < 0.01) { gl_FragColor = vec4(0.0); return; }

    float p = clamp(u_progress, 0.0, 1.0);
    float endFade = 1.0 - smoothstep(0.88, 1.0, p);
    vec3 rimCol = (u_color.a > 0.05) ? u_color.rgb : vec3(0.75, 0.25, 1.0);
    float n = texture2D(u_mask, vTexCoord * 2.4 + vec2(u_time * 0.08, -u_time * 0.05)).r;
    float distC = distance(vTexCoord, vec2(0.5)) * 0.45 + n * 0.55;
    float diff = distC - p * 1.15;
    if (diff < 0.0) { gl_FragColor = vec4(0.0); return; }
    float edge = 1.0 - smoothstep(0.0, 0.08, diff);
    gl_FragColor = vec4(mix(base.rgb, rimCol * 1.35, edge), base.a * endFade);
}
)";

// 5 : FrostCrystal (cristallisation Voronoi glace)
const char* s_dissolve5Frag = R"(#version 120
varying vec2 vTexCoord;
uniform sampler2D u_texture;
uniform sampler2D u_mask;
uniform float u_progress;
uniform vec4 u_color;

vec2 hash22(vec2 p) {
    return vec2(
        fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453),
        fract(sin(dot(p, vec2(269.5, 183.3))) * 43758.5453)
    );
}

void main() {
    vec4 base = texture2D(u_texture, vTexCoord);
    if (base.a < 0.01) { gl_FragColor = vec4(0.0); return; }

    float p = clamp(u_progress, 0.0, 1.0);
    float endFade = 1.0 - smoothstep(0.88, 1.0, p);
    vec3 rimCol = (u_color.a > 0.05) ? u_color.rgb : vec3(0.72, 0.94, 1.0);
    vec2 stUv = vTexCoord * 16.0;
    vec2 iSt = floor(stUv);
    vec2 fSt = fract(stUv);
    float minD = 1.0;
    for (int y = -1; y <= 1; ++y) {
        for (int x = -1; x <= 1; ++x) {
            vec2 nb = vec2(float(x), float(y));
            vec2 pt = hash22(iSt + nb);
            minD = min(minD, length(nb + pt - fSt));
        }
    }
    float thresh = minD * 0.6 + texture2D(u_mask, vTexCoord * 2.0).r * 0.4;
    float diff = thresh - p * 1.25;
    if (diff < 0.0) { gl_FragColor = vec4(0.0); return; }
    float iceRim = 1.0 - smoothstep(0.0, 0.09, diff);
    gl_FragColor = vec4(mix(base.rgb, mix(rimCol, vec3(1.0), 0.5), iceRim), base.a * endFade);
}
)";

// 6 : CyberSweep (balayage laser + blocs digitaux)
const char* s_dissolve6Frag = R"(#version 120
varying vec2 vTexCoord;
uniform sampler2D u_texture;
uniform float u_progress;
uniform float u_time;
uniform vec4 u_color;

float hash21(vec2 p) {
    return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453);
}

void main() {
    vec4 base = texture2D(u_texture, vTexCoord);
    if (base.a < 0.01) { gl_FragColor = vec4(0.0); return; }

    float p = clamp(u_progress, 0.0, 1.0);
    float endFade = 1.0 - smoothstep(0.88, 1.0, p);
    vec3 rimCol = (u_color.a > 0.05) ? u_color.rgb : vec3(0.0, 1.0, 0.85);
    vec2 blk = floor(vTexCoord * vec2(36.0, 24.0));
    float rnd = hash21(blk + vec2(floor(u_time * 6.0) * 0.01));
    float thresh = vTexCoord.x * 0.7 + rnd * 0.3;
    float diff = thresh - p * 1.15;
    if (diff < 0.0) { gl_FragColor = vec4(0.0); return; }
    float laser = 1.0 - smoothstep(0.0, 0.07, diff);
    gl_FragColor = vec4(mix(base.rgb, rimCol * 1.3, laser), base.a * endFade);
}
)";

// 7 : GoldenDust (poussiere stellaire doree)
const char* s_dissolve7Frag = R"(#version 120
varying vec2 vTexCoord;
uniform sampler2D u_texture;
uniform sampler2D u_mask;
uniform float u_progress;
uniform vec4 u_color;

float hash21(vec2 p) {
    return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453);
}

void main() {
    vec4 base = texture2D(u_texture, vTexCoord);
    if (base.a < 0.01) { gl_FragColor = vec4(0.0); return; }

    float p = clamp(u_progress, 0.0, 1.0);
    float endFade = 1.0 - smoothstep(0.85, 1.0, p);
    vec3 rimCol = (u_color.a > 0.05) ? u_color.rgb : vec3(1.0, 0.86, 0.32);
    float speck = hash21(floor(vTexCoord * 90.0));
    float n = texture2D(u_mask, vTexCoord * 2.2).r * 0.65 + speck * 0.35;
    float diff = n - p * 1.25;
    if (diff < 0.0) {
        float sparkle = smoothstep(-0.18, 0.0, diff) * step(0.85, speck) * endFade;
        gl_FragColor = vec4(vec3(1.0, 0.95, 0.7), base.a * sparkle);
        return;
    }
    float goldRim = 1.0 - smoothstep(0.0, 0.08, diff);
    gl_FragColor = vec4(mix(base.rgb, rimCol * 1.25, goldRim), base.a * endFade);
}
)";

// 8 : AcidMelt (fusion verticale emeraude/cyan)
const char* s_dissolve8Frag = R"(#version 120
varying vec2 vTexCoord;
uniform sampler2D u_texture;
uniform sampler2D u_mask;
uniform float u_progress;
uniform vec4 u_color;

void main() {
    vec4 base = texture2D(u_texture, vTexCoord);
    if (base.a < 0.01) { gl_FragColor = vec4(0.0); return; }

    float p = clamp(u_progress, 0.0, 1.0);
    float endFade = 1.0 - smoothstep(0.88, 1.0, p);
    vec3 rimCol = (u_color.a > 0.05) ? u_color.rgb : vec3(0.28, 0.96, 0.55);
    float drip = sin(vTexCoord.x * 38.0) * 0.08 + texture2D(u_mask, vec2(vTexCoord.x * 3.0, vTexCoord.y)).r * 0.32;
    float thresh = (1.0 - vTexCoord.y) * 0.68 + drip;
    float diff = thresh - p * 1.2;
    if (diff < 0.0) { gl_FragColor = vec4(0.0); return; }
    float glow = 1.0 - smoothstep(0.0, 0.075, diff);
    gl_FragColor = vec4(mix(base.rgb, rimCol * 1.3, glow), base.a * endFade);
}
)";

// Bris de verre toile d'araignee (Voronoi polaire avec fissures fines et eclats qui pivotent)
const char* s_shatterFrag = R"(#version 120
varying vec2 vTexCoord;
uniform sampler2D u_texture;
uniform float u_progress;
uniform float u_intensity;
uniform vec2 u_origin;

float hash21(vec2 p) {
    return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453);
}

void main() {
    vec2 rel = vTexCoord - u_origin;
    float dist = length(rel);
    float ang = (dist > 0.0005) ? atan(rel.y, rel.x) : 0.0;

    // 14 rayons avec legere torsion organique + 6 anneaux concentriques decales
    float sectors = 14.0;
    float rings = 6.0;
    float aNorm = (ang + 3.14159265) / 6.2831853 * sectors + sin(dist * 12.0) * 0.25;
    float secIdx = floor(aNorm);
    float rNorm = dist * rings + (hash21(vec2(secIdx, 1.7)) - 0.5) * 0.45;
    float ringIdx = floor(rNorm);

    vec2 shardId = vec2(secIdx, ringIdx);
    float rnd1 = hash21(shardId);
    float rnd2 = hash21(shardId + vec2(19.3, 7.1));

    // Phase 1 (0..0.22) : propagation des fissures ; Phase 2 : eclatement
    float crackPhase = smoothstep(0.0, 0.20, u_progress);
    float burstPhase = clamp((u_progress - 0.14 - rnd1 * 0.14) / 0.86, 0.0, 1.0);

    vec2 dir = (dist > 0.0005) ? (rel / dist) : vec2(0.0, -1.0);
    float rot = (rnd2 - 0.5) * burstPhase * 0.55 * u_intensity;
    float c = cos(rot);
    float s = sin(rot);
    vec2 rRel = vec2(c * rel.x - s * rel.y, s * rel.x + c * rel.y);

    vec2 uv = u_origin + rRel - dir * burstPhase * burstPhase * (0.20 + 0.18 * rnd1) * u_intensity;
    if (uv.x < 0.0 || uv.x > 1.0 || uv.y < 0.0 || uv.y > 1.0) {
        gl_FragColor = vec4(0.0);
        return;
    }

    vec4 col = texture2D(u_texture, uv);
    float fAng = abs(fract(aNorm) - 0.5);
    float fRad = abs(fract(rNorm) - 0.5);
    float crackLine = step(0.482, max(fAng, fRad)) * crackPhase * (1.0 - burstPhase);
    col.rgb = mix(col.rgb, vec3(0.88, 0.96, 1.0), crackLine * 0.65);
    float fade = 1.0 - smoothstep(0.65, 1.0, burstPhase);
    gl_FragColor = vec4(col.rgb, col.a * fade);
}
)";

const char* s_pixelExplosionFrag = R"(#version 120
varying vec2 vTexCoord;
uniform sampler2D u_texture;
uniform float u_progress;
uniform float u_intensity;
uniform vec2 u_origin;

float hash21(vec2 p) {
    return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453);
}

void main() {
    float grid = 36.0;
    vec2 id = floor(vTexCoord * grid);
    vec2 center = (id + vec2(0.5)) / grid;
    float rnd = hash21(id);
    vec2 rawDir = center - u_origin;
    float dirLen = length(rawDir);
    vec2 dir = (dirLen > 0.0005) ? (rawDir / dirLen) : vec2(0.0, -1.0);
    float lp = clamp((u_progress * 1.15 - dirLen * 0.15), 0.0, 1.0);
    vec2 offset = dir * lp * lp * (0.18 + 0.22 * rnd) * u_intensity;
    vec2 sampleUv = vTexCoord - offset;
    if (sampleUv.x < 0.0 || sampleUv.x > 1.0 || sampleUv.y < 0.0 || sampleUv.y > 1.0) {
        gl_FragColor = vec4(0.0);
        return;
    }
    vec4 col = texture2D(u_texture, sampleUv);
    float fade = 1.0 - smoothstep(0.55, 1.0, lp);
    gl_FragColor = vec4(col.rgb, col.a * fade);
}
)";

const char* s_rippleFrag = R"(#version 120
varying vec2 vTexCoord;
uniform sampler2D u_texture;
uniform float u_progress;
uniform float u_intensity;
uniform vec2 u_origin;

void main() {
    vec2 diffVec = vTexCoord - u_origin;
    float dist = length(diffVec);
    vec2 dir = (dist > 0.0005) ? (diffVec / dist) : vec2(0.0);
    float radius = u_progress * 0.85;
    float band = dist - radius;
    float env = exp(-band * band * 120.0) * (1.0 - u_progress);
    float wave = sin(band * 48.0) * env * 0.016 * u_intensity;
    vec2 uv = clamp(vTexCoord + dir * wave, vec2(0.001), vec2(0.999));
    gl_FragColor = texture2D(u_texture, uv);
}
)";

const char* s_radialBlurFrag = R"(#version 120
varying vec2 vTexCoord;
uniform sampler2D u_texture;
uniform float u_intensity;
uniform float u_progress;
uniform vec2 u_origin;

void main() {
    float env = sin(u_progress * 3.14159265);
    vec2 dir = u_origin - vTexCoord;
    vec4 res = vec4(0.0);
    for (int i = 0; i < 12; ++i) {
        float t = (float(i) / 12.0) * u_intensity * env * 0.11;
        res += texture2D(u_texture, clamp(vTexCoord + dir * t, vec2(0.001), vec2(0.999)));
    }
    gl_FragColor = res / 12.0;
}
)";

const char* s_grayscaleFrag = R"(#version 120
varying vec2 vTexCoord;
uniform sampler2D u_texture;
uniform float u_intensity;
uniform float u_progress;

void main() {
    vec4 c = texture2D(u_texture, vTexCoord);
    float env = sin(u_progress * 3.14159265);
    float gray = dot(c.rgb, vec3(0.299, 0.587, 0.114));
    gl_FragColor = vec4(mix(c.rgb, vec3(gray), clamp(u_intensity * env, 0.0, 1.0)), c.a);
}
)";

const char* s_sepiaFrag = R"(#version 120
varying vec2 vTexCoord;
uniform sampler2D u_texture;
uniform float u_intensity;
uniform float u_progress;

void main() {
    vec4 c = texture2D(u_texture, vTexCoord);
    float env = sin(u_progress * 3.14159265);
    vec3 sep = vec3(
        dot(c.rgb, vec3(0.393, 0.769, 0.189)),
        dot(c.rgb, vec3(0.349, 0.686, 0.168)),
        dot(c.rgb, vec3(0.272, 0.534, 0.131))
    );
    gl_FragColor = vec4(mix(c.rgb, sep, clamp(u_intensity * env, 0.0, 1.0)), c.a);
}
)";

const char* s_invertFrag = R"(#version 120
varying vec2 vTexCoord;
uniform sampler2D u_texture;
uniform float u_intensity;
uniform float u_progress;

void main() {
    vec4 c = texture2D(u_texture, vTexCoord);
    float env = sin(u_progress * 3.14159265);
    gl_FragColor = vec4(mix(c.rgb, vec3(1.0) - c.rgb, clamp(u_intensity * env, 0.0, 1.0)), c.a);
}
)";

const char* s_glitchFrag = R"(#version 120
varying vec2 vTexCoord;
uniform sampler2D u_texture;
uniform float u_progress;
uniform float u_intensity;
uniform float u_time;

float rand1(float x) {
    return fract(sin(x * 12.9898) * 43758.5453);
}

void main() {
    float env = sin(u_progress * 3.14159265);
    float strength = u_intensity * env;
    float band = floor(vTexCoord.y * 34.0);
    float tick = floor(u_time * 22.0);
    float n = rand1(band + tick);
    float shift = (n > 0.84) ? (rand1(band * 3.1 + tick) - 0.5) * 0.022 * strength : 0.0;
    vec2 uv = vec2(clamp(vTexCoord.x + shift, 0.001, 0.999), vTexCoord.y);
    float rgbOff = 0.005 * strength * (0.5 + 0.5 * sin(u_time * 32.0));
    float r = texture2D(u_texture, vec2(clamp(uv.x + rgbOff, 0.001, 0.999), uv.y)).r;
    float g = texture2D(u_texture, uv).g;
    float b = texture2D(u_texture, vec2(clamp(uv.x - rgbOff, 0.001, 0.999), uv.y)).b;
    float a = texture2D(u_texture, uv).a;
    gl_FragColor = vec4(r, g, b, a);
}
)";

const char* s_crtFrag = R"(#version 120
varying vec2 vTexCoord;
uniform sampler2D u_texture;
uniform float u_intensity;
uniform vec2 u_resolution;

void main() {
    vec2 centered = vTexCoord * 2.0 - vec2(1.0);
    float r2 = dot(centered, centered);
    vec2 uv = clamp(centered * (1.0 + 0.018 * u_intensity * r2) * 0.5 + vec2(0.5), vec2(0.001), vec2(0.999));
    vec4 col = texture2D(u_texture, uv);
    float scan = sin(uv.y * u_resolution.y * 1.15) * 0.09 * u_intensity;
    float grille = sin(uv.x * u_resolution.x * 1.5) * 0.03 * u_intensity;
    col.rgb -= vec3(scan + grille);
    vec2 d = uv - vec2(0.5);
    float vig = 1.0 - dot(d, d) * 0.25 * u_intensity;
    gl_FragColor = vec4(max(col.rgb * vig, vec3(0.0)), col.a);
}
)";

const char* s_shockwaveFrag = R"(#version 120
varying vec2 vTexCoord;
uniform sampler2D u_texture;
uniform float u_progress;
uniform float u_intensity;
uniform vec2 u_origin;

void main() {
    vec2 diffVec = vTexCoord - u_origin;
    float dist = length(diffVec);
    vec2 dir = (dist > 0.0005) ? (diffVec / dist) : vec2(0.0);
    float radius = u_progress * 0.95;
    float thickness = 0.06;
    float diff = dist - radius;
    vec2 uv = vTexCoord;
    if (abs(diff) < thickness) {
        float ring = (1.0 - abs(diff) / thickness) * (1.0 - u_progress);
        uv = clamp(uv - dir * ring * 0.028 * u_intensity, vec2(0.001), vec2(0.999));
    }
    gl_FragColor = texture2D(u_texture, uv);
}
)";

const char* s_heatHazeFrag = R"(#version 120
varying vec2 vTexCoord;
uniform sampler2D u_texture;
uniform float u_intensity;
uniform float u_time;

void main() {
    float waveX = sin(vTexCoord.y * 42.0 - u_time * 5.5) * 0.0025 * u_intensity;
    float waveY = cos(vTexCoord.x * 28.0 - u_time * 3.8) * 0.0015 * u_intensity;
    vec2 uv = clamp(vTexCoord + vec2(waveX, waveY), vec2(0.001), vec2(0.999));
    gl_FragColor = texture2D(u_texture, uv);
}
)";

const char* s_cinemaBarsFrag = R"(#version 120
varying vec2 vTexCoord;
uniform sampler2D u_texture;
uniform float u_intensity;
uniform float u_progress;

void main() {
    float bar = clamp(u_intensity, 0.02, 0.25);
    float open = (u_progress > 0.0) ? sin(u_progress * 3.14159265) : 1.0;
    float h = bar * open;
    if (vTexCoord.y < h || vTexCoord.y > 1.0 - h) {
        gl_FragColor = vec4(0.0, 0.0, 0.0, 1.0);
        return;
    }
    gl_FragColor = texture2D(u_texture, vTexCoord);
}
)";

const char* s_underwaterFrag = R"(#version 120
varying vec2 vTexCoord;
uniform sampler2D u_texture;
uniform float u_intensity;
uniform float u_time;

void main() {
    vec2 uv = vTexCoord;
    uv.x += sin(uv.y * 16.0 + u_time * 2.2) * 0.003 * u_intensity;
    uv.y += cos(uv.x * 13.0 + u_time * 1.8) * 0.002 * u_intensity;
    vec4 col = texture2D(u_texture, clamp(uv, vec2(0.001), vec2(0.999)));
    vec3 tint = mix(col.rgb, col.rgb * vec3(0.62, 0.90, 1.12), clamp(0.42 * u_intensity, 0.0, 0.85));
    gl_FragColor = vec4(tint, col.a);
}
)";

const char* s_speedLinesFrag = R"(#version 120
varying vec2 vTexCoord;
uniform sampler2D u_texture;
uniform float u_intensity;
uniform float u_progress;
uniform float u_time;

float hash11(float p) {
    return fract(sin(p * 127.1) * 43758.5453);
}

void main() {
    vec4 base = texture2D(u_texture, vTexCoord);
    vec2 d = (vTexCoord - vec2(0.5)) * vec2(1.777, 1.0);
    float dist = length(d);
    float ang = (dist > 0.0005) ? atan(d.y, d.x) : 0.0;

    float tick = floor(u_time * 24.0);
    float sector = floor((ang + 3.14159265) / 6.2831853 * 120.0);
    float rndLen = hash11(sector + tick * 0.13);
    float rndVis = hash11(sector * 3.7 + tick * 0.31);

    // Lignes fines et nettes de longueurs variees sur le pourtour
    float startR = 0.32 + rndLen * 0.34;
    float lineShape = 1.0 - abs(fract((ang + 3.14159265) / 6.2831853 * 120.0) - 0.5) * 2.0;
    float sharpRay = smoothstep(0.62, 0.94, lineShape) * step(0.45, rndVis);
    float radialFade = smoothstep(startR, startR + 0.24, dist);

    float env = (u_progress > 0.0) ? sin(u_progress * 3.14159265) : 1.0;
    float alpha = clamp(sharpRay * radialFade * 0.85 * u_intensity * env, 0.0, 0.92);
    vec3 col = mix(base.rgb, vec3(0.94, 0.98, 1.0), alpha);
    gl_FragColor = vec4(col, base.a);
}
)";

// =========================================================
// SHADERS OBJET
// =========================================================

const char* s_outlineFrag = R"(#version 120
varying vec2 vTexCoord;
uniform sampler2D u_texture;
uniform vec4 u_color;
uniform float u_intensity;
uniform vec2 u_resolution;

void main() {
    vec4 center = texture2D(u_texture, vTexCoord);
    if (center.a > 0.25) {
        gl_FragColor = center;
        return;
    }
    vec2 s = vec2(max(u_intensity, 1.0)) / max(u_resolution, vec2(1.0));
    float a = 0.0;
    a = max(a, texture2D(u_texture, vTexCoord + vec2( s.x,  0.0)).a);
    a = max(a, texture2D(u_texture, vTexCoord + vec2(-s.x,  0.0)).a);
    a = max(a, texture2D(u_texture, vTexCoord + vec2( 0.0,  s.y)).a);
    a = max(a, texture2D(u_texture, vTexCoord + vec2( 0.0, -s.y)).a);
    a = max(a, texture2D(u_texture, vTexCoord + vec2( s.x,  s.y) * 0.75).a);
    a = max(a, texture2D(u_texture, vTexCoord + vec2(-s.x,  s.y) * 0.75).a);
    a = max(a, texture2D(u_texture, vTexCoord + vec2( s.x, -s.y) * 0.75).a);
    a = max(a, texture2D(u_texture, vTexCoord + vec2(-s.x, -s.y) * 0.75).a);
    if (a > 0.2) {
        gl_FragColor = vec4(u_color.rgb, u_color.a * smoothstep(0.2, 0.8, a));
    } else {
        gl_FragColor = vec4(0.0);
    }
}
)";

const char* s_hologramFrag = R"(#version 120
varying vec2 vTexCoord;
uniform sampler2D u_texture;
uniform vec4 u_color;
uniform float u_time;

void main() {
    vec4 base = texture2D(u_texture, vTexCoord);
    if (base.a < 0.05) {
        gl_FragColor = vec4(0.0);
        return;
    }
    float scan = 0.72 + 0.28 * sin(vTexCoord.y * 110.0 + u_time * 9.0);
    float flicker = 0.92 + 0.08 * sin(u_time * 27.0);
    float lum = dot(base.rgb, vec3(0.299, 0.587, 0.114));
    vec3 holo = mix(base.rgb, u_color.rgb * (0.65 + lum * 0.85), 0.72) * scan * flicker;
    gl_FragColor = vec4(holo, base.a * 0.84);
}
)";

const char* s_ghostFrag = R"(#version 120
varying vec2 vTexCoord;
uniform sampler2D u_texture;
uniform vec4 u_color;
uniform float u_time;

void main() {
    vec4 base = texture2D(u_texture, vTexCoord);
    if (base.a < 0.05) {
        gl_FragColor = vec4(0.0);
        return;
    }
    float pulse = 0.52 + 0.18 * sin(u_time * 4.5);
    vec3 col = mix(base.rgb, u_color.rgb, 0.55);
    gl_FragColor = vec4(col, base.a * pulse);
}
)";

const char* s_iceFrag = R"(#version 120
varying vec2 vTexCoord;
uniform sampler2D u_texture;
uniform float u_time;

void main() {
    vec4 base = texture2D(u_texture, vTexCoord);
    if (base.a < 0.05) {
        gl_FragColor = vec4(0.0);
        return;
    }
    float sheen = smoothstep(0.75, 0.98, sin((vTexCoord.x + vTexCoord.y) * 14.0 - u_time * 2.5));
    vec3 iceCol = mix(base.rgb, vec3(0.65, 0.92, 1.0), 0.52) + vec3(0.45) * sheen;
    gl_FragColor = vec4(iceCol, base.a);
}
)";

std::string resolveDissolveKey(const Effect& fx) {
    return "dissolve_" + std::to_string(static_cast<int>(fx.getDissolveStyle()));
}

} // namespace

void EffectsManager::ensureDefaultNoiseTexture() {
    if (m_defaultNoiseTex.getSize().x > 0) return;
    constexpr unsigned int S = 128;
    sf::Image img({S, S}, sf::Color::Black);
    for (unsigned int y = 0; y < S; ++y) {
        for (unsigned int x = 0; x < S; ++x) {
            float v = std::sin(x * 0.21f) * std::cos(y * 0.21f) * 0.5f
                    + std::sin((x + y) * 0.43f) * 0.25f
                    + std::cos((x - y) * 0.67f) * 0.25f;
            float n = std::clamp(0.5f + v * 0.5f, 0.f, 1.f);
            uint8_t b = static_cast<uint8_t>(n * 255.f);
            img.setPixel({x, y}, sf::Color(b, b, b, 255));
        }
    }
    (void)m_defaultNoiseTex.loadFromImage(img);
    m_defaultNoiseTex.setSmooth(true);
    m_defaultNoiseTex.setRepeated(true);
}

void EffectsManager::init(sf::Vector2u windowSize) {
    ensureDefaultNoiseTexture();
    onResize(windowSize);
    loadAllShaders();
}

void EffectsManager::setResolutionScale(float scale) {
    m_resolutionScale = std::clamp(scale, 0.25f, 2.0f);
    if (m_size.x > 0 && m_size.y > 0) {
        onResize(m_size);
    }
}

void EffectsManager::onResize(sf::Vector2u newSize) {
    if (newSize.x == 0 || newSize.y == 0) {
        m_buffersReady = false;
        return;
    }
    m_size = newSize;
    unsigned int rw = std::max(1u, static_cast<unsigned int>(std::lround(newSize.x * m_resolutionScale)));
    unsigned int rh = std::max(1u, static_cast<unsigned int>(std::lround(newSize.y * m_resolutionScale)));
    m_buffersReady = m_texA.resize({rw, rh})
        && m_texB.resize({rw, rh})
        && m_texBlur.resize({rw, rh});
    if (!m_buffersReady) {
        WIN_LOG_ERROR("Failed to resize screen effect render textures");
        return;
    }
    m_texA.setSmooth(true);
    m_texB.setSmooth(true);
    m_texBlur.setSmooth(true);
}

void EffectsManager::loadAllShaders() {
    auto loadDirect = [this](const std::string& name, const char* frag) {
        sf::Shader s;
        if (s.loadFromMemory(SFML_VERTEX_SHADER, frag)) {
            m_shaders[name] = std::move(s);
        } else {
            WIN_LOG_ERROR("Failed to load shader: " + name);
        }
    };

    loadDirect("shake",          s_shakeFrag);
    loadDirect("flash",          s_flashFrag);
    loadDirect("chromatic",      s_chromaticFrag);
    loadDirect("pixelate",       s_pixelateFrag);
    loadDirect("vignette",       s_vignetteFrag);
    loadDirect("blur",           s_blurFrag);
    loadDirect("bloomThreshold", s_bloomThreshFrag);
    loadDirect("bloomCombine",   s_bloomCombineFrag);

    loadDirect("dissolve_0",     s_dissolve0Frag);
    loadDirect("dissolve_1",     s_dissolve1Frag);
    loadDirect("dissolve_2",     s_dissolve2Frag);
    loadDirect("dissolve_3",     s_dissolve3Frag);
    loadDirect("dissolve_4",     s_dissolve4Frag);
    loadDirect("dissolve_5",     s_dissolve5Frag);
    loadDirect("dissolve_6",     s_dissolve6Frag);
    loadDirect("dissolve_7",     s_dissolve7Frag);
    loadDirect("dissolve_8",     s_dissolve8Frag);

    loadDirect("shatter",        s_shatterFrag);
    loadDirect("pixelExplosion", s_pixelExplosionFrag);
    loadDirect("ripple",         s_rippleFrag);
    loadDirect("radialBlur",     s_radialBlurFrag);
    loadDirect("grayscale",      s_grayscaleFrag);
    loadDirect("sepia",          s_sepiaFrag);
    loadDirect("invert",         s_invertFrag);
    loadDirect("glitch",         s_glitchFrag);
    loadDirect("crt",            s_crtFrag);
    loadDirect("shockwave",      s_shockwaveFrag);
    loadDirect("heatHaze",       s_heatHazeFrag);
    loadDirect("cinemaBars",     s_cinemaBarsFrag);
    loadDirect("underwater",     s_underwaterFrag);
    loadDirect("speedLines",     s_speedLinesFrag);
    loadDirect("outline",        s_outlineFrag);
    loadDirect("hologram",       s_hologramFrag);
    loadDirect("ghost",          s_ghostFrag);
    loadDirect("ice",            s_iceFrag);
}

// =========================================================
// RACCOURCIS ECRAN
// =========================================================
void EffectsManager::shake(float duration, float intensity) {
    play({.shaderName = "shake", .target = EffectTarget::Screen, .duration = duration, .intensity = intensity});
}
void EffectsManager::flash(sf::Color color, float duration) {
    play({.shaderName = "flash", .target = EffectTarget::Screen, .duration = duration, .color = color});
}
void EffectsManager::chromaticAberration(float amount, float duration) {
    play({.shaderName = "chromatic", .target = EffectTarget::Screen, .duration = duration, .intensity = amount});
}
void EffectsManager::vignette(float intensity, float duration) {
    play({.shaderName = "vignette", .target = EffectTarget::Screen, .duration = duration, .intensity = intensity});
}
void EffectsManager::pixelate(float pixelSize, float duration) {
    play({.shaderName = "pixelate", .target = EffectTarget::Screen, .duration = duration, .intensity = pixelSize});
}
void EffectsManager::gaussianBlur(float amount, float duration) {
    play({.shaderName = "blur", .target = EffectTarget::Screen, .duration = duration, .intensity = amount});
}
void EffectsManager::bloom(float intensity, float duration) {
    play({.shaderName = "bloom", .target = EffectTarget::Screen, .duration = duration, .intensity = intensity});
}
void EffectsManager::dissolve(sf::Texture& mask, float duration, std::function<void()> onComplete) {
    play({.shaderName = "dissolve", .target = EffectTarget::Screen, .texture = &mask,
          .duration = duration, .color = sf::Color::Transparent,
          .dissolveStyle = DissolveStyle::EmberAsh, .onComplete = std::move(onComplete)});
}
void EffectsManager::dissolve(float duration, DissolveStyle style, sf::Color edgeColor, std::function<void()> onComplete) {
    ensureDefaultNoiseTexture();
    play({.shaderName = "dissolve", .target = EffectTarget::Screen, .texture = &m_defaultNoiseTex,
          .duration = duration, .color = edgeColor,
          .dissolveStyle = style, .onComplete = std::move(onComplete)});
}
void EffectsManager::screenShatter(sf::Vector2f originNormalized, float duration,
                                   float intensity, std::function<void()> onComplete) {
    play({.shaderName = "shatter", .target = EffectTarget::Screen, .duration = duration,
          .intensity = intensity, .origin = originNormalized, .onComplete = std::move(onComplete)});
}
void EffectsManager::pixelExplosion(sf::Vector2f originNormalized, float duration,
                                    float intensity, std::function<void()> onComplete) {
    play({.shaderName = "pixelExplosion", .target = EffectTarget::Screen, .duration = duration,
          .intensity = intensity, .origin = originNormalized, .onComplete = std::move(onComplete)});
}
void EffectsManager::ripple(sf::Vector2f originNormalized, float duration, float intensity) {
    play({.shaderName = "ripple", .target = EffectTarget::Screen, .duration = duration,
          .intensity = intensity, .origin = originNormalized});
}
void EffectsManager::radialBlur(sf::Vector2f originNormalized, float intensity, float duration) {
    play({.shaderName = "radialBlur", .target = EffectTarget::Screen, .duration = duration,
          .intensity = intensity, .origin = originNormalized});
}
void EffectsManager::grayscale(float intensity, float duration) {
    play({.shaderName = "grayscale", .target = EffectTarget::Screen, .duration = duration, .intensity = intensity});
}
void EffectsManager::sepia(float intensity, float duration) {
    play({.shaderName = "sepia", .target = EffectTarget::Screen, .duration = duration, .intensity = intensity});
}
void EffectsManager::invertColors(float duration) {
    play({.shaderName = "invert", .target = EffectTarget::Screen, .duration = duration, .intensity = 1.f});
}
void EffectsManager::glitch(float intensity, float duration) {
    play({.shaderName = "glitch", .target = EffectTarget::Screen, .duration = duration, .intensity = intensity});
}
void EffectsManager::crt(float intensity, float duration) {
    play({.shaderName = "crt", .target = EffectTarget::Screen, .duration = duration, .intensity = intensity});
}
void EffectsManager::shockwave(sf::Vector2f originNormalized, float duration, float intensity) {
    play({.shaderName = "shockwave", .target = EffectTarget::Screen, .duration = duration,
          .intensity = intensity, .origin = originNormalized});
}
void EffectsManager::heatHaze(float intensity, float duration) {
    play({.shaderName = "heatHaze", .target = EffectTarget::Screen, .duration = duration, .intensity = intensity});
}
void EffectsManager::cinemaBars(float ratio, float duration) {
    play({.shaderName = "cinemaBars", .target = EffectTarget::Screen, .duration = duration, .intensity = ratio});
}
void EffectsManager::underwater(float intensity, float duration) {
    play({.shaderName = "underwater", .target = EffectTarget::Screen, .duration = duration, .intensity = intensity});
}
void EffectsManager::speedLines(float intensity, float duration) {
    play({.shaderName = "speedLines", .target = EffectTarget::Screen, .duration = duration, .intensity = intensity});
}

void EffectsManager::stopBloom() {
    stopEffect("bloom");
}

void EffectsManager::stopEffect(const std::string& shaderName) {
    m_screenEffects.erase(
        std::remove_if(m_screenEffects.begin(), m_screenEffects.end(),
            [&shaderName](const auto& fx) { return fx->getShaderName() == shaderName; }),
        m_screenEffects.end()
    );
}

void EffectsManager::stopObjectEffect(const std::string& objectId) {
    m_objectEffects.erase(
        std::remove_if(m_objectEffects.begin(), m_objectEffects.end(),
            [&objectId](const auto& fx) { return fx->getObjectId() == objectId; }),
        m_objectEffects.end()
    );
}

void EffectsManager::clear() {
    m_screenEffects.clear();
    m_objectEffects.clear();
}

// =========================================================
// RACCOURCIS OBJET
// =========================================================
void EffectsManager::shatterObject(const std::string& objectId, sf::Vector2f origin, float duration, float intensity) {
    play({.shaderName = "shatter", .target = EffectTarget::Object, .duration = duration,
          .intensity = intensity, .origin = origin, .objectId = objectId});
}
void EffectsManager::dissolveObject(const std::string& objectId, sf::Texture& mask, float duration, std::function<void()> onComplete) {
    play({.shaderName = "dissolve", .target = EffectTarget::Object, .texture = &mask,
          .duration = duration, .color = sf::Color::Transparent,
          .dissolveStyle = DissolveStyle::EmberAsh, .onComplete = std::move(onComplete), .objectId = objectId});
}
void EffectsManager::dissolveObject(const std::string& objectId, float duration, DissolveStyle style,
                                    sf::Color edgeColor, std::function<void()> onComplete) {
    ensureDefaultNoiseTexture();
    play({.shaderName = "dissolve", .target = EffectTarget::Object, .texture = &m_defaultNoiseTex,
          .duration = duration, .color = edgeColor,
          .dissolveStyle = style, .onComplete = std::move(onComplete), .objectId = objectId});
}
void EffectsManager::flashObject(const std::string& objectId, sf::Color color, float duration) {
    play({.shaderName = "flash", .target = EffectTarget::Object, .duration = duration,
          .color = color, .objectId = objectId});
}
void EffectsManager::outlineObject(const std::string& objectId, sf::Color color, float thickness, float duration) {
    play({.shaderName = "outline", .target = EffectTarget::Object, .duration = duration,
          .intensity = thickness, .color = color, .objectId = objectId});
}
void EffectsManager::hologramObject(const std::string& objectId, sf::Color color, float duration) {
    play({.shaderName = "hologram", .target = EffectTarget::Object, .duration = duration,
          .color = color, .objectId = objectId});
}
void EffectsManager::ghostObject(const std::string& objectId, sf::Color color, float duration) {
    play({.shaderName = "ghost", .target = EffectTarget::Object, .duration = duration,
          .color = color, .objectId = objectId});
}
void EffectsManager::iceObject(const std::string& objectId, float duration) {
    play({.shaderName = "ice", .target = EffectTarget::Object, .duration = duration,
          .objectId = objectId});
}

void EffectsManager::play(EffectParams params) {
    auto fx = std::make_unique<Effect>(std::move(params));
    if (fx->getTarget() == EffectTarget::Screen) {
        m_screenEffects.push_back(std::move(fx));
    } else {
        m_objectEffects.push_back(std::move(fx));
    }
}

bool EffectsManager::hasObjectEffect(const std::string& objectId) const {
    return std::any_of(m_objectEffects.begin(), m_objectEffects.end(),
        [&](const auto& fx) { return fx->getObjectId() == objectId; });
}

void EffectsManager::applyUniforms(sf::Shader& shader, const Effect& fx, const sf::Texture& sourceTex) {
    const std::string& name = fx.getShaderName();
    const float progress = fx.progress();
    shader.setUniform("u_texture", sourceTex);

    if (name == "shake" || name == "flash" || name == "chromatic"
        || name == "dissolve" || name == "shatter" || name == "pixelExplosion"
        || name == "ripple" || name == "radialBlur"
        || name == "pixelate" || name == "grayscale"
        || name == "sepia" || name == "invert"
        || name == "glitch" || name == "shockwave"
        || name == "cinemaBars" || name == "speedLines") {
        shader.setUniform("u_progress", progress);
    }

    if (name == "shake" || name == "chromatic" || name == "pixelate"
        || name == "blur" || name == "shatter"
        || name == "pixelExplosion" || name == "ripple" || name == "radialBlur"
        || name == "grayscale" || name == "sepia" || name == "invert"
        || name == "glitch" || name == "crt" || name == "shockwave"
        || name == "outline" || name == "heatHaze" || name == "cinemaBars"
        || name == "underwater" || name == "speedLines") {
        shader.setUniform("u_intensity", fx.getIntensity());
    } else if (name == "vignette") {
        float env = (fx.getParams().duration < 0.f) ? 1.f : std::sin(progress * 3.14159265f);
        shader.setUniform("u_intensity", fx.getIntensity() * env);
    }

    if (name == "shake" || name == "glitch" || name == "hologram"
        || name == "heatHaze" || name == "underwater"
        || name == "speedLines" || name == "ghost" || name == "ice") {
        shader.setUniform("u_time", m_time);
    }
    if (name == "dissolve") {
        const auto st = fx.getDissolveStyle();
        if (st == DissolveStyle::RunicFlux || st == DissolveStyle::BlightVapor
            || st == DissolveStyle::VoidRift || st == DissolveStyle::CyberSweep) {
            shader.setUniform("u_time", m_time);
        }
        if (st == DissolveStyle::RunicFlux || st == DissolveStyle::BlightVapor
            || st == DissolveStyle::EmberAsh || st == DissolveStyle::VoidRift
            || st == DissolveStyle::FrostCrystal || st == DissolveStyle::GoldenDust
            || st == DissolveStyle::AcidMelt) {
            ensureDefaultNoiseTexture();
            const sf::Texture* maskTex = fx.getTexture() ? fx.getTexture() : &m_defaultNoiseTex;
            shader.setUniform("u_mask", *maskTex);
        }
    }
    if (name == "shatter" || name == "pixelExplosion" || name == "ripple"
        || name == "radialBlur" || name == "shockwave") {
        shader.setUniform("u_origin", fx.getOrigin());
    }
    if (name == "pixelate" || name == "blur" || name == "crt" || name == "outline") {
        const sf::Vector2u sourceSize = sourceTex.getSize();
        shader.setUniform("u_resolution",
            sf::Glsl::Vec2(static_cast<float>(sourceSize.x),
                           static_cast<float>(sourceSize.y)));
    }
    if (name == "flash" || name == "dissolve" || name == "outline"
        || name == "hologram" || name == "ghost") {
        const sf::Color& color = fx.getColor();
        shader.setUniform("u_color", sf::Glsl::Vec4(
            color.r / 255.f, color.g / 255.f,
            color.b / 255.f, color.a / 255.f));
    }
}

void EffectsManager::drawObject(sf::RenderTarget& target, const sf::Sprite& sprite, const std::string& objectId) {
    Effect* active = nullptr;
    for (auto& fx : m_objectEffects) {
        if (fx->getObjectId() == objectId) active = fx.get();
    }

    if (!active) {
        target.draw(sprite);
        return;
    }

    const sf::Texture& tex = sprite.getTexture();
    const std::string key = (active->getShaderName() == "dissolve")
        ? resolveDissolveKey(*active)
        : active->getShaderName();

    auto shaderIt = m_shaders.find(key);
    if (shaderIt == m_shaders.end()) {
        WIN_LOG_ERROR("Object effect shader is unavailable: " + key);
        target.draw(sprite);
        return;
    }
    sf::Shader& shader = shaderIt->second;
    applyUniforms(shader, *active, tex);
    target.draw(sprite, &shader);
}

void EffectsManager::update(float dt) {
    m_time += dt;

    std::vector<std::function<void()>> callbacks;
    for (auto& fx : m_screenEffects) fx->update(dt, callbacks);
    for (auto& fx : m_objectEffects) fx->update(dt, callbacks);

    m_screenEffects.erase(
        std::remove_if(m_screenEffects.begin(), m_screenEffects.end(),
            [](const auto& fx) { return fx->isFinished(); }),
        m_screenEffects.end()
    );
    m_objectEffects.erase(
        std::remove_if(m_objectEffects.begin(), m_objectEffects.end(),
            [](const auto& fx) {
                return fx->isFinished() && fx->getShaderName() != "shatter"
                    && fx->getShaderName() != "dissolve";
            }),
        m_objectEffects.end()
    );

    for (auto& callback : callbacks) callback();
}

void EffectsManager::render(sf::RenderWindow& window, const std::function<void(sf::RenderTarget&)>& drawScene) {
    if (!drawScene) {
        WIN_LOG_ERROR("Cannot render screen effects without a scene callback");
        return;
    }

    if (m_screenEffects.empty()) {
        drawScene(window);
        return;
    }

    const sf::Vector2u windowSize = window.getSize();
    if (windowSize != m_size || !m_buffersReady) onResize(windowSize);
    if (!m_buffersReady) {
        drawScene(window);
        return;
    }

    const sf::View savedView = window.getView();
    sf::View offscreenView = savedView;
    offscreenView.setViewport(sf::FloatRect({0.f, 0.f}, {1.f, 1.f}));
    m_texA.setView(offscreenView);
    m_texA.clear(sf::Color::Transparent);
    drawScene(m_texA);
    m_texA.display();

    m_texA.setView(m_texA.getDefaultView());
    m_texB.setView(m_texB.getDefaultView());
    m_texBlur.setView(m_texBlur.getDefaultView());

    sf::RenderTexture* current = &m_texA;
    sf::RenderTexture* buffer  = &m_texB;
    const auto bufSize = m_texA.getSize();

    sf::RenderStates copyStates;
    copyStates.blendMode = sf::BlendNone;

    for (auto& fx : m_screenEffects) {
        if (fx->getShaderName() == "bloom") {
            auto thresholdIt = m_shaders.find("bloomThreshold");
            auto blurIt = m_shaders.find("blur");
            auto combineIt = m_shaders.find("bloomCombine");
            if (thresholdIt == m_shaders.end() || blurIt == m_shaders.end()
                || combineIt == m_shaders.end()) {
                WIN_LOG_ERROR("Bloom shaders are unavailable");
                continue;
            }
            sf::Shader& thresh = thresholdIt->second;
            thresh.setUniform("u_texture", current->getTexture());
            thresh.setUniform("u_intensity", 0.55f);
            sf::RenderStates stThresh;
            stThresh.blendMode = sf::BlendNone;
            stThresh.shader = &thresh;
            m_texBlur.draw(sf::Sprite(current->getTexture()), stThresh);
            m_texBlur.display();

            sf::Shader& blur = blurIt->second;
            for (int pass = 0; pass < 2; pass++) {
                blur.setUniform("u_texture", m_texBlur.getTexture());
                blur.setUniform("u_resolution", sf::Glsl::Vec2(
                    static_cast<float>(bufSize.x), static_cast<float>(bufSize.y)));
                blur.setUniform("u_direction", pass == 0 ? sf::Glsl::Vec2(1.f, 0.f) : sf::Glsl::Vec2(0.f, 1.f));
                blur.setUniform("u_intensity", 3.5f);
                sf::RenderStates stBlur;
                stBlur.blendMode = sf::BlendNone;
                stBlur.shader = &blur;
                buffer->draw(sf::Sprite(m_texBlur.getTexture()), stBlur);
                buffer->display();
                m_texBlur.draw(sf::Sprite(buffer->getTexture()), copyStates);
                m_texBlur.display();
            }

            sf::Shader& combine = combineIt->second;
            combine.setUniform("u_texture", current->getTexture());
            combine.setUniform("u_mask", m_texBlur.getTexture());
            combine.setUniform("u_intensity", fx->getIntensity()
                * (fx->getParams().duration < 0.f ? 1.f : std::sin(fx->progress() * 3.14159265f)));
            sf::RenderStates stCombine;
            stCombine.blendMode = sf::BlendNone;
            stCombine.shader = &combine;
            buffer->draw(sf::Sprite(current->getTexture()), stCombine);
            buffer->display();

            std::swap(current, buffer);
            continue;
        }

        const std::string key = (fx->getShaderName() == "dissolve")
            ? resolveDissolveKey(*fx)
            : fx->getShaderName();

        auto shaderIt = m_shaders.find(key);
        if (shaderIt == m_shaders.end()) {
            WIN_LOG_ERROR("Screen effect shader is unavailable: " + key);
            continue;
        }
        sf::Shader& shader = shaderIt->second;

        if (key == "blur") {
            applyUniforms(shader, *fx, current->getTexture());
            shader.setUniform("u_direction", sf::Glsl::Vec2(1.f, 0.f));
            sf::RenderStates st1;
            st1.blendMode = sf::BlendNone;
            st1.shader = &shader;
            buffer->draw(sf::Sprite(current->getTexture()), st1);
            buffer->display();

            applyUniforms(shader, *fx, buffer->getTexture());
            shader.setUniform("u_direction", sf::Glsl::Vec2(0.f, 1.f));
            sf::RenderStates st2;
            st2.blendMode = sf::BlendNone;
            st2.shader = &shader;
            m_texBlur.draw(sf::Sprite(buffer->getTexture()), st2);
            m_texBlur.display();
            current = &m_texBlur;
            continue;
        }

        applyUniforms(shader, *fx, current->getTexture());
        sf::RenderStates st;
        st.blendMode = sf::BlendNone;
        st.shader = &shader;
        buffer->draw(sf::Sprite(current->getTexture()), st);
        buffer->display();

        std::swap(current, buffer);
    }

    sf::View presentView(sf::FloatRect({0.f, 0.f}, {
        static_cast<float>(windowSize.x),
        static_cast<float>(windowSize.y)
    }));
    presentView.setViewport(savedView.getViewport());
    window.setView(presentView);
    sf::Sprite finalSprite(current->getTexture());
    finalSprite.setScale({
        static_cast<float>(windowSize.x) / static_cast<float>(bufSize.x),
        static_cast<float>(windowSize.y) / static_cast<float>(bufSize.y)
    });
    window.draw(finalSprite);
    window.setView(savedView);
}

} // namespace Effects
} // namespace win