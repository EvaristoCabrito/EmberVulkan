#pragma once

// The effect runtime for Ember's spell effects (its three.js VFX classes, ported one by one: render/vfx/*). Each
// frame the effects fill a VfxFrame: object-space vertices (three.js geometries rebuilt in C++: VfxGeometry.h), per-
// instance matrices, and draws (a model matrix, a material = one of Ember's shaders ported to shaders/vfx.hlsl,
// its uniforms, blending and depth test). The renderer draws them over the finished scene with the flipbook effects
// (render/EffectDraw.h), every draw read by device address (vertex pulling, no vertex input state).
//
// Coordinates: world space (y up). Ember's effects work in Ember's frame (z up, one hex radius per unit; vfx/
// adapter.ts); vfxFromEmber() turns that frame into ours, so the ported code keeps Ember's own vectors.

#include <cstdint>
#include <vector>

#include <glm/glm.hpp>

namespace ember {

// Matches VfxVertex in shaders/vfx.hlsl (32 bytes).
struct VfxVertex {
  glm::vec3 position;  // object space
  float u;
  glm::vec3 normal;
  float v;
};
static_assert(sizeof(VfxVertex) == 32);

// The shaders an effect can draw with (shaders/vfx.hlsl kMaterial*), each one of Ember's materials.
enum class VfxMaterial : uint32_t {
  Basic = 0,           // three MeshBasicMaterial / LineBasicMaterial: colour x opacity
  MissileCore = 1,     // MagicMissileV2VFX BOLT_VERTEX + CORE_FRAGMENT
  MissileShell = 2,    // MagicMissileV2VFX BOLT_VERTEX + SHELL_FRAGMENT
  MissileTrail = 3,    // MagicMissileV2VFX TRAIL_VERTEX + TRAIL_FRAGMENT
  Standard = 4,        // three MeshStandardMaterial: lit by the scene (base colour, roughness, metalness) + emissive
  Flame = 5,           // OldFireBall flameMaterial (boiling fbm surface, heat colours; edge fade on the shell)
  ImpactParticle = 6,  // FireballImpactVFX particles (camera-facing quads: flipbook, procedural flame, smoke)
  ImpactFlash = 7,     // FireballImpactVFX flash (a camera-facing glow)
  BlessWave = 8,       // BlessVFX WAVE_VERTEX + WAVE_FRAGMENT (the rippling golden ring)
  SpriteSheet = 9,     // three Sprite + SpriteMaterial over a 4x4 fx sheet (ProceduralElementEmitter V2 layers)
  VenomSmoke = 10,     // CausticVenomVFX VENOM_SMOKE_VERTEX + VENOM_SMOKE_FRAGMENT (procedural smoke lobes)
  PfTendril = 11,      // PhantasmalForceVFX TENDRIL_VERTEX + TENDRIL_FRAGMENT (uv.x = aAlong)
  PfCore = 12,         // PhantasmalForceVFX CORE_VERTEX + CORE_FRAGMENT
  PfShell = 13,        // PhantasmalForceVFX SHELL_VERTEX + SHELL_FRAGMENT
  WebThread = 14,      // WebOfDreamsVFX THREAD_VERTEX + THREAD_FRAGMENT (u = aAlong; v packs aDelay and aPhase:
                       // v = delay + 2 x round(phase / 2pi x 1000))
  FlipbookParticle = 15,  // ThreeVfxSystem ParticleEmitter (camera-facing quads over a 4x4 sheet, uv turbulence)
  Holy = 16,              // ours (vfx/HolyLight): params0.y = 0 shaft, 1 ground glow, 2 motes (instanced quads), 3 tube, 4 ring
  Combat = 17,            // ours (vfx/CombatFx): params0.y = 0 streaks, 1 dust puffs (instanced quads), 2 energy sphere,
                          // 3 ground ring, 4 trail tube, 5 a blade's cut (sheet)
  IceStorm = 18,          // vfx/IceStorm: params0 = time, mode, intensity, opacity. Ours (02): 0 frosted floor (params1.x = cover),
                          // 1 snow, 6 ice dust (billboards), 2 wind bands, 3 crystals, 7 frost rings (instanced meshes, c = alpha,
                          // seed). Ember's Blizzard2D (01): 4 its floor, 5 its sprites (billboards, b.w = kind), over a sheet
  Weather = 20,          // world-space precipitation: analytic streaks, flakes and ground splashes
  FireVolume = 21,       // ours: a real 3D fire, the eye's ray walked through its volume. A camera-facing quad (corners at +-0.5);
                         // params0 = time, strength, height (a flame's), radius; params1 = origin (world), seed; color =
                         // turbulence, pull to the eye, body (0 flame, 1 ball, 2 burst), the burst's age; model[0] = the ball's tail
  GasVolume = 22,        // ours: poison gas, a real volume lit by the scene and cut by its depth (vfx/PoisonFx). A camera-facing quad
                         // (corners at +-0.5); params0 = time, thickness, a pool's depth, radius; params1 = origin (world), seed;
                         // color = body (0 pool, 1 puff, 2 cone, 3 stream), fade, glow; model[0] = the cone's / stream's way,
                         // model[1] = the gas's colour, model[2] = its glow's. Never among the cards (it samples the depth).
  Arcane = 23,           // ours: arcane energy (vfx/ArcaneFx): params0 = time, mode (0 the energy, 1 a thread, 2 a wisp), intensity,
                         // opacity; params1.x = seed. The energy reads the scene's colour behind it (it bends the world).
  ArcaneSurface = 24,    // ours: arcane energy on a real mesh's surface, out of the kit of grey textures (content/fx/arcane-kit,
                         // tools/scripts/fx/arcane_textures.py) read through the purple ramp: params0 = time, mode (0 a body of
                         // energy, 1 a band of runes: u round it, 2 a trail: u along it), intensity, opacity; params1 = the uv's
                         // repeats (x, y), the scroll, seed; color = distortion, rim light, eaten away (0..1), 1 = the trail fades
                         // at both ends. The renderer gives the draw the kit's texture.
  Darkness = 25,         // ours: darkness on real meshes (the user's brief of 2026-11-27). It covers the scene, never adds to it,
                         // whatever the draw's blend: black, read by its thin glowing rim. params0 = time, mode (0 a body, a closed
                         // mesh; 1 a tendril, a tube: u root to tip, v round it; 2 fragments, instanced facetted meshes: c = alpha,
                         // seed; 3 light theft, a shell: the scene behind it darker, greyer, pulled inward), the rim's light, opacity;
                         // params1 = the noise's repeats (x, y), how fast it creeps inward, seed; color = the rim's colour, a = eaten
                         // away (0 whole .. 1 gone: a tendril drawn back)
  Ember = 26,            // ours: the Ember element on real meshes (the user's spec of 2026-11-27; vfx/EmberFx): sparks, glowing threads
                         // and soot, no flames; dark red -> red -> salmon -> pale pink, never orange. params0 = time, mode (0 sparks,
                         // instanced ellipsoids: c = heat, alpha, seed; 1 a thread, a tube: u head to tail; 2 the swing's arc: u along
                         // it), the glow, opacity; params1 = (1) the glowing part of its length, repeats, seed, heat / (2) its life,
                         // repeats, seed, how far the blade has swept; color.a = a thread eaten away (0..1)
  Textured = 19,          // ours: a cooked mesh's own material (MeshScene::addEffect), lit by the scene like resolve.hlsl: texture =
                          // base colour, params1.xyz = normal, ORM, emissive (bindless indices as floats' bits, kNoTextureIndex =
                          // none), params1.w = emissive strength (display-relative, as Standard's); color = base factor + opacity;
                          // the instance colour scales colour and glow
};

// Per-instance data (three InstancedMesh matrices, or a particle's attributes). Matches VfxInstance in vfx.hlsl. For
// a mesh instance, c = three's instanceColor (rgb, w = 1 when set: it multiplies the material's colour).
struct VfxInstance {
  glm::mat4 matrix{1.0f};
  glm::vec4 a{0.0f}, b{0.0f}, c{0.0f};
};
static_assert(sizeof(VfxInstance) == 112);

enum class VfxBlend : uint32_t { Additive = 0, Alpha = 1 };

// Matches VfxDraw in shaders/vfx.hlsl (160 bytes).
struct VfxDrawGpu {
  glm::mat4 model;       // world from object
  glm::vec4 params0;     // material uniforms (vfx.hlsl says which)
  glm::vec4 params1;
  glm::vec4 color;       // rgb + a (Basic: colour, opacity; Standard: base colour, roughness)
  uint32_t firstVertex, vertexCount, firstInstance, material;  // firstInstance ~0u = no instance matrices
  glm::vec3 sightAt;     // where the fog of war is read
  uint32_t flags;
  uint32_t texture = 0xFFFFFFFFu;  // bindless texture array (an fx clip), or none
  uint32_t pad[3]{};
};
static_assert(sizeof(VfxDrawGpu) == 160);

struct VfxDraw {
  VfxDrawGpu gpu{};
  uint32_t instances = 1;
  VfxBlend blend = VfxBlend::Additive;
  bool depthTest = true;
  bool underCards = false;  // lies on the ground under the characters: drawn with the ground, before the cards (a sigil on the floor)
  // The far half of something circling a body (Nuvem de Adagas): drawn among the cards, right before the card standing at
  // cardAt, so that body covers it and the cards farther away stay under it (the user, 2026-10-22).
  bool behindCard = false;
  glm::vec3 cardAt{0.0f};
  // An opaque model (Textured): writes depth, so its own faces hide each other. Drawn in the cards' pass after the cards' colour
  // (still over every character, like any effect), or among them when behindCard.
  bool solid = false;
};

// One frame's effect geometry and draws.
struct VfxFrame {
  std::vector<VfxVertex> vertices;
  std::vector<VfxInstance> instances;  // per instance: a matrix applied before the draw's model, or particle attributes
  std::vector<VfxDraw> draws;

  void clear() {
    vertices.clear();
    instances.clear();
    draws.clear();
  }
  // Appends triangles (three per triangle, already expanded) and returns where they start.
  uint32_t addVertices(const std::vector<VfxVertex>& v) {
    const uint32_t first = static_cast<uint32_t>(vertices.size());
    vertices.insert(vertices.end(), v.begin(), v.end());
    return first;
  }
};

// A flipbook clip (an fx sheet cooked into the battle pack, one layer per 4x4 cell) as the shaders sample it: its
// texture array and how a cell's uv lands in the trimmed texture (vfx.hlsl cellToTexture: params1 = cell size and
// crop in pixels, color.xy = 1 / texture size).
struct VfxFlipbook {
  uint32_t texture = 0xFFFFFFFFu;
  float cellWidth = 1, cellHeight = 1;  // the clip's source frame (one atlas cell), pixels
  float cropX = 0, cropY = 0;           // where the trimmed picture starts in it
  float textureWidth = 1, textureHeight = 1;
  explicit operator bool() const { return texture != 0xFFFFFFFFu; }
};

// A light an effect gives off this frame: Ember's three.js PointLight (colour, intensity, distance), world space.
struct VfxLight {
  glm::vec3 at{0.0f};
  glm::vec3 color{1.0f};
  float intensity = 0.0f, distance = 3.0f;
};

// Ember's frame (z up, y toward the board's far side) -> world (y up): (x, y, z) -> (x, z, -y) (vfx/adapter.ts).
inline glm::vec3 vfxFromEmber(glm::vec3 e) { return {e.x, e.z, -e.y}; }
inline glm::vec3 vfxToEmber(glm::vec3 w) { return {w.x, -w.z, w.y}; }
inline glm::mat4 vfxEmberToWorld() {
  glm::mat4 m(1.0f);
  m[0] = {1, 0, 0, 0};   // x -> x
  m[1] = {0, 0, -1, 0};  // y -> -z
  m[2] = {0, 1, 0, 0};   // z -> y
  return m;
}

}  // namespace ember
