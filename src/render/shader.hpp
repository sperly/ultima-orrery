#pragma once
#include <glad/glad.h>
#include <glm/glm.hpp>
#include <string>
#include <unordered_map>

namespace render {

class Shader {
public:
    Shader() = default;
    Shader(const Shader&) = delete;
    Shader& operator=(const Shader&) = delete;
    ~Shader();

    // Paths relative to the shaders/ directory. Geometry shader is optional.
    bool load(const std::string& vert, const std::string& frag, const std::string& geom = "");
    void use() const { glUseProgram(prog_); }
    GLuint id() const { return prog_; }

    void set(const char* name, int v);
    void set(const char* name, float v);
    void set(const char* name, const glm::vec2& v);
    void set(const char* name, const glm::vec3& v);
    void set(const char* name, const glm::vec4& v);
    void set(const char* name, const glm::mat3& v);
    void set(const char* name, const glm::mat4& v);
    void setArray(const char* name, const glm::vec4* v, int count);

private:
    GLint loc(const char* name);
    GLuint prog_ = 0;
    std::unordered_map<std::string, GLint> locs_;
};

} // namespace render
