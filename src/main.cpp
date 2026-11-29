#include <glad/glad.h>
#include <GLFW/glfw3.h>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <fstream>
#include <iostream>
#include <numeric>
#include <string>
#include <vector>

#include "Camera.h"
#include "Shader.h"
#include "capture.h"
#include "hud.h"
#include "textures.h"
#include "world.h"

// -----------------------------------------------------------------------------
// application state
// -----------------------------------------------------------------------------

struct RenderTarget {
    GLuint fbo = 0, color = 0, depth = 0;
    int w = 0, h = 0;

    void create(int width, int height, GLenum internalFormat) {
        destroy();
        w = width;
        h = height;
        glGenFramebuffers(1, &fbo);
        glBindFramebuffer(GL_FRAMEBUFFER, fbo);
        glGenTextures(1, &color);
        glBindTexture(GL_TEXTURE_2D, color);
        glTexImage2D(GL_TEXTURE_2D, 0, internalFormat, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, color, 0);

        glGenRenderbuffers(1, &depth);
        glBindRenderbuffer(GL_RENDERBUFFER, depth);
        glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, w, h);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, depth);

        if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
            std::cout << "ERROR::FRAMEBUFFER::INCOMPLETE" << std::endl;
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
    }

    void destroy() {
        if (fbo) glDeleteFramebuffers(1, &fbo);
        if (color) glDeleteTextures(1, &color);
        if (depth) glDeleteRenderbuffers(1, &depth);
        fbo = color = depth = 0;
    }
};

struct Shot {
    float x = 0, z = 0, yaw = -90, pitch = 0;
    std::string path;
};

static GLFWwindow* gWindow = nullptr;
static int gFbW = 1600, gFbH = 900;

static Camera gCamera(glm::vec3(0.0f), glm::vec3(0.0f, 1.0f, 0.0f), -90.0f, 0.0f);
static World gWorld;
static Textures gTex;
static Hud gHud;

static Shader gSceneShader, gEmissiveShader, gDecalShader, gBillboardShader, gUiShader, gPostShader;

static GLuint gSceneVao = 0, gPanelVao = 0, gHaloVao = 0, gChairVao = 0;
static GLuint gFootVao = 0, gDoorVao = 0, gBillboardVao = 0, gEmptyVao = 0;
static int gSceneCount = 0, gPanelCount = 0, gHaloCount = 0, gChairCount = 0;
static int gFootCount = 0, gDoorCount = 0, gBillboardCount = 6;

static RenderTarget gHdr, gPost;

static float gFps = 60.0f;
static float gBobPhase = 0.0f;
static float gBobAmount = 0.0f;

static bool gFirstMouse = true;
static float gLastMouseX = 0.0f, gLastMouseY = 0.0f;
static bool gMouseCaptured = true;

static const glm::vec3 kFogColor(0.085f, 0.075f, 0.046f);
static const float kFogDensity = 0.060f;
static const float kAmbient = 0.10f;

// -----------------------------------------------------------------------------
// helpers
// -----------------------------------------------------------------------------

static std::string resolveAsset(const std::string& relative) {
    std::ifstream probe(relative);
    if (probe.good()) return relative;
    return "../" + relative;
}

static GLuint makeVao(const std::vector<Vtx>& verts, int* outCount) {
    GLuint vao = 0, vbo = 0;
    glGenVertexArrays(1, &vao);
    glGenBuffers(1, &vbo);
    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(verts.size() * sizeof(Vtx)), verts.data(), GL_STATIC_DRAW);

    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vtx), (void*)offsetof(Vtx, pos));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vtx), (void*)offsetof(Vtx, nrm));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(Vtx), (void*)offsetof(Vtx, uv));
    glEnableVertexAttribArray(3);
    glVertexAttribPointer(3, 1, GL_FLOAT, GL_FALSE, sizeof(Vtx), (void*)offsetof(Vtx, ao));
    glEnableVertexAttribArray(4);
    glVertexAttribPointer(4, 1, GL_FLOAT, GL_FALSE, sizeof(Vtx), (void*)offsetof(Vtx, mat));
    glBindVertexArray(0);

    if (outCount) *outCount = (int)verts.size();
    return vao;
}

static void buildBillboardVao() {
    std::vector<Vtx> verts;
    glm::vec3 n(0, 0, 1);
    Vtx v0{glm::vec3(-0.5f, 0.0f, 0.0f), n, glm::vec2(0, 0), 1.0f, 0.0f};
    Vtx v1{glm::vec3(0.5f, 0.0f, 0.0f), n, glm::vec2(1, 0), 1.0f, 0.0f};
    Vtx v2{glm::vec3(0.5f, 1.0f, 0.0f), n, glm::vec2(1, 1), 1.0f, 0.0f};
    Vtx v3{glm::vec3(-0.5f, 1.0f, 0.0f), n, glm::vec2(0, 1), 1.0f, 0.0f};
    verts = {v0, v1, v2, v0, v2, v3};
    gBillboardVao = makeVao(verts, &gBillboardCount);
}

static void buildMeshes() {
    std::vector<Vtx> scene, panels, halos, chair, feet, door;
    gWorld.buildSceneMesh(scene);
    gWorld.buildPanelMesh(panels);
    gWorld.buildHaloMesh(halos);
    gWorld.buildChairMesh(chair);
    gWorld.buildFootprintMesh(feet);
    gWorld.buildDoorMesh(door);

    gSceneVao = makeVao(scene, &gSceneCount);
    gPanelVao = makeVao(panels, &gPanelCount);
    gHaloVao = makeVao(halos, &gHaloCount);
    gChairVao = makeVao(chair, &gChairCount);
    gFootVao = makeVao(feet, &gFootCount);
    gDoorVao = makeVao(door, &gDoorCount);
}

static void recreateTargets(int w, int h) {
    if (w < 1 || h < 1) return;
    gFbW = w;
    gFbH = h;
    gHdr.create(w, h, GL_RGBA16F);
    gPost.create(w, h, GL_RGBA8);
}

static void placeCamera(float x, float z, float yaw, float pitch) {
    float fy = gWorld.floorHeight(x, z);
    gCamera.Position = glm::vec3(x, fy + World::EYE_H, z);
    gCamera.Yaw = yaw;
    gCamera.Pitch = pitch;
    gCamera.ProcessMouseMovement(0.0f, 0.0f, false);
}

// -----------------------------------------------------------------------------
// input
// -----------------------------------------------------------------------------

static void mouseCallback(GLFWwindow*, double xpos, double ypos) {
    if (!gMouseCaptured) return;
    if (gFirstMouse) {
        gLastMouseX = (float)xpos;
        gLastMouseY = (float)ypos;
        gFirstMouse = false;
    }
    float dx = (float)xpos - gLastMouseX;
    float dy = gLastMouseY - (float)ypos;
    gLastMouseX = (float)xpos;
    gLastMouseY = (float)ypos;
    gCamera.ProcessMouseMovement(dx, dy);
}

static void scrollCallback(GLFWwindow*, double, double yoffset) {
    gCamera.ProcessMouseScroll((float)yoffset);
}

static void processInput(GLFWwindow* window, float dt) {
    if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS) {
        if (gMouseCaptured) {
            gMouseCaptured = false;
            gFirstMouse = true;
            glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_NORMAL);
        } else {
            glfwSetWindowShouldClose(window, true);
        }
    }
    if (glfwGetMouseButton(window, GLFW_MOUSE_BUTTON_LEFT) == GLFW_PRESS && !gMouseCaptured) {
        gMouseCaptured = true;
        gFirstMouse = true;
        glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
    }

    glm::vec3 fwd(gCamera.Front.x, 0.0f, gCamera.Front.z);
    if (glm::length(fwd) < 1e-4f) fwd = glm::vec3(0.0f, 0.0f, -1.0f);
    fwd = glm::normalize(fwd);
    glm::vec3 right = glm::normalize(glm::cross(fwd, glm::vec3(0.0f, 1.0f, 0.0f)));

    glm::vec3 wish(0.0f);
    if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS) wish += fwd;
    if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS) wish -= fwd;
    if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS) wish -= right;
    if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS) wish += right;

    float speed = 3.1f;
    if (glfwGetKey(window, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS) speed = 5.6f;

    float moving = 0.0f;
    if (glm::length(wish) > 0.001f) {
        wish = glm::normalize(wish) * speed * dt;
        glm::vec3 p = gCamera.Position;
        p.x += wish.x;
        p.z += wish.z;
        gWorld.resolveCollision(p, 0.34f);
        gWorld.constrainToWorld(p);
        p.y = gWorld.floorHeight(p.x, p.z) + World::EYE_H;
        gCamera.Position = p;
        moving = 1.0f;
    }

    gBobPhase += dt * (7.0f + speed) * moving;
    float target = moving > 0.0f ? 0.028f : 0.0f;
    gBobAmount = gBobAmount + (target - gBobAmount) * std::min(1.0f, dt * 6.0f);
}

// -----------------------------------------------------------------------------
// render
// -----------------------------------------------------------------------------

static void setupSceneUniforms(const glm::mat4& vp, const glm::vec3& eye, float time, std::vector<int>& lightIdx,
                               std::vector<glm::vec3>& lpos, std::vector<glm::vec3>& lcol, std::vector<float>& lint,
                               std::vector<float>& lrad) {
    glm::vec3 cam = eye;

    // ---- opaque scene ----
    gSceneShader.use();
    gSceneShader.setMat4("uViewProj", vp);
    gSceneShader.setVec3("uCamPos", cam);
    gSceneShader.setVec3("uFogColor", kFogColor);
    gSceneShader.setFloat("uFogDensity", kFogDensity);
    gSceneShader.setFloat("uAmbient", kAmbient);
    gSceneShader.setInt("uTexWall", 0);
    gSceneShader.setInt("uTexFloor", 1);
    gSceneShader.setInt("uTexCeil", 2);
    gSceneShader.setInt("uTexWood", 3);

    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, gTex.wallpaper);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, gTex.carpet);
    glActiveTexture(GL_TEXTURE2);
    glBindTexture(GL_TEXTURE_2D, gTex.ceiling);
    glActiveTexture(GL_TEXTURE3);
    glBindTexture(GL_TEXTURE_2D, gTex.wood);

    lpos.clear();
    lcol.clear();
    lint.clear();
    lrad.clear();
    for (int i = 0; i < (int)lightIdx.size() && i < 8; ++i) {
        const PointLight& L = gWorld.lights[lightIdx[i]];
        lpos.push_back(L.pos);
        lcol.push_back(L.color);
        lint.push_back(L.intensity * gWorld.lightFlicker(lightIdx[i], time));
        lrad.push_back(L.radius);
    }
    gSceneShader.setInt("uLightCount", (int)lpos.size());
    gSceneShader.setVec3Array("uLightPos", lpos);
    gSceneShader.setVec3Array("uLightColor", lcol);
    if (!lint.empty()) gSceneShader.setFloatArray("uLightIntensity", lint.data(), (int)lint.size());
    if (!lrad.empty()) gSceneShader.setFloatArray("uLightRadius", lrad.data(), (int)lrad.size());

    glBindVertexArray(gSceneVao);
    glDrawArrays(GL_TRIANGLES, 0, gSceneCount);

    if (gChairCount > 0) {
        glBindVertexArray(gChairVao);
        glDrawArrays(GL_TRIANGLES, 0, gChairCount);
    }
}

static void renderFrame(float time, bool withHud, float fps) {
    glBindFramebuffer(GL_FRAMEBUFFER, gHdr.fbo);
    glViewport(0, 0, gFbW, gFbH);
    glClearColor(kFogColor.r, kFogColor.g, kFogColor.b, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    glDisable(GL_CULL_FACE);

    glm::mat4 proj = glm::perspective(glm::radians(gCamera.Zoom), (float)gFbW / (float)gFbH, 0.05f, 110.0f);
    glm::vec3 eye = gCamera.Position;
    eye.y += std::sin(gBobPhase) * gBobAmount;
    glm::mat4 view = glm::lookAt(eye, eye + gCamera.Front, gCamera.Up);
    glm::mat4 vp = proj * view;

    // pick the nearest 8 lights
    std::vector<int> lightIdx(gWorld.lights.size());
    std::iota(lightIdx.begin(), lightIdx.end(), 0);
    glm::vec3 camFlat(eye.x, 0, eye.z);
    std::sort(lightIdx.begin(), lightIdx.end(), [&](int a, int b) {
        glm::vec2 da(gWorld.lights[a].pos.x - camFlat.x, gWorld.lights[a].pos.z - camFlat.z);
        glm::vec2 db(gWorld.lights[b].pos.x - camFlat.x, gWorld.lights[b].pos.z - camFlat.z);
        return glm::dot(da, da) < glm::dot(db, db);
    });

    std::vector<glm::vec3> lpos, lcol;
    std::vector<float> lint, lrad;
    setupSceneUniforms(vp, eye, time, lightIdx, lpos, lcol, lint, lrad);

    // ---- floor decals (footprints) ----
    if (gFootCount > 0) {
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glDepthMask(GL_FALSE);
        glEnable(GL_POLYGON_OFFSET_FILL);
        glPolygonOffset(-1.0f, -1.0f);
        gDecalShader.use();
        gDecalShader.setMat4("uViewProj", vp);
        gDecalShader.setVec3("uCamPos", eye);
        gDecalShader.setInt("uTex", 0);
        gDecalShader.setInt("uAlphaOnly", 1);
        gDecalShader.setVec3("uTint", 0.20f, 0.17f, 0.11f);
        gDecalShader.setFloat("uOpacity", 0.46f);
        gDecalShader.setVec3("uFogColor", kFogColor);
        gDecalShader.setFloat("uFogDensity", kFogDensity);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, gTex.footprint);
        glBindVertexArray(gFootVao);
        glDrawArrays(GL_TRIANGLES, 0, gFootCount);
        glDepthMask(GL_TRUE);
        glDisable(GL_POLYGON_OFFSET_FILL);
        glDisable(GL_BLEND);
    }

    // ---- dead-end door ----
    if (gDoorCount > 0) {
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glDepthMask(GL_FALSE);
        glEnable(GL_POLYGON_OFFSET_FILL);
        glPolygonOffset(-2.0f, -2.0f);
        gDecalShader.use();
        gDecalShader.setMat4("uViewProj", vp);
        gDecalShader.setVec3("uCamPos", eye);
        gDecalShader.setInt("uTex", 0);
        gDecalShader.setInt("uAlphaOnly", 0);
        gDecalShader.setVec3("uTint", 1.0f, 1.0f, 1.0f);
        gDecalShader.setFloat("uOpacity", 0.92f);
        gDecalShader.setVec3("uFogColor", kFogColor);
        gDecalShader.setFloat("uFogDensity", kFogDensity);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, gTex.door);
        glBindVertexArray(gDoorVao);
        glDrawArrays(GL_TRIANGLES, 0, gDoorCount);
        glDepthMask(GL_TRUE);
        glDisable(GL_POLYGON_OFFSET_FILL);
        glDisable(GL_BLEND);
    }

    // ---- distant figure ----
    if (gWorld.hasFigure) {
        glm::vec2 fp = gWorld.figurePos;
        float dist = glm::distance(glm::vec2(eye.x, eye.z), fp);
        if (dist > 8.5f) {
            float fade = std::min(1.0f, (dist - 8.5f) / 7.0f);
            gBillboardShader.use();
            gBillboardShader.setMat4("uViewProj", vp);
            gBillboardShader.setVec3("uCamPos", eye);
            gBillboardShader.setVec3("uCenter", glm::vec3(fp.x, gWorld.floorHeight(fp.x, fp.y) + 0.05f, fp.y));
            glm::vec3 right(gCamera.Right.x, 0.0f, gCamera.Right.z);
            if (glm::length(right) < 1e-4f) right = glm::vec3(1.0f, 0, 0);
            right = glm::normalize(right);
            gBillboardShader.setVec3("uRight", right);
            gBillboardShader.setVec3("uUp", glm::vec3(0.0f, 1.0f, 0.0f));
            gBillboardShader.setVec2("uSize", 0.62f, gWorld.figureHeight);
            gBillboardShader.setInt("uTex", 0);
            gBillboardShader.setVec3("uColor", glm::vec3(0.012f, 0.011f, 0.008f));
            gBillboardShader.setFloat("uFade", fade * 0.88f);
            gBillboardShader.setVec3("uFogColor", kFogColor);
            gBillboardShader.setFloat("uFogDensity", kFogDensity);
            glEnable(GL_BLEND);
            glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
            glDepthMask(GL_FALSE);
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, gTex.figure);
            glBindVertexArray(gBillboardVao);
            glDrawArrays(GL_TRIANGLES, 0, gBillboardCount);
            glDepthMask(GL_TRUE);
            glDisable(GL_BLEND);
        }
    }

    // ---- fluorescent panels + halos (additive) ----
    if (gPanelCount > 0) {
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE);
        glDepthMask(GL_FALSE);
        gEmissiveShader.use();
        gEmissiveShader.setMat4("uViewProj", vp);
        gEmissiveShader.setVec3("uCamPos", eye);
        gEmissiveShader.setInt("uTex", 0);
        gEmissiveShader.setVec3("uTint", 1.0f, 0.96f, 0.86f);
        gEmissiveShader.setVec3("uFogColor", kFogColor);
        gEmissiveShader.setFloat("uFogDensity", kFogDensity);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, gTex.panel);
        gEmissiveShader.setFloat("uHalo", 0.0f);
        int panelCount = (int)gWorld.panels.size();
        glBindVertexArray(gPanelVao);
        for (int i = 0; i < panelCount; ++i) {
            float f = gWorld.lightFlicker(i, time);
            gEmissiveShader.setFloat("uIntensity", 1.05f * f);
            glDrawArrays(GL_TRIANGLES, i * 6, 6);
        }
        if (gHaloCount > 0) {
            gEmissiveShader.setFloat("uHalo", 1.0f);
            glBindVertexArray(gHaloVao);
            for (int i = 0; i < panelCount; ++i) {
                float f = gWorld.lightFlicker(i, time);
                gEmissiveShader.setFloat("uIntensity", 0.55f * f);
                glDrawArrays(GL_TRIANGLES, i * 6, 6);
            }
        }
        glDepthMask(GL_TRUE);
        glDisable(GL_BLEND);
    }

    // ---- post ----
    glBindFramebuffer(GL_FRAMEBUFFER, gPost.fbo);
    glViewport(0, 0, gFbW, gFbH);
    glDisable(GL_DEPTH_TEST);
    glClear(GL_COLOR_BUFFER_BIT);
    gPostShader.use();
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, gHdr.color);
    gPostShader.setInt("uScene", 0);
    gPostShader.setFloat("uTime", time);
    gPostShader.setVec2("uResolution", (float)gFbW, (float)gFbH);
    gPostShader.setFloat("uExposure", 1.45f);
    gPostShader.setFloat("uGrain", 0.035f);
    glBindVertexArray(gEmptyVao);
    glDrawArrays(GL_TRIANGLES, 0, 3);

    // HUD is composited into the same target so screenshots include it
    if (withHud) {
        gHud.begin(gFbW, gFbH);
        char line[160];
        glm::vec4 warm(0.94f, 0.88f, 0.66f, 0.98f);
        glm::vec4 dim(0.82f, 0.76f, 0.56f, 0.86f);

        // a dark plate keeps the coordinates readable over bright wallpaper
        gHud.rect(16.0f, 14.0f, 330.0f, 88.0f, glm::vec4(0.03f, 0.028f, 0.018f, 0.55f));
        gHud.text(26.0f, 24.0f, 2.0f, "BACKROOMS // LEVEL 0", warm);
        std::snprintf(line, sizeof(line), "FPS %4.1f", fps);
        gHud.text(26.0f, 56.0f, 1.7f, line, dim);
        std::snprintf(line, sizeof(line), "X %6.2f  Y %5.2f  Z %6.2f", gCamera.Position.x, gCamera.Position.y,
                      gCamera.Position.z);
        gHud.text(26.0f, 80.0f, 1.7f, line, dim);

        gHud.minimap(gWorld, glm::vec2(gCamera.Position.x, gCamera.Position.z), gCamera.Yaw, time);
        gHud.crosshair();
        gHud.end();
    }

    // ---- blit to the window ----
    glBindFramebuffer(GL_READ_FRAMEBUFFER, gPost.fbo);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
    glBlitFramebuffer(0, 0, gFbW, gFbH, 0, 0, gFbW, gFbH, GL_COLOR_BUFFER_BIT, GL_NEAREST);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glFinish();
}

// -----------------------------------------------------------------------------
// automatic viewpoint picking for screenshots
// -----------------------------------------------------------------------------

static Shot poseFacing(const World& w, const glm::vec2& target, float targetY, const std::string& path) {
    Shot s;
    s.path = path;
    int tx = (int)(target.x / World::CELL), tz = (int)(target.y / World::CELL);
    static const int dx[4] = {0, 1, 0, -1};
    static const int dz[4] = {-1, 0, 1, 0};
    int bestCell = -1;
    for (int k = 0; k < 4; ++k) {
        if (!w.canPass(tx, tz, tx + dx[k], tz + dz[k])) continue;
        bestCell = k;
        int cx = tx + dx[k], cz = tz + dz[k];
        if (w.canPass(cx, cz, cx + dx[k], cz + dz[k])) { cx += dx[k]; cz += dz[k]; }
        glm::vec2 p = w.cellCenter(cx, cz);
        glm::vec2 d = target - p;
        s.x = p.x;
        s.z = p.y;
        s.yaw = glm::degrees(std::atan2(d.y, d.x));
        float eyeY = w.floorHeight(p.x, p.y) + World::EYE_H;
        float horiz = glm::length(d);
        s.pitch = glm::degrees(std::atan2(targetY - eyeY, horiz > 0.1f ? horiz : 0.1f));
        break;
    }
    if (bestCell < 0) {
        s.x = target.x; s.z = target.y; s.yaw = 0; s.pitch = 0;
    }
    return s;
}

static int openRunLength(const World& w, int cx, int cz, int dx, int dz) {
    int len = 0;
    for (int step = 0; step < World::GW; ++step) {
        int nx = cx + dx, nz = cz + dz;
        if (!w.canPass(cx, cz, nx, nz)) break;
        cx = nx; cz = nz; ++len;
    }
    return len;
}

static std::vector<Shot> pickPoses(const World& w, int count, const std::string& dirPrefix) {
    struct Cand { Shot s; int run; int deg; int cx, cz; };
    std::vector<Cand> cands;
    static const int dirx[4] = {0, 1, 0, -1};
    static const int dirz[4] = {-1, 0, 1, 0};

    for (int z = 0; z < World::GH; ++z) {
        for (int x = 0; x < World::GW; ++x) {
            if (!w.open[x][z]) continue;
            int deg = w.passableDegree(x, z);
            if (deg < 2) continue;
            int run = 0;
            float yaw = w.spawnYaw;
            for (int k = 0; k < 4; ++k) {
                int l = openRunLength(w, x, z, dirx[k], dirz[k]);
                if (l > run) {
                    run = l;
                    yaw = glm::degrees(std::atan2((float)dirz[k], (float)dirx[k]));
                }
            }
            if (run < 3) continue;
            glm::vec2 c = w.cellCenter(x, z);
            Cand cand;
            cand.s.x = c.x;
            cand.s.z = c.y;
            cand.s.yaw = yaw;
            cand.s.pitch = 0.0f;
            cand.run = run;
            cand.deg = deg;
            cand.cx = x; cand.cz = z;
            cands.push_back(cand);
        }
    }

    std::sort(cands.begin(), cands.end(), [](const Cand& a, const Cand& b) {
        if (a.run != b.run) return a.run > b.run;
        return a.deg > b.deg;
    });

    std::vector<Shot> out;
    for (const auto& c : cands) {
        bool tooClose = false;
        for (const auto& o : out) {
            int ox = (int)(o.x / World::CELL), oz = (int)(o.z / World::CELL);
            if (std::abs(ox - c.cx) < 4 && std::abs(oz - c.cz) < 4) { tooClose = true; break; }
        }
        if (tooClose) continue;
        out.push_back(c.s);
        if ((int)out.size() >= count) break;
    }

    for (size_t i = 0; i < out.size(); ++i)
        out[i].path = dirPrefix + "\\auto" + std::to_string(i + 1) + ".bmp";
    return out;
}


// -----------------------------------------------------------------------------
// main
// -----------------------------------------------------------------------------

int main(int argc, char** argv) {
    unsigned seed = 0;
    bool infoOnly = false;
    std::vector<Shot> shots;
    float shotTime = 1.2f;
    int shotFrames = 5;
    std::string timeArg;
    std::string autoDir;
    std::string propDir;

    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        if (a == "--info") {
            infoOnly = true;
        } else if (a == "--seed" && i + 1 < argc) {
            seed = (unsigned)std::strtoul(argv[++i], nullptr, 10);
        } else if (a == "--time" && i + 1 < argc) {
            shotTime = (float)std::atof(argv[++i]);
        } else if (a == "--auto" && i + 1 < argc) {
            autoDir = argv[++i];
        } else if (a == "--props" && i + 1 < argc) {
            propDir = argv[++i];
        } else if (a == "--shot" && i + 1 < argc) {
            std::string spec = argv[++i];
            std::vector<std::string> parts;
            size_t start = 0;
            for (size_t k = 0; k <= spec.size(); ++k) {
                if (k == spec.size() || spec[k] == ',') {
                    parts.push_back(spec.substr(start, k - start));
                    start = k + 1;
                }
            }
            if (parts.size() >= 5) {
                Shot s;
                s.x = (float)std::atof(parts[0].c_str());
                s.z = (float)std::atof(parts[1].c_str());
                s.yaw = (float)std::atof(parts[2].c_str());
                s.pitch = (float)std::atof(parts[3].c_str());
                s.path = parts[4];
                shots.push_back(s);
            }
        }
    }

    if (seed == 0) seed = (unsigned)std::time(nullptr);
    gWorld.generate(seed);

    if (!autoDir.empty()) {
        auto poses = pickPoses(gWorld, 6, autoDir);
        for (const auto& p : poses) shots.push_back(p);
    }

    if (!propDir.empty()) {
        int n = 0;
        if (gWorld.hasChair)
            shots.push_back(poseFacing(gWorld, gWorld.chairPos, 0.65f,
                                       propDir + "\\prop" + std::to_string(++n) + ".bmp"));
        if (gWorld.hasFigure)
            shots.push_back(poseFacing(gWorld, gWorld.figurePos, 1.5f,
                                       propDir + "\\prop" + std::to_string(++n) + ".bmp"));
        if (gWorld.hasDoor)
            shots.push_back(poseFacing(gWorld, gWorld.doorPos, 1.1f,
                                       propDir + "\\prop" + std::to_string(++n) + ".bmp"));
    }

    if (infoOnly) {
        gWorld.printInfo();
        return 0;
    }

    glfwSetErrorCallback([](int code, const char* desc) {
        std::cout << "GLFW error " << code << ": " << desc << std::endl;
    });
    if (!glfwInit()) return 1;

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    if (!shots.empty()) glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);

    gWindow = glfwCreateWindow(1600, 900, "Backrooms // Level 0", nullptr, nullptr);
    if (!gWindow) {
        std::cout << "Failed to create GLFW window" << std::endl;
        glfwTerminate();
        return 1;
    }
    glfwMakeContextCurrent(gWindow);
    glfwSetFramebufferSizeCallback(gWindow, [](GLFWwindow*, int w, int h) {
        if (w > 0 && h > 0) recreateTargets(w, h);
    });
    glfwSetCursorPosCallback(gWindow, mouseCallback);
    glfwSetScrollCallback(gWindow, scrollCallback);
    glfwSwapInterval(1);

    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) {
        std::cout << "Failed to initialize GLAD" << std::endl;
        return 1;
    }

    glfwGetFramebufferSize(gWindow, &gFbW, &gFbH);
    recreateTargets(gFbW, gFbH);
    glGenVertexArrays(1, &gEmptyVao);

    gTex.create();
    buildMeshes();
    buildBillboardVao();

    gSceneShader.loadFromFile(resolveAsset("shaders/scene.vert").c_str(), resolveAsset("shaders/scene.frag").c_str());
    gEmissiveShader.loadFromFile(resolveAsset("shaders/emissive.vert").c_str(), resolveAsset("shaders/emissive.frag").c_str());
    gDecalShader.loadFromFile(resolveAsset("shaders/decal.vert").c_str(), resolveAsset("shaders/decal.frag").c_str());
    gBillboardShader.loadFromFile(resolveAsset("shaders/billboard.vert").c_str(), resolveAsset("shaders/billboard.frag").c_str());
    gUiShader.loadFromFile(resolveAsset("shaders/ui.vert").c_str(), resolveAsset("shaders/ui.frag").c_str());
    gPostShader.loadFromFile(resolveAsset("shaders/post.vert").c_str(), resolveAsset("shaders/post.frag").c_str());

    gHud.init(&gUiShader, gTex.glyph);

    placeCamera(gWorld.spawn.x, gWorld.spawn.y, gWorld.spawnYaw, 0.0f);

    if (!shots.empty()) {
        std::cout << "seed " << seed << std::endl;
        for (const auto& s : shots) {
            placeCamera(s.x, s.z, s.yaw, s.pitch);
            for (int f = 0; f < shotFrames; ++f) renderFrame(shotTime, true, 60.0f);
            captureFramebufferBMP(gPost.fbo, gFbW, gFbH, s.path.c_str());
            std::printf("shot %s  pos (%.2f, %.2f, %.2f) yaw %.1f pitch %.1f\n", s.path.c_str(),
                        gCamera.Position.x, gCamera.Position.y, gCamera.Position.z, gCamera.Yaw, gCamera.Pitch);
        }
        glfwDestroyWindow(gWindow);
        glfwTerminate();
        return 0;
    }

    gMouseCaptured = true;
    glfwSetInputMode(gWindow, GLFW_CURSOR, GLFW_CURSOR_DISABLED);

    double lastTime = glfwGetTime();
    double titleTimer = 0.0;
    int frameCount = 0;
    float fpsSmooth = 60.0f;

    while (!glfwWindowShouldClose(gWindow)) {
        double now = glfwGetTime();
        float dt = (float)(now - lastTime);
        lastTime = now;
        if (dt > 0.25f) dt = 0.25f;

        processInput(gWindow, dt);

        frameCount++;
        if (dt > 0.0001f) fpsSmooth = fpsSmooth * 0.92f + (1.0f / dt) * 0.08f;

        glfwGetFramebufferSize(gWindow, &gFbW, &gFbH);
        if (gFbW != gHdr.w || gFbH != gHdr.h) recreateTargets(gFbW, gFbH);

        renderFrame((float)now, true, fpsSmooth);
        glfwSwapBuffers(gWindow);
        glfwPollEvents();

        titleTimer += dt;
        if (titleTimer > 0.25) {
            titleTimer = 0.0;
            char title[200];
            std::snprintf(title, sizeof(title), "Backrooms // Level 0  |  FPS %.1f  |  X %.2f  Y %.2f  Z %.2f  |  seed %u",
                          fpsSmooth, gCamera.Position.x, gCamera.Position.y, gCamera.Position.z, seed);
            glfwSetWindowTitle(gWindow, title);
        }
    }

    gTex.destroy();
    gHdr.destroy();
    gPost.destroy();
    glfwDestroyWindow(gWindow);
    glfwTerminate();
    return 0;
}
