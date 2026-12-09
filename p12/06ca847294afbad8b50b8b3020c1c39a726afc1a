// Nuvens básicas (2026-10-19; the user: "faz uma nuvem básica para ver, com OFF", then "tem que ser boa"): cloud sheets
// high over the board, their cover a drifting fractal noise. The same cover field is read three times, so the sky, the
// reflections on water and the shadows on the board all show the same clouds:
//   cloudCover()   a sheet's cover at a point of it (0 clear .. 1 thick)
//   cloudShadow()  the sun through the low sheet onto a surface (lighting.hlsli: multiplies the sun's term), by day only
//   cloudSheet() / cloudsOverSky() (atmosphere.hlsli, need the sky tables) the lit sheets over the sky along a ray
// MeshFrame.cloudFlags: kCloudLayer (the sheets exist), kCloudShadows (the low one shadows the board). The numbers live in
// the AtmosphereFrame's cloud* fields and are read here by their byte offsets, one by one: passed inside the
// AtmosphereFrame by value, DXC read them as 0 (the moonTexture gotcha of 2026-10-15, CLAUDE.md: fields after its uint64).
// OFF = both flags clear: the image is exactly what it was without this file.
#ifndef EMBER_CLOUDS_HLSLI
#define EMBER_CLOUDS_HLSLI

#include "scene.hlsli"

// Debug view 20 (--debug-view 20): the sun through the clouds on every surface (white = clear, dark = under a cloud), and the
// low sheet's cover in the sky.
static const uint kDebugClouds = 20u;

struct CloudParams {
  float coverage;   // share of the sky covered (0 clear .. 1 overcast)
  float altitude;   // the sheet's world height
  float shadow;     // how dark its shadow gets on the board (0 none .. 1 full)
  float scale;      // world units per noise cell (the size of one cloud)
  float2 wind;      // drift, world units per second
  float thickness;  // optical depth of a full cover, seen straight up
};
// AtmosphereFrame: cloudCoverage at byte 276 (after starLook), cloudWind at 292 (scene.hlsli / render/Atmosphere.h).
static const uint kCloudParamsOffset = 276u;
// Cloud-only material control: leaves clear sky, sun, moon and stars untouched.
float cloudMaterialBrightness(MeshFrame f) {
  return lerp(1.0, 0.3, saturate(vk::RawBufferLoad<float>(f.atmosphere + 300u)));
}
CloudParams loadCloudParams(MeshFrame f) {
  const float4 a = vk::RawBufferLoad<float4>(f.atmosphere + kCloudParamsOffset);
  const float2 w = vk::RawBufferLoad<float2>(f.atmosphere + kCloudParamsOffset + 16u);
  CloudParams c;
  c.coverage = a.x;
  c.altitude = a.y;
  c.shadow = a.z;
  c.scale = a.w;
  c.wind = w;
  c.thickness = 3.2;
  return c;
}
// The high sheet (cirrus): finer, thinner, faster, sparser, 1.6 x as high.
CloudParams highSheet(CloudParams c) {
  c.scale *= 2.6;
  c.coverage *= 0.6;
  c.wind = c.wind * 1.8 + float2(1.3, -0.7);
  c.thickness = 0.9;
  c.altitude *= 1.6;
  return c;
}

float cloudHash(float2 p) { return frac(sin(dot(p, float2(127.1, 311.7))) * 43758.5453); }
float cloudNoise(float2 p) {
  const float2 cell = floor(p), fr = frac(p);
  const float2 u = fr * fr * (3.0 - 2.0 * fr);
  return lerp(lerp(cloudHash(cell), cloudHash(cell + float2(1.0, 0.0)), u.x),
              lerp(cloudHash(cell + float2(0.0, 1.0)), cloudHash(cell + float2(1.0, 1.0)), u.x), u.y);
}
// Four octaves of value noise (0..1, most mass near 0.5), the domain bent by a slow second noise so the shapes are not
// the lattice's.
float cloudFbm(float2 p) {
  p += (float2(cloudNoise(p * 0.37 + 11.3), cloudNoise(p * 0.41 + 57.1)) - 0.5) * 1.6;
  float n = cloudNoise(p) * 0.5;
  n += cloudNoise(p * 2.03 + 19.7) * 0.25;
  n += cloudNoise(p * 4.11 + 7.2) * 0.125;
  n += cloudNoise(p * 8.27 + 3.9) * 0.0625;
  return n / 0.9375;
}

// The sheet's cover at a point `xz` of it: 0 clear .. 1 thick.
float cloudCover(CloudParams c, float time, float2 xz) {
  const float2 p = (xz + c.wind * time) / max(c.scale, 1.0);
  const float n = saturate((cloudFbm(p) - 0.2) / 0.6);
  const float threshold = 1.0 - saturate(c.coverage);
  return smoothstep(threshold - 0.12, threshold + 0.22, n);
}

// The cover with its edges eroded by a finer noise (where the cover is low), so puffs break up instead of blurring: what
// the sky, the reflections and the shadows all read (the fine structure is board-sized: a shadow's edge has shape).
float cloudCoverEroded(CloudParams c, float time, float2 xz) {
  const float cover = cloudCover(c, time, xz);
  if (cover <= 0.001) return 0.0;
  const float2 p = (xz + c.wind * time * 1.15) / max(c.scale, 1.0);
  const float detail = cloudNoise(p * 6.3 + 3.1) * 0.6 + cloudNoise(p * 13.7 - 5.2) * 0.4;
  return saturate(cover - (1.0 - cover) * detail * 0.55);
}

// --- Nuvens volumétricas, look 001 (cloudsvol.hlsli marches and lights it; this is the density field) ----------------------
// A layer of air between two heights whose density is a 3D noise field: a Perlin-Worley base shaped by the sheets' own
// weather (so the basic and the volumetric clouds share their cover and wind), Worley detail eroding the edges (Schneider
// 2015, the Horizon Zero Dawn / FFXV recipe). MeshFrame.cloudFlags kCloudVolumetric says the layer is this one (the sheets
// are then not drawn); the numbers after the AtmosphereFrame's moonIlluminance are read by byte offset (the gotcha).
static const uint kCloudVolumetric = 4u;
static const uint kVolNoiseBaseOffset = 352u;    // uint: sampled 3D texture, the base noise (128^3: r Perlin-Worley, gba Worley)
static const uint kVolNoiseDetailOffset = 356u;  // uint: the detail noise (32^3: rgb Worley at three frequencies)
static const uint kVolMarchOffset = 360u;        // uint: the half-resolution march result (sampled: rgb radiance, a transmittance)
static const uint kVolSamplerOffset = 364u;      // uint: a linear, repeating sampler for the noise
static const uint kVolBaseOffset = 368u;         // float: the layer's bottom (world y)
static const uint kVolTopOffset = 372u;          // float: its top
static const uint kSunLookOffset = 376u;         // uint: the sun's look (0 as before, 1 = look 001: atmosphere.hlsli)
static const uint kVolMarchSizeOffset = 384u;    // float2: the march image's size in texels
static const float kCloudVolExtinction = 0.052;   // per world unit at density 1 (a unit is ~25 m of air: a cumulus is opaque within
                                                 // a few units, its bases dark; the edges glow through the density ramp)

// Look 006 (2026-12-08; the user: "nuvens volumétricas 3D com profundidade, eu não quero mais nuvens chapadas", "salvar como
// 006"): the game's own volumetric layer (this file's noise, weather and light; nobody else's code), reshaped for the game's low
// camera, which only ever sees the sky's lowest 20 degrees:
//   the layer bends down to the horizon, as on a small world (kCloudPlanet): rows of clouds recede to the horizon line, each
//     row smaller and paler than the one before it, instead of a flat slab that ends in mid-air
//   every cloud is a dome: tall over the middle of its patch of weather, low at its rim, on a flat base
//   never thinner than a cumulus of its size is tall (a wide thin layer seen edge-on is a stripe)
//   rain (the weather's grey) keeps its relief (the user, 2026-12-08, of a smooth grey ceiling: "espero que essa nunca aconteça
//     no jogo"): the cover never closes into one slab, the domes stay, the underside is lumpy, breaks let the light through
// Checked off the game before it was written (the same density and light marched in numpy from the game's camera).
static const float kCloudPlanet = 500000.0;  // the small world's radius, world units: a 900-unit base meets the horizon 30000 away

struct CloudVolume {
  float base, top;
  float gray;      // 0 fair-weather cumulus .. 1 rain (a longer optical path, a lumpy underside)
  float coverage;  // 0 .. 1
  float scale;     // world units per weather cell (one cloud)
  float2 wind;     // world units per second
  float2 eye;      // the camera over the ground: where the layer is highest
  uint noiseBase, noiseDetail, sampler;
};
CloudVolume loadCloudVolume(MeshFrame f) {
  CloudVolume v;
  const float4 a = vk::RawBufferLoad<float4>(f.atmosphere + kCloudParamsOffset);
  v.coverage = a.x;
  v.gray = saturate(vk::RawBufferLoad<float>(f.atmosphere + 300u));  // 0 white .. 1 rain grey (above 1 = ash: atmosphere.hlsli)
  v.scale = a.w;
  // The layer drifts 2.5 x the weather's wind (its shadows on the board with it: the same field): at the wind itself a cloud
  // 2500 units away crossed the 30 deg lens too slowly to be seen moving.
  v.wind = vk::RawBufferLoad<float2>(f.atmosphere + kCloudParamsOffset + 16u) * 2.5;
  v.eye = f.cameraPosition.xz;
  v.noiseBase = vk::RawBufferLoad<uint>(f.atmosphere + kVolNoiseBaseOffset);
  v.noiseDetail = vk::RawBufferLoad<uint>(f.atmosphere + kVolNoiseDetailOffset);
  v.sampler = vk::RawBufferLoad<uint>(f.atmosphere + kVolSamplerOffset);
  v.base = vk::RawBufferLoad<float>(f.atmosphere + kVolBaseOffset);
  // The weather's thickness, never less than a cumulus of this size is tall.
  const float thickness = vk::RawBufferLoad<float>(f.atmosphere + kVolTopOffset) - v.base;
  v.top = v.base + clamp(max(thickness, v.scale * 1.25), 300.0, 1400.0);
  return v;
}

// Grey weather has a longer optical path, while water droplets remain bright at lit rims.
float cloudVolumeExtinction(CloudVolume v) { return kCloudVolExtinction * lerp(1.0, 1.8, v.gray); }

float remap01(float x, float a, float b) { return saturate((x - a) / max(b - a, 1e-5)); }

// (the samples in their own helpers, the coordinate finished first: the DXC gotcha of volumeSampleAt)
float4 cloudNoiseBaseAt(CloudVolume v, float3 uvw) {
  return gTextures3D[NonUniformResourceIndex(v.noiseBase)].SampleLevel(gSamplers[NonUniformResourceIndex(v.sampler)], uvw, 0);
}
float4 cloudNoiseDetailAt(CloudVolume v, float3 uvw) {
  return gTextures3D[NonUniformResourceIndex(v.noiseDetail)].SampleLevel(gSamplers[NonUniformResourceIndex(v.sampler)], uvw, 0);
}

// A point's height over the small world's ground: its y, plus what the ground has dropped by that far from the eye.
float cloudAltitude(CloudVolume v, float3 p) {
  const float2 d = p.xz - v.eye;
  return p.y + dot(d, d) / (2.0 * kCloudPlanet);
}

// The density at a world point, 0 .. 1. `cheap` = no detail erosion (the light march, the shadows, the empty-air test). `lod`
// (0 near .. 1 far): the erosion fades out with the distance (a far cloud sampled at long steps otherwise turns into grain).
float cloudVolDensityLod(CloudVolume v, float time, float3 p, bool cheap, float lod) {
  const float altitude = cloudAltitude(v, p);
  const float h = (altitude - v.base) / max(v.top - v.base, 1.0);
  if (h <= 0.0 || h >= 1.0) return 0.0;
  // The weather over this column: the sheets' own cover field and threshold (so the share of the sky covered is the game's
  // number on every look), and a slow noise for the cloud's kind (0 small and low .. 1 tall).
  const float2 q = (p.xz + v.wind * time) / max(v.scale, 1.0);
  const float field = saturate((cloudFbm(q) - 0.2) / 0.6);
  // (never past 72 %: an overcast keeps thin places and breaks, so it has relief instead of being one smooth ceiling)
  const float threshold = 1.0 - clamp(v.coverage, 0.0, 0.72);
  const float cover = smoothstep(threshold - 0.12, threshold + 0.22, field);
  if (cover <= 0.004) return 0.0;
  const float kind = cloudNoise(q * 0.31 + 31.7);
  // How high this column grows: tall over the middle of its patch, low at its rim (a dome). The base is flat at a patch's rim
  // and lumpy under its middle, more so under rain (rolls and pouches seen from below, never a flat ceiling).
  const float inside = saturate((field - (threshold - 0.12)) / 0.55);
  const float grow = saturate(pow(inside, 0.75) * (0.55 + 0.9 * kind));
  const float crown = 0.22 + 0.78 * grow;
  const float floorHeight = cover * cover * cloudNoise(q * 1.7 + 7.7) * (0.14 + 0.2 * v.gray);
  const float envelope = smoothstep(floorHeight, floorHeight + 0.06, h) * (1.0 - smoothstep(crown * 0.45, crown, h));
  if (envelope <= 0.0) return 0.0;
  // The body: Perlin-Worley (r) lifted by the lower Worley octaves (gba), drifting with the wind, leaning a little with height
  // (wind shear), bent by a smooth wave so no column of the tile repeats, and rising slowly through the layer so every billow
  // grows and folds as it drifts.
  const float cell = v.scale * 0.95;
  float3 uvw = float3(p.x + v.wind.x * time + h * h * 22.0, altitude, p.z + v.wind.y * time + h * 7.0) / cell;
  uvw += sin(uvw.zxy * 1.73 + float3(1.2, 4.1, 2.7)) * 0.11;
  uvw.y += time * 0.0025;
  const float4 base = cloudNoiseBaseAt(v, uvw);
  const float low = base.g * 0.625 + base.b * 0.25 + base.a * 0.125;
  const float body = remap01(base.r * 0.8 + low * 0.45, 0.12, 0.62);
  // Carved by the weather: only the strongest billows stand at a patch's rim, the whole body at its middle.
  float density = remap01(body * envelope, 1.0 - cover, 1.0) * cover;
  if (density <= 0.001) return 0.0;
  // (the light and the shadows see a cloud of the size drawn: the erosion's average taken off)
  if (cheap) return density * 0.8;
  if (lod < 1.0) {
    // Worley fbm erodes the edges: wispy at the base, billowy towards the top.
    const float4 d = cloudNoiseDetailAt(v, uvw * (cell / (v.scale * 0.105)));
    const float detail = d.r * 0.625 + d.g * 0.25 + d.b * 0.125;
    const float erosion = lerp(detail, 1.0 - detail, saturate(h * 5.0));
    density = remap01(density, erosion * 0.28 * (1.0 - 0.6 * density) * (1.0 - lod), 1.0);
  }
  return saturate(density);
}
float cloudVolDensity(CloudVolume v, float time, float3 p, bool cheap) { return cloudVolDensityLod(v, time, p, cheap, 0.0); }

// The sun through the volumetric layer onto `position`: the density along the light's path through the layer, 8 taps.
float cloudVolShadow(MeshFrame f, float3 position, float low) {
  const float3 sun = f.sunDirection;
  const CloudVolume v = loadCloudVolume(f);
  const float shadow = vk::RawBufferLoad<float4>(f.atmosphere + kCloudParamsOffset).z;
  const float t0 = (v.base - position.y) / max(sun.y, 0.06), t1 = (v.top - position.y) / max(sun.y, 0.06);
  if (t1 <= t0) return 1.0;
  const float dt = (t1 - t0) / 8.0;
  float depth = 0.0;
  [loop] for (int i = 0; i < 8; ++i) depth += cloudVolDensity(v, f.time, position + sun * (t0 + dt * (float(i) + 0.5)), true) * dt;
  return 1.0 - shadow * low * (1.0 - exp(-depth * cloudVolumeExtinction(v)));
}

// The sun through the low sheet onto `position`, computed from the cover field: 1 lit .. (1 - shadow) under a thick cloud.
// Nothing at night (the key light is then the moon: no flag) and nothing once the sun is low (its shadows would stretch
// without end).
float cloudShadowCompute(MeshFrame f, float3 position) {
  const float3 sun = f.sunDirection;
  const float low = smoothstep(0.06, 0.2, sun.y);
  if (low <= 0.0) return 1.0;
  if (f.cloudFlags & kCloudVolumetric) return cloudVolShadow(f, position, low);
  const CloudParams c = loadCloudParams(f);
  const float h = max(c.altitude - position.y, 1.0);
  const float2 at = position.xz + sun.xz * (h / max(sun.y, 0.06));
  const float cover = cloudCoverEroded(c, f.time, at);
  return 1.0 - c.shadow * low * (1.0 - exp(-cover * c.thickness));
}
// (the sample in its own helper, the coordinate finished first: the DXC gotcha of volumeSampleAt)
float cloudShadowSample(uint map, uint sampler, float2 uv) {
  return gTextures[NonUniformResourceIndex(map)].SampleLevel(gSamplers[NonUniformResourceIndex(sampler)], uv, 0).r;
}
// The sun through the low sheet onto `position`: the shadow map over the board (one texel read; skyreflect.hlsl
// CSCloudShadow fills it once a frame with cloudShadowCompute at the board's height), the cover computed here off the map.
// AtmosphereFrame: cloudShadowRect at byte 304, cloudShadowMap at 320 (read by offset: the moonTexture gotcha).
float cloudShadow(MeshFrame f, float3 position) {
  if ((f.cloudFlags & kCloudShadows) == 0 || f.atmosphere == 0) return 1.0;
  const uint map = vk::RawBufferLoad<uint>(f.atmosphere + 320u);
  if (map == kNoTexture) return cloudShadowCompute(f, position);
  const float4 rect = vk::RawBufferLoad<float4>(f.atmosphere + 304u);
  float2 uv = (position.xz - rect.xy) * rect.zw;
  if (any(uv < 0.0) || any(uv > 1.0)) return cloudShadowCompute(f, position);
  uv = saturate(uv);
  return cloudShadowSample(map, f.volumeSampler, uv);  // linear, clamped (set every frame)
}

#endif
