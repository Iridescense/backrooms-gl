#pragma once
#include <glad/glad.h>

class Textures {
public:
    GLuint wallpaper = 0;
    GLuint carpet = 0;
    GLuint ceiling = 0;
    GLuint wood = 0;
    GLuint panel = 0;
    GLuint footprint = 0;
    GLuint door = 0;
    GLuint figure = 0;
    GLuint glyph = 0;

    void create();
    void destroy();
};
