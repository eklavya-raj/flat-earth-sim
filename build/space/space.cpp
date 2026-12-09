// the whole disc from space: real map, simulated water, and the flat earth sun
// space.exe path.txt out.mp4 [frames folder] [every n-th frame]
#include "gl.h"
static const double PI = 3.14159265358979;
static std::vector<std::map<std::string, double>> keys;
static double val(const char* n, double t, double d) {
    const std::map<std::string, double>*a = nullptr, *b = nullptr;
    for (auto& k : keys) if (k.count(n)) { if (k.at("t") <= t) a = &k; else if (!b) b = &k; }
    if (!a) return b ? b->at(n) : d;
    if (!b) return a->at(n);
    double u = (t - a->at("t")) / (b->at("t") - a->at("t"));
    if (strcmp(n, "hour") && strcmp(n, "sun")) u = u * u * (3 - 2 * u);
    return a->at(n) + (b->at(n) - a->at(n)) * u;
}
int main(int argc, char** argv) {
    double end = 0, fps = 60;
    int W = 1920, H = 1080;
    std::ifstream in(argv[1]);
    for (std::string l, w; std::getline(in, l);) {
        std::istringstream s(l);
        if (!(s >> w)) continue;
        if (w == "end") s >> end;
        else if (w == "fps") s >> fps;
        else if (w == "size") s >> W >> H;
        else if (w == "key") { std::map<std::string, double> k; double x; while (s >> w >> x) k[w] = x; keys.push_back(k); }
    }
    WNDCLASSA wc = {};
    wc.style = CS_OWNDC; wc.lpfnWndProc = DefWindowProcA; wc.hInstance = GetModuleHandleA(nullptr); wc.lpszClassName = "space";
    RegisterClassA(&wc);
    HDC dc = GetDC(CreateWindowA("space", "space", WS_OVERLAPPEDWINDOW, 0, 0, 64, 64, nullptr, nullptr, wc.hInstance, nullptr));
    PIXELFORMATDESCRIPTOR pfd = {};
    pfd.nSize = sizeof pfd; pfd.nVersion = 1; pfd.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER; pfd.cColorBits = 32;
    SetPixelFormat(dc, ChoosePixelFormat(dc, &pfd), &pfd);
    wglMakeCurrent(dc, wglCreateContext(dc));
    if (!loadGl()) return 1;
    GLuint vao;
    glGenVertexArrays(1, &vao);
    glBindVertexArray(vao);
    GLuint p = link({compile(0x8B31, "#version 460\nout vec2 uv; void main() { uv = vec2((gl_VertexID << 1) & 2, gl_VertexID & 2); gl_Position = vec4(uv * 2.0 - 1.0, 0.0, 1.0); }"), compile(0x8B30, readFile("space.frag"))});
    auto tex = [&](int w, int h, GLenum i, GLenum f, GLenum t, const void* d, bool mip) {
        GLuint x;
        glGenTextures(1, &x);
        glBindTexture(GL_TEXTURE_2D, x);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glTexImage2D(GL_TEXTURE_2D, 0, i, w, h, 0, f, t, d);
        if (mip) glGenerateMipmap(GL_TEXTURE_2D);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, mip ? GL_LINEAR_MIPMAP_LINEAR : GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, 0x812F);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, 0x812F);
        return x;
    };
    std::string m = readFile("../map.raw");
    GLuint map = tex(4096, 4096, GL_RGB8, GL_RGB, GL_UNSIGNED_BYTE, m.data(), true);
    // water frames, 5 simulated minutes apart: depth and speed, in km
    FILE* wf = fopen("../water/ocean.bin", "rb");
    int hd[2] = {1, 1};
    if (!wf || fread(hd, 4, 2, wf) != 2) { printf("no ocean.bin\n"); return 1; }
    int n = hd[0];
    std::vector<float> fr((size_t)n * n * 2);
    GLuint wt[2] = {tex(n, n, 0x8230, 0x8227, GL_FLOAT, nullptr, false), tex(n, n, 0x8230, 0x8227, GL_FLOAT, nullptr, false)};
    int have[2] = {-1, -1};
    auto water = [&](int s, int k) {
        if (have[s] == k) return;
        _fseeki64(wf, 8 + (long long)k * n * n * 8, SEEK_SET);
        if (fread(fr.data(), 4, fr.size(), wf) != fr.size()) printf("water frame %d missing\n", k);
        for (float& x : fr) x *= 0.001f;
        glBindTexture(GL_TEXTURE_2D, wt[s]);
        glTexImage2D(GL_TEXTURE_2D, 0, 0x8230, n, n, 0, 0x8227, GL_FLOAT, fr.data());
        have[s] = k;
    };
    std::vector<float> air(1024, 0);
    std::ifstream af("../../checks/ocean_profile.csv");
    std::string l;
    std::getline(af, l);
    std::vector<std::pair<double, double>> pr, dp;
    while (std::getline(af, l)) { double a, b, c; if (sscanf(l.c_str(), "%lf,%lf,%lf", &a, &b, &c) == 3) { pr.push_back({a, c}); dp.push_back({a, b}); } }
    for (int i = 0; i < 512; i++) {
        double km = (i + 0.5) / 512 * 6000;
        size_t k = 1;
        while (k + 1 < pr.size() && pr[k].first < km) k++;
        double u = std::min((km - pr[k - 1].first) / (pr[k].first - pr[k - 1].first), 1.0);
        air[2 * i] = (float)(pr[k - 1].second + (pr[k].second - pr[k - 1].second) * u);
        air[2 * i + 1] = (float)(dp[k - 1].second + (dp[k].second - dp[k - 1].second) * u);
    }
    GLuint at = tex(512, 1, 0x8230, 0x8227, GL_FLOAT, air.data(), false);
    GLuint out = tex(W, H, GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, nullptr, false), fb;
    glGenFramebuffers(1, &fb);
    glBindFramebuffer(FBO, fb);
    glFramebufferTexture2D(FBO, COL0, GL_TEXTURE_2D, out, 0);
    std::string frames = argc > 3 ? argv[3] : "";
    int skip = argc > 4 ? atoi(argv[4]) : 1;
    FILE* pipe = nullptr;
    char cmd[1024];
    if (strcmp(argv[2], "-")) {
        snprintf(cmd, sizeof cmd, "ffmpeg -y -loglevel error -f rawvideo -pix_fmt bgr24 -s %dx%d -r %g -i - -vf vflip,scale=out_color_matrix=bt709:out_range=tv -c:v libx264 -crf 14 -preset medium -pix_fmt yuv420p -colorspace bt709 -color_primaries bt709 -color_trc bt709 \"%s\"", W, H, fps, argv[2]);
        pipe = _popen(cmd, "wb");
    }
    std::vector<uint8_t> px((size_t)W * H * 3);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    for (int f = 0; f < (int)(end * fps + 0.5); f += skip) {
        double t = f / fps, az = val("az", t, 0) * PI / 180, el = val("el", t, 30) * PI / 180, d = val("dist", t, 60);
        V3 to = {(float)val("tx", t, 0), (float)val("ty", t, 0), (float)val("tz", t, 0)};
        V3 eye = to + V3{(float)(d * cos(el) * sin(az)), (float)(-d * cos(el) * cos(az)), (float)(d * sin(el))};
        V3 F = norm(to - eye), R = norm(cross(F, {0, 0, 1})), U = cross(R, F);
        double k = std::min(std::max(val("hour", t, 0) * 12, 0.0), hd[1] - 1.001);
        water(0, (int)k);
        water(1, (int)k + 1);
        double s = val("sun", t, 0) * PI / 180, fl = val("flat", t, 0) >= 0.5;
        V3 sun = fl ? V3{(float)(10.0075 * cos(s)), (float)(10.0075 * sin(s)), 5.0f} : norm({-0.75f, -0.35f, 0.62f});
        glBindFramebuffer(FBO, fb);
        glViewport(0, 0, W, H);
        glUseProgram(p);
        GLuint ts[4] = {map, wt[0], wt[1], at};
        const char* nm[4] = {"uMap", "uW0", "uW1", "uAirT"};
        for (int i = 0; i < 4; i++) { glActiveTexture(0x84C0 + i); glBindTexture(GL_TEXTURE_2D, ts[i]); glUniform1i(loc(p, nm[i]), i); }
        glActiveTexture(0x84C0);
        float th = (float)tan(val("fov", t, 42) * PI / 360);
        glUniform3f(loc(p, "uEye"), eye.x, eye.y, eye.z);
        glUniform3f(loc(p, "uF"), F.x, F.y, F.z);
        glUniform3f(loc(p, "uR"), R.x, R.y, R.z);
        glUniform3f(loc(p, "uU"), U.x, U.y, U.z);
        glUniform3f(loc(p, "uSun"), sun.x, sun.y, sun.z);
        glUniform2f(loc(p, "uTan"), th * W / H, th);
        glUniform2f(loc(p, "uPx"), 1.0f / W, 1.0f / H);
        glUniform1f(loc(p, "uMix"), (float)(k - (int)k));
        glUniform1f(loc(p, "uFlat"), (float)fl);
        glUniform1f(loc(p, "uAir"), (float)val("air", t, 0));
        glUniform1f(loc(p, "uRing"), (float)val("ring", t, 1));
        glUniform1f(loc(p, "uLift"), (float)val("lift", t, 0));
        glUniform1f(loc(p, "uExp"), (float)val("exp", t, 1));
        glUniform1f(loc(p, "uTall"), (float)val("tall", t, 1));
        glUniform1f(loc(p, "uCalm"), val("calm", t, 0) >= 0.5 ? 1.0f : 0.0f);
        glDrawArrays(GL_TRIANGLES, 0, 3);
        glReadPixels(0, 0, W, H, 0x80E0, GL_UNSIGNED_BYTE, px.data());
        if (pipe) fwrite(px.data(), 1, px.size(), pipe);
        if (!frames.empty()) {
            char nb[300];
            snprintf(nb, sizeof nb, "%s/%05d.bmp", frames.c_str(), f);
            FILE* o = fopen(nb, "wb");
            uint8_t hh[54] = {'B', 'M'};
            auto put = [&](int q, uint32_t v) { memcpy(hh + q, &v, 4); };
            put(2, 54 + (uint32_t)px.size()); put(10, 54); put(14, 40); put(18, W); put(22, H); put(34, (uint32_t)px.size());
            hh[26] = 1; hh[28] = 24;
            fwrite(hh, 1, 54, o); fwrite(px.data(), 1, px.size(), o); fclose(o);
        }
    }
    if (pipe) _pclose(pipe);
}
