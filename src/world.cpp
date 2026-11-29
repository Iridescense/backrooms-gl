#include "world.h"

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <queue>
#include <random>
#include <vector>

namespace {

float clampf(float v, float a, float b) { return v < a ? a : (v > b ? b : v); }
float smooth01(float t) { t = clampf(t, 0.0f, 1.0f); return t * t * (3.0f - 2.0f * t); }

}  // namespace

bool World::isOpen(int cx, int cz) const {
    if (cx < 0 || cx >= GW || cz < 0 || cz >= GH) return false;
    return open[cx][cz];
}

int World::openDegree(int cx, int cz) const {
    int d = 0;
    if (isOpen(cx - 1, cz)) d++;
    if (isOpen(cx + 1, cz)) d++;
    if (isOpen(cx, cz - 1)) d++;
    if (isOpen(cx, cz + 1)) d++;
    return d;
}

bool World::canPass(int cx, int cz, int nx, int nz) const {
    if (!isOpen(cx, cz) || !isOpen(nx, nz)) return false;
    if (nx == cx + 1 && nz == cz) return !vWall[cx + 1][cz];
    if (nx == cx - 1 && nz == cz) return !vWall[cx][cz];
    if (nx == cx && nz == cz + 1) return !hWall[cx][cz + 1];
    if (nx == cx && nz == cz - 1) return !hWall[cx][cz];
    return false;
}

int World::passableDegree(int cx, int cz) const {
    int d = 0;
    if (canPass(cx, cz, cx - 1, cz)) d++;
    if (canPass(cx, cz, cx + 1, cz)) d++;
    if (canPass(cx, cz, cx, cz - 1)) d++;
    if (canPass(cx, cz, cx, cz + 1)) d++;
    return d;
}

glm::vec2 World::cellCenter(int cx, int cz) const {
    return glm::vec2(((float)cx + 0.5f) * CELL, ((float)cz + 0.5f) * CELL);
}

float World::floorHeight(float x, float z) const {
    float u = clampf(x / CELL, 0.0f, (float)(GW - 1) - 1e-4f);
    float v = clampf(z / CELL, 0.0f, (float)(GH - 1) - 1e-4f);
    int cx = (int)u, cz = (int)v;
    float fx = u - (float)cx, fz = v - (float)cz;
    float h00 = nodeH[cx][cz];
    float h10 = nodeH[cx + 1][cz];
    float h01 = nodeH[cx][cz + 1];
    float h11 = nodeH[cx + 1][cz + 1];
    float a = h00 * (1.0f - fx) + h10 * fx;
    float b = h01 * (1.0f - fx) + h11 * fx;
    return a * (1.0f - fz) + b * fz;
}

float World::lightFlicker(int index, float t) const {
    const PointLight& L = lights[index];
    float ph = L.phase;
    if (L.flicker == 0) {
        return 0.96f + 0.04f * std::sin(t * 7.0f + ph);
    }
    if (L.flicker == 1) {
        float base = 0.82f + 0.18f * std::sin(t * 1.7f + ph) * std::sin(t * 0.53f + ph * 2.0f);
        float cyc = std::fmod(t + ph * 3.0f, 6.0f);
        if (cyc < 0.30f) base *= 0.42f;
        return clampf(base, 0.20f, 1.0f);
    }
    float cyc = std::fmod(t + ph * 2.0f, 2.2f);
    if (cyc < 0.10f) return 0.14f;
    if (cyc < 0.28f) return 0.78f + 0.12f * std::sin(t * 44.0f);
    if (cyc < 1.60f) return 0.94f;
    return 0.55f;
}

void World::generate(unsigned s) {
    seed = s ? s : 1u;
    std::mt19937 rng(seed);
    auto rnd = [&](float a, float b) { return a + (b - a) * (float)(rng() % 100000u) / 99999.0f; };
    auto ri = [&](int a, int b) { return a + (int)(rng() % (unsigned)(b - a + 1)); };
    auto rnd01 = [&]() { return (float)(rng() % 100000u) / 100000.0f; };

    for (int x = 0; x < GW; ++x)
        for (int z = 0; z < GH; ++z) open[x][z] = false;
    for (int x = 0; x <= GW; ++x)
        for (int z = 0; z < GH; ++z) vWall[x][z] = true;
    for (int x = 0; x < GW; ++x)
        for (int z = 0; z <= GH; ++z) hWall[x][z] = true;

    // ---------------- randomised DFS maze ----------------
    bool vis[GW][GH] = {};
    std::vector<std::pair<int, int>> stack;
    vis[1][1] = true;
    open[1][1] = true;
    stack.push_back({1, 1});
    while (!stack.empty()) {
        int cx = stack.back().first, cz = stack.back().second;
        int nb[4][2];
        int ncount = 0;
        if (cx > 0 && !vis[cx - 1][cz]) { nb[ncount][0] = cx - 1; nb[ncount][1] = cz; ncount++; }
        if (cx < GW - 1 && !vis[cx + 1][cz]) { nb[ncount][0] = cx + 1; nb[ncount][1] = cz; ncount++; }
        if (cz > 0 && !vis[cx][cz - 1]) { nb[ncount][0] = cx; nb[ncount][1] = cz - 1; ncount++; }
        if (cz < GH - 1 && !vis[cx][cz + 1]) { nb[ncount][0] = cx; nb[ncount][1] = cz + 1; ncount++; }
        if (ncount == 0) {
            stack.pop_back();
            continue;
        }
        int pick = ri(0, ncount - 1);
        int nx = nb[pick][0], nz = nb[pick][1];
        if (nx < cx) vWall[cx][cz] = false;
        else if (nx > cx) vWall[nx][cz] = false;
        else if (nz < cz) hWall[cx][cz] = false;
        else hWall[cx][nz] = false;
        vis[nx][nz] = true;
        open[nx][nz] = true;
        stack.push_back({nx, nz});
    }

    // ---------------- extra loops: multiple paths / branches ----------------
    for (int x = 1; x < GW; ++x)
        for (int z = 0; z < GH; ++z)
            if (open[x - 1][z] && open[x][z] && vWall[x][z] && rnd01() < 0.13f) vWall[x][z] = false;
    for (int x = 0; x < GW; ++x)
        for (int z = 1; z < GH; ++z)
            if (open[x][z - 1] && open[x][z] && hWall[x][z] && rnd01() < 0.13f) hWall[x][z] = false;

    // ---------------- a few larger rooms (open halls inside the maze) ----------------
    struct Room { int x, z, w, h; };
    std::vector<Room> rooms;
    for (int attempt = 0; attempt < 40 && rooms.size() < 3; ++attempt) {
        int w = (rng() % 2) ? 3 : 2;
        int h = 2;
        int x = ri(2, GW - w - 2);
        int z = ri(2, GH - h - 2);

        bool overlaps = false;
        for (const auto& r : rooms)
            if (x < r.x + r.w + 1 && x + w + 1 > r.x && z < r.z + r.h + 1 && z + h + 1 > r.z) overlaps = true;
        if (overlaps) continue;

        for (int i = 0; i < w; ++i)
            for (int j = 0; j < h; ++j) open[x + i][z + j] = true;
        for (int i = 1; i < w; ++i)
            for (int j = 0; j < h; ++j) vWall[x + i][z + j] = false;
        for (int j = 1; j < h; ++j)
            for (int i = 0; i < w; ++i) hWall[x + i][z + j] = false;

        // one doorway into the surrounding maze
        int side = ri(0, 3);
        int m = h / 2;
        if (side == 0) vWall[x][z + m] = false;
        else if (side == 1) vWall[x + w][z + m] = false;
        else if (side == 2) hWall[x + w / 2][z] = false;
        else hWall[x + w / 2][z + h] = false;

        rooms.push_back({x, z, w, h});
    }

    // ---------------- height field: a valley (down ramp, low flat, up ramp) ----------------
    rampDir = (rng() % 2) ? 1.0f : -1.0f;
    rampZ0 = rnd(10.0f, 16.0f);
    rampZ1 = rampZ0 + rnd(13.0f, 16.0f);
    rampZ2 = rampZ1 + rnd(7.0f, 9.0f);
    rampZ3 = rampZ2 + rnd(13.0f, 16.0f);
    rampDepth = rnd(1.3f, 1.9f);

    for (int gx = 0; gx <= GW; ++gx) {
        for (int gz = 0; gz <= GH; ++gz) {
            float worldZ = (float)gz * CELL;
            float zz = (rampDir > 0) ? worldZ : ((float)GH * CELL - worldZ);
            float down = smooth01((zz - rampZ0) / (rampZ1 - rampZ0));
            float up = smooth01((zz - rampZ2) / (rampZ3 - rampZ2));
            nodeH[gx][gz] = -rampDepth * (down - up);
        }
    }

    // ---------------- spawn at a junction near the centre ----------------
    int bestX = -1, bestZ = -1;
    float bestScore = 1e9f;
    for (int z = 1; z < GH - 1; ++z) {
        for (int x = 1; x < GW - 1; ++x) {
            if (!open[x][z]) continue;
            int deg = passableDegree(x, z);
            if (deg < 3) continue;
            float dx = (float)x - (float)GW * 0.5f, dz = (float)z - (float)GH * 0.5f;
            float score = dx * dx + dz * dz;
            if (score < bestScore) { bestScore = score; bestX = x; bestZ = z; }
        }
    }
    if (bestX < 0) {
        for (int z = 1; z < GH - 1 && bestX < 0; ++z) {
            for (int x = 1; x < GW - 1; ++x) {
                if (open[x][z]) { bestX = x; bestZ = z; break; }
            }
        }
    }
    if (bestX < 0) { bestX = 1; bestZ = 1; open[1][1] = true; }

    spawn = cellCenter(bestX, bestZ);
    spawnYaw = -90.0f;
    {
        // face the direction with the longest open run so the view is not a wall
        struct D { int dx, dz; };
        D dirs[4] = {{0, -1}, {1, 0}, {0, 1}, {-1, 0}};
        int bestLen = 0;
        for (auto& d : dirs) {
            int len = 0, cx = bestX, cz = bestZ;
            for (int step = 0; step < GW; ++step) {
                int nx = cx + d.dx, nz = cz + d.dz;
                if (!canPass(cx, cz, nx, nz)) break;
                cx = nx; cz = nz; ++len;
            }
            if (len > bestLen) {
                bestLen = len;
                spawnYaw = glm::degrees(std::atan2((float)d.dz, (float)d.dx));
            }
        }
    }

    // ---------------- fluorescent panels + point lights ----------------
    lights.clear();
    panels.clear();
    {
        auto addPanel = [&](int x, int z) {
            glm::vec2 c = cellCenter(x, z);
            float fy = floorHeight(c.x, c.y);
            Panel p;
            p.alongX = canPass(x, z, x - 1, z) || canPass(x, z, x + 1, z);
            p.len = 1.9f;
            p.wide = 0.5f;
            p.c = glm::vec3(c.x, fy + CEIL_H - 0.035f, c.y);
            panels.push_back(p);

            PointLight L;
            L.pos = glm::vec3(c.x, fy + CEIL_H - 0.18f, c.y);
            L.radius = 10.5f;
            L.intensity = 2.3f;
            L.color = glm::vec3(1.0f, 0.94f, 0.74f);
            unsigned h = ((unsigned)x * 73856093u) ^ ((unsigned)z * 19349663u) ^ (seed * 83492791u);
            h ^= h >> 13;
            int k = (int)(h % 100u);
            L.flicker = (k < 8) ? 2 : ((k < 34) ? 1 : 0);
            L.phase = (float)((h >> 8) & 1023u) / 1023.0f * 6.2831f;
            lights.push_back(L);
        };

        // one fixture roughly every 8 m along each corridor
        auto wantsPanel = [&](int x, int z) {
            bool px = canPass(x, z, x - 1, z) || canPass(x, z, x + 1, z);
            bool pz = canPass(x, z, x, z - 1) || canPass(x, z, x, z + 1);
            if (px && !pz) return (x % 2 == 0);
            if (pz && !px) return (z % 2 == 0);
            if (px && pz) return (x % 2 == 0) && (z % 2 == 0);
            return false;
        };

        for (int z = 0; z < GH; ++z)
            for (int x = 0; x < GW; ++x)
                if (open[x][z] && wantsPanel(x, z)) addPanel(x, z);

        for (auto& r : rooms) {
            int cx = r.x + r.w / 2;
            int cz = r.z + r.h / 2;
            bool exists = false;
            for (auto& p : panels) {
                glm::vec2 c = cellCenter(cx, cz);
                if (glm::distance(glm::vec2(p.c.x, p.c.z), c) < 0.1f) exists = true;
            }
            if (!exists) addPanel(cx, cz);
        }
        if (panels.size() < 2) {
            for (int z = 0; z < GH && panels.size() < 2; ++z)
                for (int x = 0; x < GW && panels.size() < 2; ++x)
                    if (open[x][z]) addPanel(x, z);
        }
    }

    // ---------------- collision segments ----------------
    walls.clear();
    for (int x = 0; x <= GW; ++x) {
        for (int z = 0; z < GH; ++z) {
            if (!vWall[x][z]) continue;
            bool touches = (x == 0 || x == GW) || isOpen(x - 1, z) || isOpen(x, z);
            if (!touches) continue;
            walls.push_back(glm::vec4((float)x * CELL, (float)z * CELL, (float)x * CELL, (float)(z + 1) * CELL));
        }
    }
    for (int z = 0; z <= GH; ++z) {
        for (int x = 0; x < GW; ++x) {
            if (!hWall[x][z]) continue;
            bool touches = (z == 0 || z == GH) || isOpen(x, z - 1) || isOpen(x, z);
            if (!touches) continue;
            walls.push_back(glm::vec4((float)x * CELL, (float)z * CELL, (float)(x + 1) * CELL, (float)z * CELL));
        }
    }

    // ---------------- statistics ----------------
    corridorCount = 0;
    for (int z = 0; z < GH; ++z) {
        int run = 0;
        for (int x = 1; x < GW; ++x) {
            if (!vWall[x][z]) { ++run; }
            else { if (run >= 2) ++corridorCount; run = 0; }
        }
        if (run >= 2) ++corridorCount;
    }
    for (int x = 0; x < GW; ++x) {
        int run = 0;
        for (int z = 1; z < GH; ++z) {
            if (!hWall[x][z]) { ++run; }
            else { if (run >= 2) ++corridorCount; run = 0; }
        }
        if (run >= 2) ++corridorCount;
    }
    junctionCount = 0;
    for (int z = 0; z < GH; ++z)
        for (int x = 0; x < GW; ++x)
            if (open[x][z] && passableDegree(x, z) >= 3) ++junctionCount;

    // ---------------- props ----------------
    hasChair = false;
    if (!rooms.empty()) {
        auto& r = rooms[rng() % rooms.size()];
        glm::vec2 c = cellCenter(r.x + 1, r.z + r.h / 2);
        chairPos = c + glm::vec2(0.6f, -0.5f);
        chairYaw = rnd(0.0f, 359.0f);
        hasChair = true;
    }

    hasFigure = false;
    {
        std::vector<int> dist(GW * GH, -1);
        std::queue<int> q;
        int start = bestZ * GW + bestX;
        dist[start] = 0;
        q.push(start);
        int farIdx = start;
        while (!q.empty()) {
            int idx = q.front(); q.pop();
            int cx = idx % GW, cz = idx / GW;
            static const int dx[4] = {1, -1, 0, 0};
            static const int dz[4] = {0, 0, 1, -1};
            for (int k = 0; k < 4; ++k) {
                int nx = cx + dx[k], nz = cz + dz[k];
                if (nx < 0 || nz < 0 || nx >= GW || nz >= GH) continue;
                if (!canPass(cx, cz, nx, nz)) continue;
                int ni = nz * GW + nx;
                if (dist[ni] >= 0) continue;
                dist[ni] = dist[idx] + 1;
                if (dist[ni] > dist[farIdx]) farIdx = ni;
                q.push(ni);
            }
        }
        int fx = farIdx % GW, fz = farIdx / GW;
        glm::vec2 fp = cellCenter(fx, fz);
        if (dist[farIdx] >= 6 && glm::distance(fp, spawn) > 18.0f) {
            figurePos = fp;
            hasFigure = true;
        }
    }

    footprints.clear();
    footprintYaw.clear();
    {
        int cx = bestX, cz = bestZ;
        int px = cx, pz = cz;
        float side = 1.0f;
        int steps = 9;
        while (steps-- > 0) {
            static const int dxs[4] = {1, -1, 0, 0};
            static const int dzs[4] = {0, 0, 1, -1};
            int choices[4];
            int nc = 0;
            for (int k = 0; k < 4; ++k) {
                int nx = cx + dxs[k], nz = cz + dzs[k];
                if (nx == px && nz == pz) continue;
                if (canPass(cx, cz, nx, nz)) choices[nc++] = k;
            }
            if (nc == 0) break;
            int k = choices[ri(0, nc - 1)];
            int nx = cx + dxs[k], nz = cz + dzs[k];
            float yaw = glm::degrees(std::atan2((float)dzs[k], (float)dxs[k]));
            glm::vec2 a = cellCenter(cx, cz), b = cellCenter(nx, nz);
            float len = glm::distance(a, b);
            int n = 5;
            for (int i = 1; i <= n; ++i) {
                float t = (float)i / (float)n;
                glm::vec2 p = a + (b - a) * t;
                glm::vec2 perp(-(b.y - a.y) / len, (b.x - a.x) / len);
                p += perp * (0.26f * side);
                side = -side;
                footprints.push_back(p);
                footprintYaw.push_back(yaw);
            }
            px = cx; pz = cz;
            cx = nx; cz = nz;
        }
    }

    hasDoor = false;
    {
        int bx = -1, bz = -1, bd = 0;
        for (int z = 1; z < GH - 1; ++z) {
            for (int x = 1; x < GW - 1; ++x) {
                if (!open[x][z]) continue;
                if (passableDegree(x, z) != 1) continue;
                glm::vec2 c = cellCenter(x, z);
                if (glm::distance(c, spawn) < 12.0f) continue;
                int d = (int)glm::distance(c, spawn);
                if (d > bd) { bd = d; bx = x; bz = z; }
            }
        }
        if (bx >= 0) {
            glm::vec2 c = cellCenter(bx, bz);
            struct Edge { bool blocked; glm::vec2 mid, nrm, right; };
            Edge edges[4];
            edges[0] = {vWall[bx][bz], glm::vec2((float)bx * CELL, c.y), glm::vec2(1, 0), glm::vec2(0, 1)};
            edges[1] = {vWall[bx + 1][bz], glm::vec2((float)(bx + 1) * CELL, c.y), glm::vec2(-1, 0), glm::vec2(0, 1)};
            edges[2] = {hWall[bx][bz], glm::vec2(c.x, (float)bz * CELL), glm::vec2(0, 1), glm::vec2(1, 0)};
            edges[3] = {hWall[bx][bz + 1], glm::vec2(c.x, (float)(bz + 1) * CELL), glm::vec2(0, -1), glm::vec2(1, 0)};
            for (auto& e : edges) {
                if (!e.blocked) continue;
                doorPos = e.mid + e.nrm * 0.02f;
                doorRight = e.right;
                hasDoor = true;
                break;
            }
        }
    }
}

void World::resolveCollision(glm::vec3& p, float radius) const {
    for (int iter = 0; iter < 3; ++iter) {
        for (const auto& s : walls) {
            float cx = p.x, cz = p.z;
            glm::vec2 a(s.x, s.y), b(s.z, s.w);
            glm::vec2 ab = b - a;
            float len2 = glm::dot(ab, ab);
            float t = 0.0f;
            if (len2 > 1e-6f) t = clampf(glm::dot(glm::vec2(cx, cz) - a, ab) / len2, 0.0f, 1.0f);
            glm::vec2 closest = a + ab * t;
            glm::vec2 d = glm::vec2(cx, cz) - closest;
            float dist = glm::length(d);
            if (dist < radius) {
                glm::vec2 n;
                if (dist > 1e-4f) n = d / dist;
                else {
                    glm::vec2 perp(-ab.y, ab.x);
                    float l = glm::length(perp);
                    n = l > 1e-5f ? perp / l : glm::vec2(1.0f, 0.0f);
                }
                p.x += n.x * (radius - dist);
                p.z += n.y * (radius - dist);
            }
        }
    }
}

void World::constrainToWorld(glm::vec3& p) const {
    float margin = 0.35f;
    p.x = clampf(p.x, margin, (float)GW * CELL - margin);
    p.z = clampf(p.z, margin, (float)GH * CELL - margin);
}

void World::buildSceneMesh(std::vector<Vtx>& out) const {
    out.clear();
    out.reserve(60000);

    auto addQuad = [&](glm::vec3 p0, glm::vec3 p1, glm::vec3 p2, glm::vec3 p3,
                       glm::vec3 n, glm::vec2 uv0, glm::vec2 uv1, glm::vec2 uv2, glm::vec2 uv3,
                       float ao0, float ao1, float ao2, float ao3, float mat) {
        Vtx v0{p0, n, uv0, ao0, mat};
        Vtx v1{p1, n, uv1, ao1, mat};
        Vtx v2{p2, n, uv2, ao2, mat};
        Vtx v3{p3, n, uv3, ao3, mat};
        out.push_back(v0); out.push_back(v1); out.push_back(v2);
        out.push_back(v0); out.push_back(v2); out.push_back(v3);
    };

    auto blockedDist = [&](int cx, int cz, float lx, float lz) {
        float d = 1e9f;
        if (vWall[cx][cz]) d = std::min(d, lx);
        if (vWall[cx + 1][cz]) d = std::min(d, CELL - lx);
        if (hWall[cx][cz]) d = std::min(d, lz);
        if (hWall[cx][cz + 1]) d = std::min(d, CELL - lz);
        if (d > 1e8f) d = 1.6f;
        return d;
    };

    for (int cz = 0; cz < GH; ++cz) {
        for (int cx = 0; cx < GW; ++cx) {
            if (!open[cx][cz]) continue;
            float h00 = nodeH[cx][cz];
            float h10 = nodeH[cx + 1][cz];
            float h01 = nodeH[cx][cz + 1];
            float h11 = nodeH[cx + 1][cz + 1];

            auto H = [&](float u, float v) {
                float a = h00 * (1.0f - u) + h10 * u;
                float b = h01 * (1.0f - u) + h11 * u;
                return a * (1.0f - v) + b * v;
            };

            for (int i = 0; i < 2; ++i) {
                for (int j = 0; j < 2; ++j) {
                    float u0 = (float)i * 0.5f, u1 = (float)(i + 1) * 0.5f;
                    float v0 = (float)j * 0.5f, v1 = (float)(j + 1) * 0.5f;
                    float X0 = ((float)cx + u0) * CELL, X1 = ((float)cx + u1) * CELL;
                    float Z0 = ((float)cz + v0) * CELL, Z1 = ((float)cz + v1) * CELL;
                    float ao00 = 1.0f;
                    float ao10 = 1.0f;
                    float ao01 = 1.0f;
                    float ao11 = 1.0f;
                    glm::vec3 p00(X0, H(u0, v0), Z0);
                    glm::vec3 p10(X1, H(u1, v0), Z0);
                    glm::vec3 p11(X1, H(u1, v1), Z1);
                    glm::vec3 p01(X0, H(u0, v1), Z1);
                    addQuad(p00, p10, p11, p01, glm::vec3(0, 1, 0),
                            glm::vec2(X0 / 2.0f, Z0 / 2.0f), glm::vec2(X1 / 2.0f, Z0 / 2.0f),
                            glm::vec2(X1 / 2.0f, Z1 / 2.0f), glm::vec2(X0 / 2.0f, Z1 / 2.0f),
                            ao00, ao10, ao11, ao01, 1.0f);
                }
            }

            {
                glm::vec3 p00((float)cx * CELL, h00 + CEIL_H, (float)cz * CELL);
                glm::vec3 p10((float)(cx + 1) * CELL, h10 + CEIL_H, (float)cz * CELL);
                glm::vec3 p11((float)(cx + 1) * CELL, h11 + CEIL_H, (float)(cz + 1) * CELL);
                glm::vec3 p01((float)cx * CELL, h01 + CEIL_H, (float)(cz + 1) * CELL);
                addQuad(p00, p01, p11, p10, glm::vec3(0, -1, 0),
                        glm::vec2((float)cx * CELL / 2.4f, (float)cz * CELL / 2.4f),
                        glm::vec2((float)cx * CELL / 2.4f, (float)(cz + 1) * CELL / 2.4f),
                        glm::vec2((float)(cx + 1) * CELL / 2.4f, (float)(cz + 1) * CELL / 2.4f),
                        glm::vec2((float)(cx + 1) * CELL / 2.4f, (float)cz * CELL / 2.4f),
                        0.95f, 0.95f, 0.95f, 0.95f, 2.0f);
            }

            auto addWall = [&](glm::vec3 a, glm::vec3 b, glm::vec3 nrm, glm::vec3 inward) {
                float hA = floorHeight(a.x + inward.x * 0.2f, a.z + inward.z * 0.2f);
                float hB = floorHeight(b.x + inward.x * 0.2f, b.z + inward.z * 0.2f);
                // walls on the high side of a ramp must still reach the ceiling on their far side,
                // otherwise the slope leaves a visible slot above them
                float tA = std::max(hA, floorHeight(a.x - inward.x * 0.3f, a.z - inward.z * 0.3f)) + CEIL_H;
                float tB = std::max(hB, floorHeight(b.x - inward.x * 0.3f, b.z - inward.z * 0.3f)) + CEIL_H;
                glm::vec3 along = glm::normalize(b - a);
                a = a + inward * 0.06f - along * 0.07f;
                b = b + inward * 0.06f + along * 0.07f;
                float len = glm::length(b - a);
                float uA = glm::dot(a, along) / 1.2f;
                for (int k = 0; k < 3; ++k) {
                    float f0 = (float)k / 3.0f, f1 = (float)(k + 1) / 3.0f;
                    glm::vec3 a0(a.x, hA + f0 * (tA - hA), a.z);
                    glm::vec3 a1(a.x, hA + f1 * (tA - hA), a.z);
                    glm::vec3 b0(b.x, hB + f0 * (tB - hB), b.z);
                    glm::vec3 b1(b.x, hB + f1 * (tB - hB), b.z);
                    float ao0 = 0.46f + 0.44f * clampf(f0 / 0.55f, 0.0f, 1.0f);
                    float ao1 = 0.46f + 0.44f * clampf(f1 / 0.55f, 0.0f, 1.0f);
                    addQuad(a0, b0, b1, a1, nrm,
                            glm::vec2(uA, f0), glm::vec2(uA + len / 1.2f, f0),
                            glm::vec2(uA + len / 1.2f, f1), glm::vec2(uA, f1),
                            ao0, ao0, ao1, ao1, 0.0f);
                }
            };

            if (vWall[cx][cz]) {
                glm::vec3 a((float)cx * CELL, 0.0f, (float)cz * CELL);
                glm::vec3 b((float)cx * CELL, 0.0f, (float)(cz + 1) * CELL);
                addWall(a, b, glm::vec3(1, 0, 0), glm::vec3(1, 0, 0));
            }
            if (vWall[cx + 1][cz]) {
                glm::vec3 a((float)(cx + 1) * CELL, 0.0f, (float)cz * CELL);
                glm::vec3 b((float)(cx + 1) * CELL, 0.0f, (float)(cz + 1) * CELL);
                addWall(a, b, glm::vec3(-1, 0, 0), glm::vec3(-1, 0, 0));
            }
            if (hWall[cx][cz]) {
                glm::vec3 a((float)cx * CELL, 0.0f, (float)cz * CELL);
                glm::vec3 b((float)(cx + 1) * CELL, 0.0f, (float)cz * CELL);
                addWall(a, b, glm::vec3(0, 0, 1), glm::vec3(0, 0, 1));
            }
            if (hWall[cx][cz + 1]) {
                glm::vec3 a((float)cx * CELL, 0.0f, (float)(cz + 1) * CELL);
                glm::vec3 b((float)(cx + 1) * CELL, 0.0f, (float)(cz + 1) * CELL);
                addWall(a, b, glm::vec3(0, 0, -1), glm::vec3(0, 0, -1));
            }
        }
    }
}

void World::buildPanelMesh(std::vector<Vtx>& out) const {
    out.clear();
    auto quad = [&](glm::vec3 c, glm::vec3 u, glm::vec3 v, glm::vec3 n, float s) {
        glm::vec3 p0 = c - u * s - v * s, p1 = c + u * s - v * s, p2 = c + u * s + v * s, p3 = c - u * s + v * s;
        Vtx a{p0, n, glm::vec2(0, 0), 1.0f, 4.0f};
        Vtx b{p1, n, glm::vec2(1, 0), 1.0f, 4.0f};
        Vtx cc{p2, n, glm::vec2(1, 1), 1.0f, 4.0f};
        Vtx d{p3, n, glm::vec2(0, 1), 1.0f, 4.0f};
        out.push_back(a); out.push_back(b); out.push_back(cc);
        out.push_back(a); out.push_back(cc); out.push_back(d);
    };
    for (const auto& p : panels) {
        glm::vec3 u = p.alongX ? glm::vec3(1, 0, 0) : glm::vec3(0, 0, 1);
        glm::vec3 v = p.alongX ? glm::vec3(0, 0, 1) : glm::vec3(1, 0, 0);
        glm::vec3 c = p.c;
        glm::vec3 p0 = c - u * (p.len * 0.5f) - v * (p.wide * 0.5f);
        glm::vec3 p1 = c + u * (p.len * 0.5f) - v * (p.wide * 0.5f);
        glm::vec3 p2 = c + u * (p.len * 0.5f) + v * (p.wide * 0.5f);
        glm::vec3 p3 = c - u * (p.len * 0.5f) + v * (p.wide * 0.5f);
        Vtx a{p0, glm::vec3(0, -1, 0), glm::vec2(0, 0), 1.0f, 4.0f};
        Vtx b{p1, glm::vec3(0, -1, 0), glm::vec2(1, 0), 1.0f, 4.0f};
        Vtx cc{p2, glm::vec3(0, -1, 0), glm::vec2(1, 1), 1.0f, 4.0f};
        Vtx d{p3, glm::vec3(0, -1, 0), glm::vec2(0, 1), 1.0f, 4.0f};
        out.push_back(a); out.push_back(b); out.push_back(cc);
        out.push_back(a); out.push_back(cc); out.push_back(d);
    }
}

void World::buildHaloMesh(std::vector<Vtx>& out) const {
    out.clear();
    for (const auto& p : panels) {
        glm::vec3 u = p.alongX ? glm::vec3(1, 0, 0) : glm::vec3(0, 0, 1);
        glm::vec3 v = p.alongX ? glm::vec3(0, 0, 1) : glm::vec3(1, 0, 0);
        glm::vec3 c = glm::vec3(p.c.x, p.c.y - 0.008f, p.c.z);
        glm::vec3 p0 = c - u * 1.55f - v * 0.85f;
        glm::vec3 p1 = c + u * 1.55f - v * 0.85f;
        glm::vec3 p2 = c + u * 1.55f + v * 0.85f;
        glm::vec3 p3 = c - u * 1.55f + v * 0.85f;
        Vtx a{p0, glm::vec3(0, -1, 0), glm::vec2(-1, -1), 1.0f, 5.0f};
        Vtx b{p1, glm::vec3(0, -1, 0), glm::vec2(1, -1), 1.0f, 5.0f};
        Vtx cc{p2, glm::vec3(0, -1, 0), glm::vec2(1, 1), 1.0f, 5.0f};
        Vtx d{p3, glm::vec3(0, -1, 0), glm::vec2(-1, 1), 1.0f, 5.0f};
        out.push_back(a); out.push_back(b); out.push_back(cc);
        out.push_back(a); out.push_back(cc); out.push_back(d);
    }
}

void World::buildChairMesh(std::vector<Vtx>& out) const {
    out.clear();
    if (!hasChair) return;

    float fy = floorHeight(chairPos.x, chairPos.y);
    glm::mat4 M = glm::translate(glm::mat4(1.0f), glm::vec3(chairPos.x, fy, chairPos.y));
    M = glm::rotate(M, glm::radians(chairYaw), glm::vec3(0, 1, 0));
    glm::mat3 R = glm::mat3(M);

    auto addBox = [&](glm::vec3 off, glm::vec3 half) {
        glm::vec3 c[8];
        for (int k = 0; k < 8; ++k) {
            glm::vec3 local(off.x + ((k & 1) ? half.x : -half.x),
                            off.y + ((k & 2) ? half.y : -half.y),
                            off.z + ((k & 4) ? half.z : -half.z));
            c[k] = glm::vec3(M * glm::vec4(local, 1.0f));
        }
        auto face = [&](int a, int b, int cc, int d, glm::vec3 n) {
            glm::vec3 nn = glm::normalize(R * n);
            Vtx va{c[a], nn, glm::vec2(0, 0), 0.8f, 3.0f};
            Vtx vb{c[b], nn, glm::vec2(1, 0), 0.8f, 3.0f};
            Vtx vc{c[cc], nn, glm::vec2(1, 1), 0.8f, 3.0f};
            Vtx vd{c[d], nn, glm::vec2(0, 1), 0.8f, 3.0f};
            out.push_back(va); out.push_back(vb); out.push_back(vc);
            out.push_back(va); out.push_back(vc); out.push_back(vd);
        };
        face(2, 3, 7, 6, glm::vec3(0, 1, 0));
        face(0, 1, 5, 4, glm::vec3(0, -1, 0));
        face(1, 3, 7, 5, glm::vec3(1, 0, 0));
        face(0, 2, 6, 4, glm::vec3(-1, 0, 0));
        face(4, 5, 7, 6, glm::vec3(0, 0, 1));
        face(0, 1, 3, 2, glm::vec3(0, 0, -1));
    };

    addBox(glm::vec3(0, 0.44f, 0), glm::vec3(0.22f, 0.03f, 0.22f));
    addBox(glm::vec3(0, 0.72f, 0.19f), glm::vec3(0.22f, 0.26f, 0.025f));
    for (int i = 0; i < 4; ++i) {
        glm::vec3 off(((i & 1) ? 1.0f : -1.0f) * 0.18f, 0.21f, ((i & 2) ? 1.0f : -1.0f) * 0.18f);
        addBox(off, glm::vec3(0.022f, 0.21f, 0.022f));
    }
}

void World::buildFootprintMesh(std::vector<Vtx>& out) const {
    out.clear();
    for (size_t i = 0; i < footprints.size(); ++i) {
        glm::vec2 p = footprints[i];
        float yaw = glm::radians(footprintYaw[i]);
        glm::vec2 fwd(std::cos(yaw), std::sin(yaw));
        glm::vec2 right(-fwd.y, fwd.x);
        float y = floorHeight(p.x, p.y) + 0.012f;
        float hl = 0.17f, hw = 0.115f;
        glm::vec3 c(p.x, y, p.y);
        glm::vec3 p0 = c - glm::vec3(right.x, 0, right.y) * hw - glm::vec3(fwd.x, 0, fwd.y) * hl;
        glm::vec3 p1 = c + glm::vec3(right.x, 0, right.y) * hw - glm::vec3(fwd.x, 0, fwd.y) * hl;
        glm::vec3 p2 = c + glm::vec3(right.x, 0, right.y) * hw + glm::vec3(fwd.x, 0, fwd.y) * hl;
        glm::vec3 p3 = c - glm::vec3(right.x, 0, right.y) * hw + glm::vec3(fwd.x, 0, fwd.y) * hl;
        float flip = (i % 2) ? 1.0f : 0.0f;
        Vtx a{p0, glm::vec3(0, 1, 0), glm::vec2(flip, 0), 1.0f, 6.0f};
        Vtx b{p1, glm::vec3(0, 1, 0), glm::vec2(1.0f - flip, 0), 1.0f, 6.0f};
        Vtx cc{p2, glm::vec3(0, 1, 0), glm::vec2(1.0f - flip, 1), 1.0f, 6.0f};
        Vtx d{p3, glm::vec3(0, 1, 0), glm::vec2(flip, 1), 1.0f, 6.0f};
        out.push_back(a); out.push_back(b); out.push_back(cc);
        out.push_back(a); out.push_back(cc); out.push_back(d);
    }
}

void World::buildDoorMesh(std::vector<Vtx>& out) const {
    out.clear();
    if (!hasDoor) return;
    float fy = floorHeight(doorPos.x, doorPos.y);
    glm::vec3 c(doorPos.x, fy, doorPos.y);
    glm::vec3 r(doorRight.x, 0, doorRight.y);
    glm::vec3 n = glm::normalize(glm::cross(r, glm::vec3(0, 1, 0)));
    float hw = 0.62f, hh = 1.06f;
    glm::vec3 p0 = c - r * hw;
    glm::vec3 p1 = c + r * hw;
    glm::vec3 p2 = p1 + glm::vec3(0, hh * 2.0f, 0);
    glm::vec3 p3 = p0 + glm::vec3(0, hh * 2.0f, 0);
    Vtx a{p0, n, glm::vec2(0, 0), 1.0f, 7.0f};
    Vtx b{p1, n, glm::vec2(1, 0), 1.0f, 7.0f};
    Vtx cc{p2, n, glm::vec2(1, 1), 1.0f, 7.0f};
    Vtx d{p3, n, glm::vec2(0, 1), 1.0f, 7.0f};
    out.push_back(a); out.push_back(b); out.push_back(cc);
    out.push_back(a); out.push_back(cc); out.push_back(d);
}

void World::printInfo() const {
    std::printf("seed=%u  corridors=%d  junctions=%d  lights=%zu  wallSegments=%zu\n",
                seed, corridorCount, junctionCount, lights.size(), walls.size());
    std::printf("spawn=(%.2f, %.2f) yaw=%.1f  ramp: z %.1f..%.1f depth %.2f dir %.0f\n",
                spawn.x, spawn.y, spawnYaw, rampZ0, rampZ1, rampDepth, rampDir);
    std::printf("chair=%d (%.2f, %.2f)  figure=%d (%.2f, %.2f)  door=%d (%.2f, %.2f)\n",
                hasChair ? 1 : 0, chairPos.x, chairPos.y,
                hasFigure ? 1 : 0, figurePos.x, figurePos.y,
                hasDoor ? 1 : 0, doorPos.x, doorPos.y);
    std::printf("footprints=%zu\n", footprints.size());

    std::printf("map (# wall, . floor, S spawn, C chair, F figure, D door)\n");
    for (int z = 0; z < GH; ++z) {
        char line[64];
        for (int x = 0; x < GW; ++x) {
            char ch = open[x][z] ? '.' : '#';
            glm::vec2 c = cellCenter(x, z);
            if (open[x][z] && glm::distance(c, spawn) < 2.0f) ch = 'S';
            if (hasChair && open[x][z] && glm::distance(c, chairPos) < 2.2f) ch = 'C';
            if (hasFigure && open[x][z] && glm::distance(c, figurePos) < 2.0f) ch = 'F';
            if (hasDoor && open[x][z] && glm::distance(c, doorPos) < 2.4f) ch = 'D';
            line[x] = ch;
        }
        line[GW] = 0;
        std::printf("%s\n", line);
    }
    for (size_t i = 0; i < lights.size() && i < 8; ++i) {
        const auto& L = lights[i];
        std::printf("light %zu: (%.1f, %.1f, %.1f) flicker=%d\n", i, L.pos.x, L.pos.y, L.pos.z, L.flicker);
    }
    for (size_t i = 0; i < footprints.size(); i += 5)
        std::printf("foot %zu: (%.2f, %.2f) yaw %.0f\n", i, footprints[i].x, footprints[i].y, footprintYaw[i]);
}
