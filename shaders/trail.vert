#version 450 core
layout(location = 0) in vec3 aPos;      // display-space position
layout(location = 1) in float aTime;    // days relative to the trail epoch
layout(location = 2) in float aInvDur;  // 1 / trail duration (days)
layout(location = 3) in float aBody;    // body index for color lookup

uniform mat4 uViewProj;
uniform vec3 uOrigin;   // camera eye in display space
uniform float uNow;     // current time relative to the trail epoch

out float vAlpha;
flat out int vBody;

void main() {
    float age = clamp((uNow - aTime) * aInvDur, 0.0, 1.0);
    vAlpha = pow(1.0 - age, 1.6);
    vBody = int(aBody + 0.5);
    gl_Position = uViewProj * vec4(aPos - uOrigin, 1.0);
}
