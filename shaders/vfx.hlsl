// Ember's spell effects (its three.js VFX classes, ported in render/vfx/*): every draw is a mesh the CPU built
// (render/VfxDraw.h, VfxGeometry.h) with one of Ember's materials, its GLSL translated line for line below. Drawn
// over the finished scene in the effects pass, never writing depth. Each material computes what its GLSL writes to
// gl_FragColor (c = rgb, a = alpha); three's blending is then reproduced in one premultiplied pipeline (ONE,
// ONE_MINUS_SRC_ALPHA): NormalBlending (src x srcAlpha + dst x (1 - srcAlpha)) as (c x a, a), AdditiveBlending
// (src x srcAlpha + dst) as (c x a, 0). Brightness is display-relative like the flipbook effects (Ember's materials
// are toneMapped: false); the CPU's `brightness` is the light mode's glow rule.
#include "lighting.hlsli"

// Matches ember::VfxVertex (32 bytes), ember::VfxInstance (112 bytes) and ember::VfxDrawGpu (160 bytes).
struct VfxVertex {
  float3 position;
  float u;
  float3 normal;
  float v;
};
struct VfxDraw {
  float4x4 model;
  float4 params0;
  float4 params1;
  float4 color;
  uint firstVertex;
  uint vertexCount;
  uint firstInstance;
  uint material;
  float3 sightAt;
  uint flags;  // 1 additive
  uint texture;
  uint3 pad;
};
struct VfxInstance {
  float4x4 matrix;
  float4 a;
  float4 b;
  float4 c;
};

static const uint kMaterialBasic = 0, kMaterialMissileCore = 1, kMaterialMissileShell = 2, kMaterialMissileTrail = 3,
                  kMaterialStandard = 4, kMaterialFlame = 5, kMaterialImpactParticle = 6, kMaterialImpactFlash = 7,
                  kMaterialBlessWave = 8, kMaterialSpriteSheet = 9, kMaterialVenomSmoke = 10, kMaterialPfTendril = 11, kMaterialPfCore = 12,
                  kMaterialPfShell = 13, kMaterialWebThread = 14, kMaterialFlipbookParticle = 15, kMaterialHoly = 16,
                  kMaterialCombat = 17, kMaterialIceStorm = 18, kMaterialTextured = 19, kMaterialFireVolume = 21, kMaterialGasVolume = 22, kMaterialArcane = 23, kMaterialArcaneSurface = 24, kMaterialDarkness = 25, kMaterialEmber = 26;

struct Push {
  uint64_t vertices;   // VfxVertex[]
  uint64_t instances;  // VfxInstance[]
  uint64_t draws;      // VfxDraw[]
  uint64_t frame;      // MeshFrame
  uint drawIndex;
  float brightness;
  uint samplerIndex;
  uint backdrop;  // low 16 bits: the scene's colour copied before the cards and the effects (Renderer: the water's backdrop), for the
                  // ice's refraction; high 16 bits: the scene's depth (reversed-Z; read-only in the effects pass), for the gas
};
[[vk::push_constant]] Push push;

VfxDraw loadDraw() { return vk::RawBufferLoad<VfxDraw>(push.draws + uint64_t(push.drawIndex) * 160); }
VfxInstance loadInstance(uint i) { return vk::RawBufferLoad<VfxInstance>(push.instances + uint64_t(i) * 112); }

// OldFireBall NOISE_GLSL (Ashima's 3D simplex noise + a 4-octave fbm), line for line.
float3 mod289(float3 x) { return x - floor(x * (1.0 / 289.0)) * 289.0; }
float4 mod289(float4 x) { return x - floor(x * (1.0 / 289.0)) * 289.0; }
float4 permute(float4 x) { return mod289(((x * 34.0) + 1.0) * x); }
float4 taylorInvSqrt(float4 r) { return 1.79284291400159 - 0.85373472095314 * r; }
float snoise(float3 v) {
  const float2 C = float2(1.0 / 6.0, 1.0 / 3.0);
  const float4 D = float4(0.0, 0.5, 1.0, 2.0);
  float3 i = floor(v + dot(v, C.yyy));
  const float3 x0 = v - i + dot(i, C.xxx);
  const float3 g = step(x0.yzx, x0.xyz);
  const float3 l = 1.0 - g;
  const float3 i1 = min(g.xyz, l.zxy);
  const float3 i2 = max(g.xyz, l.zxy);
  const float3 x1 = x0 - i1 + C.xxx;
  const float3 x2 = x0 - i2 + C.yyy;
  const float3 x3 = x0 - D.yyy;
  i = mod289(i);
  const float4 p = permute(permute(permute(i.z + float4(0.0, i1.z, i2.z, 1.0)) + i.y + float4(0.0, i1.y, i2.y, 1.0)) + i.x + float4(0.0, i1.x, i2.x, 1.0));
  const float n_ = 0.142857142857;
  const float3 ns = n_ * D.wyz - D.xzx;
  const float4 j = p - 49.0 * floor(p * ns.z * ns.z);
  const float4 x_ = floor(j * ns.z);
  const float4 y_ = floor(j - 7.0 * x_);
  const float4 x = x_ * ns.x + ns.yyyy;
  const float4 y = y_ * ns.x + ns.yyyy;
  const float4 h = 1.0 - abs(x) - abs(y);
  const float4 b0 = float4(x.xy, y.xy);
  const float4 b1 = float4(x.zw, y.zw);
  const float4 s0 = floor(b0) * 2.0 + 1.0;
  const float4 s1 = floor(b1) * 2.0 + 1.0;
  const float4 sh = -step(h, 0.0);
  const float4 a0 = b0.xzyw + s0.xzyw * sh.xxyy;
  const float4 a1 = b1.xzyw + s1.xzyw * sh.zzww;
  float3 p0 = float3(a0.xy, h.x);
  float3 p1 = float3(a0.zw, h.y);
  float3 p2 = float3(a1.xy, h.z);
  float3 p3 = float3(a1.zw, h.w);
  const float4 norm = taylorInvSqrt(float4(dot(p0, p0), dot(p1, p1), dot(p2, p2), dot(p3, p3)));
  p0 *= norm.x;
  p1 *= norm.y;
  p2 *= norm.z;
  p3 *= norm.w;
  float4 m = max(0.6 - float4(dot(x0, x0), dot(x1, x1), dot(x2, x2), dot(x3, x3)), 0.0);
  m = m * m;
  return 42.0 * dot(m * m, float4(dot(p0, x0), dot(p1, x1), dot(p2, x2), dot(p3, x3)));
}
float fbm(float3 p) {
  float f = 0.0;
  float a = 0.5;
  for (int i = 0; i < 4; i++) {
    f += a * snoise(p);
    p *= 2.03;
    a *= 0.5;
  }
  return f;
}
// FireballImpactVFX's hash and value noise.
float hash2(float2 p) { return frac(sin(dot(p, float2(127.1, 311.7))) * 43758.5453); }
float noise2(float2 p) {
  const float2 i = floor(p);
  float2 f = frac(p);
  f = f * f * (3.0 - 2.0 * f);
  return lerp(lerp(hash2(i), hash2(i + float2(1, 0)), f.x), lerp(hash2(i + float2(0, 1)), hash2(i + float2(1, 1)), f.x), f.y);
}

// A 4x4 fx sheet's cell (Ember: frame 0 top left, uv v up) inside its cooked clip (VfxFlipbook): params1 = the cell's
// size and the crop in pixels, color.xy = 1 / the texture's size.
float2 cellToTexture(VfxDraw d, float2 uv) { return (float2(uv.x, 1.0 - uv.y) * d.params1.xy - d.params1.zw) * d.color.xy; }

// Blizzard2D's sheets, cooked whole as one picture: Ember's uv (v down) over the whole sheet.
float4 iceSheet(VfxDraw d, float2 e2uv) {
  const float2 tex = saturate(cellToTexture(d, float2(e2uv.x, 1.0 - e2uv.y)));
  return gTextureArrays[NonUniformResourceIndex(d.texture)].SampleLevel(gSamplers[push.samplerIndex], float3(tex, 0.0), 0.0);
}

// CausticVenomVFX VENOM_SMOKE_FRAGMENT's noise.
float hash31(float3 p) {
  p = frac(p * 0.1031);
  p += dot(p, p.yzx + 33.33);
  return frac((p.x + p.y) * p.z);
}
float noise3(float3 p) {
  const float3 i = floor(p);
  float3 f = frac(p);
  f = f * f * (3.0 - 2.0 * f);
  return lerp(lerp(lerp(hash31(i), hash31(i + float3(1.0, 0.0, 0.0)), f.x), lerp(hash31(i + float3(0.0, 1.0, 0.0)), hash31(i + float3(1.0, 1.0, 0.0)), f.x), f.y),
              lerp(lerp(hash31(i + float3(0.0, 0.0, 1.0)), hash31(i + float3(1.0, 0.0, 1.0)), f.x), lerp(hash31(i + float3(0.0, 1.0, 1.0)), hash31(i + float3(1.0, 1.0, 1.0)), f.x), f.y),
              f.z);
}
float smokeField(float3 p, float t) {
  float n = noise3(p * 2.2) * 0.55;
  n += noise3(p * 4.6 + float3(0.0, 0.0, t * 0.2)) * 0.3;
  n += noise3(p * 8.0 - float3(t * 0.25, 0.0, 0.0)) * 0.15;
  return n;
}

// A fire's volume (kMaterialFireVolume): how much fire there is at a point (0..1) and how hot, q = the point from the fire's own
// origin (world, y up). Three bodies of fire (d.color.z):
//   0 a flame (a torch, a candle, a hearth's tongue): a teardrop standing on its foot, narrowing to a tip, leaning as it rises,
//     eaten by noise that climbs with the fire: whole at the foot, torn into tongues at the top. `turb` 1 = a torch, less = calmer;
//   1 a ball of fire in flight: a round head at the origin and a tail of flame streaming back along `tail`;
//   2 a burst: a dome of fire of radius R on the ground at the origin, hollowing out and tearing apart as it ages (age 0..1).
static const float kFireBound = 1.5;  // the flame's bound, in flame radii (the teardrop's widest + its sway)
float fireNoise(float3 a, float3 b) { return noise3(a) * 0.55 + noise3(b) * 0.45; }
float fireDensity(float3 q, float H, float R, float t, float seed, float turb, out float heat) {
  const float h = q.y / H;
  const float3 np = q / R;
  const float n = fireNoise(np * float3(1.1, 0.55, 1.1) + float3(seed, -t * 2.6, seed * 1.7), np * float3(2.6, 1.3, 2.6) + float3(-seed, -t * 4.4, seed));
  const float2 sway = float2(sin(t * 3.1 + seed + h * 4.0), cos(t * 2.3 + seed * 1.3 + h * 3.0)) * R * 0.28 * h * h * turb;
  const float profile = R * 1.25 * smoothstep(-0.02, 0.16, h) * pow(saturate(1.0 - h), 0.65);
  const float d = length(q.xz - sway) / max(profile, 1e-4);
  const float dens = saturate((1.0 - d - n * (0.25 + 1.1 * h) * turb) * 1.6);
  heat = saturate(dens * (1.15 - 0.55 * h));
  return dens;
}
float fireBallDensity(float3 q, float R, float3 tail, float t, float seed, out float heat) {
  const float L = max(length(tail), 1e-4);
  const float3 T = tail / L;
  const float s = dot(q, T), along = saturate(s / L);
  const float3 np = q / R - T * (t * 5.0);  // the fire streams back from the head
  const float n = fireNoise(np * 1.2 + seed, np * 2.7 - seed);
  const float d = s <= 0.0 ? length(q) / R : length(q - T * s) / max(R * pow(1.0 - along, 0.7), 1e-4);
  const float dens = saturate((1.0 - d - n * (0.22 + 1.0 * along)) * 1.6);
  heat = saturate(dens * (1.2 - 0.6 * along));
  return dens;
}
float fireBurstDensity(float3 q, float R, float age, float t, float seed, out float heat) {
  heat = 0.0;
  if (q.y < 0.0) return 0.0;  // nothing under the ground
  const float3 np = q / R * 3.0;
  const float n = fireNoise(np + float3(seed, -t * 1.8, 0.0), np * 2.4 + float3(0.0, -t * 3.0, seed));
  const float d = length(q * float3(1.0, 1.25, 1.0)) / R;
  const float hollow = smoothstep(age * 1.1 - 0.5, age * 1.1, d + 0.15);
  const float dens = saturate((1.0 - d - n * (0.3 + 1.4 * age)) * 1.6) * hollow;
  heat = saturate(dens * (1.25 - age));
  return dens;
}
// The fracture network inside a body of ice: how far a point is from the nearest wall between the cells of a 3D Voronoi (0 on a
// crack). Read at several depths along the eye's ray bent into the ice, the cracks sit inside it and slide as the eye moves.
float iceCracks(float3 p) {
  const float3 ip = floor(p), fp = frac(p);
  float d1 = 8.0, d2 = 8.0;
  for (int z = -1; z <= 1; ++z)
    for (int y = -1; y <= 1; ++y)
      for (int x = -1; x <= 1; ++x) {
        const float3 g = float3(x, y, z);
        const float3 r = g + float3(hash31(ip + g), hash31(ip + g + 17.3), hash31(ip + g + 41.7)) - fp;
        const float dd = dot(r, r);
        if (dd < d1) d2 = d1, d1 = dd;
        else if (dd < d2) d2 = dd;
      }
  return sqrt(d2) - sqrt(d1);
}

// A volume of gas (kMaterialGasVolume: poison smoke), q = the point from the gas's origin (world, y up): how much gas is there.
// Heavy gas: its noise sinks and creeps outward, slowly; `fade` thins it out through the noise (it never fades evenly). Bodies
// (d.color.x): 0 a pool lying on the ground (radius R, H deep), 1 a puff (a ball of radius R, flattened, cut at the ground), 2 a
// cone from the origin along `along` opening to radius R at its end, 3 a stream: a rope of gas from the origin along `along`, R thick.
float gasDensity(float3 q, float body, float R, float H, float3 along, float t, float seed, float fade, bool fine) {
  const float3 flow = float3(0.0, t * 0.22, 0.0);
  float n = noise3(q * 0.9 + flow + seed);
  if (fine) n = n * 0.42 + abs(noise3(q * 1.9 + flow * 1.7 - seed) * 2.0 - 1.0) * 0.36 + abs(noise3(q * 4.6 + flow * 2.6 + seed * 2.0) * 2.0 - 1.0) * 0.22;
  float base;
  if (body < 0.5) {
    const float r = length(q.xz) / R, h = q.y / H;
    base = (1.0 - smoothstep(0.35, 1.0, r + (n - 0.5) * 0.9)) * smoothstep(-0.02, 0.1, h) * (1.0 - smoothstep(0.15 + 0.75 * n, 1.0, h));
  } else if (body < 1.5) {
    const float dd = length(q * float3(1.0, 1.25, 1.0)) / R;
    base = (1.0 - smoothstep(0.25, 1.0, dd + (n - 0.5) * 1.0)) * smoothstep(-0.02, 0.12, q.y);
  } else {
    const float L = max(length(along), 1e-4);
    const float3 T = along / L;
    const float s = dot(q, T), a = saturate(s / L);
    const float3 qq = q - T * (t * (body < 2.5 ? 1.6 : 0.5));  // the gas streams along its way
    float m = noise3(qq * 1.1 + seed);
    if (fine) m = m * 0.42 + abs(noise3(qq * 2.1 - seed) * 2.0 - 1.0) * 0.36 + abs(noise3(qq * 4.9 + seed * 2.0) * 2.0 - 1.0) * 0.22;
    const float wide = body < 2.5 ? lerp(0.16 * R, R, a) : R * (0.75 + 0.5 * m);
    const float rad = length(q - T * clamp(s, 0.0, L)) / max(wide, 1e-4);
    base = (1.0 - smoothstep(0.3, 1.0, rad + (m - 0.5) * 0.95)) * smoothstep(0.0, 0.06, a + (body < 2.5 ? 0.0 : 0.1)) * (1.0 - smoothstep(0.82, 1.0, a) * (body < 2.5 ? 1.0 : 0.0)) *
           smoothstep(-0.02, 0.1, q.y + (body < 2.5 ? 10.0 : 0.0));
    n = m;
  }
  // a firm edge (smoke has a surface) with the billows cut into it
  return smoothstep(0.08, 0.42, base * 1.35 - (1.0 - n) * 0.3 - fade * (0.3 + 1.1 * n));
}
// The sphere a gas volume lies in (xyz centre, w radius).
float4 gasBound(VfxDraw d) {
  const float body = d.color.x, R = d.params0.w, H = d.params0.z;
  if (body < 0.5) return float4(d.params1.xyz + float3(0.0, H * 0.5, 0.0), length(float2(R, H * 0.5)));
  if (body < 1.5) return float4(d.params1.xyz + float3(0.0, R * 0.3, 0.0), R * 1.05);
  const float3 along = d.model[0].xyz;
  return float4(d.params1.xyz + along * 0.5, length(along) * 0.5 + R * 1.2);
}

// Arcane energy's colours: one ramp read by brightness (the gradient map): near black violet at the edges, deep purple, magenta,
// pink, almost white at the core. Never one flat purple.
float3 arcaneRamp(float v) {
  float3 c = lerp(float3(0.04, 0.0, 0.10), float3(0.26, 0.05, 0.55), smoothstep(0.0, 0.3, v));
  c = lerp(c, float3(0.85, 0.16, 0.82), smoothstep(0.3, 0.58, v));
  c = lerp(c, float3(1.0, 0.56, 0.92), smoothstep(0.58, 0.8, v));
  return lerp(c, float3(1.0, 0.95, 1.0), smoothstep(0.8, 1.0, v));
}

// The arcane kit's colours for a spell with its own (a draw's pad.x: 0xRRGGBB; 0 = the purple ramp above): the same ramp built on that
// colour, near black at the edges, the colour itself in the body, almost white at the core.
float3 kitRamp(float v, uint packed) {
  if (packed == 0u) return arcaneRamp(v);
  const float3 t = float3((packed >> 16u) & 255u, (packed >> 8u) & 255u, packed & 255u) / 255.0;
  float3 c = lerp(t * 0.06, t * 0.38, smoothstep(0.0, 0.3, v));
  c = lerp(c, t, smoothstep(0.3, 0.58, v));
  c = lerp(c, lerp(t, 1.0, 0.6), smoothstep(0.58, 0.8, v));
  return lerp(c, lerp(t, 1.0, 0.94), smoothstep(0.8, 1.0, v));
}

// The sphere a fire's volume lies in (xyz centre, w radius).
float4 fireBound(VfxDraw d) {
  if (d.color.z < 0.5) return float4(d.params1.xyz + float3(0.0, d.params0.z * 0.575, 0.0), length(float2(d.params0.w * kFireBound, d.params0.z * 0.575)));
  const float3 tail = d.model[0].xyz;
  return float4(d.params1.xyz + tail * 0.5, d.params0.w * 1.35 + length(tail) * 0.5);
}

// Ember's colours by heat (the user's spec of 2026-11-27, sampled from its reference clips, linear): dark red -> red -> salmon -> pale
// pink. Never orange or yellow: the blue never falls under the green, so the tone map bends the hot end to pink.
float3 emberRamp(float h) {
  static const float3 k0 = float3(0.198, 0.026, 0.026), k1 = float3(0.371, 0.034, 0.032), k2 = float3(0.716, 0.038, 0.047), k3 = float3(0.815, 0.110, 0.115),
                      k4 = float3(1.000, 0.255, 0.235), k5 = float3(0.965, 0.420, 0.400);
  const float x = saturate(h) * 5.0;
  float3 c = lerp(k0, k1, saturate(x));
  c = lerp(c, k2, saturate(x - 1.0));
  c = lerp(c, k3, saturate(x - 2.0));
  c = lerp(c, k4, saturate(x - 3.0));
  return lerp(c, k5, saturate(x - 4.0));
}
static const float3 kEmberSoot = float3(0.023, 0.019, 0.019);  // charcoal, alpha-blended, never emissive

struct VSOut {
  float4 position : SV_Position;
  float3 local : TEXCOORD0;  // GLSL vP (the displaced, scaled object-space position)
  float2 uv : TEXCOORD1;
  float3 world : TEXCOORD2;
  float3 normal : TEXCOORD3;
  nointerpolation float sight : TEXCOORD4;
  float heat : TEXCOORD5;                        // Flame: vHeat
  nointerpolation float4 particleB : TEXCOORD6;  // ImpactParticle: rotation, frame, alpha, intensity
  nointerpolation float4 particleC : TEXCOORD7;  // ImpactParticle: tint, kind
};

VSOut VSMain(uint vertex : SV_VertexID, uint instance : SV_InstanceID) {
  const VfxDraw d = loadDraw();
  const MeshFrame f = loadFrame(push.frame);
  const VfxVertex v = vk::RawBufferLoad<VfxVertex>(push.vertices + uint64_t(d.firstVertex + vertex) * 32);
  const Sight sight = tacticalSight(f, d.material == 20u ? v.position : d.sightAt);
  VSOut o;
  o.sight = sight.local;
  o.heat = 0.0;
  o.particleB = 0.0;
  o.particleC = 0.0;
  o.uv = float2(v.u, v.v);
  float3 p = v.position;
  if (d.material == kMaterialSpriteSheet) {
    // three's Sprite: a screen-aligned quad around the sprite's centre point, shifted by `center` (0.5, 0 = standing on
    // its point), sized and turned in view space. a.xyz = the point, b = rotation, frame, opacity, colour scale,
    // c = width, height, center y.
    const VfxInstance inst = loadInstance(d.firstInstance + instance);
    const float2 aligned = (v.position.xy - (float2(0.5, inst.c.z) - 0.5)) * inst.c.xy;
    const float cs = cos(inst.b.x), sn = sin(inst.b.x);
    const float2 q = float2(cs * aligned.x - sn * aligned.y, sn * aligned.x + cs * aligned.y);
    const float3 right = float3(f.view[0].x, f.view[1].x, f.view[2].x), up = float3(f.view[0].y, f.view[1].y, f.view[2].y);
    const float3 w = mul(float4(inst.a.xyz, 1.0), d.model).xyz + right * q.x + up * q.y;
    o.position = mul(float4(w, 1.0), f.viewProjection);
    o.local = v.position;
    o.world = w;
    o.normal = float3(0, 1, 0);
    o.particleB = inst.b;
    if (sight.local <= 0.0) o.position = float4(0, 0, -1, 1);
    return o;
  }
  if (d.material == kMaterialGasVolume) {
    // A camera-facing quad (corners at +-0.5) over the gas's bounding sphere, pulled to the eye's side of it (the fragment walks the
    // ray through the gas and stops at whatever the scene has there).
    const float4 bound = gasBound(d);
    const float3 right = float3(f.view[0].x, f.view[1].x, f.view[2].x), up = float3(f.view[0].y, f.view[1].y, f.view[2].y);
    float3 w = bound.xyz + (right * v.position.x + up * v.position.y) * (bound.w * 2.2);
    const float3 toEye = f.cameraPosition - w;
    w += toEye * min(bound.w / max(length(toEye), 1e-3), 0.9);
    o.position = mul(float4(w, 1.0), f.viewProjection);
    o.local = v.position;
    o.world = w;
    o.normal = float3(0, 1, 0);
    if (sight.local <= 0.0) o.position = float4(0, 0, -1, 1);
    return o;
  }
  if (d.material == kMaterialFireVolume) {
    // A camera-facing quad (corners at +-0.5) over the fire's bounding sphere; the fragment walks the eye's ray through the fire.
    // d.color.y pulls the quad towards the eye (world units) without moving it on screen: a candle behind its lantern's glass.
    const float4 bound = fireBound(d);
    const float3 right = float3(f.view[0].x, f.view[1].x, f.view[2].x), up = float3(f.view[0].y, f.view[1].y, f.view[2].y);
    float3 w = bound.xyz + (right * v.position.x + up * v.position.y) * (bound.w * 2.2);
    const float3 toEye = f.cameraPosition - w;
    w += toEye * min(d.color.y / max(length(toEye), 1e-3), 0.9);
    o.position = mul(float4(w, 1.0), f.viewProjection);
    o.local = v.position;
    o.world = w;
    o.normal = float3(0, 1, 0);
    if (sight.local <= 0.0) o.position = float4(0, 0, -1, 1);
    return o;
  }
  if (d.material == kMaterialImpactParticle || d.material == kMaterialFlipbookParticle || (d.material == kMaterialArcane && (d.params0.y < 0.5 || d.params0.y > 1.5)) ||
      (d.material == kMaterialHoly && ((d.params0.y > 1.5 && d.params0.y < 2.5) || (d.params0.y > 6.5 && d.params0.y < 7.5)))) {
    // A camera-facing quad (PlaneGeometry 1x1) around the particle's centre, turned and sized in view space.
    const VfxInstance inst = loadInstance(d.firstInstance + instance);
    const float cs = cos(inst.b.x), sn = sin(inst.b.x);
    const float2 q = float2(v.position.x * cs - v.position.y * sn, v.position.x * sn + v.position.y * cs) * inst.a.w;
    const float3 right = float3(f.view[0].x, f.view[1].x, f.view[2].x), up = float3(f.view[0].y, f.view[1].y, f.view[2].y);
    const float3 w = mul(float4(inst.a.xyz, 1.0), d.model).xyz + right * q.x + up * q.y;
    o.position = mul(float4(w, 1.0), f.viewProjection);
    o.local = v.position;
    o.world = w;
    o.normal = float3(0, 1, 0);
    o.particleB = inst.b;
    o.particleC = inst.c;
    if (sight.local <= 0.0) o.position = float4(0, 0, -1, 1);
    return o;
  }
  if (d.material == kMaterialIceStorm && ((d.params0.y > 0.5 && d.params0.y < 1.5) || (d.params0.y > 4.5 && d.params0.y < 6.5) ||
                                          (d.params0.y > 9.5 && d.params0.y < 11.5) || (d.params0.y > 12.5 && d.params0.y < 13.5))) {
    // render/vfx/IceStorm's billboards (snow, ice dust, Blizzard2D's sprites): a camera-facing quad around a.xyz, c.xy wide
    // and tall, turned by b.x. Never thinner than 1.5 pixels (a snowflake is smaller than one); what is widened is dimmed by
    // as much, so it carries the same light.
    const VfxInstance inst = loadInstance(d.firstInstance + instance);
    const float3 right = float3(f.view[0].x, f.view[1].x, f.view[2].x), up = float3(f.view[0].y, f.view[1].y, f.view[2].y);
    const float3 centre = mul(float4(inst.a.xyz, 1.0), d.model).xyz;
    const float pixel = 2.0 * length(centre - f.cameraPosition) / max(f.projectionY * f.screenSize.y, 1.0);
    const float2 size = max(inst.c.xy, pixel * 1.5);
    const float kept = (inst.c.x * inst.c.y) / max(size.x * size.y, 1e-8);
    const float cs = cos(inst.b.x), sn = sin(inst.b.x);
    const float2 l = v.position.xy * size;
    const float3 w = centre + right * (cs * l.x - sn * l.y) + up * (sn * l.x + cs * l.y);
    o.position = mul(float4(w, 1.0), f.viewProjection);
    o.local = v.position;
    o.world = w;
    o.normal = float3(0, 1, 0);
    o.particleB = float4(inst.b.x, inst.b.y, inst.b.z * kept, inst.b.w);
    o.particleC = inst.c;
    if (sight.local <= 0.0) o.position = float4(0, 0, -1, 1);
    return o;
  }
  if (d.material == kMaterialCombat && d.params0.y < 1.5) {
    // Ours (render/vfx/CombatFx): a streak or a dust puff, one instance each, around its centre a.xyz.
    //   streak (mode 0): stretched along b.xyz (its motion, tail -> head) and a.w wide, turned about that axis to face the
    //                    eye; shorter than its width = a round dot of a.w; b.w = alpha, c = tint + intensity;
    //   puff (mode 1):   a camera-facing quad of a.w, turned by b.x; b.y = its noise seed, b.z = alpha; c = its colour.
    const VfxInstance inst = loadInstance(d.firstInstance + instance);
    const float3 right = float3(f.view[0].x, f.view[1].x, f.view[2].x), up = float3(f.view[0].y, f.view[1].y, f.view[2].y);
    const float3 centre = mul(float4(inst.a.xyz, 1.0), d.model).xyz;
    float3 w;
    if (d.params0.y < 0.5) {
      // Never thinner than kMinPixels on screen (a thinner streak shimmers as loose pixels); what is widened is dimmed
      // by as much, so it carries the same light.
      static const float kMinPixels = 3.0;
      const float pixel = 2.0 * length(centre - f.cameraPosition) / max(f.projectionY * f.screenSize.y, 1.0);  // world size of a pixel there
      const float width = max(inst.a.w, pixel * kMinPixels);
      const float3 axis = inst.b.xyz;
      const float len = length(axis);
      float dotShape = 0.0;
      if (len < width * 0.75) {
        w = centre + (right * v.position.x + up * v.position.y) * width;
        dotShape = 1.0;
      } else {
        float3 across = cross(axis / len, normalize(f.cameraPosition - centre));
        across = dot(across, across) > 1e-8 ? normalize(across) : right;
        w = centre + axis * v.position.y + across * (v.position.x * width);
      }
      const float kept = inst.a.w / width;
      o.particleB = float4(inst.b.w * (dotShape > 0.5 ? kept * kept : kept), dotShape, 0.0, 0.0);
    } else {
      const float cs = cos(inst.b.x), sn = sin(inst.b.x);
      const float2 q = float2(v.position.x * cs - v.position.y * sn, v.position.x * sn + v.position.y * cs) * inst.a.w;
      w = centre + right * q.x + up * q.y;
      o.particleB = inst.b;
    }
    o.position = mul(float4(w, 1.0), f.viewProjection);
    o.local = v.position;
    o.world = w;
    o.normal = float3(0, 1, 0);
    o.particleC = inst.c;
    if (sight.local <= 0.0) o.position = float4(0, 0, -1, 1);
    return o;
  }
  if (d.material == kMaterialCombat && d.params0.y > 1.5 && d.params0.y < 2.5) {
    // An energy sphere: its surface boils (color.a = how far); heat = the noise.
    const float n = snoise(p * 3.0 + float3(0.0, d.params0.x * 2.2, d.params0.x * 1.3));
    p += v.normal * n * d.color.a;
    o.heat = n;
  }
  if (d.material == kMaterialFlame) {
    // flameMaterial's vertex: the boiling surface (the noise scrolls up +z and churns), pushed along the normal.
    const float t = d.params0.x, amp = d.params0.y;
    const float3 q = v.position * 1.6 + float3(0.0, 0.0, -t * 1.4);
    const float n = fbm(q + float3(t * 0.35, t * 0.2, 0.0));
    o.heat = n;
    p = v.position + v.normal * n * amp;
  }
  if (d.material == kMaterialBlessWave) {
    // BlessVFX WAVE_VERTEX: the ring's radius ripples with its angle, its height waves; vEnergy rides in `heat`.
    const float t = d.params0.x, noise = d.params0.y, height = d.params0.z, radius = d.params0.w;
    const float a = atan2(v.position.y, v.position.x);
    const float n = sin(a * 11.0 + t * 7.0) * 0.48 + sin(a * 23.0 - t * 4.0) * 0.22 + cos(a * 37.0 + t * 3.0) * 0.12;
    p.xy *= radius + n * noise;
    p.z += sin(a * 9.0 - t * 6.0) * noise * 0.16 + sin(a * 7.0 + t * 3.0) * height * 0.12;
    o.heat = 0.52 + 0.48 * sin(a * 13.0 - t * 8.0 + n * 4.0);
  }
  if (d.material == kMaterialPfTendril) {
    // TENDRIL_VERTEX (aAlong = uv.x): waves along the strand, all of it drawn in as it collapses. vNoise rides in heat.
    const float t = d.params0.x, collapse = d.params0.y, turbulence = d.params0.z, splineNoise = d.params0.w;
    const float along = v.u;
    const float wave = sin(t * 3.4 + along * 18.0 + v.position.z * 4.0);
    const float wave2 = cos(t * 2.1 - along * 13.0 + v.position.x * 5.0);
    o.heat = wave * 0.5 + wave2 * 0.5;
    p.xy += float2(wave, wave2) * turbulence * (0.25 + along);
    p.xz += float2(wave2, wave) * splineNoise * sin(along * 3.14159);
    p *= lerp(1.0, 0.07, collapse);
  }
  float webPulse = 0.0, webVisible = 0.0;
  if (d.material == kMaterialWebThread) {
    // THREAD_VERTEX: a thread grows in from its delay, waves, tightens, carries a travelling pulse. aAlong = u;
    // aDelay / aPhase unpacked from v.
    const float t = d.params0.x, pulseSpeed = d.params0.y, formation = d.params0.z, tightening = d.params0.w, displacement = d.params1.x;
    const float along = v.u;
    const float k = floor(v.v / 2.0);
    const float delay = v.v - 2.0 * k, phase = k / 1000.0 * 6.2831853;
    webVisible = smoothstep(delay, delay + 0.18, formation - along * 0.2);
    const float wave = sin(t * 2.7 + along * 17.0 + phase) * displacement;
    const float wave2 = cos(t * 1.9 - along * 12.0 + phase * 1.7) * displacement;
    p.x += wave * (0.25 + along);
    p.y += wave2 * (0.35 + along);
    p.z += sin(t * 2.1 + along * 9.0 + phase) * displacement * 1.6;
    p.xy *= lerp(1.0, 1.0 - tightening, smoothstep(0.68, 0.92, formation));
    const float pulse = frac(t * pulseSpeed * 0.27 + along + phase);
    webPulse = smoothstep(0.0, 0.07, pulse) * (1.0 - smoothstep(0.11, 0.19, pulse));
  }
  if (d.material == kMaterialPfCore || d.material == kMaterialPfShell) {
    // CORE_VERTEX / SHELL_VERTEX: the surface pushed along its normal by a moving interference; vWarp rides in heat.
    const float t = d.params0.x, distortion = d.params0.y;
    const float n = d.material == kMaterialPfCore ? sin(p.x * 18.0 + t * 9.0) * cos(p.y * 15.0 - t * 7.0) * sin(p.z * 17.0 + t * 5.0)
                                                  : sin(p.x * 9.0 + t * 13.0) * cos(p.y * 8.0 - t * 9.0) * sin(p.z * 10.0 + t * 7.0);
    p += v.normal * n * distortion;
    o.heat = n;
  }
  if (d.material == kMaterialMissileCore || d.material == kMaterialMissileShell) {
    // BOLT_VERTEX
    const float t = d.params0.x, distort = d.params0.y, scale = d.params0.z;
    const float n = sin(v.position.x * 14.0 + t * 8.0) * cos(v.position.y * 17.0 - t * 6.0) + sin(v.position.z * 23.0 + t * 4.0) * 0.35;
    p += normalize(v.position + 0.001) * n * distort;
    p.x *= 0.55;
    p *= scale;
  }
  // -Zpr: mul(v, M) is glm's M * v, so world = model * instance * p.
  float4 world = float4(p, 1.0);
  float4 normal = float4(v.normal, 0.0);
  if (d.firstInstance != 0xFFFFFFFFu) {
    const VfxInstance inst = loadInstance(d.firstInstance + instance);
    world = mul(world, inst.matrix);
    normal = mul(normal, inst.matrix);
    o.particleC = inst.c;  // instanceColor
  }
  world = mul(world, d.model);
  normal = mul(normal, d.model);
  o.position = mul(world, f.viewProjection);
  o.local = d.material == kMaterialWebThread ? float3(webVisible, webPulse, 0.0) : p;  // THREAD: vVisible, vPulse
  o.world = world.xyz;
  o.normal = normalize(normal.xyz + 1e-6);
  if (sight.local <= 0.0) o.position = float4(0, 0, -1, 1);  // out of sight: nothing (an effect is light)
  return o;
}

float4 PSMain(VSOut i) : SV_Target0 {
  const VfxDraw d = loadDraw();
  float3 c = 0.0;
  float a = 1.0;
  if (d.material == kMaterialMissileCore) {
    // CORE_FRAGMENT
    const float t = d.params0.x, glow = d.params0.w;
    const float center = 1.0 - smoothstep(0.015, 0.16, length(i.local.xy));
    const float pulse = 0.84 + 0.16 * sin(t * 19.0 + i.local.z * 20.0);
    c = lerp(float3(0.17, 0.045, 0.55), float3(0.72, 0.46, 1.0), center);
    c = lerp(c, float3(0.97, 0.91, 1.0), pow(center, 3.0));
    c *= glow * pulse;
    a = 0.98;
  } else if (d.material == kMaterialMissileShell) {
    // SHELL_FRAGMENT
    const float t = d.params0.x, glow = d.params0.w, opacity = d.params1.x;
    const float3 q = i.local;
    const float n = sin(q.x * 39.0 + t * 11.0) * sin(q.y * 31.0 - t * 9.0) * sin(q.z * 27.0 + t * 8.0);
    const float bands = 0.44 + 0.56 * abs(sin(atan2(q.y, q.x) * 6.0 + t * 4.0));
    a = clamp((0.48 + n * 0.3) * bands * opacity, 0.0, 0.82);
    c = lerp(float3(0.13, 0.025, 0.43), float3(0.65, 0.35, 0.98), bands) * glow;
  } else if (d.material == kMaterialMissileTrail) {
    // TRAIL_FRAGMENT
    const float t = d.params0.x, opacity = d.params0.y, breakup = d.params0.z;
    const float u = i.uv.x, v = i.uv.y;
    const float tip = smoothstep(0.0, 0.25, u);
    const float fade = pow(max(u, 0.0), 1.7);
    const float noise = sin(u * 72.0 + t * 8.0) * sin(u * 31.0 - t * 5.0);
    const float cuts = smoothstep(-0.4 + breakup * 0.5, 0.48 + breakup * 0.5, noise);
    const float core = 1.0 - smoothstep(0.22, 0.5, abs(v - 0.5));
    c = lerp(float3(0.12, 0.025, 0.46), float3(0.75, 0.52, 1.0), tip);
    c = lerp(c, float3(0.97, 0.92, 1.0), core * tip);
    a = opacity * fade * cuts * (0.35 + 0.65 * core);
  } else if (d.material == kMaterialFlame) {
    // flameMaterial's fragment: facing the viewer = the hot core, grazing = the thin flaring edge.
    const MeshFrame f = loadFrame(push.frame);
    const float opacity = d.params0.z;
    const bool edgeFade = d.params0.w > 0.5;
    const float facing = saturate(dot(normalize(i.normal), normalize(f.cameraPosition - i.world)));
    const float heat = saturate(facing * 0.85 + i.heat * 0.6 + 0.15);
    const float3 red = float3(0.55, 0.06, 0.01), orange = float3(1.0, 0.42, 0.05), yellow = float3(1.0, 0.82, 0.35), white = float3(1.0, 0.97, 0.88);
    float3 col = lerp(red, orange, smoothstep(0.0, 0.45, heat));
    col = lerp(col, yellow, smoothstep(0.45, 0.75, heat));
    col = lerp(col, white, smoothstep(0.8, 1.0, heat));
    a = opacity * (edgeFade ? smoothstep(0.0, 0.55, facing) : 1.0);
    c = col * a;
  } else if (d.material == kMaterialImpactParticle) {
    // FireballImpactVFX's fragment: kind 0 the fire flipbook, 1 a procedural flame, 2 smoke.
    const float2 uv = i.uv;
    const float frameValue = i.particleB.y, alpha = i.particleB.z, intensity = i.particleB.w, kind = i.particleC.w;
    float3 color = i.particleC.rgb;
    if (kind < 0.5) {
      // The atlas cell (Ember: frame 0 top left) is a layer of the cooked clip: params1 maps the cell's uv (v down)
      // into the trimmed texture (xy: cell size in pixels, zw: the crop), color.xy = 1 / texture size.
      const float frame = floor(fmod(frameValue, 16.0));
      const float2 tex = cellToTexture(d, clamp(uv, 0.015, 0.985));
      const float4 texel = gTextureArrays[NonUniformResourceIndex(d.texture)].Sample(gSamplers[push.samplerIndex], float3(tex, frame));
      a = texel.a * alpha;
      color *= texel.rgb;
    } else if (kind < 1.5) {
      const float2 q = (uv - 0.5) * float2(1.0, 1.8);
      const float dd = length(q);
      a = (1.0 - smoothstep(0.02, 0.5, dd)) * alpha;
      color *= lerp(float3(1.0, 0.98, 0.78), float3(1.0, 0.18, 0.015), smoothstep(0.05, 0.42, dd));
    } else {
      const float2 q = (uv - 0.5) * float2(1.0, 1.35);
      const float n = noise2(uv * 5.3 + float2(frameValue * 0.008, -frameValue * 0.013)) * 0.55 + noise2(uv * 11.0 + frameValue * 0.004) * 0.25;
      const float dd = length(q);
      const float cloud = 1.0 - smoothstep(0.18 + n * 0.12, 0.58 + n * 0.2, dd);
      a = cloud * alpha;
      color *= 0.62 + n * 0.55;
    }
    if (a < 0.004) discard;
    c = color * intensity;
  } else if (d.material == kMaterialBlessWave) {
    // BlessVFX WAVE_FRAGMENT
    const float t = d.params0.x, opacity = d.params1.x, emissive = d.params1.y;
    const float streak = smoothstep(0.26, 0.88, i.heat);
    const float3 amber = float3(1.0, 0.28, 0.025), gold = float3(1.0, 0.67, 0.16), ivory = float3(1.0, 0.91, 0.62);
    c = lerp(amber, gold, streak);
    c = lerp(c, ivory, pow(streak, 5.0));
    const float flicker = 0.76 + 0.24 * sin(t * 15.0 + i.heat * 8.0);
    c *= emissive * flicker;
    a = opacity * (0.35 + streak * 0.65);
  } else if (d.material == kMaterialPfTendril) {
    // TENDRIL_FRAGMENT
    const float t = d.params0.x, opacity = d.params1.x;
    const float along = i.uv.x;
    float pulse = smoothstep(0.0, 0.22, frac(t * 0.9 + along));
    pulse *= 1.0 - smoothstep(0.28, 0.55, frac(t * 0.9 + along));
    const float3 indigo = float3(0.12, 0.08, 0.72), violet = float3(0.42, 0.22, 1.0), lavender = float3(0.77, 0.63, 1.0);
    float3 color = lerp(indigo, violet, smoothstep(0.0, 0.65, along));
    color = lerp(color, lavender, saturate(pulse * 0.82 + smoothstep(0.78, 1.0, along) * 0.35));
    const float flicker = 0.72 + 0.28 * sin(t * 11.0 + i.heat * 4.0);
    a = opacity * flicker * (0.48 + pulse * 0.52);
    c = color * (1.5 + pulse * 2.5);
  } else if (d.material == kMaterialPfCore) {
    // CORE_FRAGMENT
    const float t = d.params0.x, emission = d.params1.x;
    const float3 q = i.local;
    const float turbulence = 0.5 + 0.5 * sin(q.x * 24.0 + t * 11.0) * cos(q.y * 22.0 - t * 8.0) * sin(q.z * 25.0 + t * 6.0);
    float3 color = lerp(float3(0.33, 0.13, 1.0), float3(0.76, 0.61, 1.0), turbulence);
    color = lerp(color, float3(1.0, 0.96, 1.0), smoothstep(0.75, 1.0, turbulence));
    c = color * emission;
    a = 0.98;
  } else if (d.material == kMaterialPfShell) {
    // SHELL_FRAGMENT: brighter toward the silhouette (the view-space normal's z).
    const MeshFrame f = loadFrame(push.frame);
    const float opacity = d.params1.x, distortion = d.params0.y;
    const float viewZ = mul(float4(normalize(i.normal), 0.0), f.view).z;
    const float edge = pow(1.0 - abs(viewZ), 1.5);
    c = lerp(float3(0.28, 0.16, 0.96), float3(0.86, 0.75, 1.0), saturate(edge + abs(i.heat) * distortion)) * 2.3;
    a = opacity * (0.2 + edge * 0.8);
  } else if (d.material == kMaterialWebThread) {
    // THREAD_FRAGMENT: indigo to lavender along the thread, a bevel and a rim in view space.
    const MeshFrame f = loadFrame(push.frame);
    const float energy = d.params1.y, opacity = d.params1.z;
    const float along = i.uv.x, visible = i.local.x, pulse = i.local.y;
    const float3 indigo = float3(0.12, 0.075, 0.68), violet = float3(0.42, 0.18, 0.94), lavender = float3(0.78, 0.66, 1.0),
                 cyanLavender = float3(0.57, 0.78, 1.0);
    float3 color = lerp(indigo, violet, smoothstep(0.02, 0.72, along));
    color = lerp(color, lavender, saturate(pulse * 0.92 + smoothstep(0.76, 1.0, along) * 0.16));
    color = lerp(color, cyanLavender, pulse * 0.12);
    const float3 viewNormal = normalize(mul(float4(normalize(i.normal), 0.0), f.view).xyz);
    const float3 viewDirection = normalize(-mul(float4(i.world, 1.0), f.view).xyz);
    const float bevel = 0.42 + 0.58 * abs(dot(viewNormal, normalize(float3(-0.36, 0.48, 0.8))));
    const float rim = pow(1.0 - abs(dot(viewNormal, viewDirection)), 2.0);
    color = color * bevel + lavender * rim * 0.62;
    a = opacity * visible * (0.48 + pulse * 0.5);
    c = color * energy * (0.72 + pulse * 1.6);
  } else if (d.material == kMaterialSpriteSheet) {
    // SpriteMaterial (map = the sheet's cell, colour = a scalar, opacity, alphaTest 0.02), additive.
    const float4 texel = gTextureArrays[NonUniformResourceIndex(d.texture)].Sample(gSamplers[push.samplerIndex], float3(cellToTexture(d, i.uv), i.particleB.y));
    a = texel.a * i.particleB.z;
    if (a < 0.02) discard;
    c = texel.rgb * i.particleB.w;
  } else if (d.material == kMaterialVenomSmoke) {
    // VENOM_SMOKE_FRAGMENT: ragged smoke lobes from the sphere's own surface, no texture.
    const float t = d.params0.x, opacity = d.params0.y, seed = d.params0.z;
    // Fixed 2026-10-21 (the user: no green smoke at all): every fragment lies on the sphere's surface (radius 1), past the ragged
    // edge (0.72 + field x 0.44), so almost all were discarded, and the colour was near black. Now a soft lobe: dense where it faces
    // the eye, thinning to nothing at its rim, torn by the same noise, an acid green.
    const float3 sp = i.local;
    const float3 p = sp + float3(seed * 2.7, seed * 0.83, t * 0.18);
    const float field = smokeField(p, t);
    const MeshFrame f = loadFrame(push.frame);
    const float facing = abs(dot(normalize(i.normal), normalize(f.cameraPosition - i.world)));
    const float body = smoothstep(0.05, 0.75, facing + (field - 0.5) * 0.5);
    const float pockets = 0.45 + 0.55 * smoothstep(0.2, 0.7, field);
    a = body * pockets * opacity;
    if (a < 0.018) discard;
    const float variation = smoothstep(0.28, 0.8, field);
    c = lerp(float3(0.12, 0.4, 0.06), float3(0.36, 0.8, 0.15), variation);
  } else if (d.material == kMaterialFlipbookParticle) {
    // ParticleEmitter's fragment: the sheet's cell, its uv rippled a little, x tint x emissive x uIntensity.
    const float frameValue = i.particleB.y, alpha = i.particleB.z, emissive = i.particleB.w * d.params0.x;
    const float frame = floor(fmod(frameValue, 16.0));
    float2 localUv = clamp(i.uv, 0.02, 0.98);
    const float turbulence = sin(localUv.y * 13.0 + frameValue * 0.37) * sin(localUv.x * 9.0 - frameValue * 0.29);
    localUv += float2(turbulence * 0.014, turbulence * 0.006);
    const float4 flame = gTextureArrays[NonUniformResourceIndex(d.texture)].Sample(gSamplers[push.samplerIndex],
                                                                                   float3(cellToTexture(d, clamp(localUv, 0.02, 0.98)), frame));
    a = flame.a * alpha;
    if (a < 0.006) discard;
    c = flame.rgb * i.particleC.rgb * emissive;
  } else if (d.material == kMaterialImpactFlash) {
    const float opacity = d.params0.x, intensity = d.params0.y;
    const float dd = length((i.uv - 0.5) * float2(1.0, 1.15));
    const float core = exp(-dd * 18.0), halo = exp(-dd * 5.0);
    a = (core + halo * 0.36) * opacity;
    if (a < 0.005) discard;
    c = lerp(float3(1.0, 0.46, 0.04), d.color.rgb, core) * a * intensity;
  } else if (d.material == kMaterialHoly) {
    // Ours (render/vfx/HolyLight): the cures', the meal's and the potions' light. params0 = time, mode, intensity,
    // opacity; color.rgb = its colour; params1.rgb = the hot core's colour, params1.a = the ground ring's radius.
    const MeshFrame f = loadFrame(push.frame);
    const float t = d.params0.x, mode = d.params0.y, intensity = d.params0.z, opacity = d.params0.w;
    if (mode > 4.5) {
      // The soft looks of 2026-11-13 (render/vfx/HolyFx; the user's brief on holy light): everything feathered, nothing sharp;
      // color = the light's colour, params1.rgb = its warm white core, well over 1 so the bloom takes it.
      if (mode < 5.5) {
        // 5, a god ray (a card: u across, v from its foot up to the sky; params1.a its seed): soft from side to side, gone toward
        // the sky and gentle at its foot, a slow shimmer running down it.
        const float across = pow(saturate(1.0 - abs(i.uv.x * 2.0 - 1.0)), 2.2);
        const float along = smoothstep(0.0, 0.08, i.uv.y) * pow(saturate(1.0 - i.uv.y), 1.3);
        const float shimmer = noise2(float2(i.uv.x * 5.0 + d.params1.a * 9.0, i.uv.y * 3.0 + t * 0.5)) * 0.6 + noise2(float2(i.uv.x * 12.0 - d.params1.a * 5.0, i.uv.y * 7.0 + t * 0.9)) * 0.4;
        a = across * along * (0.4 + 0.6 * shimmer) * 0.75 * opacity;
        c = lerp(d.color.rgb, d.params1.rgb, across * across * across * 0.7) * 0.95 * intensity;
      } else if (mode < 6.5) {
        // 6, not drawn (it was a circle of rings and rays of my own; the holy spells' mark is the original sigil: vfx/SigilParts.h).
        discard;
      } else if (mode < 7.5) {
        // 7, the bloom (a billboard; b.z alpha, b.w intensity, c its tint): a wide soft glow with a warm white heart.
        const float dd = length((i.uv - 0.5) * 2.0);
        const float heart = exp(-dd * dd * 16.0), halo = exp(-dd * dd * 3.5) * (1.0 - smoothstep(0.75, 1.0, dd));
        a = saturate(heart + halo * 0.4) * 0.8 * i.particleB.z * opacity;
        if (a < 0.004) discard;
        c = lerp(i.particleC.rgb, d.params1.rgb, heart * 0.8) * (0.8 + 0.9 * heart) * i.particleB.w * intensity;
      } else {
        // 8, a beam (a card: u across, v along; params1.a its seed): an almost white core in a wide soft sheath, its width and its
        // colour varying along it, layers of light running down it at different speeds.
        const float x = abs(i.uv.x * 2.0 - 1.0);
        const float wob = noise2(float2(i.uv.y * 7.0 - t * 5.0, d.params1.a * 11.0)) * 0.6 + noise2(float2(i.uv.y * 19.0 - t * 11.0, d.params1.a * 3.0)) * 0.4;
        const float core = 1.0 - smoothstep(0.0, 0.16 + 0.14 * wob, x);
        const float sheath = pow(saturate(1.0 - x), 2.4);
        const float ends = smoothstep(0.0, 0.03, i.uv.y) * (1.0 - smoothstep(0.75, 1.0, i.uv.y));
        a = saturate(core + sheath * (0.45 + 0.4 * wob)) * ends * opacity;
        c = lerp(lerp(d.color.rgb, d.params1.rgb, sheath), float3(1.0, 1.0, 0.98), core) * (1.0 + 1.6 * core) * intensity;
      }
    } else if (mode < 0.5 || mode > 2.5) {
      // A shaft of light (an open cylinder, u around, v up): seen through as a volume, brightest where it faces the eye,
      // faded toward its top, with rays rising through it.
      const float facing = abs(dot(normalize(i.normal), normalize(f.cameraPosition - i.world)));
      const float body = pow(facing, 1.6);
      const float v = i.uv.y;
      const float along = smoothstep(0.0, 0.1, v) * (1.0 - smoothstep(0.35, 1.0, v));
      const float rays = noise2(float2(i.uv.x * 14.0, v * 3.0 - t * 1.6)) * 0.6 + noise2(float2(i.uv.x * 31.0, v * 6.0 - t * 2.7)) * 0.4;
      a = body * along * (0.45 + 0.9 * smoothstep(0.35, 0.85, rays)) * opacity;
      c = lerp(d.color.rgb, d.params1.rgb, saturate(body * body * body * 0.6)) * intensity;
    } else if (mode < 1.5) {
      // The ground's glow (a disc, u around, v out): a soft pool and a sparkling ring at params1.a of its radius.
      const float r = i.uv.y, around = i.uv.x;
      const float pool = pow(saturate(1.0 - r), 2.2) * 0.55;
      const float ring = exp(-pow((r - d.params1.a) / 0.12, 2.0)) * 0.6;
      const float sparkle = 0.65 + 0.35 * noise2(float2(around * 40.0 + t * 3.0, r * 6.0 - t * 2.0));
      a = (pool + ring * sparkle) * opacity;
      c = lerp(d.color.rgb, d.params1.rgb, ring * 0.5) * intensity;
    } else if (mode < 2.5) {
      // A mote: a soft dot of light facing the camera (instance b = rotation, -, alpha, intensity; c = its tint).
      const float dd = length(i.uv - 0.5);
      const float core = exp(-dd * dd * 90.0), halo = exp(-dd * dd * 18.0) * 0.45;
      a = (core + halo) * i.particleB.z * opacity;
      if (a < 0.004) discard;
      c = lerp(i.particleC.rgb, d.params1.rgb, core) * i.particleB.w * intensity;
    } else {
      // A ribbon of light along a tube or a ring (u along): brightest where it faces the eye, faded at both ends, a
      // current running along it.
      const float facing = abs(dot(normalize(i.normal), normalize(f.cameraPosition - i.world)));
      const float ends = mode < 3.5 ? smoothstep(0.0, 0.18, i.uv.x) * (1.0 - smoothstep(0.82, 1.0, i.uv.x)) : 1.0;
      const float flow = 0.7 + 0.3 * sin(i.uv.x * 24.0 - t * 9.0);
      a = (0.25 + 0.75 * facing) * ends * opacity;
      c = lerp(d.color.rgb, d.params1.rgb, facing * facing * 0.5) * intensity * flow;
    }
  } else if (d.material == kMaterialCombat) {
    // Ours (render/vfx/CombatFx): the blows' and the Arcano bolt's light. params0 = time, mode, intensity, opacity;
    // color.rgb = the energy's colour; params1.rgb = the hot core's colour, params1.a = the mode's own number.
    const MeshFrame f = loadFrame(push.frame);
    const float t = d.params0.x, mode = d.params0.y, intensity = d.params0.z, opacity = d.params0.w;
    if (mode < 0.5) {
      // A streak of light (u across, v tail -> head: brightest at the head, a white-hot thread down its middle), or a
      // round dot.
      const float2 q = (i.uv - 0.5) * 2.0;
      float shape, hot;
      if (i.particleB.y > 0.5) {
        const float r2 = dot(q, q);
        shape = exp(-r2 * 4.5);
        hot = exp(-r2 * 22.0);
      } else {
        const float across = q.x * q.x, along = i.uv.y;
        shape = exp(-across * 5.0) * (0.2 + 0.8 * along) * smoothstep(0.0, 0.2, along) * (1.0 - smoothstep(0.85, 1.0, along));
        hot = exp(-across * 30.0) * along;
      }
      a = shape * i.particleB.x * opacity;
      if (a < 0.003) discard;
      c = lerp(i.particleC.rgb, d.params1.rgb, saturate(hot)) * i.particleC.w * intensity;
    } else if (mode < 1.5) {
      // A puff of dust: a ragged soft disc, lit by the scene's own light like the ground it came from (dark at night,
      // coloured by a spell's light), alpha-blended.
      const float2 q = (i.uv - 0.5) * 2.0;
      const float n = noise2(i.uv * 3.5 + i.particleB.y) * 0.6 + noise2(i.uv * 7.0 - i.particleB.y) * 0.4;
      const float shape = saturate(1.0 - smoothstep(0.3, 1.0, length(q) + (n - 0.5) * 0.55));
      const float alpha = shape * i.particleB.z * opacity;
      if (alpha < 0.003) discard;
      const float3 toEye = normalize(f.cameraPosition - i.world);
      Surface s = defaultSurface(i.world, normalize(toEye * 0.55 + float3(0.0, 0.45, 0.0)), i.particleC.rgb);
      s.roughness = 1.0;
      s.metallic = 0.0;
      s.receivesCardShadow = 0.0;
      s.sightAt = d.sightAt;
      const Sight sight = tacticalSight(f, d.sightAt);
      const float3 lit = shadeInSight(f, s, sight) * (0.85 + 0.3 * n);
      return float4(applyVolume(f, lit, i.world) * i.sight * alpha, alpha);
    } else if (mode < 2.5) {
      // An energy sphere: a hot heart where it faces the eye (params1.a = how much of it), a rim at its edge, boiling.
      const float facing = abs(dot(normalize(i.normal), normalize(f.cameraPosition - i.world)));
      const float coreWeight = d.params1.a;
      const float core = pow(facing, 2.5) * coreWeight;
      // A shell (no heart) keeps only a thin edge, so it reads as a wave in the air, never as a glass ball.
      const float rim = pow(1.0 - facing, lerp(5.0, 2.2, coreWeight));
      const float boil = 0.72 + 0.28 * snoise(i.local * 5.0 + float3(0.0, t * 4.0, t * 2.0));
      a = (core + rim * (1.0 - 0.4 * coreWeight)) * boil * opacity;
      c = lerp(d.color.rgb, d.params1.rgb, saturate(core * 1.2)) * intensity;
    } else if (mode < 3.5) {
      // A ring of light on the ground (a disc, u around, v out): a thin bright ring at params1.a of its radius, a faint
      // pool inside, sparkling.
      const float r = i.uv.y, around = i.uv.x;
      const float ring = exp(-pow((r - d.params1.a) / 0.07, 2.0));
      const float pool = pow(saturate(1.0 - r), 2.5) * 0.25;
      const float sparkle = 0.7 + 0.3 * noise2(float2(around * 48.0 + t * 4.0, r * 8.0 - t * 3.0));
      a = (ring * sparkle + pool) * opacity;
      c = lerp(d.color.rgb, d.params1.rgb, ring * 0.5) * intensity;
    } else if (mode < 4.5) {
      // A trail (a tube, u from its tail to its head): brightest at the head and where it faces the eye, a current in it.
      const float facing = abs(dot(normalize(i.normal), normalize(f.cameraPosition - i.world)));
      const float along = i.uv.x;
      a = (0.3 + 0.7 * pow(facing, 1.5)) * pow(along, 1.6) * opacity * (0.75 + 0.25 * sin(along * 30.0 - t * 20.0));
      c = lerp(d.color.rgb, d.params1.rgb, facing * facing * along) * intensity;
    } else if (mode >= 5.5) {
      // Lightning (render/vfx/Lightning, Relâmpago 02): a jagged tube from the sky to the body (u from the top to the foot). A
      // white-hot thread down its middle where it faces the eye, the energy's colour in the shell around it, a hard crackle
      // along its length; params1.a = how much of the bolt is lit (a flash that dies from the top), color.a = unused.
      const float facing = abs(dot(normalize(i.normal), normalize(f.cameraPosition - i.world)));
      const float along = i.uv.x;
      const float crackle = 0.78 + 0.22 * sin(along * 140.0 + t * 130.0 + i.uv.y * 6.0);
      const float lit = smoothstep(0.0, 0.08, d.params1.a - along);
      a = (0.35 + 0.65 * pow(facing, 1.2)) * opacity * crackle * lit;
      if (a < 0.003) discard;
      c = lerp(d.color.rgb, d.params1.rgb, saturate(pow(facing, 3.0) * 1.3)) * intensity;
    } else {
      // A blade's cut (a sheet along the swing, u along its path, v from its inner side to the cutting edge): only the
      // part between the tail (color.a) and the head (params1.a) shows; a white-hot edge, a thin steel wash behind it,
      // brightest near the head; streaked along its length like light caught on a moving edge.
      const float s = i.uv.x, v = i.uv.y, head = d.params1.a, tail = d.color.a;
      if (s > head || s < tail) discard;
      const float span = max(head - tail, 1e-3);
      const float fromTail = smoothstep(0.0, 0.35, (s - tail) / span);
      const float atHead = exp(-pow((head - s) / 0.1, 2.0));
      const float edge = exp(-pow((1.0 - v) / 0.1, 2.0));
      const float wash = pow(v, 2.2) * 0.32;
      const float streaks = 0.75 + 0.25 * noise2(float2(s * 40.0, v * 3.0));
      a = (edge + wash * streaks) * fromTail * (0.65 + 0.7 * atHead) * opacity;
      if (a < 0.003) discard;
      c = lerp(d.color.rgb, d.params1.rgb, saturate(edge * 0.8 + atHead * 0.4)) * intensity;
    }
  } else if (d.material == kMaterialIceStorm) {
    // render/vfx/IceStorm (Tempestade de Gelo). params0 = time, mode, intensity, opacity. Alpha-blended, as Blizzard2D's pass.
    const MeshFrame f = loadFrame(push.frame);
    const float t = d.params0.x, mode = d.params0.y, intensity = d.params0.z, opacity = d.params0.w;
    if (mode > 7.5) {
      // The ice look of 2026-11-12 (render/vfx/IceFx; the user's brief): ice is near white, its thin edges white, its body pale
      // cyan, only deep cracks and the magic's glow strong blue; it never fades, it dissolves through noise with a bright lip.
      static const float3 white = float3(1.0, 1.0, 1.0), pale = float3(0.80, 0.93, 1.0), deep = float3(0.16, 0.46, 1.0);
      if (mode < 8.5) {
        // 8, a body of ice (a faceted mesh; instance c = alpha, seed + 100 x its radius, dissolve 0..1, the inner glow). Built the
        // way real-time ice is (the study of 2026-11-12: Unity's and UE4's parallax ice, the Beer-Lambert absorption, the faceted
        // ice of ice-frost-skill-vfx):
        //   refraction  the scene behind it is read through the facet, bent by the ice (index 1.31): the world shows through, moved;
        //   absorption  the blue is thickness, not paint: red is taken first (sigma 3.3, 1.75, 0.78 a metre), so a thin edge or a
        //               point stays near white and the thick middle goes cyan;
        //   Fresnel     Schlick, F0 0.02: the facets mirror the sky at a grazing angle, each one differently as the eye moves;
        //   parallax    the fracture network read at three depths along the bent ray: white cracks inside the ice, the deeper
        //               fainter and bluer, sliding past each other as the eye moves; a milky core;
        //   rime        white frost on the edges between the facets, at the foot and on the point; glitter in it that flashes
        //               with the angle of view; a sharp highlight on each facet.
        // It leaves by being eaten through noise behind a bright lip, never by fading.
        const float alpha = i.particleC.x, dissolve = i.particleC.z, glow = i.particleC.w;
        const float seed = frac(i.particleC.y), packed = floor(i.particleC.y) * 0.01;
        const float radius = packed > 0.005 ? clamp(packed, 0.03, 0.45) : 0.15;
        const float3 V = normalize(f.cameraPosition - i.world);
        float3 N = normalize(i.normal);
        if (dot(N, V) < 0.0) N = -N;
        const float nv = saturate(dot(N, V));
        const float fres = 0.02 + 0.98 * pow(1.0 - nv, 5.0);
        // the ice the eye's ray crosses: about the chord of the crystal, less toward its two points
        const float along = i.local.y;  // -0.5 its long point .. 0.5 its foot
        const float taper = saturate(min((along + 0.5) / 0.45, (0.5 - along) / 0.25));
        const float thick = 2.0 * radius * nv * (0.2 + 0.8 * taper);
        const float3 through = exp(-float3(3.3, 1.75, 0.78) * thick * 5.0);
        // the edges between the six facets, and where the frost sits
        const float sixth = atan2(i.local.z, i.local.x) / 1.0471976;
        const float toEdge = 1.0 - abs(frac(sixth) - 0.5) * 2.0;  // 0 on an edge
        const float edgeW = max(fwidth(toEdge) * 1.5, 0.02);
        const float edgeLine = 1.0 - smoothstep(0.0, 0.05 + edgeW, toEdge);
        const float grain = noise3(i.world * 14.0 + seed * 9.0);
        const float rime = saturate((1.0 - smoothstep(0.0, 0.06, toEdge)) * 0.45 + smoothstep(0.25, 0.5, along) * 0.5 + smoothstep(-0.4, -0.5, along) * 0.35) *
                           (0.45 + 0.55 * grain);
        // refraction: the scene behind, read where the bent ray lands
        const float3 R = refract(-V, N, 1.0 / 1.31);
        const float3 right = float3(f.view[0].x, f.view[1].x, f.view[2].x), up = float3(f.view[0].y, f.view[1].y, f.view[2].y);
        const float3 moved = (R + V) * (thick * 1.6 + 0.06);
        const float away = max(length(f.cameraPosition - i.world), 0.5);
        const float2 shift = float2(dot(moved, right), -dot(moved, up)) * f.projectionY * f.screenSize.y * 0.5 / away;
        const int2 behindAt = int2(clamp(i.position.xy + shift, 0.0, f.screenSize - 1.0));
        const float3 behind = gTextures[NonUniformResourceIndex(push.backdrop & 0xFFFFu)].Load(int3(behindAt, 0)).rgb;
        // parallax: the cracks at three depths inside, and the milky core
        float cracks = 0.0;
        float3 crackTint = 0.0;
        static const float kDepth[3] = {0.012, 0.05, 0.11}, kWeight[3] = {0.8, 0.5, 0.3};
        for (int k = 0; k < 3; ++k) {
          const float depth = kDepth[k] * radius / 0.15;
          const float3 at = (i.world + R * depth) * (2.7 - k * 0.3) + seed * 31.0 + k * 7.3;
          const float wall = iceCracks(at);
          const float crackLine = (1.0 - smoothstep(0.0, 0.03 + fwidth(wall) * 1.2, wall)) * kWeight[k] * smoothstep(0.0, 0.06, thick - depth * 0.6);
          cracks += crackLine;
          crackTint += lerp(white, float3(0.62, 0.82, 1.0), k * 0.5) * crackLine;
        }
        const float milk = saturate(fbm((i.world + R * 0.05) * float3(2.2, 1.0, 2.2) + seed * 5.0) * 0.5 + 0.45) * nv * taper;
        // light: the facet's highlight and its glitter (the sun or the moon, and the spell's own light from above)
        const float3 L = normalize(f.sunDirection + float3(0.0, 0.35, 0.0));
        const float3 H = normalize(L + V), H2 = normalize(normalize(float3(0.25, 0.9, 0.3)) + V);
        const float spec = (pow(saturate(dot(N, H)), 160.0) + 0.6 * pow(saturate(dot(N, H2)), 90.0)) * (1.2 + 8.0 * fres);
        const float3 cell = i.world * 60.0, ci = floor(cell);
        const float3 tilt = normalize(N + (float3(hash31(ci + 3.1), hash31(ci + 7.7), hash31(ci + 11.3)) - 0.5) * 1.3);
        const float glitter = pow(saturate(dot(reflect(-V, tilt), L)), 40.0) * step(0.55, hash31(ci)) * (1.0 - smoothstep(0.15, 0.5, length(frac(cell) - 0.5))) *
                              (0.25 + rime);
        const float pulse = 0.8 + 0.2 * sin(t * 2.4 + seed * 30.0);
        const float3 own = push.brightness * volumeTransmittance(f, i.world);  // the ice's own light, display-relative like every effect
        const float3 sky = float3(0.55, 0.74, 1.0);
        // each facet takes the light differently (a crystal reads by its faces), and the ice has a body of its own: pale where it is
        // thin, deep cold blue where the eye looks through its thick middle
        const float facet = 0.45 + 0.55 * saturate(dot(N, normalize(float3(0.35, 0.75, 0.55))));
        const float deepness = saturate(thick * 3.2);
        float3 col = behind * through * (1.0 - fres) * (1.0 - 0.45 * milk) * (1.0 - 0.75 * rime) * 0.4;
        col += lerp(float3(0.60, 0.85, 1.0), float3(0.04, 0.27, 0.78), deepness) * facet * 0.46 * own;
        col += (float3(0.82, 0.92, 1.0) * milk * 0.3 + crackTint * 0.5 + white * (rime * 0.55 + edgeLine * 0.3 + spec * 0.8 + glitter * 1.8) + sky * fres * 0.75 +
                float3(0.44, 0.64, 1.0) * glow * pulse * (0.2 + 0.6 * cracks) * 0.55) * own;
        float cover = saturate(0.9 + 0.1 * rime + 0.3 * fres + 0.15 * cracks);
        // the exit: eaten away through smooth noise, a bright lip running ahead of the hole
        const float dn = saturate(fbm(i.local * float3(1.2, 2.2, 1.2) + seed * 13.0) * 0.5 + 0.5);
        const float kept = smoothstep(dissolve - 0.03, dissolve + 0.07, dn + 0.04) * (1.0 - smoothstep(0.9, 1.0, dissolve));
        const float lip = (1.0 - smoothstep(0.0, 0.12, abs(dn - dissolve - 0.03))) * step(0.001, dissolve) * (1.0 - smoothstep(0.85, 1.0, dissolve));
        col += float3(0.7, 0.92, 1.0) * lip * 1.6 * own;
        const float shown = saturate(cover * kept + lip * 0.6) * alpha * opacity * i.sight;
        if (shown < 0.004) discard;
        return float4(col * shown, shown);
      } else if (mode < 9.5) {
        // 9, frost on the ground (a disc or a hex lying flat): grown from the middle out to params1.x behind a bright leading edge,
        // melted back by params1.y (the growth run in reverse); params1.z = a crack mark struck into its middle, params1.w its seed.
        // A thin skin of rime: soft feathered crystals, the ground showing through it.
        const float2 wp = i.world.xz;
        const float r = length(i.local.xz);
        const float n = saturate(fbm(float3(wp * 1.1, d.params1.w * 7.0)) * 0.5 + 0.5);
        const float cover = d.params1.x * (1.0 - d.params1.y);
        const float rr = r + (n - 0.5) * 0.45;
        const float within = 1.0 - smoothstep(cover - 0.4, cover, rr);
        const float lead = smoothstep(cover - 0.4, cover - 0.12, rr) * (1.0 - smoothstep(cover - 0.12, cover + 0.02, rr));
        const float feather = smoothstep(0.55, 0.95, 1.0 - abs(snoise(float3(wp * 3.2, 1.7))));
        const float fine = saturate(fbm(float3(wp * 5.0, 4.0)) * 0.5 + 0.5);
        const float2 out2 = i.local.xz / max(r, 1e-4);
        const float lines = smoothstep(0.8, 0.97, 1.0 - abs(snoise(float3(out2 * 1.7 + d.params1.w * 9.0, r * 0.35))));
        const float mark = lines * (1.0 - smoothstep(0.05, 0.8, r)) * smoothstep(0.0, 0.08, r) * d.params1.z * (1.0 - d.params1.y);
        a = saturate((0.1 + 0.22 * n + feather * 0.3 + fine * 0.12) * within + lead * 0.55 + mark * 0.7) * opacity * (1.0 - smoothstep(0.85, 1.0, r));
        if (a < 0.004) discard;
        c = lerp(float3(0.66, 0.84, 0.98), white, saturate(feather * 0.7 + lead + n * 0.3));
        c = lerp(c, deep * 0.7, mark * 0.7 * (1.0 - lead)) * intensity;
      } else if (mode < 10.5) {
        // 10, cold mist (a billboard; b.y = its age 0..1, b.z alpha, c.w seed): a soft low cloud, torn by slow smooth noise, soft
        // on every side and softest where it meets the ground; white, then cyan, then gone.
        const float2 p = (i.uv - 0.5) * 2.0;
        const float age = i.particleB.y, seed = i.particleC.w;
        const float nz = saturate(fbm(float3(i.uv * 1.8 + seed * 7.0, t * 0.12 + seed)) * 0.5 + 0.5);
        const float blob = 1.0 - smoothstep(0.1, 1.0, length(p * float2(1.0, 1.2)) + (nz - 0.5) * 0.5);
        a = saturate(blob * 1.25) * (0.5 + 0.5 * nz) * i.particleB.z * pow(saturate(1.0 - age), 1.1) * smoothstep(0.0, 0.3, i.uv.y) * opacity;
        if (a < 0.004) discard;
        c = lerp(float3(0.92, 0.97, 1.0), float3(0.62, 0.86, 1.0), saturate(age * 1.4)) * intensity;
      } else if (mode < 11.5) {
        // 11, a glint (a billboard; b.z alpha, c.w seed): a small soft four-pointed star that breathes in and out.
        const float2 p = abs((i.uv - 0.5) * 2.0);
        const float star = exp(-p.x * 9.0) * exp(-p.y * 2.6) + exp(-p.y * 9.0) * exp(-p.x * 2.6) + exp(-dot(p, p) * 14.0);
        const float flick = 0.6 + 0.4 * sin(t * 7.0 + i.particleC.w * 40.0);
        a = saturate(star) * flick * i.particleB.z * (1.0 - smoothstep(0.7, 1.0, max(p.x, p.y))) * opacity;
        if (a < 0.004) discard;
        c = float3(0.9, 0.97, 1.0) * 1.5 * intensity;
      } else if (mode < 12.5) {
        // 12, a frost streak (u along: 0 its tail, 1 its head; v across; params1.x alpha, params1.y seed): the trail of flying ice.
        const float across = 1.0 - pow(abs(i.uv.y * 2.0 - 1.0), 1.5);
        const float along = smoothstep(0.0, 0.5, i.uv.x) * (1.0 - smoothstep(0.92, 1.0, i.uv.x));
        const float streak = noise2(float2(i.uv.x * 5.0 - t * 3.0, i.uv.y * 9.0 + d.params1.y * 5.0)) * 0.6 + noise2(float2(i.uv.x * 14.0 - t * 5.0, i.uv.y * 23.0)) * 0.4;
        a = across * along * smoothstep(0.25, 0.8, streak + i.uv.x * 0.3) * d.params1.x * opacity;
        if (a < 0.004) discard;
        c = lerp(float3(0.7, 0.9, 1.0), white, i.uv.x) * (1.0 + i.uv.x) * intensity;
      } else if (mode < 13.5) {
        // 13, the flash (a billboard; b.z alpha): a short soft burst, white in the middle with a cyan skirt.
        const float dd = length((i.uv - 0.5) * 2.0);
        a = exp(-dd * dd * 4.0) * (1.0 - smoothstep(0.6, 1.0, dd)) * i.particleB.z * 0.8 * opacity;
        if (a < 0.004) discard;
        c = lerp(float3(0.6, 0.85, 1.0), white, exp(-dd * dd * 10.0)) * 1.6 * intensity;
      } else {
        // 14, a body of water (render/vfx/WaterFx, 2026-11-26: a mesh: the orb, the jet, a drop, the wave, a crown, a ripple; instance
        // c = alpha, seed + 100 x its thickness, breakup 0..1, foam 0..1 (+2: its top foams, the wave's crest)). Built the way game water
        // is (the user's water brief):
        //   refraction  the scene behind it read through it, bent (index 1.33): the world shows through, moved;
        //   depth       Beer-Lambert, red taken first: thin water near clear, thick water teal;
        //   Fresnel     Schlick, F0 0.02: the sky in it at a grazing angle;
        //   glints      tiny sharp sun highlights on a surface stirred by moving ripples;
        //   foam        white on the rims, where it is painted and on a crest, in torn cells;
        //   breakup     it leaves torn through noise behind a white lip of foam, never faded.
        const float alpha = i.particleC.x, breakup = i.particleC.z;
        const float crest = step(1.5, i.particleC.w), painted = i.particleC.w - 2.0 * crest;
        const float seed = frac(i.particleC.y), packed = floor(i.particleC.y) * 0.01;
        const float thickness = packed > 0.005 ? clamp(packed, 0.01, 1.5) : 0.15;
        const float3 V = normalize(f.cameraPosition - i.world);
        float3 N = normalize(i.normal);
        if (dot(N, V) < 0.0) N = -N;
        const float3 q = i.world * 6.5 + float3(0.0, -t * 2.1, t * 1.3) + seed * 17.0;
        N = normalize(N + float3(snoise(q), snoise(q + 31.7), snoise(q + 63.1)) * 0.2);
        const float nv = saturate(dot(N, V));
        const float fres = 0.02 + 0.98 * pow(1.0 - nv, 5.0);
        const float thick = thickness * (0.3 + 0.7 * nv);
        const float3 through = exp(-float3(2.7, 0.62, 0.42) * thick * 2.6);
        const float3 R = refract(-V, N, 1.0 / 1.33);
        const float3 right = float3(f.view[0].x, f.view[1].x, f.view[2].x), up = float3(f.view[0].y, f.view[1].y, f.view[2].y);
        const float3 moved = (R + V) * (thick * 1.3 + 0.05);
        const float away = max(length(f.cameraPosition - i.world), 0.5);
        const float2 shift = float2(dot(moved, right), -dot(moved, up)) * f.projectionY * f.screenSize.y * 0.5 / away;
        const int2 behindAt = int2(clamp(i.position.xy + shift, 0.0, f.screenSize - 1.0));
        const float3 behind = gTextures[NonUniformResourceIndex(push.backdrop & 0xFFFFu)].Load(int3(behindAt, 0)).rgb;
        const float3 L = normalize(f.sunDirection + float3(0.0, 0.35, 0.0));
        const float3 H = normalize(L + V), H2 = normalize(normalize(float3(-0.3, 0.9, 0.25)) + V);
        const float glint = pow(saturate(dot(N, H)), 420.0) * 12.0 + pow(saturate(dot(N, H2)), 300.0) * 5.0 + pow(saturate(dot(N, H)), 50.0) * 0.35;
        const float3 own = push.brightness * volumeTransmittance(f, i.world);
        const float3 sky = float3(0.62, 0.79, 0.95);
        const float cells = saturate(fbm(i.world * 8.5 + float3(0.0, t * 0.7, 0.0) + seed * 5.0) * 0.5 + 0.5);
        const float top = crest * smoothstep(0.7, 0.97, i.local.y) * (0.6 + 0.4 * cells);
        const float foam = saturate((pow(1.0 - nv, 3.0) * 0.45 + painted) * smoothstep(0.4, 0.8, cells + painted * 0.35) + top);
        float3 col = behind * through * (1.0 - fres) * 0.92;
        col += lerp(float3(0.42, 0.86, 0.9), float3(0.02, 0.32, 0.38), saturate(thick * 2.2)) * 0.2 * own;
        col += (sky * fres * 0.9 + float3(1.0, 1.0, 1.0) * glint) * own;
        col = lerp(col, float3(0.93, 0.98, 1.0) * own, foam * 0.88);
        const float cover = saturate(0.84 + 0.16 * fres + foam);
        const float dn = saturate(fbm(i.local * float3(2.4, 2.4, 2.4) + seed * 13.0) * 0.5 + 0.5);
        const float kept = smoothstep(breakup - 0.03, breakup + 0.07, dn + 0.04) * (1.0 - smoothstep(0.9, 1.0, breakup));
        const float lip = (1.0 - smoothstep(0.0, 0.1, abs(dn - breakup - 0.03))) * step(0.001, breakup) * (1.0 - smoothstep(0.85, 1.0, breakup));
        col = lerp(col, float3(0.95, 0.99, 1.0) * own, saturate(lip));
        const float shown = saturate(cover * kept + lip * 0.7) * alpha * opacity * i.sight;
        if (shown < 0.004) discard;
        return float4(col * shown, shown);
      }
    } else if (mode < 0.5) {
      // Ours: the frosted floor (a hex, local xz = its own coordinates), spreading from the middle out to params1.x; a
      // frost of crystal veins in world space (adjacent hexes join), glints twinkling in it.
      const float2 wp = i.world.xz;
      const float n = noise2(wp * 1.7) * 0.6 + noise2(wp * 4.1) * 0.4;
      const float edge = 1.0 - smoothstep(d.params1.x - 0.35, d.params1.x, length(i.local.xz) + (n - 0.5) * 0.5);
      const float vein = pow(1.0 - abs(noise2(wp * 6.0 + 3.1) * 2.0 - 1.0), 6.0) * 0.7 + pow(1.0 - abs(noise2(wp * 13.0 - 1.7) * 2.0 - 1.0), 8.0) * 0.5;
      const float2 grain = floor(wp * 30.0);
      const float glint = step(0.985, hash2(grain)) * (0.5 + 0.5 * sin(t * 6.0 + hash2(grain + 7.0) * 40.0));
      a = saturate(0.08 + 0.3 * n * n + vein * 0.45 + glint) * edge * opacity;
      c = (lerp(float3(0.45, 0.66, 0.85), float3(0.9, 0.96, 1.0), saturate(vein + n * 0.4)) + glint) * intensity;
    } else if (mode < 1.5) {
      // Ours: a snowflake, a soft white dot.
      const float dd = length((i.uv - 0.5) * 2.0);
      a = (1.0 - smoothstep(0.15, 1.0, dd)) * i.particleB.z * opacity;
      if (a < 0.004) discard;
      c = lerp(float3(0.78, 0.92, 1.0), float3(1.0, 1.0, 1.0), exp(-dd * dd * 8.0)) * intensity;
    } else if (mode < 2.5) {
      // Ours: a band of wind (u along, v across): streaks flowing along it, soft at its ends and edges.
      const float u = i.uv.x, v = i.uv.y, seed = i.particleC.y;
      const float across = 1.0 - pow(abs(v * 2.0 - 1.0), 1.6);
      const float ends = smoothstep(0.0, 0.25, u) * (1.0 - smoothstep(0.6, 1.0, u));
      const float streak = noise2(float2(u * 3.0 - t * 1.4 + seed * 17.0, v * 9.0 + seed * 5.0)) * 0.65 + noise2(float2(u * 9.0 - t * 2.3, v * 23.0 + seed * 11.0)) * 0.35;
      a = across * ends * smoothstep(0.35, 0.85, streak) * i.particleC.x * opacity;
      if (a < 0.004) discard;
      c = lerp(float3(0.55, 0.78, 0.95), float3(0.9, 0.97, 1.0), streak) * intensity;
    } else if (mode < 3.5) {
      // Ours: an ice crystal, flat faces: clear in the middle, bright at its rim, a glint where a face catches the sky.
      const float3 toEye = normalize(f.cameraPosition - i.world);
      const float3 n = normalize(i.normal);
      const float facing = abs(dot(n, toEye));
      const float rim = pow(1.0 - facing, 2.0);
      const float glint = pow(saturate(dot(reflect(-toEye, n), normalize(float3(0.3, 0.9, 0.3)))), 24.0);
      a = saturate(0.12 + 0.5 * rim + glint * 0.8) * i.particleC.x * opacity;
      c = (lerp(float3(0.32, 0.58, 0.86), float3(0.85, 0.95, 1.0), rim) + glint) * intensity;
    } else if (mode < 4.5) {
      // Blizzard2D's floor: the wind sheet's cell (1, 2) laid over the field (Ember tiled it over the screen, here over the
      // ground), mixed toward ice blue, 0.32 strong.
      const float2 tile = frac(i.world.xz * float2(0.26, 0.3));
      const float4 ice = iceSheet(d, (float2(1.0, 2.0) + tile) / 4.0);
      a = ice.a * 0.32 * opacity;
      c = lerp(ice.rgb, float3(0.72, 0.9, 0.96), 0.45) * intensity;
    } else if (mode < 5.5) {
      // Blizzard2D's FS, line for line (vUv = uv with v down, p = vUv x 2 - 1); b = rotation, frame, alpha, kind.
      const float2 e = float2(i.uv.x, 1.0 - i.uv.y);
      const float2 p = e * 2.0 - 1.0;
      const float kind = i.particleB.w, frame = floor(i.particleB.y);
      const float2 cell = float2(fmod(frame, 4.0), floor(frame / 4.0));
      float4 tex;
      if (kind < 0.5) {
        float2 uv = e;
        uv.x += sin(uv.y * 9.0 + t * 1.3 + frame) * 0.045;
        uv.y += sin(uv.x * 7.0 - t * 0.8) * 0.055;
        tex = iceSheet(d, (cell + clamp(uv, 0.005, 0.995)) / 4.0);
        const float ribbon = pow(max(0.0, 1.0 - p.x * p.x), 0.5) * pow(max(0.0, 1.0 - abs(p.y)), 0.7);
        tex.a *= ribbon;
        tex.rgb = lerp(tex.rgb, float3(0.13, 0.58, 0.83), 0.25);
      } else if (kind < 1.5) {
        const float2 uv = float2(0.49 + e.x * 0.12, 0.035 + e.y * 0.66);
        tex = iceSheet(d, (cell + uv) / 4.0);
        tex.a *= 1.0 - smoothstep(0.82, 0.99, e.y + sin(e.x * 13.0) * 0.025);
      } else if (kind < 2.5) {
        tex = float4(0.76, 0.94, 1.0, 1.0 - smoothstep(0.1, 0.85, length(p)));
      } else {
        tex = iceSheet(d, (cell + clamp(e, 0.002, 0.998)) / 4.0);
      }
      a = tex.a * i.particleB.z * opacity;
      if (a < 0.006) discard;
      c = tex.rgb * intensity;
    } else if (mode < 6.5) {
      // Ours: a puff of ice dust, a ragged soft disc.
      const float2 q = (i.uv - 0.5) * 2.0;
      const float n = noise2(i.uv * 4.0 + i.particleC.w) * 0.6 + noise2(i.uv * 8.0 - i.particleC.w) * 0.4;
      a = saturate(1.0 - smoothstep(0.2, 1.0, length(q) + (n - 0.5) * 0.5)) * i.particleB.z * opacity;
      if (a < 0.004) discard;
      c = lerp(float3(0.7, 0.86, 0.97), float3(0.95, 0.99, 1.0), n) * intensity;
    } else {
      // Ours: a frost ring on the ground (a disc, u around, v out), glittering.
      const float r = i.uv.y;
      const float ring = exp(-pow((r - 0.85) / 0.09, 2.0)) + pow(saturate(1.0 - r), 3.0) * 0.15;
      const float sparkle = 0.6 + 0.4 * noise2(float2(i.uv.x * 40.0 + i.particleC.y * 9.0, r * 7.0 - t * 2.0));
      a = ring * sparkle * i.particleC.x * opacity;
      if (a < 0.004) discard;
      c = float3(0.82, 0.95, 1.0) * intensity;
    }
  } else if (d.material == kMaterialStandard) {
    // MeshStandardMaterial: lit by the scene like any surface, plus its emissive (display-relative, as Ember's glow);
    // color.a = its opacity (a transparent material: NormalBlending).
    const MeshFrame f = loadFrame(push.frame);
    float3 n = normalize(i.normal);
    if (dot(n, f.cameraPosition - i.world) < 0.0) n = -n;
    const float3 albedo = d.color.rgb * (i.particleC.w > 0.5 ? i.particleC.rgb : 1.0);  // instanceColor x colour
    Surface s = defaultSurface(i.world, n, albedo);
    s.roughness = d.params0.x;
    s.metallic = d.params0.y;
    s.receivesCardShadow = 0.0;
    s.sightAt = d.sightAt;
    const Sight sight = tacticalSight(f, d.sightAt);
    c = shadeInSight(f, s, sight) + d.params1.rgb * d.params1.a * push.brightness;
    const float opacity = saturate(d.color.a);
    return float4(applyVolume(f, c, i.world) * i.sight * opacity, opacity);
  } else if (d.material == kMaterialTextured) {
    // Ours: a cooked mesh's own material (MeshScene::addEffect, the Nuvem de Adagas' dagger), read as resolve.hlsl reads it, lit
    // like Standard. The instance colour scales the colour and the glow (a dagger materializing or dissolving).
    const MeshFrame f = loadFrame(push.frame);
    SamplerState smp = gSamplers[f.materialSampler];
    const uint normalMap = asuint(d.params1.x), ormMap = asuint(d.params1.y), emissiveMap = asuint(d.params1.z);
    const float3 tint = i.particleC.w > 0.5 ? i.particleC.rgb : 1.0;
    float3 n = normalize(i.normal);
    if (dot(n, f.cameraPosition - i.world) < 0.0) n = -n;
    const float3 albedo = gTextures[NonUniformResourceIndex(d.texture)].Sample(smp, i.uv).rgb * d.color.rgb * tint;
    Surface s = defaultSurface(i.world, n, albedo);
    if (ormMap != kNoTexture) {
      const float3 orm = gTextures[NonUniformResourceIndex(ormMap)].Sample(smp, i.uv).rgb;
      s.occlusion = orm.r;
      s.roughness = orm.g;
      s.metallic = orm.b;
    }
    if (normalMap != kNoTexture) {
      // An effect's vertices carry no tangent: the frame comes from the screen derivatives of the position and the uv. glTF's
      // uv runs down the image while its normal maps' +Y points up it: the bitangent is the one along -v.
      const float3 dp1 = ddx(i.world), dp2 = ddy(i.world);
      const float2 duv1 = ddx(i.uv), duv2 = ddy(i.uv);
      const float3 dp2perp = cross(dp2, n), dp1perp = cross(n, dp1);
      const float3 t = dp2perp * duv1.x + dp1perp * duv2.x;
      const float3 b = dp2perp * duv1.y + dp1perp * duv2.y;
      const float scale = rsqrt(max(max(dot(t, t), dot(b, b)), 1e-20));
      const float2 xy = gTextures[NonUniformResourceIndex(normalMap)].Sample(smp, i.uv).rg * 2.0 - 1.0;
      const float z = sqrt(saturate(1.0 - dot(xy, xy)));
      s.normal = normalize(t * (scale * xy.x) - b * (scale * xy.y) + n * z);
    }
    s.receivesCardShadow = 0.0;
    s.sightAt = d.sightAt;
    const Sight sight = tacticalSight(f, d.sightAt);
    c = shadeInSight(f, s, sight);
    if (emissiveMap != kNoTexture)
      c += gTextures[NonUniformResourceIndex(emissiveMap)].Sample(smp, i.uv).rgb * tint * d.params1.w * push.brightness;
    const float opacity = saturate(d.color.a);
    return float4(applyVolume(f, c, i.world) * i.sight * opacity, opacity);
  } else if (d.material == kMaterialArcane) {
    // Arcane energy (render/vfx/ArcaneFx; the user's brief of 2026-11-13): params0 = time, mode, intensity, opacity; params1.x seed.
    const MeshFrame f = loadFrame(push.frame);
    const float t = d.params0.x, mode = d.params0.y;
    if (mode < 0.5) {
      // 0, the energy (a billboard; b.y its seed, b.z alpha, b.w intensity): a noise warped by a second one that swirls round the
      // middle, read through the ramp: dark violet at its edge, pink to white at its heart, turbulent inside. The world behind
      // it is bent toward its middle (the scene's colour read aside).
      const float2 p = (i.uv - 0.5) * 2.0;
      const float r = length(p), seed = i.particleB.y;
      const float swirl = (1.0 - saturate(r)) * 2.6 + t * 1.7;
      const float2 q = float2(p.x * cos(swirl) - p.y * sin(swirl), p.x * sin(swirl) + p.y * cos(swirl));
      const float2 warp = float2(noise2(q * 2.1 + seed + t * 0.6), noise2(q * 2.1 - seed - t * 0.5 + 7.3)) - 0.5;
      const float n = noise2((q + warp * 0.9) * 2.6 + seed * 3.0) * 0.6 + noise2((q - warp * 0.6) * 5.5 - t * 0.9) * 0.4;
      float v = saturate((1.0 - r) * 1.35 * (0.45 + 0.85 * n));
      v = pow(v, 1.25);
      const float body = smoothstep(0.03, 0.3, v) * i.particleB.z * d.params0.w;
      const float lens = (1.0 - smoothstep(0.45, 1.0, r)) * 0.85 * i.particleB.z * d.params0.w;
      const float2 bent = i.position.xy - normalize(p + 1e-4) * (1.0 - saturate(r)) * 38.0 * (0.6 + 0.8 * n);
      const float3 behind = gTextures[NonUniformResourceIndex(push.backdrop & 0xFFFFu)].Load(int3(clamp(bent, 0.0, f.screenSize - 1.0), 0)).rgb;
      const float3 glow = arcaneRamp(v) * (1.0 + 2.6 * pow(v, 4.0)) * i.particleB.w * d.params0.z * push.brightness;
      const float cover = saturate(max(body, lens));
      if (cover < 0.004) discard;
      return float4((glow * body + behind * lens * (1.0 - body)) * i.sight, cover * i.sight);
    } else if (mode < 1.5) {
      // 1, a thread of energy (a card: u across, v along): a thin crackling line that jumps in steps, never smoothly, and blinks.
      const float ts = floor(t * 14.0), seed = d.params1.x;
      const float x = i.uv.x * 2.0 - 1.0 + (noise2(float2(i.uv.y * 7.0 + seed, ts * 3.7)) - 0.5) * 1.3 * sin(i.uv.y * 3.14159);
      const float core = 1.0 - smoothstep(0.0, 0.1, abs(x)), halo = pow(saturate(1.0 - abs(x)), 4.0) * 0.5;
      const float blink = step(0.3, hash2(float2(ts, seed)));
      a = saturate(core + halo) * smoothstep(0.0, 0.08, i.uv.y) * (1.0 - smoothstep(0.85, 1.0, i.uv.y)) * blink * d.params0.w;
      if (a < 0.004) discard;
      c = arcaneRamp(0.55 + 0.45 * core) * (1.0 + 2.0 * core) * d.params0.z;
    } else {
      // 2, a wisp (a billboard; b.y seed, b.z alpha): a small soft knot of the same light.
      const float dd = length((i.uv - 0.5) * 2.0);
      const float v = exp(-dd * dd * 5.0);
      a = v * (1.0 - smoothstep(0.8, 1.0, dd)) * i.particleB.z * d.params0.w;
      if (a < 0.004) discard;
      c = arcaneRamp(0.35 + 0.65 * v) * (1.0 + 1.5 * v * v) * d.params0.z;
    }
  } else if (d.material == kMaterialArcaneSurface) {
    // Arcane energy on a real mesh's surface, from the kit of grey textures (content/fx/arcane-kit/arcane-kit.png, made by
    // tools/scripts/fx/arcane_textures.py: R the twisted smoke, G the cells' cracks, B the band of runes, A the trail). The greys
    // are read through arcaneRamp, the gradient map: black is nothing, dark is deep purple, white the pink-white core.
    // params0 = time, mode, intensity, opacity; params1 = the uv's repeats (x, y), the scroll (repeats a second), seed;
    // color = how far the smoke pushes the reads, the rim's light, how much is eaten away (0 whole .. 1 gone), 1 = a trail
    // fading at both ends of u.
    if (d.texture == 0xFFFFFFFFu) discard;
    const MeshFrame f = loadFrame(push.frame);
    Texture2D kit = gTextures[NonUniformResourceIndex(d.texture)];
    SamplerState smp = gSamplers[f.materialSampler];
    const float t = d.params0.x, mode = d.params0.y, scroll = d.params1.z, seed = d.params1.w;
    const float2 uv = i.uv * d.params1.xy + seed * float2(0.37, 0.61);
    // the instability: the smoke read twice, drifting slowly, pushes every other read
    const float2 warp = (float2(kit.Sample(smp, uv * 0.6 + float2(t * 0.05, -t * 0.07)).r, kit.Sample(smp, uv * 0.6 + float2(0.43 - t * 0.06, 0.71 + t * 0.04)).r) - 0.3) * d.color.x;
    float v = 0.0, cover = 0.0;
    if (mode < 0.5) {
      // 0, a body of energy: the smoke rising over it at two sizes, the cells' cracks lit where the smoke is, a bright rim
      // where the surface turns away from the eye
      const float3 n = normalize(i.normal);
      const float rim = pow(1.0 - abs(dot(n, normalize(f.cameraPosition - i.world))), 2.5);
      const float2 q = uv + warp;
      const float smoke = kit.Sample(smp, q + float2(0.0, t * scroll)).r;
      const float fine = kit.Sample(smp, q * 1.7 + float2(0.21, t * scroll * 1.6)).r;
      const float crack = kit.Sample(smp, q * 0.8 + float2(0.0, t * scroll * 0.4)).g;
      v = saturate(0.1 + smoke * 0.7 + fine * 0.3 + crack * 0.6 * (0.3 + 0.7 * smoke) + rim * d.color.y);
      cover = smoothstep(0.05, 0.4, v);
    } else if (mode < 1.5) {
      // 1, a band of runes (u round it, v across it): the runes turn with the scroll and flicker with the smoke under them
      const float rune = kit.Sample(smp, float2(uv.x + t * scroll, i.uv.y)).b;
      const float under = kit.Sample(smp, float2(uv.x * 0.5 - t * scroll * 0.6, i.uv.y * 0.5 + seed)).r;
      v = saturate(rune * (0.8 + 0.6 * under));
      cover = smoothstep(0.06, 0.4, rune);
      v = 0.42 + 0.58 * v;
    } else {
      // 2, a trail (u along it, v across it): streaks running down it, bent by the smoke
      const float streak = kit.Sample(smp, float2(uv.x - t * scroll + warp.x, i.uv.y + warp.y * 0.35)).a;
      v = saturate(streak * 1.15);
      cover = smoothstep(0.04, 0.35, v);
      if (d.color.w > 0.5) cover *= sin(saturate(i.uv.x) * 3.14159);
    }
    // eaten away: a noise decides where it goes first, and the edge of what is left burns bright
    const float gone = d.color.z * 1.25;
    if (gone > 0.001) {
      const float keep = noise2(i.uv * d.params1.xy * 5.0 + seed * 7.0) * 0.7 + kit.Sample(smp, uv * 0.7 + 0.19).r * 0.5;
      cover *= smoothstep(gone - 0.12, gone, keep);
      v = saturate(v + (1.0 - smoothstep(gone, gone + 0.1, keep)) * 0.6);
    }
    a = cover * d.params0.w;
    if (a < 0.004) discard;
    c = kitRamp(v, d.pad.x) * (1.0 + 2.2 * pow(v, 4.0)) * d.params0.z;
  } else if (d.material == kMaterialGasVolume) {
    // Poison gas, a real volume (the study of 2026-11-13: lit smoke, heavy, slow, a sickly body and a faint glow inside). The eye's
    // ray is walked through the gas up to whatever the scene has there (its depth), so the ground, the walls and the bodies cut it
    // softly and nothing shows a card's edge; at every step the gas is lit by the scene's light through the gas between it and the
    // light (its own shadow inside it, a bright rim when lit from behind) and glows a little where it is thickest.
    // params0 = time, thickness, depth (a pool's), radius; params1 = origin, seed; color = body, fade, glow, -;
    // model[0] = the cone's / the stream's way, model[1] = the gas's colour, model[2] = its glow's.
    const MeshFrame f = loadFrame(push.frame);
    const float t = d.params0.x, thick = d.params0.y, H = d.params0.z, R = d.params0.w, seed = d.params1.w;
    const float body = d.color.x, fade = d.color.y, glow = d.color.z;
    const float3 along = d.model[0].xyz, tint = d.model[1].xyz, shine = d.model[2].xyz;
    const float toQuad = max(length(i.world - f.cameraPosition), 1e-3);
    const float3 rd = (i.world - f.cameraPosition) / toQuad, oc = f.cameraPosition - d.params1.xyz;
    const float4 bound = gasBound(d);
    const float3 sc = f.cameraPosition - bound.xyz;
    const float B = dot(sc, rd), disc = B * B - (dot(sc, sc) - bound.w * bound.w);
    if (disc <= 0.0) discard;
    float t0 = max(-B - sqrt(disc), 0.0), t1 = -B + sqrt(disc);
    // the scene behind this pixel: the ray stops there (linear distances from the reversed-Z depths)
    const float sceneDepth = gTextures[NonUniformResourceIndex(push.backdrop >> 16u)].Load(int3(i.position.xy, 0)).r;
    const float along0 = (f.zNear / max(i.position.z, 1e-7)) / toQuad;  // the ray's share of the view's depth
    t1 = min(t1, (f.zNear / max(sceneDepth, 1e-7)) / max(along0, 1e-3));
    if (t1 <= t0) discard;
    static const int kSteps = 18;
    const float dt = (t1 - t0) / kSteps;
    float at = t0 + dt * frac(52.9829189 * frac(dot(i.position.xy, float2(0.06711056, 0.00583715))));
    const float3 L = normalize(f.sunDirection + float3(0.0, 0.45, 0.0));
    const float3 lit = clamp(f.skyColor * f.ambientIntensity * 0.65 + f.sunColor * f.sunIntensity * 0.18, 0.0, 1.0) + lerp(float3(1.0, 1.0, 1.0), shine, 0.08) * 0.34;
    const float rimLight = 0.8 + 0.7 * pow(saturate(dot(rd, L)), 3.0);
    float3 light = 0.0;
    float through = 1.0;
    for (int k = 0; k < kSteps; ++k, at += dt) {
      const float3 q = oc + rd * at;
      const float dens = gasDensity(q, body, R, H, along, t, seed, fade, true);
      if (dens <= 0.002) continue;
      // its own shadow: the gas between this point and the light
      const float toLight = gasDensity(q + L * (R * 0.16), body, R, H, along, t, seed, fade, false) + gasDensity(q + L * (R * 0.42), body, R, H, along, t, seed, fade, false);
      const float shade = exp(-toLight * thick * R * 0.8);
      const float3 col = tint * lit * (0.1 + 1.5 * shade * rimLight) + shine * glow * 0.05 * dens * (1.0 - shade);  // the faint glow, only deep inside where its own shadow is
      const float cover = 1.0 - exp(-dens * thick * 0.6 * dt);
      light += through * cover * col;
      through *= 1.0 - cover;
      if (through < 0.02) break;
    }
    const float seen = i.sight * volumeTransmittance(f, i.world);
    return float4(light * min(push.brightness, 1.6) * seen, (1.0 - through) * i.sight);
  } else if (d.material == kMaterialFireVolume) {
    // A real fire in 3D: the eye's ray is walked through the fire's volume, adding up the light of what burns along it, so it is
    // a body of fire from every side. params0 = time, strength, height (the flame's), radius; params1 = origin (world), seed;
    // color = turbulence, pull to the eye, body (0 flame, 1 ball, 2 burst), age (the burst's); model[0].xyz = the ball's tail.
    const MeshFrame f = loadFrame(push.frame);
    const float t = d.params0.x, H = d.params0.z, R = d.params0.w, seed = d.params1.w, body = d.color.z;
    const float3 tail = d.model[0].xyz;
    const float3 rd = normalize(i.world - f.cameraPosition), oc = f.cameraPosition - d.params1.xyz;
    float t0 = 0.0, t1 = 1e9;
    if (body < 0.5) {
      // the flame's bound: an upright cylinder from the foot to a little over the tip
      const float A = dot(rd.xz, rd.xz), B = dot(oc.xz, rd.xz), C = dot(oc.xz, oc.xz) - R * R * kFireBound * kFireBound;
      if (A > 1e-6) {
        const float disc = B * B - A * C;
        if (disc <= 0.0) discard;
        const float s = sqrt(max(disc, 0.0));
        t0 = (-B - s) / A, t1 = (-B + s) / A;
      } else if (C > 0.0) discard;
      if (abs(rd.y) > 1e-6) {
        const float ya = -oc.y / rd.y, yb = (H * 1.15 - oc.y) / rd.y;
        t0 = max(t0, min(ya, yb)), t1 = min(t1, max(ya, yb));
      } else if (oc.y < 0.0 || oc.y > H * 1.15) discard;
    } else {
      const float4 bound = fireBound(d);
      const float3 sc = f.cameraPosition - bound.xyz;
      const float B = dot(sc, rd), disc = B * B - (dot(sc, sc) - bound.w * bound.w);
      if (disc <= 0.0) discard;
      const float s = sqrt(max(disc, 0.0));
      t0 = -B - s, t1 = -B + s;
    }
    t0 = max(t0, 0.0);
    if (t1 <= t0) discard;
    static const int kSteps = 16;
    const float dt = (t1 - t0) / kSteps;
    // each pixel starts its walk a little differently: the steps never show as bands
    float at = t0 + dt * frac(52.9829189 * frac(dot(i.position.xy, float2(0.06711056, 0.00583715))));
    static const float3 red = float3(0.55, 0.06, 0.01), orange = float3(1.0, 0.42, 0.05), yellow = float3(1.0, 0.82, 0.35), white = float3(1.0, 0.97, 0.88);
    const float thick = 2.2 / (body > 1.5 ? R * 0.35 : R);
    float3 light = 0.0;
    float through = 1.0;  // how much of what is behind still shows
    for (int k = 0; k < kSteps; ++k, at += dt) {
      const float3 q = oc + rd * at;
      float heat;
      float dens;
      if (body < 0.5) dens = fireDensity(q, H, R, t, seed, d.color.x, heat);
      else if (body < 1.5) dens = fireBallDensity(q, R, tail, t, seed, heat);
      else dens = fireBurstDensity(q, R, d.color.w, t, seed, heat);
      if (dens <= 0.0) continue;
      float3 col = lerp(red, orange, smoothstep(0.0, 0.4, heat));
      col = lerp(col, yellow, smoothstep(0.4, 0.72, heat));
      col = lerp(col, white, smoothstep(0.78, 1.0, heat));
      // a flame's foot burns blue where it is thin
      if (body < 0.5) col = lerp(col, float3(0.1, 0.28, 0.95), smoothstep(0.2, 0.0, q.y / H) * (1.0 - heat) * 0.8);
      const float cover = 1.0 - exp(-dens * thick * dt);
      light += through * cover * col * (0.6 + 1.4 * heat);
      through *= 1.0 - cover;
    }
    const float seen = i.sight * volumeTransmittance(f, i.world);
    return float4(light * d.params0.y * push.brightness * seen, (1.0 - through) * 0.55 * i.sight);
  } else if (d.material == kMaterialDarkness) {
    // Darkness (the user's brief of 2026-11-27), on real meshes only. It is never added to the scene: it covers it (black over
    // what is behind, whatever the draw's blend says), so it reads on dark ground by its thin glowing rim, the core staying black.
    // params0 = time, mode, the rim's light, opacity; params1 = the noise's repeats (x along / over the body, y round a tube), how
    // fast it creeps (inward, toward a tendril's root), seed; color = the rim's colour (deep violet or sick red), a = eaten away
    // (0 whole .. 1 gone).
    //   0 a body (a closed mesh): black, eaten through by a noise that creeps over it, lit only at its rim and at the eaten edges
    //   1 a tendril (a tube: u from its root to its tip, v round it): black smoke, thinner and more eaten toward the tip; `eaten`
    //     draws it back (it reaches out and retracts)
    //   2 fragments (instanced facetted meshes; c = alpha, seed, 1 = always there): black shards with a thin rim, drifting in and out of existence
    //   3 light theft (a shell round the effect): no light of its own; the scene behind it darker, greyer and pulled inward
    const MeshFrame f = loadFrame(push.frame);
    const float t = d.params0.x, mode = d.params0.y, creep = d.params1.z, seed = d.params1.w;
    const float3 n = normalize(i.normal);
    const float facing = abs(dot(n, normalize(f.cameraPosition - i.world)));
    if (mode > 2.5) {
      const float hold = pow(facing, 1.6) * saturate(d.params0.w) * i.sight;  // nothing at the shell's outline: it has no edge
      if (hold < 0.004) discard;
      const float3 right = float3(f.view[0].x, f.view[1].x, f.view[2].x), up = float3(f.view[0].y, f.view[1].y, f.view[2].y);
      const float2 outward = float2(dot(n, right), -dot(n, up));  // on screen, away from the shell's middle
      const float wobble = 0.7 + 0.6 * noise3(i.local * d.params1.x * 2.0 + float3(0.0, t * creep, seed));
      const float2 bent = i.position.xy + outward * 34.0 * hold * wobble;  // what is farther out shows here: space drawn in
      float3 behind = gTextures[NonUniformResourceIndex(push.backdrop & 0xFFFFu)].Load(int3(clamp(bent, 0.0, f.screenSize - 1.0), 0)).rgb;
      behind = lerp(behind, dot(behind, float3(0.299, 0.587, 0.114)), 0.8 * hold) * (1.0 - 0.82 * hold);
      return float4(behind * hold, hold);
    }
    float cover = 1.0, edge = 0.0, rim = 0.0;
    if (mode < 0.5) {
      const float3 q = i.local * d.params1.x + seed * float3(0.37, 0.61, 0.83);
      const float keep = noise3(q * 2.3 - n * (t * creep)) * 0.6 + noise3(q * 5.1 + float3(0.0, -t * creep * 1.7, 3.1)) * 0.4;
      const float gone = d.color.a * 1.25;
      if (gone > 0.001) {
        cover = smoothstep(gone - 0.12, gone, keep);
        edge = cover * (1.0 - smoothstep(gone, gone + 0.14, keep));
      }
      rim = pow(1.0 - facing, 3.0) * (0.8 + 0.2 * sin(t * 2.3 + seed * 6.0));
    } else if (mode < 1.5) {
      const float along = saturate(i.uv.x), turn = i.uv.y * 6.2831853;
      // round the tube without a seam; the smoke runs back toward the root
      const float3 q = float3(cos(turn) * d.params1.y, sin(turn) * d.params1.y, along * d.params1.x + t * creep) + seed * float3(0.37, 0.61, 0.83);
      const float keep = noise3(q * 1.6) * 0.6 + noise3(q * 3.7 + 5.3) * 0.4;
      const float gone = saturate(0.14 + d.color.a * 1.25 + along * along * 0.5);
      cover = smoothstep(gone - 0.12, gone, keep) * smoothstep(0.0, 0.06, along);
      edge = cover * (1.0 - smoothstep(gone, gone + 0.14, keep));
      rim = pow(1.0 - facing, 2.5);
    } else {
      const float sd = i.particleC.y + seed;
      // in and out of existence (c.z = 1: simply there, a drop or a splinter thrown out)
      const float here = max(smoothstep(0.38, 0.52, noise2(float2(t * 1.3 + sd * 17.0, sd * 5.0))), saturate(i.particleC.z));
      cover = here * saturate(i.particleC.x);
      rim = pow(1.0 - facing, 2.0);
    }
    a = cover * saturate(d.params0.w) * i.sight;
    if (a < 0.004) discard;
    c = d.color.rgb * (rim + edge * 1.4) * d.params0.z * push.brightness * volumeTransmittance(f, i.world);
    return float4(c * a, a);
  } else if (d.material == kMaterialEmber) {
    // Ember (the user's spec of 2026-11-27; vfx/EmberFx), on real meshes only: sparks, glowing threads and soot, no flames. What is hot
    // is light added over the scene (above 1: the bloom picks it up); what has cooled is soot, which covers (it can never be added).
    // params0 = time, mode, the glow, opacity; params1.z = seed.
    //   0 sparks (instanced ellipsoids stretched along their motion; c = heat, alpha, seed): a pale core, a red glow round it, a thin
    //     dark rim, so they read on a light floor as on a black one
    //   1 a thread (a tube: u from its head to its tail, v round it): params1 = how much of its length still glows, the noise's repeats,
    //     seed, its heat; color.a = eaten away (0 fresh .. 1 gone). The hot red head cools into black soot behind it, and the soot is
    //     eaten into wisps through a noise
    //   2 the swing's arc (a lens along the blade's path: u from where the swing began to its end, v round it): params1 = its life
    //     (0..1), the repeats, seed, how far the blade has swept. Brightest at its leading edge, streaked along the swing; it breaks
    //     apart into threads from its tail, what is left cooling to soot at its torn edges
    const MeshFrame f = loadFrame(push.frame);
    const float t = d.params0.x, mode = d.params0.y, seed = d.params1.z;
    const float facing = abs(dot(normalize(i.normal), normalize(f.cameraPosition - i.world)));
    const float own = d.params0.z * push.brightness * volumeTransmittance(f, i.world);
    const float shown = saturate(d.params0.w) * i.sight;
    if (mode < 0.5) {
      const float heat = saturate(i.particleC.x), fade = saturate(i.particleC.y) * shown;
      if (fade < 0.004) discard;
      const float core = smoothstep(0.3, 0.95, facing), rim = 1.0 - smoothstep(0.0, 0.32, facing);
      const float flick = 0.85 + 0.15 * sin(t * 23.0 + i.particleC.z * 40.0);
      const float3 light = emberRamp(heat * (0.45 + 0.55 * core)) * (0.35 + 0.95 * core) * (1.0 - 0.85 * rim) * smoothstep(0.0, 0.2, heat) * flick * own;
      a = fade * lerp(0.2, 0.8, rim);
      return float4(light * fade + kEmberSoot * a, a);
    }
    if (mode < 1.5) {
      const float along = saturate(i.uv.x), turn = i.uv.y * 6.2831853;
      const float3 q = float3(cos(turn) * 0.6, sin(turn) * 0.6, along * d.params1.y) + seed * float3(0.37, 0.61, 0.83);
      const float keep = noise3(q * 1.7 + float3(0.0, 0.0, t * 0.15)) * 0.6 + noise3(q * 4.1 + 5.3) * 0.4;
      const float gone = saturate(d.color.a * 1.25 + along * along * 0.45 - 0.08);
      const float cover = smoothstep(gone - 0.1, gone + 0.02, keep) * smoothstep(1.0, 0.82, along);
      const float heat = saturate(d.params1.w) * saturate(1.0 - along / max(d.params1.x, 0.02));
      a = cover * lerp(0.5, 0.9, saturate(heat * 2.0)) * shown;  // the soot: half seen through
      if (a < 0.004) discard;
      const float3 light = emberRamp(heat * (0.5 + 0.5 * facing)) * (0.4 + 0.8 * facing) * smoothstep(0.0, 0.22, heat) * cover * shown * own;
      return float4(light + kEmberSoot * a, a);
    }
    const float life = saturate(d.params1.x), swept = d.params1.w, along = i.uv.x, turn = i.uv.y * 6.2831853;
    if (along > swept) discard;  // the blade has not been there yet
    const float lead = saturate(1.0 - (swept - along) * 1.7);  // 1 at the blade, falling behind it
    const float3 q = float3(cos(turn) * 2.2, sin(turn) * 2.2, along * d.params1.y) + seed * float3(0.37, 0.61, 0.83);
    const float streak = noise3(float3(q.xy * 3.0, q.z * 0.35));  // lines along the swing
    const float keep = streak * 0.6 + noise3(float3(q.xy * 7.0, q.z * 1.3 - t * 0.6)) * 0.4;
    const float gone = saturate(life * 1.4 - lead * 0.3 * (1.0 - life));
    const float cover = smoothstep(gone - 0.08, gone + 0.04, keep) * smoothstep(0.0, 0.06, along);
    const float torn = (1.0 - smoothstep(gone, gone + 0.16, keep)) * smoothstep(0.15, 0.6, life);  // its edges where it is breaking
    const float heat = saturate((0.35 + 0.65 * lead) * (1.0 - 0.8 * life) * (0.55 + 0.45 * facing) * (0.7 + 0.5 * streak)) * (1.0 - 0.9 * torn);
    a = cover * lerp(0.55, 0.9, heat) * shown;
    if (a < 0.004) discard;
    const float3 light = emberRamp(heat) * (0.4 + 1.6 * heat * heat) * smoothstep(0.02, 0.2, heat) * cover * shown * own;
    return float4(light + kEmberSoot * a, a);
  } else if (d.material == 20u) {
    // Analytic optical footprints: clean subpixel edges, no textures or noisy screen overlay.
    const float2 q = i.uv * 2.0 - 1.0;
    const float mode = d.params0.y;
    float mask;
    if (mode > 3.5) {
      // An asymmetric, chipped carbon flake: crisp silhouette with pixel-width antialiasing.
      // No white circular footprint, glow, smoke veil or grain texture.
      const float edge = max(max(q.x * .8 + q.y * .5 - .55, -q.x * .9 + q.y * .25 - .48),
                             max(-q.y - .62, q.x * .15 + q.y - .68));
      const float aa = max(fwidth(edge), .015);
      mask = 1.0 - smoothstep(-aa, aa, edge);
    } else if (mode < 0.5) {
      const float w = max(fwidth(q.x), 0.03);
      mask = (1.0 - smoothstep(0.22, 0.22 + w, abs(q.x))) * pow(saturate(1.0 - q.y * q.y), 1.5);
    } else if (mode < 1.5) {
      const float r = length(q);
      mask = exp(-r * r * 3.5) * (1.0 - smoothstep(0.65, 1.0, r));
    } else {
      const float r = length(q);
      const float w = max(fwidth(r), 0.035);
      mask = (1.0 - smoothstep(0.055, 0.055 + w, abs(r - 0.72))) * (1.0 - smoothstep(0.85, 1.0, r));
    }
    c = d.color.rgb;
    if (mode < 2.5 || mode > 3.5) {
      const MeshFrame f = loadFrame(push.frame);
      c *= clamp(f.skyColor * f.ambientIntensity * 0.65 + f.sunColor * f.sunIntensity * 0.18, 0.025, 1.2);
    }
    a = d.color.a * mask;
  } else {
    // MeshBasicMaterial / LineBasicMaterial
    c = d.color.rgb;
    a = d.color.a;
  }
  // Atmosfera volumétrica v1: the effect's light crosses the fog (1 when the volume does not ask for it).
  c *= push.brightness * i.sight * volumeTransmittance(loadFrame(push.frame), i.world);
  a = max(a, 0.0);
  if (d.flags & 1u) return float4(c * a, 0.0);  // AdditiveBlending: src x srcAlpha + dst
  return float4(c * a, a);
}
