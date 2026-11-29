#include "hud.h"

#include <glm/gtc/matrix_transform.hpp>

#include <cmath>
#include <cstring>
#include <string>
#include <vector>

namespace {

const char* kCharset = "0123456789ABCDEFKLMOPRSVWXZY.:-/ ";

struct UiVertex {
    float x, y, u, v, r, g, b, a, useTex;
};

}  // namespace

void Hud::init(Shader* uiShader, GLuint glyphTex) {
    shader = uiShader;
    glyphTexture = glyphTex;
    glGenVertexArrays(1, &vao);
    glGenBuffers(1, &vbo);
    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, 65536 * sizeof(UiVertex), nullptr, GL_DYNAMIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(UiVertex), (void*)0);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(UiVertex), (void*)(2 * sizeof(float)));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 4, GL_FLOAT, GL_FALSE, sizeof(UiVertex), (void*)(4 * sizeof(float)));
    glEnableVertexAttribArray(3);
    glVertexAttribPointer(3, 1, GL_FLOAT, GL_FALSE, sizeof(UiVertex), (void*)(8 * sizeof(float)));
    glBindVertexArray(0);
}

void Hud::begin(int fbWidth, int fbHeight) {
    width = fbWidth;
    height = fbHeight;
    shader->use();
    glm::mat4 proj = glm::ortho(0.0f, (float)fbWidth, (float)fbHeight, 0.0f, -1.0f, 1.0f);
    shader->setMat4("uProj", proj);
    shader->setInt("uTex", 0);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, glyphTexture);
    glDisable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glBindVertexArray(vao);
}

void Hud::end() {
    glBindVertexArray(0);
    glDisable(GL_BLEND);
    glEnable(GL_DEPTH_TEST);
}

void Hud::rect(float x, float y, float w, float h, const glm::vec4& color) {
    UiVertex v[6] = {
        {x,     y,     0, 0, color.r, color.g, color.b, color.a, 0},
        {x + w, y,     0, 0, color.r, color.g, color.b, color.a, 0},
        {x + w, y + h, 0, 0, color.r, color.g, color.b, color.a, 0},
        {x,     y,     0, 0, color.r, color.g, color.b, color.a, 0},
        {x + w, y + h, 0, 0, color.r, color.g, color.b, color.a, 0},
        {x,     y + h, 0, 0, color.r, color.g, color.b, color.a, 0},
    };
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferSubData(GL_ARRAY_BUFFER, 0, sizeof(v), v);
    glDrawArrays(GL_TRIANGLES, 0, 6);
}

static void buildTextVerts(float x, float y, float scale, const std::string& s,
                           const glm::vec4& color, std::vector<UiVertex>& verts) {
    float cx = x;
    for (char c : s) {
        int idx = 0;
        const char* p = std::strchr(kCharset, c);
        if (p) idx = (int)(p - kCharset);
        float cellW = 6.0f / 96.0f, cellH = 8.0f / 48.0f;
        int col = idx % 16, row = idx / 16;
        float u0 = col * cellW, v0 = row * cellH;
        float u1 = u0 + 5.0f / 96.0f, v1 = v0 + 7.0f / 48.0f;
        float w = 5.0f * scale, h = 7.0f * scale;
        UiVertex v[6] = {
            {cx,     y,     u0, v0, color.r, color.g, color.b, color.a, 1},
            {cx + w, y,     u1, v0, color.r, color.g, color.b, color.a, 1},
            {cx + w, y + h, u1, v1, color.r, color.g, color.b, color.a, 1},
            {cx,     y,     u0, v0, color.r, color.g, color.b, color.a, 1},
            {cx + w, y + h, u1, v1, color.r, color.g, color.b, color.a, 1},
            {cx,     y + h, u0, v1, color.r, color.g, color.b, color.a, 1},
        };
        for (int i = 0; i < 6; ++i) verts.push_back(v[i]);
        cx += 6.0f * scale;
    }
}

void Hud::text(float x, float y, float scale, const std::string& s, const glm::vec4& color) {
    // soft drop shadow keeps the HUD legible against the bright wallpaper
    std::vector<UiVertex> verts;
    verts.reserve(s.size() * 12);
    buildTextVerts(x + scale, y + scale, scale, s,
                   glm::vec4(0.03f, 0.028f, 0.02f, color.a * 0.85f), verts);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferSubData(GL_ARRAY_BUFFER, 0, verts.size() * sizeof(UiVertex), verts.data());
    glDrawArrays(GL_TRIANGLES, 0, (GLsizei)verts.size());

    verts.clear();
    buildTextVerts(x, y, scale, s, color, verts);
    if (verts.empty()) return;
    glBufferSubData(GL_ARRAY_BUFFER, 0, verts.size() * sizeof(UiVertex), verts.data());
    glDrawArrays(GL_TRIANGLES, 0, (GLsizei)verts.size());
}

void Hud::minimap(const World& w, const glm::vec2& player, float yaw, float time) {
    const float size = 214.0f;
    const float margin = 18.0f;
    float x0 = (float)width - size - margin;
    float y0 = margin;
    float cellPx = size / (float)World::GW;

    rect(x0 - 5, y0 - 5, size + 10, size + 10, glm::vec4(0.02f, 0.018f, 0.012f, 0.72f));
    rect(x0 - 5, y0 - 5, size + 10, 1.5f, glm::vec4(0.55f, 0.48f, 0.30f, 0.55f));
    rect(x0 - 5, y0 + size + 3.5f, size + 10, 1.5f, glm::vec4(0.55f, 0.48f, 0.30f, 0.55f));
    rect(x0 - 5, y0 - 5, 1.5f, size + 10, glm::vec4(0.55f, 0.48f, 0.30f, 0.55f));
    rect(x0 + size + 3.5f, y0 - 5, 1.5f, size + 10, glm::vec4(0.55f, 0.48f, 0.30f, 0.55f));

    for (int z = 0; z < World::GH; ++z) {
        for (int x = 0; x < World::GW; ++x) {
            if (!w.open[x][z]) continue;
            float fy = w.floorHeight(((float)x + 0.5f) * World::CELL, ((float)z + 0.5f) * World::CELL);
            float t = (fy + w.rampDepth) / (w.rampDepth + 0.001f);
            glm::vec3 c = glm::mix(glm::vec3(0.52f, 0.45f, 0.25f), glm::vec3(0.34f, 0.33f, 0.27f), t);
            rect(x0 + x * cellPx, y0 + z * cellPx, cellPx - 1.0f, cellPx - 1.0f, glm::vec4(c, 0.62f));
        }
    }

    // wall lines so the map actually reads as a maze
    for (int x = 0; x <= World::GW; ++x) {
        for (int z = 0; z < World::GH; ++z) {
            if (!w.vWall[x][z]) continue;
            if (!(w.isOpen(x - 1, z) || w.isOpen(x, z))) continue;
            rect(x0 + x * cellPx - 1.0f, y0 + z * cellPx, 2.0f, cellPx, glm::vec4(0.06f, 0.055f, 0.04f, 0.90f));
        }
    }
    for (int z = 0; z <= World::GH; ++z) {
        for (int x = 0; x < World::GW; ++x) {
            if (!w.hWall[x][z]) continue;
            if (!(w.isOpen(x, z - 1) || w.isOpen(x, z))) continue;
            rect(x0 + x * cellPx, y0 + z * cellPx - 1.0f, cellPx, 2.0f, glm::vec4(0.06f, 0.055f, 0.04f, 0.90f));
        }
    }

    for (size_t i = 0; i < w.lights.size(); ++i) {
        const auto& L = w.lights[i];
        float m = w.lightFlicker((int)i, time);
        if (m < 0.35f) continue;
        float px = x0 + (L.pos.x / World::CELL) * cellPx;
        float py = y0 + (L.pos.z / World::CELL) * cellPx;
        rect(px - 1.5f, py - 1.5f, 3.0f, 3.0f, glm::vec4(1.0f, 0.92f, 0.62f, 0.85f));
    }

    // player arrow
    float px = x0 + (player.x / World::CELL) * cellPx;
    float py = y0 + (player.y / World::CELL) * cellPx;
    float rad = glm::radians(yaw);
    glm::vec2 fwd(std::cos(rad), std::sin(rad));
    glm::vec2 side(-fwd.y, fwd.x);
    glm::vec2 a = glm::vec2(px, py) + fwd * 6.0f;
    glm::vec2 b = glm::vec2(px, py) - fwd * 3.5f + side * 3.0f;
    glm::vec2 c = glm::vec2(px, py) - fwd * 3.5f - side * 3.0f;
    UiVertex tri[3] = {
        {a.x, a.y, 0, 0, 1.0f, 0.86f, 0.42f, 1.0f, 0},
        {b.x, b.y, 0, 0, 1.0f, 0.86f, 0.42f, 1.0f, 0},
        {c.x, c.y, 0, 0, 1.0f, 0.86f, 0.42f, 1.0f, 0},
    };
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferSubData(GL_ARRAY_BUFFER, 0, sizeof(tri), tri);
    glDrawArrays(GL_TRIANGLES, 0, 3);

    rect(x0 + 6.0f, y0 + 6.0f, 1.0f, size - 12.0f, glm::vec4(0.75f, 0.66f, 0.42f, 0.10f));
}

void Hud::crosshair() {
    float cx = width * 0.5f, cy = height * 0.5f;
    rect(cx - 1.0f, cy - 1.0f, 2.0f, 2.0f, glm::vec4(0.95f, 0.9f, 0.75f, 0.45f));
}
