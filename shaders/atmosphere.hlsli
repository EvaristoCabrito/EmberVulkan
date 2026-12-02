// The atmosphere (ARCHITECTURE §7.5): Hillaire 2020, "A Scalable and Production Ready Sky and Atmosphere Rendering
// Technique" (EGSR, doi 10.1111/cgf.14050), our own implementation. Distances in kilometres, Earth's air by
// default (Rayleigh, Mie, ozone). Lookup tables, all rebuilt every frame (atmosphere.hlsl):
//   transmittance   256 x 64   light surviving from a height to the top of the air, by zenith angle
//   multiScattering  32 x 32   second and higher orders of scattering (isotropic, a geometric series)
//   skyView         192 x 108  the sky seen from the board, by azimuth (relative to the sun) and zenith angle
//   aerial           32^3      in-scattered light and transmittance between the camera and a surface
#ifndef EMBER_ATMOSPHERE_HLSLI
#define EMBER_ATMOSPHERE_HLSLI

#include "lighting.hlsli"

static const uint2 kTransmittanceSize = uint2(256, 64);
static const uint2 kMultiScatteringSize = uint2(32, 32);
static const uint2 kSkyViewSize = uint2(192, 108);
static const uint kAerialSize = 32;

// --- Geometry ------------------------------------------------------------------------------------------

// Distance along a ray from `o` (planet-centred) to a sphere of radius r: the nearest hit in front, or -1.
float raySphere(float3 o, float3 d, float r) {
  const float b = dot(o, d), c = dot(o, o) - r * r, h = b * b - c;
  if (h < 0.0) return -1.0;
  const float s = sqrt(h), t0 = -b - s, t1 = -b + s;
  return t0 >= 0.0 ? t0 : (t1 >= 0.0 ? t1 : -1.0);
}

// --- The air at a height ---------------------------------------------------------------------------------

struct Medium {
  float3 scattering;   // total
  float3 extinction;
  float3 rayleigh;     // scattering by each
  float3 mie;
};

Medium mediumAt(AtmosphereFrame a, float height) {  // height above the ground, km
  const float r = exp(-height / a.rayleighScaleHeight), m = exp(-height / a.mieScaleHeight);
  const float o = max(0.0, 1.0 - abs(height - a.ozoneCenter) / (a.ozoneWidth * 0.5));
  Medium s;
  s.rayleigh = a.rayleighScattering * r;
  s.mie = a.mieScattering * m;
  s.scattering = s.rayleigh + s.mie;
  s.extinction = s.rayleigh + a.mieExtinction * m + a.ozoneAbsorption * o;
  return s;
}

float phaseRayleigh(float c) { return 3.0 / (16.0 * kPi) * (1.0 + c * c); }
float phaseMie(float c, float g) {  // Cornette-Shanks
  const float g2 = g * g;
  return 3.0 / (8.0 * kPi) * (1.0 - g2) * (1.0 + c * c) / ((2.0 + g2) * pow(max(1.0 + g2 - 2.0 * g * c, 1e-4), 1.5));
}

// --- Table parameterisations (Bruneton 2017 for transmittance; Hillaire 2020 for the others) ---------------

float2 transmittanceUv(AtmosphereFrame a, float r, float mu) {
  const float H = sqrt(a.topRadius * a.topRadius - a.bottomRadius * a.bottomRadius);
  const float rho = sqrt(max(r * r - a.bottomRadius * a.bottomRadius, 0.0));
  const float disc = r * r * (mu * mu - 1.0) + a.topRadius * a.topRadius;
  const float d = max(0.0, -r * mu + sqrt(max(disc, 0.0)));
  const float dMin = a.topRadius - r, dMax = rho + H;
  return float2((d - dMin) / (dMax - dMin), rho / H);
}
void transmittanceFromUv(AtmosphereFrame a, float2 uv, out float r, out float mu) {
  const float H = sqrt(a.topRadius * a.topRadius - a.bottomRadius * a.bottomRadius);
  const float rho = H * uv.y;
  r = sqrt(rho * rho + a.bottomRadius * a.bottomRadius);
  const float dMin = a.topRadius - r, dMax = rho + H, d = dMin + uv.x * (dMax - dMin);
  mu = d == 0.0 ? 1.0 : clamp((H * H - rho * rho - d * d) / (2.0 * r * d), -1.0, 1.0);
}

float3 transmittanceToTop(AtmosphereFrame a, float r, float mu) {
  return gTextures[NonUniformResourceIndex(a.transmittance)].SampleLevel(gSamplers[a.linearSampler], transmittanceUv(a, r, mu), 0).rgb;
}

float3 multiScatteringAt(AtmosphereFrame a, float r, float muSun) {
  const float2 uv = saturate(float2(muSun * 0.5 + 0.5, (r - a.bottomRadius) / (a.topRadius - a.bottomRadius)));
  const float2 texel = (uv * (float2(kMultiScatteringSize) - 1.0) + 0.5) / float2(kMultiScatteringSize);
  return gTextures[NonUniformResourceIndex(a.multiScattering)].SampleLevel(gSamplers[a.linearSampler], texel, 0).rgb;
}

// Sky view: u = azimuth from the sun (squared, finer near it), v = zenith angle (finer near the horizon).
void skyViewFromUv(AtmosphereFrame a, float2 uv, out float viewZenith, out float azimuthCos) {
  const float vHorizon = sqrt(max(a.viewHeight * a.viewHeight - a.bottomRadius * a.bottomRadius, 0.0));
  const float beta = acos(vHorizon / a.viewHeight), zenithHorizon = kPi - beta;
  if (uv.y < 0.5) {
    float c = 1.0 - 2.0 * uv.y;
    c = 1.0 - c * c;
    viewZenith = zenithHorizon * c;
  } else {
    float c = uv.y * 2.0 - 1.0;
    c *= c;
    viewZenith = zenithHorizon + beta * c;
  }
  const float u = uv.x * uv.x;
  azimuthCos = -(u * 2.0 - 1.0);
}
float2 skyViewUv(AtmosphereFrame a, float viewZenith, float azimuthCos) {
  const float vHorizon = sqrt(max(a.viewHeight * a.viewHeight - a.bottomRadius * a.bottomRadius, 0.0));
  const float beta = acos(vHorizon / a.viewHeight), zenithHorizon = kPi - beta;
  float v;
  if (viewZenith < zenithHorizon) {
    float c = viewZenith / zenithHorizon;
    c = 1.0 - c;
    c = sqrt(max(c, 0.0));
    v = 0.5 * (1.0 - c);
  } else {
    float c = (viewZenith - zenithHorizon) / beta;
    c = sqrt(max(c, 0.0));
    v = 0.5 + 0.5 * c;
  }
  const float u = sqrt(saturate(-azimuthCos * 0.5 + 0.5));
  // half-texel inset so the bilinear filter never reads across the table's edge
  return (float2(u, v) * (float2(kSkyViewSize) - 1.0) + 0.5) / float2(kSkyViewSize);
}

// The sky's radiance in a world direction (world +y up), before the key light's strength is applied in
// sunIlluminance (already in): what CSSkyView stored.
float3 skyRadiance(AtmosphereFrame a, float3 dir) {
  const float viewZenith = acos(clamp(dir.y, -1.0, 1.0));
  const float2 dh = normalize(dir.xz + float2(1e-6, 0.0)), sh = normalize(a.sunDirection.xz + float2(1e-6, 0.0));
  const float azimuthCos = dot(dh, sh);
  const float3 sky = gTextures[NonUniformResourceIndex(a.skyView)].SampleLevel(gSamplers[a.linearSampler], skyViewUv(a, viewZenith, azimuthCos), 0).rgb;
  // At the zenith every azimuth meets in one point, but the table's first row lies ~2 degrees off it and still differs by azimuth:
  // looking straight up drew radial wedges converging there (the user, 2026-11-03). Within 12 degrees of the zenith the sky
  // fades to the mean over the azimuths at that height.
  const float zenithBlend = 1.0 - smoothstep(0.0, 0.21, viewZenith);
  if (zenithBlend <= 0.0) return sky;
  float3 mean = 0.0;
  [unroll] for (int i = 0; i < 6; ++i)
    mean += gTextures[NonUniformResourceIndex(a.skyView)].SampleLevel(gSamplers[a.linearSampler],
                                                                       skyViewUv(a, viewZenith, cos(kPi * (float(i) + 0.5) / 6.0)), 0).rgb;
  return lerp(sky, mean / 6.0, zenithBlend);
}

// The view direction through a pixel (centre at +0.5).
float3 skyDirection(MeshFrame f, AtmosphereFrame a, float2 pixel) {
  const float2 uv = pixel / f.screenSize;
  const float4 h = mul(float4(uv * 2.0 - 1.0, 1.0, 1.0), a.inverseViewProjection);
  return normalize(h.xyz / h.w - f.cameraPosition);
}

// The star field's saved looks (looks/stars/README.md; never edited, a change is a new look): the stars' radiance
// in `dir` before the air's transmittance. `pixelAngle`: one pixel's width (radians).
float starHash(float3 cell) { return frac(sin(dot(cell, float3(12.9898, 78.233, 37.719))) * 43758.5453); }
float3 starField(uint look, float3 dir, float pixelAngle) {
  if (look == 1) {  // 001 (de72f3c): one star in 0.25% of the cells of a 300-per-unit grid, each a whole cell (squares)
    const float n = starHash(floor(dir * 300.0));
    return n > 0.9975 ? (n - 0.9975) * 400.0 : 0.0;
  }
  if (look == 2) {  // 002: the same stars as points about a pixel wide at a random spot in their cells
    const float3 cell = floor(dir * 300.0);
    const float n = starHash(cell);
    if (n <= 0.9975) return 0.0;
    const float3 jitter = frac(sin(cell.yzx * float3(91.17, 47.53, 13.71) + n * 113.0) * 24634.6345);
    const float d = length(dir - normalize((cell + 0.2 + 0.6 * jitter) / 300.0)) / max(pixelAngle, 1e-5);
    return (n - 0.9975) * 1200.0 * exp(-d * d * 1.5);
  }
  // 003: dense (2% of a 400-per-unit grid, ~15x 002), brightness spread like a real sky (most faint, a few bright)
  // and colour from blue-white to orange; points about a pixel wide.
  const float3 cell = floor(dir * 400.0);
  const float n = starHash(cell);
  if (n <= 0.98) return 0.0;
  const float r = (n - 0.98) / 0.02;
  const float3 jitter = frac(sin(cell.yzx * float3(91.17, 47.53, 13.71) + n * 113.0) * 24634.6345);
  const float d = length(dir - normalize((cell + 0.2 + 0.6 * jitter) / 400.0)) / max(pixelAngle, 1e-5);
  const float t = frac(jitter.x * 7.31 + jitter.z * 3.17);
  const float3 tint = t < 0.5 ? lerp(float3(0.75, 0.85, 1.15), 1.0, t * 2.0) : lerp(1.0, float3(1.15, 0.9, 0.7), t * 2.0 - 1.0);
  return tint * (0.12 + 3.5 * pow(r, 5.0)) * exp(-d * d * 1.5);
}

// --- The real night sky (star look 4 "real"; render/StarSky.h, content/sky/stars.json) -------------------------------------
// The catalogue's stars as world directions (GpuStar: float4 direction + magnitude, float4 colour), each a point about a
// pixel wide whose peak follows its magnitude (2.512 x per step) in its own colour, the brightest with a soft glow; under them
// look 003's dim random field, faint, for the thousands of stars no catalogue of 220 holds; the Milky Way as a band about
// the galactic plane, brightest towards the galactic centre (the bulge), broken by the dust lanes (the Great Rift); the two
// Magellanic clouds. Everything in the sky's raw radiance (before exposure), scaled by starScale (a magnitude-0 star's peak).
static const uint kStarsOffset = 400u, kStarCountOffset = 408u, kStarScaleOffset = 412u, kGalaxyPoleOffset = 416u,
                  kMilkyWayOffset = 428u, kGalaxyCentreOffset = 432u, kMagellanicOffset = 448u;
// The catalogue's stars (GpuStar[] at kStarsOffset) in `dir`: look 4's real stars and look 5's own (Céu de Andrômeda).
float3 catalogStars(uint64_t atmosphere, float3 dir, float pixelAngle, float scale) {
  const uint64_t stars = vk::RawBufferLoad<uint64_t>(atmosphere + kStarsOffset);
  const uint count = vk::RawBufferLoad<uint>(atmosphere + kStarCountOffset);
  float3 radiance = 0.0;
  if (stars != 0) {
    // A star's image: a Gaussian about a pixel wide (the lens), wider for the bright ones (the eye's glare), its peak at the
    // magnitude's brightness so a faint star stays a faint point and a bright one a small blazing disc.
    const float sigma = max(pixelAngle * 0.9, 0.0005);
    const float cosLimit = cos(sigma * 14.0);
    for (uint i = 0; i < count; ++i) {
      const float4 s = vk::RawBufferLoad<float4>(stars + i * 32u);
      const float c = dot(dir, s.xyz);
      if (c < cosLimit) continue;
      const float4 colour = vk::RawBufferLoad<float4>(stars + i * 32u + 16u);
      const float brightness = scale * pow(2.512, -s.w);
      const float angle = acos(clamp(c, -1.0, 1.0));
      // The eye's glare round the bright ones: a wider, fainter Gaussian growing with the brightness (Sirius a small blaze,
      // a third-magnitude star a bare point).
      const float bright = saturate((2.5 - s.w) / 4.0);
      const float glow = sigma * (1.5 + 4.0 * bright);
      radiance += colour.rgb * brightness * (exp(-angle * angle / (sigma * sigma)) + 0.3 * bright * exp(-angle * angle / (glow * glow)));
    }
  }
  return radiance;
}

// Galactic longitude l (from the centre, about the pole: -pi .. pi) and latitude b (from the pole's plane) of `dir`.
float2 galacticLB(float3 dir, float3 pole, float3 centre) {
  const float sinB = dot(dir, pole);
  const float b = asin(clamp(sinB, -1.0, 1.0));
  const float3 inPlane = normalize(dir - pole * sinB + 1e-5);
  const float3 centreInPlane = normalize(centre - pole * dot(centre, pole) + 1e-5);
  return float2(atan2(dot(cross(centreInPlane, inPlane), pole), dot(centreInPlane, inPlane)), b);
}

float3 realStars(uint64_t atmosphere, float3 dir, float pixelAngle) {
  const float scale = vk::RawBufferLoad<float>(atmosphere + kStarScaleOffset);
  float3 radiance = catalogStars(atmosphere, dir, pixelAngle, scale);
  // The dim field under the catalogue (look 003 at a tenth), the faint stars no one names.
  radiance += starField(3u, dir, pixelAngle) * 0.1;
  // No Milky Way band nor Magellanic patches (the user, 2026-11-03): drawn as soft noise they read as white clouds flying
  // across the sky.
  return radiance;
}

// --- Céu de Andrômeda (star look 5; looks/stars/README.md) ------------------------------------------------------------------
// The user's painting of the sky of a world inside the Andromeda galaxy (Attachments/andromeda_ceu_repetivel.jpg, 5544 x 2048,
// horizontally repeatable: content/sky/andromeda/ceu-andromeda-v01.jpg), the whole sky: it goes round the sky along the galaxy's
// plane kPaintingRepeats times (galacticLB: l = 0, the galaxy's core, in the middle of the painting; once round, its 5544 px were
// 2.3 x enlarged on screen and its stars blurred into blobs: the user, "too zoomed in"), its height at the same angular scale
// (33 deg either side of the plane); past its top and bottom it goes on mirrored, fading into its own edge colour. It turns with
// the hour as look 4's galaxy. Shown as painted: its colours are the sky's light at the display (the caller undoes the exposure).
// (The earlier look 005, Gaia's map with Triangulum and M32 / M110, rejected by the user, is in commit 72d21200.)
static const uint kGalaxyMapOffset = 480u, kSkyMapSamplerOffset = 504u, kGalaxyStrengthOffset = 508u;

static const float kPaintingWhite = 0.8;  // the painting's light before the tonemap (1.6 burned its gold to orange)
static const float kPaintingRepeats = 2.0;  // times round the sky: twice, so one galaxy core is always up (once put it on the horizon at dusk)
float3 andromedaSky(uint64_t atmosphere, float3 dir, float pixelAngle) {
  const float strength = vk::RawBufferLoad<float>(atmosphere + kGalaxyStrengthOffset);
  const uint tex = vk::RawBufferLoad<uint>(atmosphere + kGalaxyMapOffset);
  if (strength <= 0.0 || tex == kNoTexture) return 0.0;
  const float3 pole = vk::RawBufferLoad<float3>(atmosphere + kGalaxyPoleOffset);
  const float3 centre = vk::RawBufferLoad<float3>(atmosphere + kGalaxyCentreOffset);
  const uint samplerIndex = vk::RawBufferLoad<uint>(atmosphere + kSkyMapSamplerOffset);
  uint width, height;
  gTextures[NonUniformResourceIndex(tex)].GetDimensions(width, height);
  const float aspect = float(width) / float(height);
  // skylayer_b_panorama_q92 (the user, 2026-11-04) is a 360-degree sky panorama: across = the compass direction, down = from the
  // zenith (its flat top row) to 30 deg under the horizon. Mapped as a dome round the eye: no band, no fold, no seam (the band
  // mapping folded it into straight lines meeting at the galaxy's pole: the user, "ISSO NAO PODE EXISTIR NO JOGO").
  const float azimuth = atan2(dir.x, dir.z) + atan2(centre.x, centre.z);  // turns with the hour like the stars
  const float u = frac(azimuth / (2.0 * kPi));
  // andromeda_sky_360_8192x4096 (the user, 2026-11-05: "EU CRIEI UMA IMAGEM PARA SER PERFEITA, NÃO INVENTA NADA") is the sky and
  // only the sky ("é o céu, única e exclusivamente o céu, não tem nada de 360 graus ao redor do planeta"): the whole image on the
  // dome above the ground, its top row the zenith, its bottom row the horizon, its width once round.
  const float elevation = asin(clamp(dir.y, -1.0, 1.0));
  const float v = clamp((kPi * 0.5 - elevation) / (kPi * 0.5), 0.0005, 0.9995);
  const float lod = max(log2(max(pixelAngle * float(width) / (2.0 * kPi), 1e-4)), 0.0);
  const float3 colour = gTextures[NonUniformResourceIndex(tex)].SampleLevel(gSamplers[samplerIndex], float2(u, v), lod).rgb;
  return colour * strength;
}

// The HDR value the tonemap (aces.hlsli acesFilmic, then linearToSrgb) turns into `display` (linear, 0..1): the inverse of three.js's
// ACES fit, so the screen shows the painting's own pixels, neither brighter nor darker (the user, 2026-11-05: "a imagem normal é
// muito menos brilhante", "sem nada em cima").
float3 acesFilmicInverse(float3 display) {
  const float3x3 outputInv = float3x3(0.6430382, 0.3111868, 0.0457755, 0.0592687, 0.9314365, 0.0092949, 0.0059619, 0.0639290, 0.9301184);
  const float3x3 inputInv = float3x3(1.7647410, -0.6757777, -0.0889633, -0.1470279, 1.1602515, -0.0132237, -0.0363368, -0.1624364, 1.1987733);
  const float3 y = clamp(mul(outputInv, saturate(display)), 0.0, 1.0);
  // rrtAndOdtFit(x) = y  <=>  (1 - 0.983729 y) x^2 + (0.0245786 - 0.4329510 y) x - (0.000090537 + 0.238081 y) = 0
  const float3 qa = max(1.0 - 0.983729 * y, 1e-4);
  const float3 qb = 0.0245786 - 0.4329510 * y;
  const float3 qc = -(0.000090537 + 0.238081 * y);
  const float3 x = (-qb + sqrt(max(qb * qb - 4.0 * qa * qc, 0.0))) / (2.0 * qa);
  return max(mul(inputInv, x), 0.0) * 0.6;
}

// Andromeda's sky as a light (the user, 2026-11-05: "não existe breu", "tem uma porra de uma galáxia brilhante", "usa o mundo real"):
// at night the painting IS the sky, so it lights the world as a real sky does: every surface receives the dome's radiance
// integrated over the hemisphere it faces (atmosphere.hlsl CSAmbient: the SH ambient, the ground to the horizon; skyreflect.hlsl:
// what water and metals mirror). Its radiance in the sky's raw units (as skyRadiance) is the painting's pixels as the player sees
// them with the tonemap, the exposure and the sky's scale undone, so the lit world and the visible sky agree: a ground of albedo
// 0.25 under a uniform sky shows at a quarter of the sky's brightness, dark but never black. `night` = skyBackground's own weight.
float andromedaNight(float stars, uint sunDisc, float sunY) {
  return max(stars, sunDisc != 0 ? 1.0 - smoothstep(-0.12, 0.02, sunY) : 0.0);
}
float3 andromedaSkyLight(uint64_t atmosphere, float exposure, float skyScale, float3 dir, float pixelAngle) {
  return acesFilmicInverse(andromedaSky(atmosphere, dir, pixelAngle)) / max(exposure * max(skyScale, 1e-4), 1e-6);
}

// The moon as a light in the air: the Mie aureole round it (the forward lobe on the air's optical depth along the view, the
// same law as the sun's) and the glow at the disc's rim. The user, 2026-10-19: "a lua não aparenta emanar a luz".
float3 moonAureole(AtmosphereFrame a, float3 dir, float3 moonDirection, float3 moonLight, float moonTanRadius) {
  const float3 air = transmittanceToTop(a, a.viewHeight, dir.y);
  const float mieDepth = dot(a.mieScattering, 1.0 / 3.0) * a.mieScaleHeight / max(dir.y, 0.08);
  const float c = dot(dir, moonDirection);
  float3 glow = moonLight * air * mieDepth * phaseMie(c, 0.96) * 0.6;
  if (moonTanRadius > 0.0) {
    const float angle = acos(clamp(c, -1.0, 1.0)), r = atan(moonTanRadius);
    if (angle > r) glow += moonLight * air * 0.02 * (r * r) / (angle * angle);
  }
  return glow;
}

// The moon's disc over `radiance`: tonight's phase art (Ember's icons: the disc fills 80% of the image), upright
// in the sky, its brightness the art x glow, seen through the air (`air`: transmittance towards it). `pixelAngle`:
// one pixel's width (radians). Takes the moon's fields one by one: with the AtmosphereFrame passed by value, DXC
// (Vulkan SDK 1.4.363.0) read moonTexture wrong inside the function (2026-10-15, found with raw buffer probes).
// The moon is a solid body (the user, 2026-11-03: "COPY HOW THE WORLD ACTUALLY WORKS"): its whole disc hides what lies behind it
// (the stars, the galaxy painting); its lit part shines with the art; its dark side adds nothing, so there only the air in front of
// it shows. Returns rgb = the disc's light, a = how much of the sky behind it the disc hides (0 off the disc).
float4 moonDisc(float3 dir, float pixelAngle, float3 moonDirection, uint moonTexture, float tanRadius,
                float glow, uint linearSampler, float3 air, float whole, float3 sunDirection) {
  const float c = dot(dir, moonDirection);
  if (moonTexture == kNoTexture || c <= 0.0) return 0.0;
  const float3 right = normalize(cross(moonDirection, float3(0.0, 1.0, 0.0)));
  const float3 up = cross(right, moonDirection);
  float2 p = float2(dot(dir, right), dot(dir, up)) / (c * tanRadius);  // +-1 on the disc's edge
  // The real moon (the 24 h cycle, `whole` 2 waxing / 3 waning; the user, 2026-11-05): its lit side faces the sun. The art is lit
  // on its right when waxing, on its left when waning; it is turned so that side points at the sun across the sky.
  if (whole > 1.5) {
    float2 toSun = float2(dot(sunDirection, right), dot(sunDirection, up));
    toSun = dot(toSun, toSun) > 1e-8 ? normalize(toSun) : float2(1.0, 0.0);
    if (whole > 2.5) toSun = -toSun;
    p = float2(toSun.x * p.x + toSun.y * p.y, -toSun.y * p.x + toSun.x * p.y);
  }
  if (any(abs(p) > 1.25)) return 0.0;
  uint width, height;
  gTextures[NonUniformResourceIndex(moonTexture)].GetDimensions(width, height);
  const float lod = log2(max(pixelAngle * 0.4 * float(width) / tanRadius, 1e-4));
  const float4 art = gTextures[NonUniformResourceIndex(moonTexture)].SampleLevel(gSamplers[linearSampler],
                                                                                 0.5 + float2(p.x, -p.y) * 0.4, max(lod, 0.0));
  // Only the lit part of the moon covers the sky: the art paints the dark side opaque black, which read as a black disc on a
  // bright dusk sky (the user, 2026-10-19: "esse sol negro"); in the real world the dark side vanishes against the sky.
  // The dark side is told by a blurred copy of the art (4 mips down): a dark crater or sea on the lit side stays solid moon
  // (judged pixel by pixel, the darkest maria let the sky's glow through: the user's "pontos brancos na lua").
  const float4 coarse = gTextures[NonUniformResourceIndex(moonTexture)].SampleLevel(gSamplers[linearSampler],
                                                                                    0.5 + float2(p.x, -p.y) * 0.4, max(lod, 0.0) + 4.0);
  const float3 kLuma = float3(0.2126, 0.7152, 0.0722);
  // At the disc's rim the blurred copy takes in the bright face beside it and drew the art's dark outline as moon: a black ring
  // over a bright sky (the user, 2026-11-03, with the word). There only the pixel's own light counts.
  const float inner = 1.0 - smoothstep(0.80, 0.95, length(p));
  // Judged by the brightest channel, not the luminance: the blood moon's deep red seas have little luminance and were let through as
  // the white glow behind them ("bLOOD MOON IS STILL WHITE", the user, 2026-11-03); only the phases' black dark side is let through.
  const float artLight = max(art.r, max(art.g, art.b)), coarseLight = max(coarse.r, max(coarse.g, coarse.b));
  // A full or blood moon (`whole`: AtmosphereFrame.moonWhole) has no dark side: all of its disc is moon, its darkest seas at the rim
  // included (they let the glow through as white spots, the user, 2026-11-03: "CLEARLY WHITE SPOTS").
  const float lit = whole > 0.5 && whole < 1.5 ? 1.0 : smoothstep(0.0, 0.06, max(artLight, coarseLight * 1.5 * inner));
  return float4(art.rgb * glow * air * lit * art.a, art.a);
}

// Nuvens básicas (clouds.hlsli; the user: "tem que ser boa"): two cloud sheets seen from below along the ray from
// `origin` towards `dir` (world): a high, thin, fast layer (cirrus: 1.6 x the altitude, finer, 60% of the coverage) behind
// a lower, thicker one (cumulus). Per sheet:
//   shape    the cover field (clouds.hlsli), its edges eroded by a finer noise so puffs break up instead of blurring;
//            the view's path through the sheet lengthens at grazing angles (thicker towards the horizon)
//   light    the key light on the sheet's top (its colour through the air above the board), self-shadowed by the cloud
//            between the point and the light (two taps along the light across the sheet: lit rims, dark cores), scattered
//            with a two-lobe phase (bright "silver" rims towards the light, a little back-scatter), a powder term (thin
//            edges darker than their middles), and the bottom darkening with the thickness above it; the fill light is
//            the sky's irradiance from above (through the sheet) and the lit ground's from below
//   air      distant clouds fade into the horizon's own colour (the sky radiance there), like everything far away
// Returns the cloud radiance (raw: before skyScale and exposure) and how much of the sky it covers; `clear` = the sky's
// radiance in `dir` (the haze colour). The caller composites it over the sky, its stars and its moon, so thin cloud veils
// the moon and a thick one hides the stars.
struct CloudHit {
  float3 color;
  float alpha;
};
CloudHit cloudSheet(MeshFrame f, AtmosphereFrame a, CloudParams c, float3 origin, float3 dir, float3 clear) {
  CloudHit none;
  none.color = 0.0;
  none.alpha = 0.0;
  const float t = (c.altitude - origin.y) / dir.y;
  if (t <= 0.0) return none;
  const float2 hit = origin.xz + dir.xz * t;
  const float cover = cloudCoverEroded(c, f.time, hit);
  if (cover <= 0.001) return none;
  const float thickness = c.thickness;
  // Optical depth: vertical through the sheet, longer along a slanted view.
  const float tau = cover * thickness;
  const float tauView = tau / max(dir.y, 0.25);
  const float horizon = smoothstep(0.0, 0.08, dir.y);
  float alpha = (1.0 - exp(-tauView)) * horizon;
  if (alpha <= 0.002) return none;

  // The key light on the sheet's top and through the cloud towards it.
  const float3 sun = a.sunDirection;
  const float3 keyOnTop = a.sunIlluminance * transmittanceToTop(a, a.viewHeight, sun.y) * saturate(sun.y * 6.0 + 0.3);
  float selfShadow = 1.0;
  if (sun.y > 0.05) {
    const float2 step = sun.xz / max(sun.y, 0.2) * (c.scale * 0.12);
    const float ahead = cloudCover(c, f.time, hit + step) * 0.6 + cloudCover(c, f.time, hit + step * 2.2) * 0.4;
    selfShadow = exp(-ahead * thickness * 0.9);
  }
  const float cosTheta = dot(dir, sun);
  const float phase = (0.72 * phaseHG(cosTheta, 0.62) + 0.28 * phaseHG(cosTheta, -0.18)) * 4.0 * kPi;  // 1 = isotropic
  const float powder = 1.0 - exp(-tau * 2.5);
  const float bottom = exp(-tau * 0.5);  // the light that gets down through the sheet to its underside
  // Fill light: the sky from above (through the sheet) and the lit ground from below (CSAmbient's raw up irradiance).
  const float3 skyUp = float3(vk::RawBufferLoad<float4>(a.ambient + 16).w, vk::RawBufferLoad<float4>(a.ambient + 32).w,
                              vk::RawBufferLoad<float4>(a.ambient + 48).w);
  const float3 sunOnGround = a.sunIlluminance * transmittanceToTop(a, a.viewHeight, sun.y) * saturate(sun.y);
  const float3 groundUp = a.groundAlbedo * (skyUp + sunOnGround);  // irradiance on an underside from a Lambert ground
  const float3 fill = skyUp * lerp(0.55, 0.22, saturate(tau / 3.2)) + groundUp * 0.5;
  const float3 albedo = 0.94;
  // Direct light scattered towards the eye (phase x multiple-scatter lift), then the fill (Lambert).
  float3 direct = keyOnTop * selfShadow * phase * lerp(0.8, 1.35, powder) * bottom * 0.45;
  // The 24 h cycle's moon lights the sheet too (moonlit clouds at night).
  const float3 moonLight = atmoMoonLight(f.atmosphere);
  if (dot(moonLight, 1.0) > 0.0) {
    const float3 moon = atmoMoonDirection(f.atmosphere);
    const float3 moonOnTop = moonLight * transmittanceToTop(a, a.viewHeight, moon.y) * saturate(moon.y * 6.0 + 0.3);
    const float cm = dot(dir, moon);
    const float phaseMoon = (0.72 * phaseHG(cm, 0.62) + 0.28 * phaseHG(cm, -0.18)) * 4.0 * kPi;
    direct += moonOnTop * phaseMoon * lerp(0.8, 1.35, powder) * bottom * 0.45;
  }
  float3 color = albedo * (direct + fill / kPi) * cloudMaterialBrightness(f);
  // Distance haze: towards the horizon the cloud takes the sky's own colour there.
  const float haze = 1.0 - exp(-t / 7000.0);
  color = lerp(color, clear, haze);
  CloudHit h;
  h.color = color;
  h.alpha = alpha;
  return h;
}
// Both sheets over the sky radiance `sky` (which may already hold the sun's disc, the stars and the moon): the high
// sheet first, the low one over it.
float3 cloudsOverSky(MeshFrame f, AtmosphereFrame a, float3 origin, float3 dir, float3 clear, float3 sky) {
  if ((f.cloudFlags & kCloudLayer) == 0 || (f.cloudFlags & kCloudVolumetric) != 0 || dir.y <= 0.002) return sky;
  const CloudParams low = loadCloudParams(f);
  const CloudHit highHit = cloudSheet(f, a, highSheet(low), origin, dir, clear);
  sky = lerp(sky, highHit.color, highHit.alpha);
  const CloudHit lowHit = cloudSheet(f, a, low, origin, dir, clear);
  return lerp(sky, lowHit.color, lowHit.alpha);
}

// Sol, look 001 (2026-10-19; the user: "não tem nem sol", "um sol digno de um triple A"): the sun as a camera sees it.
//   disc     the real radiance of the photosphere's disc (illuminance / its solid angle: it saturates to white), darker
//            towards its limb (the real sun's limb darkening), through the air at that elevation (red at the horizon)
//   corona   a bright rim falling off as 1 / angle^2 out to a few radii (what the lens and the eye add round a source that
//            bright), in the sun's own colour
//   aureole  the air's forward scattering towards the sun (a narrow Mie lobe, g 0.96, on the Mie optical depth along the
//            view: the sky-view table carries only the wide g 0.8 lobe), wide and soft, strongest low in the sky where the
//            air is thickest and the light reddest: the glow that fills the sky round the sun at dusk
// `r` = the disc's angular radius. The 24 h cycle's moon takes the same aureole (its own light) when it is the sky's second
// light; at night the moon's disc (moonDisc) gets a soft halo of its own.
// (the fields after the frame's uint64 passed one by one: the moonTexture gotcha)
float3 sunLook001(AtmosphereFrame a, float3 dir, float pixelAngle, uint sunDisc, float sunTanRadius, float3 moonDirection, float3 moonLight) {
  float3 radiance = 0.0;
  const float3 air = transmittanceToTop(a, a.viewHeight, dir.y);
  const float mieDepth = dot(a.mieScattering, 1.0 / 3.0) * a.mieScaleHeight / max(dir.y, 0.08);  // optical depth along the view
  if (sunDisc != 0 && a.sunDirection.y > -0.03) {
    const float c = dot(dir, a.sunDirection);
    const float angle = acos(clamp(c, -1.0, 1.0));
    const float r = sunTanRadius > 0.0 ? atan(sunTanRadius) : 0.00465;
    const float3 sunLight = a.sunIlluminance * air;
    // The disc: a white core (30 x the light: it saturates and blooms) darkening towards its rim (Eddington's limb darkening,
    // 1 - u (1 - mu), u 0.6, steepened so the rim reads as a warm edge instead of burning out with the core).
    const float u = saturate(angle / r);
    const float limb = 1.0 - 0.6 * (1.0 - sqrt(max(1.0 - u * u, 0.0)));
    const float disc = 1.0 - smoothstep(r - pixelAngle, r + pixelAngle, angle);
    radiance += sunLight * (2.0 + 28.0 * limb * limb * limb * limb) * disc;
    // The corona: 1 / angle^2 beyond the rim, held at the rim's own brightness.
    const float rim = r * 1.15;
    const float corona = angle > rim ? (rim * rim) / (angle * angle) : 1.0;
    radiance += sunLight * 1.2 * corona * (1.0 - disc * 0.85);
    // The aureole: the Mie lobe towards the sun, on the air's optical depth along the view.
    radiance += sunLight * mieDepth * phaseMie(c, 0.96) * 0.45 * (1.0 - disc);
  }
  if (dot(moonLight, 1.0) > 0.0 && moonDirection.y > -0.03) {
    const float cm = dot(dir, moonDirection);
    radiance += moonLight * air * mieDepth * phaseMie(cm, 0.96) * 0.45;
  }
  return radiance;
}

// Nuvens volumétricas (cloudsvol.hlsl CSMarch, once a frame at half resolution): the march at this pixel of the screen,
// rgb = radiance (raw), a = transmittance. (the sample in its own helper: the DXC gotcha)
float4 cloudVolAt(MeshFrame f, float2 uv) {
  const uint march = vk::RawBufferLoad<uint>(f.atmosphere + kVolMarchOffset);
  if (march == kNoTexture) return float4(0.0, 0.0, 0.0, 1.0);
  if((f.cloudFlags&32u)!=0)return cloud008Composite(f,uv,march);
  if(rdr2On(f))return rdr2Composite(f,uv,march);
  // A 3 x 3 Gaussian over the half-resolution march (the dithered march's grain smoothed away; a cloud has no edge sharper
  // than this).
  const float2 texel = vk::RawBufferLoad<float2>(f.atmosphere + kVolMarchSizeOffset);
  const float2 t = 1.0 / max(texel, 1.0);
  // Plain weights: an edge-preserving weight kept the half-resolution texels' steps and the march's grain along every edge
  // (blocky, speckled fringes, the user, 2026-11-03).
  float4 sum = 0.0;
  [unroll] for (int y = -1; y <= 1; ++y)
    [unroll] for (int x = -1; x <= 1; ++x) {
      const float w = (x == 0 ? 2.0 : 1.0) * (y == 0 ? 2.0 : 1.0);
      sum += gTextures[NonUniformResourceIndex(march)].SampleLevel(gSamplers[f.volumeSampler], uv + float2(x, y) * t, 0) * w;
    }
  return sum / 16.0;
}

// What shows where nothing was drawn: the sky (outdoors), the sun's disc by day, stars at night (or once the sun is
// down) and the moon's disc, the clouds over them.
// The direction the painting is read along (the user, 2026-11-05: "a imagem do jeito que eu coloquei", "não é esticada"): the game's
// 30 deg lens is a telephoto that showed the 360 x 180 panorama 2-3 x magnified; the painting alone is seen through a panorama
// viewer's lens (kPaintingLensDeg vertical, the screen's own width ratio), round the same centre of view, so it shows as the image
// shows in a panorama viewer: one image pixel about one screen pixel at 1440p, never stretched. Board, moon, clouds: the game's lens.
static const float kPaintingLensDeg = 60.0;
float3 paintingDirection(MeshFrame f, AtmosphereFrame a, float3 dir, out float lensScale) {
  const float3 c = skyDirection(f, a, f.screenSize * 0.5);
  const float3 top = skyDirection(f, a, float2(f.screenSize.x * 0.5, 0.0));
  const float3 side = skyDirection(f, a, float2(f.screenSize.x, f.screenSize.y * 0.5));
  const float3 upAxis = top / dot(top, c) - c, sideAxis = side / dot(side, c) - c;
  const float tanV = length(upAxis), tanH = length(sideAxis);
  const float3 onPlane = dir / max(dot(dir, c), 1e-4) - c;
  const float x = dot(onPlane, sideAxis) / (tanH * tanH), y = dot(onPlane, upAxis) / (tanV * tanV);
  const float tanW = tan(radians(kPaintingLensDeg) * 0.5);
  lensScale = tanW / max(tanV, 1e-4);
  return normalize(c + x * tanW * (tanH / tanV) * normalize(sideAxis) + y * tanW * normalize(upAxis));
}

// The moon's own glow (the user, 2026-11-05: "the moon has her own glow light"): the veil the eye sees round a bright light in the
// dark, CIE's disability glare (the Stiles-Holladay term, Vos 2003): L_veil = 10 E / theta^2, theta in degrees from the moon, E the
// illuminance the moon gives the eye: its phase's light (a crescent glows a hundredth of the full moon), through the air and
// through the cloud in front of it. Drawn outside the disc (the disc keeps its craters); by day the exposure leaves it unseen, as
// in the real world. Raw radiance, before the exposure (like the disc).
// `hidden` = how much of the sky at this pixel a cloud hides (1 - its transmittance): over the disc, where a cloud covers the moon,
// the glare lies over the cloud as it does over everything else; where the moon shows, its craters stay.
float3 moonGlare(MeshFrame f, AtmosphereFrame a, float3 dir, float hidden) {
  if (a.moonTexture == kNoTexture) return 0.0;
  const float3 moonDir = a.moonDirection;
  if (moonDir.y < -0.02) return 0.0;
  // The moon's light at the eye: the night key (preset maps) or the 24 h cycle's moon (stored at a tenth for the sky: x 10).
  const float3 moonLight = a.sunDisc == 0 ? a.sunIlluminance : atmoMoonLight(f.atmosphere) * 10.0;
  float3 e = moonLight * transmittanceToTop(a, a.viewHeight, max(moonDir.y, 0.0));
  if (dot(e, 1.0) <= 0.0) return 0.0;
  const float r = atan(max(a.moonTanRadius, 1e-4));
  // A cloud in front of the moon takes its glare away: the eye gets the light of the whole disc, so the cloud's transmittance is
  // averaged over five points of the disc on the screen (its centre and four at 0.6 of its radius).
  if (f.cloudFlags & kCloudVolumetric) {
    const float3 side = normalize(cross(moonDir, float3(0.0, 1.0, 0.0))), up = cross(side, moonDir);
    const float3 taps[5] = {moonDir, moonDir + side * (0.6 * r), moonDir - side * (0.6 * r), moonDir + up * (0.6 * r), moonDir - up * (0.6 * r)};
    float through = 0.0, count = 0.0;
    [unroll] for (uint k = 0; k < 5; ++k) {
      const float4 clip = mul(float4(f.cameraPosition + normalize(taps[k]) * 1000.0, 1.0), f.viewProjection);
      const float2 uv = clip.xy / max(clip.w, 1e-6) * 0.5 + 0.5;
      if (clip.w > 0.0 && all(uv >= 0.0) && all(uv <= 1.0)) through += saturate(cloudVolAt(f, uv).a), count += 1.0;
    }
    if (count > 0.0) e *= through / count;
  }
  const float angle = acos(clamp(dot(dir, moonDir), -1.0, 1.0));
  const float degreesOff = max(degrees(angle), degrees(r));
  // From just inside the disc's edge (the user, 2026-11-05: "black circles around the moon"): the art's dark outline at the rim and
  // any gap between the disc and its glow read as a black ring; the real full moon is bright to its limb.
  return e * (10.0 / (degreesOff * degreesOff)) * max(smoothstep(r * 0.86, r, angle), saturate(hidden));
}

// A cloud in front of the moon glows (the user, 2026-11-05: the moon's own light; a moonlit cloud is never a dark blot): the moon's
// light scattered forward by the cloud's droplets (Henyey-Greenstein, g 0.85), the share the cloud takes out of the beam (1 - its
// transmittance `cloudT`) reaching the eye as a diffuse glow (a thick cloud lets through 1 / (1 + 0.75 tau (1 - g)) of it). The
// saved cloud looks light their clouds by the sky's tenth of the moon; this is the rest of its light.
float3 moonThroughCloud(MeshFrame f, AtmosphereFrame a, float3 dir, float cloudT) {
  // (a map's own night preset lights its clouds with the moon as the key light already: nothing to add there)
  if (a.moonTexture == kNoTexture || cloudT >= 0.999 || a.sunDisc == 0) return 0.0;
  const float3 moonDir = a.moonDirection;
  if (moonDir.y < -0.02) return 0.0;
  const float3 moonLight = atmoMoonLight(f.atmosphere) * 9.0;  // the 24 h cycle's moon: its tenth is in the look already
  const float3 e = moonLight * transmittanceToTop(a, a.viewHeight, max(moonDir.y, 0.0));
  const float g = 0.85, c = dot(dir, moonDir);
  const float hg = (1.0 - g * g) / (4.0 * kPi * pow(max(1.0 + g * g - 2.0 * g * c, 1e-4), 1.5));
  // Thin cloud scatters the beam once, forward (the silver edges by the moon: tau e^-tau of it, by the phase); thick cloud scatters
  // it many times and lets out a diffuse glow, the same every way (its diffuse transmission 1 / (1 + 0.75 tau (1 - g)), less the
  // direct and the single-scattered parts, over pi).
  const float tau = -log(max(cloudT, 1e-4));
  const float single = tau * cloudT;
  const float diffuse = max(1.0 / (1.0 + 0.75 * tau * (1.0 - g)) - cloudT - single, 0.0);
  return e * (single * hg + diffuse / kPi);
}

// Sol 002 (2026-11-10; the user: "ou esse sol fica convincente ou eu paro", "eu quero novo", then of the first try, a physical
// white disc with a CIE veil: "isso não tem cara de sol, é só uma luz branca estourada ... não uma lua branca brilhante").
// A sun that reads as a sun on the display: its brightness is set against the display's white (1 / exposure), so its colour
// survives the tonemap instead of burning to white.
//   disc    compact, a hot yellow-white heart going to gold at the limb, reddening as it nears the horizon
//   aureole the air's forward scattering round it (physical, narrow Mie lobe), kept low
// Both lie behind the clouds (sunDisc002); the warm glow (sunGlare002; no rays: "cada vez mais cartoon") lie over everything, as glare does, and
// follow how much of the disc the clouds let through.
float3 sunTint002(AtmosphereFrame a) {
  const float3 air = transmittanceToTop(a, a.viewHeight, max(a.sunDirection.y, 0.0));
  return air / max(max(air.r, air.g), max(air.b, 1e-4));  // white overhead, orange to red at the horizon
}
float3 sunDisc002(MeshFrame f, AtmosphereFrame a, float3 dir, float pixelAngle) {
  if (a.sunDisc == 0 || a.sunDirection.y < -0.03) return 0.0;
  const float c = dot(dir, a.sunDirection);
  const float angle = acos(clamp(c, -1.0, 1.0));
  const float r = a.sunTanRadius > 0.0 ? atan(a.sunTanRadius) : 0.00465;
  const float white = 1.0 / max(f.exposure, 1e-9);
  const float edge = max(pixelAngle, r * 0.06);
  const float disc = 1.0 - smoothstep(r - edge, r + edge, angle);
  const float u = saturate(angle / r);
  const float mu = sqrt(max(1.0 - u * u, 0.0));
  const float3 heart = float3(1.0, 0.90, 0.58), limb = float3(1.0, 0.60, 0.18);
  float3 radiance = lerp(limb * 2.2, heart * 4.5, mu) * sunTint002(a) * white * disc;
  const float mieDepth = dot(a.mieScattering, 1.0 / 3.0) * a.mieScaleHeight / max(dir.y, 0.08);
  // The aureole is "kept low" by a ceiling against the display's white, like the disc and the glare (2026-12-01; the user: "Good
  // Looking is Gone", the sun a white ball a quarter of the screen wide with no rays). It was the one physical term of this sun:
  // on a bright low sun through the weather's haze it came to several times white at the rim and burned out the gold glow and the
  // rays around it. Below the ceiling it is what it always was.
  float3 aureole = a.sunIlluminance * transmittanceToTop(a, a.viewHeight, dir.y) * mieDepth * phaseMie(c, 0.96) * 0.2 * (1.0 - disc);
  const float aureoleLuma = dot(aureole, float3(0.2126, 0.7152, 0.0722)), aureoleCeiling = 0.30 * white;
  aureole *= aureoleCeiling / (aureoleLuma + aureoleCeiling);
  radiance += aureole;
  return radiance;
}
float3 sunGlare002(MeshFrame f, AtmosphereFrame a, float3 dir) {
  if (a.sunDisc == 0 || a.sunDirection.y < -0.03) return 0.0;
  const float3 sunDir = a.sunDirection;
  const float r = a.sunTanRadius > 0.0 ? atan(a.sunTanRadius) : 0.00465;
  const float3 side = normalize(cross(sunDir, float3(0.0, 1.0, 0.0))), up = cross(side, sunDir);
  float through = 1.0;
  if (f.cloudFlags & kCloudVolumetric) {
    const float3 taps[5] = {sunDir, sunDir + side * (0.6 * r), sunDir - side * (0.6 * r), sunDir + up * (0.6 * r), sunDir - up * (0.6 * r)};
    float sum = 0.0, count = 0.0;
    [unroll] for (uint k = 0; k < 5; ++k) {
      const float4 clip = mul(float4(f.cameraPosition + normalize(taps[k]) * 1000.0, 1.0), f.viewProjection);
      const float2 uv = clip.xy / max(clip.w, 1e-6) * 0.5 + 0.5;
      if (clip.w > 0.0 && all(uv >= 0.0) && all(uv <= 1.0)) sum += saturate(cloudVolAt(f, uv).a), count += 1.0;
    }
    if (count > 0.0) through = sum / count;
  }
  const float angle = acos(clamp(dot(dir, sunDir), -1.0, 1.0));
  const float beyond = max(angle - r, 0.0) / r;                      // radii beyond the rim
  const float glow = 0.70 * exp(-beyond / 1.0) + 0.09 * exp(-beyond / 4.0);
  const float3 gold = float3(1.0, 0.68, 0.28) * sunTint002(a);
  const float low = smoothstep(-0.03, 0.03, sunDir.y);
  // Rays: twelve fine and six broad, fading within a few radii (the user, 2026-11-10, of the capture with them: "foi esse que eu pedi").
  const float phi = atan2(dot(dir, up), dot(dir, side));
  const float rays = (pow(abs(cos(phi * 6.0)), 40.0) * 0.6 + pow(abs(cos(phi * 3.0 + 0.5)), 14.0) * 0.4) * 0.16 * exp(-beyond / 3.5) * step(r, angle);
  return gold * (glow + rays) * through * low * a.skyScale / max(f.exposure, 1e-9);
}
// The sky round the sun held under the display's white (2026-12-01; the user, a picture of the 09:52 winter sun, a pale disc lost in
// a sky burned white from edge to edge: "ESSE SOL ESTA UMA BOSTA E VOCE VAI MELHORAR ELE AGORA A TODO CUSTO"). With the sun low the
// air and the clouds round it come to several times white, and on white the disc, the gold glow and the rays have nothing to show
// against. So the clear sky round the sun (never the disc, and never the clouds: held too they went grey, and the user allows no dark
// cloud) is soft-clipped to 0.6 x white, fully at the sun and fading with the angle from it (1 / e at 0.5 rad), its colour kept; far
// from the sun, and wherever the sky is already darker than that, nothing changes. The disc, the clouds and the glare come after it
// (skyBackground), so the gold and the rays read again.
float3 sunVeil002(MeshFrame f, AtmosphereFrame a, float3 dir, float3 radiance) {
  if (a.sunDisc == 0 || a.sunDirection.y < -0.03) return radiance;
  const float angle = acos(clamp(dot(dir, a.sunDirection), -1.0, 1.0));
  const float r = a.sunTanRadius > 0.0 ? atan(a.sunTanRadius) : 0.00465;
  const float w = exp(-angle / 0.5) * smoothstep(r, r * 1.6, angle) * smoothstep(-0.03, 0.03, a.sunDirection.y);
  const float ceiling = 0.6 * a.skyScale / max(f.exposure, 1e-9);
  const float luma = dot(radiance, float3(0.2126, 0.7152, 0.0722));
  const float held = ceiling * (1.0 - exp(-luma / ceiling));
  return radiance * lerp(1.0, held / max(luma, 1e-9), w);
}

// The night sky held under the board (the user, 2026-11-10: "coloca alguma máscara nesse céu, não existe esse brilho", "o céu brilha
// mais que um estádio e o jogo continua um breu"): the galaxy painting and the clouds over it darkened, the moon's veil and its glow
// through the clouds a fraction of the measured ones (they washed a third of the sky white).
static const float kNightSkyMask = 0.5, kNightCloudMask = 0.5, kMoonCloudGlow = 0.3, kMoonGlare = 0.15;
float3 skyBackground(MeshFrame f, uint2 pixel) {
  const AtmosphereFrame a = loadAtmosphere(f);
  const float3 dir = skyDirection(f, a, float2(pixel) + 0.5);
  const float3 clear = skyRadiance(a, dir);
  float3 radiance = clear * a.skyScale;
  if (dir.y > 0.0) {
    const float pixelAngle = length(skyDirection(f, a, float2(pixel) + float2(1.5, 0.5)) - dir);
    const uint sunLook = vk::RawBufferLoad<uint>(f.atmosphere + kSunLookOffset);
    // The sun's disc, seen through the air: the real 0.53 degrees across, or the panel's "Sol: cinema" size (sunTanRadius,
    // the moon's small disc: the real one is a dot the player never finds) with a soft corona around it; or look 001.
    const float c = dot(dir, a.sunDirection);
    if (sunLook == 2u) {
      radiance = sunVeil002(f, a, dir, radiance) + sunDisc002(f, a, dir, pixelAngle) * a.skyScale;  // the clear sky alone is held: never the clouds
    } else if (sunLook == 1u) {
      radiance += sunLook001(a, dir, pixelAngle, a.sunDisc, a.sunTanRadius, atmoMoonDirection(f.atmosphere), atmoMoonLight(f.atmosphere)) * a.skyScale;
    } else if (a.sunDisc != 0 && a.sunDirection.y > -0.02) {
      const float angle = acos(clamp(c, -1.0, 1.0));
      const float r = a.sunTanRadius > 0.0 ? atan(a.sunTanRadius) : 0.00465;
      const float3 sunLight = a.sunIlluminance * transmittanceToTop(a, a.viewHeight, dir.y);
      const float disc = 1.0 - smoothstep(r - pixelAngle, r + pixelAngle, angle);
      radiance += sunLight * 20.0 * disc;
      if (a.sunTanRadius > 0.0) radiance += sunLight * 0.06 * exp(-angle / (r * 2.5));
    }
    // The moon as a light in the air (always: physics, not a look): its aureole and the glow at its rim. At night the key light
    // is the moon (sunDisc 0: a.sunIlluminance is its light, a.sunDirection its disc since 2026-10-19); in the 24 h cycle it is
    // the sky's second light (moonIlluminance).
    float3 aureole = 0.0;  // kept apart: the Andromeda painting replaces the night sky, never the moon's own glow
    {
      const float3 moonLight = a.sunDisc == 0 ? a.sunIlluminance : atmoMoonLight(f.atmosphere);
      const float3 moonDir = a.moonTexture != kNoTexture ? atmoMoonDirection(f.atmosphere) : a.sunDirection;
      if (dot(moonLight, 1.0) > 0.0 && moonDir.y > -0.05)
        aureole = moonAureole(a, dir, moonDir, moonLight, a.moonTexture != kNoTexture ? a.moonTanRadius : 0.0) * a.skyScale;
      radiance += aureole;
    }
    // Stars, fixed to the sky: at night, or fading in as the sun goes down (the saved look in starLook; 4 = the real sky).
    const float night = max(a.stars, a.sunDisc != 0 ? 1.0 - smoothstep(-0.12, 0.02, a.sunDirection.y) : 0.0);
    // What lies beyond the air (the stars, the galaxy painting): the moon's disc hides it (moonDisc below).
    const float3 inFront = radiance;
    if (night > 0.0) {
      const float3 air = transmittanceToTop(a, a.viewHeight, dir.y);
      if (a.starLook == 4u || a.starLook == 5u) {
        // Under the bright "Luar: cinema" moon the sky would drown the catalogue's stars: they rise with the moon's light, at
        // most 6 x (the eye sees more stars than a camera metering a moonlit ground does).
        const float boost = a.sunDisc != 0 ? 1.0 : clamp(dot(a.sunIlluminance, float3(0.2126, 0.7152, 0.0722)) * 0.4, 1.0, 6.0);
        // Andromeda (look 5): the painting's own pixels on screen, nothing over or under it (the user, 2026-11-05: "sem nada em
        // cima"): no air, no stars of ours, no brightening: the tonemap undone (acesFilmicInverse) and the exposure divided out.
        if (a.starLook == 5u)
        {
          float lensScale;
          const float3 paintDir = paintingDirection(f, a, dir, lensScale);
          // The painting in place of the sky, the moon's glow (its aureole: physics, its own light in the air) kept over it.
          radiance = lerp(radiance, acesFilmicInverse(andromedaSky(f.atmosphere, paintDir, pixelAngle * lensScale) * kNightSkyMask) / max(f.exposure, 1e-6), night) + aureole * night;
        }
        else
          radiance += realStars(f.atmosphere, dir, pixelAngle) * night * boost * air * a.skyScale;
      } else {
        // The star looks were tuned against the dim moonlit sky of light mode 2; under a brighter moon ("Luar: cinema") the
        // sky would drown them, so they rise with the key light's strength, at most 12 x.
        const float starBoost = a.sunDisc != 0 ? 1.0 : clamp(dot(a.sunIlluminance, float3(0.2126, 0.7152, 0.0722)) * 0.6, 1.0, 12.0);
        radiance += starField(a.starLook, dir, pixelAngle) * night * starBoost * air;
      }
    }
    // The sky behind the clouds without the moon's disc: the veil below lends a cloud the painted sky's light, never the moon's
    // disc (it showed the moon through the clouds, in front of them).
    const float3 behindNoDisc = radiance;
    if (a.moonTexture != kNoTexture) {
      const float4 disc = moonDisc(dir, pixelAngle, a.moonDirection, a.moonTexture, a.moonTanRadius, a.moonGlow, a.linearSampler,
                                   transmittanceToTop(a, a.viewHeight, dir.y), vk::RawBufferLoad<float>(f.atmosphere + 444u),  // moonWhole
                                   a.sunDirection);
      radiance = inFront + (radiance - inFront) * (1.0 - disc.a) + disc.rgb;
    }
    float cloudHidden = 0.0;  // moonGlare: how much a cloud hides here
    // The clouds last, over the stars and the moon (a thin veil over the moon, a thick cloud hiding the stars): the volumetric
    // layer marched this frame (cloudsvol.hlsl), or the sheets' light, on the sky's own scale.
    if (f.cloudFlags & kCloudVolumetric) {
      const float4 cloud = cloudVolAt(f, (float2(pixel) + 0.5) / f.screenSize);
      // No dark clouds (the user, 2026-11-04: "HOW MANY TIME MUST I SAY NO DARK CLOUDS"): against the Andromeda painting at night the
      // moonlit cloud is near black, so it takes on part of the painted sky's light behind it (a veil, never a black blot).
      const float3 veil = a.starLook == 5u ? behindNoDisc * (1.0 - cloud.a) * 0.6 * night : 0.0;
      radiance = radiance * cloud.a + (max(cloud.rgb, veil) + moonThroughCloud(f, a, dir, saturate(cloud.a)) * kMoonCloudGlow) * lerp(1.0, kNightCloudMask, night);
      cloudHidden = 1.0 - saturate(cloud.a);
    } else {
      radiance = cloudsOverSky(f, a, f.cameraPosition, dir, clear * a.skyScale, radiance);
    }
    radiance += moonGlare(f, a, dir, cloudHidden) * kMoonGlare;
    if (vk::RawBufferLoad<uint>(f.atmosphere + kSunLookOffset) == 2u) radiance += sunGlare002(f, a, dir);
  } else if (a.starLook == 5u) {
    // Below the horizon at night: the ground out to the horizon lit by the galaxy's sky (Lambert on its irradiance, which
    // CSAmbient leaves in the w's of the ambient records 4..6), as the real ground under a bright night sky.
    const float3 galaxyUp = float3(vk::RawBufferLoad<float4>(a.ambient + 64u).w, vk::RawBufferLoad<float4>(a.ambient + 80u).w,
                                   vk::RawBufferLoad<float4>(a.ambient + 96u).w);
    radiance += a.groundAlbedo / kPi * galaxyUp * andromedaNight(a.stars, a.sunDisc, a.sunDirection.y) * a.skyScale;
  }
  return radiance * f.exposure;
}

#endif
