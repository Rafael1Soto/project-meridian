#pragma once

#define GL_GLEXT_PROTOTYPES
#include <SDL2/SDL.h>
#include <SDL2/SDL_opengl.h>
#include <GL/glext.h>
#include <iostream>
#include <string>

#ifndef GL_TEXTURE_MAX_ANISOTROPY_EXT
#define GL_TEXTURE_MAX_ANISOTROPY_EXT 0x84FE
#endif
#ifndef GL_MAX_TEXTURE_MAX_ANISOTROPY_EXT
#define GL_MAX_TEXTURE_MAX_ANISOTROPY_EXT 0x84FF
#endif

namespace meridian::gl {

// Minimal self-contained OpenGL 3.3+ Core function table loaded via SDL_GL_GetProcAddress
// so the engine compiles cleanly on Linux/Windows/Mesa without needing external GLAD/GLEW codegen.
struct GLFuncs {
    PFNGLCREATEPROGRAMPROC CreateProgram = nullptr;
    PFNGLDELETEPROGRAMPROC DeleteProgram = nullptr;
    PFNGLCREATESHADERPROC CreateShader = nullptr;
    PFNGLDELETESHADERPROC DeleteShader = nullptr;
    PFNGLSHADERSOURCEPROC ShaderSource = nullptr;
    PFNGLCOMPILESHADERPROC CompileShader = nullptr;
    PFNGLGETSHADERIVPROC GetShaderiv = nullptr;
    PFNGLGETSHADERINFOLOGPROC GetShaderInfoLog = nullptr;
    PFNGLATTACHSHADERPROC AttachShader = nullptr;
    PFNGLLINKPROGRAMPROC LinkProgram = nullptr;
    PFNGLGETPROGRAMIVPROC GetProgramiv = nullptr;
    PFNGLGETPROGRAMINFOLOGPROC GetProgramInfoLog = nullptr;
    PFNGLUSEPROGRAMPROC UseProgram = nullptr;
    PFNGLGETUNIFORMLOCATIONPROC GetUniformLocation = nullptr;
    PFNGLUNIFORM1IPROC Uniform1i = nullptr;
    PFNGLUNIFORM1FPROC Uniform1f = nullptr;
    PFNGLUNIFORM2FPROC Uniform2f = nullptr;
    PFNGLUNIFORM3FPROC Uniform3f = nullptr;
    PFNGLUNIFORM4FPROC Uniform4f = nullptr;
    PFNGLUNIFORM3FVPROC Uniform3fv = nullptr;
    PFNGLUNIFORMMATRIX4FVPROC UniformMatrix4fv = nullptr;

    PFNGLGENVERTEXARRAYSPROC GenVertexArrays = nullptr;
    PFNGLDELETEVERTEXARRAYSPROC DeleteVertexArrays = nullptr;
    PFNGLBINDVERTEXARRAYPROC BindVertexArray = nullptr;
    PFNGLGENBUFFERSPROC GenBuffers = nullptr;
    PFNGLDELETEBUFFERSPROC DeleteBuffers = nullptr;
    PFNGLBINDBUFFERPROC BindBuffer = nullptr;
    PFNGLBUFFERDATAPROC BufferData = nullptr;
    PFNGLBUFFERSUBDATAPROC BufferSubData = nullptr;
    PFNGLENABLEVERTEXATTRIBARRAYPROC EnableVertexAttribArray = nullptr;
    PFNGLVERTEXATTRIBPOINTERPROC VertexAttribPointer = nullptr;

    PFNGLGENFRAMEBUFFERSPROC GenFramebuffers = nullptr;
    PFNGLDELETEFRAMEBUFFERSPROC DeleteFramebuffers = nullptr;
    PFNGLBINDFRAMEBUFFERPROC BindFramebuffer = nullptr;
    PFNGLFRAMEBUFFERTEXTURE2DPROC FramebufferTexture2D = nullptr;
    PFNGLBLITFRAMEBUFFERPROC BlitFramebuffer = nullptr;
    PFNGLGENRENDERBUFFERSPROC GenRenderbuffers = nullptr;
    PFNGLDELETERENDERBUFFERSPROC DeleteRenderbuffers = nullptr;
    PFNGLBINDRENDERBUFFERPROC BindRenderbuffer = nullptr;
    PFNGLRENDERBUFFERSTORAGEPROC RenderbufferStorage = nullptr;
    PFNGLRENDERBUFFERSTORAGEMULTISAMPLEPROC RenderbufferStorageMultisample = nullptr;
    PFNGLFRAMEBUFFERRENDERBUFFERPROC FramebufferRenderbuffer = nullptr;
    PFNGLCHECKFRAMEBUFFERSTATUSPROC CheckFramebufferStatus = nullptr;
    PFNGLDRAWBUFFERSPROC DrawBuffers = nullptr;

    PFNGLACTIVETEXTUREPROC ActiveTexture = nullptr;
    PFNGLGENERATEMIPMAPPROC GenerateMipmap = nullptr;
};

inline GLFuncs fn;

template <typename T>
inline bool loadFn(T& dst, const char* name) {
    dst = reinterpret_cast<T>(SDL_GL_GetProcAddress(name));
    if (!dst) {
        std::cerr << "[GL] Missing OpenGL function: " << name << "\n";
        return false;
    }
    return true;
}

inline bool loadAll() {
    bool ok = true;
    ok &= loadFn(fn.CreateProgram, "glCreateProgram");
    ok &= loadFn(fn.DeleteProgram, "glDeleteProgram");
    ok &= loadFn(fn.CreateShader, "glCreateShader");
    ok &= loadFn(fn.DeleteShader, "glDeleteShader");
    ok &= loadFn(fn.ShaderSource, "glShaderSource");
    ok &= loadFn(fn.CompileShader, "glCompileShader");
    ok &= loadFn(fn.GetShaderiv, "glGetShaderiv");
    ok &= loadFn(fn.GetShaderInfoLog, "glGetShaderInfoLog");
    ok &= loadFn(fn.AttachShader, "glAttachShader");
    ok &= loadFn(fn.LinkProgram, "glLinkProgram");
    ok &= loadFn(fn.GetProgramiv, "glGetProgramiv");
    ok &= loadFn(fn.GetProgramInfoLog, "glGetProgramInfoLog");
    ok &= loadFn(fn.UseProgram, "glUseProgram");
    ok &= loadFn(fn.GetUniformLocation, "glGetUniformLocation");
    ok &= loadFn(fn.Uniform1i, "glUniform1i");
    ok &= loadFn(fn.Uniform1f, "glUniform1f");
    ok &= loadFn(fn.Uniform2f, "glUniform2f");
    ok &= loadFn(fn.Uniform3f, "glUniform3f");
    ok &= loadFn(fn.Uniform4f, "glUniform4f");
    ok &= loadFn(fn.Uniform3fv, "glUniform3fv");
    ok &= loadFn(fn.UniformMatrix4fv, "glUniformMatrix4fv");

    ok &= loadFn(fn.GenVertexArrays, "glGenVertexArrays");
    ok &= loadFn(fn.DeleteVertexArrays, "glDeleteVertexArrays");
    ok &= loadFn(fn.BindVertexArray, "glBindVertexArray");
    ok &= loadFn(fn.GenBuffers, "glGenBuffers");
    ok &= loadFn(fn.DeleteBuffers, "glDeleteBuffers");
    ok &= loadFn(fn.BindBuffer, "glBindBuffer");
    ok &= loadFn(fn.BufferData, "glBufferData");
    ok &= loadFn(fn.BufferSubData, "glBufferSubData");
    ok &= loadFn(fn.EnableVertexAttribArray, "glEnableVertexAttribArray");
    ok &= loadFn(fn.VertexAttribPointer, "glVertexAttribPointer");

    ok &= loadFn(fn.GenFramebuffers, "glGenFramebuffers");
    ok &= loadFn(fn.DeleteFramebuffers, "glDeleteFramebuffers");
    ok &= loadFn(fn.BindFramebuffer, "glBindFramebuffer");
    ok &= loadFn(fn.FramebufferTexture2D, "glFramebufferTexture2D");
    ok &= loadFn(fn.BlitFramebuffer, "glBlitFramebuffer");
    ok &= loadFn(fn.GenRenderbuffers, "glGenRenderbuffers");
    ok &= loadFn(fn.DeleteRenderbuffers, "glDeleteRenderbuffers");
    ok &= loadFn(fn.BindRenderbuffer, "glBindRenderbuffer");
    ok &= loadFn(fn.RenderbufferStorage, "glRenderbufferStorage");
    ok &= loadFn(fn.RenderbufferStorageMultisample, "glRenderbufferStorageMultisample");
    ok &= loadFn(fn.FramebufferRenderbuffer, "glFramebufferRenderbuffer");
    ok &= loadFn(fn.CheckFramebufferStatus, "glCheckFramebufferStatus");
    ok &= loadFn(fn.DrawBuffers, "glDrawBuffers");

    ok &= loadFn(fn.ActiveTexture, "glActiveTexture");
    ok &= loadFn(fn.GenerateMipmap, "glGenerateMipmap");
    return ok;
}

inline GLuint compileProgram(const char* name, const char* vsSrc, const char* fsSrc) {
    auto compile = [&](GLenum type, const char* src) -> GLuint {
        GLuint s = fn.CreateShader(type);
        fn.ShaderSource(s, 1, &src, nullptr);
        fn.CompileShader(s);
        GLint ok = 0;
        fn.GetShaderiv(s, GL_COMPILE_STATUS, &ok);
        if (!ok) {
            char log[4096];
            fn.GetShaderInfoLog(s, sizeof(log), nullptr, log);
            std::cerr << "[Shader Error] " << name << " ("
                      << (type == GL_VERTEX_SHADER ? "VS" : "FS") << "):\n" << log << "\n";
        }
        return s;
    };
    GLuint vs = compile(GL_VERTEX_SHADER, vsSrc);
    GLuint fs = compile(GL_FRAGMENT_SHADER, fsSrc);
    GLuint prog = fn.CreateProgram();
    fn.AttachShader(prog, vs);
    fn.AttachShader(prog, fs);
    fn.LinkProgram(prog);
    GLint ok = 0;
    fn.GetProgramiv(prog, GL_LINK_STATUS, &ok);
    if (!ok) {
        char log[4096];
        fn.GetProgramInfoLog(prog, sizeof(log), nullptr, log);
        std::cerr << "[Shader Link Error] " << name << ":\n" << log << "\n";
    }
    fn.DeleteShader(vs);
    fn.DeleteShader(fs);
    return prog;
}

} // namespace meridian::gl
