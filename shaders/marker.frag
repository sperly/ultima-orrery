#version 450 core
in vec4 vColor;
out vec4 fragColor;
void main() {
    vec2 p = gl_PointCoord * 2.0 - 1.0;
    float r2 = dot(p, p);
    if (r2 > 1.0) discard;
    float a = exp(-r2 * 3.0);
    fragColor = vec4(vColor.rgb * a * vColor.a, 0.0);
}
