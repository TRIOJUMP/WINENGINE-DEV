// win/Effects/EffekseerManager.cpp
#include "win/Effects/EffekseerManager.hpp"
#include <win/Utils/Logger.hpp>
#include <SFML/OpenGL.hpp>
#include <SFML/Window/Context.hpp>
#include <cstring>
#include <cmath>
#include <algorithm>
#include <cstddef>
#include <fstream>
#include <filesystem>

// =========================================================
// Chargeur OpenGL minimal pour HDR (GL_RGBA16F + Bloom)
// =========================================================
namespace {

#ifndef GL_CLAMP_TO_EDGE
#define GL_CLAMP_TO_EDGE 0x812F
#endif
#ifndef GL_RGBA16F
#define GL_RGBA16F 0x881A
#endif
#ifndef GL_HALF_FLOAT
#define GL_HALF_FLOAT 0x140B
#endif
#ifndef GL_FRAMEBUFFER
#define GL_FRAMEBUFFER 0x8D40
#endif
#ifndef GL_RENDERBUFFER
#define GL_RENDERBUFFER 0x8D41
#endif
#ifndef GL_COLOR_ATTACHMENT0
#define GL_COLOR_ATTACHMENT0 0x8CE0
#endif
#ifndef GL_DEPTH_STENCIL_ATTACHMENT
#define GL_DEPTH_STENCIL_ATTACHMENT 0x821A
#endif
#ifndef GL_DEPTH24_STENCIL8
#define GL_DEPTH24_STENCIL8 0x88F0
#endif
#ifndef GL_FRAMEBUFFER_COMPLETE
#define GL_FRAMEBUFFER_COMPLETE 0x8CD5
#endif
#ifndef GL_FRAMEBUFFER_BINDING
#define GL_FRAMEBUFFER_BINDING 0x8CA6
#endif
#ifndef GL_TEXTURE0
#define GL_TEXTURE0 0x84C0
#endif
#ifndef GL_TEXTURE1
#define GL_TEXTURE1 0x84C1
#endif
#ifndef GL_ARRAY_BUFFER
#define GL_ARRAY_BUFFER 0x8892
#endif
#ifndef GL_STATIC_DRAW
#define GL_STATIC_DRAW 0x88E4
#endif
#ifndef GL_VERTEX_SHADER
#define GL_VERTEX_SHADER 0x8B31
#endif
#ifndef GL_FRAGMENT_SHADER
#define GL_FRAGMENT_SHADER 0x8B30
#endif
#ifndef GL_COMPILE_STATUS
#define GL_COMPILE_STATUS 0x8B81
#endif
#ifndef GL_LINK_STATUS
#define GL_LINK_STATUS 0x8B82
#endif

#ifndef APIENTRY
#define APIENTRY
#endif

struct GLHdrProcs {
    using PFN_GenFramebuffers = void(APIENTRY*)(GLsizei, GLuint*);
    using PFN_DeleteFramebuffers = void(APIENTRY*)(GLsizei, const GLuint*);
    using PFN_BindFramebuffer = void(APIENTRY*)(GLenum, GLuint);
    using PFN_FramebufferTexture2D = void(APIENTRY*)(GLenum, GLenum, GLenum, GLuint, GLint);
    using PFN_FramebufferRenderbuffer = void(APIENTRY*)(GLenum, GLenum, GLenum, GLuint);
    using PFN_CheckFramebufferStatus = GLenum(APIENTRY*)(GLenum);
    using PFN_GenRenderbuffers = void(APIENTRY*)(GLsizei, GLuint*);
    using PFN_DeleteRenderbuffers = void(APIENTRY*)(GLsizei, const GLuint*);
    using PFN_BindRenderbuffer = void(APIENTRY*)(GLenum, GLuint);
    using PFN_RenderbufferStorage = void(APIENTRY*)(GLenum, GLenum, GLsizei, GLsizei);
    using PFN_ActiveTexture = void(APIENTRY*)(GLenum);
    using PFN_CreateShader = GLuint(APIENTRY*)(GLenum);
    using PFN_ShaderSource = void(APIENTRY*)(GLuint, GLsizei, const char* const*, const GLint*);
    using PFN_CompileShader = void(APIENTRY*)(GLuint);
    using PFN_GetShaderiv = void(APIENTRY*)(GLuint, GLenum, GLint*);
    using PFN_DeleteShader = void(APIENTRY*)(GLuint);
    using PFN_CreateProgram = GLuint(APIENTRY*)();
    using PFN_AttachShader = void(APIENTRY*)(GLuint, GLuint);
    using PFN_LinkProgram = void(APIENTRY*)(GLuint);
    using PFN_GetProgramiv = void(APIENTRY*)(GLuint, GLenum, GLint*);
    using PFN_DeleteProgram = void(APIENTRY*)(GLuint);
    using PFN_UseProgram = void(APIENTRY*)(GLuint);
    using PFN_GetUniformLocation = GLint(APIENTRY*)(GLuint, const char*);
    using PFN_Uniform1i = void(APIENTRY*)(GLint, GLint);
    using PFN_Uniform1f = void(APIENTRY*)(GLint, GLfloat);
    using PFN_Uniform2f = void(APIENTRY*)(GLint, GLfloat, GLfloat);
    using PFN_GenVertexArrays = void(APIENTRY*)(GLsizei, GLuint*);
    using PFN_DeleteVertexArrays = void(APIENTRY*)(GLsizei, const GLuint*);
    using PFN_BindVertexArray = void(APIENTRY*)(GLuint);
    using PFN_GenBuffers = void(APIENTRY*)(GLsizei, GLuint*);
    using PFN_DeleteBuffers = void(APIENTRY*)(GLsizei, const GLuint*);
    using PFN_BindBuffer = void(APIENTRY*)(GLenum, GLuint);
    using PFN_BufferData = void(APIENTRY*)(GLenum, std::ptrdiff_t, const void*, GLenum);
    using PFN_EnableVertexAttribArray = void(APIENTRY*)(GLuint);
    using PFN_VertexAttribPointer = void(APIENTRY*)(GLuint, GLint, GLenum, GLboolean, GLsizei, const void*);

    PFN_GenFramebuffers GenFramebuffers = nullptr;
    PFN_DeleteFramebuffers DeleteFramebuffers = nullptr;
    PFN_BindFramebuffer BindFramebuffer = nullptr;
    PFN_FramebufferTexture2D FramebufferTexture2D = nullptr;
    PFN_FramebufferRenderbuffer FramebufferRenderbuffer = nullptr;
    PFN_CheckFramebufferStatus CheckFramebufferStatus = nullptr;
    PFN_GenRenderbuffers GenRenderbuffers = nullptr;
    PFN_DeleteRenderbuffers DeleteRenderbuffers = nullptr;
    PFN_BindRenderbuffer BindRenderbuffer = nullptr;
    PFN_RenderbufferStorage RenderbufferStorage = nullptr;
    PFN_ActiveTexture ActiveTexture = nullptr;
    PFN_CreateShader CreateShader = nullptr;
    PFN_ShaderSource ShaderSource = nullptr;
    PFN_CompileShader CompileShader = nullptr;
    PFN_GetShaderiv GetShaderiv = nullptr;
    PFN_DeleteShader DeleteShader = nullptr;
    PFN_CreateProgram CreateProgram = nullptr;
    PFN_AttachShader AttachShader = nullptr;
    PFN_LinkProgram LinkProgram = nullptr;
    PFN_GetProgramiv GetProgramiv = nullptr;
    PFN_DeleteProgram DeleteProgram = nullptr;
    PFN_UseProgram UseProgram = nullptr;
    PFN_GetUniformLocation GetUniformLocation = nullptr;
    PFN_Uniform1i Uniform1i = nullptr;
    PFN_Uniform1f Uniform1f = nullptr;
    PFN_Uniform2f Uniform2f = nullptr;
    PFN_GenVertexArrays GenVertexArrays = nullptr;
    PFN_DeleteVertexArrays DeleteVertexArrays = nullptr;
    PFN_BindVertexArray BindVertexArray = nullptr;
    PFN_GenBuffers GenBuffers = nullptr;
    PFN_DeleteBuffers DeleteBuffers = nullptr;
    PFN_BindBuffer BindBuffer = nullptr;
    PFN_BufferData BufferData = nullptr;
    PFN_EnableVertexAttribArray EnableVertexAttribArray = nullptr;
    PFN_VertexAttribPointer VertexAttribPointer = nullptr;

    bool loaded = false;

    template <typename T>
    static bool loadFn(T& out, const char* name) {
        out = reinterpret_cast<T>(sf::Context::getFunction(name));
        return out != nullptr;
    }

    bool load() {
        if (loaded) return true;
        bool ok =
            loadFn(GenFramebuffers, "glGenFramebuffers") &&
            loadFn(DeleteFramebuffers, "glDeleteFramebuffers") &&
            loadFn(BindFramebuffer, "glBindFramebuffer") &&
            loadFn(FramebufferTexture2D, "glFramebufferTexture2D") &&
            loadFn(FramebufferRenderbuffer, "glFramebufferRenderbuffer") &&
            loadFn(CheckFramebufferStatus, "glCheckFramebufferStatus") &&
            loadFn(GenRenderbuffers, "glGenRenderbuffers") &&
            loadFn(DeleteRenderbuffers, "glDeleteRenderbuffers") &&
            loadFn(BindRenderbuffer, "glBindRenderbuffer") &&
            loadFn(RenderbufferStorage, "glRenderbufferStorage") &&
            loadFn(ActiveTexture, "glActiveTexture") &&
            loadFn(CreateShader, "glCreateShader") &&
            loadFn(ShaderSource, "glShaderSource") &&
            loadFn(CompileShader, "glCompileShader") &&
            loadFn(GetShaderiv, "glGetShaderiv") &&
            loadFn(DeleteShader, "glDeleteShader") &&
            loadFn(CreateProgram, "glCreateProgram") &&
            loadFn(AttachShader, "glAttachShader") &&
            loadFn(LinkProgram, "glLinkProgram") &&
            loadFn(GetProgramiv, "glGetProgramiv") &&
            loadFn(DeleteProgram, "glDeleteProgram") &&
            loadFn(UseProgram, "glUseProgram") &&
            loadFn(GetUniformLocation, "glGetUniformLocation") &&
            loadFn(Uniform1i, "glUniform1i") &&
            loadFn(Uniform1f, "glUniform1f") &&
            loadFn(Uniform2f, "glUniform2f") &&
            loadFn(GenVertexArrays, "glGenVertexArrays") &&
            loadFn(DeleteVertexArrays, "glDeleteVertexArrays") &&
            loadFn(BindVertexArray, "glBindVertexArray") &&
            loadFn(GenBuffers, "glGenBuffers") &&
            loadFn(DeleteBuffers, "glDeleteBuffers") &&
            loadFn(BindBuffer, "glBindBuffer") &&
            loadFn(BufferData, "glBufferData") &&
            loadFn(EnableVertexAttribArray, "glEnableVertexAttribArray") &&
            loadFn(VertexAttribPointer, "glVertexAttribPointer");
        loaded = ok;
        return ok;
    }
};

GLHdrProcs& glHdr() {
    static GLHdrProcs procs;
    return procs;
}

GLuint compileGLShader(GLenum type, const char* src) {
    GLuint s = glHdr().CreateShader(type);
    glHdr().ShaderSource(s, 1, &src, nullptr);
    glHdr().CompileShader(s);
    GLint ok = 0;
    glHdr().GetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        glHdr().DeleteShader(s);
        return 0;
    }
    return s;
}

GLuint linkGLProgram(const char* vsSrc, const char* fsSrc) {
    GLuint vs = compileGLShader(GL_VERTEX_SHADER, vsSrc);
    GLuint fs = compileGLShader(GL_FRAGMENT_SHADER, fsSrc);
    if (!vs || !fs) {
        if (vs) glHdr().DeleteShader(vs);
        if (fs) glHdr().DeleteShader(fs);
        return 0;
    }
    GLuint p = glHdr().CreateProgram();
    glHdr().AttachShader(p, vs);
    glHdr().AttachShader(p, fs);
    glHdr().LinkProgram(p);
    glHdr().DeleteShader(vs);
    glHdr().DeleteShader(fs);
    GLint ok = 0;
    glHdr().GetProgramiv(p, GL_LINK_STATUS, &ok);
    if (!ok) {
        glHdr().DeleteProgram(p);
        return 0;
    }
    return p;
}

} // namespace

namespace win {
namespace Effects {

static std::string u16ToString(const char16_t* p16) {
    if (!p16) return "(inconnu)";
    std::u16string u16(p16);
    return sf::String::fromUtf16(u16.begin(), u16.end()).toAnsiString();
}

// =========================================================
// EffectTransform
// =========================================================

void EffectTransform::updateMatrix(::Effekseer::Matrix43& out, float pixelsPerUnit) const {
    float invPpu = (pixelsPerUnit > 0.0001f) ? (1.0f / pixelsPerUnit) : 1.0f;

    ::Effekseer::Matrix43 scaleMat;
    ::Effekseer::Matrix43 rotMat;
    ::Effekseer::Matrix43 flipAndTransMat;

    for (int i = 0; i < 4; i++) {
        for (int j = 0; j < 3; j++) {
            scaleMat.Value[i][j] = (i == j) ? 1.0f : 0.0f;
            rotMat.Value[i][j] = (i == j) ? 1.0f : 0.0f;
            flipAndTransMat.Value[i][j] = (i == j) ? 1.0f : 0.0f;
        }
    }

    scaleMat.Value[0][0] = scale.X;
    scaleMat.Value[1][1] = scale.Y;
    scaleMat.Value[2][2] = scale.Z;

    float cx = cosf(rotation.X * 3.14159f / 180.0f);
    float sx = sinf(rotation.X * 3.14159f / 180.0f);
    float cy = cosf(rotation.Y * 3.14159f / 180.0f);
    float sy = sinf(rotation.Y * 3.14159f / 180.0f);
    float cz = cosf(rotation.Z * 3.14159f / 180.0f);
    float sz = sinf(rotation.Z * 3.14159f / 180.0f);

    rotMat.Value[0][0] = cy * cz;
    rotMat.Value[0][1] = -cy * sz;
    rotMat.Value[0][2] = sy;
    rotMat.Value[1][0] = sx * sy * cz + cx * sz;
    rotMat.Value[1][1] = -sx * sy * sz + cx * cz;
    rotMat.Value[1][2] = -sx * cy;
    rotMat.Value[2][0] = -cx * sy * cz + sx * sz;
    rotMat.Value[2][1] = cx * sy * sz + sx * cz;
    rotMat.Value[2][2] = cx * cy;

    flipAndTransMat.Value[1][1] = -1.0f;
    flipAndTransMat.Value[2][2] = -1.0f;
    flipAndTransMat.Value[3][0] = position.X * invPpu;
    flipAndTransMat.Value[3][1] = position.Y * invPpu;
    flipAndTransMat.Value[3][2] = position.Z * invPpu;

    ::Effekseer::Matrix43 tmp;
    ::Effekseer::Matrix43::Multiple(tmp, scaleMat, rotMat);
    ::Effekseer::Matrix43::Multiple(out, tmp, flipAndTransMat);
}

// =========================================================
// EffectData
// =========================================================

EffectData::EffectData(const std::string& name, const std::string& filePath)
    : m_name(name), m_filePath(filePath) {}

bool EffectData::load(::Effekseer::ManagerRef manager) {
    if (m_loaded) return true;

    std::string dirStr = std::filesystem::path(m_filePath).parent_path().generic_string();
    if (!dirStr.empty() && dirStr.back() != '/') {
        dirStr += '/';
    }

    auto utf16 = sf::String::fromUtf8(m_filePath.begin(), m_filePath.end()).toUtf16();
    m_effectRef = ::Effekseer::Effect::Create(manager,
        reinterpret_cast<const char16_t*>(utf16.c_str()));

    if (m_effectRef == nullptr) {
        std::ifstream ifs(m_filePath, std::ios::binary | std::ios::ate);
        if (ifs.is_open()) {
            std::streamsize sz = ifs.tellg();
            ifs.seekg(0, std::ios::beg);
            if (sz > 0) {
                std::vector<uint8_t> buf(static_cast<size_t>(sz));
                if (ifs.read(reinterpret_cast<char*>(buf.data()), sz)) {
                    auto dir16 = sf::String::fromUtf8(dirStr.begin(), dirStr.end()).toUtf16();
                    m_effectRef = ::Effekseer::Effect::Create(
                        manager,
                        buf.data(),
                        static_cast<int32_t>(buf.size()),
                        1.0f,
                        dirStr.empty() ? nullptr : reinterpret_cast<const char16_t*>(dir16.c_str()));
                }
            }
        }
    }

    if (m_effectRef == nullptr) {
        WIN_LOG_ERROR("Failed to load Effekseer effect: " + m_filePath +
                      " (verifiez que le fichier existe et est compatible avec votre version du runtime Effekseer)");
        return false;
    }

    for (int32_t i = 0; i < m_effectRef->GetColorImageCount(); ++i) {
        if (m_effectRef->GetColorImage(i) == nullptr) {
            std::string relPath = u16ToString(m_effectRef->GetColorImagePath(i));
            WIN_LOG_WARNING("[Effekseer] Texture manquante: " + dirStr + relPath);
        }
    }
    for (int32_t i = 0; i < m_effectRef->GetMaterialCount(); ++i) {
        if (m_effectRef->GetMaterial(i) == nullptr) {
            std::string relPath = u16ToString(m_effectRef->GetMaterialPath(i));
            WIN_LOG_WARNING("[Effekseer] Materiau (.efkmat) manquant ou invalide: " + dirStr + relPath);
        }
    }

    m_loaded = true;
    WIN_LOG_INFO("Loaded Effekseer effect: " + m_name + " from " + m_filePath +
                 " (textures=" + std::to_string(m_effectRef->GetColorImageCount()) +
                 ", materials=" + std::to_string(m_effectRef->GetMaterialCount()) + ")");
    return true;
}

void EffectData::unload() {
    if (m_effectRef != nullptr) {
        m_effectRef.Reset();
        m_loaded = false;
    }
}

// =========================================================
// EffectInstance
// =========================================================

EffectInstance::EffectInstance(const std::string& id, std::shared_ptr<EffectData> data)
    : m_id(id), m_data(data) {
    m_transform = std::make_shared<EffectTransform>();
}

EffectInstance::~EffectInstance() {
    stop();
}

void EffectInstance::update(float dt) {
    if (!m_playing || m_handle < 0) return;
    m_elapsedTime += dt * m_transform->speed;
}

void EffectInstance::stop() {
    m_playing = false;
    if (m_handle >= 0) {
        m_handle = -1;
    }
}

// =========================================================
// EffekseerManager
// =========================================================

EffekseerManager::EffekseerManager() {
    WIN_LOG_INFO("EffekseerManager created");
}

EffekseerManager::~EffekseerManager() {
    shutdown();
}

// =========================================================
// CONVERSIONS
// =========================================================

::Effekseer::Vector3D EffekseerManager::sfToEffekseer(const sf::Vector3f& v) const {
    return {v.x, v.y, v.z};
}

::Effekseer::Vector3D EffekseerManager::sfToEffekseer(const sf::Vector2f& v) const {
    return {v.x, v.y, 0.0f};
}

sf::Vector3f EffekseerManager::effekseerToSF(const ::Effekseer::Vector3D& v) const {
    return {v.X, v.Y, v.Z};
}

// =========================================================
// RESSOURCES HDR & BLOOM
// =========================================================

bool EffekseerManager::initHDRResources() {
    if (m_hdrReady) return true;
    if (!glHdr().load()) {
        WIN_LOG_WARNING("Effekseer HDR: fonctions OpenGL FBO indisponibles, rendu direct actif.");
        return false;
    }

    const char* vsQuad = R"(
        #version 330 core
        layout (location = 0) in vec2 aPos;
        layout (location = 1) in vec2 aUv;
        out vec2 vUv;
        void main() {
            vUv = aUv;
            gl_Position = vec4(aPos, 0.0, 1.0);
        }
    )";

    const char* fsCopy = R"(
        #version 330 core
        in vec2 vUv;
        out vec4 FragColor;
        uniform sampler2D uTex;
        void main() {
            FragColor = vec4(texture(uTex, vUv).rgb, 1.0);
        }
    )";

    const char* fsBright = R"(
        #version 330 core
        in vec2 vUv;
        out vec4 FragColor;
        uniform sampler2D uHdrTex;
        uniform float uThreshold;
        void main() {
            vec3 c = texture(uHdrTex, vUv).rgb;
            float brightness = max(c.r, max(c.g, c.b));
            float soft = clamp(brightness - uThreshold + 0.15, 0.0, 0.30);
            soft = (soft * soft) / 0.60;
            float contrib = max(brightness - uThreshold, soft) / max(brightness, 0.0001);
            FragColor = vec4(c * max(contrib, 0.0), 1.0);
        }
    )";

    const char* fsBlur = R"(
        #version 330 core
        in vec2 vUv;
        out vec4 FragColor;
        uniform sampler2D uTex;
        uniform vec2 uTexelOffset;
        void main() {
            float weights[5] = float[](0.227027, 0.1945946, 0.1216216, 0.054054, 0.016216);
            vec3 res = texture(uTex, vUv).rgb * weights[0];
            for (int i = 1; i < 5; ++i) {
                vec2 off = uTexelOffset * float(i);
                res += texture(uTex, vUv + off).rgb * weights[i];
                res += texture(uTex, vUv - off).rgb * weights[i];
            }
            FragColor = vec4(res, 1.0);
        }
    )";

    const char* fsComposite = R"(
        #version 330 core
        in vec2 vUv;
        out vec4 FragColor;
        uniform sampler2D uHdrTex;
        uniform sampler2D uBloomTex;
        uniform float uBloomIntensity;
        uniform float uExposure;
        void main() {
            vec3 hdr = texture(uHdrTex, vUv).rgb * uExposure;
            vec3 bloom = texture(uBloomTex, vUv).rgb * uBloomIntensity;
            vec3 c = hdr + bloom;
            // Courbe HDR soft-shoulder : preserve 100% du jeu 2D (<= 0.85) et adoucit les pics > 1.0
            const float knee = 0.85;
            vec3 over = max(c - vec3(knee), vec3(0.0));
            vec3 mapped = min(c, vec3(knee)) + (1.0 - knee) * (over / (vec3(1.0 - knee) + over));
            FragColor = vec4(clamp(mapped, 0.0, 1.0), 1.0);
        }
    )";

    m_progCopy = linkGLProgram(vsQuad, fsCopy);
    m_progBright = linkGLProgram(vsQuad, fsBright);
    m_progBlur = linkGLProgram(vsQuad, fsBlur);
    m_progComposite = linkGLProgram(vsQuad, fsComposite);

    if (!m_progCopy || !m_progBright || !m_progBlur || !m_progComposite) {
        WIN_LOG_WARNING("Effekseer HDR: compilation shader echouee, rendu direct actif.");
        destroyHDRResources();
        return false;
    }

    const float quadVerts[] = {
        -1.f, -1.f,  0.f, 0.f,
         1.f, -1.f,  1.f, 0.f,
         1.f,  1.f,  1.f, 1.f,
        -1.f, -1.f,  0.f, 0.f,
         1.f,  1.f,  1.f, 1.f,
        -1.f,  1.f,  0.f, 1.f
    };

    GLuint vao = 0, vbo = 0;
    glHdr().GenVertexArrays(1, &vao);
    glHdr().GenBuffers(1, &vbo);
    glHdr().BindVertexArray(vao);
    glHdr().BindBuffer(GL_ARRAY_BUFFER, vbo);
    glHdr().BufferData(GL_ARRAY_BUFFER, sizeof(quadVerts), quadVerts, GL_STATIC_DRAW);
    glHdr().EnableVertexAttribArray(0);
    glHdr().VertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), reinterpret_cast<void*>(0));
    glHdr().EnableVertexAttribArray(1);
    glHdr().VertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), reinterpret_cast<void*>(2 * sizeof(float)));
    glHdr().BindVertexArray(0);
    glHdr().BindBuffer(GL_ARRAY_BUFFER, 0);

    m_quadVao = static_cast<unsigned int>(vao);
    m_quadVbo = static_cast<unsigned int>(vbo);
    m_hdrReady = true;
    WIN_LOG_INFO("Effekseer HDR + Bloom (RGBA16F) initialized");
    return true;
}

bool EffekseerManager::ensureHDRTargets(const sf::Vector2u& size) {
    if (!m_hdrReady || size.x == 0 || size.y == 0) return false;
    if (m_hdrFbo != 0 && m_hdrSize == size) return true;

    if (m_hdrFbo) {
        GLuint fbo = m_hdrFbo;
        glHdr().DeleteFramebuffers(1, &fbo);
        m_hdrFbo = 0;
    }
    if (m_hdrColorTex) {
        GLuint tex = m_hdrColorTex;
        glDeleteTextures(1, &tex);
        m_hdrColorTex = 0;
    }
    if (m_hdrDepthRbo) {
        GLuint rbo = m_hdrDepthRbo;
        glHdr().DeleteRenderbuffers(1, &rbo);
        m_hdrDepthRbo = 0;
    }
    for (int i = 0; i < 2; ++i) {
        if (m_bloomFbo[i]) {
            GLuint fbo = m_bloomFbo[i];
            glHdr().DeleteFramebuffers(1, &fbo);
            m_bloomFbo[i] = 0;
        }
        if (m_bloomTex[i]) {
            GLuint tex = m_bloomTex[i];
            glDeleteTextures(1, &tex);
            m_bloomTex[i] = 0;
        }
    }

    GLuint fbo = 0, tex = 0, rbo = 0;
    glHdr().GenFramebuffers(1, &fbo);
    glHdr().BindFramebuffer(GL_FRAMEBUFFER, fbo);

    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F,
                 static_cast<GLsizei>(size.x), static_cast<GLsizei>(size.y),
                 0, GL_RGBA, GL_HALF_FLOAT, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glHdr().FramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tex, 0);

    glHdr().GenRenderbuffers(1, &rbo);
    glHdr().BindRenderbuffer(GL_RENDERBUFFER, rbo);
    glHdr().RenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8,
                                static_cast<GLsizei>(size.x), static_cast<GLsizei>(size.y));
    glHdr().FramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, rbo);

    if (glHdr().CheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
        glHdr().BindFramebuffer(GL_FRAMEBUFFER, 0);
        glHdr().DeleteFramebuffers(1, &fbo);
        glDeleteTextures(1, &tex);
        glHdr().DeleteRenderbuffers(1, &rbo);
        return false;
    }

    m_hdrFbo = fbo;
    m_hdrColorTex = tex;
    m_hdrDepthRbo = rbo;

    unsigned int bw = std::max(1u, size.x / 4u);
    unsigned int bh = std::max(1u, size.y / 4u);
    for (int i = 0; i < 2; ++i) {
        GLuint bfbo = 0, btex = 0;
        glHdr().GenFramebuffers(1, &bfbo);
        glHdr().BindFramebuffer(GL_FRAMEBUFFER, bfbo);
        glGenTextures(1, &btex);
        glBindTexture(GL_TEXTURE_2D, btex);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F,
                     static_cast<GLsizei>(bw), static_cast<GLsizei>(bh),
                     0, GL_RGBA, GL_HALF_FLOAT, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glHdr().FramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, btex, 0);
        m_bloomFbo[i] = bfbo;
        m_bloomTex[i] = btex;
    }

    glHdr().BindFramebuffer(GL_FRAMEBUFFER, 0);
    glBindTexture(GL_TEXTURE_2D, 0);
    m_hdrSize = size;
    return true;
}

void EffekseerManager::destroyHDRResources() {
    if (!glHdr().loaded) {
        m_hdrReady = false;
        return;
    }
    if (m_hdrFbo) { GLuint v = m_hdrFbo; glHdr().DeleteFramebuffers(1, &v); m_hdrFbo = 0; }
    if (m_hdrColorTex) { GLuint v = m_hdrColorTex; glDeleteTextures(1, &v); m_hdrColorTex = 0; }
    if (m_hdrDepthRbo) { GLuint v = m_hdrDepthRbo; glHdr().DeleteRenderbuffers(1, &v); m_hdrDepthRbo = 0; }
    for (int i = 0; i < 2; ++i) {
        if (m_bloomFbo[i]) { GLuint v = m_bloomFbo[i]; glHdr().DeleteFramebuffers(1, &v); m_bloomFbo[i] = 0; }
        if (m_bloomTex[i]) { GLuint v = m_bloomTex[i]; glDeleteTextures(1, &v); m_bloomTex[i] = 0; }
    }
    if (m_quadVao) { GLuint v = m_quadVao; glHdr().DeleteVertexArrays(1, &v); m_quadVao = 0; }
    if (m_quadVbo) { GLuint v = m_quadVbo; glHdr().DeleteBuffers(1, &v); m_quadVbo = 0; }
    if (m_progCopy) { glHdr().DeleteProgram(m_progCopy); m_progCopy = 0; }
    if (m_progBright) { glHdr().DeleteProgram(m_progBright); m_progBright = 0; }
    if (m_progBlur) { glHdr().DeleteProgram(m_progBlur); m_progBlur = 0; }
    if (m_progComposite) { glHdr().DeleteProgram(m_progComposite); m_progComposite = 0; }
    m_hdrSize = {0, 0};
    m_hdrReady = false;
}

// =========================================================
// INITIALISATION
// =========================================================

bool EffekseerManager::init(sf::RenderWindow& window, int maxInstances) {
    if (m_initialized) return true;

    m_window = &window;
    (void)m_window->setActive(true);
    sf::Vector2u size = window.getSize();
    m_viewportSize = size;

    m_renderer = ::EffekseerRendererGL::Renderer::Create(
        8000, ::EffekseerRendererGL::OpenGLDeviceType::OpenGL3);
    if (m_renderer == nullptr) {
        WIN_LOG_WARNING("Effekseer OpenGL3 renderer failed, trying OpenGL2 fallback");
        m_renderer = ::EffekseerRendererGL::Renderer::Create(
            8000, ::EffekseerRendererGL::OpenGLDeviceType::OpenGL2);
    }
    if (m_renderer == nullptr) {
        WIN_LOG_ERROR("Failed to create Effekseer renderer");
        return false;
    }

    m_renderer->SetRestorationOfStatesFlag(true);

    // Eclairage par defaut pour les materiaux .efkmat eclaires (Lit)
    m_renderer->SetLightDirection(::Effekseer::Vector3D(1.0f, 1.0f, 1.0f));
    m_renderer->SetLightColor(::Effekseer::Color(255, 255, 255, 255));
    m_renderer->SetLightAmbientColor(::Effekseer::Color(200, 200, 200, 255));

    m_manager = ::Effekseer::Manager::Create(maxInstances);
    if (m_manager == nullptr) {
        WIN_LOG_ERROR("Failed to create Effekseer manager");
        m_renderer.Reset();
        return false;
    }

    m_manager->SetCoordinateSystem(::Effekseer::CoordinateSystem::RH);
    m_renderer->SetProjectionMatrix(m_projectionMatrix);

    m_manager->SetSpriteRenderer(m_renderer->CreateSpriteRenderer());
    m_manager->SetRibbonRenderer(m_renderer->CreateRibbonRenderer());
    m_manager->SetRingRenderer(m_renderer->CreateRingRenderer());
    m_manager->SetTrackRenderer(m_renderer->CreateTrackRenderer());
    m_manager->SetModelRenderer(m_renderer->CreateModelRenderer());
    m_manager->SetTextureLoader(m_renderer->CreateTextureLoader());
    m_manager->SetModelLoader(m_renderer->CreateModelLoader());
    m_manager->SetMaterialLoader(m_renderer->CreateMaterialLoader());
    m_manager->SetCurveLoader(::Effekseer::MakeRefPtr<::Effekseer::CurveLoader>());

    updateMatrices();
    initHDRResources();

    m_initialized = true;
    WIN_LOG_INFO("EffekseerManager initialized with OpenGL 3.3");
    return true;
}

void EffekseerManager::shutdown() {
    if (!m_initialized) return;

    stopAll();
    unloadAllEffects();

    if (m_window != nullptr && m_window->isOpen()) {
        (void)m_window->setActive(true);
        if (m_bgTexture != 0) {
            GLuint tex = static_cast<GLuint>(m_bgTexture);
            glDeleteTextures(1, &tex);
        }
        destroyHDRResources();
    }
    m_bgTexture = 0;
    m_bgTexSize = {0, 0};

    if (m_manager != nullptr) {
        m_manager.Reset();
    }
    if (m_renderer != nullptr) {
        m_renderer.Reset();
    }

    m_initialized = false;
    WIN_LOG_INFO("EffekseerManager shutdown");
}

void EffekseerManager::setViewportSize(const sf::Vector2u& size) {
    m_viewportSize = size;
    updateMatrices();
}

void EffekseerManager::setPixelsPerUnit(float ppu) {
    m_pixelsPerUnit = (ppu > 0.0001f) ? ppu : 1.0f;
}

void EffekseerManager::setBloomEnabled(bool enabled, float intensity, float threshold) {
    m_bloomEnabled = enabled;
    m_bloomIntensity = std::max(0.0f, intensity);
    m_bloomThreshold = std::max(0.1f, threshold);
}

void EffekseerManager::setResolutionScale(float scale) {
    m_resolutionScale = std::max(0.25f, std::min(2.0f, scale));
}

void EffekseerManager::updateMatrices() {
    if (m_renderer == nullptr) return;

    float invPpu = 1.0f / m_pixelsPerUnit;
    float width = static_cast<float>(std::max<unsigned>(1, m_viewportSize.x)) * invPpu;
    float height = static_cast<float>(std::max<unsigned>(1, m_viewportSize.y)) * invPpu;

    m_projectionMatrix.OrthographicRH(width, height, 1.0f, 1000.0f);
    m_renderer->SetProjectionMatrix(m_projectionMatrix);

    updateCamera();
}

void EffekseerManager::updateCamera() {
    if (m_renderer == nullptr) return;

    float invPpu = 1.0f / m_pixelsPerUnit;
    float cx = static_cast<float>(m_viewportSize.x) * 0.5f * invPpu;
    float cy = static_cast<float>(m_viewportSize.y) * 0.5f * invPpu;

    m_cameraMatrix.LookAtRH(
        {cx, cy, -500.0f * invPpu},
        {cx, cy, 0.0f},
        {0.0f, -1.0f, 0.0f}
    );
    m_renderer->SetCameraMatrix(m_cameraMatrix);
}

// =========================================================
// GESTION DES EFFETS
// =========================================================

bool EffekseerManager::loadEffect(const std::string& name, const std::string& filePath) {
    std::lock_guard<std::recursive_mutex> lock(m_mutex);

    if (m_effects.find(name) != m_effects.end()) {
        WIN_LOG_WARNING("Effect already loaded: " + name);
        return true;
    }

    auto effect = std::make_shared<EffectData>(name, filePath);
    if (!effect->load(m_manager)) {
        return false;
    }

    m_effects[name] = effect;
    return true;
}

bool EffekseerManager::reloadEffect(const std::string& name) {
    std::lock_guard<std::recursive_mutex> lock(m_mutex);

    auto it = m_effects.find(name);
    if (it == m_effects.end()) {
        WIN_LOG_ERROR("Effect not found: " + name);
        return false;
    }

    std::string filePath = it->second->getFilePath();
    it->second->unload();

    if (!it->second->load(m_manager)) {
        WIN_LOG_ERROR("Failed to reload effect: " + name);
        return false;
    }

    WIN_LOG_INFO("Reloaded effect: " + name);
    return true;
}

void EffekseerManager::unloadEffect(const std::string& name) {
    std::lock_guard<std::recursive_mutex> lock(m_mutex);

    stopByEffectName(name);

    auto it = m_effects.find(name);
    if (it != m_effects.end()) {
        it->second->unload();
        m_effects.erase(it);
    }
}

void EffekseerManager::unloadAllEffects() {
    std::lock_guard<std::recursive_mutex> lock(m_mutex);
    stopAll();
    m_effects.clear();
}

bool EffekseerManager::hasEffect(const std::string& name) const {
    std::lock_guard<std::recursive_mutex> lock(m_mutex);
    return m_effects.find(name) != m_effects.end();
}

std::shared_ptr<EffectData> EffekseerManager::getEffect(const std::string& name) {
    std::lock_guard<std::recursive_mutex> lock(m_mutex);
    auto it = m_effects.find(name);
    if (it != m_effects.end()) {
        return it->second;
    }
    return nullptr;
}

// =========================================================
// LECTURE D'EFFETS
// =========================================================

std::string EffekseerManager::play(const std::string& effectName,
                                    const sf::Vector3f& position,
                                    bool loop,
                                    float speed) {
    if (!m_initialized || m_manager == nullptr) return "";

    std::lock_guard<std::recursive_mutex> lock(m_mutex);

    auto it = m_effects.find(effectName);
    if (it == m_effects.end()) {
        WIN_LOG_ERROR("Effect not found: " + effectName);
        return "";
    }

    static int counter = 0;
    std::string instanceId = effectName + "_" + std::to_string(++counter);

    auto instance = std::make_unique<EffectInstance>(instanceId, it->second);
    instance->setTransform(std::make_shared<EffectTransform>());
    instance->getTransform()->position = sfToEffekseer(position);
    instance->getTransform()->loop = loop;
    instance->getTransform()->speed = speed;

    float invPpu = 1.0f / m_pixelsPerUnit;
    ::Effekseer::Handle handle = m_manager->Play(
        it->second->getEffectRef(),
        position.x * invPpu, position.y * invPpu, position.z * invPpu);
    if (handle < 0) {
        WIN_LOG_ERROR("Failed to play effect: " + effectName);
        return "";
    }

    instance->setHandle(handle);
    m_handleToId[handle] = instanceId;
    m_instances[instanceId] = std::move(instance);

    setPosition(instanceId, position);
    setSpeed(instanceId, speed);

    if (loop) {
        WIN_LOG_DEBUG("Effect " + instanceId + " set to loop mode");
    }

    WIN_LOG_DEBUG("Playing effect: " + instanceId);
    return instanceId;
}

std::string EffekseerManager::playAt(const std::string& effectName,
                                      const sf::Vector2f& position,
                                      bool loop,
                                      float speed) {
    return play(effectName, {position.x, position.y, 0.0f}, loop, speed);
}

void EffekseerManager::stop(const std::string& instanceId) {
    std::lock_guard<std::recursive_mutex> lock(m_mutex);

    auto it = m_instances.find(instanceId);
    if (it != m_instances.end()) {
        if (it->second->getHandle() >= 0) {
            m_manager->StopEffect(it->second->getHandle());
            m_handleToId.erase(it->second->getHandle());
        }
        m_instances.erase(it);
    }
}

void EffekseerManager::stopAll() {
    std::lock_guard<std::recursive_mutex> lock(m_mutex);

    if (m_manager != nullptr) {
        m_manager->StopAllEffects();
    }
    m_instances.clear();
    m_handleToId.clear();
}

void EffekseerManager::stopByEffectName(const std::string& effectName) {
    std::lock_guard<std::recursive_mutex> lock(m_mutex);

    std::vector<std::string> toRemove;
    for (const auto& pair : m_instances) {
        if (pair.second->getData()->getName() == effectName) {
            toRemove.push_back(pair.first);
        }
    }

    for (const auto& id : toRemove) {
        stop(id);
    }
}

void EffekseerManager::pause(const std::string& instanceId) {
    std::lock_guard<std::recursive_mutex> lock(m_mutex);

    auto it = m_instances.find(instanceId);
    if (it != m_instances.end() && it->second->getHandle() >= 0) {
        m_manager->StopEffect(it->second->getHandle());
        it->second->setPlaying(false);
    }
}

void EffekseerManager::resume(const std::string& instanceId) {
    std::lock_guard<std::recursive_mutex> lock(m_mutex);

    auto it = m_instances.find(instanceId);
    if (it != m_instances.end() && it->second->getHandle() >= 0) {
        auto data = it->second->getData();
        auto transform = it->second->getTransform();
        float invPpu = 1.0f / m_pixelsPerUnit;

        ::Effekseer::Handle newHandle = m_manager->Play(
            data->getEffectRef(),
            transform->position.X * invPpu,
            transform->position.Y * invPpu,
            transform->position.Z * invPpu);
        if (newHandle >= 0) {
            ::Effekseer::Matrix43 mat;
            transform->updateMatrix(mat, m_pixelsPerUnit);
            m_manager->SetMatrix(newHandle, mat);
            m_manager->SetAllColor(newHandle, transform->color);
            m_manager->SetSpeed(newHandle, transform->speed);

            m_handleToId.erase(it->second->getHandle());
            it->second->setHandle(newHandle);
            m_handleToId[newHandle] = instanceId;
            it->second->setPlaying(true);
        }
    }
}

// =========================================================
// TRANSFORMATIONS
// =========================================================

void EffekseerManager::setPosition(const std::string& instanceId, const sf::Vector3f& position) {
    std::lock_guard<std::recursive_mutex> lock(m_mutex);

    auto it = m_instances.find(instanceId);
    if (it != m_instances.end()) {
        it->second->getTransform()->position = sfToEffekseer(position);
        if (it->second->getHandle() >= 0) {
            ::Effekseer::Matrix43 mat;
            it->second->getTransform()->updateMatrix(mat, m_pixelsPerUnit);
            m_manager->SetMatrix(it->second->getHandle(), mat);
        }
    }
}

void EffekseerManager::setPosition(const std::string& instanceId, const sf::Vector2f& position) {
    setPosition(instanceId, {position.x, position.y, 0.0f});
}

void EffekseerManager::setRotation(const std::string& instanceId, const sf::Vector3f& rotation) {
    std::lock_guard<std::recursive_mutex> lock(m_mutex);

    auto it = m_instances.find(instanceId);
    if (it != m_instances.end()) {
        it->second->getTransform()->rotation = sfToEffekseer(rotation);
        if (it->second->getHandle() >= 0) {
            ::Effekseer::Matrix43 mat;
            it->second->getTransform()->updateMatrix(mat, m_pixelsPerUnit);
            m_manager->SetMatrix(it->second->getHandle(), mat);
        }
    }
}

void EffekseerManager::setScale(const std::string& instanceId, const sf::Vector3f& scale) {
    std::lock_guard<std::recursive_mutex> lock(m_mutex);

    auto it = m_instances.find(instanceId);
    if (it != m_instances.end()) {
        it->second->getTransform()->scale = sfToEffekseer(scale);
        if (it->second->getHandle() >= 0) {
            ::Effekseer::Matrix43 mat;
            it->second->getTransform()->updateMatrix(mat, m_pixelsPerUnit);
            m_manager->SetMatrix(it->second->getHandle(), mat);
        }
    }
}

void EffekseerManager::setColor(const std::string& instanceId, const sf::Color& color) {
    std::lock_guard<std::recursive_mutex> lock(m_mutex);

    auto it = m_instances.find(instanceId);
    if (it != m_instances.end()) {
        it->second->getTransform()->color = {color.r, color.g, color.b, color.a};
        if (it->second->getHandle() >= 0) {
            m_manager->SetAllColor(it->second->getHandle(), it->second->getTransform()->color);
        }
    }
}

void EffekseerManager::setSpeed(const std::string& instanceId, float speed) {
    std::lock_guard<std::recursive_mutex> lock(m_mutex);

    auto it = m_instances.find(instanceId);
    if (it != m_instances.end()) {
        it->second->getTransform()->speed = speed;
        if (it->second->getHandle() >= 0) {
            m_manager->SetSpeed(it->second->getHandle(), speed);
        }
    }
}

// =========================================================
// CAMERA
// =========================================================

void EffekseerManager::setCameraPosition(const sf::Vector3f& position) {
    if (m_renderer == nullptr) return;

    ::Effekseer::Vector3D pos = sfToEffekseer(position);
    ::Effekseer::Vector3D target = {pos.X, pos.Y, pos.Z + 1.0f};
    ::Effekseer::Vector3D up = {0.0f, 1.0f, 0.0f};

    m_cameraMatrix.LookAtRH(pos, target, up);
    m_renderer->SetCameraMatrix(m_cameraMatrix);
}

void EffekseerManager::setCameraLookAt(const sf::Vector3f& target) {
    if (m_renderer == nullptr) return;

    ::Effekseer::Vector3D pos = {0.0f, 0.0f, -1.0f};
    ::Effekseer::Vector3D t = sfToEffekseer(target);
    ::Effekseer::Vector3D up = {0.0f, 1.0f, 0.0f};

    m_cameraMatrix.LookAtRH(pos, t, up);
    m_renderer->SetCameraMatrix(m_cameraMatrix);
}

void EffekseerManager::setCameraView(const sf::Vector3f& position,
                                      const sf::Vector3f& target,
                                      const sf::Vector3f& up) {
    if (m_renderer == nullptr) return;

    m_cameraMatrix.LookAtRH(
        sfToEffekseer(position),
        sfToEffekseer(target),
        sfToEffekseer(up)
    );
    m_renderer->SetCameraMatrix(m_cameraMatrix);
}

void EffekseerManager::syncWithView(const sf::View& view, bool perspective3D, float fovDeg) {
    if (m_renderer == nullptr) return;

    float invPpu = 1.0f / m_pixelsPerUnit;
    sf::Vector2f center = view.getCenter();
    sf::Vector2f size = view.getSize();
    float cx = center.x * invPpu;
    float cy = center.y * invPpu;
    float w = std::max(0.01f, size.x * invPpu);
    float h = std::max(0.01f, size.y * invPpu);

    float rotRad = view.getRotation().asRadians();
    ::Effekseer::Vector3D upVec = {
        std::sin(rotRad),
        -std::cos(rotRad),
        0.0f
    };

    if (perspective3D) {
        float clampedFov = std::max(5.0f, std::min(150.0f, fovDeg));
        float fovRad = clampedFov * 3.14159265f / 180.0f;
        float aspect = w / h;
        float dist = (h * 0.5f) / std::tan(fovRad * 0.5f);
        float zNear = std::max(0.1f, dist * 0.05f);
        float zFar = dist * 6.0f;

        m_projectionMatrix.PerspectiveFovRH(fovRad, aspect, zNear, zFar);
        m_cameraMatrix.LookAtRH(
            {cx, cy, -dist},
            {cx, cy, 0.0f},
            upVec
        );
    } else {
        m_projectionMatrix.OrthographicRH(w, h, 0.1f, 2000.0f * invPpu);
        m_cameraMatrix.LookAtRH(
            {cx, cy, -500.0f * invPpu},
            {cx, cy, 0.0f},
            upVec
        );
    }

    m_renderer->SetProjectionMatrix(m_projectionMatrix);
    m_renderer->SetCameraMatrix(m_cameraMatrix);
}

// =========================================================
// INFORMATIONS
// =========================================================

bool EffekseerManager::isPlaying(const std::string& instanceId) const {
    std::lock_guard<std::recursive_mutex> lock(m_mutex);

    auto it = m_instances.find(instanceId);
    if (it != m_instances.end()) {
        return it->second->isPlaying() &&
               it->second->getHandle() >= 0 &&
               m_manager->Exists(it->second->getHandle());
    }
    return false;
}

bool EffekseerManager::isPlayingEffect(const std::string& effectName) const {
    std::lock_guard<std::recursive_mutex> lock(m_mutex);

    for (const auto& pair : m_instances) {
        if (pair.second->getData()->getName() == effectName && pair.second->isPlaying()) {
            return true;
        }
    }
    return false;
}

std::vector<std::string> EffekseerManager::getActiveInstances() const {
    std::lock_guard<std::recursive_mutex> lock(m_mutex);

    std::vector<std::string> instances;
    for (const auto& pair : m_instances) {
        if (pair.second->isPlaying()) {
            instances.push_back(pair.first);
        }
    }
    return instances;
}

int EffekseerManager::getActiveInstanceCount() const {
    std::lock_guard<std::recursive_mutex> lock(m_mutex);

    int count = 0;
    for (const auto& pair : m_instances) {
        if (pair.second->isPlaying()) count++;
    }
    return count;
}

int EffekseerManager::getLoadedEffectCount() const {
    std::lock_guard<std::recursive_mutex> lock(m_mutex);
    return static_cast<int>(m_effects.size());
}

// =========================================================
// UPDATE & RENDER
// =========================================================

void EffekseerManager::checkFinishedEffects() {
    std::lock_guard<std::recursive_mutex> lock(m_mutex);

    std::vector<std::string> finished;
    float invPpu = 1.0f / m_pixelsPerUnit;

    for (const auto& pair : m_instances) {
        const auto& instance = pair.second;
        if (instance->getHandle() >= 0 && !m_manager->Exists(instance->getHandle())) {
            if (instance->getTransform()->loop && instance->isPlaying()) {
                auto data = instance->getData();
                auto tr = instance->getTransform();
                ::Effekseer::Handle newHandle = m_manager->Play(
                    data->getEffectRef(),
                    tr->position.X * invPpu,
                    tr->position.Y * invPpu,
                    tr->position.Z * invPpu);
                if (newHandle >= 0) {
                    m_handleToId.erase(instance->getHandle());
                    instance->setHandle(newHandle);
                    m_handleToId[newHandle] = pair.first;
                    ::Effekseer::Matrix43 mat;
                    tr->updateMatrix(mat, m_pixelsPerUnit);
                    m_manager->SetMatrix(newHandle, mat);
                    m_manager->SetAllColor(newHandle, tr->color);
                    m_manager->SetSpeed(newHandle, tr->speed);
                    continue;
                }
            }
            finished.push_back(pair.first);
            if (m_onEffectFinished) {
                m_onEffectFinished(pair.first);
            }
        }
    }

    for (const auto& id : finished) {
        auto it = m_instances.find(id);
        if (it != m_instances.end()) {
            m_handleToId.erase(it->second->getHandle());
            m_instances.erase(it);
        }
    }
}

void EffekseerManager::update(float dt) {
    if (!m_initialized || m_manager == nullptr) return;

    std::lock_guard<std::recursive_mutex> lock(m_mutex);

    static float s_elapsedSec = 0.0f;
    s_elapsedSec += dt;
    if (m_renderer != nullptr) {
        m_renderer->SetTime(s_elapsedSec);
    }

    m_manager->Update(dt * 60.0f);
    checkFinishedEffects();
}

void EffekseerManager::render() {
    if (!m_initialized || m_manager == nullptr || m_renderer == nullptr || !m_visible) return;

    std::lock_guard<std::recursive_mutex> lock(m_mutex);
    if (m_instances.empty()) return;

    sf::Vector2u winSize{0, 0};
    GLint savedViewport[4] = {0, 0, 0, 0};

    if (m_window) {
        (void)m_window->setActive(true);
        m_window->pushGLStates();
        m_window->resetGLStates();
        glGetIntegerv(GL_VIEWPORT, savedViewport);

        // 1. Capturer le backbuffer SFML pour la distorsion et comme fond du FBO HDR
        winSize = m_window->getSize();
        if (winSize.x > 0 && winSize.y > 0) {
            GLuint bgTex = static_cast<GLuint>(m_bgTexture);
            if (bgTex == 0 || m_bgTexSize != winSize) {
                if (bgTex != 0) {
                    glDeleteTextures(1, &bgTex);
                }
                glGenTextures(1, &bgTex);
                glBindTexture(GL_TEXTURE_2D, bgTex);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
                glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8,
                             static_cast<GLsizei>(winSize.x), static_cast<GLsizei>(winSize.y),
                             0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
                m_bgTexture = static_cast<unsigned int>(bgTex);
                m_bgTexSize = winSize;
            }
            glBindTexture(GL_TEXTURE_2D, bgTex);
            glCopyTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 0, 0,
                                static_cast<GLsizei>(winSize.x), static_cast<GLsizei>(winSize.y));
            glBindTexture(GL_TEXTURE_2D, 0);

            auto* glRenderer = static_cast<::EffekseerRendererGL::Renderer*>(m_renderer.Get());
            glRenderer->SetBackground(bgTex, false);
        }
    }

    sf::Vector2u hdrSize{
        std::max(1u, static_cast<unsigned int>(std::round(static_cast<float>(winSize.x) * m_resolutionScale))),
        std::max(1u, static_cast<unsigned int>(std::round(static_cast<float>(winSize.y) * m_resolutionScale)))
    };
    bool useHdr = m_hdrEnabled && m_hdrReady && m_window && ensureHDRTargets(hdrSize);

    if (useHdr) {
        GLint prevFbo = 0;
        glGetIntegerv(GL_FRAMEBUFFER_BINDING, &prevFbo);

        // 2. Copier m_bgTexture dans m_hdrFbo et vider la profondeur
        glHdr().BindFramebuffer(GL_FRAMEBUFFER, m_hdrFbo);
        glViewport(0, 0, static_cast<GLsizei>(hdrSize.x), static_cast<GLsizei>(hdrSize.y));
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_BLEND);

        glHdr().UseProgram(m_progCopy);
        glHdr().ActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(m_bgTexture));
        glHdr().Uniform1i(glHdr().GetUniformLocation(m_progCopy, "uTex"), 0);
        glHdr().BindVertexArray(m_quadVao);
        glDrawArrays(GL_TRIANGLES, 0, 6);
        glHdr().BindVertexArray(0);
        glHdr().UseProgram(0);

        glDisable(GL_SCISSOR_TEST);
        glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
        glDepthMask(GL_TRUE);
        glClear(GL_DEPTH_BUFFER_BIT);
        // Remettre le viewport de la vue SFML (ex: bandes noires 16:9) proportionnel a hdrSize
        float vpScaleX = static_cast<float>(hdrSize.x) / static_cast<float>(std::max(1u, winSize.x));
        float vpScaleY = static_cast<float>(hdrSize.y) / static_cast<float>(std::max(1u, winSize.y));
        glViewport(
            static_cast<GLint>(std::round(static_cast<float>(savedViewport[0]) * vpScaleX)),
            static_cast<GLint>(std::round(static_cast<float>(savedViewport[1]) * vpScaleY)),
            std::max<GLsizei>(1, static_cast<GLsizei>(std::round(static_cast<float>(savedViewport[2]) * vpScaleX))),
            std::max<GLsizei>(1, static_cast<GLsizei>(std::round(static_cast<float>(savedViewport[3]) * vpScaleY)))
        );

        // 3. Dessiner Effekseer en HDR (RGBA16F)
        m_renderer->SetProjectionMatrix(m_projectionMatrix);
        m_renderer->SetCameraMatrix(m_cameraMatrix);
        if (m_renderer->BeginRendering()) {
            m_manager->Draw();
            m_renderer->EndRendering();
        }

        // 4. Passe Bloom (extraction des pics HDR > threshold + flou gaussien)
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_BLEND);
        unsigned int bw = std::max(1u, hdrSize.x / 4u);
        unsigned int bh = std::max(1u, hdrSize.y / 4u);

        if (m_bloomEnabled && m_bloomIntensity > 0.001f) {
            glHdr().BindFramebuffer(GL_FRAMEBUFFER, m_bloomFbo[0]);
            glViewport(0, 0, static_cast<GLsizei>(bw), static_cast<GLsizei>(bh));
            glHdr().UseProgram(m_progBright);
            glHdr().ActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, m_hdrColorTex);
            glHdr().Uniform1i(glHdr().GetUniformLocation(m_progBright, "uHdrTex"), 0);
            glHdr().Uniform1f(glHdr().GetUniformLocation(m_progBright, "uThreshold"), m_bloomThreshold);
            glHdr().BindVertexArray(m_quadVao);
            glDrawArrays(GL_TRIANGLES, 0, 6);

            // Ping-pong flou gaussien (3 passes = halo doux)
            glHdr().UseProgram(m_progBlur);
            glHdr().Uniform1i(glHdr().GetUniformLocation(m_progBlur, "uTex"), 0);
            GLint offsetLoc = glHdr().GetUniformLocation(m_progBlur, "uTexelOffset");
            for (int pass = 0; pass < 3; ++pass) {
                glHdr().BindFramebuffer(GL_FRAMEBUFFER, m_bloomFbo[1]);
                glBindTexture(GL_TEXTURE_2D, m_bloomTex[0]);
                glHdr().Uniform2f(offsetLoc, 1.5f / static_cast<float>(bw), 0.0f);
                glDrawArrays(GL_TRIANGLES, 0, 6);

                glHdr().BindFramebuffer(GL_FRAMEBUFFER, m_bloomFbo[0]);
                glBindTexture(GL_TEXTURE_2D, m_bloomTex[1]);
                glHdr().Uniform2f(offsetLoc, 0.0f, 1.5f / static_cast<float>(bh));
                glDrawArrays(GL_TRIANGLES, 0, 6);
            }
            glHdr().BindVertexArray(0);
        }

        // 5. Composition finale + Tone Mapping HDR sur la fenetre SFML
        glHdr().BindFramebuffer(GL_FRAMEBUFFER, static_cast<GLuint>(prevFbo));
        glViewport(0, 0, static_cast<GLsizei>(winSize.x), static_cast<GLsizei>(winSize.y));
        glHdr().UseProgram(m_progComposite);
        glHdr().ActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, m_hdrColorTex);
        glHdr().Uniform1i(glHdr().GetUniformLocation(m_progComposite, "uHdrTex"), 0);
        glHdr().ActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, m_bloomTex[0]);
        glHdr().Uniform1i(glHdr().GetUniformLocation(m_progComposite, "uBloomTex"), 1);
        glHdr().Uniform1f(glHdr().GetUniformLocation(m_progComposite, "uBloomIntensity"),
                          m_bloomEnabled ? m_bloomIntensity : 0.0f);
        glHdr().Uniform1f(glHdr().GetUniformLocation(m_progComposite, "uExposure"), m_exposure);

        glHdr().BindVertexArray(m_quadVao);
        glDrawArrays(GL_TRIANGLES, 0, 6);
        glHdr().BindVertexArray(0);
        glHdr().UseProgram(0);
        glHdr().ActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, 0);
    } else {
        if (m_window) {
            glDisable(GL_SCISSOR_TEST);
            glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
            glDepthMask(GL_TRUE);
            glClear(GL_DEPTH_BUFFER_BIT);
        }
        m_renderer->SetProjectionMatrix(m_projectionMatrix);
        m_renderer->SetCameraMatrix(m_cameraMatrix);
        if (m_renderer->BeginRendering()) {
            m_manager->Draw();
            m_renderer->EndRendering();
        }
    }

    if (m_window) {
        m_window->popGLStates();
        m_window->resetGLStates();
    }
}

// =========================================================
// UTILITAIRES
// =========================================================

void EffekseerManager::printStats() const {
    std::lock_guard<std::recursive_mutex> lock(m_mutex);

    WIN_LOG_INFO("=== EffekseerManager Stats ===");
    WIN_LOG_INFO("Initialized: " + std::string(m_initialized ? "Yes" : "No"));
    WIN_LOG_INFO("Loaded effects: " + std::to_string(m_effects.size()));
    WIN_LOG_INFO("Active instances: " + std::to_string(getActiveInstanceCount()));
    WIN_LOG_INFO("Viewport: " + std::to_string(m_viewportSize.x) + "x" + std::to_string(m_viewportSize.y));
    WIN_LOG_INFO("PixelsPerUnit: " + std::to_string(m_pixelsPerUnit));
    WIN_LOG_INFO("HDR+Bloom: " + std::string((m_hdrEnabled && m_hdrReady) ? "ON" : "OFF"));
    WIN_LOG_INFO("==============================");
}

} // namespace Effects
} // namespace win