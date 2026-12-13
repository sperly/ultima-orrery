#version 450 core
layout(lines) in;
layout(triangle_strip, max_vertices = 4) out;

in float vAlpha[];
flat in int vBody[];
uniform vec2 uViewport;
uniform float uWidth;   // pixels

out float gAlpha;
flat out int gBody;

void main() {
    vec4 a = gl_in[0].gl_Position, b = gl_in[1].gl_Position;
    float aa = vAlpha[0], ab = vAlpha[1];
    const float eps = 1e-5;
    if (a.w < eps && b.w < eps) return;
    // Clip against the camera plane so segments passing behind the eye stay sane.
    if (a.w < eps) { float t = (eps - a.w) / (b.w - a.w); a = mix(a, b, t); aa = mix(aa, ab, t); }
    if (b.w < eps) { float t = (eps - b.w) / (a.w - b.w); b = mix(b, a, t); ab = mix(ab, aa, t); }
    vec2 sa = a.xy / a.w * uViewport * 0.5, sb = b.xy / b.w * uViewport * 0.5;
    vec2 dir = sb - sa;
    float len = length(dir);
    dir = len > 1e-4 ? dir / len : vec2(1, 0);
    vec2 nrm = vec2(-dir.y, dir.x) * uWidth * 0.5;
    vec2 ext = dir * uWidth * 0.25;  // slight overlap to hide joints
    vec2 off[4] = vec2[](-nrm - ext, nrm - ext, -nrm + ext, nrm + ext);
    vec4 base[4] = vec4[](a, a, b, b);
    float al[4] = float[](aa, aa, ab, ab);
    for (int k = 0; k < 4; ++k) {
        vec4 p = base[k];
        p.xy += off[k] / (uViewport * 0.5) * p.w;
        gl_Position = p;
        gAlpha = al[k];
        gBody = vBody[0];
        EmitVertex();
    }
    EndPrimitive();
}
