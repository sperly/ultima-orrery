#version 450 core
in vec3 vWorld;
in vec3 vNormal;
in vec2 vUV;
in vec3 vLocal;

uniform sampler2D uDay;
uniform sampler2D uNight;
uniform sampler2D uClouds;
uniform int uHasDay;
uniform int uHasNight;
uniform int uHasClouds;
uniform vec3 uColor;
uniform vec3 uSunPos;        // camera-relative
uniform float uSunIntensity;
uniform int uEmissive;
uniform float uEmissiveGain;
uniform float uSeed;
uniform vec3 uAtmosphere;    // rim color, zero for none
uniform float uAmbient;

out vec4 fragColor;

float hash(vec3 p) {
    p = fract(p * 0.3183099 + vec3(0.1, 0.2, 0.3) + uSeed);
    p *= 17.0;
    return fract(p.x * p.y * p.z * (p.x + p.y + p.z));
}
float noise(vec3 x) {
    vec3 i = floor(x), f = fract(x);
    f = f * f * (3.0 - 2.0 * f);
    return mix(mix(mix(hash(i + vec3(0, 0, 0)), hash(i + vec3(1, 0, 0)), f.x),
                   mix(hash(i + vec3(0, 1, 0)), hash(i + vec3(1, 1, 0)), f.x), f.y),
               mix(mix(hash(i + vec3(0, 0, 1)), hash(i + vec3(1, 0, 1)), f.x),
                   mix(hash(i + vec3(0, 1, 1)), hash(i + vec3(1, 1, 1)), f.x), f.y), f.z);
}
float fbm(vec3 p) {
    float a = 0.5, s = 0.0;
    for (int k = 0; k < 5; ++k) { s += a * noise(p); p *= 2.03; a *= 0.5; }
    return s;
}

void main() {
    vec3 N = normalize(vNormal);
    vec3 V = normalize(-vWorld);
    vec3 albedo;
    if (uHasDay == 1) albedo = texture(uDay, vUV).rgb;
    else albedo = uColor * (0.65 + 0.7 * fbm(vLocal * 3.0));

    if (uEmissive == 1) {
        float mu = max(dot(N, V), 0.0);
        float limb = 0.4 + 0.6 * pow(mu, 0.5);
        fragColor = vec4(albedo * uEmissiveGain * limb, 1.0);
        return;
    }

    vec3 L = normalize(uSunPos - vWorld);
    float ndl = dot(N, L);
    if (uHasClouds == 1) {
        float c = texture(uClouds, vUV).r;
        albedo = mix(albedo, vec3(1.0), c * 0.85);
    }
    float diffuse = smoothstep(-0.03, 0.12, ndl) * max(ndl, 0.0) + smoothstep(-0.03, 0.12, ndl) * 0.04;
    vec3 col = albedo * (diffuse * uSunIntensity + uAmbient);

    if (uHasNight == 1) {
        float night = 1.0 - smoothstep(-0.15, 0.1, ndl);
        col += texture(uNight, vUV).rgb * night * 1.2;
    }
    if (dot(uAtmosphere, uAtmosphere) > 0.0) {
        float rim = pow(1.0 - max(dot(N, V), 0.0), 3.0);
        col += uAtmosphere * rim * smoothstep(-0.3, 0.5, ndl) * uSunIntensity;
    }
    fragColor = vec4(col, 1.0);
}
