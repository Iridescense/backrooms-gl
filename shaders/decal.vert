#version 330 core
layout (location = 0) in vec3 aPos;
layout (location = 2) in vec2 aUV;

uniform mat4 uViewProj;
uniform vec3 uCamPos;

out vec2 vUV;
out vec3 vPos;
out float vDist;

void main() {
    vUV = aUV;
    vPos = aPos;
    vDist = length(aPos - uCamPos);
    gl_Position = uViewProj * vec4(aPos, 1.0);
}
