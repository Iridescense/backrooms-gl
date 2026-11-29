#version 330 core
in vec2 vUV;
in float vDist;

uniform sampler2D uTex;
uniform vec3 uColor;
uniform float uFade;
uniform vec3 uFogColor;
uniform float uFogDensity;

out vec4 FragColor;

void main() {
    float a = texture(uTex, vUV).r;
    // soften the silhouette so it never reads as a hard cardboard cut-out
    float fog = 1.0 - exp(-uFogDensity * uFogDensity * vDist * vDist);
    float alpha = a * uFade * (1.0 - clamp(fog, 0.0, 0.55));
    vec3 col = mix(uColor, uFogColor, clamp(fog, 0.0, 0.35));
    FragColor = vec4(col, alpha);
}
