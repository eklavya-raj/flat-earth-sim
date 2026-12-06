// flat earth ocean
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <vector>
static const double kPi = 3.14159265358979;
#include "../street/src/ground.h"

struct Square { double depth, pushX, pushY; };
static const double gravity = 1.935;
static double smaller(double a, double b) { return a * b <= 0 ? 0 : fabs(a) < fabs(b) ? a : b; }

int main(int argc, char** argv) {
    double hours = argc > 2 ? atof(argv[2]) : 24, drag = argc > 3 ? atof(argv[3]) : 0.0025, every = (argc > 5 ? atof(argv[5]) : 4) * 60;
    int n = argc > 4 ? atoi(argv[4]) : 800;
    bool selfWater = !(argc > 6 && argv[6][0] == '0');
    double squareSize = 2 * kR / n;
    std::vector<double> tin(2002), phi(2002);
    #pragma omp parallel for schedule(dynamic)
    for (int i = 1; i < 2000; i++) { double d; pull(i * kR / 2000, tin[i], d); }
    tin[2000] = tin[2001] = tin[1999];
    for (int i = 1; i < 2002; i++) phi[i] = phi[i - 1] + (tin[i] + tin[i - 1]) / 2 * kR / 2000;
    auto look = [&](const std::vector<double>& t, double r) { double q = std::min(r / kR * 2000, 2000.0); int i = (int)q; return t[i] + (t[i + 1] - t[i]) * (q - i); };

    // where the sea is rn
    std::vector<uint8_t> map(4096 * 4096 * 3);
    FILE* f = fopen("../map.raw", "rb");
    if (!f || fread(map.data(), 1, map.size(), f) != map.size()) { printf("no map.raw\n"); return 1; }
    fclose(f);
    std::vector<Square> u(n * n), a(n * n), b(n * n);
    std::vector<double> pullX(n * n), pullY(n * n), ph(n * n);
    double wet = 0;
    for (int j = 0; j < n; j++) for (int i = 0; i < n; i++) {
        double x = (i + 0.5) * squareSize - kR, y = (j + 0.5) * squareSize - kR, r = sqrt(x * x + y * y);
        int c = 0, all = 0, s = std::max(1, 4096 / n);
        for (int q = 0; q < s; q++) for (int p = 0; p < s; p++) {
            const uint8_t* m = &map[3 * (4096 * std::min(4095, (int)((j + (q + 0.5) / s) * 4096 / n)) + std::min(4095, (int)((i + (p + 0.5) / s) * 4096 / n)))];
            c += m[2] > m[0] * 1.3 + 8; all++;
        }
        double gi = look(tin, r);
        pullX[j * n + i] = -gi * x / r; pullY[j * n + i] = -gi * y / r; ph[j * n + i] = look(phi, r);
        double w = r < kR - squareSize ? (double)c / all : 0;
        u[j * n + i] = {w, 0, 0}; wet += w;
    }
    double V = 1.335e18, d0 = V / (wet * squareSize * squareSize), e0 = 0;
    for (int k = 0; k < n * n; k++) { u[k].depth *= d0; e0 += u[k].depth * ph[k]; }
    printf("sea covers %.0f%% of the disc, %.2f km deep to start\n", 100 * wet * squareSize * squareSize / (kPi * kR * kR), d0 / 1000);
    f = fopen(argv[1], "wb");
    int hd[2] = {n, 0};
    fwrite(hd, 4, 2, f);
    std::vector<float> out(n * n * 2);
    double t = 0, next = 0, vmaxEver = 0, hmaxEver = 0;

    struct Flow { double water, push, sidePush; };
    std::vector<Flow> flows[2] = {std::vector<Flow>(n * n), std::vector<Flow>(n * n)};
    std::vector<double> canGive(n * n, 1.0);
    auto moveWater = [&](const std::vector<Square>& now, std::vector<Square>& after, const std::vector<Square>& base, double dt) {
        #pragma omp parallel for
        for (int j = 1; j < n - 2; j++) for (int i = 1; i < n - 2; i++) for (int way = 0; way < 2; way++) {
            int next = way ? n : 1, here = j * n + i;
            auto edge = [&](int square, double side, double& depth, double& speed, double& crossSpeed) {
                const Square &before = now[square - next], &middle = now[square], &behind = now[square + next];
                auto speedX = [](const Square& q) { return q.depth > 0.01 ? q.pushX / q.depth : 0; };
                auto speedY = [](const Square& q) { return q.depth > 0.01 ? q.pushY / q.depth : 0; };
                depth = std::max(0.0, middle.depth + side * 0.5 * smaller(middle.depth - before.depth, behind.depth - middle.depth));
                double x = speedX(middle) + side * 0.5 * smaller(speedX(middle) - speedX(before), speedX(behind) - speedX(middle));
                double y = speedY(middle) + side * 0.5 * smaller(speedY(middle) - speedY(before), speedY(behind) - speedY(middle));
                speed = way ? y : x; crossSpeed = way ? x : y;
            };
            double leftDepth, leftSpeed, leftCross, rightDepth, rightSpeed, rightCross;
            edge(here, 1, leftDepth, leftSpeed, leftCross);
            edge(here + next, -1, rightDepth, rightSpeed, rightCross);
            double leftWave = sqrt(gravity * leftDepth), rightWave = sqrt(gravity * rightDepth);
            double slowest = std::min({leftSpeed - leftWave, rightSpeed - rightWave, 0.0});
            double fastest = std::max({leftSpeed + leftWave, rightSpeed + rightWave, 0.0});
            Flow& flow = flows[way][here];
            flow = {0, 0, 0};
            if (fastest - slowest < 1e-9) continue;
            auto blend = [&](double left, double right, double leftFlow, double rightFlow) {
                return (fastest * leftFlow - slowest * rightFlow + slowest * fastest * (right - left)) / (fastest - slowest);
            };
            double leftPush = leftDepth * leftSpeed, rightPush = rightDepth * rightSpeed;
            flow.water = blend(leftDepth, rightDepth, leftPush, rightPush);
            flow.push = blend(leftPush, rightPush, leftPush * leftSpeed + gravity * leftDepth * leftDepth / 2, rightPush * rightSpeed + gravity * rightDepth * rightDepth / 2);
            flow.sidePush = blend(leftDepth * leftCross, rightDepth * rightCross, leftPush * leftCross, rightPush * rightCross);
        }
        // no more free water
        #pragma omp parallel for
        for (int square = n; square < n * n - n; square++) {
            double leaving = std::max(flows[0][square].water, 0.0) + std::max(-flows[0][square - 1].water, 0.0);
            leaving += std::max(flows[1][square].water, 0.0) + std::max(-flows[1][square - n].water, 0.0);
            leaving *= dt / squareSize;

            canGive[square] = leaving > now[square].depth ? now[square].depth / leaving : 1;
        }
        #pragma omp parallel for
        for (int j = 2; j < n - 2; j++) for (int i = 2; i < n - 2; i++) {
            int here = j * n + i;
            Square result = base[here];
            for (int way = 0; way < 2; way++) for (int side = 0; side < 2; side++) {
                int next = way ? n : 1, from = here + (side - 1) * next;
                const Flow& flow = flows[way][from];
                double share = (side ? -1 : 1) * (flow.water > 0 ? canGive[from] : canGive[from + next]) * dt / squareSize;
                result.depth += share * flow.water;
                result.pushX += share * (way ? flow.sidePush : flow.push);
                result.pushY += share * (way ? flow.push : flow.sidePush);
            }
            result.pushX += dt * now[here].depth * pullX[here];
            result.pushY += dt * now[here].depth * pullY[here];
            if (result.depth < 0.01) result.pushX = result.pushY = 0;
            else { // sea floor slows it down
                double speed = sqrt(result.pushX * result.pushX + result.pushY * result.pushY) / result.depth;
                double slowed = 2 / (1 + sqrt(1 + 4 * drag * speed * dt / result.depth));
                result.pushX *= slowed; result.pushY *= slowed;
            }
            after[here] = result;
        }
    };
    // water pulls on itself too ugh
    const int M = 400;
    const double dr = kR / M;
    std::vector<double> area(M, 0), own(M + 2, 0), ownPhi(M + 2, 0);
    std::vector<int> bin(n * n);
    std::vector<double> r0(n * n);
    for (int k = 0; k < n * n; k++) { double x = (k % n + 0.5) * squareSize - kR, y = (k / n + 0.5) * squareSize - kR; r0[k] = sqrt(x * x + y * y); bin[k] = std::min(M - 1, (int)(r0[k] / dr)); area[bin[k]] += squareSize * squareSize; }
    double selfT = -1e9;
    auto selfPull = [&]() {
        std::vector<double> m(M, 0), hh(M, 0);
        for (int k = 0; k < n * n; k++) m[bin[k]] += 1025 * u[k].depth * squareSize * squareSize;
        for (int i = 0; i < M; i++) hh[i] = m[i] / 1025 / std::max(area[i], 1.0);
        #pragma omp parallel for
        for (int i = 0; i < M; i++) {
            double r = (i + 0.5) * dr, a = 0, b = 0;
            for (int j = 0; j < M; j++) {
                if (m[j] <= 0) continue;
                for (int q = 0; q < 4; q++) for (int w = 0; w < 4; w++) {
                    double c = (j + (q + 0.5) / 4) * dr, z = hh[i] * 0.5 - hh[j] * (w + 0.5) / 4, e2 = z * z + dr * dr / 64;
                    double S = (c + r) * (c + r) + e2, D = (c - r) * (c - r) + e2, kk = sqrt(4 * c * r / S), K = std::comp_ellint_1(kk), E = std::comp_ellint_2(kk);
                    a += kG * m[j] / 16 / (kPi * r * sqrt(S)) * (K + (r * r - c * c - e2) / D * E);
                    b -= kG * m[j] / 16 * 2 / kPi * K / sqrt(S);
                }
            }
            own[i] = a; ownPhi[i] = b;
        }
        own[M] = own[M + 1] = own[M - 1];
        #pragma omp parallel for
        for (int k = 0; k < n * n; k++) {
            double r = r0[k], q = std::max(r / dr - 0.5, 0.0); int i = std::min((int)q, M - 1);
            double gi = look(tin, r) + (r < dr / 2 ? own[0] * r / (dr / 2) : own[i] + (own[i + 1] - own[i]) * (q - i)), x = (k % n + 0.5) * squareSize - kR, y = (k / n + 0.5) * squareSize - kR;
            pullX[k] = -gi * x / r; pullY[k] = -gi * y / r;
        }
    };
    for (int step = 0;; step++) {
        if (selfWater && t - selfT >= 60) { selfPull(); selfT = t; }
        double vm = 1, hm = 0, m = 0, e = 0, ke = 0;
        #pragma omp parallel for reduction(max : vm, hm) reduction(+ : m, e, ke)
        for (int k = 0; k < n * n; k++) {
            if (u[k].depth > 0.01) { double v = sqrt(u[k].pushX * u[k].pushX + u[k].pushY * u[k].pushY) / u[k].depth; vm = std::max(vm, v + sqrt(gravity * u[k].depth)); ke += u[k].depth * v * v / 2; }
            hm = std::max(hm, u[k].depth); m += u[k].depth; e += u[k].depth * ph[k] + gravity * u[k].depth * u[k].depth / 2;
        }
        vmaxEver = std::max(vmaxEver, vm); hmaxEver = std::max(hmaxEver, hm);
        if (t >= next - 1e-6) {
            for (int k = 0; k < n * n; k++) { out[2 * k] = (float)u[k].depth; out[2 * k + 1] = u[k].depth > 0.01 ? (float)(sqrt(u[k].pushX * u[k].pushX + u[k].pushY * u[k].pushY) / u[k].depth) : 0; }
            fwrite(out.data(), 4, out.size(), f);
            hd[1]++;
            if ((hd[1] - 1) % 15 == 0)
                printf("%5.1f h  deepest %6.1f km  middle %6.1f km  mean speed %6.0f m/s  water %.4f  energy lost %.2f MJ/kg\n", t / 3600, hm / 1000, u[n / 2 * n + n / 2].depth / 1000, sqrt(2 * ke / m), m * squareSize * squareSize / V, (e0 - e - ke) / m / 1e6), fflush(stdout);
            next += every;
        }
        if (t >= hours * 3600 - 1e-6) break;
        double dt = std::min(0.16 * squareSize / vm, next - t);
        moveWater(u, a, u, dt);
        moveWater(a, b, a, dt);
        #pragma omp parallel for
        for (int k = 0; k < n * n; k++) { u[k].depth = (u[k].depth + b[k].depth) / 2; u[k].pushX = (u[k].pushX + b[k].pushX) / 2; u[k].pushY = (u[k].pushY + b[k].pushY) / 2; }
        t += dt;
    }
    fseek(f, 0, SEEK_SET);
    fwrite(hd, 4, 2, f);
    fclose(f);
    for (int km = 0; km <= 3400; km += 400) { int i = std::min(n - 1, (int)((km * 1e3 + kR) / squareSize)); printf("%d km: %.1f km deep\n", km, u[n / 2 * n + i].depth / 1000); }
    printf("deepest ever %.1f km, %d frames\n", hmaxEver / 1000, hd[1]);
}
