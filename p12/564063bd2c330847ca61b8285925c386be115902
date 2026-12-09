// Nuvens volumétricas, look 006 (2026-12-08; the user: "nuvens volumétricas 3D com profundidade, eu não quero mais nuvens
// chapadas", "salvar como 006"): the lit march through the cloud layer whose density field lives in clouds.hlsli
// (cloudVolDensity: domes of Perlin-Worley over the game's own weather, on a layer that bends down to the horizon). Ray marched
// from the camera out to the horizon, lit by the sun (by night the moon: the frame's key light, and the 24 h cycle's second light)
// through the cloud: a cone of samples towards the light (dark cores, lit rims, one cloud shading the next), the powder darkening
// of the creases, two-lobed scattering repeated in octaves (silver linings against the light), the sky's own irradiance from
// above and the lit ground from below as the fill (bright crowns, dark flat bases), and the air between the eye and the cloud
// (far rows pale into the sky).
//   cloudVolMarch()  the lit layer along a ray: radiance (raw: before skyScale and exposure) and transmittance
// Needs the sky tables (atmosphere.hlsli); the density alone does not (clouds.hlsli: the shadows on the board read it).
#ifndef EMBER_CLOUDSVOL_HLSLI
#define EMBER_CLOUDSVOL_HLSLI

#include "atmosphere.hlsli"

static const float kCloudFar = 32000.0;   // the march's reach: past the layer's horizon
static const float kCloudHaze = 14000.0;  // the distance over which a cloud pales into the sky behind it

// A cone of directions round the light (unit vectors, fixed): the taps spread as they leave the sample, so the shade is soft.
static const float3 kCloudCone[6] = {float3(0.38, 0.92, -0.02), float3(-0.51, -0.04, -0.86), float3(-0.33, -0.95, 0.01),
                                     float3(0.09, -0.27, 0.96), float3(0.28, 0.42, -0.86),  float3(-0.17, 0.15, 0.97)};

// The cloud between `p` and the light: six taps along a widening cone, each longer than the last (the surface towards the light
// decides the shading), and one long tap for another cloud standing in the way.
float cloudVolLightDepth(CloudVolume v, float time, float3 p, float3 toLight) {
  const float layer = max(v.top - v.base, 1.0);
  const float first = layer / 14.0;
  float depth = 0.0, at = 0.0;
  [loop] for (int i = 0; i < 6; ++i) {
    const float segment = first * (1.0 + float(i) * 0.6);
    depth += cloudVolDensityLod(v, time, p + toLight * (at + segment * 0.5) + kCloudCone[i] * (segment * 0.35), true, 1.0) * segment;
    at += segment;
  }
  const float far = layer * 0.9;
  depth += cloudVolDensityLod(v, time, p + toLight * (at + far * 0.5), true, 1.0) * far * 0.5;
  return depth * cloudVolumeExtinction(v);
}

// The light scattered towards the eye after `lightDepth` of cloud: a forward and a backward lobe (the glow round the light, the
// brightening of the side that faces it), repeated in three octaves that reach deeper and scatter wider each time (light that
// has bounced inside the cloud: the lit side of a cumulus is white, never a thin bright edge on a black body).
// The forward lobe is look 005's strength towards the sun (0.6: 2.2 x the light there; at 0.75 it was 5.6 x and, this layer
// reaching the horizon, the clouds round a low sun burned out into one yellow blot; the user, 2026-12-08: "o sol não pode
// ficar assim nunca jamais").
float cloudVolScatter(float lightDepth, float cosTheta) {
  float sum = 0.0;
  float reach = 1.0, weight = 1.0, lobe = 1.0;
  [unroll] for (int o = 0; o < 3; ++o) {
    const float phase = lerp(phaseHG(cosTheta, 0.6 * lobe), phaseHG(cosTheta, -0.3 * lobe), 0.35);
    sum += weight * phase * exp(-lightDepth * reach);
    reach *= 0.45;
    weight *= 0.5;
    lobe *= 0.5;
  }
  return sum * 3.6;
}

// What is left of the sky's light after `depth` of cloud in its way (a shadow with a floor: light keeps arriving round a cloud).
float cloudVolSkyShade(float depth) { return 0.82 * exp(-depth) + 0.18 * exp(-0.2 * depth); }

struct CloudVolHit {
  float3 color;        // radiance (raw: the sky's scale, before exposure)
  float transmittance; // 1 = nothing in the way
  float depth;         // distance to the cloud's mean (0 = no cloud)
};

// Where the ray from `origin` (near the eye) along `dir` reaches the height `height` over the small world's ground.
float cloudShellHit(float3 origin, float3 dir, float height) {
  const float a = (1.0 - dir.y * dir.y) / (2.0 * kCloudPlanet), c = origin.y - height;
  if (a < 1e-9) return -c / max(dir.y, 1e-4);
  return (-dir.y + sqrt(max(dir.y * dir.y - 4.0 * a * c, 0.0))) / (2.0 * a);
}

// The lit layer along the ray from `origin` towards `dir`, at most `steps` samples (fewer for the reflection map).
// `clear` = the sky's radiance in `dir` on the sky's scale (what the far clouds pale into).
// `dither` (0..1): a fixed per-pixel offset of the first step (the same every frame, so nothing boils), which turns the march's
// slabs into fine grain the half-resolution upsample smooths; 0.5 for the reflection map.
CloudVolHit cloudVolMarch(MeshFrame f, AtmosphereFrame a, CloudVolume v, float3 origin, float3 dir, float3 clear, uint steps, float dither) {
  CloudVolHit none;
  none.color = 0.0;
  none.transmittance = 1.0;
  none.depth = 0.0;
  if (dir.y <= 0.004 || origin.y >= v.base) return none;
  // The curved layer: from its base to its top along this ray.
  const float t0 = cloudShellHit(origin, dir, v.base);
  const float t1 = min(cloudShellHit(origin, dir, v.top), kCloudFar);
  if (t1 <= t0) return none;
  const float3 sun = a.sunDirection;
  const float3 moon = atmoMoonDirection(f.atmosphere);
  const float3 moonLight = atmoMoonLight(f.atmosphere);
  const bool moonOn = dot(moonLight, 1.0) > 0.0 && moon.y > -0.1;
  // The lights on top of the layer (through the air above the board), fading as they set.
  const float3 sunOnTop = a.sunIlluminance * transmittanceToTop(a, a.viewHeight, sun.y) * saturate(sun.y * 8.0 + 0.2);
  const float3 moonOnTop = moonOn ? moonLight * transmittanceToTop(a, a.viewHeight, moon.y) * saturate(moon.y * 8.0 + 0.2) : 0.0;
  // Fill light: the sky from above (the raw up irradiance CSAmbient stored), the lit ground from below.
  const float3 skyUp = float3(vk::RawBufferLoad<float4>(a.ambient + 16).w, vk::RawBufferLoad<float4>(a.ambient + 32).w,
                              vk::RawBufferLoad<float4>(a.ambient + 48).w);
  const float3 sunOnGround = a.sunIlluminance * transmittanceToTop(a, a.viewHeight, sun.y) * saturate(sun.y);
  const float3 groundUp = a.groundAlbedo * (skyUp + sunOnGround);
  // The sky's light from the two sides: from the key light's side of the horizon and from the side away from it (at dawn and
  // dusk one side of every cloud is the warm one). Never more than one and a half times the sky from above: the sun's own
  // aureole is not the horizon's light.
  const float2 keySide = dot(sun.xz, sun.xz) > 1e-6 ? normalize(sun.xz) : float2(1.0, 0.0);
  const float3 sideA = normalize(float3(keySide.x * 0.96, 0.27, keySide.y * 0.96));
  const float3 sideB = normalize(float3(-keySide.x * 0.96, 0.27, -keySide.y * 0.96));
  const float3 skyA = min(skyRadiance(a, sideA) * a.skyScale * (kPi * 0.5), skyUp * 1.5);
  const float3 skyB = min(skyRadiance(a, sideB) * a.skyScale * (kPi * 0.5), skyUp * 1.5);
  const float cosSun = dot(dir, sun), cosMoon = dot(dir, moon);
  const float layer = max(v.top - v.base, 1.0);
  const float extinction = cloudVolumeExtinction(v);
  float3 light = 0.0;
  float transmittance = 1.0;
  float depthSum = 0.0, depthWeight = 0.0;
  // The step grows with the distance (a far cloud is small on screen), never shorter than a fortieth of the layer nor longer
  // than half of it; fixed per pixel (no jitter in time: nothing boils). Long strides through clear air (a cheap density test),
  // fine steps wherever there is cloud, back to strides after a run of empty samples.
  const float dtMin = layer / 40.0, dtMax = layer * 0.5;
  float t = t0 + clamp(t0 * 0.008, dtMin, dtMax) * dither;
  uint empty = 0;
  for (uint i = 0; i < steps && t < t1; ++i) {
    const float fine = clamp(t * 0.008, dtMin, dtMax) * (transmittance < 0.3 ? 2.0 : 1.0);
    if (empty >= 3) {
      // Clear air: a stride of three steps, tested (cheaply) in its middle and at its end. Any cloud in it and the stride is
      // walked in fine steps instead: a cloud is never entered with a long step (that drew every thin edge as a stack of
      // slabs: horizontal ripples and loose slices round each cloud; the user, 2026-12-08: "cheia de pedaços perdidos
      // impossíveis no meio").
      const float stride = min(fine * 3.0, t1 - t);
      if (cloudVolDensity(v, f.time, origin + dir * (t + stride * 0.5), true) <= 0.0 &&
          cloudVolDensity(v, f.time, origin + dir * (t + stride), true) <= 0.0) {
        t += stride;
        continue;
      }
      empty = 0;
    }
    const float dt = min(fine, t1 - t);
    const float3 p = origin + dir * (t + dt * 0.5);
    t += dt;
    const float density = cloudVolDensityLod(v, f.time, p, false, saturate((t - 3000.0) / 9000.0));
    if (density <= 0.001) {
      ++empty;
      continue;
    }
    empty = 0;
    {
      // Direct: the sun (and the moon) through the cloud between this point and the light, scattered towards the eye.
      const float sunDepth = cloudVolLightDepth(v, f.time, p, sun);
      float3 direct = sunOnTop * cloudVolScatter(sunDepth, cosSun);
      if (moonOn) direct += moonOnTop * cloudVolScatter(cloudVolLightDepth(v, f.time, p, moon), cosMoon);
      // The powder term (Schneider): a surface with little cloud behind it scatters less than a bulge does: the creases between
      // the billows darken, the bulges stay lit.
      const float powder = 1.0 - 0.55 * exp(-2.2 * (sunDepth + density * extinction * 18.0));
      // Fill (2026-12-08; the user, of the cloud under a sky with no sun on it: "nem volumétrica nem 3d", one flat grey mass):
      // the cloud's own body decides how much of each light reaches this point, so it has relief with no sun at all.
      //   from above: the sky's light diffusing down through the cloud over this point (not a shadow: a thick tower still lets a
      //     fifth through, a thin rim nearly all), so a base is dark under its towers and bright towards its rims;
      //   from the two sides: the horizon's light, barred by the cloud beside this point (a bulge is lit, a crease is not);
      //   from below: the lit ground, barred by the cloud under this point.
      const float3 up = float3(0.0, 1.0, 0.0);
      const float upDepth = (cloudVolDensityLod(v, f.time, p + up * (layer * 0.125), true, 1.0) * 0.25 +
                             cloudVolDensityLod(v, f.time, p + up * (layer * 0.625), true, 1.0) * 0.75) * layer * extinction;
      const float fromAbove = 1.0 / (1.0 + 0.25 * upDepth);
      const float reach = layer / 3.0;
      const float fromA = cloudVolSkyShade(cloudVolDensityLod(v, f.time, p + sideA * (reach * 0.5), true, 1.0) * reach * extinction);
      const float fromB = cloudVolSkyShade(cloudVolDensityLod(v, f.time, p + sideB * (reach * 0.5), true, 1.0) * reach * extinction);
      const float fromBelow = cloudVolSkyShade(cloudVolDensityLod(v, f.time, p - up * (layer * 0.125), true, 1.0) * layer * 0.25 * extinction);
      const float3 fill = (skyUp * (0.90 * fromAbove) + skyA * (0.30 * fromA) + skyB * (0.24 * fromB) + groundUp * (0.40 * fromBelow)) * 0.72;
      // The material: water scatters nearly all it gets (ash rain's black is the shared tint: atmosphere.hlsli cloudAshAmount).
      const float albedo = lerp(0.96, 0.86, v.gray);
      const float3 radiance = (direct * powder + fill / kPi) * albedo;
      // The slab, energy-conserving (Hillaire's analytic integration).
      const float slab = exp(-density * extinction * dt);
      light += transmittance * (radiance - radiance * slab);
      depthSum += t * transmittance * (1.0 - slab);
      depthWeight += transmittance * (1.0 - slab);
      transmittance *= slab;
      if (transmittance < 0.01) break;
    }
  }
  CloudVolHit hit;
  hit.transmittance = transmittance;
  hit.depth = depthWeight > 0.0 ? depthSum / depthWeight : 0.0;
  // The air between: a far cloud takes the sky's own colour there, like everything far away (a cloud 2500 units off keeps 84 %
  // of its contrast, one at 10000 half, one at 25000 a sixth: each row paler than the one in front of it).
  const float haze = depthWeight > 0.0 ? 1.0 - exp(-hit.depth / kCloudHaze) : 0.0;
  const float covered = 1.0 - transmittance;
  hit.color = lerp(light, clear * covered, haze);
  // The last sliver over the horizon line fades (the ray there runs along the layer for its whole reach).
  const float horizon = smoothstep(0.004, 0.02, dir.y);
  hit.color *= horizon;
  hit.transmittance = lerp(1.0, hit.transmittance, horizon);
  return hit;
}

#endif
