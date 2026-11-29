#include "textures.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

namespace {

uint32_t hashU(uint32_t x) {
    x ^= x >> 16;
    x *= 0x7feb352du;
    x ^= x >> 15;
    x *= 0x846ca68bu;
    x ^= x >> 16;
    return x;
}

float hash01(int x, int y, uint32_t seed) {
    uint32_t h = hashU((uint32_t)x * 374761393u + (uint32_t)y * 668265263u + seed * 2654435761u);
    return (float)(h & 0xFFFFFFu) / 16777215.0f;
}

float smoothstepf(float a, float b, float x) {
    float t = (x - a) / (b - a);
    t = t < 0.0f ? 0.0f : (t > 1.0f ? 1.0f : t);
    return t * t * (3.0f - 2.0f * t);
}

float valueNoise(float x, float y, uint32_t seed) {
    int ix = (int)std::floor(x), iy = (int)std::floor(y);
    float fx = x - (float)ix, fy = y - (float)iy;
    float ux = fx * fx * (3.0f - 2.0f * fx);
    float uy = fy * fy * (3.0f - 2.0f * fy);
    float a = hash01(ix, iy, seed);
    float b = hash01(ix + 1, iy, seed);
    float c = hash01(ix, iy + 1, seed);
    float d = hash01(ix + 1, iy + 1, seed);
    return (a * (1.0f - ux) + b * ux) * (1.0f - uy) + (c * (1.0f - ux) + d * ux) * uy;
}

float fbm(float x, float y, int octaves, uint32_t seed) {
    float sum = 0.0f, amp = 0.5f, freq = 1.0f, norm = 0.0f;
    for (int i = 0; i < octaves; ++i) {
        sum += valueNoise(x * freq, y * freq, seed + (uint32_t)i * 131u) * amp;
        norm += amp;
        amp *= 0.5f;
        freq *= 2.03f;
    }
    return sum / norm;
}

GLuint uploadTexture(int w, int h, const unsigned char* data, GLenum internalFormat, GLenum format, bool repeat,
                     bool mipmap) {
    GLuint tex = 0;
    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, internalFormat, w, h, 0, format, GL_UNSIGNED_BYTE, data);
    if (mipmap) glGenerateMipmap(GL_TEXTURE_2D);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, repeat ? GL_REPEAT : GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, repeat ? GL_REPEAT : GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, mipmap ? GL_LINEAR_MIPMAP_LINEAR : GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glBindTexture(GL_TEXTURE_2D, 0);
    return tex;
}

std::vector<unsigned char> makeWallpaper() {
    const int S = 512;
    std::vector<unsigned char> img(S * S * 3);
    for (int y = 0; y < S; ++y) {
        for (int x = 0; x < S; ++x) {
            float n1 = fbm((float)x * 0.0065f, (float)y * 0.0065f, 4, 11u);
            float n2 = fbm((float)x * 0.035f, (float)y * 0.035f, 3, 37u);
            float fiber = hash01(x, y, 91u);

            float r = 0.70f, g = 0.605f, b = 0.345f;

            // faint vertical paper striation
            float stripe = std::sin((float)x * 0.075f) * 0.012f + std::sin((float)x * 0.021f) * 0.010f;
            r += stripe;
            g += stripe * 0.92f;
            b += stripe * 0.55f;

            // paper grain
            float grain = (n2 - 0.5f) * 0.06f + (fiber - 0.5f) * 0.035f;
            r += grain;
            g += grain;
            b += grain * 0.8f;

            // large damp stains
            float stain = smoothstepf(0.52f, 0.80f, n1);
            stain = stain * 0.52f;
            r = r * (1.0f - stain) + 0.47f * stain;
            g = g * (1.0f - stain) + 0.39f * stain;
            b = b * (1.0f - stain) + 0.24f * stain;

            // mould creeping up from the carpet
            float lowNoise = fbm((float)x * 0.03f, (float)y * 0.012f + 100.0f, 3, 5u);
            float mould = smoothstepf(0.45f, 0.72f, lowNoise) * smoothstepf(70.0f, 0.0f, (float)y);
            mould *= 0.8f;
            r = r * (1.0f - mould) + 0.19f * mould;
            g = g * (1.0f - mould) + 0.18f * mould;
            b = b * (1.0f - mould) + 0.13f * mould;

            // wallpaper seams every 128 px
            int sx = x % 128;
            if (sx < 2) {
                float k = sx == 0 ? 0.86f : 0.93f;
                r *= k; g *= k; b *= k;
            } else if (sx == 2) {
                r *= 1.02f; g *= 1.02f; b *= 1.02f;
            }

            // skirting board (first rows of the texture = bottom of the wall)
            if (y < 11) {
                float m = 0.24f + 0.05f * fbm((float)x * 0.08f, (float)y * 0.1f, 2, 3u);
                r = m * 1.05f; g = m * 0.92f; b = m * 0.80f;
            } else if (y < 13) {
                r *= 0.72f; g *= 0.72f; b *= 0.72f;
            }

            // slight darkening right under the ceiling
            if (y > 500) {
                float k = 1.0f - (float)(y - 500) / 12.0f * 0.22f;
                r *= k; g *= k; b *= k;
            }

            img[(y * S + x) * 3 + 0] = (unsigned char)(std::min(1.0f, std::max(0.0f, r)) * 255.0f);
            img[(y * S + x) * 3 + 1] = (unsigned char)(std::min(1.0f, std::max(0.0f, g)) * 255.0f);
            img[(y * S + x) * 3 + 2] = (unsigned char)(std::min(1.0f, std::max(0.0f, b)) * 255.0f);
        }
    }
    return img;
}

std::vector<unsigned char> makeCarpet() {
    const int S = 512;
    std::vector<unsigned char> img(S * S * 3);
    for (int y = 0; y < S; ++y) {
        for (int x = 0; x < S; ++x) {
            float n1 = fbm((float)x * 0.008f, (float)y * 0.010f, 4, 21u);
            float n2 = fbm((float)x * 0.06f, (float)y * 0.05f, 3, 47u);
            float f = hash01(x, y, 7u);

            float r = 0.46f, g = 0.395f, b = 0.255f;
            float mottle = (n2 - 0.5f) * 0.12f + (f - 0.5f) * 0.05f;
            r += mottle;
            g += mottle * 0.95f;
            b += mottle * 0.7f;

            // damp patches
            float damp = smoothstepf(0.55f, 0.82f, n1);
            r = r * (1.0f - damp * 0.65f) + 0.26f * damp * 0.65f;
            g = g * (1.0f - damp * 0.65f) + 0.23f * damp * 0.65f;
            b = b * (1.0f - damp * 0.65f) + 0.15f * damp * 0.65f;

            // carpet fibres
            float fiber = std::sin((float)y * 0.9f + fbm((float)x * 0.2f, (float)y * 0.2f, 2, 9u) * 6.0f);
            r += fiber * 0.012f;
            g += fiber * 0.012f;
            b += fiber * 0.009f;

            // dark stain rings
            float ring = smoothstepf(0.62f, 0.86f, fbm((float)x * 0.02f + 30.0f, (float)y * 0.02f, 3, 63u));
            r *= 1.0f - ring * 0.35f;
            g *= 1.0f - ring * 0.36f;
            b *= 1.0f - ring * 0.30f;

            img[(y * S + x) * 3 + 0] = (unsigned char)(std::min(1.0f, std::max(0.0f, r)) * 255.0f);
            img[(y * S + x) * 3 + 1] = (unsigned char)(std::min(1.0f, std::max(0.0f, g)) * 255.0f);
            img[(y * S + x) * 3 + 2] = (unsigned char)(std::min(1.0f, std::max(0.0f, b)) * 255.0f);
        }
    }
    return img;
}

std::vector<unsigned char> makeCeiling() {
    const int S = 512;
    std::vector<unsigned char> img(S * S * 3);
    for (int y = 0; y < S; ++y) {
        for (int x = 0; x < S; ++x) {
            float n1 = fbm((float)x * 0.007f, (float)y * 0.007f, 4, 71u);
            float n2 = fbm((float)x * 0.05f, (float)y * 0.05f, 2, 5u);
            float f = hash01(x, y, 13u);

            float r = 0.665f, g = 0.635f, b = 0.535f;
            float mottle = (n2 - 0.5f) * 0.05f + (f - 0.5f) * 0.02f;
            r += mottle; g += mottle; b += mottle * 0.9f;

            // acoustic tile grid (two tiles per texture)
            int gx = x % 256, gy = y % 256;
            if (gx < 3 || gy < 3) { r *= 0.72f; g *= 0.72f; b *= 0.72f; }
            else if (gx < 7 || gy < 7) { r *= 0.94f; g *= 0.94f; b *= 0.94f; }

            // water stains
            float stain = smoothstepf(0.58f, 0.85f, n1);
            r = r * (1.0f - stain * 0.55f) + 0.43f * stain * 0.55f;
            g = g * (1.0f - stain * 0.55f) + 0.38f * stain * 0.55f;
            b = b * (1.0f - stain * 0.55f) + 0.27f * stain * 0.55f;

            img[(y * S + x) * 3 + 0] = (unsigned char)(std::min(1.0f, std::max(0.0f, r)) * 255.0f);
            img[(y * S + x) * 3 + 1] = (unsigned char)(std::min(1.0f, std::max(0.0f, g)) * 255.0f);
            img[(y * S + x) * 3 + 2] = (unsigned char)(std::min(1.0f, std::max(0.0f, b)) * 255.0f);
        }
    }
    return img;
}

std::vector<unsigned char> makeWood() {
    const int S = 128;
    std::vector<unsigned char> img(S * S * 3);
    for (int y = 0; y < S; ++y) {
        for (int x = 0; x < S; ++x) {
            float n = fbm((float)x * 0.02f, (float)y * 0.08f, 3, 3u);
            float grain = std::sin((float)x * 0.25f + n * 9.0f) * 0.5f + 0.5f;
            float k = 0.20f + grain * 0.10f + (hash01(x, y, 17u) - 0.5f) * 0.02f;
            img[(y * S + x) * 3 + 0] = (unsigned char)(k * 1.25f * 255.0f);
            img[(y * S + x) * 3 + 1] = (unsigned char)(k * 0.95f * 255.0f);
            img[(y * S + x) * 3 + 2] = (unsigned char)(k * 0.72f * 255.0f);
        }
    }
    return img;
}

std::vector<unsigned char> makePanel() {
    const int W = 128, H = 64;
    std::vector<unsigned char> img(W * H * 3);
    for (int y = 0; y < H; ++y) {
        for (int x = 0; x < W; ++x) {
            float u = ((float)x + 0.5f) / W * 2.0f - 1.0f;
            float v = ((float)y + 0.5f) / H * 2.0f - 1.0f;
            float edge = std::min(1.0f - std::fabs(u), 1.0f - std::fabs(v));
            float soft = smoothstepf(0.0f, 0.16f, edge);
            float core = 1.0f - 0.25f * std::fabs(v);
            float tube = 0.92f + 0.08f * std::sin(u * 22.0f);
            float k = soft * core * tube;
            float r = 1.0f * k, g = 0.965f * k, b = 0.84f * k;
            if (edge < 0.03f) { r *= 0.55f; g *= 0.55f; b *= 0.5f; }
            img[(y * W + x) * 3 + 0] = (unsigned char)(std::min(1.0f, r) * 255.0f);
            img[(y * W + x) * 3 + 1] = (unsigned char)(std::min(1.0f, g) * 255.0f);
            img[(y * W + x) * 3 + 2] = (unsigned char)(std::min(1.0f, b) * 255.0f);
        }
    }
    return img;
}

std::vector<unsigned char> makeFootprintAlpha() {
    const int S = 128;
    std::vector<unsigned char> img(S * S, 0);
    auto ellipse = [&](float cx, float cy, float rx, float ry, float soft) {
        for (int y = 0; y < S; ++y) {
            for (int x = 0; x < S; ++x) {
                float dx = ((float)x - cx) / rx;
                float dy = ((float)y - cy) / ry;
                float d = std::sqrt(dx * dx + dy * dy);
                float a = 1.0f - smoothstepf(1.0f - soft, 1.0f, d);
                int v = (int)(a * 255.0f);
                if (v > img[y * S + x]) img[y * S + x] = (unsigned char)v;
            }
        }
    };
    // heel (near v = 0, i.e. top of the image data)
    ellipse(64.0f, 26.0f, 20.0f, 17.0f, 0.25f);
    // arch / sole
    ellipse(64.0f, 66.0f, 24.0f, 30.0f, 0.25f);
    // toes
    ellipse(46.0f, 104.0f, 9.0f, 9.0f, 0.3f);
    ellipse(58.0f, 110.0f, 8.0f, 8.0f, 0.3f);
    ellipse(69.0f, 112.0f, 8.0f, 8.0f, 0.3f);
    ellipse(80.0f, 109.0f, 7.0f, 7.0f, 0.3f);
    ellipse(90.0f, 103.0f, 6.0f, 6.0f, 0.3f);
    return img;
}

std::vector<unsigned char> makeDoor() {
    const int W = 128, H = 256;
    std::vector<unsigned char> img(W * H * 3);
    for (int y = 0; y < H; ++y) {
        for (int x = 0; x < W; ++x) {
            float border = std::min(std::min((float)x, (float)(W - 1 - x)), std::min((float)y, (float)(H - 1 - y)));
            if (border < 7.0f) {
                float k = 0.55f + 0.10f * hash01(x, y, 5u);
                img[(y * W + x) * 3 + 0] = (unsigned char)(k * 0.80f * 255.0f);
                img[(y * W + x) * 3 + 1] = (unsigned char)(k * 0.72f * 255.0f);
                img[(y * W + x) * 3 + 2] = (unsigned char)(k * 0.48f * 255.0f);
            } else {
                float d = (border - 7.0f) / 30.0f;
                float k = 0.055f * (1.0f - smoothstepf(0.0f, 1.0f, d)) + 0.012f;
                img[(y * W + x) * 3 + 0] = (unsigned char)(k * 255.0f);
                img[(y * W + x) * 3 + 1] = (unsigned char)(k * 0.95f * 255.0f);
                img[(y * W + x) * 3 + 2] = (unsigned char)(k * 0.80f * 255.0f);
            }
        }
    }
    return img;
}

std::vector<unsigned char> makeFigureAlpha() {
    const int W = 128, H = 256;
    std::vector<unsigned char> img(W * H, 0);

    auto softEllipse = [&](float cx, float cy, float rx, float ry, float soft) {
        for (int y = 0; y < H; ++y)
            for (int x = 0; x < W; ++x) {
                float dx = ((float)x - cx) / rx;
                float dy = ((float)y - cy) / ry;
                float d = std::sqrt(dx * dx + dy * dy);
                int v = (int)((1.0f - smoothstepf(1.0f - soft, 1.0f, d)) * 255.0f);
                if (v > img[y * W + x]) img[y * W + x] = (unsigned char)v;
            }
    };

    auto softRect = [&](float x0, float y0, float x1, float y1, float soft) {
        for (int y = 0; y < H; ++y)
            for (int x = 0; x < W; ++x) {
                float px = (float)x + 0.5f, py = (float)y + 0.5f;
                float dx = std::max(x0 - px, px - x1);
                float dy = std::max(y0 - py, py - y1);
                float d = std::max(dx, dy);
                int v = (int)((1.0f - smoothstepf(-soft, 0.0f, d)) * 255.0f);
                if (v > img[y * W + x]) img[y * W + x] = (unsigned char)v;
            }
    };

    softEllipse(64.0f, 34.0f, 19.0f, 24.0f, 0.35f);      // head
    softRect(53.0f, 55.0f, 75.0f, 72.0f, 4.0f);          // neck
    softRect(37.0f, 66.0f, 91.0f, 150.0f, 6.0f);         // torso
    softRect(26.0f, 78.0f, 38.0f, 156.0f, 5.0f);         // left arm
    softRect(90.0f, 76.0f, 102.0f, 150.0f, 5.0f);        // right arm
    softRect(46.0f, 146.0f, 61.0f, 246.0f, 4.0f);        // left leg
    softRect(67.0f, 146.0f, 82.0f, 246.0f, 4.0f);        // right leg

    return img;
}

// 5x7 bitmap font, only the characters the HUD uses.
struct GlyphDef {
    char c;
    const char* rows[7];
};

const GlyphDef kGlyphs[] = {
    {'0', {"01110", "10001", "10011", "10101", "11001", "10001", "01110"}},
    {'1', {"00100", "01100", "00100", "00100", "00100", "00100", "01110"}},
    {'2', {"01110", "10001", "00001", "00110", "01000", "10000", "11111"}},
    {'3', {"11111", "00010", "00100", "00010", "00001", "10001", "01110"}},
    {'4', {"00010", "00110", "01010", "10010", "11111", "00010", "00010"}},
    {'5', {"11111", "10000", "11110", "00001", "00001", "10001", "01110"}},
    {'6', {"00110", "01000", "10000", "11110", "10001", "10001", "01110"}},
    {'7', {"11111", "00001", "00010", "00100", "01000", "01000", "01000"}},
    {'8', {"01110", "10001", "10001", "01110", "10001", "10001", "01110"}},
    {'9', {"01110", "10001", "10001", "01111", "00001", "00010", "01100"}},
    {'A', {"01110", "10001", "10001", "11111", "10001", "10001", "10001"}},
    {'B', {"11110", "10001", "10001", "11110", "10001", "10001", "11110"}},
    {'C', {"01110", "10001", "10000", "10000", "10000", "10001", "01110"}},
    {'D', {"11100", "10010", "10001", "10001", "10001", "10010", "11100"}},
    {'E', {"11111", "10000", "10000", "11110", "10000", "10000", "11111"}},
    {'F', {"11111", "10000", "10000", "11110", "10000", "10000", "10000"}},
    {'K', {"10001", "10010", "10100", "11000", "10100", "10010", "10001"}},
    {'L', {"10000", "10000", "10000", "10000", "10000", "10000", "11111"}},
    {'M', {"10001", "11011", "10101", "10101", "10001", "10001", "10001"}},
    {'O', {"01110", "10001", "10001", "10001", "10001", "10001", "01110"}},
    {'P', {"11110", "10001", "10001", "11110", "10000", "10000", "10000"}},
    {'R', {"11110", "10001", "10001", "11110", "10100", "10010", "10001"}},
    {'S', {"01111", "10000", "10000", "01110", "00001", "00001", "11110"}},
    {'V', {"10001", "10001", "10001", "10001", "10001", "01010", "00100"}},
    {'X', {"10001", "10001", "01010", "00100", "01010", "10001", "10001"}},
    {'Y', {"10001", "10001", "01010", "00100", "00100", "00100", "00100"}},
    {'Z', {"11111", "00001", "00010", "00100", "01000", "10000", "11111"}},
    {'.', {"00000", "00000", "00000", "00000", "00000", "00000", "00100"}},
    {':', {"00000", "00100", "00000", "00000", "00100", "00000", "00000"}},
    {'-', {"00000", "00000", "00000", "11111", "00000", "00000", "00000"}},
    {'/', {"00001", "00010", "00010", "00100", "01000", "01000", "10000"}},
    {' ', {"00000", "00000", "00000", "00000", "00000", "00000", "00000"}},
};

const GlyphDef* findGlyph(char c) {
    for (const auto& g : kGlyphs)
        if (g.c == c) return &g;
    return &kGlyphs[sizeof(kGlyphs) / sizeof(kGlyphs[0]) - 1];
}

std::vector<unsigned char> makeGlyphAtlas() {
    const int CW = 6, CH = 8, COLS = 16, ROWS = 6;
    const int W = CW * COLS, H = CH * ROWS;
    std::vector<unsigned char> img(W * H, 0);
    const char* charset = "0123456789ABCDEFKLMOPRSVWXZY.:-/ ";

    for (int idx = 0; idx < COLS * ROWS; ++idx) {
        char c = (idx < (int)std::strlen(charset)) ? charset[idx] : ' ';
        const GlyphDef* g = findGlyph(c);
        int cellX = (idx % COLS) * CW;
        int cellY = (idx / COLS) * CH;
        for (int ry = 0; ry < 7; ++ry)
            for (int rx = 0; rx < 5; ++rx) {
                int bit = g->rows[ry][rx] == '1' ? 1 : 0;
                img[(cellY + ry) * W + (cellX + rx)] = bit ? 255 : 0;
            }
    }
    return img;
}

}  // namespace

void Textures::create() {
    {
        auto d = makeWallpaper();
        wallpaper = uploadTexture(512, 512, d.data(), GL_SRGB8, GL_RGB, true, true);
    }
    {
        auto d = makeCarpet();
        carpet = uploadTexture(512, 512, d.data(), GL_SRGB8, GL_RGB, true, true);
    }
    {
        auto d = makeCeiling();
        ceiling = uploadTexture(512, 512, d.data(), GL_SRGB8, GL_RGB, true, true);
    }
    {
        auto d = makeWood();
        wood = uploadTexture(128, 128, d.data(), GL_SRGB8, GL_RGB, true, true);
    }
    {
        auto d = makePanel();
        panel = uploadTexture(128, 64, d.data(), GL_RGB8, GL_RGB, false, true);
    }
    {
        auto d = makeFootprintAlpha();
        footprint = uploadTexture(128, 128, d.data(), GL_R8, GL_RED, false, true);
    }
    {
        auto d = makeDoor();
        door = uploadTexture(128, 256, d.data(), GL_RGB8, GL_RGB, false, true);
    }
    {
        auto d = makeFigureAlpha();
        figure = uploadTexture(128, 256, d.data(), GL_R8, GL_RED, false, true);
    }
    {
        auto d = makeGlyphAtlas();
        glyph = uploadTexture(96, 48, d.data(), GL_R8, GL_RED, false, false);
    }
}

void Textures::destroy() {
    GLuint arr[] = {wallpaper, carpet, ceiling, wood, panel, footprint, door, figure, glyph};
    glDeleteTextures(9, arr);
    wallpaper = carpet = ceiling = wood = panel = footprint = door = figure = glyph = 0;
}
