#version 330 core
in vec2 vUV;

uniform sampler2D uScene;
uniform float uTime;
uniform vec2 uResolution;
uniform float uExposure;
uniform float uGrain;

out vec4 FragColor;

float hash(vec2 p) {
    p = fract(p * vec2(123.34, 456.21));
    p += dot(p, p + 45.32);
    return fract(p.x * p.y);
}

void main() {
    vec2 uv = vUV;
    vec2 dir = uv - 0.5;
    float r2 = dot(dir, dir);

    // very mild lens fringing toward the corners
    float ab = 0.0016 * r2;
    vec3 col;
    col.r = texture(uScene, uv + dir * ab).r;
    col.g = texture(uScene, uv).g;
    col.b = texture(uScene, uv - dir * ab).b;

    col *= uExposure;

    // filmic tonemap
    col = (col * (2.51 * col + 0.03)) / (col * (2.43 * col + 0.59) + 0.14);

    // dusty, slightly desaturated shadows
    float lum = dot(col, vec3(0.299, 0.587, 0.114));
    col = mix(vec3(lum), col, 0.93);

    // vignette
    float vig = smoothstep(1.15, 0.30, length(dir) * 1.35);
    col *= mix(0.42, 1.0, vig);

    // animated film grain
    float g = hash(uv * uResolution + fract(uTime) * 137.0) - 0.5;
    col += g * uGrain * (1.05 - lum * 0.6);

    // gamma out
    col = pow(max(col, vec3(0.0)), vec3(1.0 / 2.2));

    FragColor = vec4(col, 1.0);
}
