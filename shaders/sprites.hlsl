// 2D cards in the 3D scene: characters and decorations (photoreal 2D art, ARCHITECTURE §7.1). Each clip is
// a texture array (one layer per frame), straight alpha in sRGB BC7; colour is premultiplied after sampling
// and blended premultiplied, so edges never fringe.
//
// A card stands on its feet: either turning about the vertical axis to face the camera (units) or along a fixed
// axis (decorations stand square to the hex rows, as in Ember); by default it leans back with the camera's tilt so
// it projects upright anywhere on screen (Push.lean; panel "Cards"). Lit cards go through the lighting contract
// (lighting.hlsli) with Ember's card model as the baseline (src/units/spriteMaterial.ts): the shading
// normal faces out of the card tilted upward (y 0.55 against z 1), diffuse light wraps around (0.85), no
// specular, and a lit card never exceeds twice its painted colour. Painted flames glow (Ember's emit
// mask). Cards receive the sun's shadow from the ground and 3D pieces, but not from other cards (their
// shadow map holds the card itself, which would shadow itself; ARCHITECTURE §7.1).
#include "lighting.hlsli"

// Matches ember::SpriteInstance (render/SpriteDraw.h). 96 bytes.
struct SpriteInstance {
  float3 origin;
  float width;
  float height;
  uint textureIndex;
  uint layer;
  uint flags;      // 1 mirrored, 2 lit, 4 unit drawn nearer in depth, 128 normal map
  float2 uvScale;  // the trimmed picture's share of the texture (the rest is block padding)
  float2 right;    // horizontal axis (x, z); zero = face the camera
  float3 emitColor;
  float emitLevel;
  float3 emitAt;   // where the light sits (texture u, v); z, then emitScaleV: texture uv -> card heights
  float emitScaleV;
  uint normalTexture;  // flag 128: the art's normal map, same layout and layers (red right, green up, blue toward the viewer)
  uint pad0, pad1, pad2;
};

struct Push {
  float4x4 viewProjection;
  float3 cameraRight;
  uint samplerIndex;
  uint64_t instances;  // device address of SpriteInstance[]
  uint64_t frame;      // MeshFrame (camera, lights); 0 = no scene lighting
  float3 cameraForward;
  uint lean;           // bit 1: a card's up is the world's vertical projected onto the image plane (see VSMain);
                       // PSDepth: bit 4 skips the units' cards, bit 8 draws only them (Renderer: effects over units)
};
[[vk::push_constant]] Push push;

static const float kTilt = 0.55;      // Ember TILT
static const float kWrap = 0.85;      // Ember WRAP
static const float kMaxLit = 2.0;     // Ember MAX_LIT
static const float kCardSun = 0.8, kUnitFloor = 0.6, kDecorFloor = 0.3;  // see PSMain
static const float kUnitFront = 1.2;  // Ember UNIT_FRONT
#ifdef CARD_STANDING_DEPTH
static const float kUnitFrontNear = 0.25;  // a unit away from walls: just off the ground under its feet
#endif
static const float kGlowRadius = 0.1; // Ember GLOW_RADIUS

struct VSOut {
  float4 position : SV_Position;
  float2 uv : TEXCOORD0;
  nointerpolation uint instance : TEXCOORD1;
  float3 world : TEXCOORD2;
  float3 normal : TEXCOORD3;
};

SpriteInstance loadSprite(uint i) { return vk::RawBufferLoad<SpriteInstance>(push.instances + uint64_t(i) * 96); }

VSOut VSMain(uint vertex : SV_VertexID, uint instance : SV_InstanceID) {
  const float2 corners[6] = { float2(0, 0), float2(1, 0), float2(1, 1), float2(0, 0), float2(1, 1), float2(0, 1) };
  const SpriteInstance s = loadSprite(instance);
  const float2 c = corners[vertex];
  const float3 right = dot(s.right, s.right) > 0.0 ? float3(s.right.x, 0.0, s.right.y) : push.cameraRight;
  // A flat card (the 2D view) lies facing up with its top toward -z, the top of the screen. Otherwise, with
  // push.lean, the card's up is the world's vertical projected onto the image plane: the card leans back by the
  // camera's tilt with its feet in place, so it projects upright anywhere on screen (vertical cards converge
  // under a tilted camera: the user saw every decoration "crooked" at the screen's sides). Without it, vertical.
  const bool flat = (s.flags & 16u) != 0;
  float3 up = float3(0, 1, 0);
  if (flat) up = float3(0, 0, -1);
  else if ((push.lean & 1u) != 0) {
    const float3 v = float3(0, 1, 0) - push.cameraForward * push.cameraForward.y;
    if (dot(v, v) > 1e-6) up = normalize(v);
  }
  const float3 world = s.origin + right * ((c.x - 0.5) * s.width) + up * (c.y * s.height);
  // The card's facing (three.js: a plane turned by yaw faces (sin yaw, 0, cos yaw)), tilted upward.
  const float3 facing = float3(-right.z, 0.0, right.x);
  VSOut o;
  o.position = mul(float4(world, 1.0), push.viewProjection);  // -Zpr: glm's column-major matrix reads as its transpose
  if ((s.flags & 4u) && push.frame != 0) {
    // A unit stands in front of everything behind its feet: the whole card takes the depth of its feet (the card's bottom
    // middle) slid toward the camera along its line of sight, so a wall beside or behind it never cuts into the figure (the
    // user, 2026-10-21: a character "melting with the walls"); only what stands nearer than its feet covers it. Each pixel
    // stays where it was (the depth alone changes).
    const float3 eye = loadFrame(push.frame).cameraPosition;
    const float3 d = s.origin - eye;
#ifdef CARD_STANDING_DEPTH
    // Every map but the Inn's: a unit with no architecture wall beside it (flag 32, MapStage) slides only kUnitFrontNear, so a tree or
    // a prop standing nearer the camera than its feet covers it (the user, 2026-10-30: "he should be fully behind the tree").
    const float front = (s.flags & 32u) ? kUnitFrontNear : kUnitFront;
    const float4 feet = mul(float4(eye + d * (1.0 - min(front / max(length(d), 1e-3), 0.9)), 1.0), push.viewProjection);
#else
    const float4 feet = mul(float4(eye + d * (1.0 - min(kUnitFront / max(length(d), 1e-3), 0.9)), 1.0), push.viewProjection);
#endif
    o.position.z = feet.z / feet.w * o.position.w;
  }
#ifdef CARD_STANDING_DEPTH
  // Every map but the Inn's (sprites_standing.VSMain, Renderer::useStandingCards): a leaning card takes the depth of the card
  // standing upright at its feet, row for row, so the ground behind its feet never cuts into it (the user, 2026-10-29: the city's
  // huts full of holes with the camera nearly vertical, where the leaning card lies almost flat over the ground's relief). Each pixel
  // stays where it was (the depth alone changes).
  else if (!flat && (push.lean & 1u) != 0) {
    const float4 standing = mul(float4(s.origin + right * ((c.x - 0.5) * s.width) + float3(0, c.y * s.height, 0), 1.0), push.viewProjection);
    o.position.z = standing.z / max(standing.w, 1e-4) * o.position.w;
  }
#endif
  // A card standing on never-seen ground is not drawn: even black, its outline over lit ground would show (R7).
  if (push.frame != 0 && neverSeen(loadFrame(push.frame), s.origin)) o.position = float4(0, 0, -1, 1);
  const float u = (s.flags & 1u) ? 1.0 - c.x : c.x;
  o.uv = float2(u, 1.0 - c.y) * s.uvScale;
  o.instance = instance;
  o.world = world;
  o.normal = flat ? float3(0.0, 1.0, 0.0) : normalize(facing + float3(0.0, kTilt, 0.0));
  return o;
}

float4 PSMain(VSOut i) : SV_Target0 {
  const SpriteInstance s = loadSprite(i.instance);
  float4 c = gTextureArrays[NonUniformResourceIndex(s.textureIndex)].Sample(gSamplers[push.samplerIndex], float3(i.uv, s.layer));
#ifdef CARD_STANDING_DEPTH
  c *= 1.0 - float((s.flags >> 24) & 255u) / 255.0;  // a fallen unit fading out (MapStage kSpriteFadeShift: flags bits 24..31, how far)
#endif
  // A decoration whose art runs off its picture (a burning house's smoke cut by the image's top and sides) showed the cut as a hard
  // straight edge across the sky (the user, 2026-11-05: "THIS IS A VISUAL GLITCH"): its top and sides fade out over the last few
  // percent of the card. Units, and every card's bottom (where feet stand), unchanged.
  if ((s.flags & 4u) == 0u) {
    const float2 q = i.uv / max(s.uvScale, 1e-4);  // 0..1 across the card, y 0 at the top
    c *= smoothstep(0.0, 0.08, q.y) * smoothstep(0.0, 0.05, q.x) * smoothstep(0.0, 0.05, 1.0 - q.x);
  }
  clip(c.a - 1.0 / 255.0);
  if ((s.flags & (4u | 16u)) == 0u && push.frame != 0u) {
    if (ditherOccluded(i.world, i.position.xy, loadFrame(push.frame))) discard;
  }
  float3 color = c.rgb;
  if ((s.flags & 2u) && push.frame != 0) {
    const MeshFrame f = loadFrame(push.frame);
    float3 normal = i.normal;
    if ((s.flags & 128u) != 0u) {
      // The art's own normal map (the user, 2026-11-30, the Chain-Bound Penitent's Hydra sheets: "a normal map for us to try"):
      // the same layer at the same uv. It is stored as colour (BC7 sRGB), so the sampler's sRGB decode is undone first. Its flat
      // value (0, 0, 1) gives back the card's own tilted normal (Ember's card model above), so a flat area lights as before; the
      // map's right runs along the card's right (turned over on a mirrored card), its up along the world's up.
      const float3 e = gTextureArrays[NonUniformResourceIndex(s.normalTexture)].Sample(gSamplers[push.samplerIndex], float3(i.uv, s.layer)).rgb;
      const float3 enc = lerp(e * 12.92, 1.055 * pow(max(e, 0.0), 1.0 / 2.4) - 0.055, step(0.0031308, e));
      float3 n = enc * 2.0 - 1.0;
      if (s.flags & 1u) n.x = -n.x;
      const float3 right = dot(s.right, s.right) > 0.0 ? normalize(float3(s.right.x, 0.0, s.right.y)) : push.cameraRight;
      const float3 up = (s.flags & 16u) != 0u ? float3(0.0, 0.0, -1.0) : float3(0.0, 1.0, 0.0);
      const float3 t = n.x * right + n.y * up + max(n.z, 0.0) * i.normal;
      normal = dot(t, t) > 1e-6 ? normalize(t) : i.normal;
    }
    // The card is lit with its one tilted normal as always (so its overall light, the open sky's floors and MAX_LIT stay exactly
    // as with the normal maps off); the normal map then shapes that light as relief: the key light's wrapped diffuse on the map's
    // normal against the card's (the user, 2026-11-30: "NÃO VEJO a mínima diferença com normal maps on ou off": the floors held
    // every pixel at the same light). A key light behind the card is taken as from its front (a painting has no back).
    float relief = 1.0;
    if ((s.flags & 128u) != 0u) {
      float3 key = f.sunDirection;
      const float behind = dot(key, i.normal);
      if (behind < 0.0) key -= 2.0 * behind * i.normal;
      // plain Lambert here, not the card's wrap (0.85 left a face turned 45 degrees only 16 % darker: no visible change)
      const float flatShade = saturate(dot(i.normal, key));
      const float mapShade = saturate(dot(normal, key));
      relief = mapShade / max(flatShade, 0.2);
    }
    Surface surface = defaultSurface(i.world, i.normal, c.rgb);
    surface.wrap = kWrap;
    surface.specular = 0.0;
    // A card is a painting, not a body: the sun or the moon behind it (they cross the sky ahead of the camera) left every figure a
    // black cut-out, at noon as at night (the user, 2026-11-10: "breu total em pleno sol do meio dia", "eu não quero sombra total em
    // tudo"). Under the open sky a card takes at least kCardSun of the key light whatever its facing, and never falls under
    // kUnitFloor / kDecorFloor of its own painted colour (tinted a little by the light). Rooms and the underground keep their dark.
    const bool openSky = f.atmosphere != 0 && probesAddress(f) == 0;
    if (openSky) surface.minSunDiffuse = kCardSun;
    // Shadows from the ground and 3D pieces, not from the cards' own map (a flat card would shadow itself).
    surface.receivesCardShadow = 0.0;
    surface.twoSidedLocal = 1.0;  // 2.75D cards receive dynamic 3D scene light from any angle
    // The whole card takes the fog of war where it stands (Ember's DecorLayer.shade).
    const Sight sight = tacticalSight(f, s.origin);
    if (f.debugView == kDebugFog) return float4(float3(1.0 - sight.color, sight.local, 1.0) * c.a, c.a);
    if (f.debugView == kDebugFogStates) return float4(fogStateColor(fogAlpha(f, s.origin)) * c.a, c.a);
    // Ember's MAX_LIT, on the sun and sky and on the local lights each: by day the sun alone brought a card near the cap and a
    // caster's own light could add nothing (the user, 2026-10-18: Malrec's blue casting light "não mudou nada").
    // The local share is capped on its brightness, not per channel, so a coloured light can tint the figure (a blue light on a grey
    // robe could add only 2x the robe's little blue).
    float3 local;
    const float3 base = shadeInSightSplit(f, surface, sight, local);
    const float3 kLuma = float3(0.2126, 0.7152, 0.0722);
    const float localCap = dot(c.rgb, kLuma) * kMaxLit * f.litCap, localLuma = dot(local, kLuma);
    color = min(base, c.rgb * kMaxLit * f.litCap) + local * (localLuma > localCap ? localCap / max(localLuma, 1e-6) : 1.0);
    if (openSky) color = max(color, c.rgb * ((s.flags & 4u) ? kUnitFloor : kDecorFloor) * lerp(float3(1.0, 1.0, 1.0), f.sunColor, 0.3));
    color *= relief;  // the normal map's relief (1 without one)
    if (s.emitLevel > 0.0) {
      // Ember's flame mask: bright, saturated pixels close to the light's colour glow, and so does the lit
      // glass just around where the light sits on the card.
      // A unit painted as glowing (emitAt.z < 0: the Cobalt Blue Deer): its whole body glows, antlers and white coat alike (the
      // user, 2026-10-18: "o corpo dele tem que brilhar"); only its dark pixels (eyes, hooves' shade) stay unlit. No glass.
      const bool unitGlow = s.emitAt.z < 0.0;
      const float3 lo = float3(0.45, 0.4, 0.9), hi = float3(0.8, 0.7, 0.97);
      const float eMax = max(c.r, max(c.g, c.b));
      const float eSat = (eMax - min(c.r, min(c.g, c.b))) / max(eMax, 1e-4);
      const float eSim = dot(normalize(c.rgb + 1e-4), normalize(s.emitColor));
      float mask = unitGlow ? smoothstep(0.15, 0.45, eMax)
                            : smoothstep(lo.x, hi.x, eMax) * smoothstep(lo.y, hi.y, eSat) * smoothstep(lo.z, hi.z, eSim);
      if (!unitGlow) {
        const float near = 1.0 - smoothstep(kGlowRadius * 0.6, kGlowRadius, length((i.uv - s.emitAt.xy) * float2(s.emitAt.z, s.emitScaleV)));
        mask = max(mask, smoothstep(0.12, 0.4, eMax) * smoothstep(0.08, 0.3, eSat) * smoothstep(0.75, 0.9, eSim) * near * 0.75);
      }
      color += c.rgb * mask * s.emitLevel * f.exposure;
    }
    color = applyVolume(f, fogged(f, color, sight), i.world);
  }
  return float4(color * c.a, c.a);
}

// The cards' depth, written after every card is drawn (so it never changes how cards blend over each other):
// alpha-tested at half coverage like the card shadows. Passes after the cards (the fog bank, effects) then stop at
// a character instead of reaching the ground behind it: the fog of war behind a unit no longer paints over it.
// Writes no colour (premultiplied blend of zero). While spell effects play, the units' cards are left out here and
// written after the effects (push.lean bits 4 / 8), so every effect draws over the characters (the user, 2026-10-18).
float4 PSDepth(VSOut i) : SV_Target0 {
  const SpriteInstance s = loadSprite(i.instance);
  const bool unit = (s.flags & 4u) != 0;
  if (((push.lean & 4u) != 0 && unit) || ((push.lean & 8u) != 0 && !unit)) discard;
#ifdef CARD_STANDING_DEPTH
  const float a = gTextureArrays[NonUniformResourceIndex(s.textureIndex)].Sample(gSamplers[push.samplerIndex], float3(i.uv, s.layer)).a *
                  (1.0 - float((s.flags >> 24) & 255u) / 255.0);
#else
  const float a = gTextureArrays[NonUniformResourceIndex(s.textureIndex)].Sample(gSamplers[push.samplerIndex], float3(i.uv, s.layer)).a;
#endif
  clip(a - 0.5);
  return float4(0.0, 0.0, 0.0, 0.0);
}

// Cards in the sun's shadow (the card shadow map, redrawn every frame): alpha-tested at half coverage. A card
// that turns to face the camera (a unit) casts facing the sun instead, so moving the camera never moves its
// shadow (ARCHITECTURE §7.1); fixed cards cast as they stand.
struct ShadowOut {
  float4 position : SV_Position;
  float2 uv : TEXCOORD0;
  nointerpolation uint instance : TEXCOORD1;
};

ShadowOut VSShadow(uint vertex : SV_VertexID, uint instance : SV_InstanceID) {
  const float2 corners[6] = { float2(0, 0), float2(1, 0), float2(1, 1), float2(0, 0), float2(1, 1), float2(0, 1) };
  const SpriteInstance s = loadSprite(instance);
  const MeshFrame f = loadFrame(push.frame);
  const float2 c = corners[vertex];
  // push.lean bit 2: the spell light's pass (Renderer setLocalShadow): a camera-facing card turns to face that light instead.
  const bool local = (push.lean & 2u) != 0;
  float3 right = float3(s.right.x, 0.0, s.right.y);
  if (dot(s.right, s.right) == 0.0) {
    const float2 toward = local ? (f.localShadowPosition - s.origin).xz : f.sunDirection.xz;
    right = dot(toward, toward) > 1e-6 ? normalize(float3(toward.y, 0.0, -toward.x)) : float3(1, 0, 0);
  }
  const float3 world = s.origin + right * ((c.x - 0.5) * s.width) + ((s.flags & 16u) ? float3(0, 0, -1) : float3(0, 1, 0)) * (c.y * s.height);
  ShadowOut o;
  const float2 toLocal = (f.localShadowPosition - s.origin).xz;
  // Non-casters fall off the map; so does a card standing on never-seen ground (R7: it reveals nothing).
  const bool casts = (s.flags & 8u) && !neverSeen(f, s.origin) && (!local || dot(toLocal, toLocal) > 0.09);
  o.position = casts ? mul(float4(world, 1.0), local ? f.localShadowMatrix : f.shadowMatrix) : float4(0, 0, -1, 1);
  const float u = (s.flags & 1u) ? 1.0 - c.x : c.x;
  o.uv = float2(u, 1.0 - c.y) * s.uvScale;
  o.instance = instance;
  return o;
}

void PSShadow(ShadowOut i) {
  const SpriteInstance s = loadSprite(i.instance);
  const float a = gTextureArrays[NonUniformResourceIndex(s.textureIndex)].Sample(gSamplers[push.samplerIndex], float3(i.uv, s.layer)).a;
  clip(a - 0.5);
}
