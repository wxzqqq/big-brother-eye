#pragma once

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <GL/gl.h>

struct GlyphAtlas {
    GLuint textureId = 0;
    int cellW = 32;
    int cellH = 56;
    int cols = 16;
    int rows = 6;
};

bool CreateGlyphAtlas(GlyphAtlas& atlas);
void DestroyGlyphAtlas(GlyphAtlas& atlas);
