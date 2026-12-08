#include "gl_loader.h"

PFNGLCREATESHADERPROC             glCreateShader = nullptr;
PFNGLSHADERSOURCEPROC             glShaderSource = nullptr;
PFNGLCOMPILESHADERPROC            glCompileShader = nullptr;
PFNGLGETSHADERIVPROC              glGetShaderiv = nullptr;
PFNGLGETSHADERINFOLOGPROC         glGetShaderInfoLog = nullptr;
PFNGLDELETESHADERPROC             glDeleteShader = nullptr;

PFNGLCREATEPROGRAMPROC            glCreateProgram = nullptr;
PFNGLATTACHSHADERPROC             glAttachShader = nullptr;
PFNGLLINKPROGRAMPROC              glLinkProgram = nullptr;
PFNGLGETPROGRAMIVPROC             glGetProgramiv = nullptr;
PFNGLGETPROGRAMINFOLOGPROC        glGetProgramInfoLog = nullptr;
PFNGLUSEPROGRAMPROC               glUseProgram = nullptr;
PFNGLDELETEPROGRAMPROC            glDeleteProgram = nullptr;

PFNGLGETUNIFORMLOCATIONPROC       glGetUniformLocation = nullptr;
PFNGLUNIFORM1IPROC                glUniform1i = nullptr;
PFNGLUNIFORM1FPROC                glUniform1f = nullptr;
PFNGLUNIFORM2FPROC                glUniform2f = nullptr;
PFNGLUNIFORM3FPROC                glUniform3f = nullptr;
PFNGLUNIFORM4FPROC                glUniform4f = nullptr;

PFNGLGENVERTEXARRAYSPROC          glGenVertexArrays = nullptr;
PFNGLBINDVERTEXARRAYPROC          glBindVertexArray = nullptr;
PFNGLDELETEVERTEXARRAYSPROC       glDeleteVertexArrays = nullptr;

PFNGLGENFRAMEBUFFERSPROC          glGenFramebuffers = nullptr;
PFNGLBINDFRAMEBUFFERPROC          glBindFramebuffer = nullptr;
PFNGLFRAMEBUFFERTEXTURE2DPROC     glFramebufferTexture2D = nullptr;
PFNGLCHECKFRAMEBUFFERSTATUSPROC   glCheckFramebufferStatus = nullptr;
PFNGLDELETEFRAMEBUFFERSPROC       glDeleteFramebuffers = nullptr;

PFNGLACTIVETEXTUREPROC            glActiveTexture = nullptr;
PFNGLGENERATEMIPMAPPROC           glGenerateMipmap = nullptr;

PFNWGLCREATECONTEXTATTRIBSARBPROC wglCreateContextAttribsARB = nullptr;
PFNWGLSWAPINTERVALEXTPROC         wglSwapIntervalEXT = nullptr;

static void* GetGLProc(const char* name) {
    void* p = reinterpret_cast<void*>(wglGetProcAddress(name));
    if (p == nullptr || p == reinterpret_cast<void*>(0x1) ||
        p == reinterpret_cast<void*>(0x2) || p == reinterpret_cast<void*>(0x3) ||
        p == reinterpret_cast<void*>(-1)) {
        HMODULE mod = GetModuleHandleA("opengl32.dll");
        if (mod) p = reinterpret_cast<void*>(GetProcAddress(mod, name));
    }
    return p;
}

#define LOAD_GL(type, name) \
    name = reinterpret_cast<type>(GetGLProc(#name)); \
    if (!name) return false;

bool LoadGLFunctions() {
    LOAD_GL(PFNGLCREATESHADERPROC, glCreateShader);
    LOAD_GL(PFNGLSHADERSOURCEPROC, glShaderSource);
    LOAD_GL(PFNGLCOMPILESHADERPROC, glCompileShader);
    LOAD_GL(PFNGLGETSHADERIVPROC, glGetShaderiv);
    LOAD_GL(PFNGLGETSHADERINFOLOGPROC, glGetShaderInfoLog);
    LOAD_GL(PFNGLDELETESHADERPROC, glDeleteShader);

    LOAD_GL(PFNGLCREATEPROGRAMPROC, glCreateProgram);
    LOAD_GL(PFNGLATTACHSHADERPROC, glAttachShader);
    LOAD_GL(PFNGLLINKPROGRAMPROC, glLinkProgram);
    LOAD_GL(PFNGLGETPROGRAMIVPROC, glGetProgramiv);
    LOAD_GL(PFNGLGETPROGRAMINFOLOGPROC, glGetProgramInfoLog);
    LOAD_GL(PFNGLUSEPROGRAMPROC, glUseProgram);
    LOAD_GL(PFNGLDELETEPROGRAMPROC, glDeleteProgram);

    LOAD_GL(PFNGLGETUNIFORMLOCATIONPROC, glGetUniformLocation);
    LOAD_GL(PFNGLUNIFORM1IPROC, glUniform1i);
    LOAD_GL(PFNGLUNIFORM1FPROC, glUniform1f);
    LOAD_GL(PFNGLUNIFORM2FPROC, glUniform2f);
    LOAD_GL(PFNGLUNIFORM3FPROC, glUniform3f);
    LOAD_GL(PFNGLUNIFORM4FPROC, glUniform4f);

    LOAD_GL(PFNGLGENVERTEXARRAYSPROC, glGenVertexArrays);
    LOAD_GL(PFNGLBINDVERTEXARRAYPROC, glBindVertexArray);
    LOAD_GL(PFNGLDELETEVERTEXARRAYSPROC, glDeleteVertexArrays);

    LOAD_GL(PFNGLGENFRAMEBUFFERSPROC, glGenFramebuffers);
    LOAD_GL(PFNGLBINDFRAMEBUFFERPROC, glBindFramebuffer);
    LOAD_GL(PFNGLFRAMEBUFFERTEXTURE2DPROC, glFramebufferTexture2D);
    LOAD_GL(PFNGLCHECKFRAMEBUFFERSTATUSPROC, glCheckFramebufferStatus);
    LOAD_GL(PFNGLDELETEFRAMEBUFFERSPROC, glDeleteFramebuffers);

    LOAD_GL(PFNGLACTIVETEXTUREPROC, glActiveTexture);
    LOAD_GL(PFNGLGENERATEMIPMAPPROC, glGenerateMipmap);

    wglSwapIntervalEXT = reinterpret_cast<PFNWGLSWAPINTERVALEXTPROC>(GetGLProc("wglSwapIntervalEXT"));
    return true;
}

HGLRC CreateModernGLContext(HDC hdc) {
    PIXELFORMATDESCRIPTOR pfd = {};
    pfd.nSize = sizeof(pfd);
    pfd.nVersion = 1;
    pfd.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER;
    pfd.iPixelType = PFD_TYPE_RGBA;
    pfd.cColorBits = 32;
    pfd.cDepthBits = 24;
    pfd.cStencilBits = 8;
    pfd.iLayerType = PFD_MAIN_PLANE;

    int pf = ChoosePixelFormat(hdc, &pfd);
    if (!pf || !SetPixelFormat(hdc, pf, &pfd)) return nullptr;

    HGLRC tempCtx = wglCreateContext(hdc);
    if (!tempCtx) return nullptr;
    if (!wglMakeCurrent(hdc, tempCtx)) {
        wglDeleteContext(tempCtx);
        return nullptr;
    }

    wglCreateContextAttribsARB = reinterpret_cast<PFNWGLCREATECONTEXTATTRIBSARBPROC>(
        reinterpret_cast<void*>(wglGetProcAddress("wglCreateContextAttribsARB")));

    HGLRC modernCtx = nullptr;
    if (wglCreateContextAttribsARB) {
        const int attribs[] = {
            WGL_CONTEXT_MAJOR_VERSION_ARB, 3,
            WGL_CONTEXT_MINOR_VERSION_ARB, 3,
            WGL_CONTEXT_PROFILE_MASK_ARB, WGL_CONTEXT_CORE_PROFILE_BIT_ARB,
            0
        };
        modernCtx = wglCreateContextAttribsARB(hdc, nullptr, attribs);
    }

    if (modernCtx) {
        wglMakeCurrent(nullptr, nullptr);
        wglDeleteContext(tempCtx);
        wglMakeCurrent(hdc, modernCtx);
        return modernCtx;
    }

    return tempCtx;
}
