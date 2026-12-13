#version 450 core
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec2 aUV;

uniform mat4 uViewProj;
uniform mat3 uOrient;
uniform vec3 uCenter;
uniform float uInner;
uniform float uOuter;

out vec3 vWorld;
out float vR;

void main() {
    float r = mix(uInner, uOuter, aUV.x);
    vWorld = uCenter + uOrient * (aPos * r);
    vR = aUV.x;
    gl_Position = uViewProj * vec4(vWorld, 1.0);
}
