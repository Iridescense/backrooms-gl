#version 330 core
layout (location = 0) in vec3 aPos;
layout (location = 1) in vec3 aNrm;
layout (location = 2) in vec2 aUV;
layout (location = 3) in float aAO;
layout (location = 4) in float aMat;

uniform mat4 uViewProj;
uniform vec3 uCamPos;

out vec3 vPos;
out vec3 vNrm;
out vec2 vUV;
out float vAO;
out float vMat;
out float vDist;

void main() {
    vPos = aPos;
    vNrm = aNrm;
    vUV = aUV;
    vAO = aAO;
    vMat = aMat;
    vDist = length(aPos - uCamPos);
    gl_Position = uViewProj * vec4(aPos, 1.0);
}
