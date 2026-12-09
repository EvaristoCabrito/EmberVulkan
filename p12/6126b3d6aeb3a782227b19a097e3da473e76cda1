// Céu do Submundo, look 001 (looks/undersky/001; the user, 2026-12-09). The Underworld's own sky for its battle maps, the
// equal of the surface's (sun, moon, stars, clouds, weather) with nothing of it: "A luz deste mundo vem de cogumelos, plantas,
// insetos e criaturas. Não existe astro inventado." Everything here is drawn by code so it can move; the map's painted horizon
// stays as it is below the vault. Values: content/undersky/undersky-001.json (engine/render/UnderSky.h folds them, the cycle's
// phase, the weather and the quality into UnderSkyFrame.p). The surface sky's files are not touched: this is its own pass.
//
//   CSSky  right after the resolve, over the background's pixels only (the board, the cards and the effects are drawn over it):
//          the vault (rock, crystal veins, ranks of stalactites in the air's depth), the ceiling worms (the "stars") and their
//          threads, the Pendentes (the "moon"), the thread vines, the columns, the spore veils (the "clouds"), the air rays, the
//          spark bats, the micelial aurora, the fire city's glow, and the far ground's lights (every kind of mushroom, plant,
//          insect and creature that lives on the cavern's floor, as points of light).
//   CSAir  over the finished scene, depth-tested: the insects and the weather in the air (fireflies, dust moths, spores, embers,
//          drips, the Revoada), the spore storm's and the mist tide's haze.
#include "lighting.hlsli"

static const uint kUsParams = 80;
static const uint kUsGround = 40;      // first of the far ground's kinds (2 x float4 each)
static const uint kUsGroundKinds = 20;

struct UnderSkyFrame {
  float4x4 inverseViewProjection;
  float4 p[kUsParams];
  uint visibility;  // storage r32ui: ~0 = nothing drawn there (the background)
  uint color;       // storage rgba16f: the scene's colour
  uint depth;       // sampled scene depth (reversed Z)
  uint quality;     // 0 low, 1 medium, 2 high
};

struct Push {
  uint64_t frame;  // MeshFrame
  uint64_t under;  // UnderSkyFrame
};
[[vk::push_constant]] Push push;

UnderSkyFrame loadUnder() { return vk::RawBufferLoad<UnderSkyFrame>(push.under); }

static const float kUsPi = 3.14159265;

float usHash1(float2 v) {
  float3 q = frac(float3(v.xyx) * float3(0.1031, 0.1030, 0.0973));
  q += dot(q, q.yzx + 33.33);
  return frac((q.x + q.y) * q.z);
}
float3 usHash3(float2 v) {
  float3 q = frac(float3(v.xyx) * float3(0.1031, 0.1030, 0.0973));
  q += dot(q, q.yxz + 33.33);
  return frac((q.xxy + q.yzz) * q.zyx);
}
float3 usHash33(float3 v) {
  float3 q = frac(v * float3(0.1031, 0.1030, 0.0973));
  q += dot(q, q.yxz + 33.33);
  return frac((q.xxy + q.yxx) * q.zyx);
}
float usNoise(float2 v) {
  const float2 i = floor(v), f = frac(v);
  const float2 u = f * f * (3.0 - 2.0 * f);
  return lerp(lerp(usHash1(i), usHash1(i + float2(1, 0)), u.x), lerp(usHash1(i + float2(0, 1)), usHash1(i + float2(1, 1)), u.x), u.y);
}
float usFbm(float2 v, int octaves) {
  float a = 0.5, sum = 0.0;
  for (int i = 0; i < octaves; ++i) {
    sum += a * usNoise(v);
    v = v * 2.03 + float2(17.1, 9.2);
    a *= 0.5;
  }
  return sum;
}

float3 usDirection(MeshFrame f, UnderSkyFrame c, uint2 pixel) {
  const float2 uv = (float2(pixel) + 0.5) / f.screenSize;
  const float4 far = mul(float4(uv * 2.0 - 1.0, f.zNear / 1.0, 1.0), c.inverseViewProjection);
  return normalize(far.xyz / far.w - f.cameraPosition);
}

// One rank of stalactites on a ring `ring` vault-heights away: x = how much of the pixel it covers, y = the thread vines hanging
// under its tips (0..1). The rank hangs from the vault there down to its tips; nearer ranks hang lower in the picture.
float2 usStalactites(float azimuth, float elevation, float ring, float scale, float lengthShare, float seed, float vineSway, float vineLit) {
  const float ceilingAt = atan2(1.0, ring);  // the vault's elevation on this ring
  if (elevation >= ceilingAt) return float2(1.0, 0.0);
  const float x = azimuth / max(scale / ring, 1e-3);
  const float cell = floor(x), fx = frac(x);
  const float3 r = usHash3(float2(cell, seed));
  const float3 r2 = usHash3(float2(cell * 3.0 + floor(fx * 3.0), seed + 7.0));
  // a big tooth with smaller ones beside it
  const float big = pow(saturate(1.0 - abs(fx - (0.3 + 0.4 * r.x)) / (0.22 + 0.2 * r.y)), 0.8) * (0.35 + 0.65 * r.z);
  const float fs = frac(fx * 3.0);
  const float small = pow(saturate(1.0 - abs(fs - 0.5) / (0.2 + 0.25 * r2.x)), 0.9) * (0.12 + 0.3 * r2.y);
  const float hang = lengthShare * max(big, small) + 0.012;
  const float tipAt = atan2(1.0 - hang, ring);
  const float edge = 0.0016;
  const float cover = smoothstep(tipAt - edge, tipAt + edge, elevation);
  // thread vines: thin threads under some of the teeth, swaying
  float vines = 0.0;
  if (vineLit > 0.0 && r.y > 0.45) {
    const float vineLength = (0.05 + 0.10 * r.x) * (ceilingAt - atan2(1.0 - lengthShare, ring)) * 6.0;
    const float down = (tipAt - elevation) / max(vineLength, 1e-4);  // 0 at the tip, 1 at the thread's end
    if (down > 0.0 && down < 1.0) {
      const float threads = 9.0;
      const float tx = frac(fx * threads + vineSway * down * (r.z - 0.5) * 1.2);
      const float keep = step(0.35, usHash1(float2(cell * threads + floor(fx * threads), seed + 3.0)));
      const float thread = smoothstep(0.16, 0.0, abs(tx - 0.5)) * keep;
      vines = thread * smoothstep(1.0, 0.75, down) * step(down, vineLit) * (0.5 + 0.5 * big);
    }
  }
  return float2(cover, vines);
}

// A field of points on a plane (the far ground, the vault): one point at most per cell.
//   uv in cells; size in cells; footprint = one pixel in cells. Returns the point's light (energy kept when it is under a pixel).
float usPoint(float2 uv, float seed, float fill, float size, float footprint, out float3 rnd) {
  const float2 cell = floor(uv);
  rnd = usHash3(cell + seed * float2(37.0, 17.0));
  if (rnd.z >= fill) return 0.0;
  const float2 centre = cell + 0.2 + 0.6 * rnd.xy;
  const float s = max(size, footprint * 0.7);
  const float2 d = uv - centre;
  return exp(-dot(d, d) / (s * s)) * (size * size) / (s * s);
}

[numthreads(8, 8, 1)]
void CSSky(uint3 id : SV_DispatchThreadID) {
  const MeshFrame f = loadFrame(push.frame);
  if (any(id.xy >= uint2(f.screenSize))) return;
  const UnderSkyFrame c = loadUnder();
  if (gStorageImagesR32ui[NonUniformResourceIndex(c.visibility)][id.xy] != ~0u) return;
  RWTexture2D<float4> color = gStorageImagesRgba16f[NonUniformResourceIndex(c.color)];
  const float4 scene = color[id.xy];
  const float3 dir = usDirection(f, c, id.xy);
  // the map's painted sky follows the cycle: its colour and level per phase, from the horizon up (the ground round the board
  // stays as it is, beside the board's own)
  float3 col = scene.rgb * lerp(1.0, c.p[38].rgb, smoothstep(-0.035, 0.02, dir.y));
  const float3 dirX = usDirection(f, c, id.xy + uint2(1, 0));
  const float pixelAngle = length(dirX - dir);
  const float time = f.time;
  const float elevation = asin(clamp(dir.y, -1.0, 1.0));
  const float azimuth = atan2(dir.z, dir.x);

  const float3 rock = c.p[0].rgb;
  const float ceilingY = c.p[0].w;
  const float3 haze = c.p[1].rgb;
  const float hazeK = c.p[1].w;
  const float groundY = c.p[27].x;
  const float2 boardCentre = c.p[27].yz;
  const float boardRadius = c.p[27].w;
  const float skyScale = c.p[37].w;       // everything the sky gives, x this (the Apagão)
  const float blackout = c.p[37].z;       // 0..1: the lights of mushrooms and plants out; the fauna and the fire stay
  const float alive = 1.0 - blackout;
  const float hRel = max(ceilingY - f.cameraPosition.y, 1.0);

  // The fire city: a red glow low on its side of the cavern, almost steady.
  float dAz = azimuth - c.p[16].x;
  dAz -= 2.0 * kUsPi * round(dAz / (2.0 * kUsPi));
  const float fireFlicker = 1.0 + c.p[16].y * (usNoise(float2(time * c.p[16].z, 3.7)) - 0.5) * 2.0;
  const float3 fireGlow = c.p[15].rgb * c.p[15].w * fireFlicker * exp(-dAz * dAz / 0.36);

  // --- The far ground's lights: below the horizon, outside the board, on the cavern's floor ---------------------------------
  if (dir.y < -0.004) {
    const float t = (groundY - f.cameraPosition.y) / dir.y;
    const float2 hit = f.cameraPosition.xz + dir.xz * t;
    const float outside = length(hit - boardCentre);
    const float where = smoothstep(boardRadius * 1.05, boardRadius * 1.6, outside) * exp(-t / 520.0);
    if (where > 0.002) {
      const float footprintWorld = t * pixelAngle / max(-dir.y, 0.03);
      const float2 waveDir = c.p[14].xy;
      const float along = dot(hit - boardCentre, waveDir) / max(boardRadius * 6.0, 1.0);  // -1..1 across the cavern
      const float woke = 1.0 - smoothstep(c.p[14].z - c.p[14].w, c.p[14].z, along * 0.5 + 0.5);  // lit behind the wave's front
      float3 lights = 0.0;
      for (uint k = 0; k < kUsGroundKinds; ++k) {
        const float4 tint = c.p[kUsGround + 2 * k], shape = c.p[kUsGround + 2 * k + 1];
        if (tint.w <= 0.001 || shape.y <= 0.0) continue;
        const uint flags = uint(shape.w + 0.5);
        float2 uv = hit / shape.x;
        if (flags & 4u) uv += float2(time * 0.21, time * 0.13) * (0.4 + 0.6 * usHash1(float2(float(k), 5.0)));  // it moves
        float3 rnd;
        float light = usPoint(uv, float(k) + 1.0, shape.y, (flags & 8u) ? 0.30 : 0.11, footprintWorld / shape.x, rnd);
        if (light <= 0.0) continue;
        float beat = 1.0;
        if (shape.z > 0.0) beat = (flags & 16u) ? pow(0.5 + 0.5 * sin(time * shape.z + rnd.x * 6.28), 3.0)  // a beat (the Pulsantes)
                                                 : 0.55 + 0.45 * sin(time * shape.z * (0.6 + 0.8 * rnd.y) + rnd.x * 6.28);
        if (flags & 1u) light *= woke;                         // lit by the awakening wave
        if (flags & 2u) light *= step(rnd.y, 0.5) > 0.5 ? 1.0 : 0.0;  // half of them (a second colour's kind takes the rest)
        lights += tint.rgb * tint.w * light * beat * ((flags & 32u) ? 1.0 : alive);  // the fauna stays on in the Apagão
      }
      col += lights * where * skyScale;
    }
  }

  // --- The vault: from `from` degrees over the horizon upwards --------------------------------------------------------------
  const float from = c.p[3].z, blendW = c.p[3].w;
  const float inVault = smoothstep(from, from + blendW, elevation);
  // low over the horizon the fire city's glow lies on the air (the painting keeps its own colours under it)
  col += fireGlow * exp(-max(elevation, 0.0) / 0.10) * smoothstep(-0.02, 0.03, elevation) * (1.0 - inVault) * 0.5;
  if (inVault <= 0.0) {
    color[id.xy] = float4(col, scene.a);
    return;
  }
  const float sinE = max(dir.y, 0.02);
  const float t = hRel / sinE;
  const float2 uv = (f.cameraPosition.xz + dir.xz * t) / hRel;  // the vault in units of its own height
  const float far = t / hRel;                                    // 1 straight up, large towards the horizon
  const float air = 1.0 - exp(-far * hazeK);
  const float footprint = far * pixelAngle / sinE;

  // rock and crystal veins
  float3 vault = rock * (0.55 + 0.9 * usFbm(uv * 2.6, c.quality == 0 ? 2 : 4));
  const float2 warp = float2(usNoise(uv * 1.3 + 4.0), usNoise(uv * 1.3 + 9.0)) * 1.4;
  const float ridge = 1.0 - abs(2.0 * usNoise(uv * 1.7 + warp) - 1.0);
  const float veinsOn = smoothstep(1.0 - c.p[2].w, 1.0, usNoise(uv * 0.45 + 2.0) + 0.15);
  const float vein = smoothstep(1.0 - c.p[3].x, 1.0, ridge) * veinsOn;
  vault += c.p[2].rgb * vein * c.p[3].y * (0.6 + 0.4 * alive);

  // the micelial aurora: waves of light crossing the rock
  float3 aurora = 0.0;
  if (c.p[17].w > 0.001) {
    const float a = dot(uv, float2(0.8, 0.6)) * 1.6 + usNoise(uv * 0.7) * 2.2 - time * c.p[18].w;
    const float wave = pow(0.5 + 0.5 * sin(a * 2.0), 5.0), wave2 = pow(0.5 + 0.5 * sin(a * 1.31 + 2.0), 7.0);
    aurora = (c.p[17].rgb * wave + c.p[18].rgb * wave2) * c.p[17].w * (0.5 + 0.5 * usNoise(uv * 3.0 + time * 0.03));
    vault += aurora * (0.35 + vein * 2.0);
  }

  // the ceiling worms (the "stars"): two sizes of blue points, each blinking slowly, some with a thread hanging
  float3 worms = 0.0;
  if (c.p[7].w > 0.001) {
    const float n = c.p[8].w;
    float3 rnd;
    for (int o = 0; o < 2; ++o) {
      const float cells = o == 0 ? n : n * 0.37;
      const float2 wuv = uv * cells + float(o) * 31.7;
      const float fill = c.p[8].x * (o == 0 ? 1.0 : 0.6) * (0.35 + 0.65 * smoothstep(0.25, 0.7, usNoise(uv * 1.9 + 12.0)));  // in colonies
      float light = usPoint(wuv, 40.0 + float(o), fill, o == 0 ? 0.09 : 0.14, footprint * cells, rnd);
      const float blink = 0.6 + 0.4 * sin(time * c.p[8].y * (0.5 + rnd.x) + rnd.y * 6.28);
      // its thread: a streak away from the eye's foot (what hangs under a point of the vault is seen further out)
      if (c.p[8].z > 0.0 && rnd.x < c.p[8].z && c.quality > 0) {
        const float2 cell = floor(wuv);
        const float2 centre = cell + 0.2 + 0.6 * rnd.xy;
        const float2 outward = normalize(dir.xz + 1e-5);
        const float2 d = wuv - centre;
        const float alongT = dot(d, outward), across = dot(d, float2(-outward.y, outward.x));
        const float len = 0.05 * far * cells * (0.4 + 0.6 * rnd.y);
        const float w = max(0.03, footprint * cells * 0.6);
        light += 0.35 * exp(-across * across / (w * w)) * smoothstep(len, len * 0.2, alongT) * step(0.0, alongT) * (0.03 * 0.03) / (w * w) * 4.0;
      }
      worms += c.p[7].rgb * c.p[7].w * light * blink * (o == 0 ? 1.0 : 1.9);
    }
  }
  // the Pendentes (the "moon"): pale caps hanging head down in clusters, opening and closing over the cycles
  float3 pendants = 0.0;
  if (c.p[9].w > 0.001) {
    const float cells = 7.0;
    const float2 puv = uv * cells;
    const float2 cell = floor(puv);
    const float3 rnd = usHash3(cell + float2(91.0, 13.0));
    const float cluster = smoothstep(0.35, 0.75, usNoise(uv * 0.8 + 21.0));
    if (rnd.z < c.p[10].y * (0.3 + 0.7 * cluster)) {
      const float open = c.p[10].z;
      const float size = c.p[10].x * cells * (0.6 + 0.8 * rnd.x) * (0.45 + 0.55 * open);
      const float2 d = puv - (cell + 0.25 + 0.5 * rnd.xy);
      const float r = length(d) / max(size, footprint * cells);
      const float cap = smoothstep(1.0, 0.82, r) * (0.55 + 0.45 * smoothstep(0.2, 0.95, r));  // a disc, brighter on its rim (the gills)
      const float halo = exp(-r * r * 0.35) * 0.35;
      pendants = c.p[9].rgb * c.p[9].w * (cap * (0.35 + 0.65 * open) + halo * open);
    }
  }
  vault += (worms + pendants * alive) * (1.0 - air * 0.65);

  // the air between the eye and the vault
  const float3 hazeLit = haze * (0.6 + 0.4 * alive) + fireGlow * exp(-max(elevation, 0.0) / 0.22) * 0.6 + aurora * 0.25;
  float3 sky = lerp(vault, hazeLit, air);

  // ranks of stalactites, the far ones small and pale, the near ones dark; the thread vines hang under them
  const float vineSway = sin(time * c.p[23].x + azimuth * 3.0) + 0.5 * sin(time * c.p[23].x * 1.7 + azimuth * 7.0);
  const int ranks = c.quality == 0 ? 2 : 3;
  for (int rank = 0; rank < ranks; ++rank) {
    const float4 s = c.p[4 + rank];
    if (s.w <= 0.0) continue;
    const float ring = 1.6 + s.z * 5.6;
    const float2 st = usStalactites(azimuth, elevation, ring, s.x, s.y, 3.0 + float(rank) * 11.0, vineSway, rank > 0 ? c.p[23].y : 0.0);
    // above its own roots this rank is the vault itself: only what hangs below covers
    const float below = 1.0 - smoothstep(atan2(1.0, ring) - 0.002, atan2(1.0, ring), elevation);
    const float3 stone = lerp(rock * 0.55, hazeLit, s.z);
    sky = lerp(sky, stone, (1.0 - st.x) * below);
    sky += c.p[22].rgb * c.p[22].w * st.y * below * (1.0 - s.z * 0.6) * alive;
  }

  // the columns: floor to vault, cyan along the whole body; they give the vault's height its scale
  if (c.p[24].w > 0.001 && c.p[25].x > 0.5) {
    const float count = c.p[25].x;
    const float slot = (azimuth / (2.0 * kUsPi) + 0.5) * count;
    const float3 rnd = usHash3(float2(floor(slot), 77.0));
    const float ring = 2.4 + rnd.x * 4.2;
    if (elevation < atan2(1.0, ring)) {
      const float halfWidth = (0.05 + 0.04 * rnd.y) / ring * count / (2.0 * kUsPi);
      const float x = (frac(slot) - (0.3 + 0.4 * rnd.z)) / max(halfWidth, 1e-4);
      const float body = smoothstep(1.0, 0.8, abs(x));
      const float veinsUp = 0.5 + 0.5 * sin(elevation * 260.0 / max(ring, 1.0) + rnd.x * 9.0 - time * 0.4);
      const float airC = saturate((ring - 2.0) / 5.5);
      const float3 stone = lerp(rock * 0.5, hazeLit, airC);
      const float3 glow = c.p[24].rgb * c.p[24].w * (0.25 + 0.75 * veinsUp) * (1.0 - abs(x)) * (1.0 - airC * 0.5) * alive;
      sky = lerp(sky, stone + glow, body);
    }
  }

  // the spore veils (the "clouds") passing under the stalactites, the mist jellies lighting them from inside
  if (c.p[11].w > 0.001) {
    const int layers = min(int(c.p[12].z + 0.5), c.quality == 0 ? 1 : 2);
    for (int l = 0; l < layers; ++l) {
      const float h = 0.52 + 0.2 * float(l);  // their height, as a share of the vault's
      const float tv = hRel * h / sinE;
      const float2 vuv = (f.cameraPosition.xz + dir.xz * tv) / hRel * c.p[12].y + float2(time * c.p[12].x * (1.0 + 0.6 * float(l)), float(l) * 5.0);
      const float n = usFbm(vuv, c.quality == 2 ? 4 : 3);
      const float cover = smoothstep(1.0 - c.p[11].w, 1.0 - c.p[11].w + 0.28, n + 0.18);
      const float farV = tv / hRel;
      const float fade = exp(-farV * hazeK * 0.6);
      float3 veil = c.p[11].rgb * (0.35 + c.p[12].w * (0.4 + 0.6 * n)) * (0.5 + 0.5 * alive) + aurora * 0.5;
      if (c.p[26].w > 0.001 && c.quality > 0) {
        float3 rnd;
        const float jelly = usPoint(vuv * 3.0, 55.0 + float(l), 0.16, 0.22, farV * pixelAngle / sinE * c.p[12].y * 3.0, rnd);
        veil += c.p[26].rgb * c.p[26].w * jelly * (0.6 + 0.4 * sin(time * 0.5 + rnd.x * 6.28));
      }
      sky = lerp(sky, lerp(hazeLit, veil, fade), cover * 0.85);
    }
  }

  // the air rays: big flat creatures gliding slowly under the vault, their edges alight
  if (c.p[19].w > 0.001 && c.quality > 0) {
    const float th = hRel * 0.42 / sinE;
    const float2 ruv = (f.cameraPosition.xz + dir.xz * th) / hRel;
    const int count = min(int(c.p[20].x + 0.5), c.quality == 2 ? 4 : 2);
    for (int i = 0; i < count; ++i) {
      const float3 rnd = usHash3(float2(float(i), 123.0));
      const float w = (0.012 + 0.01 * rnd.x) * (rnd.y > 0.5 ? 1.0 : -1.0);
      const float ang = time * w + rnd.z * 6.28;
      const float2 centre = float2(cos(ang), sin(ang)) * (1.2 + 2.2 * rnd.x) + float2(rnd.y - 0.5, rnd.z - 0.5);
      const float2 heading = float2(-sin(ang), cos(ang)) * sign(w);
      const float2 d = (ruv - centre) / max(c.p[20].y, 1e-3);
      const float ax = dot(d, heading), ay = dot(d, float2(-heading.y, heading.x));
      const float flap = 0.85 + 0.15 * sin(time * 0.7 + rnd.x * 6.0);
      const float shape = abs(ay) * flap + max(ax, 0.0) * 1.1 + max(-ax, 0.0) * 0.6 - 0.25 * (1.0 - abs(ay));
      const float body = smoothstep(1.0, 0.92, shape);
      const float rim = smoothstep(0.72, 0.98, shape) * body;
      const float tail = smoothstep(0.03, 0.0, abs(ay)) * step(ax, 0.0) * smoothstep(-2.2, -0.6, ax);
      const float fadeR = exp(-th / hRel * hazeK * 0.5);
      sky = lerp(sky, lerp(hazeLit, rock * 0.3, fadeR), max(body, tail * 0.7));
      sky += c.p[19].rgb * c.p[19].w * (rim + tail * 0.4) * fadeR;
    }
  }
  // the spark bats: a flock crossing in the Recolhimento, their wing tips alight
  if (c.p[21].w > 0.001 && c.quality > 0) {
    const float tb = hRel * 0.3 / sinE;
    const float2 buv = (f.cameraPosition.xz + dir.xz * tb) / hRel * 22.0 + float2(time * 0.9, time * 0.35);
    float3 rnd;
    const float flock = smoothstep(0.45, 0.8, usNoise(buv * 0.07 + 31.0));
    const float bat = usPoint(buv, 66.0, 0.5 * flock, 0.07, tb / hRel * pixelAngle / sinE * 22.0, rnd);
    sky += c.p[21].rgb * c.p[21].w * bat * (0.3 + 0.7 * abs(sin(time * 9.0 + rnd.x * 6.28)));
  }

  col = lerp(col, lerp(hazeLit, sky, smoothstep(from + blendW * 0.5, from + blendW, elevation)) * skyScale, inVault);
  color[id.xy] = float4(col, scene.a);
}

// The air's haze and the things that fly: over the finished scene.
[numthreads(8, 8, 1)]
void CSAir(uint3 id : SV_DispatchThreadID) {
  const MeshFrame f = loadFrame(push.frame);
  if (any(id.xy >= uint2(f.screenSize))) return;
  const UnderSkyFrame c = loadUnder();
  RWTexture2D<float4> color = gStorageImagesRgba16f[NonUniformResourceIndex(c.color)];
  const float4 scene = color[id.xy];
  float3 col = scene.rgb;
  const float2 uv = (float2(id.xy) + 0.5) / f.screenSize;
  const float d = gTextures[NonUniformResourceIndex(c.depth)].Load(int3(id.xy, 0)).r;
  const float3 dir = usDirection(f, c, id.xy);
  const float pixelAngle = length(usDirection(f, c, id.xy + uint2(1, 0)) - dir);
  const float maxDist = c.p[33].z;
  float surface = 4.0 * maxDist;
  if (d > 0.0) {
    const float4 s = mul(float4(uv * 2.0 - 1.0, d, 1.0), c.inverseViewProjection);
    surface = length(s.xyz / s.w - f.cameraPosition);
  }
  const float3 o = f.cameraPosition;
  const float time = f.time;

  // the spore storm's haze (by distance) and the mist tide (a layer rising from the water)
  if (c.p[36].w > 0.0) col = lerp(col, c.p[36].rgb, 1.0 - exp(-min(surface, 6.0 * maxDist) * c.p[36].w));
  if (c.p[37].y > 0.0) {
    const float top = c.p[37].x, bottom = c.p[27].x - 2.0;
    float t0 = 0.0, t1 = min(surface, 6.0 * maxDist);
    if (abs(dir.y) > 1e-4) {
      const float ta = (bottom - o.y) / dir.y, tb = (top - o.y) / dir.y;
      t0 = max(t0, min(ta, tb));
      t1 = min(t1, max(ta, tb));
    } else if (o.y > top || o.y < bottom) {
      t1 = -1.0;
    }
    if (t1 > t0) {
      const float3 mid = o + dir * (0.5 * (t0 + t1));
      const float thick = saturate((top - mid.y) / max(top - bottom, 0.5));
      const float billow = 0.6 + 0.8 * usNoise(mid.xz * 0.09 + float2(time * 0.02, 0.0));
      col = lerp(col, c.p[36].rgb, 1.0 - exp(-(t1 - t0) * c.p[37].y * thick * billow));
    }
  }

  // the things in the air: one at most per cell of the air, found along the ray
  const int steps = int(c.p[33].y + 0.5);
  const float fillAll = c.p[33].w;
  if (steps > 0 && fillAll > 0.0) {
    const float cellSize = c.p[33].x;
    const float reach = min(surface, maxDist);
    const float stepLength = maxDist / float(steps);
    const float wF = c.p[28].w, wS = c.p[29].w, wE = c.p[30].w, wD = c.p[31].w, wM = c.p[32].w;
    const float total = max(wF + wS + wE + wD + wM, 1e-4);
    float3 lights = 0.0;
    for (int i = 0; i < steps; ++i) {
      const float tm = (float(i) + 0.5) * stepLength;
      if (tm - 0.5 * stepLength > reach) break;
      const float3 p = o + dir * tm;
      const float3 cell = floor(p / cellSize);
      const float3 rnd = usHash33(cell + 11.0);
      const float3 rnd2 = usHash33(cell + 57.0);
      // the Revoada: a cloud of insects crossing, many more of them inside it
      const float2 toSwarm = (cell.xz + 0.5) * cellSize - c.p[34].xy;
      const float swarm = c.p[34].w * exp(-dot(toSwarm, toSwarm) / max(c.p[34].z * c.p[34].z, 1.0));
      if (rnd2.z >= min(fillAll + swarm, 0.95)) continue;
      // which kind lives in this cell
      float pick = rnd2.x * (total + swarm * 4.0);
      float3 tint;
      float size = 0.035, stretch = 1.0;
      float3 centre = 0.25 + 0.5 * rnd;
      float glow = 1.0;
      if (pick < wF + swarm * 4.0) {  // fireflies: they wander and blink
        tint = swarm > 0.02 ? lerp(c.p[28].rgb, c.p[35].rgb, saturate(swarm * 2.0)) : c.p[28].rgb;
        centre += 0.2 * float3(sin(time * 0.7 + rnd.x * 6.28), sin(time * 0.5 + rnd.y * 6.28), cos(time * 0.6 + rnd.z * 6.28));
        glow = 0.25 + 0.75 * pow(0.5 + 0.5 * sin(time * (1.2 + rnd.x) + rnd.y * 6.28), 2.0);
        size = 0.04;
      } else if ((pick -= wF + swarm * 4.0) < wS) {  // spores: slow, drifting, small
        tint = c.p[29].rgb;
        centre += float3(0.15 * sin(time * 0.2 + rnd.x * 6.28), 0.0, 0.15 * cos(time * 0.17 + rnd.z * 6.28));
        centre.y = frac(rnd.y + time * 0.03 * (0.5 + rnd.x)) * 0.8 + 0.1;
        size = 0.022;
        glow = 0.7;
      } else if ((pick -= wS) < wE) {  // embers falling from above
        tint = c.p[30].rgb;
        centre.y = 0.9 - frac(rnd.y + time * 0.35 * (0.6 + 0.8 * rnd.x)) * 0.8;
        centre.x += 0.1 * sin(time * 2.0 + rnd.z * 6.28);
        size = 0.028;
        glow = 0.6 + 0.4 * sin(time * 7.0 + rnd.x * 6.28);
      } else if ((pick -= wE) < wD) {  // drips from the stalactites: fast, a short bright streak
        tint = c.p[31].rgb;
        centre.y = 0.95 - frac(rnd.y + time * 1.6 * (0.7 + 0.6 * rnd.x)) * 0.9;
        size = 0.018;
        stretch = 0.22;
      } else {  // dust moths: big and slow, the dust of their wings glowing
        tint = c.p[32].rgb;
        centre += 0.22 * float3(sin(time * 0.3 + rnd.x * 6.28), 0.5 * sin(time * 0.45 + rnd.y * 6.28), cos(time * 0.25 + rnd.z * 6.28));
        size = 0.07;
        glow = 0.45 + 0.25 * sin(time * 3.0 + rnd.x * 6.28);
      }
      const float3 at = (cell + centre) * cellSize;
      const float tc = dot(at - o, dir);
      if (tc <= 0.5 || tc > reach || abs(tc - tm) > 0.5 * stepLength) continue;  // behind the scene, or counted by another step
      float3 off = at - (o + dir * tc);
      off.y *= stretch;
      const float r = size * cellSize * 0.2;
      const float s = max(r, tc * pixelAngle * 0.8);
      lights += tint * glow * exp(-dot(off, off) / (s * s)) * (r * r) / (s * s) * smoothstep(maxDist, maxDist * 0.6, tc) * smoothstep(0.5, 2.5, tc);
    }
    col += lights * 3.0;
  }
  color[id.xy] = float4(col, scene.a);
}
