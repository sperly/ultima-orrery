#version 450 core
in vec2 vUV;
uniform mat4 uInvViewProj;
uniform sampler2D uSky;
uniform int uHasSky;
uniform float uBrightness;
out vec4 fragColor;

const float PI = 3.14159265358979;
const float EPS = 0.40909280;   // obliquity of the ecliptic, rad

float hash(vec3 p) { return fract(sin(dot(p, vec3(127.1, 311.7, 74.7))) * 43758.5453); }

void main() {
    vec4 p = uInvViewProj * vec4(vUV * 2.0 - 1.0, 1.0, 1.0);
    vec3 ecl = normalize(p.xyz / p.w);
    vec3 eq = vec3(ecl.x, ecl.y * cos(EPS) - ecl.z * sin(EPS), ecl.y * sin(EPS) + ecl.z * cos(EPS));
    vec3 col;
    if (uHasSky == 1) {
        float ra = atan(eq.y, eq.x), dec = asin(clamp(eq.z, -1.0, 1.0));
        vec2 uv = vec2(0.5 - ra / (2.0 * PI), 0.5 + dec / PI);
        col = textureLod(uSky, uv, 0.0).rgb;
    } else {
        vec3 cell = floor(eq * 300.0);
        float h = hash(cell);
        col = vec3(step(0.997, h) * pow(hash(cell + 1.7), 6.0) * 3.0);
    }
    fragColor = vec4(col * uBrightness, 1.0);
}
