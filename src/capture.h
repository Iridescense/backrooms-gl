#pragma once
#include <glad/glad.h>

// Reads the bound framebuffer and writes a 24-bit BMP. The pixels come out of
// OpenGL bottom-up, which is exactly the row order BMP expects.
bool captureFramebufferBMP(unsigned int fbo, int width, int height, const char* path);
