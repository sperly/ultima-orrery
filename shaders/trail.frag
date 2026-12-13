#version 450 core
in float gAlpha;
flat in int gBody;
uniform vec4 uColors[64];
uniform float uIntensity;
out vec4 fragColor;
void main() {
    vec4 c = uColors[gBody];
    fragColor = vec4(c.rgb * gAlpha * c.a * uIntensity, 0.0);
}
