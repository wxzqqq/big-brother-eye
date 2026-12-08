#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <windowsx.h>
#include <shellapi.h>
#include <dwmapi.h>
#include <GL/gl.h>

#include "gl_loader.h"
#include "glyph_atlas.h"
#include "shaders.h"
#include "eye_behavior.h"
#include "audio_engine.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <string>
#include <vector>
#include <algorithm>
#include <chrono>

#ifndef DWMWA_USE_IMMERSIVE_DARK_MODE
#define DWMWA_USE_IMMERSIVE_DARK_MODE 20
#endif
#ifndef DWMWA_BORDER_COLOR
#define DWMWA_BORDER_COLOR 34
#endif
#ifndef DWMWA_CAPTION_COLOR
#define DWMWA_CAPTION_COLOR 35
#endif

static constexpr UINT WM_TRAYICON = WM_APP + 1;
static constexpr UINT IDI_APP_ICON = 101;

enum MenuCmd : UINT {
    CMD_FULLSCREEN = 1001,
    CMD_BORDERLESS,
    CMD_TOPMOST,
    CMD_WIDGET,
    CMD_GHOST,
    CMD_GLOBAL_TRACK,
    CMD_AUDIO,
    CMD_FX,
    CMD_HUD,
    CMD_BLINK,
    CMD_PRESET_0,
    CMD_PRESET_1,
    CMD_PRESET_2,
    CMD_PRESET_3,
    CMD_DENSITY_FINE,
    CMD_DENSITY_HD,
    CMD_DENSITY_CLASSIC,
    CMD_DENSITY_CHUNKY,
    CMD_SHOW_WINDOW,
    CMD_QUIT
};

struct Framebuffer {
    GLuint fbo = 0;
    GLuint tex = 0;
    int width = 0;
    int height = 0;

    void Destroy() {
        if (tex) { glDeleteTextures(1, &tex); tex = 0; }
        if (fbo) { glDeleteFramebuffers(1, &fbo); fbo = 0; }
        width = height = 0;
    }

    bool EnsureSize(int w, int h, GLint filter = GL_LINEAR) {
        w = std::max(1, w);
        h = std::max(1, h);
        if (fbo && width == w && height == h) return true;
        Destroy();

        width = w;
        height = h;
        glGenFramebuffers(1, &fbo);
        glBindFramebuffer(GL_FRAMEBUFFER, fbo);

        glGenTextures(1, &tex);
        glBindTexture(GL_TEXTURE_2D, tex);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, filter);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, filter);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tex, 0);
        GLenum status = glCheckFramebufferStatus(GL_FRAMEBUFFER);
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glBindTexture(GL_TEXTURE_2D, 0);
        return status == GL_FRAMEBUFFER_COMPLETE;
    }
};

struct AppState {
    HWND hwnd = nullptr;
    HDC hdc = nullptr;
    HGLRC hglrc = nullptr;
    HICON hIcon = nullptr;
    NOTIFYICONDATAA nid = {};
    bool trayAdded = false;

    int width = 1280;
    int height = 720;

    GLuint emptyVAO = 0;
    GLuint progEye = 0;
    GLuint progAscii = 0;
    GLuint progPost = 0;
    GlyphAtlas atlas;
    Framebuffer fboScene;
    Framebuffer fboAscii;

    bool fullscreen = false;
    bool borderless = false;
    bool topmost = false;
    bool widgetMode = false;
    bool ghostMode = false;
    bool globalTracking = true;
    bool enableFX = true;
    bool showHud = true;
    int  preset = 0;
    int  densityLevel = 1;

    RECT savedWindowRect = {};
    DWORD savedWindowStyle = WS_OVERLAPPEDWINDOW;
    RECT savedPreWidgetRect = {};
    bool savedPreWidgetBorderless = false;
    bool savedPreWidgetTopmost = false;

    EyeBehavior eye;
    AudioEngine audio;
    POINT prevCursor = {0, 0};
    bool hasPrevCursor = false;
    DWORD lastInputTick = 0;
    float hudHoverAlpha = 0.72f;
    float timeSec = 0.0f;
    bool running = true;

    bool snapshotMode = false;
    std::string snapshotPath;
    float snapLookX = 0.0f;
    float snapLookY = 0.0f;
    float snapBlink = 0.0f;
    float snapAlert = 0.0f;
};

static AppState gApp;

static GLuint CompileShader(GLenum type, const char* src) {
    GLuint sh = glCreateShader(type);
    glShaderSource(sh, 1, &src, nullptr);
    glCompileShader(sh);
    GLint ok = 0;
    glGetShaderiv(sh, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[2048] = {};
        glGetShaderInfoLog(sh, sizeof(log), nullptr, log);
        if (gApp.snapshotMode) std::fprintf(stderr, "Shader error:\n%s\n", log);
        else MessageBoxA(nullptr, log, "Big Brother Eye - Shader Error", MB_OK | MB_ICONERROR);
        glDeleteShader(sh);
        return 0;
    }
    return sh;
}

static GLuint CreateProgram(const char* vertSrc, const char* fragSrc) {
    GLuint vs = CompileShader(GL_VERTEX_SHADER, vertSrc);
    GLuint fs = CompileShader(GL_FRAGMENT_SHADER, fragSrc);
    if (!vs || !fs) {
        if (vs) glDeleteShader(vs);
        if (fs) glDeleteShader(fs);
        return 0;
    }
    GLuint prog = glCreateProgram();
    glAttachShader(prog, vs);
    glAttachShader(prog, fs);
    glLinkProgram(prog);
    glDeleteShader(vs);
    glDeleteShader(fs);

    GLint ok = 0;
    glGetProgramiv(prog, GL_LINK_STATUS, &ok);
    if (!ok) {
        char log[2048] = {};
        glGetProgramInfoLog(prog, sizeof(log), nullptr, log);
        if (gApp.snapshotMode) std::fprintf(stderr, "Link error:\n%s\n", log);
        else MessageBoxA(nullptr, log, "Big Brother Eye - Link Error", MB_OK | MB_ICONERROR);
        glDeleteProgram(prog);
        return 0;
    }
    return prog;
}

static void ApplyDarkTitleBar(HWND hwnd) {
    BOOL dark = TRUE;
    DwmSetWindowAttribute(hwnd, DWMWA_USE_IMMERSIVE_DARK_MODE, &dark, sizeof(dark));
    COLORREF bg = RGB(5, 5, 5);
    COLORREF border = RGB(24, 24, 24);
    DwmSetWindowAttribute(hwnd, DWMWA_CAPTION_COLOR, &bg, sizeof(bg));
    DwmSetWindowAttribute(hwnd, DWMWA_BORDER_COLOR, &border, sizeof(border));
}

static void ApplyTopmost() {
    SetWindowPos(
        gApp.hwnd,
        (gApp.topmost || gApp.ghostMode) ? HWND_TOPMOST : HWND_NOTOPMOST,
        0, 0, 0, 0,
        SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE
    );
}

static void SetGhostMode(bool enable) {
    gApp.ghostMode = enable;
    LONG_PTR ex = GetWindowLongPtrA(gApp.hwnd, GWL_EXSTYLE);
    if (enable) {
        ex |= WS_EX_LAYERED | WS_EX_TRANSPARENT;
        SetWindowLongPtrA(gApp.hwnd, GWL_EXSTYLE, ex);
        SetLayeredWindowAttributes(gApp.hwnd, 0, 215, LWA_ALPHA);
        if (!gApp.borderless && !gApp.fullscreen) {
            gApp.borderless = true;
            SetWindowLongPtrA(gApp.hwnd, GWL_STYLE, WS_POPUP | WS_VISIBLE);
            SetWindowPos(gApp.hwnd, HWND_TOPMOST, 0, 0, 0, 0,
                         SWP_NOMOVE | SWP_NOSIZE | SWP_FRAMECHANGED);
        }
    } else {
        ex &= ~(WS_EX_TRANSPARENT | WS_EX_LAYERED);
        SetWindowLongPtrA(gApp.hwnd, GWL_EXSTYLE, ex);
    }
    ApplyTopmost();
}

static void SetBorderless(bool enable) {
    if (gApp.fullscreen) return;
    gApp.borderless = enable;
    RECT rc;
    GetWindowRect(gApp.hwnd, &rc);
    DWORD style = enable ? (WS_POPUP | WS_VISIBLE | WS_THICKFRAME) : (WS_OVERLAPPEDWINDOW | WS_VISIBLE);
    SetWindowLongPtrA(gApp.hwnd, GWL_STYLE, style);
    SetWindowPos(gApp.hwnd, nullptr, rc.left, rc.top, rc.right - rc.left, rc.bottom - rc.top,
                 SWP_NOZORDER | SWP_FRAMECHANGED);
    ApplyDarkTitleBar(gApp.hwnd);
}

static void SetFullscreen(bool enable) {
    if (enable == gApp.fullscreen) return;
    if (enable) {
        gApp.savedWindowStyle = static_cast<DWORD>(GetWindowLongPtrA(gApp.hwnd, GWL_STYLE));
        GetWindowRect(gApp.hwnd, &gApp.savedWindowRect);

        MONITORINFO mi = {};
        mi.cbSize = sizeof(mi);
        GetMonitorInfoA(MonitorFromWindow(gApp.hwnd, MONITOR_DEFAULTTONEAREST), &mi);

        SetWindowLongPtrA(gApp.hwnd, GWL_STYLE, WS_POPUP | WS_VISIBLE);
        SetWindowPos(
            gApp.hwnd, HWND_TOP,
            mi.rcMonitor.left, mi.rcMonitor.top,
            mi.rcMonitor.right - mi.rcMonitor.left,
            mi.rcMonitor.bottom - mi.rcMonitor.top,
            SWP_FRAMECHANGED | SWP_SHOWWINDOW
        );
        gApp.fullscreen = true;
    } else {
        gApp.fullscreen = false;
        DWORD style = gApp.borderless ? (WS_POPUP | WS_VISIBLE | WS_THICKFRAME) : (WS_OVERLAPPEDWINDOW | WS_VISIBLE);
        SetWindowLongPtrA(gApp.hwnd, GWL_STYLE, style);
        SetWindowPos(
            gApp.hwnd,
            (gApp.topmost || gApp.ghostMode) ? HWND_TOPMOST : HWND_NOTOPMOST,
            gApp.savedWindowRect.left,
            gApp.savedWindowRect.top,
            gApp.savedWindowRect.right - gApp.savedWindowRect.left,
            gApp.savedWindowRect.bottom - gApp.savedWindowRect.top,
            SWP_FRAMECHANGED | SWP_SHOWWINDOW
        );
        ApplyDarkTitleBar(gApp.hwnd);
    }
}

static void ToggleWidgetMode() {
    if (gApp.fullscreen) SetFullscreen(false);

    if (!gApp.widgetMode) {
        GetWindowRect(gApp.hwnd, &gApp.savedPreWidgetRect);
        gApp.savedPreWidgetBorderless = gApp.borderless;
        gApp.savedPreWidgetTopmost = gApp.topmost;

        gApp.widgetMode = true;
        gApp.topmost = true;
        SetBorderless(true);

        MONITORINFO mi = {};
        mi.cbSize = sizeof(mi);
        GetMonitorInfoA(MonitorFromWindow(gApp.hwnd, MONITOR_DEFAULTTONEAREST), &mi);
        int ww = 380;
        int wh = 235;
        int wx = mi.rcWork.right - ww - 20;
        int wy = mi.rcWork.bottom - wh - 20;
        SetWindowPos(gApp.hwnd, HWND_TOPMOST, wx, wy, ww, wh, SWP_SHOWWINDOW);
    } else {
        gApp.widgetMode = false;
        if (gApp.ghostMode) SetGhostMode(false);
        gApp.topmost = gApp.savedPreWidgetTopmost;
        SetBorderless(gApp.savedPreWidgetBorderless);
        SetWindowPos(
            gApp.hwnd,
            gApp.topmost ? HWND_TOPMOST : HWND_NOTOPMOST,
            gApp.savedPreWidgetRect.left,
            gApp.savedPreWidgetRect.top,
            gApp.savedPreWidgetRect.right - gApp.savedPreWidgetRect.left,
            gApp.savedPreWidgetRect.bottom - gApp.savedPreWidgetRect.top,
            SWP_SHOWWINDOW
        );
    }
}

static void ShowContextMenu(POINT pt) {
    HMENU hMenu = CreatePopupMenu();
    HMENU hPresetMenu = CreatePopupMenu();
    HMENU hDensityMenu = CreatePopupMenu();

    AppendMenuA(hPresetMenu, MF_STRING | (gApp.preset == 0 ? MF_CHECKED : 0), CMD_PRESET_0, "Classic Onto");
    AppendMenuA(hPresetMenu, MF_STRING | (gApp.preset == 1 ? MF_CHECKED : 0), CMD_PRESET_1, "Crimson Overdrive");
    AppendMenuA(hPresetMenu, MF_STRING | (gApp.preset == 2 ? MF_CHECKED : 0), CMD_PRESET_2, "Cold Surveillance");
    AppendMenuA(hPresetMenu, MF_STRING | (gApp.preset == 3 ? MF_CHECKED : 0), CMD_PRESET_3, "Raw ASCII");

    AppendMenuA(hDensityMenu, MF_STRING | (gApp.densityLevel == 0 ? MF_CHECKED : 0), CMD_DENSITY_FINE,    "Ultra Fine");
    AppendMenuA(hDensityMenu, MF_STRING | (gApp.densityLevel == 1 ? MF_CHECKED : 0), CMD_DENSITY_HD,      "High Definition");
    AppendMenuA(hDensityMenu, MF_STRING | (gApp.densityLevel == 2 ? MF_CHECKED : 0), CMD_DENSITY_CLASSIC, "Classic");
    AppendMenuA(hDensityMenu, MF_STRING | (gApp.densityLevel == 3 ? MF_CHECKED : 0), CMD_DENSITY_CHUNKY,  "Retro Terminal");

    AppendMenuA(hMenu, MF_STRING | (gApp.fullscreen ? MF_CHECKED : 0),     CMD_FULLSCREEN,   "Fullscreen\tF11");
    AppendMenuA(hMenu, MF_STRING | (gApp.borderless ? MF_CHECKED : 0),     CMD_BORDERLESS,   "Borderless\tB");
    AppendMenuA(hMenu, MF_STRING | (gApp.topmost ? MF_CHECKED : 0),        CMD_TOPMOST,      "Always on Top\tT");
    AppendMenuA(hMenu, MF_STRING | (gApp.widgetMode ? MF_CHECKED : 0),     CMD_WIDGET,       "Corner Widget\tW");
    AppendMenuA(hMenu, MF_STRING | (gApp.ghostMode ? MF_CHECKED : 0),      CMD_GHOST,        "Ghost Mode (Click-Through)\tG");
    AppendMenuA(hMenu, MF_SEPARATOR, 0, nullptr);
    AppendMenuA(hMenu, MF_STRING | (gApp.globalTracking ? MF_CHECKED : 0), CMD_GLOBAL_TRACK, "Global Cursor Tracking\tL");
    AppendMenuA(hMenu, MF_STRING | (gApp.audio.IsEnabled() ? MF_CHECKED : 0), CMD_AUDIO,     "Ambient Audio\tM");
    AppendMenuA(hMenu, MF_STRING | (gApp.enableFX ? MF_CHECKED : 0),       CMD_FX,           "Bloom & CRT Effects\tS");
    AppendMenuA(hMenu, MF_STRING | (gApp.showHud ? MF_CHECKED : 0),        CMD_HUD,          "Show Status HUD\tH");
    AppendMenuA(hMenu, MF_SEPARATOR, 0, nullptr);
    AppendMenuA(hMenu, MF_POPUP, reinterpret_cast<UINT_PTR>(hPresetMenu),  "Visual Preset (P)");
    AppendMenuA(hMenu, MF_POPUP, reinterpret_cast<UINT_PTR>(hDensityMenu), "ASCII Density (+/-)");
    AppendMenuA(hMenu, MF_STRING, CMD_BLINK, "Blink\tSpace");
    AppendMenuA(hMenu, MF_SEPARATOR, 0, nullptr);
    AppendMenuA(hMenu, MF_STRING, CMD_QUIT, "Quit\tAlt+F4");

    SetForegroundWindow(gApp.hwnd);
    TrackPopupMenu(hMenu, TPM_RIGHTBUTTON | TPM_LEFTALIGN, pt.x, pt.y, 0, gApp.hwnd, nullptr);
    PostMessageA(gApp.hwnd, WM_NULL, 0, 0);
    DestroyMenu(hMenu);
}

static void HandleCommand(UINT cmd) {
    switch (cmd) {
        case CMD_FULLSCREEN:      SetFullscreen(!gApp.fullscreen); break;
        case CMD_BORDERLESS:      SetBorderless(!gApp.borderless); break;
        case CMD_TOPMOST:         gApp.topmost = !gApp.topmost; ApplyTopmost(); break;
        case CMD_WIDGET:          ToggleWidgetMode(); break;
        case CMD_GHOST:           SetGhostMode(!gApp.ghostMode); break;
        case CMD_GLOBAL_TRACK:    gApp.globalTracking = !gApp.globalTracking; break;
        case CMD_AUDIO:           gApp.audio.Toggle(); break;
        case CMD_FX:              gApp.enableFX = !gApp.enableFX; break;
        case CMD_HUD:             gApp.showHud = !gApp.showHud; break;
        case CMD_BLINK:           gApp.eye.TriggerBlink(false); break;
        case CMD_PRESET_0:        gApp.preset = 0; break;
        case CMD_PRESET_1:        gApp.preset = 1; break;
        case CMD_PRESET_2:        gApp.preset = 2; break;
        case CMD_PRESET_3:        gApp.preset = 3; break;
        case CMD_DENSITY_FINE:    gApp.densityLevel = 0; break;
        case CMD_DENSITY_HD:      gApp.densityLevel = 1; break;
        case CMD_DENSITY_CLASSIC: gApp.densityLevel = 2; break;
        case CMD_DENSITY_CHUNKY:  gApp.densityLevel = 3; break;
        case CMD_SHOW_WINDOW:
            if (gApp.ghostMode) SetGhostMode(false);
            ShowWindow(gApp.hwnd, SW_RESTORE);
            SetForegroundWindow(gApp.hwnd);
            break;
        case CMD_QUIT:
            gApp.running = false;
            PostQuitMessage(0);
            break;
    }
}

static bool SaveFramebufferBMP(const std::string& path, int w, int h) {
    std::vector<unsigned char> rgba(static_cast<size_t>(w) * h * 4);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());

    int rowStride = (w * 3 + 3) & ~3;
    int imgSize = rowStride * h;

    BITMAPFILEHEADER bfh = {};
    bfh.bfType = 0x4D42;
    bfh.bfOffBits = sizeof(BITMAPFILEHEADER) + sizeof(BITMAPINFOHEADER);
    bfh.bfSize = bfh.bfOffBits + imgSize;

    BITMAPINFOHEADER bih = {};
    bih.biSize = sizeof(BITMAPINFOHEADER);
    bih.biWidth = w;
    bih.biHeight = h;
    bih.biPlanes = 1;
    bih.biBitCount = 24;
    bih.biCompression = BI_RGB;
    bih.biSizeImage = imgSize;

    FILE* fp = std::fopen(path.c_str(), "wb");
    if (!fp) return false;
    std::fwrite(&bfh, sizeof(bfh), 1, fp);
    std::fwrite(&bih, sizeof(bih), 1, fp);

    std::vector<unsigned char> row(rowStride, 0);
    for (int y = 0; y < h; ++y) {
        const unsigned char* src = &rgba[static_cast<size_t>(y) * w * 4];
        for (int x = 0; x < w; ++x) {
            row[x * 3 + 0] = src[x * 4 + 2];
            row[x * 3 + 1] = src[x * 4 + 1];
            row[x * 3 + 2] = src[x * 4 + 0];
        }
        std::fwrite(row.data(), rowStride, 1, fp);
    }
    std::fclose(fp);
    return true;
}

static void RenderFrame() {
    if (gApp.width <= 0 || gApp.height <= 0) return;

    float scaleFactor = std::clamp(std::min(gApp.width / 1280.0f, gApp.height / 720.0f), 0.45f, 2.2f);
    static const float baseCellW[4] = { 4.8f, 6.2f, 7.8f, 10.6f };
    float cellW = std::max(4.0f, baseCellW[std::clamp(gApp.densityLevel, 0, 3)] * std::pow(scaleFactor, 0.45f));
    float cellH = cellW * 1.72f;

    int sceneW = std::clamp(static_cast<int>((gApp.width / cellW) * 2.0f), 160, gApp.width);
    int sceneH = std::clamp(static_cast<int>((gApp.height / cellH) * 2.0f), 90, gApp.height);

    gApp.fboScene.EnsureSize(sceneW, sceneH, GL_LINEAR);
    gApp.fboAscii.EnsureSize(gApp.width, gApp.height, GL_LINEAR);

    const EyeState& es = gApp.eye.State();
    float lookX = gApp.snapshotMode ? gApp.snapLookX : es.lookX;
    float lookY = gApp.snapshotMode ? gApp.snapLookY : es.lookY;
    float blink = gApp.snapshotMode ? gApp.snapBlink : es.blink;
    float alert = gApp.snapshotMode ? gApp.snapAlert : es.alert;
    float squint = gApp.snapshotMode ? 0.0f : es.squint;
    float pupil = gApp.snapshotMode ? 0.40f : es.pupilDilation;
    float glitch = gApp.snapshotMode ? 0.0f : es.glitch;

    glBindVertexArray(gApp.emptyVAO);

    glBindFramebuffer(GL_FRAMEBUFFER, gApp.fboScene.fbo);
    glViewport(0, 0, sceneW, sceneH);
    glUseProgram(gApp.progEye);
    glUniform2f(glGetUniformLocation(gApp.progEye, "uResolution"), static_cast<float>(gApp.width), static_cast<float>(gApp.height));
    glUniform1f(glGetUniformLocation(gApp.progEye, "uTime"), gApp.timeSec);
    glUniform2f(glGetUniformLocation(gApp.progEye, "uLook"), lookX, lookY);
    glUniform1f(glGetUniformLocation(gApp.progEye, "uBlink"), blink);
    glUniform1f(glGetUniformLocation(gApp.progEye, "uSquint"), squint);
    glUniform1f(glGetUniformLocation(gApp.progEye, "uPupilDilation"), pupil);
    glUniform1f(glGetUniformLocation(gApp.progEye, "uAlert"), alert);
    glUniform1f(glGetUniformLocation(gApp.progEye, "uPreset"), static_cast<float>(gApp.preset));
    glDrawArrays(GL_TRIANGLES, 0, 3);

    glBindFramebuffer(GL_FRAMEBUFFER, gApp.fboAscii.fbo);
    glViewport(0, 0, gApp.width, gApp.height);
    glUseProgram(gApp.progAscii);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, gApp.fboScene.tex);
    glUniform1i(glGetUniformLocation(gApp.progAscii, "uSceneTex"), 0);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, gApp.atlas.textureId);
    glUniform1i(glGetUniformLocation(gApp.progAscii, "uGlyphAtlas"), 1);

    glUniform2f(glGetUniformLocation(gApp.progAscii, "uResolution"), static_cast<float>(gApp.width), static_cast<float>(gApp.height));
    glUniform2f(glGetUniformLocation(gApp.progAscii, "uCellSize"), cellW, cellH);
    glUniform1f(glGetUniformLocation(gApp.progAscii, "uTime"), gApp.timeSec);
    glUniform1f(glGetUniformLocation(gApp.progAscii, "uAlert"), alert);
    glUniform1f(glGetUniformLocation(gApp.progAscii, "uGlitch"), glitch);
    glDrawArrays(GL_TRIANGLES, 0, 3);

    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, gApp.width, gApp.height);
    glUseProgram(gApp.progPost);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, gApp.fboAscii.tex);
    glUniform1i(glGetUniformLocation(gApp.progPost, "uAsciiTex"), 0);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, gApp.atlas.textureId);
    glUniform1i(glGetUniformLocation(gApp.progPost, "uGlyphAtlas"), 1);

    glUniform2f(glGetUniformLocation(gApp.progPost, "uResolution"), static_cast<float>(gApp.width), static_cast<float>(gApp.height));
    glUniform1f(glGetUniformLocation(gApp.progPost, "uTime"), gApp.timeSec);
    glUniform1f(glGetUniformLocation(gApp.progPost, "uEnableFX"), gApp.enableFX ? 1.0f : 0.0f);
    glUniform1f(glGetUniformLocation(gApp.progPost, "uAlert"), alert);
    glUniform1f(glGetUniformLocation(gApp.progPost, "uPreset"), static_cast<float>(gApp.preset));
    glUniform1i(glGetUniformLocation(gApp.progPost, "uShowHud"), gApp.showHud ? 1 : 0);
    glUniform1f(glGetUniformLocation(gApp.progPost, "uHudAlpha"), gApp.hudHoverAlpha);

    const char* tag = gApp.eye.StatusTag();
    int len = std::min(static_cast<int>(std::strlen(tag)), 64);
    glUniform1i(glGetUniformLocation(gApp.progPost, "uHudLen"), len);
    for (int i = 0; i < len; ++i) {
        char uname[32];
        std::snprintf(uname, sizeof(uname), "uHudChars[%d]", i);
        glUniform1i(glGetUniformLocation(gApp.progPost, uname), static_cast<int>(static_cast<unsigned char>(tag[i])));
    }

    glDrawArrays(GL_TRIANGLES, 0, 3);
    glBindVertexArray(0);

    SwapBuffers(gApp.hdc);
}

static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_SIZE:
            gApp.width = LOWORD(lParam);
            gApp.height = HIWORD(lParam);
            return 0;

        case WM_ERASEBKGND:
            return 1;

        case WM_NCHITTEST: {
            if (gApp.borderless && !gApp.fullscreen && !gApp.ghostMode) {
                POINT pt = { GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
                RECT rc;
                GetWindowRect(hwnd, &rc);
                const int grip = 8;
                bool left   = pt.x < rc.left + grip;
                bool right  = pt.x >= rc.right - grip;
                bool top    = pt.y < rc.top + grip;
                bool bottom = pt.y >= rc.bottom - grip;

                if (top && left)     return HTTOPLEFT;
                if (top && right)    return HTTOPRIGHT;
                if (bottom && left)  return HTBOTTOMLEFT;
                if (bottom && right) return HTBOTTOMRIGHT;
                if (left)            return HTLEFT;
                if (right)           return HTRIGHT;
                if (top)             return HTTOP;
                if (bottom)          return HTBOTTOM;
                return HTCLIENT;
            }
            break;
        }

        case WM_LBUTTONDOWN:
            if (gApp.borderless && !gApp.fullscreen) {
                ReleaseCapture();
                SendMessageA(hwnd, WM_NCLBUTTONDOWN, HTCAPTION, 0);
                return 0;
            }
            gApp.eye.TriggerStartle();
            gApp.eye.TriggerBlink(false);
            return 0;

        case WM_LBUTTONDBLCLK:
            SetFullscreen(!gApp.fullscreen);
            return 0;

        case WM_RBUTTONUP: {
            POINT pt;
            GetCursorPos(&pt);
            ShowContextMenu(pt);
            return 0;
        }

        case WM_COMMAND:
            HandleCommand(LOWORD(wParam));
            return 0;

        case WM_TRAYICON:
            if (lParam == WM_RBUTTONUP) {
                POINT pt;
                GetCursorPos(&pt);
                ShowContextMenu(pt);
            } else if (lParam == WM_LBUTTONDBLCLK || lParam == WM_LBUTTONUP) {
                HandleCommand(CMD_SHOW_WINDOW);
            }
            return 0;

        case WM_KEYDOWN:
            switch (wParam) {
                case VK_F11: SetFullscreen(!gApp.fullscreen); break;
                case VK_ESCAPE:
                    if (gApp.fullscreen) SetFullscreen(false);
                    else if (gApp.ghostMode) SetGhostMode(false);
                    break;
                case 'B': SetBorderless(!gApp.borderless); break;
                case 'T': gApp.topmost = !gApp.topmost; ApplyTopmost(); break;
                case 'W': ToggleWidgetMode(); break;
                case 'G': SetGhostMode(!gApp.ghostMode); break;
                case 'L': gApp.globalTracking = !gApp.globalTracking; break;
                case 'M': gApp.audio.Toggle(); break;
                case 'S': gApp.enableFX = !gApp.enableFX; break;
                case 'H': gApp.showHud = !gApp.showHud; break;
                case 'P': gApp.preset = (gApp.preset + 1) % 4; break;
                case VK_SPACE: gApp.eye.TriggerBlink(false); break;
                case VK_OEM_PLUS:
                case VK_ADD:
                    gApp.densityLevel = std::max(0, gApp.densityLevel - 1);
                    break;
                case VK_OEM_MINUS:
                case VK_SUBTRACT:
                    gApp.densityLevel = std::min(3, gApp.densityLevel + 1);
                    break;
            }
            return 0;

        case WM_DESTROY:
            gApp.running = false;
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcA(hwnd, msg, wParam, lParam);
}

static void EnablePerMonitorDPI() {
    HMODULE user32 = GetModuleHandleA("user32.dll");
    if (user32) {
        using SetDpiFn = BOOL(WINAPI*)(DPI_AWARENESS_CONTEXT);
        auto fn = reinterpret_cast<SetDpiFn>(reinterpret_cast<void*>(GetProcAddress(user32, "SetProcessDpiAwarenessContext")));
        if (fn) {
            fn(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
            return;
        }
    }
    SetProcessDPIAware();
}

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE, LPSTR, int nCmdShow) {
    EnablePerMonitorDPI();

    int argc = __argc;
    char** argv = __argv;
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--snapshot") == 0 && i + 1 < argc) {
            gApp.snapshotMode = true;
            gApp.snapshotPath = argv[++i];
            if (i + 1 < argc) gApp.snapLookX = static_cast<float>(std::atof(argv[++i]));
            if (i + 1 < argc) gApp.snapLookY = static_cast<float>(std::atof(argv[++i]));
            if (i + 1 < argc) gApp.snapBlink = static_cast<float>(std::atof(argv[++i]));
            if (i + 1 < argc) gApp.snapAlert = static_cast<float>(std::atof(argv[++i]));
        }
    }

    gApp.hIcon = LoadIconA(hInstance, MAKEINTRESOURCEA(IDI_APP_ICON));
    if (!gApp.hIcon) gApp.hIcon = LoadIconA(nullptr, IDI_APPLICATION);

    WNDCLASSEXA wc = {};
    wc.cbSize = sizeof(wc);
    wc.style = CS_OWNDC | CS_DBLCLKS | CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInstance;
    wc.hIcon = gApp.hIcon;
    wc.hIconSm = gApp.hIcon;
    wc.hCursor = LoadCursorA(nullptr, IDC_ARROW);
    wc.hbrBackground = static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH));
    wc.lpszClassName = "BigBrotherEyeWndClass";
    RegisterClassExA(&wc);

    int screenW = GetSystemMetrics(SM_CXSCREEN);
    int screenH = GetSystemMetrics(SM_CYSCREEN);
    int initW = gApp.snapshotMode ? 1280 : std::min(1280, screenW - 120);
    int initH = gApp.snapshotMode ? 720  : std::min(740, screenH - 120);
    int posX = (screenW - initW) / 2;
    int posY = (screenH - initH) / 2;

    DWORD winStyle = gApp.snapshotMode ? WS_POPUP : WS_OVERLAPPEDWINDOW;
    gApp.hwnd = CreateWindowExA(
        0, wc.lpszClassName, "BIG BROTHER // WATCHING", winStyle,
        posX, posY, initW, initH, nullptr, nullptr, hInstance, nullptr
    );
    if (!gApp.hwnd) return 1;

    ApplyDarkTitleBar(gApp.hwnd);

    gApp.hdc = GetDC(gApp.hwnd);
    gApp.hglrc = CreateModernGLContext(gApp.hdc);
    if (!gApp.hglrc || !LoadGLFunctions()) {
        MessageBoxA(gApp.hwnd, "Failed to initialize OpenGL 3.3.\nPlease check your graphics drivers.",
                    "Big Brother Eye", MB_OK | MB_ICONERROR);
        return 1;
    }

    if (wglSwapIntervalEXT) wglSwapIntervalEXT(gApp.snapshotMode ? 0 : 1);

    glGenVertexArrays(1, &gApp.emptyVAO);
    if (!CreateGlyphAtlas(gApp.atlas)) {
        MessageBoxA(gApp.hwnd, "Failed to create ASCII glyph atlas.", "Big Brother Eye", MB_OK | MB_ICONERROR);
        return 1;
    }

    gApp.progEye   = CreateProgram(FULLSCREEN_VERT_SHADER, EYE_FRAG_SHADER);
    gApp.progAscii = CreateProgram(FULLSCREEN_VERT_SHADER, ASCII_FRAG_SHADER);
    gApp.progPost  = CreateProgram(FULLSCREEN_VERT_SHADER, POST_FRAG_SHADER);
    if (!gApp.progEye || !gApp.progAscii || !gApp.progPost) return 1;

    RECT rcClient;
    GetClientRect(gApp.hwnd, &rcClient);
    gApp.width = std::max(1, static_cast<int>(rcClient.right - rcClient.left));
    gApp.height = std::max(1, static_cast<int>(rcClient.bottom - rcClient.top));

    if (gApp.snapshotMode) {
        gApp.timeSec = 1.6f;
        for (int i = 0; i < 3; ++i) {
            RenderFrame();
            glFinish();
        }
        bool ok = SaveFramebufferBMP(gApp.snapshotPath, gApp.width, gApp.height);
        gApp.fboScene.Destroy();
        gApp.fboAscii.Destroy();
        DestroyGlyphAtlas(gApp.atlas);
        wglMakeCurrent(nullptr, nullptr);
        wglDeleteContext(gApp.hglrc);
        ReleaseDC(gApp.hwnd, gApp.hdc);
        DestroyWindow(gApp.hwnd);
        return ok ? 0 : 2;
    }

    gApp.nid.cbSize = sizeof(gApp.nid);
    gApp.nid.hWnd = gApp.hwnd;
    gApp.nid.uID = 1;
    gApp.nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
    gApp.nid.uCallbackMessage = WM_TRAYICON;
    gApp.nid.hIcon = gApp.hIcon;
    std::strcpy(gApp.nid.szTip, "BIG BROTHER // WATCHING (Right-click for options)");
    gApp.trayAdded = (Shell_NotifyIconA(NIM_ADD, &gApp.nid) != FALSE);

    ShowWindow(gApp.hwnd, nCmdShow);
    UpdateWindow(gApp.hwnd);

    auto prevTime = std::chrono::steady_clock::now();

    MSG msg = {};
    while (gApp.running) {
        while (PeekMessageA(&msg, nullptr, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) {
                gApp.running = false;
                break;
            }
            TranslateMessage(&msg);
            DispatchMessageA(&msg);
        }
        if (!gApp.running) break;

        if (IsIconic(gApp.hwnd)) {
            Sleep(50);
            prevTime = std::chrono::steady_clock::now();
            continue;
        }

        auto now = std::chrono::steady_clock::now();
        float dt = std::clamp(std::chrono::duration<float>(now - prevTime).count(), 0.0005f, 0.05f);
        prevTime = now;
        gApp.timeSec += dt;

        POINT cursorPt = {0, 0};
        GetCursorPos(&cursorPt);

        RECT winRect = {};
        GetWindowRect(gApp.hwnd, &winRect);
        float centerX = (winRect.left + winRect.right) * 0.5f;
        float centerY = (winRect.top + winRect.bottom) * 0.5f;

        bool cursorOverWindow = (cursorPt.x >= winRect.left && cursorPt.x <= winRect.right &&
                                 cursorPt.y >= winRect.top  && cursorPt.y <= winRect.bottom);

        float normW = gApp.globalTracking
            ? std::max(400.0f, static_cast<float>(GetSystemMetrics(SM_CXSCREEN)) * 0.45f)
            : std::max(200.0f, static_cast<float>(winRect.right - winRect.left) * 0.45f);
        float normH = gApp.globalTracking
            ? std::max(300.0f, static_cast<float>(GetSystemMetrics(SM_CYSCREEN)) * 0.45f)
            : std::max(150.0f, static_cast<float>(winRect.bottom - winRect.top) * 0.45f);

        float targetX = 0.0f;
        float targetY = 0.0f;
        if (gApp.globalTracking || cursorOverWindow) {
            targetX = (cursorPt.x - centerX) / normW;
            targetY = -(cursorPt.y - centerY) / normH;
        }

        float cursorSpeed = 0.0f;
        if (gApp.hasPrevCursor) {
            float dx = static_cast<float>(cursorPt.x - gApp.prevCursor.x) / std::max(1.0f, normW);
            float dy = static_cast<float>(cursorPt.y - gApp.prevCursor.y) / std::max(1.0f, normH);
            cursorSpeed = std::sqrt(dx * dx + dy * dy) / dt;
        }
        gApp.prevCursor = cursorPt;
        gApp.hasPrevCursor = true;

        LASTINPUTINFO lii = {};
        lii.cbSize = sizeof(lii);
        float idleSec = 0.0f;
        bool activityPulse = false;
        if (GetLastInputInfo(&lii)) {
            DWORD nowTick = GetTickCount();
            idleSec = static_cast<float>(nowTick - lii.dwTime) / 1000.0f;
            if (gApp.lastInputTick != 0 && lii.dwTime != gApp.lastInputTick && cursorSpeed < 0.05f) {
                activityPulse = true;
            }
            gApp.lastInputTick = lii.dwTime;
        }

        float targetHudAlpha = (cursorOverWindow && cursorPt.y > winRect.bottom - 90) ? 0.96f : 0.62f;
        gApp.hudHoverAlpha += (targetHudAlpha - gApp.hudHoverAlpha) * std::min(1.0f, dt * 8.0f);

        gApp.eye.Update(dt, targetX, targetY, cursorSpeed, idleSec, cursorOverWindow, activityPulse);

        const EyeState& es = gApp.eye.State();
        gApp.audio.SetTension(es.alert);
        if (es.justBlinked) gApp.audio.TriggerBlinkSound();

        RenderFrame();
    }

    gApp.audio.SetEnabled(false);
    if (gApp.trayAdded) Shell_NotifyIconA(NIM_DELETE, &gApp.nid);
    gApp.fboScene.Destroy();
    gApp.fboAscii.Destroy();
    DestroyGlyphAtlas(gApp.atlas);
    if (gApp.progEye)   glDeleteProgram(gApp.progEye);
    if (gApp.progAscii) glDeleteProgram(gApp.progAscii);
    if (gApp.progPost)  glDeleteProgram(gApp.progPost);
    if (gApp.emptyVAO)  glDeleteVertexArrays(1, &gApp.emptyVAO);

    wglMakeCurrent(nullptr, nullptr);
    wglDeleteContext(gApp.hglrc);
    ReleaseDC(gApp.hwnd, gApp.hdc);
    DestroyWindow(gApp.hwnd);
    return 0;
}
