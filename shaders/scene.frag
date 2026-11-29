#version 330 core
in vec3 vPos;
in vec3 vNrm;
in vec2 vUV;
in float vAO;
in float vMat;
in float vDist;

uniform sampler2D uTexWall;
uniform sampler2D uTexFloor;
uniform sampler2D uTexCeil;
uniform sampler2D uTexWood;

uniform vec3 uCamPos;
uniform vec3 uFogColor;
uniform float uFogDensity;
uniform float uAmbient;

uniform int uLightCount;
uniform vec3 uLightPos[8];
uniform vec3 uLightColor[8];
uniform float uLightIntensity[8];
uniform float uLightRadius[8];

out vec4 FragColor;

float hash21(vec2 p) {
    p = fract(p * vec2(123.34, 456.21));
    p += dot(p, p + 45.32);
    return fract(p.x * p.y);
}

float vnoise(vec2 p) {
    vec2 i = floor(p);
    vec2 f = fract(p);
    vec2 u = f * f * (3.0 - 2.0 * f);
    float a = hash21(i);
    float b = hash21(i + vec2(1.0, 0.0));
    float c = hash21(i + vec2(0.0, 1.0));
    float d = hash21(i + vec2(1.0, 1.0));
    return mix(mix(a, b, u.x), mix(c, d, u.x), u.y);
}

float fbm2(vec2 p) {
    float sum = 0.0;
    float amp = 0.5;
    for (int i = 0; i < 3; ++i) {
        sum += amp * vnoise(p);
        p *= 2.03;
        amp *= 0.5;
    }
    return sum;
}

void main() {
    vec3 N = normalize(vNrm);
    vec3 albedo;
    if (vMat < 0.5)      albedo = texture(uTexWall, vUV).rgb;
    else if (vMat < 1.5) albedo = texture(uTexFloor, vUV).rgb;
    else if (vMat < 2.5) albedo = texture(uTexCeil, vUV).rgb;
    else                 albedo = texture(uTexWood, vUV).rgb * 1.6;

    // world-space discolouration so the tiled textures do not read as repeats
    if (vMat < 0.5) {
        float damp = fbm2(vPos.xz * 0.13 + vec2(vPos.y * 0.55, -vPos.y * 0.30));
        albedo *= 0.78 + 0.38 * damp;
        float low = smoothstep(0.0, 0.34, vUV.y);
        albedo *= mix(0.70, 1.0, low);
    } else if (vMat < 1.5) {
        float blotch = fbm2(vPos.xz * 0.28);
        albedo *= 0.86 + 0.26 * blotch;
    } else if (vMat < 2.5) {
        float blotch2 = fbm2(vPos.xz * 0.20 + 7.0);
        albedo *= 0.86 + 0.22 * blotch2;
    }

    float ao = clamp(vAO, 0.0, 1.0);
    // fluorescent fixtures sit right under the ceiling, so fake the bounce they cast upwards
    float ambScale = 1.0;
    if (vMat > 1.5 && vMat < 2.5) ambScale = 2.3;
    else if (vMat < 1.5) ambScale = 1.12;
    vec3 col = albedo * uAmbient * ao * ambScale;

    vec3 V = normalize(uCamPos - vPos);

    for (int i = 0; i < 8; ++i) {
        if (i >= uLightCount) break;
        vec3 Lv = uLightPos[i] - vPos;
        float d = length(Lv);
        if (d < 0.001) d = 0.001;
        vec3 L = Lv / d;

        float ndl = max(dot(N, L), 0.0);
        float atten = 1.0 / (1.0 + 0.10 * d + 0.055 * d * d);
        float win = clamp(1.0 - d / uLightRadius[i], 0.0, 1.0);
        atten *= win * win;

        float spec = 0.0;
        if (ndl > 0.0) {
            vec3 H = normalize(L + V);
            spec = pow(max(dot(N, H), 0.0), 28.0) * 0.10;
        }

        vec3 contrib = uLightColor[i] * uLightIntensity[i] * (ndl + spec) * atten;
        col += albedo * contrib * mix(1.0, ao, 0.55);
    }

    float fog = 1.0 - exp(-uFogDensity * uFogDensity * vDist * vDist);
    fog = clamp(fog, 0.0, 0.95);
    col = mix(col, uFogColor, fog);

    FragColor = vec4(col, 1.0);
}
