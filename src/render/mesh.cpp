#include "render/mesh.hpp"
#include <cmath>
#include <cstddef>
#include <vector>

namespace render {

namespace {
struct Vertex { float p[3]; float n[3]; float uv[2]; };

void upload(Mesh& m, const std::vector<Vertex>& v, const std::vector<unsigned>& idx) {
    m.vao.create();
    m.vbo.create();
    m.ibo.create();
    glNamedBufferStorage(m.vbo.id, GLsizeiptr(v.size() * sizeof(Vertex)), v.data(), 0);
    glNamedBufferStorage(m.ibo.id, GLsizeiptr(idx.size() * sizeof(unsigned)), idx.data(), 0);
    glVertexArrayVertexBuffer(m.vao.id, 0, m.vbo.id, 0, sizeof(Vertex));
    glVertexArrayElementBuffer(m.vao.id, m.ibo.id);
    for (GLuint a = 0; a < 3; ++a) glEnableVertexArrayAttrib(m.vao.id, a);
    glVertexArrayAttribFormat(m.vao.id, 0, 3, GL_FLOAT, GL_FALSE, offsetof(Vertex, p));
    glVertexArrayAttribFormat(m.vao.id, 1, 3, GL_FLOAT, GL_FALSE, offsetof(Vertex, n));
    glVertexArrayAttribFormat(m.vao.id, 2, 2, GL_FLOAT, GL_FALSE, offsetof(Vertex, uv));
    for (GLuint a = 0; a < 3; ++a) glVertexArrayAttribBinding(m.vao.id, a, 0);
    m.indexCount = GLsizei(idx.size());
}
} // namespace

void Mesh::draw() const {
    glBindVertexArray(vao.id);
    glDrawElements(GL_TRIANGLES, indexCount, GL_UNSIGNED_INT, nullptr);
}

void Mesh::uvSphere(Mesh& m, int slices, int stacks) {
    std::vector<Vertex> v;
    std::vector<unsigned> idx;
    const float pi = 3.14159265358979f;
    for (int j = 0; j <= stacks; ++j) {
        float vv = float(j) / stacks;            // 0 = south pole, 1 = north pole
        float lat = (vv - 0.5f) * pi;
        for (int i = 0; i <= slices; ++i) {
            float uu = float(i) / slices;        // u = 0.5 at the prime meridian (+x)
            float lon = (uu - 0.5f) * 2 * pi;
            float x = std::cos(lat) * std::cos(lon), y = std::cos(lat) * std::sin(lon), z = std::sin(lat);
            v.push_back({{x, y, z}, {x, y, z}, {uu, vv}});
        }
    }
    for (int j = 0; j < stacks; ++j)
        for (int i = 0; i < slices; ++i) {
            unsigned a = unsigned(j * (slices + 1) + i), b = a + unsigned(slices + 1);
            idx.insert(idx.end(), {a, a + 1, b, a + 1, b + 1, b});
        }
    upload(m, v, idx);
}

void Mesh::annulus(Mesh& m, int segments) {
    std::vector<Vertex> v;
    std::vector<unsigned> idx;
    for (int i = 0; i <= segments; ++i) {
        float a = float(i) / segments * 6.2831853f;
        float c = std::cos(a), s = std::sin(a);
        v.push_back({{c, s, 0}, {0, 0, 1}, {0, 0.5f}});  // inner edge (uv.x = 0)
        v.push_back({{c, s, 0}, {0, 0, 1}, {1, 0.5f}});  // outer edge (uv.x = 1)
    }
    for (int i = 0; i < segments; ++i) {
        unsigned a = unsigned(2 * i);
        idx.insert(idx.end(), {a, a + 1, a + 2, a + 1, a + 3, a + 2});
    }
    upload(m, v, idx);
}

} // namespace render
