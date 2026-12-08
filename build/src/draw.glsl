#ifdef VERT_SPLAT
layout(std430, binding = 0) buffer B0 { vec4 pos[]; };
layout(std430, binding = 1) buffer B1 { vec4 vel[]; };
layout(std430, binding = 13) buffer B13 { vec4 nrm[]; };
layout(std430, binding = 14) buffer B14 { vec4 orig[]; };
uniform mat4 uView, uProj;
layout(std430, binding = 5) buffer B5 { vec4 sta[]; };
layout(std430, binding = 16) buffer B16 { vec4 old2[]; };
uniform float uRad, uPix, uSmall;
uniform int uIronCount;
uniform vec4 uKnife;      // cut-open view: everything on this side of the plane is hidden
flat out float vIron;
flat out float vR;
flat out vec3 vC;
flat out vec4 vO;
flat out vec4 vN;
void main() {
    vec4 p = pos[gl_VertexID];
    vec4 c = uView * vec4(p.xyz, 1.0);
    vC = c.xyz;
    vO = orig[int(p.w + 0.5)];
    vN = vec4(nrm[gl_VertexID].xyz, old2[gl_VertexID].w);
    gl_Position = uProj * c;
    vIron = p.w + 0.5 < float(uIronCount) ? 1.0 : 0.0;
    if (dot(p.xyz, uKnife.xyz) > uKnife.w) gl_Position = vec4(2.0, 2.0, 2.0, 1.0);
    vR = uRad * clamp(sta[gl_VertexID].w * 2.6, uSmall, 1.0);   // loose spray gets small
    gl_PointSize = max(vR * uPix / gl_Position.w, 1.5);
}
#endif
#ifdef FRAG_DEPTH
flat in vec3 vC;
flat in float vR;
out float oD;
void main() {
    vec2 q = gl_PointCoord * 2.0 - 1.0;
    float r = dot(q, q);
    if (r > 1.0) discard;
    oD = -vC.z - vR * sqrt(1.0 - r);
}
#endif
#ifdef FRAG_ATTR
flat in vec3 vC;
flat in vec4 vO;
flat in vec4 vN;
flat in float vR;
flat in float vIron;
uniform mat4 uView;
uniform float uRad;
uniform sampler2D uDepth;
layout(location = 0) out vec4 o0;
layout(location = 1) out vec4 o1;
layout(location = 2) out vec4 o2;
void main() {
    vec2 q = gl_PointCoord * 2.0 - 1.0;
    float r = dot(q, q);
    if (r > 1.0) discard;
    float z = -vC.z - vR * sqrt(1.0 - r);
    float front = texelFetch(uDepth, ivec2(gl_FragCoord.xy), 0).r;
    if (z > front + uRad * 0.9) discard;
    float w = (1.0 - r) * (1.0 - r) + 1e-4;
    w *= 1.0 - (z - front) / (uRad * 0.9);
    o0 = vec4(vO.xyz, 1.0) * w;
    // a chunk from the layer below can point the wrong way, so it hardly counts for the surface direction
    float facing = dot(mat3(uView) * vN.xyz, -vC) > 0.0 ? 1.0 : 0.02;
    o1 = vec4(vN.xyz * facing, vN.w) * w;
    o2 = vec4(dot(vO.xyz, vO.xyz), z, vO.w, vIron) * w;
}
#endif
#ifdef VERT_QUAD
out vec2 uv;
void main() {
    vec2 p = vec2((gl_VertexID << 1) & 2, gl_VertexID & 2);
    uv = p;
    gl_Position = vec4(p * 2.0 - 1.0, 0.0, 1.0);
}
#endif
#ifdef FRAG_SHADE
in vec2 uv;
out vec4 oC;
uniform sampler2D t0, t1, t2, uMap, uShadow;
uniform mat4 uCamToWorld, uSunView;
uniform vec3 uSun;
uniform vec2 uTan;
uniform vec3 uMid;       // middle of the ball
uniform float uClock;    // thousand seconds
uniform float uTop, uSpace, uSunHalf, uDiscR;
uniform float uOpen;     // 1 = cut-open view, coloured by what it's made of

float h3(vec3 p) { p = fract(p * vec3(0.1031, 0.1030, 0.0973)); p += dot(p, p.yxz + 33.33); return fract((p.x + p.y) * p.z); }
float vn(vec3 p) {
    vec3 i = floor(p), f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    return mix(mix(mix(h3(i), h3(i + vec3(1,0,0)), f.x), mix(h3(i + vec3(0,1,0)), h3(i + vec3(1,1,0)), f.x), f.y),
               mix(mix(h3(i + vec3(0,0,1)), h3(i + vec3(1,0,1)), f.x), mix(h3(i + vec3(0,1,1)), h3(i + vec3(1,1,1)), f.x), f.y), f.z);
}
float fbm(vec3 p) { float s = 0.0, a = 0.5; for (int i = 0; i < 5; i++) { s += a * vn(p); p = p * 2.03 + 7.1; a *= 0.5; } return s; }
// colour of a glowing body every 500 K from 1000 K (checks/blackbody.py)
const vec3 BB[13] = vec3[](
    vec3(1.0000, 0.0292, 0.0000),
    vec3(1.0000, 0.1458, 0.0000),
    vec3(1.0000, 0.2671, 0.0076),
    vec3(1.0000, 0.3813, 0.0677),
    vec3(1.0000, 0.4852, 0.1546),
    vec3(1.0000, 0.5781, 0.2607),
    vec3(1.0000, 0.6605, 0.3791),
    vec3(1.0000, 0.7333, 0.5038),
    vec3(1.0000, 0.7973, 0.6303),
    vec3(1.0000, 0.8535, 0.7554),
    vec3(1.0000, 0.9030, 0.8770),
    vec3(1.0000, 0.9466, 0.9934),
    vec3(0.9057, 0.8922, 1.0000));
// brightness is planck at 610, 550, 465 nm, scaled so 1 = about sunlit rock
vec3 glow(float T) {
    if (T < 700.0) return vec3(0.0);
    vec3 l = vec3(0.610, 0.550, 0.465);
    vec3 b = 1.191e8 / (l * l * l * l * l) / (exp(14388.0 / (l * T)) - 1.0);
    b /= 90.0;
    // a camera can't hold this range, so squeeze brightness and keep the colour
    float l1 = dot(b, vec3(0.30, 0.59, 0.11));
    float i = clamp((T - 1000.0) / 500.0, 0.0, 11.999);
    vec3 hue = mix(BB[int(i)], BB[int(i) + 1], fract(i));
    return hue / dot(hue, vec3(0.2126, 0.7152, 0.0722)) * log2(1.0 + l1) * 0.10;
}
vec3 sky(vec3 d) {
    vec3 g = d * 260.0, c = floor(g);
    float r = h3(c);
    if (r < 0.9965) return vec3(0.0);
    vec3 o = fract(g) - 0.5;
    float s = exp(-dot(o, o) * 22.0) * pow(h3(c + 5.0), 5.0);
    return s * mix(vec3(1.0, 0.8, 0.6), vec3(0.7, 0.8, 1.0), h3(c + 9.0)) * 4.0;
}
void main() {
    vec2 q = uv * 2.0 - 1.0;
    vec3 rd = normalize(mat3(uCamToWorld) * vec3(q * uTan, -1.0));
    vec4 a = texture(t0, uv);
    if (a.w < 2e-3) { oC = vec4(sky(rd), 1.0); return; }
    vec3 o = a.xyz / a.w;
    vec4 n4 = texture(t1, uv) / a.w;
    vec4 m = texture(t2, uv) / a.w;
    vec3 N = normalize(n4.xyz + 1e-6);
    vec3 P = (uCamToWorld * vec4(vec3(q * uTan, -1.0) * m.y, 1.0)).xyz;
    if (dot(N, rd) > 0.0) {                             // still facing away: use the shape of the surface itself
        N = normalize(cross(dFdx(P), dFdy(P)) + 1e-9);
        if (dot(N, rd) > 0.0) N = -N;
    }
    float T = 290.0 + n4.w * 1000.0;     // sim.comp already turned energy into temperature
    float spread = sqrt(max(m.x - dot(o, o), 0.0));

    float deep = uTop - o.z;
    float top = smoothstep(uSpace * 2.6, uSpace * 1.9, deep) * smoothstep(uSpace * 6.0, uSpace * 3.0, spread);
    float nz = fbm(o * 1.7);
    vec3 rock = mix(vec3(0.16, 0.11, 0.08), vec3(0.30, 0.21, 0.14), nz);
    rock *= 0.75 + 0.5 * fbm(o * vec3(0.6, 0.6, 6.0));
    vec3 metal = mix(vec3(0.20, 0.19, 0.18), vec3(0.34, 0.32, 0.30), fbm(o * vec3(0.8, 0.8, 8.0)));
    rock = mix(rock, metal, smoothstep(0.35, 0.65, m.w));      // iron chunks
    vec3 land = pow(texture(uMap, o.xy / uDiscR * 0.5 + 0.5).rgb, vec3(2.2));
    float sea = smoothstep(0.02, 0.10, land.b - land.r * 1.2);
    land = land * 1.5 + vec3(0.004, 0.008, 0.014) * sea;
    vec3 alb = mix(rock, min(land, vec3(0.62)), top);
    // once it has melted the sea and the grass don't come back
    float burnt = smoothstep(1.2, 3.5, m.z);
    alb = mix(alb, rock * 0.22, burnt);
    sea *= 1.0 - burnt;

    vec4 sp = uSunView * vec4(P + N * uSpace * 1.5, 1.0);
    vec2 su = sp.xy / uSunHalf * 0.5 + 0.5;
    float sh = 0.0;
    for (int y = -2; y <= 2; y++) for (int x = -2; x <= 2; x++)
        sh += step(-sp.z, texture(uShadow, su + vec2(x, y) * 1.3 / 2048.0).r + uSpace * 1.2);
    sh /= 25.0;
    float nl = max(dot(N, uSun), 0.0);
    vec3 c = alb * (nl * sh * 3.0 + 0.035);
    vec3 hv = normalize(uSun - rd);
    c += top * sea * sh * pow(max(dot(N, hv), 0.0), 60.0) * 0.6 * vec3(1.0, 0.95, 0.85);
    // skin of cooler crust over the melt, cracks stay hot
    float crust = fbm(o * 3.1 + 20.0);
    // the skin we see radiates into space, so it sits far below the inside
    float Ts = T < 1900.0 ? T : 1900.0 + 900.0 * (1.0 - exp(-(T - 1900.0) / 16000.0));
    // melt turns over like a pan of soup: hot where it comes up, darker where it has cooled and sinks
    float mixed = smoothstep(7.0, 12.0, uClock);
    vec3 at = (P - uMid) * 0.55 + vec3(0.0, 0.0, uClock * 0.05);
    vec3 bend = vec3(fbm(at * 0.8 + 3.0), fbm(at * 0.8 + 11.0), fbm(at * 0.8 + 19.0)) - 0.5;
    float cells = mix(fbm(o * 2.3 + 40.0), fbm(at * 1.5 + bend * 2.4), mixed);
    float lanes = 1.0 - abs(2.0 * fbm(at * 2.2 + bend * 3.0 + 60.0) - 1.0);
    float turn = smoothstep(0.30, 0.66, cells) - 0.35 * mixed * smoothstep(0.90, 1.0, lanes);
    // ground stays ground until the rock under it melts, then it opens along cracks
    float open = smoothstep(1500.0, 7000.0, T), edge = mix(0.80, -0.1, open);
    float crack = smoothstep(edge - 0.07, edge + 0.07, crust + 0.12 * abs(sin(crust * 40.0)) * (1.0 - open));
    Ts *= mix(1.0, mix(0.66, 1.08, turn), open);
    Ts *= mix(0.40, 1.0, crack);
    c = mix(c, c * 0.5, smoothstep(1500.0, 5000.0, T));
    // a glowing ball is dimmer at its edge (Eddington: 0.4 + 0.6 cos)
    float mu = clamp(dot(N, -rd), 0.0, 1.0);
    c += glow(min(Ts, 7000.0)) * mix(1.0, 0.4 + 0.6 * mu, open);
    if (uOpen > 0.5) {
        vec3 ironCol = vec3(0.27, 0.29, 0.32), rockCol = mix(vec3(0.24, 0.07, 0.02), vec3(0.46, 0.14, 0.03), smoothstep(0.2, 0.8, cells));
        c = mix(rockCol, ironCol * (0.8 + 0.4 * nz), smoothstep(0.35, 0.65, m.w)) * 1.15;
    }
    oC = vec4(c, 1.0);
}
#endif
#ifdef FRAG_POST
in vec2 uv;
out vec4 oC;
uniform sampler2D uHdr;
uniform float uExp;
// smooth b-spline lookup, plain bilinear shows up as squares
vec3 blur(float lod) {
    vec2 sz = max(vec2(textureSize(uHdr, int(lod))), vec2(1.0));
    vec2 p = uv * sz - 0.5, i = floor(p), f = p - i;
    vec2 w0 = (1.0 - f) * (1.0 - f) * (1.0 - f) / 6.0, w1 = (4.0 - 6.0 * f * f + 3.0 * f * f * f) / 6.0;
    vec2 w3 = f * f * f / 6.0, w2 = 1.0 - w0 - w1 - w3;
    vec2 g0 = w0 + w1, g1 = w2 + w3;
    vec2 a = (i - 0.5 + w1 / g0) / sz, b = (i + 1.5 + w3 / g1) / sz;
    return (textureLod(uHdr, vec2(a.x, a.y), lod).rgb * g0.x + textureLod(uHdr, vec2(b.x, a.y), lod).rgb * g1.x) * g0.y
         + (textureLod(uHdr, vec2(a.x, b.y), lod).rgb * g0.x + textureLod(uHdr, vec2(b.x, b.y), lod).rgb * g1.x) * g1.y;
}
void main() {
    vec3 c = textureLod(uHdr, uv, 0.0).rgb;
    vec3 b = (blur(3.0) + blur(4.0) + blur(5.0) + blur(6.0) + blur(7.0)) * 0.2;
    c = mix(c, b, 0.07) * uExp;
    c = c / (1.0 + max(c.r, max(c.g, c.b)) * 0.25);          // soft knee that keeps the hue
    c = (c * (2.51 * c + 0.03)) / (c * (2.43 * c + 0.59) + 0.14);
    oC = vec4(pow(clamp(c, 0.0, 1.0), vec3(1.0 / 2.2)), 1.0);
}
#endif
