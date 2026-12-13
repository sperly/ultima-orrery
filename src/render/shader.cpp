#include "render/shader.hpp"
#include "render/gl_util.hpp"
#include <cstdio>
#include <fstream>
#include <glm/gtc/type_ptr.hpp>
#include <sstream>
#include <vector>

namespace render {

static std::string readFile(const std::string& rel) {
    std::filesystem::path path = dataPath("shaders/" + rel);
    std::ifstream f(path);
    if (!f) {
        std::fprintf(stderr, "cannot open shader %s\n", utf8(path).c_str());
        return {};
    }
    std::stringstream ss;
    ss << f.rdbuf();
    return ss.str();
}

static GLuint compile(GLenum type, const std::string& src, const std::string& name) {
    GLuint s = glCreateShader(type);
    const char* p = src.c_str();
    glShaderSource(s, 1, &p, nullptr);
    glCompileShader(s);
    GLint ok = 0;
    glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[4096];
        glGetShaderInfoLog(s, sizeof log, nullptr, log);
        std::fprintf(stderr, "shader %s failed:\n%s\n", name.c_str(), log);
        glDeleteShader(s);
        return 0;
    }
    return s;
}

Shader::~Shader() {
    if (prog_) glDeleteProgram(prog_);
}

bool Shader::load(const std::string& vert, const std::string& frag, const std::string& geom) {
    std::vector<GLuint> stages;
    stages.push_back(compile(GL_VERTEX_SHADER, readFile(vert), vert));
    stages.push_back(compile(GL_FRAGMENT_SHADER, readFile(frag), frag));
    if (!geom.empty()) stages.push_back(compile(GL_GEOMETRY_SHADER, readFile(geom), geom));
    for (GLuint s : stages)
        if (!s) return false;
    GLuint p = glCreateProgram();
    for (GLuint s : stages) glAttachShader(p, s);
    glLinkProgram(p);
    for (GLuint s : stages) glDeleteShader(s);
    GLint ok = 0;
    glGetProgramiv(p, GL_LINK_STATUS, &ok);
    if (!ok) {
        char log[4096];
        glGetProgramInfoLog(p, sizeof log, nullptr, log);
        std::fprintf(stderr, "link %s+%s failed:\n%s\n", vert.c_str(), frag.c_str(), log);
        glDeleteProgram(p);
        return false;
    }
    if (prog_) glDeleteProgram(prog_);
    prog_ = p;
    locs_.clear();
    return true;
}

GLint Shader::loc(const char* name) {
    auto it = locs_.find(name);
    if (it != locs_.end()) return it->second;
    GLint l = glGetUniformLocation(prog_, name);
    locs_.emplace(name, l);
    return l;
}

void Shader::set(const char* n, int v) { glProgramUniform1i(prog_, loc(n), v); }
void Shader::set(const char* n, float v) { glProgramUniform1f(prog_, loc(n), v); }
void Shader::set(const char* n, const glm::vec2& v) { glProgramUniform2fv(prog_, loc(n), 1, glm::value_ptr(v)); }
void Shader::set(const char* n, const glm::vec3& v) { glProgramUniform3fv(prog_, loc(n), 1, glm::value_ptr(v)); }
void Shader::set(const char* n, const glm::vec4& v) { glProgramUniform4fv(prog_, loc(n), 1, glm::value_ptr(v)); }
void Shader::set(const char* n, const glm::mat3& v) { glProgramUniformMatrix3fv(prog_, loc(n), 1, GL_FALSE, glm::value_ptr(v)); }
void Shader::set(const char* n, const glm::mat4& v) { glProgramUniformMatrix4fv(prog_, loc(n), 1, GL_FALSE, glm::value_ptr(v)); }
void Shader::setArray(const char* n, const glm::vec4* v, int count) {
    glProgramUniform4fv(prog_, loc(n), count, glm::value_ptr(v[0]));
}

} // namespace render
