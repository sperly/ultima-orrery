#version 450 core
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec2 aUV;

uniform mat4 uViewProj;
uniform mat3 uOrient;   // body-fixed -> world (ecliptic)
uniform vec3 uCenter;   // body center relative to the camera
uniform float uRadius;

out vec3 vWorld;
out vec3 vNormal;
out vec2 vUV;
out vec3 vLocal;

void main() {
    vec3 n = uOrient * aNormal;
    vWorld = uCenter + n * uRadius;
    vNormal = n;
    vUV = aUV;
    vLocal = aPos;
    gl_Position = uViewProj * vec4(vWorld, 1.0);
}
