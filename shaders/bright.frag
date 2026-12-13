#version 450 core
in vec2 vUV;
uniform sampler2D uSrc;
uniform float uThreshold;
out vec4 fragColor;
void main() {
    vec3 c = texture(uSrc, vUV).rgb;
    float b = max(c.r, max(c.g, c.b));
    float knee = 0.5;
    float soft = clamp(b - uThreshold + knee, 0.0, 2.0 * knee);
    soft = soft * soft / (4.0 * knee + 1e-4);
    float w = max(soft, b - uThreshold) / max(b, 1e-4);
    fragColor = vec4(c * w, 1.0);
}
