#version 450 core
in vec2 vUV;
uniform sampler2D uSrc;
uniform vec2 uDir;   // texel step along the blur axis
out vec4 fragColor;
void main() {
    const float w[5] = float[](0.2270270, 0.1945946, 0.1216216, 0.0540541, 0.0162162);
    vec3 c = texture(uSrc, vUV).rgb * w[0];
    for (int i = 1; i < 5; ++i) {
        c += texture(uSrc, vUV + uDir * float(i) * 1.5).rgb * w[i];
        c += texture(uSrc, vUV - uDir * float(i) * 1.5).rgb * w[i];
    }
    fragColor = vec4(c, 1.0);
}
