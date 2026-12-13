#pragma once
#include <glad/glad.h>
#include <string>

namespace render {

class Texture {
public:
    Texture() = default;
    Texture(const Texture&) = delete;
    Texture& operator=(const Texture&) = delete;
    Texture(Texture&& o) noexcept : id_(o.id_) { o.id_ = 0; }
    ~Texture();

    // Loads assets/textures/<file>; returns false (and stays empty) if missing.
    bool load(const std::string& file, bool srgb, bool clampS = false);
    bool valid() const { return id_ != 0; }
    GLuint id() const { return id_; }
    void bind(int unit) const { glBindTextureUnit(GLuint(unit), id_); }

private:
    GLuint id_ = 0;
};

} // namespace render
