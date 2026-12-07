#version 460
in vec2 uv;
out vec4 oC;
uniform sampler2D uMap, uW0, uW1, uAirT;     // today's map, two water frames (depth km, speed km/s), air by distance
uniform vec3 uEye, uF, uR, uU, uSun;         // Mm
uniform vec2 uTan, uPx;
uniform float uMix, uFlat, uAir, uExp, uTall, uCalm;
const float R = 20.015, T = 4.813;
float h3(vec3 p) { p = fract(p * vec3(0.1031, 0.1030, 0.0973)); p += dot(p, p.yxz + 33.33); return fract((p.x + p.y) * p.z); }
float vn(vec3 p) {
    vec3 i = floor(p), f = fract(p); f = f * f * (3.0 - 2.0 * f);
    return mix(mix(mix(h3(i), h3(i + vec3(1,0,0)), f.x), mix(h3(i + vec3(0,1,0)), h3(i + vec3(1,1,0)), f.x), f.y),
               mix(mix(h3(i + vec3(0,0,1)), h3(i + vec3(1,0,1)), f.x), mix(h3(i + vec3(0,1,1)), h3(i + vec3(1,1,1)), f.x), f.y), f.z);
}
float fbm(vec3 p) { float s = 0.0, a = 0.5; for (int i = 0; i < 6; i++) { s += a * vn(p); p = p * 2.03 + 7.1; a *= 0.5; } return s; }
vec2 water(vec2 p) {
    if (uCalm > 0.5) return vec2(texture(uAirT, vec2(length(p) / 6.0, 0.5)).g, 0.0);   // after it has settled
    vec2 q = p / R * 0.5 + 0.5;
    return mix(texture(uW0, q).rg, texture(uW1, q).rg, uMix);
}
float top(vec2 p) { return water(p).x * 0.001 * uTall; }         // km to Mm
vec3 sky(vec3 d) {
    vec3 g = d * 260.0, c = floor(g); float r = h3(c);
    if (r < 0.9965) return vec3(0.0);
    vec3 o = fract(g) - 0.5;
    return exp(-dot(o, o) * 22.0) * pow(h3(c + 5.0), 5.0) * mix(vec3(1.0, 0.8, 0.6), vec3(0.7, 0.8, 1.0), h3(c + 9.0)) * 4.0;
}
vec3 one(vec2 q) {
    vec3 rd = normalize(uF + uR * q.x * uTan.x + uU * q.y * uTan.y), ro = uEye;
    ro.z -= T / 2.0;                                              // top face at 0
    vec3 sun = uFlat > 0.5 ? uSun : normalize(uSun) * 1e4;
    float best = 1e9; vec3 n = vec3(0.0); int what = 0;
    // sides
    float a = dot(rd.xy, rd.xy), b = dot(ro.xy, rd.xy), c = dot(ro.xy, ro.xy) - R * R, D = b * b - a * c, tin = 0.0, tout = 1e9;
    if (D > 0.0) {
        tin = (-b - sqrt(D)) / a; tout = (-b + sqrt(D)) / a;
        float z = ro.z + rd.z * tin;
        if (tin > 0.0 && z < 0.0 && z > -T) { best = tin; what = 2; n = vec3(normalize((ro + rd * tin).xy), 0.0); }
    }
    // top, walking down through the water's height
    float zm = 0.45 * max(uTall, 1.0);
    if (D > 0.0 && rd.z < 0.0 && what == 0) {
        float t0 = max(max((zm - ro.z) / rd.z, tin), 0.0), t1 = min(-ro.z / rd.z, tout), tp = t0;
        bool hit = false;
        for (int i = 1; i <= 96; i++) {
            float t = mix(t0, t1, float(i) / 96.0); vec3 p = ro + rd * t;
            if (p.z <= top(p.xy) + 1e-5) {
                float lo = tp, hi = t;
                for (int k = 0; k < 8; k++) { float m = (lo + hi) * 0.5; vec3 pm = ro + rd * m; if (pm.z <= top(pm.xy)) hi = m; else lo = m; }
                best = hi; hit = true; break;
            }
            tp = t;
        }
        if (hit && length((ro + rd * best).xy) < R) what = 1;
    }
    if (what == 0 && ro.z < -T && rd.z > 0.0) { float t = (-T - ro.z) / rd.z; if (length((ro + rd * t).xy) < R) { best = t; what = 2; n = vec3(0, 0, -1); } }
    vec3 col = vec3(0.0), p = ro + rd * best;
    if (what == 0) col = sky(rd);
    else {
        vec3 alb, L = sun - p; float d2 = dot(L, L); L /= sqrt(d2);
        float spec = 0.0, E = uFlat > 0.5 ? 25.0 / d2 : 1.0;      // flat sun: as bright as ours right underneath
        if (what == 2) {
            float y = fbm(p * vec3(1.6, 1.6, 5.0));
            alb = mix(vec3(0.13, 0.09, 0.065), vec3(0.30, 0.21, 0.14), y) * (0.7 + 0.6 * fbm(vec3(p.xy * 0.4, p.z * 9.0)));
            alb = mix(alb, vec3(0.75), smoothstep(-0.12, -0.04, p.z + 0.1 * fbm(p * 3.0)) * step(0.5, abs(n.x) + abs(n.y)));
        } else {
            vec2 w = water(p.xy);
            vec3 raw = texture(uMap, p.xy / R * 0.5 + 0.5).rgb, land = pow(raw, vec3(2.2));
            float sea = smoothstep(0.0, 0.06, raw.b - raw.r * 1.3 - 0.01);
            vec3 bed = mix(vec3(0.17, 0.14, 0.105), vec3(0.32, 0.27, 0.20), fbm(p * 2.3)) * (0.75 + 0.5 * fbm(p * 11.0));
            bed *= 0.65 + 2.2 * raw.g;             // keeps the ridges you can see on the map
            vec3 ground = mix(min(land * 1.5, vec3(0.62)), bed, sea);
            // blue light goes deepest, so deep water is blue (clear ocean, per km)
            vec3 dep = exp(-max(w.x - 0.015, 0.0) * vec3(340.0, 60.0, 20.0) * 0.25);
            vec3 blue = mix(land * 1.5 + vec3(0.004, 0.008, 0.014), vec3(0.006, 0.026, 0.075), clamp(1.0 - sea + smoothstep(2.0, 8.0, w.x), 0.0, 1.0));
            alb = mix(blue, ground, dep);
            float e = 0.06;
            vec2 gr = vec2(top(p.xy + vec2(e, 0)) - top(p.xy - vec2(e, 0)), top(p.xy + vec2(0, e)) - top(p.xy - vec2(0, e))) / (2.0 * e);
            n = normalize(vec3(-gr, 1.0));
            float wet = smoothstep(0.003, 0.05, w.x);
            vec2 fl = normalize(p.xy + 1e-4);
            float ang = atan(p.y, p.x);
            float streak = fbm(vec3(ang * 90.0, length(p.xy) * 1.1, 3.0)) * 0.45 + fbm(vec3(p.xy * 2.6, 1.0)) * 0.55;
            float foam = wet * smoothstep(0.35, 2.2, w.y) * smoothstep(0.30, 0.85, streak) * 0.75;
            foam = max(foam, wet * smoothstep(0.03, 0.15, length(gr) / max(uTall, 1.0)) * smoothstep(0.1, 0.5, w.y));
            alb = mix(alb, vec3(0.62, 0.68, 0.72), clamp(foam, 0.0, 0.85));
            spec = wet * (1.0 - clamp(foam, 0.0, 1.0));
        }
        float nl = max(dot(n, L), 0.0);
        if (uFlat < 0.5 && what == 2) { vec3 q2 = p + n * 0.01; float a2 = dot(L.xy, L.xy), b2 = dot(q2.xy, L.xy); if (b2 < 0.0) nl = 0.0; }
        if (uFlat > 0.5 && what == 2) nl = 0.0;                   // the lamp is above the top face
        col = alb * (nl * 3.0 * E + 0.02 * E);
        vec3 hv = normalize(L - rd);
        col += spec * pow(max(dot(n, hv), 0.0), 900.0) * 0.7 * vec3(1.0, 0.95, 0.85) * E;
        if (what == 1 && uAir > 0.0) {                            // air: rayleigh, by how much of it is overhead
            float atm = mix(1.0, texture(uAirT, vec2(length(p.xy) / 6.0, 0.5)).r, uAir > 1.0 ? 1.0 : 0.0) * min(uAir, 1.0);
            vec3 tau = vec3(0.045, 0.098, 0.235) * atm / max(-rd.z, 0.12);
            col = col * exp(-tau) + (1.0 - exp(-tau)) * vec3(0.62, 0.78, 1.0) * 0.95 * max(L.z, 0.0) * E;
        }
    }
    if (uFlat > 0.5) {                                            // the little sun itself, 46 km across
        vec3 s = sun - ro; float ts = dot(s, rd);
        if (ts > 0.0 && ts < best) { float d = length(s - rd * ts); col += vec3(1.0, 0.86, 0.62) * (6.0 * smoothstep(0.07, 0.05, d) + 0.010 / (d * d + 0.012)); }
    }
    return col;
}
void main() {
    vec3 s = vec3(0.0);
    for (int i = 0; i < 9; i++) {
        vec2 o = (vec2(i % 3, i / 3) + 0.5) / 3.0 - 0.5;
        vec3 c = one(uv * 2.0 - 1.0 + o * uPx * 2.0) * uExp;
        c = c / (1.0 + max(c.r, max(c.g, c.b)) * 0.25);
        s += (c * (2.51 * c + 0.03)) / (c * (2.43 * c + 0.59) + 0.14);
    }
    oC = vec4(pow(clamp(s / 9.0, 0.0, 1.0), vec3(1.0 / 2.2)), 1.0);
}
