#version 330 core
in vec2 vUV;
in float vDist;

uniform sampler2D uTex;
uniform float uIntensity;
uniform float uHalo;
uniform vec3 uTint;
uniform vec3 uFogColor;
uniform float uFogDensity;

out vec4 FragColor;

void main() {
    vec3 col;
    if (uHalo > 0.5) {
        float r = length(vUV);
        float a = max(0.0, 1.0 - r);
        a = a * a * a * 0.42;
        col = uTint * uIntensity * a;
    } else {
        col = texture(uTex, vUV).rgb * uTint * uIntensity;
    }
    float fog = 1.0 - exp(-uFogDensity * uFogDensity * vDist * vDist);
    col *= 1.0 - clamp(fog, 0.0, 0.85);
    FragColor = vec4(col, 1.0);
}
