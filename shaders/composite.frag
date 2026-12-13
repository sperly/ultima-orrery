#version 450 core
in vec2 vUV;
uniform sampler2D uScene;
uniform sampler2D uBloom0;
uniform sampler2D uBloom1;
uniform sampler2D uBloom2;
uniform float uBloomStrength;
uniform float uExposure;
out vec4 fragColor;

vec3 aces(vec3 x) {
    const float a = 2.51, b = 0.03, c = 2.43, d = 0.59, e = 0.14;
    return clamp((x * (a * x + b)) / (x * (c * x + d) + e), 0.0, 1.0);
}

void main() {
    vec3 hdr = texture(uScene, vUV).rgb;
    vec3 bloom = texture(uBloom0, vUV).rgb * 0.5 + texture(uBloom1, vUV).rgb * 0.3 + texture(uBloom2, vUV).rgb * 0.2;
    vec3 c = aces((hdr + bloom * uBloomStrength) * uExposure);
    c = pow(c, vec3(1.0 / 2.2));
    // Tiny dither to hide banding in faint trails.
    float n = fract(sin(dot(gl_FragCoord.xy, vec2(12.9898, 78.233))) * 43758.5453);
    fragColor = vec4(c + (n - 0.5) / 255.0, 1.0);
}
