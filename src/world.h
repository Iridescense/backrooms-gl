#pragma once
#include <glm/glm.hpp>
#include <cstdint>
#include <string>
#include <vector>

struct Vtx {
    glm::vec3 pos;
    glm::vec3 nrm;
    glm::vec2 uv;
    float ao = 1.0f;
    float mat = 0.0f;   // 0 wallpaper, 1 carpet, 2 ceiling, 3 wood
};

struct PointLight {
    glm::vec3 pos;
    glm::vec3 color{1.0f, 0.93f, 0.72f};
    float intensity = 2.3f;
    float radius = 11.0f;
    int flicker = 0;      // 0 steady, 1 unstable, 2 dying
    float phase = 0.0f;
};

struct Panel {
    glm::vec3 c;          // centre, already at ceiling height
    bool alongX = true;
    float len = 1.9f;
    float wide = 0.5f;
};

class World {
public:
    static constexpr int GW = 19;
    static constexpr int GH = 19;
    static constexpr float CELL = 4.0f;
    static constexpr float CEIL_H = 2.65f;
    static constexpr float EYE_H = 1.62f;

    unsigned seed = 0;

    bool open[GW][GH] = {};
    bool vWall[GW + 1][GH] = {};   // wall plane at x = i*CELL
    bool hWall[GW][GH + 1] = {};   // wall plane at z = j*CELL
    float nodeH[GW + 1][GH + 1] = {};

    std::vector<PointLight> lights;
    std::vector<Panel> panels;
    std::vector<glm::vec4> walls;   // collision segments: x1,z1,x2,z2

    glm::vec2 spawn{0.0f, 0.0f};
    float spawnYaw = -90.0f;

    glm::vec2 chairPos{0.0f, 0.0f};
    float chairYaw = 0.0f;
    bool hasChair = false;

    glm::vec2 figurePos{0.0f, 0.0f};
    float figureHeight = 1.95f;
    bool hasFigure = false;

    std::vector<glm::vec2> footprints;
    std::vector<float> footprintYaw;

    glm::vec2 doorPos{0.0f, 0.0f};
    glm::vec2 doorRight{0.0f, 0.0f};   // world direction along the door width
    bool hasDoor = false;

    float rampZ0 = 20.0f;
    float rampZ1 = 36.0f;
    float rampZ2 = 44.0f;
    float rampZ3 = 60.0f;
    float rampDepth = 1.8f;
    float rampDir = 1.0f;

    int corridorCount = 0;
    int junctionCount = 0;

    void generate(unsigned s);

    float floorHeight(float x, float z) const;
    float ceilHeight(float x, float z) const { return floorHeight(x, z) + CEIL_H; }
    bool isOpen(int cx, int cz) const;
    bool canPass(int cx, int cz, int nx, int nz) const;
    int openDegree(int cx, int cz) const;
    int passableDegree(int cx, int cz) const;
    glm::vec2 cellCenter(int cx, int cz) const;
    void resolveCollision(glm::vec3& p, float radius) const;
    void constrainToWorld(glm::vec3& p) const;

    void buildSceneMesh(std::vector<Vtx>& out) const;
    void buildPanelMesh(std::vector<Vtx>& out) const;
    void buildHaloMesh(std::vector<Vtx>& out) const;
    void buildChairMesh(std::vector<Vtx>& out) const;
    void buildFootprintMesh(std::vector<Vtx>& out) const;
    void buildDoorMesh(std::vector<Vtx>& out) const;

    void printInfo() const;

    float lightFlicker(int index, float t) const;
};
