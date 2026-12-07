#define _CRT_SECURE_NO_WARNINGS
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <GL/gl.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>
#pragma comment(lib, "opengl32.lib")
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")

typedef char GLchar;
#define GL_LIST(X) \
    X(GLuint, glCreateShader, GLenum) \
    X(void, glShaderSource, GLuint, GLsizei, const GLchar* const*, const GLint*) \
    X(void, glCompileShader, GLuint) \
    X(void, glGetShaderiv, GLuint, GLenum, GLint*) \
    X(void, glGetShaderInfoLog, GLuint, GLsizei, GLsizei*, GLchar*) \
    X(GLuint, glCreateProgram, void) \
    X(void, glAttachShader, GLuint, GLuint) \
    X(void, glLinkProgram, GLuint) \
    X(void, glGetProgramiv, GLuint, GLenum, GLint*) \
    X(void, glGetProgramInfoLog, GLuint, GLsizei, GLsizei*, GLchar*) \
    X(void, glUseProgram, GLuint) \
    X(GLint, glGetUniformLocation, GLuint, const GLchar*) \
    X(void, glUniform1f, GLint, GLfloat) \
    X(void, glUniform2f, GLint, GLfloat, GLfloat) \
    X(void, glUniform3f, GLint, GLfloat, GLfloat, GLfloat) \
    X(void, glUniform1i, GLint, GLint) \
    X(void, glUniformMatrix4fv, GLint, GLsizei, GLboolean, const GLfloat*) \
    X(void, glGenVertexArrays, GLsizei, GLuint*) \
    X(void, glBindVertexArray, GLuint) \
    X(void, glGenFramebuffers, GLsizei, GLuint*) \
    X(void, glBindFramebuffer, GLenum, GLuint) \
    X(void, glFramebufferTexture2D, GLenum, GLenum, GLenum, GLuint, GLint) \
    X(GLenum, glCheckFramebufferStatus, GLenum) \
    X(void, glActiveTexture, GLenum) \
    X(void, glDrawBuffers, GLsizei, const GLenum*) \
    X(void, glGenerateMipmap, GLenum) \
    X(void, glGenBuffers, GLsizei, GLuint*) \
    X(void, glBindBuffer, GLenum, GLuint) \
    X(void, glBindBufferBase, GLenum, GLuint, GLuint) \
    X(void, glBufferData, GLenum, ptrdiff_t, const void*, GLenum) \
    X(void, glGetBufferSubData, GLenum, ptrdiff_t, ptrdiff_t, void*) \
    X(void, glClearBufferData, GLenum, GLenum, GLenum, GLenum, const void*) \
    X(void, glClearBufferfv, GLenum, GLint, const GLfloat*) \
    X(void, glBlendEquation, GLenum) \
    X(void, glMemoryBarrier, GLbitfield) \
    X(void, glDispatchCompute, GLuint, GLuint, GLuint)
#define X(ret, name, ...) typedef ret(APIENTRY* name##_t)(__VA_ARGS__); static name##_t name;
GL_LIST(X)
#undef X
static bool loadGl() {
    bool ok = true;
#define X(ret, name, ...) \
    name = (name##_t)wglGetProcAddress(#name); \
    if (!name) { printf("missing %s\n", #name); ok = false; }
    GL_LIST(X)
#undef X
    return ok;
}
enum { SSBO = 0x90D2, FBO = 0x8D40, COL0 = 0x8CE0, RGBA32F = 0x8814, RGBA16F = 0x881A, R32F = 0x822E, DYN = 0x88EA, R32UI = 0x8236, RED_INT = 0x8D94 };

struct V3 { float x, y, z; };
static V3 operator+(V3 a, V3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
static V3 operator-(V3 a, V3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
static V3 operator*(V3 a, float s) { return {a.x * s, a.y * s, a.z * s}; }
static float dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static V3 cross(V3 a, V3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
static V3 norm(V3 a) { return a * (1.0f / sqrtf(dot(a, a))); }
struct V4 { float x, y, z, w; };

static std::string readFile(const std::string& p) {
    std::ifstream f(p, std::ios::binary);
    std::stringstream s;
    s << f.rdbuf();
    if (!f) printf("cannot read %s\n", p.c_str());
    return s.str();
}
static GLuint compile(GLenum type, const std::string& src) {
    GLuint s = glCreateShader(type);
    const char* c = src.c_str();
    glShaderSource(s, 1, &c, nullptr);
    glCompileShader(s);
    GLint ok = 0;
    glGetShaderiv(s, 0x8B81, &ok);
    if (!ok) {
        char log[4096];
        glGetShaderInfoLog(s, 4096, nullptr, log);
        printf("%s\n", log);
        exit(1);
    }
    return s;
}
static GLuint link(std::vector<GLuint> sh) {
    GLuint p = glCreateProgram();
    for (GLuint s : sh) glAttachShader(p, s);
    glLinkProgram(p);
    GLint ok = 0;
    glGetProgramiv(p, 0x8B82, &ok);
    if (!ok) {
        char log[4096];
        glGetProgramInfoLog(p, 4096, nullptr, log);
        printf("%s\n", log);
        exit(1);
    }
    return p;
}
static GLint loc(GLuint p, const char* n) { return glGetUniformLocation(p, n); }
