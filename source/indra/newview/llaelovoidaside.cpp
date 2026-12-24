// SPDX-License-Identifier: LGPL-2.1-only
// See llaelovoidaside.h. Raw OpenGL on purpose: the viewer's own drawing code
// belongs to the main thread.
#include "llviewerprecompiledheaders.h"

#include "llaelovoidaside.h"

#if LL_WINDOWS
#include "llwin32headers.h"
#include "llapp.h"
#include "llgl.h"
#include "llrender.h"

#include <atomic>
#include <mutex>
#include <thread>

namespace AeloVoid::Aside
{
namespace
{
struct Shared
{
    std::mutex lock;
    std::vector<Made> made;
    std::atomic<bool> broken{false};
};
// Never destroyed: the helper may still be at it when the viewer closes.
Shared& shared() { static Shared* one = new Shared; return *one; }

// A connection to the driver that shares nothing with the viewer's.
struct Place
{
    HWND window = nullptr;
    HDC dc = nullptr;
    HGLRC context = nullptr;

    bool open(bool core)
    {
        WNDCLASSW kind = {};
        kind.lpfnWndProc = DefWindowProcW;
        kind.hInstance = GetModuleHandleW(nullptr);
        kind.lpszClassName = L"AeloVoidAside";
        kind.style = CS_OWNDC;
        RegisterClassW(&kind);
        // Nobody sees it and no message is ever sent to it.
        window = CreateWindowExW(0, kind.lpszClassName, L"", 0, 0, 0, 8, 8, HWND_MESSAGE, nullptr, kind.hInstance, nullptr);
        if (!window || !(dc = GetDC(window))) return false;
        PIXELFORMATDESCRIPTOR want = {};
        want.nSize = sizeof(want); want.nVersion = 1;
        want.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER;
        want.iPixelType = PFD_TYPE_RGBA; want.cColorBits = 32;
        if (!SetPixelFormat(dc, ChoosePixelFormat(dc, &want), &want)) return false;
        for (int minor = 6; minor >= 1 && !context; --minor)
        {
            const int asked[] = {WGL_CONTEXT_MAJOR_VERSION_ARB, 4, WGL_CONTEXT_MINOR_VERSION_ARB, minor,
                                 WGL_CONTEXT_PROFILE_MASK_ARB, core ? WGL_CONTEXT_CORE_PROFILE_BIT_ARB : WGL_CONTEXT_COMPATIBILITY_PROFILE_BIT_ARB, 0};
            context = wglCreateContextAttribsARB(dc, nullptr, asked);
        }
        return context && wglMakeCurrent(dc, context);
    }
    ~Place()
    {
        if (context) { wglMakeCurrent(nullptr, nullptr); wglDeleteContext(context); }
        if (window) { if (dc) ReleaseDC(window, dc); DestroyWindow(window); }
    }
};

GLuint compiled(GLenum type, const std::string& text)
{
    const GLuint shader = glCreateShader(type);
    const GLchar* source = text.c_str();
    glShaderSource(shader, 1, &source, nullptr);
    glCompileShader(shader);
    return shader;
}

Made workOut(const Part& part)
{
    Made out;
    out.index = part.index;
    const GLuint program = glCreateProgram(), vertex = compiled(GL_VERTEX_SHADER, part.vertex), fragment = compiled(GL_FRAGMENT_SHADER, part.fragment);
    glProgramParameteri(program, GL_PROGRAM_BINARY_RETRIEVABLE_HINT, GL_TRUE);
    glAttachShader(program, vertex);
    glAttachShader(program, fragment);
    glLinkProgram(program);
    GLint fine = 0, length = 0;
    glGetProgramiv(program, GL_LINK_STATUS, &fine);
    if (fine)
    {
        // Half of the work is only done for the first thing it draws.
        glUseProgram(program);
        glDrawArrays(GL_TRIANGLES, 0, 3);
        glFinish();
        glUseProgram(0);
        glGetProgramiv(program, GL_PROGRAM_BINARY_LENGTH, &length);
        if (length > 0)
        {
            GLenum format = 0;
            while (glGetError() != GL_NO_ERROR) {}
            out.bytes.resize(size_t(length));
            glGetProgramBinary(program, length, &length, &format, out.bytes.data());
            if (glGetError() != GL_NO_ERROR || length <= 0) length = 0;
            out.bytes.resize(size_t(length));
            out.format = format;
        }
    }
    glDeleteShader(vertex);
    glDeleteShader(fragment);
    glDeleteProgram(program);
    return out;
}

void work(std::vector<Part> parts, bool core)
{
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
    Shared& s = shared();
    try
    {
        Place place;
        if (!place.open(core)) { s.broken = true; return; }
        // Something to draw on, of the kind the tools are drawn on.
        GLuint points = 0, sheet = 0, target = 0;
        glGenVertexArrays(1, &points);
        glBindVertexArray(points);
        glGenTextures(1, &sheet);
        glBindTexture(GL_TEXTURE_2D, sheet);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 8, 8, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, 0);
        glBindTexture(GL_TEXTURE_2D, 0);
        glGenFramebuffers(1, &target);
        glBindFramebuffer(GL_FRAMEBUFFER, target);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, sheet, 0);
        glViewport(0, 0, 8, 8);
        for (const Part& part : parts)
        {
            // Closing the viewer never waits for this.
            if (LLApp::isExiting()) return;
            Made made = workOut(part);
            const std::lock_guard<std::mutex> hold(s.lock);
            s.made.push_back(std::move(made));
        }
    }
    catch (...) { s.broken = true; }
}
} // namespace

bool begin(std::vector<Part> parts)
{
    if (!wglCreateContextAttribsARB || !glGetProgramBinary || !glProgramBinary || !glProgramParameteri || parts.empty()) return false;
    GLint formats = 0;
    glGetIntegerv(GL_NUM_PROGRAM_BINARY_FORMATS, &formats);
    if (formats < 1) return false;
    try { std::thread(work, std::move(parts), LLRender::sGLCoreProfile).detach(); } catch (...) { return false; }
    return true;
}
bool broken() { return shared().broken; }
std::vector<Made> take(int first, int end)
{
    std::vector<Made> out, rest;
    const std::lock_guard<std::mutex> hold(shared().lock);
    for (Made& each : shared().made) (each.index >= first && each.index < end ? out : rest).push_back(std::move(each));
    shared().made.swap(rest);
    return out;
}
} // namespace AeloVoid::Aside

#else // the plain way everywhere else

namespace AeloVoid::Aside
{
bool begin(std::vector<Part>) { return false; }
bool broken() { return true; }
std::vector<Made> take(int, int) { return {}; }
}
#endif
