#pragma once
#include <glad/glad.h>
#include <glm/glm.hpp>

#include "Shader.h"
#include "world.h"

class Hud {
public:
    Shader* shader = nullptr;
    GLuint vao = 0, vbo = 0;
    GLuint glyphTexture = 0;
    int width = 0, height = 0;

    void init(Shader* uiShader, GLuint glyphTex);
    void begin(int fbWidth, int fbHeight);
    void end();

    void rect(float x, float y, float w, float h, const glm::vec4& color);
    void text(float x, float y, float scale, const std::string& s, const glm::vec4& color);
    void minimap(const World& world, const glm::vec2& player, float yaw, float time);
    void crosshair();
};
