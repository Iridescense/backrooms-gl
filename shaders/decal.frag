#version 330 core
in vec2 vUV;
in vec3 vPos;
in float vDist;

uniform sampler2D uTex;
uniform int uAlphaOnly;   // 1: single channel mask (footprints), 0: rgb decal (door)
uniform vec3 uTint;
uniform float uOpacity;
uniform vec3 uFogColor;
uniform float uFogDensity;

out vec4 FragColor;

void main() {
    vec3 col;
    float alpha;
    if (uAlphaOnly == 1) {
        alpha = texture(uTex, vUV).r * uOpacity;
        col = uTint;
    } else {
        vec4 t = texture(uTex, vUV);
        col = t.rgb * uTint;
        alpha = t.a * uOpacity;
    }
    float fog = 1.0 - exp(-uFogDensity * uFogDensity * vDist * vDist);
    col = mix(col, uFogColor, clamp(fog, 0.0, 0.7));
    FragColor = vec4(col, alpha);
}
