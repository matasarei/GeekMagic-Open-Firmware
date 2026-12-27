#version 300 es
// Follows the light through the clock: a glass cube with a half-mirror at 45 degrees, standing on the screen, which lies flat in the base. Millimetres.
precision highp float; precision highp int;
uniform vec2 size, turn; uniform float day, zoom, lift; uniform int samples; uniform vec3 glow; uniform sampler2D shown; out vec4 colour;
const float H = 14., N = 1.49, DESK = -15.2; const vec3 C = vec3(0, 14, 0), BASE = vec3(0, -7.75, -2.6), HALF = vec3(17.6, 7.45, 19.4), MIRROR = vec3(0, -.70710678, .70710678);
bool fine;                                                    // near an edge of the glass: worth more samples
mat2 yaw;                                                     // the lamps stay with the viewer while the clock turns on the desk
float spot(vec3 d, vec3 to, float wide) { return exp((dot(d, normalize(to)) - 1.) * wide); }
float pane(vec3 d, vec3 to, vec2 half_, float soft) {          // a window or a long lamp
  to = normalize(to); float f = dot(d, to); if (f <= 0.) return 0.; vec3 r = normalize(cross(vec3(0, 1, 0), to)), u = cross(to, r); vec2 q = abs(vec2(dot(d, r), dot(d, u)) / f);
  vec2 e = smoothstep(half_ + soft, half_ - soft, q); return e.x * e.y * smoothstep(0., soft * 1.5, min(q.x, q.y) - .012 + step(.2, half_.y - half_.x) ); }
vec3 room(vec3 d) {
  d.xz = yaw * d.xz; float up = clamp(d.y * .5 + .5, 0., 1.);
  vec3 c = mix(mix(vec3(.012, .013, .017), vec3(.026, .028, .036), up), mix(vec3(.12, .12, .125), vec3(.30, .33, .36), up), day);
  c += spot(d, vec3(-.62, .16, -1), 26.) * vec3(.20, .098, .036) * (1. - day * .3) + spot(d, vec3(.75, .3, -1), 14.) * vec3(.022, .042, .066) * (1. + day * 2.);
  vec3 cool = mix(vec3(1.5, 1.8, 2.3), vec3(3., 3.3, 3.6), day);
  c += pane(d, vec3(-.95, .42, .72), vec2(.30, .42), .03) * cool + pane(d, vec3(1.05, .3, .55), vec2(.07, .75), .04) * vec3(6.5, 4.2, 2.2) + pane(d, vec3(.1, 1, .25), vec2(.5, .2), .12) * vec3(1.6, 1.6, 1.7);
  return c; }
float box2(vec2 p, vec2 b) { vec2 q = abs(p) - b; return length(max(q, 0.)) + min(max(q.x, q.y), 0.); }
vec3 desk(vec3 p, vec3 d) {
  float away = box2(p.xz - BASE.xz, HALF.xz), r = length(p.xz); vec2 v = yaw * p.xz;
  float grain = sin(v.y * 1.9 + sin(v.x * .045) * 2.2) * .5 + sin(v.y * 5.3 + sin(v.x * .08) * 1.4) * .25;
  vec3 wood = mix(vec3(.030, .021, .016), vec3(.27, .185, .125), day) * (1. + grain * .07);
  wood *= .35 + .65 * exp(-r * r / 14000.); wood *= mix(.18, 1., smoothstep(-1., 26., away));
  wood += glow * vec3(1., .85, .7) * .045 * exp(-max(away, 0.) / 22.) * smoothstep(-1., 5., away);
  if (p.z < -20.) { float k = (-20. - p.z) / 40., slope = k * 1.1, off = abs(p.x - 5. - k * k * 22.) / sqrt(1. + slope * slope);      // the cable
    wood *= mix(.35, 1., smoothstep(1.4, 4.5, off)); float c = off / 1.7; if (c < 1.) wood = vec3(.6, .58, .55) * sqrt(1. - c * c) * mix(.07, .55, day) * exp(-k * .5) + glow * .012; }
  vec3 m = reflect(d, vec3(0, 1, 0)); wood += .05 * min(room(m), vec3(.6)) * smoothstep(0., 20., away);
  return mix(room(vec3(d.x, abs(d.y) * .2, d.z)), wood, exp(-r / 190.) ); }
float baseAt(vec3 p) { vec3 q = abs(p - BASE) - HALF + 1.2; return length(max(q, 0.)) + min(max(q.x, max(q.y, q.z)), 0.) - 1.2; }
float hitBox(vec3 o, vec3 d, vec3 c, vec3 h) { vec3 i = 1. / d, a = (c - o) * i, b = abs(i) * h; float n = max(max(a.x - b.x, a.y - b.y), a.z - b.z), f = min(min(a.x + b.x, a.y + b.y), a.z + b.z); return f < max(n, 0.) ? -1. : max(n, 0.); }
vec3 plastic(vec3 p, vec3 n, vec3 d) {
  vec3 m = n; m.xz = yaw * m.xz; vec3 l = normalize(vec3(-.55, .75, .6)); float layer = (fract(p.y / .32) - .5) * (1. - abs(n.y)) * .10;
  float light = max(dot(m, l), 0.) * .8 + max(dot(m, normalize(vec3(.9, .2, .35))), 0.) * .22; vec3 skin = vec3(.66, .62, .56);
  vec3 c = skin * (light * mix(vec3(.30, .32, .37), vec3(.95, .93, .9), day) + mix(vec3(.022), vec3(.24), day) * (.6 + .4 * n.y)) * (1. + layer);
  c *= mix(.45, 1., smoothstep(-15.4, -10., p.y)); c *= 1. - .45 * smoothstep(.16, .05, abs(p.y + 2.4)) * (1. - abs(n.y)); float near = box2(p.xz, vec2(H));
  c += skin * glow * .30 * max(n.y, 0.) * exp(-max(near, 0.) / 3.) ; c += skin * glow * .05 * (1. - abs(n.y)) * exp((p.y + 1.) / 4.);
  c += pow(1. - max(dot(n, -d), 0.), 4.) * .25 * room(reflect(d, n)); return c; }
vec3 screenAt(vec3 p) {                                        // the front edge of the screen becomes the top of the picture
  vec2 u = vec2(p.x, -p.z) / 23.4 + .5; float out_ = max(abs(p.x), abs(p.z));
  if (out_ < 11.7) { vec2 t = u * 240., f = fract(t - .5), b = floor(t - .5) + .5; f = clamp((f - .5) * 1.7 + .5, 0., 1.); vec2 s = (b + f) / 240.;
    return textureLod(shown, s, 0.).rgb * 2.75 + textureLod(shown, s, 3.5).rgb * .10 + vec3(.0032, .0036, .0044); }
  if (out_ < 12.9) return vec3(.001); return vec3(.09, .085, .078) * (glow * .8 + mix(.03, .8, day)); }
vec3 outside(vec3 o, vec3 d) {
  float b = hitBox(o, d, BASE, HALF); if (b >= 0. && d.y < 0.) { vec3 p = o + d * b; vec3 q = abs(p - BASE) / HALF, n = q.y > q.x && q.y > q.z ? vec3(0, 1, 0) : q.x > q.z ? vec3(sign(p.x), 0, 0) : vec3(0, 0, sign(p.z - BASE.z)); return plastic(p, n, d); }
  if (d.y < -.001) return desk(o + d * ((DESK - o.y) / d.y), d); return room(d); }
float fresnel(vec3 d, vec3 n, float eta, out vec3 to) {        // eta = from / into
  float c = -dot(d, n), k = 1. - eta * eta * (1. - c * c); if (k <= 0.) { to = d; return 1.; } float t = sqrt(k); to = eta * d + (eta * c - t) * n;
  float a = (eta * c - t) / (eta * c + t), b = (c - eta * t) / (c + eta * t); a *= a; b *= b; return clamp((a + b) * .5, 0., 1.); }
vec3 inside(vec3 p, vec3 d, vec3 w) {
  vec3 sum = vec3(0), P[5], D[5], W[5]; int waiting = 0;
  for (int i = 0; i < 26; i++) {
    vec3 side = (sign(d) * H - (p - C)) / d; float t = min(side.x, min(side.y, side.z)), m = -dot(MIRROR, p - C) / dot(MIRROR, d); bool mirror = m > 1e-3 && m < t;
    if (mirror) { p += d * m; w *= exp(-m * vec3(.0026, .0012, .0018)); if (waiting < 5) { P[waiting] = p + d * .002; D[waiting] = d; W[waiting] = w * vec3(.50, .53, .51); waiting++; } d = reflect(d, MIRROR); p += d * .002; w *= vec3(.43, .42, .41); }
    else { p += d * t; w *= exp(-t * vec3(.0026, .0012, .0018)); vec3 n = side.x <= t ? vec3(-sign(d.x), 0, 0) : side.y <= t ? vec3(0, -sign(d.y), 0) : vec3(0, 0, -sign(d.z)), to; float f = fresnel(d, n, N, to);
      if (f < 1.) sum += w * (1. - f) * (n.y > .5 ? screenAt(p + to * (.5 / -to.y)) : outside(p + to * .01, to));
      d = reflect(d, n); p += d * 1e-3; w *= f; }
    if (max(w.x, max(w.y, w.z)) < .012) { if (waiting == 0) break; waiting--; p = P[waiting]; d = D[waiting]; w = W[waiting]; } }
  return sum; }
vec3 look(vec3 o, vec3 d) {
  float g = hitBox(o, d, C, vec3(H)), t = hitBox(o, d, BASE, HALF); bool solid = false; vec3 bp;
  if (t >= 0.) { for (int i = 0; i < 40; i++) { bp = o + d * t; float s = baseAt(bp); if (s < .01) { solid = true; break; } t += s; if (s > 60.) break; } }
  if (g >= 0. && (!solid || g < t)) {
    vec3 p = o + d * g, q = (p - C) / H, a = abs(q), n = step(max(a.yzx, a.zxy), a) * sign(q);
    float two = a.x + a.y + a.z - max(a.x, max(a.y, a.z)) - min(a.x, min(a.y, a.z)); fine = fine || two > .93; float r = .962; vec3 e = max(a - r, 0.) / (1. - r); if (e.x + e.y + e.z > 1.02) n = normalize(sign(q) * e * e);   // the ground edges
    vec3 to; float f = fresnel(d, n, 1. / N, to); vec3 c = f * outside(p + n * .01, reflect(d, n)); return c + inside(p + to * 1e-3, to, vec3(1. - f)); }
  if (solid) { vec2 e = vec2(.02, 0); vec3 n = normalize(vec3(baseAt(bp + e.xyy) - baseAt(bp - e.xyy), baseAt(bp + e.yxy) - baseAt(bp - e.yxy), baseAt(bp + e.yyx) - baseAt(bp - e.yyx))); return plastic(bp, n, d); }
  if (d.y < -.001) return desk(o + d * ((DESK - o.y) / d.y), d); return room(d); }
void main() {
  float s = sin(turn.x), c = cos(turn.x); yaw = mat2(c, s, -s, c);     // world to viewer
  vec3 back = vec3(s * cos(turn.y), sin(turn.y), c * cos(turn.y)), right = vec3(c, 0, -s), up = cross(back, right), eye = vec3(0, 7.5, -1) + back * 190.; vec3 sum = vec3(0);
  fine = false; int n = samples; float done = 0.;
  for (int i = 0; i < 10; i++) { if (i >= n) break; vec2 j = fract(vec2(.5) + float(i) * vec2(.7548777, .5698403)) - .5;
    vec2 v = ((gl_FragCoord.xy + j - .5 * size) / zoom) - vec2(0, lift); sum += min(look(eye, normalize(-back * 190. + right * v.x + up * v.y)), vec3(1.6)); done++; if (i == samples - 1 && fine) n = samples * 3 + 1; }
  vec3 k = sum / done; k = mix(k, 1. - exp(-(k - .7) / .3) * .3, step(.7, k)); k = min(k, 1.);
  k = mix(12.92 * k, 1.055 * pow(k, vec3(1. / 2.4)) - .055, step(.0031308, k)); k += (fract(sin(dot(gl_FragCoord.xy, vec2(12.9898, 78.233))) * 43758.5453) - .5) / 255.; colour = vec4(k, 1); }
