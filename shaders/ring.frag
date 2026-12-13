#version 450 core
in vec3 vWorld;
in float vR;

uniform sampler2D uRing;
uniform int uHasRing;
uniform vec3 uSunPos;
uniform vec3 uCenter;
uniform float uPlanetRadius;
uniform float uSunIntensity;

out vec4 fragColor;

void main() {
    vec4 t;
    if (uHasRing == 1) {
        t = texture(uRing, vec2(vR, 0.5));
    } else {
        float bands = 0.55 + 0.45 * sin(vR * 90.0) * sin(vR * 23.0 + 1.0);
        float gap = smoothstep(0.55, 0.57, vR) * (1.0 - smoothstep(0.6, 0.62, vR));
        t = vec4(vec3(0.85, 0.78, 0.62) * bands, (0.75 * bands) * (1.0 - gap));
    }
    // Planet shadow: does the ray toward the Sun hit the planet sphere?
    vec3 d = normalize(uSunPos - vWorld);
    vec3 oc = vWorld - uCenter;
    float b = dot(oc, d);
    float c = dot(oc, oc) - uPlanetRadius * uPlanetRadius;
    float h = b * b - c;
    float shadow = (h > 0.0 && b < 0.0) ? 0.08 : 1.0;
    vec3 col = t.rgb * (shadow * uSunIntensity * 0.55 + 0.02);
    fragColor = vec4(col * t.a, t.a);   // premultiplied
}
