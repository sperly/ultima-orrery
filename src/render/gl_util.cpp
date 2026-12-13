#include "render/gl_util.hpp"
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <iterator>
#include <string_view>
#ifdef _WIN32
#include <windows.h>
#endif

namespace render {

static void GLAPIENTRY onDebug(GLenum, GLenum type, GLuint id, GLenum severity, GLsizei, const GLchar* msg, const void*) {
    if (severity == GL_DEBUG_SEVERITY_NOTIFICATION) return;
    if (id == 131185 || id == 131204) return;
    std::fprintf(stderr, "[GL%s] %s\n", type == GL_DEBUG_TYPE_ERROR ? " ERROR" : "", msg);
}

void installDebugOutput() {
    GLint flags = 0;
    glGetIntegerv(GL_CONTEXT_FLAGS, &flags);
    if (flags & GL_CONTEXT_FLAG_DEBUG_BIT) {
        glEnable(GL_DEBUG_OUTPUT);
        glEnable(GL_DEBUG_OUTPUT_SYNCHRONOUS);
        glDebugMessageCallback(onDebug, nullptr);
    }
}

namespace fs = std::filesystem;

static fs::path executableDir() {
#ifdef _WIN32
    wchar_t buf[32768];
    DWORD n = GetModuleFileNameW(nullptr, buf, DWORD(std::size(buf)));
    if (n > 0 && n < std::size(buf)) return fs::path(std::wstring(buf, n)).parent_path();
#else
    std::error_code ec;
    fs::path p = fs::read_symlink("/proc/self/exe", ec);
    if (!ec) return p.parent_path();
#endif
    return {};
}

std::string utf8(const fs::path& p) {
    auto s = p.u8string();
    return std::string(s.begin(), s.end());
}

fs::path dataPath(const std::string& relative) {
    std::error_code ec;
    if (const char* env = std::getenv("ORRERY_DATA")) {
        fs::path p = fs::path(env) / relative;
        if (fs::exists(p, ec)) return p;
    }
    if (fs::exists(relative, ec)) return relative;
    static const std::string_view srcDir = ORRERY_SOURCE_DIR;   // UTF-8 from CMake
    fs::path src = fs::path(std::u8string(srcDir.begin(), srcDir.end())) / relative;
    if (fs::exists(src, ec)) return src;
    static const fs::path exeDir = executableDir();
    if (!exeDir.empty()) {
        for (const fs::path& base : {exeDir, exeDir.parent_path()}) {
            fs::path p = base / relative;
            if (fs::exists(p, ec)) return p;
        }
    }
    return src;
}

void RenderTarget::create(int w, int h, GLenum fmt, int msaa, bool withDepth) {
    destroy();
    width = w;
    height = h;
    samples = msaa;
    format = fmt;
    glCreateFramebuffers(1, &fbo);
    if (msaa > 1) {
        glCreateTextures(GL_TEXTURE_2D_MULTISAMPLE, 1, &color);
        glTextureStorage2DMultisample(color, msaa, fmt, w, h, GL_TRUE);
    } else {
        glCreateTextures(GL_TEXTURE_2D, 1, &color);
        glTextureStorage2D(color, 1, fmt, w, h);
        glTextureParameteri(color, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTextureParameteri(color, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTextureParameteri(color, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTextureParameteri(color, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    }
    glNamedFramebufferTexture(fbo, GL_COLOR_ATTACHMENT0, color, 0);
    if (withDepth) {
        glCreateRenderbuffers(1, &depth);
        if (msaa > 1) glNamedRenderbufferStorageMultisample(depth, msaa, GL_DEPTH_COMPONENT32F, w, h);
        else glNamedRenderbufferStorage(depth, GL_DEPTH_COMPONENT32F, w, h);
        glNamedFramebufferRenderbuffer(fbo, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, depth);
    }
    if (glCheckNamedFramebufferStatus(fbo, GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
        std::fprintf(stderr, "framebuffer incomplete\n");
}

void RenderTarget::destroy() {
    if (fbo) glDeleteFramebuffers(1, &fbo);
    if (color) glDeleteTextures(1, &color);
    if (depth) glDeleteRenderbuffers(1, &depth);
    fbo = color = depth = 0;
}

} // namespace render
