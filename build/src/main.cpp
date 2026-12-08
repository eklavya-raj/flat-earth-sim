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
    X(void, glUniform4f, GLint, GLfloat, GLfloat, GLfloat, GLfloat) \
    X(void, glUniform1i, GLint, GLint) \
    X(void, glUniform1ui, GLint, GLuint) \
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

static const double PI = 3.14159265358979;
static const double G = 0.06674;                                    // same units as sim.comp
static const double IRON = 7.86, ROCK = 3.50;                       // normal density, g/cm3
static const double EARTH = 5972, CORE = 0.325;                     // mass of the Earth, and how much of it is iron
static double gStiff = 1;
static const double R = 20.015;                                     // pole to pole along the ground
// one Earth spread over the whole map: rock, iron in the middle, rock
static const double ironThick = CORE * EARTH / (PI * R * R * IRON), rockThick = (1 - CORE) * EARTH / (PI * R * R * ROCK);
static const double gThick = ironThick + rockThick;
static const double BALL = cbrt(0.75 * R * R * gThick), BALLCORE = cbrt(0.75 * R * R * ironThick);   // the same stuff rolled into a ball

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

static std::string gDir;
static uint32_t N = 0;
static int gG;
static float gCell, gH, gVol, gSpace, gL = 36.0f;
static uint32_t gIron = 0;                                          // chunks 0 to gIron are iron
static double massOf(float id) { return gVol * (id + 0.5 < gIron ? IRON : ROCK); }
static double coolTime = 8, coolFrom = 1e9;                          // ks. heat left drops to 37% every coolTime
static float coolKeep = 1;
static double gTotal = 0;
static GLuint buf[17], prog[10];
static int gPress = 1;
static double gFric = 0, gCfl = 0.3, gFdt = 0.0015;
static float gEta = 0;
static bool gGravOn = true;
static const double BX = 6, BY = 3, BZ = 3;   // half size of the check block
static double gTime = 0;
static int gSteps = 0;

static void run(int pass, uint32_t count, int mode = 0, float dt = 0, float damp = 1, uint32_t shift = 0) {
    GLuint p = prog[pass];
    glUseProgram(p);
    glUniform1ui(loc(p, "uN"), N);
    glUniform1ui(loc(p, "uShift"), shift);
    glUniform1i(loc(p, "uG"), gG);
    glUniform1i(loc(p, "uMode"), mode);
    glUniform1i(loc(p, "uPress"), gPress);
    glUniform1f(loc(p, "uL"), gL);
    glUniform1f(loc(p, "uCell"), gCell);
    glUniform1f(loc(p, "uH"), gH);
    glUniform1f(loc(p, "uVol"), gVol);
    glUniform1ui(loc(p, "uIron"), gIron);
    glUniform1f(loc(p, "uDt"), dt);
    glUniform1f(loc(p, "uDamp"), damp);
    glUniform1f(loc(p, "uFric"), (float)gFric);
    glUniform1f(loc(p, "uEta"), gEta);
    glUniform1f(loc(p, "uStiff"), (float)gStiff);
    glUniform1f(loc(p, "uFdt"), (float)gFdt);
    glUniform1f(loc(p, "uCool"), coolKeep);
    // the heavy passes go out in slices so windows doesn't kill the driver
    uint32_t slice = pass == 9 || pass == 6 ? 1u << 18 : 1u << 21;
    for (uint32_t b = 0; b < count; b += slice) {
        glUniform1ui(loc(p, "uBase"), b);
        glDispatchCompute((std::min(slice, count - b) + 63) / 64, 1, 1);
        if (pass == 9 || pass == 6) glFlush();
    }
    glMemoryBarrier(0xFFFFFFFF);
}
static void clearU(int b) {
    uint32_t z = 0;
    glBindBuffer(SSBO, buf[b]);
    glClearBufferData(SSBO, R32UI, RED_INT, GL_UNSIGNED_INT, &z);
}
static void bindAll() { for (int i = 0; i < 17; i++) glBindBufferBase(SSBO, i, buf[i]); }

static void forces() {
    uint32_t cells = gG * gG * gG;
    clearU(6);
    run(2, N);
    for (uint32_t s = 1; s <= cells; s *= 2) {
        run(3, cells + 1, 0, 0, 1, s);
        std::swap(buf[6], buf[7]);
        bindAll();
    }
    clearU(7);
    run(4, N);
    std::swap(buf[0], buf[2]);
    std::swap(buf[1], buf[3]);
    std::swap(buf[15], buf[16]);
    bindAll();
    run(5, N);
    clearU(11);
    run(7, cells);
    run(8, cells / 8);
    if (gGravOn) run(9, N);
    run(6, N);
}
// the middle of the biggest lump, because it drifts a bit
static V3 lumpMiddle(const std::vector<V4>& p) {
    static double x = 0, y = 0, z = 0;
    for (int k = 0; k < 4; k++) {
        double sx = 0, sy = 0, sz = 0, mass = 0;
        for (auto& q : p) {
            if (pow(q.x - x, 2) + pow(q.y - y, 2) + pow(q.z - z, 2) > 64) continue;
            double m = massOf(q.w);
            sx += m * q.x; sy += m * q.y; sz += m * q.z; mass += m;
        }
        if (mass > 0) { x = sx / mass; y = sy / mass; z = sz / mass; }
    }
    return {(float)x, (float)y, (float)z};
}
static float gVs = 10;
static float nextDt() {
    uint32_t u[2];
    glBindBuffer(SSBO, buf[11]);
    glGetBufferSubData(SSBO, 0, 8, u);
    memcpy(&gVs, &u[1], 4);
    float d = gPress ? (float)gCfl * gH / std::max(gVs, 1.0f) : 0.004f;
    return gFric > 0 ? std::min(d, (float)gFdt) : d;
}
static void step(float dt, int mode, float damp) {
    coolKeep = mode == 0 && gTime >= coolFrom ? (float)exp(-dt / coolTime) : 1.0f;
    run(0, N, mode, dt, damp);
    forces();
    run(1, N, mode, dt, damp);
    gTime += dt;
    gSteps++;
}
static std::vector<V4> fetch(int b) {
    std::vector<V4> v(N);
    glBindBuffer(SSBO, buf[b]);
    glGetBufferSubData(SSBO, 0, (ptrdiff_t)N * 16, v.data());
    return v;
}

static double gLump = 0;
static double th0(double t) { return fmod(t, 2 * PI); }
static void setup(double want, bool ball, bool block = false, bool ironBlock = false) {
    double vol = ball ? 4.0 / 3 * PI * BALL * BALL * BALL : PI * R * R * gThick;
    if (block) vol = 8 * BX * BY * BZ;
    double r = cbrt(vol / want / (4 * sqrt(2.0)));
    gSpace = (float)(2 * r);
    std::vector<V4> p, o;
    double lim = ball ? BALL : R, zl = ball ? BALL : gThick / 2;
    int kz = (int)(zl / (r * 1.63299)) + 2, ky = (int)(lim / (r * 1.7320508)) + 2, kx = (int)(lim / (2 * r)) + 2;
    uint32_t seed = 12345;
    auto rnd = [&]() { seed = seed * 1664525u + 1013904223u; return (seed >> 8) / 16777216.0 - 0.5; };
    if (!ball) {
        // sunflower spiral in every layer, so the rim is round and not stairs
        double s0 = cbrt(vol / want);
        int ironLayers = std::max(1, (int)(ironThick / s0 + 0.5)), side = std::max(1, (int)(rockThick / 2 / s0 + 0.5)), layers = ironLayers + 2 * side;
        gSpace = (float)(1.12 * s0);
        for (int k = 0; k < layers; k++) {
            bool iron = k >= side && k < side + ironLayers;
            double dz = iron ? ironThick / ironLayers : rockThick / 2 / side;
            double zm = iron ? -ironThick / 2 + (k - side + 0.5) * dz : k < side ? -gThick / 2 + (k + 0.5) * dz : ironThick / 2 + (k - side - ironLayers + 0.5) * dz;
            int per = (int)(want * dz / gThick + 0.5);             // every chunk gets the same volume
            for (int i = 0; i < per; i++) {
                double q = R * sqrt((i + 0.5) / per), th = i * 2.399963229728653 + k * 1.9;
                q *= 1 + gLump * (sin(3 * th0(th) + 1) + sin(5 * th0(th) + 2) + sin(8 * th0(th)));
                double x = q * cos(th) + rnd() * s0 * 0.15, y = q * sin(th) + rnd() * s0 * 0.15, z = zm + rnd() * s0 * 0.15;
                p.push_back({(float)x, (float)y, (float)z, iron ? 1.0f : 0.0f});
            }
        }
    }
    if (ball)
    for (int k = -kz; k <= kz; k++)
        for (int j = -ky; j <= ky; j++)
            for (int i = -kx; i <= kx; i++) {
                double x = r * (2 * i + (abs(j + k) % 2)), y = r * 1.7320508 * (j + (abs(k) % 2) / 3.0), z = r * 1.63299 * (k + 0.5);
                if (block ? fabs(x) > BX || fabs(y) > BY || fabs(z) > BZ : ball ? x * x + y * y + z * z > lim * lim : (x * x + y * y > R * R || fabs(z) > zl)) continue;
                bool iron = block ? ironBlock : sqrt(x * x + y * y + z * z) < BALLCORE;
                x += rnd() * r * 0.2; y += rnd() * r * 0.2; z += rnd() * r * 0.2;
                p.push_back({(float)x, (float)y, (float)z, iron ? 1.0f : 0.0f});
            }
    N = (uint32_t)p.size();
    std::stable_partition(p.begin(), p.end(), [](const V4& q) { return q.w > 0.5f; });
    gIron = 0;
    for (uint32_t i = 0; i < N; i++) { gIron += p[i].w > 0.5f; p[i].w = (float)i; o.push_back({p[i].x, p[i].y, p[i].z, 0}); }
    gVol = (float)(vol / N);
    gTotal = gVol * (IRON * gIron + ROCK * (N - gIron));
    gH = (float)(1.25 * cbrt(vol / N));
    gCell = 2 * gH;
    gG = (int)ceil(2 * gL / gCell);
    gG += gG & 1;
    size_t cells = (size_t)gG * gG * gG;
    printf("%u particles, %.0f km apart, %.4f Earth masses, %.1f%% iron, disc %.0f km thick, grid %d\n", N, cbrt(gVol) * 1000, gTotal / EARTH, 100 * gVol * IRON * gIron / gTotal, gThick * 1000, gG);
    std::vector<V4> zero(N, V4{0, 0, 0, 0});
    glGenBuffers(17, buf);
    auto mk = [&](int b, size_t bytes, const void* d) {
        glBindBuffer(SSBO, buf[b]);
        glBufferData(SSBO, (ptrdiff_t)bytes, d, DYN);
    };
    for (int b : {1, 2, 3, 4, 5, 12, 13, 15, 16}) mk(b, N * 16ull, zero.data());
    mk(0, N * 16ull, p.data());
    mk(14, N * 16ull, o.data());
    mk(6, (cells + 1) * 4, nullptr);
    mk(7, (cells + 1) * 4, nullptr);
    mk(8, cells * 16, nullptr);
    mk(9, cells / 8 * 16, nullptr);
    mk(10, cells / 8 * 16, nullptr);
    mk(11, 8, nullptr);
    bindAll();
}

struct Stats { double ek = 0, eth = 0, eel = 0, ep = 0, rxy = 0, rz = 0, r90 = 0, umax = 0, umean = 0, rhomax = 0, z = 0, r50 = 0, away = 0; };
static Stats stats() {
    auto p = fetch(0), v = fetch(1), s = fetch(5), g = fetch(12);
    Stats t;
    V3 c = {0, 0, 0};
    double cx = 0, cy = 0, cz = 0;
    for (auto& q : p) { double m = massOf(q.w); cx += m * q.x; cy += m * q.y; cz += m * q.z; }
    cx /= gTotal; cy /= gTotal; cz /= gTotal;
    std::vector<float> uu(N);
    std::vector<std::pair<float, float>> rr(N);
    for (uint32_t i = 0; i < N; i++) {
        double x = p[i].x - cx, y = p[i].y - cy, z = p[i].z - cz, m = massOf(p[i].w);
        t.ek += 0.5 * m * (v[i].x * v[i].x + v[i].y * v[i].y + v[i].z * v[i].z);
        t.eth += m * v[i].w;
        t.ep += 0.5 * m * g[i].w;
        t.rxy += m * (x * x + y * y);
        t.rz += m * z * z;
        rr[i] = {(float)sqrt(x * x + y * y + z * z), (float)m};
        uu[i] = v[i].w;
        t.rhomax = std::max(t.rhomax, (double)s[i].x);
        if (rr[i].first > 25) t.away += m;
    }
    t.umean = t.eth / gTotal;
    t.rxy = sqrt(t.rxy / gTotal / 2);
    t.rz = sqrt(t.rz / gTotal);
    std::sort(rr.begin(), rr.end());
    std::sort(uu.begin(), uu.end());
    double in = 0;
    for (auto& q : rr) { in += q.second; if (t.r50 == 0 && in >= gTotal * 0.5) t.r50 = q.first; if (t.r90 == 0 && in >= gTotal * 0.9) t.r90 = q.first; }
    t.umax = uu[(size_t)(N * 0.99)];
    t.away /= gTotal;
    return t;
}

// compare the two-level gravity with an exact sum over every particle
static void testGravity() {
    forces();
    auto p = fetch(0), g = fetch(12);
    double sum = 0, worst = 0;
    int M = 400;
    for (int k = 0; k < M; k++) {
        uint32_t i = (uint32_t)((uint64_t)k * N / M + 17);
        double ax = 0, ay = 0, az = 0;
        for (uint32_t j = 0; j < N; j++) {
            double dx = p[j].x - p[i].x, dy = p[j].y - p[i].y, dz = p[j].z - p[i].z, d2 = dx * dx + dy * dy + dz * dz + 0.25 * gH * gH;
            double q = massOf(p[j].w) * G / (d2 * sqrt(d2));
            ax += dx * q; ay += dy * q; az += dz * q;
        }
        double e = sqrt(pow(ax - g[i].x, 2) + pow(ay - g[i].y, 2) + pow(az - g[i].z, 2)) / 1.948;
        sum += e;
        worst = std::max(worst, e);
    }
    printf("gravity vs exact sum over %d particles: mean error %.2f%% of the pull in the middle, worst %.2f%%\n", M, 100 * sum / M, 100 * worst);
    for (double want : {0.0, 5.0, 10.0, 15.0, 19.0}) {
        double a = 0, d = 0; int n = 0;
        for (uint32_t i = 0; i < N; i++) {
            double rr = sqrt(p[i].x * p[i].x + p[i].y * p[i].y);
            if (fabs(rr - want) > 0.3 || p[i].z < gThick / 2 - gSpace) continue;
            a += rr > 0.01 ? -(p[i].x * g[i].x + p[i].y * g[i].y) / rr : 0; d += -g[i].z; n++;
        }
        if (n) printf("  top face at %5.0f km: sideways %.2f down %.2f lean %.1f deg (%d particles)\n", want * 1000, a / n, d / n, atan2(a, d) * 180 / PI, n);
    }
}

static void put(int b, const std::vector<V4>& v) {
    glBindBuffer(SSBO, buf[b]);
    glBufferData(SSBO, (ptrdiff_t)N * 16, v.data(), DYN);
    bindAll();
}
// each check dumps numbers, checks/exact.py compares them with the textbook answer
static void check(const std::string& what, double want, const std::string& out) {
    FILE* f = fopen(out.c_str(), "w");
    if (what == "ball" || what == "disc") {
        setup(want, what == "ball");
        forces();
        float dt = nextDt();
        while (gTime < 14) { step(dt, what == "ball" ? 2 : 1, 0.985f); dt = nextDt(); }
        auto p = fetch(0), s = fetch(5), g = fetch(12), v = fetch(1);
        double ek = 0;
        for (auto& q : v) ek += q.x * q.x + q.y * q.y + q.z * q.z;
        printf("left over speed %.4f km/s\n", sqrt(ek / N));
        fprintf(f, "r,z,rho,P,gr,gz,m\n");
        for (uint32_t i = 0; i < N; i++) {
            double rr = what == "ball" ? sqrt(p[i].x * p[i].x + p[i].y * p[i].y + p[i].z * p[i].z) : sqrt(p[i].x * p[i].x + p[i].y * p[i].y);
            if (what == "disc" && rr > 1.5) continue;
            double gr = what == "ball" ? (g[i].x * p[i].x + g[i].y * p[i].y + g[i].z * p[i].z) / std::max(rr, 1e-6) : 0;
            fprintf(f, "%g,%g,%g,%g,%g,%g,%g\n", rr, p[i].z, s[i].x, s[i].y, gr, g[i].z, massOf(p[i].w));
        }
    } else {
        gGravOn = false;
        setup(want, true, true, what == "ironshock");
        auto p = fetch(0);
        std::vector<V4> v(N);
        double U = 4, k = 2 * PI / 6;
        for (uint32_t i = 0; i < N; i++)
            v[i] = what == "shock" || what == "ironshock" ? V4{p[i].x < 0 ? (float)U : (float)-U, 0, 0, 0} : what == "shear" ? V4{2.0f * p[i].z, 0, 0, 0} : V4{(float)sin(k * p[i].z), 0, 0, 0};
        put(1, v);
        if (what == "shock" || what == "ironshock") {
            forces();
            float dt = nextDt();
            while (gTime < 0.18) { step(std::min(dt, 0.0015f * (float)(gCfl / 0.3)), 0, 1); dt = nextDt(); }
            Stats st = stats();
            printf("shock energy per kg: start %.3f, end %.3f\n", 0.5 * U * U, (st.ek + st.eth) / gTotal);
            auto q = fetch(0), w = fetch(1), s = fetch(5);
            fprintf(f, "x,rho,P,u,vx\n");
            for (uint32_t i = 0; i < N; i++)
                if (fabs(q[i].y) < 0.8 && fabs(q[i].z) < 0.8) fprintf(f, "%g,%g,%g,%g,%g\n", q[i].x, s[i].x, s[i].y, w[i].w, w[i].x);
        } else {
            gFric = 1;
            gEta = what == "shear" ? -1.0f : 50.0f;
            forces();
            auto a1 = fetch(4), n1 = fetch(13), q = fetch(0), w = fetch(1), s = fetch(5);
            gFric = 0;
            forces();
            auto a0 = fetch(4), q0 = fetch(0);
            std::vector<V4> byId(N);
            for (uint32_t i = 0; i < N; i++) byId[(int)(q0[i].w + 0.5f)] = a0[i];
            fprintf(f, "z,vx,rho,rate,ax\n");
            for (uint32_t i = 0; i < N; i++)
                if (fabs(q[i].x) < 3 && fabs(q[i].y) < 1.5 && fabs(q[i].z) < 1.7)
                    fprintf(f, "%g,%g,%g,%g,%g\n", q[i].z, w[i].x, s[i].x, n1[i].w, a1[i].x - byId[(int)(q[i].w + 0.5f)].x);
        }
    }
    fclose(f);
}

// save points, so a long run can be filmed again from the middle
static void saveState(const std::string& path, double e0) {
    FILE* f = fopen(path.c_str(), "wb");
    if (!f) { printf("cannot write %s\n", path.c_str()); return; }
    double head[4] = {(double)N, gTime, (double)gSteps, e0};
    fwrite(head, 8, 4, f);
    for (int b : {0, 1, 14}) { auto v = fetch(b); fwrite(v.data(), 16, N, f); }
    fclose(f);
}
static bool loadState(const std::string& path, double& e0) {
    FILE* f = fopen(path.c_str(), "rb");
    double head[4];
    if (!f || fread(head, 8, 4, f) != 4 || (uint32_t)head[0] != N) { printf("cannot load %s\n", path.c_str()); if (f) fclose(f); return false; }
    for (int b : {0, 1, 14}) { std::vector<V4> v(N); if (fread(v.data(), 16, N, f) != N) { fclose(f); return false; } put(b, v); }
    fclose(f);
    gTime = head[1]; gSteps = (int)head[2]; e0 = head[3];
    return true;
}

static void writeBmp(const std::string& path, int w, int h, const std::vector<uint8_t>& rgb) {   // rows bottom up already
    FILE* f = fopen(path.c_str(), "wb");
    if (!f) { printf("cannot write %s\n", path.c_str()); return; }
    uint32_t size = w * h * 3;
    uint8_t hd[54] = {'B', 'M'};
    auto put = [&](int o, uint32_t v) { memcpy(hd + o, &v, 4); };
    put(2, 54 + size); put(10, 54); put(14, 40); put(18, w); put(22, h); put(34, size);
    hd[26] = 1; hd[28] = 24;
    fwrite(hd, 1, 54, f);
    fwrite(rgb.data(), 1, size, f);
    fclose(f);
}

struct Mat { float m[16]; };
static Mat lookAt(V3 e, V3 t, V3 up) {
    V3 f = norm(t - e), r = norm(cross(f, up)), u = cross(r, f);
    return {{r.x, u.x, -f.x, 0, r.y, u.y, -f.y, 0, r.z, u.z, -f.z, 0, -dot(r, e), -dot(u, e), dot(f, e), 1}};
}
static Mat invRigid(const Mat& a, V3 e) {
    const float* m = a.m;
    return {{m[0], m[4], m[8], 0, m[1], m[5], m[9], 0, m[2], m[6], m[10], 0, e.x, e.y, e.z, 1}};
}
static GLuint tex(int w, int h, GLenum ifmt, GLenum filt, bool mip = false) {
    GLuint t;
    glGenTextures(1, &t);
    glBindTexture(GL_TEXTURE_2D, t);
    glTexImage2D(GL_TEXTURE_2D, 0, ifmt, w, h, 0, GL_RGBA, GL_FLOAT, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, mip ? GL_LINEAR_MIPMAP_LINEAR : filt);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, filt);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, 0x812F);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, 0x812F);
    if (mip) glGenerateMipmap(GL_TEXTURE_2D);
    return t;
}
static GLuint fbo(std::vector<GLuint> t) {
    GLuint f;
    glGenFramebuffers(1, &f);
    glBindFramebuffer(FBO, f);
    std::vector<GLenum> d;
    for (size_t i = 0; i < t.size(); i++) {
        glFramebufferTexture2D(FBO, COL0 + (GLenum)i, GL_TEXTURE_2D, t[i], 0);
        d.push_back(COL0 + (GLenum)i);
    }
    glDrawBuffers((GLsizei)d.size(), d.data());
    if (glCheckFramebufferStatus(FBO) != 0x8CD5) printf("framebuffer broken\n");
    return f;
}

struct View { float az = 25, el = 24, dist = 62, fov = 42, exposure = 1.0f; V3 at = {0, 0, 0}; bool open = false; };
struct Painter {
    int w, h, W, H;
    GLuint pD, pA, pS, pP, tD, t0, t1, t2, tSh, tHdr, tOut, fD, fA, fSh, fHdr, fOut, map;
    std::vector<uint8_t> px;
    void init(int w_, int h_, int ss) {
        w = w_; h = h_; W = w * ss; H = h * ss;
        std::string s = readFile(gDir + "src/draw.glsl"), v = "#version 460 compatibility\n";
        GLuint vs = compile(0x8B31, v + "#define VERT_SPLAT\n" + s), vq = compile(0x8B31, v + "#define VERT_QUAD\n" + s);
        pD = link({vs, compile(0x8B30, v + "#define FRAG_DEPTH\n" + s)});
        pA = link({vs, compile(0x8B30, v + "#define FRAG_ATTR\n" + s)});
        pS = link({vq, compile(0x8B30, v + "#define FRAG_SHADE\n" + s)});
        pP = link({vq, compile(0x8B30, v + "#define FRAG_POST\n" + s)});
        tD = tex(W, H, R32F, GL_NEAREST);
        t0 = tex(W, H, RGBA32F, GL_NEAREST); t1 = tex(W, H, RGBA32F, GL_NEAREST); t2 = tex(W, H, RGBA32F, GL_NEAREST);
        tSh = tex(2048, 2048, R32F, GL_NEAREST);
        tHdr = tex(W, H, RGBA16F, GL_LINEAR, true);
        tOut = tex(w, h, GL_RGBA8, GL_NEAREST);
        fD = fbo({tD}); fA = fbo({t0, t1, t2}); fSh = fbo({tSh}); fHdr = fbo({tHdr}); fOut = fbo({tOut});
        std::string m = readFile(gDir + "map.raw");
        glGenTextures(1, &map);
        glBindTexture(GL_TEXTURE_2D, map);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glPixelStorei(GL_PACK_ALIGNMENT, 1);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB8, 4096, 4096, 0, GL_RGB, GL_UNSIGNED_BYTE, m.data());
        glGenerateMipmap(GL_TEXTURE_2D);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glEnable(0x8642);   // point size from the shader
        glEnable(0x8861);   // point sprites
        glDisable(GL_DEPTH_TEST);
        px.resize(w * h * 3);
    }
    static void bindT(GLuint p, const char* n, int u, GLuint t) {
        glActiveTexture(0x84C0 + u);
        glBindTexture(GL_TEXTURE_2D, t);
        glUniform1i(loc(p, n), u);
        glActiveTexture(0x84C0);
    }
    V3 knife; float knifeAt = 1e9f;
    void depth(GLuint f, int ww, int hh, const Mat& view, const Mat& proj, float rad) {
        float far1[4] = {1e9f, 0, 0, 0};
        glBindFramebuffer(FBO, f);
        glViewport(0, 0, ww, hh);
        glClearBufferfv(GL_COLOR, 0, far1);
        glEnable(GL_BLEND);
        glBlendEquation(0x8007);
        glBlendFunc(GL_ONE, GL_ONE);
        glUseProgram(pD);
        glUniformMatrix4fv(loc(pD, "uView"), 1, 0, view.m);
        glUniformMatrix4fv(loc(pD, "uProj"), 1, 0, proj.m);
        glUniform1f(loc(pD, "uRad"), rad);
        glUniform1f(loc(pD, "uPix"), proj.m[5] * hh);
        glUniform1f(loc(pD, "uSmall"), 0.3f + 0.35f * std::min(std::max(((float)gTime - 7) / 5, 0.0f), 1.0f));
        glUniform1i(loc(pD, "uIronCount"), (int)gIron);
        glUniform4f(loc(pD, "uKnife"), knife.x, knife.y, knife.z, knifeAt);
        glDrawArrays(GL_POINTS, 0, N);
    }
    void draw(const View& c) {
        float a = c.az * (float)PI / 180, e = c.el * (float)PI / 180;
        V3 eye = {c.dist * cosf(e) * sinf(a), -c.dist * cosf(e) * cosf(a), c.dist * sinf(e)};
        knife = norm({eye.x, eye.y, 0});
        knifeAt = c.open ? dot(knife, c.at) : 1e9f;
        eye = eye + c.at;
        Mat view = lookAt(eye, c.at, {0, 0, 1}), inv = invRigid(view, eye);
        float t = tanf(c.fov * (float)PI / 360), asp = (float)w / h, n = 1, f = 400;
        Mat proj = {{1 / (t * asp), 0, 0, 0, 0, 1 / t, 0, 0, 0, 0, -(f + n) / (f - n), -1, 0, 0, -2 * f * n / (f - n), 0}};
        V3 sun = norm({-0.75f, -0.35f, 0.62f});
        float half = 27;
        Mat sv = lookAt(c.at + sun * 80, c.at, {0, 0, 1});
        Mat sp = {{1 / half, 0, 0, 0, 0, 1 / half, 0, 0, 0, 0, -2.0f / 200, 0, 0, 0, -1, 1}};
        float rad = gSpace * 1.25f;
        depth(fSh, 2048, 2048, sv, sp, gSpace);
        depth(fD, W, H, view, proj, rad);
        float z4[4] = {0, 0, 0, 0};
        glBindFramebuffer(FBO, fA);
        for (int i = 0; i < 3; i++) glClearBufferfv(GL_COLOR, i, z4);
        glBlendEquation(0x8006);
        glUseProgram(pA);
        glUniformMatrix4fv(loc(pA, "uView"), 1, 0, view.m);
        glUniformMatrix4fv(loc(pA, "uProj"), 1, 0, proj.m);
        glUniform1f(loc(pA, "uRad"), rad);
        glUniform1f(loc(pA, "uPix"), proj.m[5] * H);
        glUniform1f(loc(pA, "uSmall"), 0.3f + 0.35f * std::min(std::max(((float)gTime - 7) / 5, 0.0f), 1.0f));
        glUniform1i(loc(pA, "uIronCount"), (int)gIron);
        glUniform4f(loc(pA, "uKnife"), knife.x, knife.y, knife.z, knifeAt);
        bindT(pA, "uDepth", 0, tD);
        glDrawArrays(GL_POINTS, 0, N);
        glDisable(GL_BLEND);

        glBindFramebuffer(FBO, fHdr);
        glUseProgram(pS);
        bindT(pS, "t0", 0, t0); bindT(pS, "t1", 1, t1); bindT(pS, "t2", 2, t2);
        bindT(pS, "uMap", 3, map); bindT(pS, "uShadow", 4, tSh);
        glUniformMatrix4fv(loc(pS, "uCamToWorld"), 1, 0, inv.m);
        glUniformMatrix4fv(loc(pS, "uSunView"), 1, 0, sv.m);
        glUniform3f(loc(pS, "uSun"), sun.x, sun.y, sun.z);
        glUniform2f(loc(pS, "uTan"), t * asp, t);
        glUniform3f(loc(pS, "uMid"), c.at.x, c.at.y, c.at.z);
        glUniform1f(loc(pS, "uClock"), (float)gTime);
        glUniform1f(loc(pS, "uTop"), (float)gThick / 2);
        glUniform1f(loc(pS, "uOpen"), c.open ? 1.0f : 0.0f);
        glUniform1f(loc(pS, "uSpace"), gSpace);
        glUniform1f(loc(pS, "uSunHalf"), half);
        glUniform1f(loc(pS, "uDiscR"), (float)R);
        glDrawArrays(GL_TRIANGLES, 0, 3);
        glBindTexture(GL_TEXTURE_2D, tHdr);
        glGenerateMipmap(GL_TEXTURE_2D);

        glBindFramebuffer(FBO, fOut);
        glViewport(0, 0, w, h);
        glUseProgram(pP);
        bindT(pP, "uHdr", 0, tHdr);
        glUniform1f(loc(pP, "uExp"), c.exposure);
        glDrawArrays(GL_TRIANGLES, 0, 3);
        glReadPixels(0, 0, w, h, 0x80E0, GL_UNSIGNED_BYTE, px.data());   // bgr
    }
};

int main(int argc, char** argv) {
    setvbuf(stdout, nullptr, _IONBF, 0);
    char exe[MAX_PATH];
    GetModuleFileNameA(nullptr, exe, MAX_PATH);
    gDir = exe;
    gDir = gDir.substr(0, gDir.find_last_of("\\/") + 1);
    std::map<std::string, std::string> a;
    for (int i = 1; i < argc; i++)
        if (!strncmp(argv[i], "--", 2)) a[argv[i] + 2] = i + 1 < argc && strncmp(argv[i + 1], "--", 2) ? argv[i + 1] : "1";
    auto num = [&](const char* k, double d) { return a.count(k) ? atof(a[k].c_str()) : d; };

    WNDCLASSA wc = {};
    wc.style = CS_OWNDC;
    wc.lpfnWndProc = DefWindowProcA;
    wc.hInstance = GetModuleHandleA(nullptr);
    wc.lpszClassName = "flatearth";
    RegisterClassA(&wc);
    HWND hw = CreateWindowA("flatearth", "flatearth", WS_OVERLAPPEDWINDOW, 0, 0, 64, 64, nullptr, nullptr, wc.hInstance, nullptr);
    HDC dc = GetDC(hw);
    PIXELFORMATDESCRIPTOR pfd = {};
    pfd.nSize = sizeof pfd;
    pfd.nVersion = 1;
    pfd.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER;
    pfd.cColorBits = 32;
    SetPixelFormat(dc, ChoosePixelFormat(dc, &pfd), &pfd);
    wglMakeCurrent(dc, wglCreateContext(dc));
    if (!loadGl()) return 1;
    printf("%s\n", (const char*)glGetString(GL_RENDERER));
    GLuint vao;
    glGenVertexArrays(1, &vao);
    glBindVertexArray(vao);

    std::string src = readFile(gDir + "src/sim.comp");
    for (int i = 0; i < 10; i++) prog[i] = link({compile(0x91B9, "#version 460\n#define PASS " + std::to_string(i) + "\n" + src)});
    bool ball = a.count("ball") > 0;
    gPress = a.count("nopress") ? 0 : 1;
    gLump = num("lump", 0);
    gL = (float)num("box", 36);
    coolTime = num("cooltime", 8);
    coolFrom = num("coolfrom", 1e9);
    gFric = num("fric", 0);
    gStiff = num("stiff", 1);
    gCfl = num("cfl", 0.3);
    gFdt = num("fdt", 0.0015);
    if (a.count("check")) { check(a["check"], num("n", 200000), a["out"]); return 0; }
    setup(num("n", 200000), ball);
    if (a.count("test")) { testGravity(); return 0; }

    forces();
    float dt = nextDt();
    // hold the disc flat while it settles under its own weight
    double hold = num("hold", ball || !gPress ? 0 : 4.0);
    if (!a.count("load")) while (gTime < hold) { step(dt, 1, 0.985f); dt = nextDt(); }
    Stats s0 = stats();
    double e0 = s0.ek + s0.eth + s0.eel + s0.ep;
    printf("held for %d steps: kinetic %.3g, densest %.2f g/cm3\n", gSteps, s0.ek / fabs(s0.ep), s0.rhomax);
    gTime = 0;
    gSteps = 0;
    if (a.count("load")) {
        if (!loadState(a["load"], e0)) return 1;
        forces();
        dt = nextDt();
        printf("carrying on from %.1f min\n", gTime * 1000 / 60);
    }
    double saveEvery = num("saveevery", 1.2), nextSave = gTime + saveEvery;

    double end = num("end", 10), every = num("every", 0.02), statEvery = num("stat", 0.25);   // ks
    std::string out = a.count("video") ? a["video"] : "", shots = a.count("shots") ? a["shots"] : "";
    double shotEvery = num("shotevery", 1.0);
    Painter pt;
    View vw;
    vw.az = (float)num("az", 25); vw.el = (float)num("el", 30); vw.dist = (float)num("dist", 50);
    vw.exposure = (float)num("exp", 1.0);
    float spin = (float)num("spin", 0), dist2 = (float)num("dist2", 130), dist3 = (float)num("dist3", 85), zoom0 = (float)num("zoom0", 1.1), zoom1 = (float)num("zoom1", 2.5);
    bool paint = !out.empty() || !shots.empty();
    int w = (int)num("w", 1920), h = (int)num("h", 1080);
    if (paint) pt.init(w, h, (int)num("ss", 2));
    auto film = [&](const std::string& path) -> FILE* {
        if (path.empty()) return nullptr;
        char cmd[1024];
        snprintf(cmd, sizeof cmd, "ffmpeg -y -loglevel error -f rawvideo -pix_fmt bgr24 -s %dx%d -r %g -i - -vf vflip -c:v libx264 -crf 16 -preset medium -pix_fmt yuv420p \"%s\"", w, h, num("fps", 60), path.c_str());
        return _popen(cmd, "wb");
    };
    FILE *pipe = film(out), *pipe2 = film(a.count("video2") ? a["video2"] : "");      // the second one is cut open
    FILE* csv = a.count("csv") ? fopen(a["csv"].c_str(), "w") : nullptr;
    if (csv) fprintf(csv, "minutes,kinetic,heat,squash,gravity,drift,r_flat,r_tall,r50,r90,u_mean,u_p99,rho_max,far\n");
    double nextF = gTime, nextS = gTime, nextP = gTime;
    // frame spacing can change with time: "2.4:0.002,10:0.005,99:0.02" (until:spacing, in ks)
    std::vector<std::pair<double, double>> sched;
    if (a.count("sched"))
        for (const char* q = a["sched"].c_str(); q && *q;) {
            double u = 0, v = 0;
            if (sscanf(q, "%lf:%lf", &u, &v) == 2 && v > 0) sched.push_back({u, v});
            q = strchr(q, ',');
            if (q) q++;
        }
    auto gap = [&](double t) {
        for (auto& s : sched) if (t < s.first - 1e-6) return s.second;
        return sched.empty() ? every * (t > 10 ? 3 : 1) : sched.back().second;
    };
    // the camera stops down as the rock gets brighter
    float exp2 = (float)num("exp2", vw.exposure), expA = (float)num("expa", 7), expB = (float)num("expb", 12);
    DWORD t0 = GetTickCount();
    for (;;) {
        bool last = gTime >= end - 1e-6;
        if (gTime >= nextP - 1e-6 || last) {
            Stats s = stats();
            double e = s.ek + s.eth + s.eel + s.ep, dr = (e - e0) / fabs(e0);
            printf("%6.1f min  flat %.2f tall %.2f  r90 %.2f  speed %.2f km/s  heat %.1f MJ/kg  drift %+.2f%%  step %d  %.0fs\n", gTime * 1000 / 60, s.rxy, s.rz, s.r90,
                   sqrt(2 * s.ek / gTotal), s.umean, 100 * dr, gSteps, (GetTickCount() - t0) / 1000.0);
            if (csv) { fprintf(csv, "%g,%g,%g,%g,%g,%g,%g,%g,%g,%g,%g,%g,%g,%g\n", gTime * 1000 / 60, s.ek, s.eth, s.eel, s.ep, dr, s.rxy, s.rz, s.r50, s.r90, s.umean, s.umax, s.rhomax, s.away); fflush(csv); }
            nextP += statEvery;
        }
        bool f = pipe && gTime >= nextF - 1e-6, sh = !shots.empty() && gTime >= nextS - 1e-6;
        if (f || sh) {
            View c = vw;
            c.az += spin * (float)gTime;
            float k = std::min(std::max(((float)gTime - zoom0) / (zoom1 - zoom0), 0.0f), 1.0f);
            c.dist += (dist2 - c.dist) * k * k * (3 - 2 * k);
            k = std::min(std::max(((float)gTime - (float)num("zoom2", 9.5)) / (float)num("zoomt", 7), 0.0f), 1.0f);
            c.dist += (dist3 - c.dist) * k * k * (3 - 2 * k);
            k = std::min(std::max(((float)gTime - expA) / (expB - expA), 0.0f), 1.0f);
            c.exposure *= powf(exp2 / c.exposure, k * k * (3 - 2 * k));
            if (a.count("follow")) {                                    // glide over to the lump
                float glide = std::min(std::max(((float)gTime - (float)num("follow", 6)) / 4, 0.0f), 1.0f);
                c.at = lumpMiddle(fetch(0)) * (glide * glide * (3 - 2 * glide));
            }
            c.open = a.count("open") > 0;
            pt.draw(c);
            if (f) {
                fwrite(pt.px.data(), 1, pt.px.size(), pipe);
                if (pipe2) {
                    View inside = c;
                    inside.open = true;
                    inside.exposure = 1;
                    pt.draw(inside);
                    fwrite(pt.px.data(), 1, pt.px.size(), pipe2);
                    c.open = false;
                    if (sh) pt.draw(c);
                }
                nextF += gap(gTime);
            }
            if (sh) {
                char nm[64];
                snprintf(nm, sizeof nm, "/t%05.0f.bmp", gTime * 1000);
                writeBmp(shots + nm, w, h, pt.px);
                nextS += shotEvery;
            }
        }
        if (a.count("save") && (gTime >= nextSave - 1e-6 || last)) {
            char name[32];
            snprintf(name, sizeof name, "%06.0f.bin", gTime * 1000);
            saveState(a["save"] + name, e0);
            nextSave += saveEvery;
        }
        if (last) break;
        float d = dt;
        if (pipe) d = std::min(d, (float)std::max(nextF - gTime, 1e-5));
        if (!shots.empty()) d = std::min(d, (float)std::max(nextS - gTime, 1e-5));
        step(std::min(d, (float)(end - gTime)), 0, 1);
        dt = nextDt();
    }
    if (a.count("dump")) {
        auto p = fetch(0), v = fetch(1), s = fetch(5);
        V3 mid = lumpMiddle(p);
        FILE* f = fopen(a["dump"].c_str(), "w");
        fprintf(f, "r,z,rho,P,u,ratio,speed,iron,m\n");
        for (uint32_t i = 0; i < N; i++)
            fprintf(f, "%g,%g,%g,%g,%g,%g,%g,%d,%g\n", sqrt(pow(p[i].x - mid.x, 2) + pow(p[i].y - mid.y, 2) + pow(p[i].z - mid.z, 2)), p[i].z - mid.z, s[i].x, s[i].y, v[i].w, s[i].w,
                    sqrt(v[i].x * v[i].x + v[i].y * v[i].y + v[i].z * v[i].z), p[i].w + 0.5 < gIron, massOf(p[i].w));
        fclose(f);
    }
    if (pipe) _pclose(pipe);
    if (pipe2) _pclose(pipe2);
    if (csv) fclose(csv);
    return 0;
}
