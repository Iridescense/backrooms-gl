#version 330 core
layout (location = 0) in vec3 aPos;
layout (location = 2) in vec2 aUV;

uniform mat4 uViewProj;
uniform vec3 uCamPos;
uniform vec3 uCenter;
uniform vec3 uRight;
uniform vec3 uUp;
uniform vec2 uSize;

out vec2 vUV;
out float vDist;

void main() {
    // aPos is a unit quad: x in [-0.5, 0.5], y in [0, 1]
    vec3 p = uCenter + uRight * (aPos.x * uSize.x) + uUp * (aPos.y * uSize.y);
    vUV = aUV;
    vDist = length(p - uCamPos);
    gl_Position = uViewProj * vec4(p, 1.0);
}
