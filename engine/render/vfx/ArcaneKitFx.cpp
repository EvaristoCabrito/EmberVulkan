#include "render/vfx/ArcaneKitFx.h"

#include <algorithm>
#include <cmath>
#include <numbers>

#include <glm/gtc/matrix_transform.hpp>

#include "render/VfxGeometry.h"

namespace ember {

namespace {

constexpr float kPi = std::numbers::pi_v<float>;
constexpr float kTau = 2.0f * kPi;
constexpr glm::vec3 kUp{0.0f, 1.0f, 0.0f};
constexpr float kPull = 1.3f, kGroundPull = 0.7f;  // as the other effects: in front of the card, which is drawn 1.2 units nearer
constexpr glm::vec3 kLight{0.66f, 0.3f, 1.0f};
constexpr float kBody = 0.0f, kRunes = 1.0f, kTrail = 2.0f;  // ArcaneSurface's modes

float ease(float edge0, float edge1, float x) {
  const float t = std::clamp((x - edge0) / std::max(edge1 - edge0, 1e-5f), 0.0f, 1.0f);
  return t * t * (3.0f - 2.0f * t);
}
float easeOut(float edge0, float edge1, float x) {
  const float t = std::clamp((x - edge0) / std::max(edge1 - edge0, 1e-5f), 0.0f, 1.0f);
  return 1.0f - (1.0f - t) * (1.0f - t) * (1.0f - t);
}
float hash01(uint32_t seed, uint32_t i, uint32_t salt) {
  uint32_t h = seed ^ (i * 0x9e3779b9u) ^ (salt * 0x85ebca6bu);
  h ^= h >> 16, h *= 0x7feb352du, h ^= h >> 15, h *= 0x846ca68bu, h ^= h >> 16;
  return static_cast<float>(h & 0xFFFFFFu) / static_cast<float>(0x1000000u);
}
glm::vec3 pulled(glm::vec3 p, glm::vec3 eye, float by) {
  const glm::vec3 d = eye - p;
  const float len = glm::length(d);
  return len > by + 0.5f ? p + d * (by / len) : p;
}
float bodyHeight(float h) { return std::clamp(h > 0.0f ? h : 1.8f, 1.0f, 4.0f); }
glm::mat4 at(glm::vec3 p) { return glm::translate(glm::mat4(1.0f), p); }
glm::mat4 scaled(glm::vec3 p, glm::vec3 s) { return glm::translate(glm::mat4(1.0f), p) * glm::scale(glm::mat4(1.0f), s); }
// A frame at p whose +y points along `axis` (a ring or a band standing across a flight).
glm::mat4 facing(glm::vec3 p, glm::vec3 axis) {
  const glm::vec3 y = glm::normalize(axis);
  glm::vec3 x = glm::cross(y, std::abs(y.y) < 0.95f ? kUp : glm::vec3(1.0f, 0.0f, 0.0f));
  x = glm::normalize(x);
  const glm::vec3 z = glm::cross(x, y);
  glm::mat4 m(1.0f);
  m[0] = glm::vec4(x, 0.0f), m[1] = glm::vec4(y, 0.0f), m[2] = glm::vec4(z, 0.0f), m[3] = glm::vec4(p, 1.0f);
  return m;
}

// A band round the y axis (radius 1, y -0.5 .. 0.5), open at both ends: u round it, v from its top (0) to its foot (1).
const std::vector<VfxVertex>& bandGeometry() {
  static const std::vector<VfxVertex> g = [] {
    constexpr int around = 48, up = 4;
    auto v = [](int i, int j) {
      const float a = static_cast<float>(i) / around * kTau, y = static_cast<float>(j) / up;
      return VfxVertex{{std::cos(a), 0.5f - y, std::sin(a)}, static_cast<float>(i) / around, {std::cos(a), 0.0f, std::sin(a)}, y};
    };
    std::vector<VfxVertex> out;
    for (int i = 0; i < around; ++i)
      for (int j = 0; j < up; ++j) out.insert(out.end(), {v(i, j), v(i + 1, j), v(i, j + 1), v(i + 1, j), v(i + 1, j + 1), v(i, j + 1)});
    return out;
  }();
  return g;
}
// A round tube bent into a ring of radius 1 lying flat: u round the ring, v round the tube (0.5 on its outer edge).
const std::vector<VfxVertex>& ringGeometry() {
  static const std::vector<VfxVertex> g = [] {
    constexpr int around = 64, tube = 10;
    constexpr float r = 0.07f;
    auto v = [](int i, int j) {
      const float a = static_cast<float>(i) / around * kTau, b = static_cast<float>(j) / tube * kTau;
      const float radial = -std::cos(b);
      return VfxVertex{{(1.0f + r * radial) * std::cos(a), r * std::sin(b), (1.0f + r * radial) * std::sin(a)}, static_cast<float>(i) / around,
                       {radial * std::cos(a), std::sin(b), radial * std::sin(a)}, static_cast<float>(j) / tube};
    };
    std::vector<VfxVertex> out;
    for (int i = 0; i < around; ++i)
      for (int j = 0; j < tube; ++j) out.insert(out.end(), {v(i, j), v(i + 1, j), v(i, j + 1), v(i + 1, j), v(i + 1, j + 1), v(i, j + 1)});
    return out;
  }();
  return g;
}
// A round tube along +y from 0 to 1 (radius 1), a little thinner at both ends: u along it, v round it. A trail, a tether.
const std::vector<VfxVertex>& tubeGeometry() {
  static const std::vector<VfxVertex> g = [] {
    constexpr int along = 16, around = 10;
    auto v = [](int i, int j) {
      const float s = static_cast<float>(i) / along, a = static_cast<float>(j) / around * kTau, w = 0.35f + 0.65f * std::sin(kPi * s);
      return VfxVertex{{std::cos(a) * w, s, std::sin(a) * w}, s, {std::cos(a), 0.0f, std::sin(a)}, static_cast<float>(j) / around};
    };
    std::vector<VfxVertex> out;
    for (int i = 0; i < along; ++i)
      for (int j = 0; j < around; ++j) out.insert(out.end(), {v(i, j), v(i + 1, j), v(i, j + 1), v(i + 1, j), v(i + 1, j + 1), v(i, j + 1)});
    return out;
  }();
  return g;
}
const std::vector<VfxVertex>& sphereGeometry() {
  static const std::vector<VfxVertex> g = vfxgeo::sphere(1.0f, 28, 18);
  return g;
}
const std::vector<VfxVertex>& shardGeometry() {
  static const std::vector<VfxVertex> g = vfxgeo::octahedron(1.0f, 0);
  return g;
}

}  // namespace

// This frame's meshes and the one way a part is drawn.
struct ArcaneKitFx::Parts {
  VfxFrame& frame;
  glm::vec3 eye;
  uint32_t band = 0, ring = 0, tube = 0, sphere = 0, shard = 0;
  uint32_t bandCount = 0, ringCount = 0, tubeCount = 0, sphereCount = 0, shardCount = 0;

  void draw(uint32_t first, uint32_t count, const glm::mat4& model, float mode, float time, float intensity, float opacity, glm::vec2 repeats, float scroll, float seed,
            float distortion, float rim, float gone, glm::vec3 sight, bool fadeEnds = false) const {
    if (opacity <= 0.003f || gone >= 0.999f) return;
    VfxDraw d;
    d.gpu.model = model;
    d.gpu.params0 = {time, mode, intensity, opacity};
    d.gpu.params1 = {repeats.x, repeats.y, scroll, seed};
    d.gpu.color = {distortion, rim, std::clamp(gone, 0.0f, 1.0f), fadeEnds ? 1.0f : 0.0f};
    d.gpu.firstVertex = first;
    d.gpu.vertexCount = count;
    d.gpu.firstInstance = 0xFFFFFFFFu;
    d.gpu.material = static_cast<uint32_t>(VfxMaterial::ArcaneSurface);
    d.gpu.sightAt = sight;
    d.instances = 1;
    d.blend = VfxBlend::Additive;
    d.depthTest = true;
    frame.draws.push_back(d);
  }
  // A band of runes round `axis` at p: radius, how tall, which way and how fast it turns.
  void runes(glm::vec3 p, glm::vec3 axis, float radius, float tall, float turn, float t, float opacity, float gone, float seed, glm::vec3 sight) const {
    draw(band, bandCount, facing(p, axis) * glm::scale(glm::mat4(1.0f), {radius, tall, radius}), kRunes, t, 1.4f, opacity, {2.0f, 1.0f}, turn, seed, 0.0f, 0.0f, gone, sight);
  }
  // A wall of energy standing on `feet`: the smoke rising over it.
  void wall(glm::vec3 feet, float radius, float tall, float t, float intensity, float opacity, float gone, float seed, glm::vec3 sight) const {
    draw(band, bandCount, scaled(feet + kUp * (tall * 0.5f), {radius, tall, radius}), kBody, t, intensity, opacity, {3.0f, 2.0f}, -0.45f, seed, 0.14f, 0.0f, gone, sight);
  }
  // A shell of energy round p.
  void shell(glm::vec3 p, glm::vec3 radii, float t, float intensity, float opacity, float gone, float seed, glm::vec3 sight) const {
    draw(sphere, sphereCount, scaled(p, radii), kBody, t, intensity, opacity, {3.0f, 2.0f}, -0.25f, seed, 0.15f, 0.7f, gone, sight);
  }
  // A ring of energy round `axis` at p.
  void wave(glm::vec3 p, glm::vec3 axis, float radius, float thick, float t, float opacity, float gone, float seed, glm::vec3 sight) const {
    draw(ring, ringCount, facing(p, axis) * glm::scale(glm::mat4(1.0f), {radius, thick, radius}), kTrail, t, 1.6f, opacity, {4.0f, 1.0f}, 1.4f, seed, 0.06f, 0.0f, gone, sight);
  }
  // A trail of energy from a to b, its streaks running toward b.
  void trail(glm::vec3 a, glm::vec3 b, float thick, float t, float opacity, float gone, float seed, glm::vec3 sight) const {
    const glm::vec3 d = b - a;
    const float len = glm::length(d);
    if (len < 0.02f) return;
    draw(tube, tubeCount, facing(a, d) * glm::scale(glm::mat4(1.0f), {thick, len, thick}), kTrail, t, 1.5f, opacity, {std::max(1.0f, len * 0.6f), 1.0f}, 1.8f, seed, 0.08f, 0.0f, gone,
         sight, true);
  }
  // Shards flung from p: `count` of them, `age` seconds after they broke off, reaching `reach`.
  void shards(glm::vec3 p, int count, float age, float reach, float size, float lift, uint32_t seed, float t, glm::vec3 sight) const {
    if (age < 0.0f || age > 1.0f) return;
    const float travel = easeOut(0.0f, 0.9f, age);
    for (int i = 0; i < count; ++i) {
      const uint32_t n = static_cast<uint32_t>(i) + 40u;
      const float a = (static_cast<float>(i) + hash01(seed, n, 1)) / static_cast<float>(count) * kTau, speed = reach * (0.55f + 0.45f * hash01(seed, n, 2));
      const float up = (hash01(seed, n, 3) - 0.35f) * lift;
      const glm::vec3 q = p + glm::vec3(std::cos(a) * speed * travel, up * travel - 0.9f * age * age, std::sin(a) * speed * travel);
      const float s = size * (0.6f + 0.6f * hash01(seed, n, 4));
      const glm::vec3 axis = glm::normalize(glm::vec3(hash01(seed, n, 5) - 0.5f, 1.0f, hash01(seed, n, 6) - 0.5f));
      const glm::mat4 m = at(pulled(q, eye, kPull)) * glm::rotate(glm::mat4(1.0f), a + age * (5.0f + 6.0f * hash01(seed, n, 7)), axis) *
                          glm::scale(glm::mat4(1.0f), {s * 0.55f, s * 1.5f, s * 0.55f});
      draw(shard, shardCount, m, kBody, t, 1.5f, 1.0f, {1.5f, 1.5f}, -0.3f, static_cast<float>(i), 0.1f, 1.0f, ease(0.45f, 1.0f, age), sight);
    }
  }
};

bool ArcaneKitFx::handles(const std::string& kind) {
  static const char* kKinds[] = {"magicMissile", "magicMissileV2", "phantasmalForce", "phantasmalForce2", "fantomForce", "witchStitch", "arcaneReflection",
                                 "globeOfInvulnerability", "cloudOfDaggers", "sacrificeBond", "detonateSummon", "nightmare", "dispelMagic", "placeSwap", "warp", "arcaneBlade"};
  return std::any_of(std::begin(kKinds), std::end(kKinds), [&](const char* k) { return kind == k; });
}

int ArcaneKitFx::tier(const std::string& kind) {
  // world/Spells.cpp's tiers
  if (kind == "magicMissile" || kind == "magicMissileV2" || kind == "phantasmalForce" || kind == "placeSwap" || kind == "arcaneBlade") return 1;
  if (kind == "arcaneReflection" || kind == "dispelMagic" || kind == "warp") return 3;
  if (kind == "cloudOfDaggers" || kind == "nightmare") return 4;
  if (kind == "detonateSummon" || kind == "sacrificeBond" || kind == "globeOfInvulnerability") return 5;
  if (kind == "phantasmalForce2") return 6;
  return 0;  // the familiars' and the monsters': Força Fantasma, Costura da Bruxa
}

void ArcaneKitFx::cast(const std::string& kind, const Target& caster, const std::vector<Target>& targets, const std::vector<Target>& bodies, float radius, float start,
                       float release, float impact) {
  Effect e;
  e.caster = {caster.feet, bodyHeight(caster.height)};
  for (const Target& t : targets) e.targets.push_back({t.feet, bodyHeight(t.height)});
  for (const Target& t : bodies) e.bodies.push_back({t.feet, bodyHeight(t.height)});
  e.tier = tier(kind), e.scale = tierScale(e.tier), e.radius = radius;
  e.start = std::min(start, impact - 0.05f), e.release = std::clamp(release, e.start, impact), e.impact = impact;
  e.seed = 0xa5c1u + 7919u * ++serial_;
  if (kind == "magicMissile" || kind == "magicMissileV2") e.recipe = Recipe::Bolt, e.end = impact + 0.9f;
  else if (kind == "phantasmalForce" || kind == "phantasmalForce2" || kind == "fantomForce" || kind == "witchStitch") e.recipe = Recipe::Seize, e.end = impact + 0.7f;
  else if (kind == "sacrificeBond") e.recipe = Recipe::Bond, e.end = impact + 1.1f;
  else if (kind == "detonateSummon" || kind == "nightmare" || kind == "dispelMagic") e.recipe = Recipe::Blast, e.end = impact + 1.3f;
  else if (kind == "placeSwap") e.recipe = Recipe::Swap, e.end = impact + 1.0f;
  else if (kind == "warp") e.recipe = Recipe::Gate, e.end = impact + 1.1f;
  else if (kind == "arcaneBlade") e.recipe = Recipe::Blade, e.end = impact + 0.7f;
  else e.recipe = Recipe::Ward, e.end = impact + 1.0f;
  if ((e.recipe == Recipe::Bolt || e.recipe == Recipe::Seize || e.recipe == Recipe::Blade) && e.targets.empty()) return;
  if (e.recipe == Recipe::Swap && e.targets.size() < 2) return;
  effects_.push_back(std::move(e));
}

bool ArcaneKitFx::active(float now) const {
  return std::any_of(effects_.begin(), effects_.end(), [&](const Effect& e) { return e.end > now; });
}
float ArcaneKitFx::latestEnd() const {
  float end = -1.0f;
  for (const Effect& e : effects_) end = std::max(end, e.end);
  return end;
}

void ArcaneKitFx::build(float now, const Camera& camera, VfxFrame& frame, std::vector<VfxLight>& lights) {
  std::erase_if(effects_, [&](const Effect& e) { return e.end <= now; });
  if (effects_.empty()) return;
  Parts p{frame, camera.position};
  p.band = frame.addVertices(bandGeometry()), p.bandCount = static_cast<uint32_t>(bandGeometry().size());
  p.ring = frame.addVertices(ringGeometry()), p.ringCount = static_cast<uint32_t>(ringGeometry().size());
  p.tube = frame.addVertices(tubeGeometry()), p.tubeCount = static_cast<uint32_t>(tubeGeometry().size());
  p.sphere = frame.addVertices(sphereGeometry()), p.sphereCount = static_cast<uint32_t>(sphereGeometry().size());
  p.shard = frame.addVertices(shardGeometry()), p.shardCount = static_cast<uint32_t>(shardGeometry().size());
  for (const Effect& e : effects_) {
    if (now < e.start) continue;
    switch (e.recipe) {
      case Recipe::Bolt: bolt(e, now, p, lights); break;
      case Recipe::Seize: seize(e, now, p, lights); break;
      case Recipe::Ward:
      case Recipe::Bond: ward(e, now, p, lights); break;
      case Recipe::Blast: blast(e, now, p, lights); break;
      case Recipe::Swap: swap(e, now, p, lights); break;
      case Recipe::Gate: gate(e, now, p, lights); break;
      case Recipe::Blade: blade(e, now, p, lights); break;
    }
  }
}

// Míssil Mágico.
void ArcaneKitFx::bolt(const Effect& e, float now, const Parts& p, std::vector<VfxLight>& lights) const {
  const float s = e.scale, t = now - e.start, seed = hash01(e.seed, 0, 9) * 10.0f;
  const Target& foe = e.targets.front();
  const glm::vec3 chest = foe.feet + kUp * (foe.height * 0.55f);
  glm::vec3 way = chest - (e.caster.feet + kUp * (e.caster.height * 0.6f));
  const float dist = std::max(glm::length(way), 0.01f);
  way /= dist;
  const glm::vec3 hand = e.caster.feet + kUp * (e.caster.height * 0.6f) + way * std::min(0.55f, dist * 0.4f);
  const glm::vec3 sight = e.caster.feet;
  const float knot = 0.15f * s;
  if (now < e.release) {
    // the runes turn in front of the hand, the knot of energy grows inside them and stalls
    const float gather = ease(e.start, e.release, now);
    const glm::vec3 at0 = pulled(hand, p.eye, kPull);
    p.runes(at0, way, 0.36f * s * (1.25f - 0.25f * gather), 0.16f * s, 0.6f, t, 0.95f, 1.0f - ease(e.start, e.start + (e.release - e.start) * 0.5f, now), seed, sight);
    p.shell(at0, glm::vec3(knot * gather), t, 1.3f, 0.9f, 0.0f, seed, sight);
    lights.push_back({hand, kLight, 1.0f + 3.0f * gather * s, 2.2f});
    return;
  }
  const float age = now - e.impact;
  if (age < 0.0f) {
    // the flight: the knot, a tight spiral, the trail behind it
    const float f = (now - e.release) / std::max(e.impact - e.release, 1e-3f);
    const glm::vec3 side = glm::normalize(glm::cross(way, kUp) + glm::vec3(1e-4f, 0.0f, 0.0f)), over = glm::cross(side, way);
    const float turn = f * dist * 1.6f + seed, wide = 0.07f * s * std::sin(kPi * f);
    const glm::vec3 head = hand + (chest - hand) * f + (side * std::cos(turn) + over * std::sin(turn)) * wide;
    const glm::vec3 at0 = pulled(head, p.eye, kPull);
    const float tail = std::min(1.9f * s, glm::length(head - hand));
    p.trail(at0 - way * tail, at0 + way * (knot * 0.5f), knot * 0.9f, t, 0.95f, 0.0f, seed, sight);
    p.shell(at0, glm::vec3(knot * 0.9f, knot * 0.9f, knot * 0.9f), t, 1.6f, 1.0f, 0.0f, seed, sight);
    // the runes it left at the hand are eaten away
    p.runes(pulled(hand, p.eye, kPull), way, 0.36f * s * (1.0f + 0.5f * f), 0.16f * s, 0.6f, t, 0.9f, ease(e.release, e.release + 0.25f, now), seed, sight);
    lights.push_back({head, kLight, 4.0f * s, 2.4f});
    return;
  }
  // on the body: a ring of energy across the flight, a shell eaten away, shards
  const glm::vec3 at0 = pulled(chest, p.eye, kPull);
  p.wave(at0, way, (0.2f + 0.75f * easeOut(0.0f, 0.5f, age)) * s, 1.3f * s, t, 1.0f - ease(0.2f, 0.7f, age), ease(0.25f, 0.7f, age) * 0.8f, seed, foe.feet);
  p.shell(at0, glm::vec3((0.2f + 0.45f * easeOut(0.0f, 0.35f, age)) * s), t, 1.6f, 0.9f, ease(0.0f, 0.45f, age), seed + 1.0f, foe.feet);
  p.shards(chest, 5 + 2 * e.tier, age, 1.2f * s, 0.07f * s, foe.height * 0.8f, e.seed, t, foe.feet);
  lights.push_back({chest, kLight, 9.0f * s * (1.0f - ease(0.0f, 0.5f, age)), 2.6f});
}

// Força Fantasmagórica (I, II), Força Fantasma, Costura da Bruxa.
void ArcaneKitFx::seize(const Effect& e, float now, const Parts& p, std::vector<VfxLight>& lights) const {
  const float s = e.scale, t = now - e.start, seed = hash01(e.seed, 0, 9) * 10.0f;
  const Target& foe = e.targets.front();
  const float h = foe.height, k = std::clamp(h / 2.0f, 0.7f, 1.4f) * s;
  const glm::vec3 base = pulled(foe.feet, p.eye, kPull), chest = foe.feet + kUp * (h * 0.5f);
  const float gather = ease(e.start, e.impact, now), age = now - e.impact, after = std::max(age, 0.0f);
  const float lead = e.impact - e.start;
  // the runes: one closes under the foe, one over its head, turning against each other; on the beat both fall in to the chest
  for (int i = 0; i < 2; ++i) {
    const float side = i == 0 ? 1.0f : -1.0f;
    const float r = glm::mix(1.1f, 0.6f, gather) * k * (1.0f - 0.6f * ease(0.0f, 0.3f, after));
    const float y = glm::mix(i == 0 ? 0.14f : h * 1.08f, h * 0.5f, ease(0.0f, 0.3f, after));
    const float gone = age < 0.0f ? 1.0f - ease(e.start, e.start + lead * 0.45f, now) : ease(0.15f, 0.55f, age);
    p.runes(base + kUp * y, kUp, r, 0.24f * k, side * 0.5f, t, 0.95f, gone, seed + static_cast<float>(i), foe.feet);
  }
  // the wall of energy between them: it burns in, tightens, then folds in on the body and is gone
  {
    const float r = glm::mix(0.8f, 0.5f, gather) * k * (1.0f - 0.55f * ease(0.0f, 0.3f, after));
    const float gone = age < 0.0f ? 1.0f - 0.9f * ease(e.start + lead * 0.2f, e.impact, now) : 0.1f + 0.9f * ease(0.05f, 0.5f, age);
    p.wall(base, r, h * 1.05f, t, 1.1f + 1.2f * (1.0f - ease(0.0f, 0.3f, after)) * (age >= 0.0f ? 1.0f : 0.0f), 0.8f, gone, seed, foe.feet);
  }
  if (age >= 0.0f) {
    p.wave(pulled(chest, p.eye, kPull), kUp, (0.25f + 0.7f * easeOut(0.0f, 0.5f, age)) * k, 1.2f * k, t, 1.0f - ease(0.2f, 0.65f, age), ease(0.25f, 0.65f, age) * 0.8f, seed, foe.feet);
    p.shards(chest, 4 + 2 * e.tier, age, 1.0f * k, 0.065f * k, h * 0.7f, e.seed, t, foe.feet);
  }
  const float light = age < 0.0f ? 1.0f + 4.0f * gather : 9.0f * (1.0f - ease(0.0f, 0.5f, age));
  if (light > 0.01f) lights.push_back({chest, kLight, light * s, 2.6f * k});
}

// Reflexo Arcano, Globo de Invulnerabilidade (its cast), Nuvem de Adagas (what comes before the daggers); Elo de Sacrifício adds a
// trail of energy to every summon.
void ArcaneKitFx::ward(const Effect& e, float now, const Parts& p, std::vector<VfxLight>& lights) const {
  const float s = e.scale, t = now - e.start, seed = hash01(e.seed, 0, 9) * 10.0f;
  const float h = e.caster.height, k = std::clamp(h / 2.0f, 0.7f, 1.4f) * s;
  const glm::vec3 feet = e.caster.feet, chest = feet + kUp * (h * 0.5f);
  const float gather = ease(e.start, e.impact, now), age = now - e.impact, after = std::max(age, 0.0f);
  const float swell = 1.0f + 0.3f * easeOut(0.0f, 0.6f, after);
  const glm::vec3 centre = pulled(chest, p.eye, kPull);
  // the shell round the caster: it burns in, flares on the beat, and is eaten away
  p.shell(centre, glm::vec3(0.62f * k, h * 0.6f, 0.62f * k) * swell, t, 0.9f + 1.4f * (age >= 0.0f ? 1.0f - ease(0.0f, 0.35f, age) : 0.0f), 0.7f,
          age < 0.0f ? 1.0f - 0.85f * gather : 0.15f + 0.85f * ease(0.1f, 0.9f, age), seed, feet);
  // the runes at its waist, and a second band at its feet turning the other way
  for (int i = 0; i < 2; ++i) {
    const float side = i == 0 ? 1.0f : -1.0f;
    const float y = (i == 0 ? h * 0.5f : 0.16f) + (i == 0 ? h * 0.3f : 0.0f) * easeOut(0.0f, 0.7f, after);
    const float r = glm::mix(1.2f, 0.7f, gather) * k * (1.0f + (i == 0 ? 0.5f : 0.9f) * easeOut(0.0f, 0.7f, after));
    p.runes(pulled(feet + kUp * y, p.eye, kPull), kUp, r, 0.22f * k, side * 0.45f, t, 0.95f, age < 0.0f ? 1.0f - ease(e.start, e.start + (e.impact - e.start) * 0.5f, now) : ease(0.2f, 0.9f, age),
            seed + static_cast<float>(i), feet);
  }
  if (age >= 0.0f) p.wave(pulled(feet + kUp * 0.12f, p.eye, kGroundPull), kUp, (0.4f + 1.1f * easeOut(0.0f, 0.6f, age)) * k, 1.3f * k, t, 1.0f - ease(0.2f, 0.8f, age), ease(0.3f, 0.8f, age) * 0.8f, seed, feet);
  if (e.recipe == Recipe::Bond) {
    // the bond: a trail of energy from the caster to every summon once the shell stands, runes at each one's feet
    for (size_t i = 0; i < e.targets.size(); ++i) {
      const Target& summon = e.targets[i];
      const glm::vec3 to = summon.feet + kUp * (summon.height * 0.5f);
      const float reach = ease(e.start + (e.impact - e.start) * 0.3f, e.impact, now), fi = static_cast<float>(i);
      const float gone = age < 0.0f ? 0.0f : ease(0.3f, 1.0f, age);
      p.trail(pulled(chest, p.eye, kPull), pulled(chest + (to - chest) * reach, p.eye, kPull), 0.09f * s, t, 0.9f, gone, seed + fi, feet);
      p.runes(pulled(summon.feet + kUp * 0.16f, p.eye, kPull), kUp, 0.55f * k, 0.2f * k, 0.4f, t, 0.9f * reach, gone, seed + 2.0f + fi, summon.feet);
      if (age >= 0.0f) lights.push_back({to, kLight, 5.0f * s * (1.0f - ease(0.0f, 0.6f, age)), 2.2f});
    }
  }
  const float light = age < 0.0f ? 1.0f + 3.0f * gather : 8.0f * (1.0f - ease(0.0f, 0.6f, age));
  if (light > 0.01f) lights.push_back({chest, kLight, light * s, 2.8f * k});
}

// Detonar Invocação, Pesadelo, Dissipar Magia.
void ArcaneKitFx::blast(const Effect& e, float now, const Parts& p, std::vector<VfxLight>& lights) const {
  const float s = e.scale, t = now - e.start, seed = hash01(e.seed, 0, 9) * 10.0f;
  const Target& mid = e.targets.empty() ? e.caster : e.targets.front();
  const float R = std::max(e.radius, 1.2f);
  const glm::vec3 centre = mid.feet, heart = centre + kUp * (0.5f * s + 0.25f);
  const float gather = ease(e.start, e.impact, now), age = now - e.impact, after = std::max(age, 0.0f);
  const float spread = easeOut(0.0f, 0.45f, after);
  // the runes close in over the area, low over the ground; on the beat they run back out to its edge
  for (int i = 0; i < 2; ++i) {
    const float side = i == 0 ? 1.0f : -1.0f;
    const float r = age < 0.0f ? glm::mix(R, R * (i == 0 ? 0.55f : 0.3f), gather) : glm::mix(R * (i == 0 ? 0.55f : 0.3f), R, spread);
    p.runes(pulled(centre + kUp * (0.18f + 0.1f * static_cast<float>(i)), p.eye, kGroundPull), kUp, r, 0.26f * s, side * 0.3f, t, 0.9f,
            age < 0.0f ? 1.0f - ease(e.start, e.start + (e.impact - e.start) * 0.5f, now) : ease(0.3f, 1.0f, age), seed + static_cast<float>(i), centre);
  }
  // the energy swelling at the middle, then the shell running out to the edge and eaten away
  if (age < 0.0f) {
    const float r = (0.18f + 0.3f * gather) * s;
    p.shell(pulled(heart, p.eye, kPull), glm::vec3(r), t, 1.2f + 0.6f * gather, 0.9f, 1.0f - gather, seed, centre);
  } else {
    const float r = glm::mix(0.5f * s, R, spread);
    p.shell(heart, glm::vec3(r, r * 0.55f, r), t, 1.5f, 0.75f, ease(0.05f, 0.75f, age), seed, centre);
    for (int i = 0; i < 2; ++i) {
      const float a = age - 0.1f * static_cast<float>(i);
      if (a < 0.0f || a > 0.95f) continue;
      const float r2 = glm::mix(0.4f, R * (1.0f - 0.12f * static_cast<float>(i)), easeOut(0.0f, 0.55f, a));
      p.wave(pulled(centre + kUp * 0.12f, p.eye, kGroundPull), kUp, r2, 1.5f * s, t, 1.0f - ease(0.3f, 0.95f, a), ease(0.4f, 0.95f, a) * 0.8f, seed + static_cast<float>(i), centre);
    }
    p.shards(heart, 8 + 3 * e.tier, age, R * 0.85f, 0.08f * s, 1.6f * s, e.seed, t, centre);
    // every body the wave reaches flares as it passes
    for (size_t i = 0; i < e.bodies.size(); ++i) {
      const Target& b = e.bodies[i];
      const float reachAt = 0.45f * std::clamp(glm::length(b.feet - centre) / R, 0.0f, 1.0f), a = age - reachAt;
      if (a < 0.0f || a > 0.7f) continue;
      const glm::vec3 chest = b.feet + kUp * (b.height * 0.5f);
      const float k = std::clamp(b.height / 2.0f, 0.7f, 1.4f);
      p.wave(pulled(chest, p.eye, kPull), kUp, (0.25f + 0.5f * easeOut(0.0f, 0.5f, a)) * k, 1.1f * s, t, 1.0f - ease(0.2f, 0.7f, a), ease(0.3f, 0.7f, a) * 0.8f,
             seed + 3.0f + static_cast<float>(i), b.feet);
      lights.push_back({chest, kLight, 5.0f * s * (1.0f - ease(0.0f, 0.5f, a)), 2.2f});
    }
  }
  const float light = age < 0.0f ? 1.5f + 5.0f * gather : 13.0f * (1.0f - ease(0.0f, 0.6f, age)) + 2.0f * (1.0f - ease(0.6f, 1.3f, age));
  if (light > 0.01f) lights.push_back({heart, kLight, light * s, std::max(3.0f, R)});
}

// Troca de Lugar.
void ArcaneKitFx::swap(const Effect& e, float now, const Parts& p, std::vector<VfxLight>& lights) const {
  const float s = e.scale, t = now - e.start, seed = hash01(e.seed, 0, 9) * 10.0f;
  const float finish = e.impact + 0.42f;  // the bodies change places from the beat until then
  const float in = ease(e.start, e.impact, now), out = ease(finish, finish + 0.5f, now);
  glm::vec3 chests[2];
  for (int i = 0; i < 2; ++i) {
    const Target& b = e.targets[static_cast<size_t>(i)];
    const float k = std::clamp(b.height / 2.0f, 0.7f, 1.4f) * s, fi = static_cast<float>(i);
    const glm::vec3 base = pulled(b.feet, p.eye, kPull);
    chests[i] = b.feet + kUp * (b.height * 0.5f);
    p.wall(base, 0.55f * k, b.height * 1.05f, t, 1.2f, 0.8f, std::max(1.0f - in, out), seed + fi, b.feet);
    p.runes(base + kUp * 0.16f, kUp, 0.62f * k, 0.22f * k, i == 0 ? 0.5f : -0.5f, t, 0.95f, std::max(1.0f - in, out), seed + 2.0f + fi, b.feet);
    if (now >= finish) p.wave(pulled(b.feet + kUp * 0.12f, p.eye, kGroundPull), kUp, (0.4f + 0.8f * easeOut(finish, finish + 0.5f, now)) * k, 1.2f * k, t, 1.0f - out, out * 0.8f, seed + fi, b.feet);
    lights.push_back({chests[i], kLight, (2.0f + 5.0f * in) * (1.0f - out) * s, 2.4f});
  }
  // the trail joining them while they cross
  if (now >= e.impact - 0.1f && out < 1.0f) {
    const glm::vec3 a = pulled(chests[0], p.eye, kPull), b = pulled(chests[1], p.eye, kPull);
    p.trail(a, b, 0.1f * s, t, 0.9f * ease(e.impact - 0.1f, e.impact + 0.1f, now), out, seed, e.targets[0].feet);
    p.trail(b, a, 0.1f * s, t + 2.0f, 0.9f * ease(e.impact - 0.1f, e.impact + 0.1f, now), out, seed + 5.0f, e.targets[1].feet);
  }
}

// Portal.
void ArcaneKitFx::gate(const Effect& e, float now, const Parts& p, std::vector<VfxLight>& lights) const {
  const float s = e.scale, t = now - e.start, seed = hash01(e.seed, 0, 9) * 10.0f;
  const float open = easeOut(e.start, e.impact, now), close = ease(e.impact + 0.45f, e.end, now);
  const float gone = std::max(1.0f - ease(e.start, e.start + (e.impact - e.start) * 0.7f, now), close);
  const std::vector<Target> own{e.caster};
  const std::vector<Target>& spots = e.targets.empty() ? own : e.targets;
  for (size_t i = 0; i < spots.size(); ++i) {
    const Target& spot = spots[i];
    const float fi = static_cast<float>(i), r = 1.3f * s * (0.25f + 0.75f * open) * (1.0f - 0.5f * close);
    const glm::vec3 mid = spot.feet + kUp * (1.3f * s + 0.1f);
    glm::vec3 toEye = p.eye - mid;
    toEye.y = 0.0f;
    toEye = glm::dot(toEye, toEye) > 1e-6f ? glm::normalize(toEye) : glm::vec3(0.0f, 0.0f, 1.0f);
    const glm::vec3 at0 = pulled(mid, p.eye, kPull);
    // the lens of energy inside the gate, the ring round it, the runes turning round the ring
    p.draw(p.sphere, p.sphereCount, facing(at0, toEye) * glm::scale(glm::mat4(1.0f), {r * 0.94f, r * 0.1f, r * 0.94f}), kBody, t, 1.0f, 0.8f, {2.0f, 2.0f}, -0.35f, seed + fi, 0.22f, 0.3f,
           gone, spot.feet);
    p.wave(at0, toEye, r, 1.5f * s, t, 1.0f, gone * 0.9f, seed + fi, spot.feet);
    p.runes(at0, toEye, r * 1.14f, 0.2f * s, 0.35f, t, 0.9f, gone, seed + 2.0f + fi, spot.feet);
    if (now >= e.impact) p.shards(mid, 6, now - e.impact, 1.1f * s, 0.06f * s, 1.4f, e.seed + static_cast<uint32_t>(i), t, spot.feet);
    lights.push_back({mid, kLight, (2.0f + 6.0f * open) * (1.0f - close) * s, 3.0f});
  }
}

// Lâmina Arcana: the light on the blade before the blow.
void ArcaneKitFx::blade(const Effect& e, float now, const Parts& p, std::vector<VfxLight>& lights) const {
  const float s = e.scale, t = now - e.start, seed = hash01(e.seed, 0, 9) * 10.0f;
  const Target& foe = e.targets.front();
  const float h = e.caster.height, k = std::clamp(h / 2.0f, 0.7f, 1.4f) * s;
  glm::vec3 flat = foe.feet - e.caster.feet;
  flat.y = 0.0f;
  flat = glm::dot(flat, flat) > 1e-6f ? glm::normalize(flat) : glm::vec3(0.0f, 0.0f, 1.0f);
  const glm::vec3 along = glm::normalize(flat * 0.85f - kUp * 0.2f);
  const glm::vec3 hand = pulled(e.caster.feet + kUp * (h * 0.5f) + flat * (0.3f * k), p.eye, kPull);
  const float gather = ease(e.start, e.impact, now), age = now - e.impact, fade = ease(0.0f, 0.25f, std::max(age, 0.0f));
  // the runes round the weapon hand and the trail along the blade, growing as the blow comes
  p.runes(hand, along, 0.24f * k, 0.12f * k, 0.7f, t, 0.95f, std::max(1.0f - ease(e.start, e.start + (e.impact - e.start) * 0.5f, now), fade), seed, e.caster.feet);
  p.trail(hand, hand + along * (0.7f * k * (0.3f + 0.7f * gather)), 0.07f * k, t, 0.95f * gather, fade, seed, e.caster.feet);
  if (age >= 0.0f) {
    const glm::vec3 chest = foe.feet + kUp * (foe.height * 0.5f);
    p.wave(pulled(chest, p.eye, kPull), along, (0.15f + 0.45f * easeOut(0.0f, 0.4f, age)) * k, 1.1f * k, t, 1.0f - ease(0.15f, 0.55f, age), ease(0.2f, 0.55f, age) * 0.8f, seed, foe.feet);
    p.shards(chest, 5, age, 0.8f * k, 0.055f * k, foe.height * 0.5f, e.seed, t, foe.feet);
    lights.push_back({chest, kLight, 6.0f * s * (1.0f - ease(0.0f, 0.4f, age)), 2.2f});
  }
  lights.push_back({hand, kLight, (1.0f + 3.0f * gather) * (1.0f - fade) * s, 2.0f});
}

}  // namespace ember
