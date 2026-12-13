#version 450 core
layout(location = 0) in vec4 aPosSize;   // camera-relative position, point size in px
layout(location = 1) in vec4 aColor;
uniform mat4 uViewProj;
out vec4 vColor;
void main() {
    vColor = aColor;
    gl_Position = uViewProj * vec4(aPosSize.xyz, 1.0);
    gl_PointSize = aPosSize.w;
}
