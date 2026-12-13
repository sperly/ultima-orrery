#pragma once
#include <glad/glad.h>
#include <filesystem>
#include <string>

namespace render {

void installDebugOutput();
// Locate a data file (shaders/..., assets/...). Search order: $ORRERY_DATA, the working directory,
// the source tree this binary was built from, then the executable's folder (installed/zipped builds).
std::filesystem::path dataPath(const std::string& relative);
// UTF-8 string for C APIs such as stb (Windows paths may hold non-ASCII characters).
std::string utf8(const std::filesystem::path& p);

// RAII wrappers for GL names.
struct GLBuffer {
    GLuint id = 0;
    GLBuffer() = default;
    GLBuffer(const GLBuffer&) = delete;
    GLBuffer& operator=(const GLBuffer&) = delete;
    ~GLBuffer() { if (id) glDeleteBuffers(1, &id); }
    void create() { if (!id) glCreateBuffers(1, &id); }
};
struct GLVertexArray {
    GLuint id = 0;
    GLVertexArray() = default;
    GLVertexArray(const GLVertexArray&) = delete;
    GLVertexArray& operator=(const GLVertexArray&) = delete;
    ~GLVertexArray() { if (id) glDeleteVertexArrays(1, &id); }
    void create() { if (!id) glCreateVertexArrays(1, &id); }
};

// Color (+ optional depth) render target.
struct RenderTarget {
    GLuint fbo = 0, color = 0, depth = 0;
    int width = 0, height = 0, samples = 0;
    GLenum format = GL_RGBA16F;
    void create(int w, int h, GLenum fmt, int msaa, bool withDepth);
    void destroy();
    ~RenderTarget() { destroy(); }
};

} // namespace render
