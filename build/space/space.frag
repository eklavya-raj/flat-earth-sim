#version 460
in vec2 uv;
out vec4 oC;
uniform sampler2D uMap, uW0, uW1, uAirT;
uniform vec3 uEye, uF, uR, uU, uSun;
uniform vec2 uTan, uPx;
uniform float uMix, uFlat, uAir, uExp, uTall, uCalm;
const float R = 20.015, THICKNESS = 1.1114, IRON = 0.1962; // thousand km
float h3(vec3 p) { p = fract(p * vec3(0.1031, 0.1030, 0.0973)); p += dot(p, p.yxz + 33.33); return fract((p.x + p.y) * p.z); }
float vn(vec3 p) {
    vec3 i = floor(p), f = fract(p); f = f * f * (3.0 - 2.0 * f);
    return mix(mix(mix(h3(i), h3(i + vec3(1,0,0)), f.x), mix(h3(i + vec3(0,1,0)), h3(i + vec3(1,1,0)), f.x), f.y),
               mix(mix(h3(i + vec3(0,0,1)), h3(i + vec3(1,0,1)), f.x), mix(h3(i + vec3(0,1,1)), h3(i + vec3(1,1,1)), f.x), f.y), f.z);
}
float fbm(vec3 p) { float s = 0.0, a = 0.5; for (int i = 0; i < 6; i++) { s += a * vn(p); p = p * 2.03 + 7.1; a *= 0.5; } return s; }
vec2 water(vec2 p) {
    if (uCalm > 0.5) return vec2(texture(uAirT, vec2(length(p) / 6.0, 0.5)).g, 0.0);
    vec2 q = p / R * 0.5 + 0.5;
    return mix(texture(uW0, q).rg, texture(uW1, q).rg, uMix);
}
float top(vec2 p) { return water(p).x * 0.001 * uTall; }
vec3 sky(vec3 d) {
    vec3 g = d * 260.0, c = floor(g); float r = h3(c);
    if (r < 0.9965) return vec3(0.0);
    vec3 o = fract(g) - 0.5;
    return exp(-dot(o, o) * 22.0) * pow(h3(c + 5.0), 5.0) * mix(vec3(1.0, 0.8, 0.6), vec3(0.7, 0.8, 1.0), h3(c + 9.0)) * 4.0;
}
vec3 one(vec2 q) {
    vec3 ray = normalize(uF + uR * q.x * uTan.x + uU * q.y * uTan.y), camera = uEye;
    camera.z -= THICKNESS / 2.0;
    vec3 sun = uFlat > 0.5 ? uSun : normalize(uSun) * 1e4;
    float hitDistance = 1e9; vec3 normal = vec3(0.0); int surface = 0;
    float across = dot(ray.xy, ray.xy), towards = dot(camera.xy, ray.xy), outside = dot(camera.xy, camera.xy) - R * R, crosses = towards * towards - across * outside, enter = 0.0, leave = 1e9;
    if (crosses > 0.0) {
        enter = (-towards - sqrt(crosses)) / across; leave = (-towards + sqrt(crosses)) / across;
        float z = camera.z + ray.z * enter;
        if (enter > 0.0 && z < 0.0 && z > -THICKNESS) { hitDistance = enter; surface = 2; normal = vec3(normalize((camera + ray * enter).xy), 0.0); }
    }
    float zm = 0.45 * max(uTall, 1.0);
    if (crosses > 0.0 && ray.z < 0.0 && surface == 0) {
        float t0 = max(max((zm - camera.z) / ray.z, enter), 0.0), t1 = min(-camera.z / ray.z, leave), before = t0;
        bool hit = false;
        for (int i = 1; i <= 96; i++) {
            float t = mix(t0, t1, float(i) / 96.0); vec3 point = camera + ray * t;
            if (point.z <= top(point.xy) + 1e-5) {
                float lo = before, hi = t;
                for (int k = 0; k < 8; k++) { float m = (lo + hi) * 0.5; vec3 pm = camera + ray * m; if (pm.z <= top(pm.xy)) hi = m; else lo = m; }
                hitDistance = hi; hit = true; break;
            }
            before = t;
        }
        if (hit && length((camera + ray * hitDistance).xy) < R) surface = 1;
    }
    if (surface == 0 && camera.z < -THICKNESS && ray.z > 0.0) { float t = (-THICKNESS - camera.z) / ray.z; if (length((camera + ray * t).xy) < R) { hitDistance = t; surface = 2; normal = vec3(0, 0, -1); } }
    vec3 colour = vec3(0.0), point = camera + ray * hitDistance;
    if (surface == 0) colour = sky(ray);
    else {
        vec3 surfaceColour, toSun = sun - point; float distanceSquared = dot(toSun, toSun); toSun /= sqrt(distanceSquared);
        float shine = 0.0;
        float sunlight = uFlat > 0.5 ? 25.0 / distanceSquared : 1.0; // 25 bc the sun is 5 up
        if (surface == 2) {
            float grain = fbm(point * vec3(1.6, 1.6, 5.0));
            surfaceColour = mix(vec3(0.13, 0.09, 0.065), vec3(0.30, 0.21, 0.14), grain) * (0.7 + 0.6 * fbm(vec3(point.xy * 0.4, point.z * 9.0)));
            vec3 metal = mix(vec3(0.20, 0.19, 0.18), vec3(0.34, 0.32, 0.30), fbm(vec3(point.xy * 0.8, point.z * 12.0)));
            surfaceColour = mix(metal, surfaceColour, smoothstep(IRON * 0.46, IRON * 0.54, abs(point.z + THICKNESS / 2.0)));
            surfaceColour = mix(surfaceColour, vec3(0.75), smoothstep(-0.12, -0.04, point.z + 0.1 * fbm(point * 3.0)) * step(0.5, abs(normal.x) + abs(normal.y)));
        } else {
            vec2 waterHere = water(point.xy);
            vec3 mapColour = texture(uMap, point.xy / R * 0.5 + 0.5).rgb, land = pow(mapColour, vec3(2.2));
            float sea = smoothstep(0.0, 0.06, mapColour.b - mapColour.r * 1.3 - 0.01);
            vec3 seaFloor = mix(vec3(0.17, 0.14, 0.105), vec3(0.32, 0.27, 0.20), fbm(point * 2.3)) * (0.75 + 0.5 * fbm(point * 11.0));
            seaFloor *= 0.65 + 2.2 * mapColour.g;
            vec3 ground = mix(min(land * 1.5, vec3(0.62)), seaFloor, sea);
            // deep water looks blue
            vec3 seeBottom = exp(-max(waterHere.x - 0.015, 0.0) * vec3(340.0, 60.0, 20.0) * 0.25);
            vec3 waterColour = mix(land * 1.5 + vec3(0.004, 0.008, 0.014), vec3(0.006, 0.026, 0.075), clamp(1.0 - sea + smoothstep(2.0, 8.0, waterHere.x), 0.0, 1.0));
            surfaceColour = mix(waterColour, ground, seeBottom);
            float e = 0.06;
            vec2 slope = vec2(top(point.xy + vec2(e, 0)) - top(point.xy - vec2(e, 0)), top(point.xy + vec2(0, e)) - top(point.xy - vec2(0, e))) / (2.0 * e);
            normal = normalize(vec3(-slope, 1.0));
            float wet = smoothstep(0.003, 0.05, waterHere.x);
            vec2 flowWay = normalize(point.xy + 1e-4);
            float angle = atan(point.y, point.x);
            float streak = fbm(vec3(angle * 90.0, length(point.xy) * 1.1, 3.0)) * 0.45 + fbm(vec3(point.xy * 2.6, 1.0)) * 0.55;
            float foam = wet * smoothstep(0.35, 2.2, waterHere.y) * smoothstep(0.30, 0.85, streak) * 0.75;
            foam = max(foam, wet * smoothstep(0.03, 0.15, length(slope) / max(uTall, 1.0)) * smoothstep(0.1, 0.5, waterHere.y));
            surfaceColour = mix(surfaceColour, vec3(0.62, 0.68, 0.72), clamp(foam, 0.0, 0.85));
            shine = wet * (1.0 - clamp(foam, 0.0, 1.0));
        }
        float facingSun = max(dot(normal, toSun), 0.0);
        if (uFlat < 0.5 && surface == 2) { if (dot(point.xy + normal.xy * 0.01, toSun.xy) < 0.0) facingSun = 0.0; }
        if (uFlat > 0.5 && surface == 2) facingSun = 0.0;
        colour = surfaceColour * (facingSun * 3.0 * sunlight + 0.02 * sunlight);
        vec3 halfway = normalize(toSun - ray);
        colour += shine * (uFlat > 0.5 ? pow(max(dot(normal, halfway), 0.0), 26.0) * 0.045 : pow(max(dot(normal, halfway), 0.0), 900.0) * 0.7) * vec3(1.0, 0.95, 0.85) * sunlight;
        if (surface == 1 && uAir > 0.0) {
            float airAbove = mix(1.0, texture(uAirT, vec2(length(point.xy) / 6.0, 0.5)).r * 5.07, uAir > 1.0 ? 1.0 : 0.0) * min(uAir, 1.0);
            vec3 haze = vec3(0.045, 0.098, 0.235) * airAbove / max(-ray.z, 0.12);
            colour = colour * exp(-haze) + (1.0 - exp(-haze)) * vec3(0.62, 0.78, 1.0) * 0.95 * max(toSun.z, 0.0) * sunlight;
        }
    }
    if (uFlat > 0.5) { // sun is way too bright
        vec3 s = normalize(sun - camera), o = ray - s; float r = length(o), w = atan(dot(o, uU), dot(o, uR));
        float glare = 9.0 * exp(-r * r / 2.6e-5) + 1.5e-4 / (r * r + 3e-5) * exp(-r * 14.0);
        glare += 0.020 / (r * 60.0 + 0.15) * pow(abs(cos(w * 3.0 + 0.4)), 90.0) * exp(-r * 22.0);
        colour += vec3(1.0, 0.965, 0.90) * glare;
    }
    return colour;
}
// magic ring no mass
uniform float uRing, uLift;
float hoop(vec3 p) { vec2 q = abs(vec2(length(p.xy) - R - 0.30, p.z + THICKNESS * 0.5 - uLift)) - vec2(0.06, 0.15); return length(max(q, 0.0)) + min(max(q.x, q.y), 0.0) - 0.08; }
vec3 ring(vec2 q, vec3 col) {
    if (uRing <= 0.0) return col;
    vec3 rd = normalize(uF + uR * q.x * uTan.x + uU * q.y * uTan.y), ro = uEye; ro.z -= THICKNESS / 2.0;
    float a = dot(rd.xy, rd.xy), b = dot(ro.xy, rd.xy), D = b * b - a * (dot(ro.xy, ro.xy) - R * R), stop = 1e9;
    if (D > 0.0) {
        float ti = (-b - sqrt(D)) / a, to = (-b + sqrt(D)) / a, za = -ro.z / rd.z, zb = (-THICKNESS - ro.z) / rd.z, in1 = max(ti, min(za, zb)), out1 = min(to, max(za, zb));
        if (out1 > in1 && in1 > 0.0) stop = in1;
    }
    float t = max(0.0, length(ro) - 32.0), near = 1e9;
    for (int i = 0; i < 140 && t < stop; i++) {
        float d = hoop(ro + rd * t); near = min(near, d);
        if (d < 0.004) {
            vec3 p = ro + rd * t, e = vec3(0.01, 0.0, 0.0);
            vec3 n = normalize(vec3(hoop(p + e.xyy) - hoop(p - e.xyy), hoop(p + e.yxy) - hoop(p - e.yxy), hoop(p + e.yyx) - hoop(p - e.yyx)));
            vec3 L = uFlat > 0.5 ? uSun - p : normalize(uSun) * 1e4; float E = uFlat > 0.5 ? min(25.0 / dot(L, L), 1.0) : 1.0; L = normalize(L);
            float rim = pow(1.0 - max(dot(n, -rd), 0.0), 2.0);
            vec3 c = vec3(0.95, 0.62, 0.20) * (1.1 * max(dot(n, L), 0.0) * E + 0.42 + 0.9 * rim) + vec3(1.0, 0.9, 0.7) * 1.6 * E * pow(max(dot(n, normalize(L - rd)), 0.0), 60.0);
            return mix(col, c, uRing);
        }
        t += max(d * 0.8, 0.01);
        if (t > length(ro) + 34.0 + abs(uLift)) break;
    }
    return col + uRing * vec3(1.0, 0.62, 0.22) * 0.34 * exp(-max(near, 0.0) * 3.2);
}
void main() {
    vec3 s = vec3(0.0);
    for (int i = 0; i < 9; i++) {
        vec2 o = (vec2(i % 3, i / 3) + 0.5) / 3.0 - 0.5;
        vec2 q = uv * 2.0 - 1.0 + o * uPx * 2.0;
        vec3 c = ring(q, one(q)) * uExp;
        c = c / (1.0 + max(c.r, max(c.g, c.b)) * 0.25);
        s += (c * (2.51 * c + 0.03)) / (c * (2.43 * c + 0.59) + 0.14);
    }
    oC = vec4(pow(clamp(s / 9.0, 0.0, 1.0), vec3(1.0 / 2.2)), 1.0);
}
