// everything that falls over on a flat earth lol
#pragma once
static const double kG = 6.674e-11, kR = 20015e3; // G and how far the edge is

// one earth but squished
struct Layer { double thickness, density; };
static const double earthMass = 5.972e24, ironShare = 0.325, discArea = kPi * kR * kR;
static const double rockHalf = (1 - ironShare) * earthMass / (discArea * 3500) / 2;
static const Layer layers[3] = {{rockHalf, 3500}, {ironShare * earthMass / (discArea * 7860), 7860}, {rockHalf, 3500}};

// chop it into rings and add them all up
static void pull(double fromMiddle, double& sidewaysPull, double& downPull) {
    static const double point[4] = {0.1834346425, 0.5255324099, 0.7966664774, 0.9602898565};
    static const double weight[4] = {0.3626837834, 0.3137066459, 0.2223810345, 0.1012285363};
    sidewaysPull = downPull = 0;
    double layerTop = 1;
    for (const Layer& layer : layers) {
        std::vector<double> ringEdges, depthEdges;
        for (int k = 0; k < 34; k++) {
            ringEdges.push_back(fromMiddle - fromMiddle * pow(0.5, k));
            ringEdges.push_back(fromMiddle + (kR - fromMiddle) * pow(0.5, k));
            depthEdges.push_back(layerTop + layer.thickness * pow(0.5, k));
        }
        ringEdges.push_back(fromMiddle);
        depthEdges.push_back(layerTop);
        std::sort(ringEdges.begin(), ringEdges.end());
        std::sort(depthEdges.begin(), depthEdges.end());
        for (size_t i = 0; i + 1 < ringEdges.size(); i++) for (size_t j = 0; j + 1 < depthEdges.size(); j++) {
            double halfWidth = (ringEdges[i + 1] - ringEdges[i]) / 2, halfDepth = (depthEdges[j + 1] - depthEdges[j]) / 2;
            if (halfWidth <= 0 || halfDepth <= 0) continue;
            for (int a = 0; a < 8; a++) for (int b = 0; b < 8; b++) {
                double ringRadius = ringEdges[i] + halfWidth * (1 + (a < 4 ? point[a] : -point[a - 4]));
                double depth = depthEdges[j] + halfDepth * (1 + (b < 4 ? point[b] : -point[b - 4]));
                double share = halfWidth * weight[a & 3] * halfDepth * weight[b & 3];
                double ringMass = layer.density * 2 * kPi * ringRadius * share;
                double farSide = pow(ringRadius + fromMiddle, 2) + depth * depth;
                double nearSide = pow(ringRadius - fromMiddle, 2) + depth * depth;
                double shape = sqrt(4 * ringRadius * fromMiddle / farSide);
                double ellipticK = std::comp_ellint_1(std::min(shape, 1 - 1e-15));
                double ellipticE = std::comp_ellint_2(std::min(shape, 1.0));
                double ringPull = kG * ringMass / (kPi * sqrt(farSide));
                double tilt = (pow(fromMiddle, 2) - pow(ringRadius, 2) - depth * depth) / nearSide;
                double sideShare = ellipticK + tilt * ellipticE;

                downPull += ringPull * 2 * depth * ellipticE / nearSide;
                if (fromMiddle > 0) sidewaysPull += ringPull / fromMiddle * sideShare;
            }
        }
        layerTop += layer.thickness;
    }
}

struct Ball { double position[3], speed[3], spin[3], turn[4], radius; };
struct Car { double x, z, speed, wheelAngle, grip, halfLength; int model, code; bool brake; };
struct Ground {
    double sidewaysPull = 0, downPull = 1.935, grip = 0.7, bounce = 0.55, airDensity = 1.2;
    std::vector<Ball> balls;
    std::vector<Car> cars;
    std::vector<double> boxes;   // parked stuff that doesnt move. lo xyz then hi xyz
    std::vector<float> wheelRadius;

    static void cross(const double* a, const double* b, double* out) {
        out[0] = a[1] * b[2] - a[2] * b[1];
        out[1] = a[2] * b[0] - a[0] * b[2];
        out[2] = a[0] * b[1] - a[1] * b[0];
    }
    void touch(Ball& ball, const double* normal, double overlap, const double* wallSpeed, double bounciness) {
        double contact[3], fromSpin[3], slide[3], slideSpeed = 0;
        double toContact[3] = {-normal[0] * ball.radius, -normal[1] * ball.radius, -normal[2] * ball.radius};
        cross(ball.spin, toContact, fromSpin);
        for (int k = 0; k < 3; k++) {
            ball.position[k] += normal[k] * overlap;
            contact[k] = ball.speed[k] - wallSpeed[k] + fromSpin[k];
        }
        double hitSpeed = contact[0] * normal[0] + contact[1] * normal[1] + contact[2] * normal[2];
        if (hitSpeed >= 0) return;
        double bounceBack = -hitSpeed * (1 + (hitSpeed < -0.35 ? bounciness : 0));
        for (int k = 0; k < 3; k++) {
            slide[k] = contact[k] - hitSpeed * normal[k];
            slideSpeed += slide[k] * slide[k];
            ball.speed[k] += bounceBack * normal[k];
        }
        slideSpeed = sqrt(slideSpeed);
        if (slideSpeed < 1e-12) return;

        double friction = std::min(grip * bounceBack, slideSpeed * 2 / 7); // makes it roll

        double change[3], newSpin[3];
        for (int k = 0; k < 3; k++) change[k] = -slide[k] / slideSpeed * friction;
        cross(toContact, change, newSpin);
        for (int k = 0; k < 3; k++) {
            ball.speed[k] += change[k];
            ball.spin[k] += newSpin[k] / (0.4 * ball.radius * ball.radius);
        }
    }
    // push the ball out of the box, works even if it got all the way in
    void hitBox(Ball& ball, const double* low, const double* high, const double* boxSpeed, double bounciness) {
        double normal[3], distance = 0;
        for (int k = 0; k < 3; k++) { normal[k] = ball.position[k] - std::min(std::max(ball.position[k], low[k]), high[k]); distance += normal[k] * normal[k]; }
        distance = sqrt(distance);
        if (distance >= ball.radius) return;
        double overlap;
        if (distance > 1e-9) {
            for (double& x : normal) x /= distance;
            overlap = ball.radius - distance;
        } else {
            int face = 0; double best = 1e30, sign = 1;
            for (int k = 0; k < 3; k++) {
                double a = ball.position[k] - low[k], b = high[k] - ball.position[k];
                if (a < best) { best = a; face = k; sign = -1; }
                if (b < best) { best = b; face = k; sign = 1; }
            }
            normal[0] = normal[1] = normal[2] = 0; normal[face] = sign;
            overlap = best + ball.radius;
        }
        touch(ball, normal, overlap, boxSpeed, bounciness);
    }
    void hit(Ball& a, Ball& b) {
        double normal[3], distance = 0;
        for (int k = 0; k < 3; k++) { normal[k] = a.position[k] - b.position[k]; distance += normal[k] * normal[k]; }
        double touching = a.radius + b.radius;
        if (distance >= touching * touching || distance < 1e-12) return;
        distance = sqrt(distance);
        double massA = pow(a.radius, 3), massB = pow(b.radius, 3), hitSpeed = 0;
        for (int k = 0; k < 3; k++) { normal[k] /= distance; hitSpeed += (a.speed[k] - b.speed[k]) * normal[k]; }
        double push = hitSpeed < 0 ? -hitSpeed * (1 + (hitSpeed < -0.35 ? bounce : 0)) / (1 / massA + 1 / massB) : 0;
        for (int k = 0; k < 3; k++) {
            a.speed[k] += push / massA * normal[k]; b.speed[k] -= push / massB * normal[k];
            a.position[k] += normal[k] * (touching - distance) * massB / (massA + massB);
            b.position[k] -= normal[k] * (touching - distance) * massA / (massA + massB);
        }
    }
    void step(double dt) {
        static const double up[3] = {0, 1, 0}, still[3] = {0, 0, 0};
        for (auto& car : cars) {
            // no brakes means bye
            double hold = (car.brake ? car.grip : 0.01) * downPull, before = car.speed;
            if (car.speed == 0 && sidewaysPull <= hold) continue;
            car.speed += (-sidewaysPull + (car.speed > 0 ? -hold : hold)) * dt;
            if (before < 0 && car.speed > 0) car.speed = 0;
            car.z += (before + car.speed) / 2 * dt;
            if (!car.brake) car.wheelAngle += (before + car.speed) / 2 * dt / wheelRadius[car.model] * (car.code & 2 ? -1 : 1);
        }
        for (auto& a : cars) for (auto& b : cars)
            if (&a != &b && fabs(a.x - b.x) < 1.8 && a.z < b.z && b.z - a.z < a.halfLength + b.halfLength) {
                double overlap = a.halfLength + b.halfLength - (b.z - a.z), middle = (a.speed + b.speed) / 2, apart = (a.speed - b.speed) / 2;
                b.z += overlap;
                if (apart > 0) continue;
                a.speed = middle - 0.15 * apart; b.speed = middle + 0.15 * apart;
            }
        double gravity[3] = {0, -downPull, -sidewaysPull};
        for (auto& ball : balls) {
            for (int k = 0; k < 3; k++) { ball.position[k] += ball.speed[k] * dt + gravity[k] * dt * dt / 2; ball.speed[k] += gravity[k] * dt; }
            // 1100 is rubber
            double fast = sqrt(pow(ball.speed[0], 2) + pow(ball.speed[1], 2) + pow(ball.speed[2], 2)), drag = 0.5 * airDensity * 0.47 / (1100 * 4 / 3.0 * ball.radius);
            for (int k = 0; k < 3; k++) ball.speed[k] -= drag * fast * ball.speed[k] * dt;
            double q[4] = {ball.turn[0], ball.turn[1], ball.turn[2], ball.turn[3]}, *w = ball.spin;
            ball.turn[0] += dt / 2 * (-w[0] * q[1] - w[1] * q[2] - w[2] * q[3]);
            ball.turn[1] += dt / 2 * (w[0] * q[0] + w[1] * q[3] - w[2] * q[2]);
            ball.turn[2] += dt / 2 * (w[1] * q[0] + w[2] * q[1] - w[0] * q[3]);
            ball.turn[3] += dt / 2 * (w[2] * q[0] + w[0] * q[2] - w[1] * q[1]);
            double length = sqrt(pow(ball.turn[0], 2) + pow(ball.turn[1], 2) + pow(ball.turn[2], 2) + pow(ball.turn[3], 2));
            for (double& x : ball.turn) x /= length;
        }
        for (size_t i = 0; i < balls.size(); i++) for (size_t j = i + 1; j < balls.size(); j++) hit(balls[i], balls[j]);
        for (auto& ball : balls) {
            if (ball.position[1] < ball.radius) touch(ball, up, ball.radius - ball.position[1], still, bounce);
            for (int side = -1; side <= 1; side += 2) {
                double normal[3] = {(double)-side, 0, 0}, overlap = side * ball.position[0] + ball.radius - 7.8;
                if (overlap > 0) touch(ball, normal, overlap, still, bounce);
            }
            for (auto& car : cars) {
                double low[3] = {car.x - 0.9, 0.2, car.z - car.halfLength}, high[3] = {car.x + 0.9, 1.4, car.z + car.halfLength}, carSpeed[3] = {0, 0, car.speed};
                hitBox(ball, low, high, carSpeed, 0.3);
            }
            for (size_t i = 0; i + 5 < boxes.size(); i += 6) hitBox(ball, &boxes[i], &boxes[i + 3], still, 0.3);
        }
    }
};
