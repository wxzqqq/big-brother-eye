#include "glyph_atlas.h"
#include "gl_loader.h"
#include <vector>
#include <cstring>
#include <algorithm>

bool CreateGlyphAtlas(GlyphAtlas& atlas) {
    const int texW = atlas.cellW * atlas.cols;
    const int texH = atlas.cellH * atlas.rows;

    BITMAPINFO bmi = {};
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = texW;
    bmi.bmiHeader.biHeight = -texH;
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;

    void* bits = nullptr;
    HDC memDC = CreateCompatibleDC(nullptr);
    if (!memDC) return false;

    HBITMAP hBmp = CreateDIBSection(memDC, &bmi, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (!hBmp || !bits) {
        DeleteDC(memDC);
        return false;
    }

    HGDIOBJ oldBmp = SelectObject(memDC, hBmp);
    std::memset(bits, 0, static_cast<size_t>(texW) * texH * 4);

    const char* fonts[] = { "Consolas", "Cascadia Mono", "Lucida Console", "Courier New" };
    HFONT hFont = nullptr;
    for (const char* face : fonts) {
        hFont = CreateFontA(
            -46, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
            ANSI_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS,
            ANTIALIASED_QUALITY, FIXED_PITCH | FF_MODERN, face
        );
        if (hFont) {
            HGDIOBJ prev = SelectObject(memDC, hFont);
            char actual[64] = {};
            GetTextFaceA(memDC, sizeof(actual), actual);
            SelectObject(memDC, prev);
            if (_stricmp(actual, face) == 0) break;
            DeleteObject(hFont);
            hFont = nullptr;
        }
    }

    if (!hFont) hFont = static_cast<HFONT>(GetStockObject(ANSI_FIXED_FONT));

    HGDIOBJ oldFont = SelectObject(memDC, hFont);
    SetBkMode(memDC, TRANSPARENT);
    SetTextColor(memDC, RGB(255, 255, 255));

    for (int i = 0; i < 96; ++i) {
        char ch = static_cast<char>(32 + i);
        int col = i % atlas.cols;
        int row = i / atlas.cols;
        RECT rc = {
            col * atlas.cellW,
            row * atlas.cellH,
            (col + 1) * atlas.cellW,
            (row + 1) * atlas.cellH
        };
        DrawTextA(memDC, &ch, 1, &rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    }

    GdiFlush();

    std::vector<unsigned char> texData(static_cast<size_t>(texW) * texH * 4);
    const unsigned char* src = static_cast<const unsigned char*>(bits);
    for (int p = 0; p < texW * texH; ++p) {
        unsigned char lum = std::max({src[p * 4 + 0], src[p * 4 + 1], src[p * 4 + 2]});
        float f = std::min(1.0f, (lum / 255.0f) * 1.12f);
        unsigned char out = static_cast<unsigned char>(f * 255.0f);
        texData[p * 4 + 0] = out;
        texData[p * 4 + 1] = out;
        texData[p * 4 + 2] = out;
        texData[p * 4 + 3] = 255;
    }

    SelectObject(memDC, oldFont);
    if (hFont != GetStockObject(ANSI_FIXED_FONT)) DeleteObject(hFont);
    SelectObject(memDC, oldBmp);
    DeleteObject(hBmp);
    DeleteDC(memDC);

    glGenTextures(1, &atlas.textureId);
    glBindTexture(GL_TEXTURE_2D, atlas.textureId);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, texW, texH, 0, GL_RGBA, GL_UNSIGNED_BYTE, texData.data());
    glGenerateMipmap(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, 0);

    return atlas.textureId != 0;
}

void DestroyGlyphAtlas(GlyphAtlas& atlas) {
    if (atlas.textureId) {
        glDeleteTextures(1, &atlas.textureId);
        atlas.textureId = 0;
    }
}
