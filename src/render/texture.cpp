#include "render/texture.hpp"
#include "render/gl_util.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#define STB_IMAGE_IMPLEMENTATION
#define STBI_WINDOWS_UTF8
#include <stb_image.h>

namespace render {

Texture::~Texture() {
    if (id_) glDeleteTextures(1, &id_);
}

bool Texture::load(const std::string& file, bool srgb, bool clampS) {
    if (file.empty()) return false;
    std::error_code ec;
    std::filesystem::path fsPath = dataPath("assets/textures/" + file);
    if (!std::filesystem::exists(fsPath, ec)) return false;
    std::string path = utf8(fsPath);
    stbi_set_flip_vertically_on_load(1);
    int w = 0, h = 0, n = 0;
    unsigned char* px = stbi_load(path.c_str(), &w, &h, &n, 4);
    if (!px) {
        std::fprintf(stderr, "failed to decode %s\n", path.c_str());
        return false;
    }
    int levels = 1 + int(std::floor(std::log2(std::max(w, h))));
    glCreateTextures(GL_TEXTURE_2D, 1, &id_);
    glTextureStorage2D(id_, levels, srgb ? GL_SRGB8_ALPHA8 : GL_RGBA8, w, h);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTextureSubImage2D(id_, 0, 0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, px);
    glGenerateTextureMipmap(id_);
    glTextureParameteri(id_, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTextureParameteri(id_, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTextureParameteri(id_, GL_TEXTURE_WRAP_S, clampS ? GL_CLAMP_TO_EDGE : GL_REPEAT);
    glTextureParameteri(id_, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    constexpr GLenum kMaxAniso = 0x84FF, kAniso = 0x84FE;  // GL_EXT_texture_filter_anisotropic / GL 4.6
    GLfloat maxAniso = 0;
    glGetFloatv(kMaxAniso, &maxAniso);
    if (glGetError() == GL_NO_ERROR && maxAniso > 1) glTextureParameterf(id_, kAniso, std::min(8.0f, maxAniso));
    stbi_image_free(px);
    return true;
}

} // namespace render
