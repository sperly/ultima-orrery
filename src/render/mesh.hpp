#pragma once
#include "render/gl_util.hpp"

namespace render {

// Indexed triangle mesh with position (vec3), normal (vec3), uv (vec2).
struct Mesh {
    GLVertexArray vao;
    GLBuffer vbo, ibo;
    GLsizei indexCount = 0;
    void draw() const;

    static void uvSphere(Mesh& m, int slices, int stacks);
    // Flat annulus in the z=0 plane, radii 1..outerOverInner scaled later via uniforms (uses r in [0,1]).
    static void annulus(Mesh& m, int segments);
};

} // namespace render
