#version 330 core
in vec2 vUV;
in vec4 vColor;
in float vUseTex;

uniform sampler2D uTex;

out vec4 FragColor;

void main() {
    float mask = mix(1.0, texture(uTex, vUV).r, vUseTex);
    FragColor = vec4(vColor.rgb, vColor.a * mask);
}
