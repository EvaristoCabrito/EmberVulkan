#include "render/vfx/ConjurerFx.h"

#include <algorithm>
#include <cmath>
#include <numbers>

#include <glm/gtc/matrix_transform.hpp>

#include "render/VfxGeometry.h"
#include "render/vfx/ArcaneKitParts.h"
#include "render/vfx/ThreeMath.h"

namespace ember {

namespace {

constexpr float kPi = std::numbers::pi_v<float>;
constexpr float kTau = 2.0f * kPi;
constexpr glm::vec3 kUp{0.0f, 1.0f, 0.0f};
constexpr float kPull = 1.3f, kGroundPull = 0.7f;  // as CombatFx / TurnUndead: in front of the card, which is drawn 1.2 units nearer
constexpr float kHex = 1.7320508f;
constexpr float kRingUnderFeet = 0.6f;  // a ring this near its unit's feet height lies on the ground
constexpr float kModeStreak = 0.0f, kModePuff = 1.0f, kModeEnergy = 2.0f, kModeRing = 3.0f, kModeTrail = 4.0f;  // Combat material
constexpr float kHolyShaft = 0.0f, kHolyPool = 1.0f, kHolyMote = 2.0f, kHolyTube = 3.0f, kHolyLine = 4.0f;   // Holy material
constexpr float kSwapLead = 0.3f, kLanceLead = 0.3f, kMirrorLead = 0.5f, kDetonateLead = 0.6f, kBondLead = 0.5f, kNightmareLead = 0.6f, kEmpowerLead = 0.5f;
constexpr float kDetonateSpread = 0.3f, kNightmareSpread = 0.45f;

constexpr glm::vec3 kViolet{0.62f, 0.42f, 1.0f}, kCore{0.92f, 0.86f, 1.0f}, kIndigo{0.34f, 0.2f, 0.72f}, kBone{0.93f, 0.9f, 0.8f};
constexpr glm::vec3 kResonanceAmber{1.0f, 0.57f, 0.12f}, kResonanceCore{1.0f, 0.86f, 0.48f};
constexpr glm::vec3 kShadow{0.09f, 0.05f, 0.14f}, kAsh{0.2f, 0.16f, 0.24f}, kEye{1.0f, 0.55f, 0.75f};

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
glm::vec3 flatDir(glm::vec3 v, glm::vec3 fallback) {
  v.y = 0.0f;
  return glm::dot(v, v) > 1e-8f ? glm::normalize(v) : fallback;
}
glm::vec3 pulled(glm::vec3 p, glm::vec3 eye, float by) {
  const glm::vec3 d = eye - p;
  const float len = glm::length(d);
  return len > by + 0.5f ? p + d * (by / len) : p;
}
float bodyHeight(float h) { return std::clamp(h > 0.0f ? h : 1.8f, 1.0f, 4.0f); }

const std::vector<VfxVertex>& quadGeometry() {
  static const std::vector<VfxVertex> g = {
      {{-0.5f, -0.5f, 0.0f}, 0.0f, {0, 0, 1}, 0.0f}, {{0.5f, -0.5f, 0.0f}, 1.0f, {0, 0, 1}, 0.0f}, {{0.5f, 0.5f, 0.0f}, 1.0f, {0, 0, 1}, 1.0f},
      {{-0.5f, -0.5f, 0.0f}, 0.0f, {0, 0, 1}, 0.0f}, {{0.5f, 0.5f, 0.0f}, 1.0f, {0, 0, 1}, 1.0f}, {{-0.5f, 0.5f, 0.0f}, 0.0f, {0, 0, 1}, 1.0f}};
  return g;
}
const std::vector<VfxVertex>& sphereGeometry() {
  static const std::vector<VfxVertex> g = vfxgeo::sphere(1.0f, 28, 18);
  return g;
}
const std::vector<VfxVertex>& discGeometry() {
  static const std::vector<VfxVertex> g = [] {
    constexpr int around = 64, out = 12;
    auto v = [](int i, int j) {
      const float a = static_cast<float>(i) / around * kTau, r = static_cast<float>(j) / out;
      return VfxVertex{{std::cos(a) * r, 0.0f, std::sin(a) * r}, static_cast<float>(i) / around, {0.0f, 1.0f, 0.0f}, r};
    };
    std::vector<VfxVertex> tris;
    for (int i = 0; i < around; ++i)
      for (int j = 0; j < out; ++j) tris.insert(tris.end(), {v(i, j), v(i, j + 1), v(i + 1, j), v(i + 1, j), v(i, j + 1), v(i + 1, j + 1)});
    return tris;
  }();
  return g;
}
const std::vector<VfxVertex>& columnGeometry() {
  static const std::vector<VfxVertex> g = [] {
    constexpr int around = 32, up = 12;
    auto v = [](int i, int j) {
      const float a = static_cast<float>(i) / around * kTau, y = static_cast<float>(j) / up;
      return VfxVertex{{std::cos(a), y, std::sin(a)}, static_cast<float>(i) / around, {std::cos(a), 0.0f, std::sin(a)}, y};
    };
    std::vector<VfxVertex> out;
    for (int i = 0; i < around; ++i)
      for (int j = 0; j < up; ++j) out.insert(out.end(), {v(i, j), v(i + 1, j), v(i, j + 1), v(i + 1, j), v(i + 1, j + 1), v(i, j + 1)});
    return out;
  }();
  return g;
}
const std::vector<VfxVertex>& haloGeometry() {
  static const std::vector<VfxVertex> g = [] {
    std::vector<VfxVertex> ring = vfxgeo::torus(1.0f, 0.05f, 8, 64, kTau);
    const glm::mat4 flat = glm::rotate(glm::mat4(1.0f), -kPi * 0.5f, glm::vec3(1.0f, 0.0f, 0.0f));
    for (VfxVertex& v : ring) {
      v.position = glm::vec3(flat * glm::vec4(v.position, 1.0f));
      v.normal = glm::vec3(flat * glm::vec4(v.normal, 0.0f));
    }
    return ring;
  }();
  return g;
}
// A thin half-ring of radius 1 lying flat (u around, from 0 to pi), curving in +z.
const std::vector<VfxVertex>& halfHaloGeometry() {
  static const std::vector<VfxVertex> g = [] {
    std::vector<VfxVertex> ring = vfxgeo::torus(1.0f, 0.05f, 8, 32, kPi);
    const glm::mat4 flat = glm::rotate(glm::mat4(1.0f), -kPi * 0.5f, glm::vec3(1.0f, 0.0f, 0.0f));
    for (VfxVertex& v : ring) {
      v.position = glm::vec3(flat * glm::vec4(v.position, 1.0f));
      v.normal = glm::vec3(flat * glm::vec4(v.normal, 0.0f));
    }
    return ring;
  }();
  return g;
}
// The bone lance along +z, length 1: a tapered shaft with a jagged point and a knobbed butt (a lit solid: the Standard material).
const std::vector<VfxVertex>& lanceGeometry() {
  static const std::vector<VfxVertex> g = [] {
    constexpr int around = 10, along = 14;
    auto width = [](float s) {
      const float point = std::clamp((1.0f - s) / 0.22f, 0.0f, 1.0f);  // the tip at s = 1
      const float butt = 1.0f + 0.5f * std::clamp((0.08f - s) / 0.08f, 0.0f, 1.0f);
      const float ridges = 1.0f + 0.12f * std::sin(s * 40.0f);
      return point * butt * ridges;
    };
    auto v = [&](int i, int j) {
      const float a = static_cast<float>(i) / around * kTau, s = static_cast<float>(j) / along;
      const float w = width(s);
      return VfxVertex{{std::cos(a) * w, std::sin(a) * w, s}, static_cast<float>(i) / around, glm::normalize(glm::vec3(std::cos(a), std::sin(a), 0.35f)), s};
    };
    std::vector<VfxVertex> out;
    for (int i = 0; i < around; ++i)
      for (int j = 0; j < along; ++j) out.insert(out.end(), {v(i, j), v(i + 1, j), v(i, j + 1), v(i + 1, j), v(i + 1, j + 1), v(i, j + 1)});
    return out;
  }();
  return g;
}
// A hooded phantom (height 1, feet at y 0): a body that narrows at the waist and rounds at the head, hollow (an energy shell).
const std::vector<VfxVertex>& phantomGeometry() {
  static const std::vector<VfxVertex> g = [] {
    constexpr int around = 24, up = 18;
    auto width = [](float y) {
      const float skirt = 0.42f * (1.0f - y) + 0.2f;                      // wide at the hem
      const float waist = 1.0f - 0.25f * std::exp(-std::pow((y - 0.55f) / 0.12f, 2.0f));
      const float head = y > 0.8f ? std::sqrt(std::max(0.0f, 1.0f - std::pow((y - 0.8f) / 0.2f, 2.0f))) : 1.0f;
      return skirt * waist * head;
    };
    auto v = [&](int i, int j) {
      const float a = static_cast<float>(i) / around * kTau, y = static_cast<float>(j) / up;
      const float w = width(y);
      return VfxVertex{{std::cos(a) * w, y, std::sin(a) * w * 0.55f}, static_cast<float>(i) / around, glm::normalize(glm::vec3(std::cos(a), 0.2f, std::sin(a))), y};
    };
    std::vector<VfxVertex> out;
    for (int i = 0; i < around; ++i)
      for (int j = 0; j < up; ++j) out.insert(out.end(), {v(i, j), v(i + 1, j), v(i, j + 1), v(i + 1, j), v(i + 1, j + 1), v(i, j + 1)});
    return out;
  }();
  return g;
}

// A band round the y axis (radius 1, from y -0.5 to 0.5), open at both ends: u round it, v from its top (0) to its foot (1). A ring
// of runes round a body, or a wall of energy.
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
const std::vector<VfxVertex>& ringTubeGeometry() {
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
// A faceted crystal (radius 1): a shard of a broken image.
const std::vector<VfxVertex>& crystalGeometry() {
  static const std::vector<VfxVertex> g = vfxgeo::octahedron(1.0f, 0);
  return g;
}

// Arcane energy on a mesh's surface, out of the kit of grey textures (VfxMaterial::ArcaneSurface).
constexpr float kSurfaceBody = 0.0f, kSurfaceRunes = 1.0f, kSurfaceTrail = 2.0f;
struct SurfaceDraw {
  VfxFrame& frame;
  void operator()(uint32_t first, uint32_t count, const glm::mat4& model, float mode, float time, float intensity, float opacity, glm::vec2 repeats, float scroll,
                  float seed, float distortion, float rim, float gone, glm::vec3 sight) const {
    if (opacity <= 0.003f || gone >= 0.999f) return;
    VfxDraw d;
    d.gpu.model = model;
    d.gpu.params0 = {time, mode, intensity, opacity};
    d.gpu.params1 = {repeats.x, repeats.y, scroll, seed};
    d.gpu.color = {distortion, rim, std::clamp(gone, 0.0f, 1.0f), 0.0f};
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
};
struct CombatDraw {
  VfxFrame& frame;
  void operator()(uint32_t first, uint32_t count, const glm::mat4& model, float mode, float time, float intensity, float opacity, glm::vec3 color, float colorA,
                  glm::vec4 params1, glm::vec3 sight, VfxBlend blend, uint32_t firstInstance = 0xFFFFFFFFu, uint32_t instances = 1) const {
    VfxDraw d;
    d.gpu.model = model;
    d.gpu.params0 = {time, mode, intensity, opacity};
    d.gpu.params1 = params1;
    d.gpu.color = glm::vec4(color, colorA);
    d.gpu.firstVertex = first;
    d.gpu.vertexCount = count;
    d.gpu.firstInstance = firstInstance;
    d.gpu.material = static_cast<uint32_t>(VfxMaterial::Combat);
    d.gpu.sightAt = sight;
    // A ring at the feet lies under every card (the user, 2026-10-30: "o poison tinha que estar abaixo de todos os pés").
    if (mode == kModeRing && std::abs(model[3].y - sight.y) < kRingUnderFeet) d.underCards = true;
    d.instances = instances;
    d.blend = blend;
    d.depthTest = true;
    frame.draws.push_back(d);
  }
};
struct HolyDraw {
  VfxFrame& frame;
  void operator()(uint32_t first, uint32_t count, const glm::mat4& model, float mode, float time, float intensity, float opacity, glm::vec3 color, glm::vec3 core,
                  float ring, glm::vec3 sight, uint32_t firstInstance = 0xFFFFFFFFu, uint32_t instances = 1) const {
    VfxDraw d;
    d.gpu.model = model;
    d.gpu.params0 = {time, mode, intensity, opacity};
    d.gpu.params1 = glm::vec4(core, ring);
    d.gpu.color = glm::vec4(color, 1.0f);
    d.gpu.firstVertex = first;
    d.gpu.vertexCount = count;
    d.gpu.firstInstance = firstInstance;
    d.gpu.material = static_cast<uint32_t>(VfxMaterial::Holy);
    d.gpu.sightAt = sight;
    // A ring at the feet lies under every card (the user, 2026-10-30: "o poison tinha que estar abaixo de todos os pés").
    if (mode == kModeRing && std::abs(model[3].y - sight.y) < kRingUnderFeet) d.underCards = true;
    d.instances = instances;
    d.blend = VfxBlend::Additive;
    d.depthTest = true;
    frame.draws.push_back(d);
  }
};
// A lit solid (three MeshStandardMaterial): base colour, roughness, metalness, emissive.
void standardDraw(VfxFrame& frame, uint32_t first, uint32_t count, const glm::mat4& model, glm::vec3 color, float roughness, float metal, glm::vec3 emissive,
                  glm::vec3 sight) {
  VfxDraw d;
  d.gpu.model = model;
  d.gpu.params0 = {roughness, metal, 0.0f, 0.0f};
  d.gpu.params1 = glm::vec4(emissive, 1.0f);
  d.gpu.color = glm::vec4(color, 1.0f);
  d.gpu.firstVertex = first;
  d.gpu.vertexCount = count;
  d.gpu.firstInstance = 0xFFFFFFFFu;
  d.gpu.material = static_cast<uint32_t>(VfxMaterial::Standard);
  d.gpu.sightAt = sight;
  d.instances = 1;
  d.blend = VfxBlend::Alpha;
  d.depthTest = true;
  frame.draws.push_back(d);
}
VfxInstance streak(glm::vec3 centre, glm::vec3 axis, float width, float alpha, glm::vec3 tint, float intensity) {
  return {glm::mat4(1.0f), glm::vec4(centre, width), glm::vec4(axis, alpha), glm::vec4(tint, intensity)};
}
VfxInstance puff(glm::vec3 centre, float size, float rotation, float seed, float alpha, glm::vec3 albedo) {
  return {glm::mat4(1.0f), glm::vec4(centre, size), glm::vec4(rotation, seed, alpha, 0.0f), glm::vec4(albedo, 0.0f)};
}
VfxInstance mote(glm::vec3 centre, float size, float alpha, glm::vec3 tint) {
  return {glm::mat4(1.0f), glm::vec4(centre, size), glm::vec4(0.0f, 0.0f, alpha, 1.4f), glm::vec4(tint, 0.0f)};
}
glm::mat4 at(glm::vec3 p) { return glm::translate(glm::mat4(1.0f), p); }
glm::mat4 scaled(glm::vec3 p, glm::vec3 s) { return glm::translate(glm::mat4(1.0f), p) * glm::scale(glm::mat4(1.0f), s); }
// A frame whose +z points along `dir` (y up as much as it can).
glm::mat4 along(glm::vec3 p, glm::vec3 dir, float length, float thick) {
  const glm::vec3 z = glm::normalize(dir);
  glm::vec3 x = glm::cross(kUp, z);
  x = glm::dot(x, x) > 1e-6f ? glm::normalize(x) : glm::vec3(1.0f, 0.0f, 0.0f);
  const glm::vec3 y = glm::cross(z, x);
  glm::mat4 m(1.0f);
  m[0] = glm::vec4(x * thick, 0.0f), m[1] = glm::vec4(y * thick, 0.0f), m[2] = glm::vec4(z * length, 0.0f), m[3] = glm::vec4(p, 1.0f);
  return m;
}

}  // namespace

float ConjurerFx::leadIn(const std::string& kind) {
  if (kind == "placeSwap" || kind == "abyssalSwap") return kSwapLead;
  if (kind == "boneLance") return kLanceLead;
  if (kind == "mirrorImage") return kMirrorLead;
  if (kind == "detonateSummon") return kDetonateLead;
  if (kind == "sacrificeBond") return kBondLead;
  if (kind == "nightmare") return kNightmareLead;
  return kEmpowerLead;
}
float ConjurerFx::lanceSeconds(size_t hexes) { return std::clamp(0.08f * static_cast<float>(hexes) + 0.1f, 0.18f, 0.5f); }

void ConjurerFx::swap(const Target& a, const Target& b, float start, float finish) {
  Effect e;
  e.kind = Kind::Swap, e.from = a.feet, e.fromHeight = bodyHeight(a.height), e.centre = b.feet, e.height = bodyHeight(b.height);
  e.start = start, e.impact = start, e.finish = finish, e.seed = 0x5a7u + 7919u * ++serial_;
  effects_.push_back(std::move(e));
}
void ConjurerFx::abyssalSwap(const Target& familiar, const Target& foe, float start, float impact, int tier, bool resisted) {
  Effect e;
  e.kind = Kind::AbyssalSwap, e.from = familiar.feet, e.fromHeight = bodyHeight(familiar.height), e.centre = foe.feet, e.height = bodyHeight(foe.height);
  e.start = start, e.impact = impact, e.finish = impact + 0.42f, e.tier = std::clamp(tier, 1, 3), e.resisted = resisted, e.seed = 0xa651u + 7919u * ++serial_;
  effects_.push_back(std::move(e));
}
int ConjurerFx::arcaneBanquet(const Target& foe, const Target& familiar, float impact, int tier, const std::string& buff) {
  Effect e;
  e.kind = Kind::ArcaneBanquet, e.from = foe.feet, e.fromHeight = bodyHeight(foe.height), e.centre = familiar.feet, e.height = bodyHeight(familiar.height);
  e.start = impact - 0.34f, e.impact = impact, e.finish = impact + 0.56f, e.tier = std::clamp(tier, 1, 3), e.buff = buff;
  e.id = static_cast<int>(++serial_), e.seed = 0xba7u + 7919u * serial_;
  effects_.push_back(std::move(e));
  return effects_.back().id;
}
void ConjurerFx::arcaneBanquetResult(int id, bool resisted) {
  for (Effect& e : effects_)
    if (e.kind == Kind::ArcaneBanquet && e.id == id) e.resisted = resisted;
}
int ConjurerFx::twinResonanceStart(Target a, Target b, int percent, int tier, float now) {
  Effect e;
  e.kind = Kind::TwinResonance, e.bodies = {a, b}, e.start = now, e.impact = now, e.copies = percent;
  e.tier = std::clamp(tier, 1, 5), e.id = static_cast<int>(++serial_), e.seed = 0x71a1u + 7919u * serial_;
  effects_.push_back(std::move(e));
  return effects_.back().id;
}
void ConjurerFx::twinResonanceUpdate(int id, Target a, Target b, int percent, float /*now*/) {
  for (Effect& e : effects_) {
    if (e.kind != Kind::TwinResonance || e.id != id || e.endAt >= 0.0f) continue;
    e.bodies = {a, b}, e.copies = percent;
  }
}
void ConjurerFx::twinResonanceEnd(int id, float now) {
  for (Effect& e : effects_)
    if (e.kind == Kind::TwinResonance && e.id == id && e.endAt < 0.0f) e.endAt = now;
}
void ConjurerFx::lance(glm::vec3 from, float fromHeight, const std::vector<glm::vec3>& hexes, std::vector<Target> bodies, float release, float impact) {
  Effect e;
  e.kind = Kind::Lance, e.from = from, e.fromHeight = bodyHeight(fromHeight), e.hexes = hexes, e.bodies = std::move(bodies);
  e.start = release, e.impact = impact, e.finish = std::max(impact, release + 0.05f), e.seed = 0xb0e1u + 7919u * ++serial_;
  if (!hexes.empty()) e.centre = hexes.back();
  effects_.push_back(std::move(e));
}
void ConjurerFx::mirrorBurst(const Target& ally, float impact, int look) {
  Effect e;
  e.kind = Kind::MirrorBurst, e.centre = ally.feet, e.height = bodyHeight(ally.height), e.impact = impact, e.seed = 0x3113u + 7919u * ++serial_;
  e.look = mirrorLook_ = look;  // the copies that stand up after it are of the same version
  effects_.push_back(std::move(e));
}
int ConjurerFx::mirrorStart(glm::vec3 feet, float height, int copies, float now) {
  Effect e;
  e.kind = Kind::Mirror, e.centre = feet, e.height = bodyHeight(height), e.copies = copies, e.start = now, e.impact = now, e.id = static_cast<int>(++serial_);
  e.seed = 0x3114u + 7919u * serial_;
  e.look = mirrorLook_;
  effects_.push_back(std::move(e));
  return effects_.back().id;
}
void ConjurerFx::mirrorUpdate(int id, glm::vec3 feet, int copies, float now) {
  for (Effect& e : effects_) {
    if (e.kind != Kind::Mirror || e.id != id) continue;
    e.centre = feet;
    while (copies < e.copies) e.shatters.emplace_back(now, --e.copies);  // the last slot shatters first
    e.copies = std::max(copies, 0);
  }
}
void ConjurerFx::mirrorEnd(int id, float now) {
  for (Effect& e : effects_)
    if (e.kind == Kind::Mirror && e.id == id && e.endAt < 0.0f) e.endAt = now;
}
void ConjurerFx::detonate(const Target& summon, float radius, std::vector<Target> bodies, float impact) {
  Effect e;
  e.kind = Kind::Detonate, e.centre = summon.feet, e.height = bodyHeight(summon.height), e.radius = std::clamp(radius, 1.2f * kHex, 5.0f * kHex);
  e.bodies = std::move(bodies), e.impact = impact, e.seed = 0xde70u + 7919u * ++serial_;
  effects_.push_back(std::move(e));
}
void ConjurerFx::bond(glm::vec3 from, float fromHeight, std::vector<Target> summons, float impact) {
  Effect e;
  e.kind = Kind::Bond, e.from = from, e.centre = from, e.fromHeight = bodyHeight(fromHeight), e.height = e.fromHeight, e.bodies = std::move(summons);
  e.impact = impact, e.seed = 0xb0d0u + 7919u * ++serial_;
  effects_.push_back(std::move(e));
}
void ConjurerFx::nightmare(glm::vec3 centre, float radius, std::vector<Target> bodies, float impact) {
  Effect e;
  e.kind = Kind::Nightmare, e.centre = centre, e.radius = std::clamp(radius, 1.2f * kHex, 6.0f * kHex), e.bodies = std::move(bodies), e.impact = impact;
  e.seed = 0x1d8eu + 7919u * ++serial_;
  effects_.push_back(std::move(e));
}
void ConjurerFx::empower(glm::vec3 from, float fromHeight, std::vector<Target> summons, float impact) {
  Effect e;
  e.kind = Kind::Empower, e.from = from, e.centre = from, e.fromHeight = bodyHeight(fromHeight), e.height = e.fromHeight, e.bodies = std::move(summons);
  e.impact = impact, e.seed = 0xe3b0u + 7919u * ++serial_;
  effects_.push_back(std::move(e));
}

float ConjurerFx::Effect::end() const {
  switch (kind) {
    case Kind::Swap: return finish + 0.6f;
    case Kind::AbyssalSwap: return finish + 0.3f;
    case Kind::ArcaneBanquet: return finish + 0.18f;
    case Kind::TwinResonance: return endAt < 0.0f ? 1e30f : endAt + 0.35f;
    case Kind::Lance: return finish + 1.3f;
    case Kind::MirrorBurst: return impact + 1.2f;
    case Kind::Mirror: return endAt < 0.0f ? 1e30f : endAt + 0.7f;
    case Kind::Detonate: return impact + 2.0f;
    case Kind::Bond: return impact + 2.0f;
    case Kind::Nightmare: return impact + 2.4f;
    case Kind::Empower: return impact + 2.0f;
  }
  return impact;
}

bool ConjurerFx::active(float now) const {
  return std::any_of(effects_.begin(), effects_.end(), [&](const Effect& e) { return e.kind != Kind::Mirror && e.kind != Kind::TwinResonance && e.end() > now; });
}
float ConjurerFx::latestEnd() const {
  float end = -1.0f;
  for (const Effect& e : effects_)
    if (e.kind != Kind::Mirror && e.kind != Kind::TwinResonance) end = std::max(end, e.end());
  return end;
}

glm::vec3 ConjurerFx::copyFeet(glm::vec3 feet, int slot, int /*copies*/, const Camera& camera, float t) {
  const glm::vec3 side = flatDir(glm::vec3(camera.right.x, 0.0f, camera.right.z), glm::vec3(1.0f, 0.0f, 0.0f));
  const glm::vec3 toward = flatDir(camera.position - feet, glm::vec3(0.0f, 0.0f, 1.0f));
  // the copies flank the unit across the view: left, right, then behind on each side
  static const float kSide[4] = {-1.0f, 1.0f, -1.7f, 1.7f};
  static const float kBack[4] = {0.0f, 0.0f, -0.6f, -0.6f};
  const int k = std::clamp(slot, 0, 3);
  const float sway = 0.06f * std::sin(t * 1.3f + static_cast<float>(slot) * 2.1f);
  return feet + side * (kSide[k] * 0.95f + sway) + toward * (kBack[k] * 0.8f);
}

void ConjurerFx::build(float now, const Camera& camera, VfxFrame& frame, std::vector<VfxLight>& lights) {
  std::erase_if(effects_, [&](const Effect& e) { return e.end() <= now; });
  if (effects_.empty()) return;
  quadFirst_ = frame.addVertices(quadGeometry()), quadCount_ = static_cast<uint32_t>(quadGeometry().size());
  sphereFirst_ = frame.addVertices(sphereGeometry()), sphereCount_ = static_cast<uint32_t>(sphereGeometry().size());
  discFirst_ = frame.addVertices(discGeometry()), discCount_ = static_cast<uint32_t>(discGeometry().size());
  columnFirst_ = frame.addVertices(columnGeometry()), columnCount_ = static_cast<uint32_t>(columnGeometry().size());
  haloFirst_ = frame.addVertices(haloGeometry()), haloCount_ = static_cast<uint32_t>(haloGeometry().size());
  halfHaloFirst_ = frame.addVertices(halfHaloGeometry()), halfHaloCount_ = static_cast<uint32_t>(halfHaloGeometry().size());
  lanceFirst_ = frame.addVertices(lanceGeometry()), lanceCount_ = static_cast<uint32_t>(lanceGeometry().size());
  phantomFirst_ = frame.addVertices(phantomGeometry()), phantomCount_ = static_cast<uint32_t>(phantomGeometry().size());
  if (std::any_of(effects_.begin(), effects_.end(), [](const Effect& e) { return e.look >= 2; })) {
    bandFirst_ = frame.addVertices(bandGeometry()), bandCount_ = static_cast<uint32_t>(bandGeometry().size());
    ringTubeFirst_ = frame.addVertices(ringTubeGeometry()), ringTubeCount_ = static_cast<uint32_t>(ringTubeGeometry().size());
    crystalFirst_ = frame.addVertices(crystalGeometry()), crystalCount_ = static_cast<uint32_t>(crystalGeometry().size());
  }
  streaks_.clear(), puffs_.clear(), motes_.clear(), shards_.clear();
  for (const Effect& e : effects_) {
    switch (e.kind) {
      case Kind::Swap: if (now >= e.start) buildSwap(e, now, camera, frame, lights); break;
      case Kind::AbyssalSwap:
        if (now >= e.start) familiarLook_ >= 2 ? buildAbyssalSwapKit(e, now, camera, frame, lights) : buildAbyssalSwap(e, now, camera, frame, lights);
        break;
      case Kind::ArcaneBanquet:
        if (now >= e.start) familiarLook_ >= 2 ? buildArcaneBanquetKit(e, now, camera, frame, lights) : buildArcaneBanquet(e, now, camera, frame, lights);
        break;
      case Kind::TwinResonance: familiarLook_ >= 2 ? buildTwinResonanceKit(e, now, camera, frame, lights) : buildTwinResonance(e, now, camera, frame, lights); break;
      case Kind::Lance: if (now >= e.start - kLanceLead) buildLance(e, now, camera, frame, lights); break;
      case Kind::MirrorBurst: if (now >= e.impact - kMirrorLead) buildMirrorBurst(e, now, camera, frame, lights); break;
      case Kind::Mirror: buildMirror(e, now, camera, frame, lights); break;
      case Kind::Detonate: if (now >= e.impact - kDetonateLead) buildDetonate(e, now, camera, frame, lights); break;
      case Kind::Bond: if (now >= e.impact - kBondLead) buildBond(e, now, camera, frame, lights); break;
      case Kind::Nightmare: if (now >= e.impact - kNightmareLead) buildNightmare(e, now, camera, frame, lights); break;
      case Kind::Empower: if (now >= e.impact - kEmpowerLead) buildEmpower(e, now, camera, frame, lights); break;
    }
  }
  const glm::vec3 sight = effects_.front().centre;
  if (!puffs_.empty()) {
    const uint32_t first = static_cast<uint32_t>(frame.instances.size());
    frame.instances.insert(frame.instances.end(), puffs_.begin(), puffs_.end());
    CombatDraw{frame}(quadFirst_, quadCount_, glm::mat4(1.0f), kModePuff, now, 1.0f, 1.0f, glm::vec3(1.0f), 1.0f, glm::vec4(0.0f), sight, VfxBlend::Alpha, first,
                      static_cast<uint32_t>(puffs_.size()));
  }
  if (!motes_.empty()) {
    const uint32_t first = static_cast<uint32_t>(frame.instances.size());
    frame.instances.insert(frame.instances.end(), motes_.begin(), motes_.end());
    HolyDraw{frame}(quadFirst_, quadCount_, glm::mat4(1.0f), kHolyMote, now, 1.0f, 1.0f, kViolet, kCore, 0.0f, sight, first, static_cast<uint32_t>(motes_.size()));
  }
  if (!shards_.empty()) {  // bone shards: lit puffs, pale (the Combat puff is shaded by the scene)
    const uint32_t first = static_cast<uint32_t>(frame.instances.size());
    frame.instances.insert(frame.instances.end(), shards_.begin(), shards_.end());
    CombatDraw{frame}(quadFirst_, quadCount_, glm::mat4(1.0f), kModePuff, now, 1.0f, 1.0f, glm::vec3(1.0f), 1.0f, glm::vec4(0.0f), sight, VfxBlend::Alpha, first,
                      static_cast<uint32_t>(shards_.size()));
  }
  if (!streaks_.empty()) {
    const uint32_t first = static_cast<uint32_t>(frame.instances.size());
    frame.instances.insert(frame.instances.end(), streaks_.begin(), streaks_.end());
    CombatDraw{frame}(quadFirst_, quadCount_, glm::mat4(1.0f), kModeStreak, now, 1.0f, 1.0f, glm::vec3(1.0f), 1.0f, glm::vec4(kCore, 0.0f), sight,
                      VfxBlend::Additive, first, static_cast<uint32_t>(streaks_.size()));
  }
}

// Paired world-space fissures. A dark ellipsoid supplies visible depth; a narrow violet core and broken edge
// streaks keep the opening legible while scene depth continues to occlude it behind terrain and units.
void ConjurerFx::buildAbyssalSwap(const Effect& e, float now, const Camera& camera, VfxFrame& frame, std::vector<VfxLight>& lights) {
  const CombatDraw combat{frame};
  const glm::vec3 right = flatDir(camera.right, glm::vec3(1.0f, 0.0f, 0.0f));
  const float age = now - e.start;
  const float opening = ease(0.0f, 0.14f, age);
  const float close = 1.0f - ease(e.impact, e.impact + (e.resisted ? 0.24f : 0.34f), now);
  const float pulse = 0.92f + 0.08f * std::sin(age * 18.0f);
  const float alpha = opening * close;
  if (alpha <= 0.002f) return;
  for (int end = 0; end < 2; ++end) {
    const glm::vec3 feet = end == 0 ? e.from : e.centre;
    const float height = end == 0 ? e.fromHeight : e.height;
    const glm::vec3 toward = flatDir(camera.position - feet, glm::vec3(0.0f, 0.0f, 1.0f));
    const glm::vec3 centre = feet - toward * 0.48f + kUp * (height * 0.5f);
    const float collapse = std::max(0.035f, close) * pulse;
    auto riftModel = [&](float width, float depth) {
      glm::mat4 m(1.0f);
      m[0] = glm::vec4(right * width * collapse, 0.0f);
      m[1] = glm::vec4(kUp * (height * 0.58f * opening), 0.0f);
      m[2] = glm::vec4(toward * depth, 0.0f);
      m[3] = glm::vec4(pulled(centre, camera.position, kPull * 0.65f), 1.0f);
      return m;
    };
    combat(sphereFirst_, sphereCount_, riftModel(0.38f, 0.16f), kModeEnergy, age, 0.9f, 0.78f * alpha, kShadow, 0.92f,
           glm::vec4(kIndigo, 0.8f), centre, VfxBlend::Alpha);
    combat(sphereFirst_, sphereCount_, riftModel(0.29f, 0.075f), kModeEnergy, age, 1.0f, 0.9f * alpha, kViolet, 0.0f,
           glm::vec4(kCore, 0.62f), centre, VfxBlend::Additive);
    // Irregular edges and tension threads become more intricate at the developed/mastered tiers (encoded by caster height scale).
    const int threads = e.tier >= 3 ? 18 : e.tier == 2 ? 13 : 8;
    for (int i = 0; i < threads; ++i) {
      const float y = (static_cast<float>(i) + 0.5f) / threads;
      const float jitter = (hash01(e.seed, static_cast<uint32_t>(i), static_cast<uint32_t>(end)) - 0.5f) * (0.12f + 0.035f * e.tier);
      const glm::vec3 p = centre + kUp * ((y - 0.5f) * height * 0.58f * opening) + right * ((i & 1 ? 1.0f : -1.0f) * (0.34f + jitter) * collapse);
      streaks_.push_back(streak(pulled(p, camera.position, kPull * 0.6f), right * -((i & 1) ? 1.0f : -1.0f), 0.055f, alpha * (0.5f + 0.5f * hash01(e.seed, i, 7)), (i & 1) ? kCore : kViolet, 2.4f));
    }
    for (int i = 0; i < 7; ++i) {
      const float phase = std::fmod(hash01(e.seed, static_cast<uint32_t>(i), static_cast<uint32_t>(end + 4)) + age * 0.9f, 1.0f);
      const float side = (i & 1) ? 1.0f : -1.0f;
      const glm::vec3 p = centre + right * (side * (0.48f - phase * 0.22f)) + kUp * ((phase - 0.5f) * height * 0.62f);
      motes_.push_back(mote(pulled(p, camera.position, kPull * 0.5f), 0.045f, alpha * std::sin(kPi * phase), (i & 1) ? kCore : kViolet));
    }
    lights.push_back({centre, {0.52f, 0.25f, 0.92f}, 1.5f + 5.0f * alpha, 2.6f});
  }
  const glm::vec3 mid = glm::mix(e.from, e.centre, 0.5f) + kUp * 0.8f;
  if (now < e.impact + 0.2f) lights.push_back({mid, {0.42f, 0.2f, 0.82f}, 2.0f + 4.0f * alpha, 3.0f});
}

void ConjurerFx::buildArcaneBanquet(const Effect& e, float now, const Camera& camera, VfxFrame& frame, std::vector<VfxLight>& lights) {
  const CombatDraw combat{frame};
  const glm::vec3 right = flatDir(camera.right, glm::vec3(1.0f, 0.0f, 0.0f));
  const float age = now - e.start;
  const float opening = ease(0.0f, 0.13f, age);
  const float collapse = 1.0f - ease(e.impact, e.impact + (e.resisted ? 0.2f : 0.44f), now);
  const float alpha = opening * collapse;
  if (alpha <= 0.002f) return;
  auto colorFor = [&]() {
    if (e.buff == "rally" || e.buff == "mantle") return glm::vec3(1.0f, 0.52f, 0.2f);
    if (e.buff == "daggers" || e.buff == "reflection") return glm::vec3(0.3f, 0.72f, 1.0f);
    if (e.buff == "mirror") return glm::vec3(0.72f, 0.8f, 1.0f);
    if (e.buff == "empower") return glm::vec3(0.95f, 0.48f, 0.96f);
    return glm::vec3(0.63f, 0.4f, 1.0f);
  };
  const glm::vec3 identity = colorFor();
  for (int end = 0; end < 2; ++end) {
    const glm::vec3 feet = end == 0 ? e.from : e.centre;
    const float height = end == 0 ? e.fromHeight : e.height;
    const glm::vec3 toward = flatDir(camera.position - feet, glm::vec3(0.0f, 0.0f, 1.0f));
    const glm::vec3 centre = feet - toward * 0.5f + kUp * (height * 0.52f);
    const float envelope = end == 0 && !e.resisted ? (now < e.impact ? 1.0f : 0.62f) : 1.0f;
    const float width = 0.3f * collapse * envelope;
    glm::mat4 shell(1.0f);
    shell[0] = glm::vec4(right * width, 0.0f);
    shell[1] = glm::vec4(kUp * (height * 0.42f * opening), 0.0f);
    shell[2] = glm::vec4(toward * 0.08f, 0.0f);
    shell[3] = glm::vec4(pulled(centre, camera.position, kPull * 0.7f), 1.0f);
    combat(sphereFirst_, sphereCount_, shell, kModeEnergy, age, 0.9f, alpha * 0.78f, kShadow, 0.9f, glm::vec4(identity, 0.9f), centre, VfxBlend::Alpha);
    glm::mat4 core = shell;
    core[0] *= 0.7f, core[1] *= 0.92f, core[2] *= 0.72f;
    combat(sphereFirst_, sphereCount_, core, kModeEnergy, age, 1.0f, alpha * 0.68f, identity, 0.0f, glm::vec4(kCore, 0.72f), centre, VfxBlend::Additive);
    lights.push_back({centre, identity, 1.5f + 4.2f * alpha, 2.3f});
  }
  const float travel = e.resisted ? 0.0f : ease(e.impact, e.impact + 0.36f, now);
  if (travel > 0.0f && travel < 1.0f) {
    const glm::vec3 start = e.from + kUp * (e.fromHeight * 0.48f);
    const glm::vec3 finish = e.centre + kUp * (e.height * 0.48f);
    for (int i = 0; i < 20; ++i) {
      const float phase = std::fmod(hash01(e.seed, static_cast<uint32_t>(i), 3) + travel * 0.92f, 1.0f);
      const float t = std::clamp(phase, 0.0f, 1.0f);
      const glm::vec3 p = glm::mix(start, finish, t) + kUp * (0.18f * std::sin(kPi * t)) + right * (std::sin(t * kTau + i) * 0.08f);
      motes_.push_back(mote(pulled(p, camera.position, kPull * 0.55f), 0.045f + 0.03f * hash01(e.seed, i, 8),
                            std::sin(kPi * phase) * alpha, (i & 1) ? identity : kCore));
    }
    const glm::vec3 beam = glm::mix(start, finish, travel);
    lights.push_back({beam, identity, 2.4f + 2.6f * alpha, 2.0f});
  }
}

// The familiars' spells out of the arcane texture kit (2026-11-27), each in its own colour.
// Permuta Abissal, the rifts' indigo: at both ends a rift opens (a narrow shell of energy standing upright, runes round it); when the
// swap goes through a trail joins the two as they close.
void ConjurerFx::buildAbyssalSwapKit(const Effect& e, float now, const Camera& camera, VfxFrame& frame, std::vector<VfxLight>& lights) {
  const glm::vec3 colour{0.36f, 0.26f, 0.9f}, eye = camera.position;
  const glm::vec3 right = flatDir(camera.right, glm::vec3(1.0f, 0.0f, 0.0f));
  const float age = now - e.start, opening = ease(0.0f, 0.14f, age);
  const float close = 1.0f - ease(e.impact, e.impact + (e.resisted ? 0.24f : 0.34f), now);
  const float alpha = opening * close;
  if (alpha <= 0.002f) return;
  const arcanekit::Parts p = arcanekit::begin(frame, eye).in(colour);
  const float seed = hash01(e.seed, 0, 9) * 10.0f, widen = 1.0f + 0.05f * static_cast<float>(e.tier);
  glm::vec3 mids[2];
  for (int end = 0; end < 2; ++end) {
    const glm::vec3 feet = end == 0 ? e.from : e.centre;
    const float height = end == 0 ? e.fromHeight : e.height, fe = static_cast<float>(end);
    const glm::vec3 toward = flatDir(eye - feet, glm::vec3(0.0f, 0.0f, 1.0f));
    const glm::vec3 centre = feet - toward * 0.48f + kUp * (height * 0.5f);
    mids[end] = pulled(centre, eye, kPull * 0.65f);
    const float collapse = std::max(0.035f, close);
    auto stand = [&](float width, float tall, float depth) {
      glm::mat4 m(1.0f);
      m[0] = glm::vec4(right * width * collapse * widen, 0.0f), m[1] = glm::vec4(toward * depth, 0.0f), m[2] = glm::vec4(kUp * tall * opening, 0.0f), m[3] = glm::vec4(mids[end], 1.0f);
      return m;
    };
    p.draw(p.sphere, p.sphereCount, stand(0.34f, height * 0.58f, 0.1f), arcanekit::kBody, age, 1.2f, 0.9f * alpha, {2.0f, 3.0f}, -0.5f, seed + fe, 0.2f, 0.8f, 1.0f - alpha, centre);
    p.draw(p.band, p.bandCount, stand(0.42f, height * 0.64f, 0.14f), arcanekit::kRunes, age, 1.4f, 0.9f * alpha, {2.0f, 1.0f}, end == 0 ? 0.5f : -0.5f, seed + 2.0f + fe, 0.0f, 0.0f,
           1.0f - alpha, centre);
    lights.push_back({centre, colour, 1.5f + 5.0f * alpha, 2.6f});
  }
  if (!e.resisted && now >= e.impact) {
    p.trail(mids[0], mids[1], 0.07f * widen, age, 0.9f * alpha, 1.0f - close, seed, e.from);
    p.trail(mids[1], mids[0], 0.07f * widen, age + 2.0f, 0.9f * alpha, 1.0f - close, seed + 5.0f, e.centre);
  }
}

// Banquete Arcano, in the colour of the magic it eats: a husk of energy on the foe and on the familiar, and, when it goes through,
// a trail of it flying from the foe into the familiar.
void ConjurerFx::buildArcaneBanquetKit(const Effect& e, float now, const Camera& camera, VfxFrame& frame, std::vector<VfxLight>& lights) {
  const glm::vec3 eye = camera.position;
  const glm::vec3 right = flatDir(camera.right, glm::vec3(1.0f, 0.0f, 0.0f));
  const float age = now - e.start, opening = ease(0.0f, 0.13f, age);
  const float collapse = 1.0f - ease(e.impact, e.impact + (e.resisted ? 0.2f : 0.44f), now);
  const float alpha = opening * collapse;
  if (alpha <= 0.002f) return;
  const glm::vec3 identity = e.buff == "rally" || e.buff == "mantle" ? glm::vec3(1.0f, 0.52f, 0.2f)
                             : e.buff == "daggers" || e.buff == "reflection" ? glm::vec3(0.3f, 0.72f, 1.0f)
                             : e.buff == "mirror" ? glm::vec3(0.72f, 0.8f, 1.0f) : e.buff == "empower" ? glm::vec3(0.95f, 0.48f, 0.96f) : glm::vec3(0.63f, 0.4f, 1.0f);
  const arcanekit::Parts p = arcanekit::begin(frame, eye).in(identity);
  const float seed = hash01(e.seed, 0, 9) * 10.0f;
  for (int end = 0; end < 2; ++end) {
    const glm::vec3 feet = end == 0 ? e.from : e.centre;
    const float height = end == 0 ? e.fromHeight : e.height, fe = static_cast<float>(end);
    const glm::vec3 toward = flatDir(eye - feet, glm::vec3(0.0f, 0.0f, 1.0f));
    const glm::vec3 centre = feet - toward * 0.5f + kUp * (height * 0.52f);
    const float envelope = end == 0 && !e.resisted ? (now < e.impact ? 1.0f : 0.62f) : 1.0f;
    glm::mat4 m(1.0f);
    m[0] = glm::vec4(right * (0.3f * collapse * envelope), 0.0f), m[1] = glm::vec4(kUp * (height * 0.42f * opening), 0.0f), m[2] = glm::vec4(toward * 0.08f, 0.0f);
    m[3] = glm::vec4(pulled(centre, eye, kPull * 0.7f), 1.0f);
    p.draw(p.sphere, p.sphereCount, m, arcanekit::kBody, age, 1.1f, 0.85f * alpha, {2.0f, 2.5f}, -0.4f, seed + fe, 0.18f, 0.8f, 1.0f - alpha, centre);
    p.runes(pulled(feet + kUp * 0.16f, eye, kGroundPull), kUp, 0.5f * collapse * envelope + 0.1f, 0.18f, end == 0 ? 0.4f : -0.4f, age, 0.85f * alpha, 1.0f - alpha, seed + 2.0f + fe, feet);
    lights.push_back({centre, identity, 1.5f + 4.2f * alpha, 2.3f});
  }
  const float travel = e.resisted ? 0.0f : ease(e.impact, e.impact + 0.36f, now);
  if (travel > 0.0f && travel < 1.0f) {
    const glm::vec3 start = e.from + kUp * (e.fromHeight * 0.48f), finish = e.centre + kUp * (e.height * 0.48f);
    const glm::vec3 head = glm::mix(start, finish, travel), tail = glm::mix(start, finish, std::max(0.0f, travel - 0.45f));
    p.trail(pulled(tail, eye, kPull * 0.55f), pulled(head, eye, kPull * 0.55f), 0.08f, age, 0.95f * alpha, 0.0f, seed, e.from);
    lights.push_back({head, identity, 2.4f + 2.6f * alpha, 2.0f});
  }
}

// Ressonância Geminada, its amber: trails of energy between the two bodies (one, two or three by its tier), a knot running along
// them, runes turning at each body's chest; it stands while the rules keep it.
void ConjurerFx::buildTwinResonanceKit(const Effect& e, float now, const Camera& camera, VfxFrame& frame, std::vector<VfxLight>& lights) {
  if (e.bodies.size() != 2 || now < e.start) return;
  const glm::vec3 colour{1.0f, 0.57f, 0.12f}, eye = camera.position;
  const float age = std::max(0.0f, now - e.start);
  const float fade = e.endAt < 0.0f ? 1.0f : 1.0f - ease(e.endAt, e.endAt + 0.35f, now);
  if (fade <= 0.002f) return;
  const arcanekit::Parts p = arcanekit::begin(frame, eye).in(colour);
  const Target& a = e.bodies[0];
  const Target& b = e.bodies[1];
  const glm::vec3 from = pulled(a.feet + kUp * (bodyHeight(a.height) * 0.56f), eye, kPull), to = pulled(b.feet + kUp * (bodyHeight(b.height) * 0.56f), eye, kPull);
  const glm::vec3 side = flatDir(glm::cross(to - from, kUp), glm::vec3(1.0f, 0.0f, 0.0f));
  const float pulse = std::fmod(age, 2.0f) / 2.0f, seed = hash01(e.seed, 0, 9) * 10.0f, burnIn = 1.0f - ease(0.0f, 0.4f, age);
  const int filaments = e.tier >= 4 ? 3 : e.tier >= 2 ? 2 : 1;
  for (int strand = 0; strand < filaments; ++strand) {
    const glm::vec3 off = side * ((static_cast<float>(strand) - static_cast<float>(filaments - 1) * 0.5f) * (e.tier >= 4 ? 0.12f : 0.07f));
    const float thick = (0.04f + 0.008f * static_cast<float>(std::min(e.tier, 5))) * (strand == 0 ? 1.0f : 0.65f), fs = static_cast<float>(strand);
    p.trail(strand & 1 ? to + off : from + off, strand & 1 ? from + off : to + off, thick, age, fade * (strand == 0 ? 0.9f : 0.62f), burnIn, seed + fs, a.feet);
    const float along = std::fmod(pulse + fs * 0.16f, 1.0f);
    p.shell(glm::mix(from, to, strand & 1 ? 1.0f - along : along) + off, glm::vec3(0.06f + 0.012f * static_cast<float>(e.tier)), age, 1.6f, fade, burnIn, seed + fs, a.feet);
  }
  p.runes(from, to - from, 0.26f, 0.1f, 0.5f, age, 0.8f * fade, burnIn, seed, a.feet);
  p.runes(to, from - to, 0.26f, 0.1f, 0.5f, age, 0.8f * fade, burnIn, seed + 3.0f, b.feet);
  const float intensity = fade * (2.2f + 2.2f * (0.5f + 0.5f * std::sin(pulse * kTau)));
  lights.push_back({from, colour, intensity, 1.8f});
  lights.push_back({to, colour, intensity, 1.8f});
}

// --- Troca de Lugar -------------------------------------------------------------------------------------------------------

void ConjurerFx::buildSwap(const Effect& e, float now, const Camera& camera, VfxFrame& frame, std::vector<VfxLight>& lights) {
  const CombatDraw combat{frame};
  const glm::vec3 eye = camera.position;
  const float t = now - e.start, span = std::max(0.1f, e.finish - e.start);
  const float u = std::clamp(t / span, 0.0f, 1.0f);
  const glm::vec3 a = e.from, b = e.centre;
  const float ha = e.fromHeight, hb = e.height;
  // two spirals of motes, each from one hex to the other, crossing in the middle on an arc
  for (int i = 0; i < 44; ++i) {
    const uint32_t n = static_cast<uint32_t>(i);
    const bool first = (i & 1) == 0;
    const float lag = hash01(e.seed, n, 1) * 0.25f, s = std::clamp((t - lag * span) / (span * 0.85f), 0.0f, 1.0f);
    if (t < lag * span || s >= 1.0f) continue;
    const glm::vec3 p0 = first ? a : b, p1 = first ? b : a;
    const float h0 = first ? ha : hb, h1 = first ? hb : ha;
    const glm::vec3 mid = glm::mix(p0, p1, s) + kUp * (glm::mix(h0, h1, s) * 0.5f + 1.2f * std::sin(kPi * s));
    const float ang = s * 9.0f + hash01(e.seed, n, 2) * kTau, r = 0.28f + 0.15f * hash01(e.seed, n, 3);
    const glm::vec3 side = flatDir(glm::cross(p1 - p0, kUp), glm::vec3(1.0f, 0.0f, 0.0f));
    const glm::vec3 p = mid + side * (std::cos(ang) * r) + kUp * (std::sin(ang) * r);
    const float alpha = std::sin(kPi * s);
    if (alpha > 0.002f) motes_.push_back(mote(pulled(p, eye, kGroundPull), 0.11f, alpha, first ? kViolet : kCore));
  }
  // a flash and a ring at each end as the cards leave and land
  for (const bool end : {false, true}) {
    const glm::vec3 feet = end ? b : a;
    for (const float when : {0.0f, span}) {
      const float tau = t - when;
      if (tau < 0.0f || tau > 0.45f) continue;
      const float r = 0.3f + 0.9f * easeOut(0.0f, 0.4f, tau);
      combat(discFirst_, discCount_, scaled(pulled(feet + kUp * 0.045f, eye, kGroundPull), {r, 1.0f, r}), kModeRing, tau, 0.5f, 0.75f * (1.0f - ease(0.1f, 0.45f, tau)),
             kViolet, 0.0f, glm::vec4(kCore, 0.9f), feet, VfxBlend::Additive);
      if (tau < 0.18f) streaks_.push_back(streak(pulled(feet + kUp * 0.8f, eye, kPull), glm::vec3(0.0f), 0.9f * (1.0f - tau), 1.0f - ease(0.0f, 0.18f, tau), kCore, 2.2f));
    }
  }
  if (u < 1.0f) lights.push_back({glm::mix(a, b, u) + kUp * 1.2f, {0.6f, 0.42f, 1.0f}, 7.0f * std::sin(kPi * u) + 1.0f, 3.5f});
}

// --- Lança de Osso --------------------------------------------------------------------------------------------------------

void ConjurerFx::buildLance(const Effect& e, float now, const Camera& camera, VfxFrame& frame, std::vector<VfxLight>& lights) {
  const CombatDraw combat{frame};
  const HolyDraw holy{frame};
  const glm::vec3 eye = camera.position;
  if (e.hexes.empty()) return;
  const glm::vec3 hand = e.from + kUp * (e.fromHeight * 0.55f);
  const glm::vec3 tip = e.hexes.back() + kUp * 0.9f;
  const glm::vec3 dir = glm::normalize(tip - hand);
  // the lance forms in the hand (violet motes gathering into bone) during the lead, flies from `impact - flight`... the rules' first
  // hit is the impact: the lance leaves the hand at `start` and reaches the farthest hex at `finish`; bodies are struck as it passes.
  const float gather = ease(e.start - kLanceLead, e.start, now);
  if (now < e.start) {
    for (int i = 0; i < 26; ++i) {
      const uint32_t n = static_cast<uint32_t>(i);
      const float phase = std::fmod(hash01(e.seed, n, 1) + (now - (e.start - kLanceLead)) * 1.6f, 1.0f);
      const float ang = hash01(e.seed, n, 2) * kTau + phase * 3.0f, r = glm::mix(0.8f, 0.08f, phase);
      const glm::vec3 p = hand + glm::vec3(std::cos(ang) * r, (hash01(e.seed, n, 3) - 0.5f) * 0.6f * (1.0f - phase), std::sin(ang) * r);
      motes_.push_back(mote(pulled(p, eye, kPull), 0.09f, std::sin(kPi * phase) * gather, (i & 1) ? kViolet : kBone));
    }
    lights.push_back({hand, {0.6f, 0.42f, 1.0f}, 3.0f * gather, 2.5f});
  }
  const float s = std::clamp((now - e.start) / (e.finish - e.start), 0.0f, 1.0f);
  const float gone = ease(e.finish + 0.6f, e.finish + 1.1f, now);
  if (now >= e.start && gone < 1.0f) {
    const glm::vec3 p = glm::mix(hand, tip, s);
    const float len = 1.5f, thick = 0.09f;
    const glm::vec3 base = p - dir * (len * 0.5f);
    standardDraw(frame, lanceFirst_, lanceCount_, along(pulled(base, eye, kGroundPull), dir, len, thick), kBone * (1.0f - 0.5f * gone), 0.55f, 0.05f, kIndigo * 0.4f, e.from);
    // the violet charge along it and the motes it sheds
    combat(sphereFirst_, sphereCount_, scaled(pulled(p, eye, kGroundPull), glm::vec3(0.32f, 0.32f, 0.32f)), kModeEnergy, now, 0.6f, 0.55f * (1.0f - gone), kViolet, 0.25f,
           glm::vec4(kCore, 0.0f), e.from, VfxBlend::Additive);
    for (int i = 0; i < 18; ++i) {
      const uint32_t n = static_cast<uint32_t>(i) + 100u;
      const float back = hash01(e.seed, n, 1) * 1.4f, age = std::fmod(hash01(e.seed, n, 2) + now * 2.0f, 1.0f);
      const glm::vec3 q = p - dir * back + glm::vec3(hash01(e.seed, n, 3) - 0.5f, hash01(e.seed, n, 4) - 0.3f, hash01(e.seed, n, 5) - 0.5f) * 0.4f;
      motes_.push_back(mote(pulled(q, eye, kGroundPull), 0.08f, (1.0f - age) * (1.0f - gone), kViolet));
    }
    lights.push_back({p, {0.6f, 0.42f, 1.0f}, 6.0f * (1.0f - gone), 3.0f});
  }
  // on each body along the line: struck as the lance passes it
  int lit = 0;
  for (size_t bi = 0; bi < e.bodies.size(); ++bi) {
    const Target& u = e.bodies[bi];
    const float h = bodyHeight(u.height), k = std::clamp(h / 2.0f, 0.7f, 1.4f);
    const float share = glm::clamp(glm::dot(u.feet - e.from, tip - hand) / std::max(1e-4f, glm::dot(tip - hand, tip - hand)), 0.0f, 1.0f);
    const float tau = now - (e.start + share * (e.finish - e.start));
    if (tau < 0.0f) continue;
    const uint32_t seed = e.seed + static_cast<uint32_t>(bi) * 7919u;
    const glm::vec3 body = u.feet + kUp * (h * 0.5f);
    if (tau < 0.22f) {
      const float f = 1.0f - ease(0.0f, 0.22f, tau);
      streaks_.push_back(streak(pulled(body, eye, kPull), glm::vec3(0.0f), 1.0f * k * (0.5f + 0.5f * f), f, kCore, 2.6f));
    }
    if (tau < 0.6f) {
      const float r = (0.3f + 0.9f * easeOut(0.0f, 0.5f, tau)) * k;
      combat(discFirst_, discCount_, scaled(pulled(u.feet + kUp * 0.05f, eye, kGroundPull), {r, 1.0f, r}), kModeRing, tau, 0.5f, 0.8f * (1.0f - ease(0.1f, 0.6f, tau)), kViolet,
             0.0f, glm::vec4(kCore, 0.85f), u.feet, VfxBlend::Additive);
    }
    // bone shards flung out and down
    for (int j = 0; j < 12 && tau < 0.9f; ++j) {
      const uint32_t n = static_cast<uint32_t>(j) + 300u;
      const float a = hash01(seed, n, 1) * kTau, speed = 1.2f + 1.6f * hash01(seed, n, 2), lift = 1.0f + 2.0f * hash01(seed, n, 3);
      const glm::vec3 p = body + glm::vec3(std::cos(a) * speed * tau, lift * tau - 4.0f * tau * tau, std::sin(a) * speed * tau);
      if (p.y < u.feet.y + 0.05f) continue;
      shards_.push_back(puff(pulled(p, eye, kPull), 0.09f + 0.05f * hash01(seed, n, 4), a + tau * 9.0f, hash01(seed, n, 5) * 37.0f, 0.9f * (1.0f - ease(0.5f, 0.9f, tau)), kBone));
    }
    if (lit < 4 && tau < 0.8f) {
      ++lit;
      lights.push_back({body, {0.6f, 0.42f, 1.0f}, 8.0f * (1.0f - ease(0.1f, 0.8f, tau)), 2.6f * k});
    }
  }
}

// --- Imagem Espelhada --------------------------------------------------------------------------------------------------

void ConjurerFx::buildMirrorBurst(const Effect& e, float now, const Camera& camera, VfxFrame& frame, std::vector<VfxLight>& lights) {
  if (e.look >= 2) return buildMirrorBurst2(e, now, camera, frame, lights);
  const CombatDraw combat{frame};
  const HolyDraw holy{frame};
  const glm::vec3 eye = camera.position;
  const float h = e.height, k = std::clamp(h / 2.0f, 0.7f, 1.4f);
  const glm::vec3 chest = e.centre + kUp * (h * 0.5f);
  const float begin = e.impact - kMirrorLead, age = now - e.impact, t = now - begin;
  const float gather = ease(begin, e.impact, now);
  // motes orbit the ally while it gathers, then a flash and a ring as the copies step out
  for (int i = 0; i < 30; ++i) {
    const uint32_t n = static_cast<uint32_t>(i);
    const float phase = std::fmod(hash01(e.seed, n, 1) + t * 0.9f, 1.0f), ang = hash01(e.seed, n, 2) * kTau + t * 3.0f;
    const float r = (0.3f + 0.6f * hash01(e.seed, n, 3)) * k * (age >= 0.0f ? 1.0f + 2.5f * easeOut(0.0f, 0.5f, age) : 1.0f);
    const glm::vec3 p = e.centre + glm::vec3(std::cos(ang) * r, h * (0.1f + phase * 1.0f), std::sin(ang) * r);
    const float alpha = std::sin(kPi * phase) * (age >= 0.0f ? 1.0f - ease(0.3f, 1.0f, age) : gather);
    if (alpha > 0.002f) motes_.push_back(mote(pulled(p, eye, kPull), 0.1f * k, alpha, (i & 1) ? kViolet : kCore));
  }
  if (age >= 0.0f) {
    if (age < 0.22f) streaks_.push_back(streak(pulled(chest, eye, kPull), glm::vec3(0.0f), 1.3f * k * (1.0f - age), 1.0f - ease(0.0f, 0.22f, age), kCore, 2.4f));
    if (age < 0.7f) {
      const float r = (0.3f + 1.6f * easeOut(0.0f, 0.55f, age)) * k;
      combat(discFirst_, discCount_, scaled(pulled(e.centre + kUp * 0.045f, eye, kGroundPull), {r, 1.0f, r}), kModeRing, age, 0.55f, 0.8f * (1.0f - ease(0.15f, 0.7f, age)), kViolet,
             0.0f, glm::vec4(kCore, 0.9f), e.centre, VfxBlend::Additive);
    }
  }
  const float intensity = age >= 0.0f ? 14.0f * (1.0f - ease(0.0f, 0.5f, age)) + 3.0f * (1.0f - ease(0.5f, 1.2f, age)) : 2.0f + 5.0f * gather;
  if (intensity > 0.01f) lights.push_back({chest, {0.62f, 0.45f, 1.0f}, intensity, 3.0f * k});
}

void ConjurerFx::buildMirror(const Effect& e, float now, const Camera& camera, VfxFrame& frame, std::vector<VfxLight>& lights) {
  if (e.look >= 2) return buildMirror2(e, now, camera, frame, lights);
  const CombatDraw combat{frame};
  const HolyDraw holy{frame};
  const glm::vec3 eye = camera.position;
  const float h = e.height, k = std::clamp(h / 2.0f, 0.7f, 1.4f);
  const float t = now - e.start;
  const float in = ease(e.start, e.start + 0.4f, now), out = e.endAt < 0.0f ? 1.0f : 1.0f - ease(e.endAt, e.endAt + 0.6f, now);
  const float env = in * out;
  const glm::vec3 toward = flatDir(camera.position - e.centre, glm::vec3(0.0f, 0.0f, 1.0f));
  for (int slot = 0; slot < e.copies && env > 0.002f; ++slot) {
    const glm::vec3 feet = copyFeet(e.centre, slot, e.copies, camera, t);
    const float breathe = 1.0f + 0.03f * std::sin(t * 2.2f + static_cast<float>(slot));
    const float hover = 0.06f + 0.04f * std::sin(t * 1.7f + static_cast<float>(slot) * 1.3f);
    // the hooded shape, facing the eye, hollow violet energy with a brighter heart
    const glm::vec3 base = pulled(feet + kUp * hover, eye, kGroundPull);
    const float yaw = std::atan2(toward.x, toward.z);
    const glm::mat4 m = at(base) * glm::rotate(glm::mat4(1.0f), yaw, kUp) * glm::scale(glm::mat4(1.0f), {0.42f * k * breathe, h * 0.95f, 0.42f * k * breathe});
    combat(phantomFirst_, phantomCount_, m, kModeEnergy, t, 0.5f, 0.55f * env, kViolet, 0.18f, glm::vec4(kCore, 0.0f), e.centre, VfxBlend::Additive);
    const glm::mat4 inner = at(base + kUp * 0.1f) * glm::rotate(glm::mat4(1.0f), yaw, kUp) * glm::scale(glm::mat4(1.0f), {0.26f * k, h * 0.8f, 0.26f * k});
    combat(phantomFirst_, phantomCount_, inner, kModeEnergy, t + 3.0f, 0.4f, 0.35f * env, kIndigo, 0.5f, glm::vec4(kViolet, 0.0f), e.centre, VfxBlend::Additive);
    // the halo at its feet and a few motes drifting off it
    holy(haloFirst_, haloCount_, at(pulled(feet + kUp * 0.06f, eye, kGroundPull)) * glm::rotate(glm::mat4(1.0f), t * 0.8f, kUp) * glm::scale(glm::mat4(1.0f), glm::vec3(0.5f * k)),
         kHolyLine, t, 0.7f, 0.6f * env, kViolet, kCore, 0.0f, e.centre);
    for (int i = 0; i < 6; ++i) {
      const uint32_t n = static_cast<uint32_t>(i + slot * 10);
      const float phase = std::fmod(hash01(e.seed, n, 1) + t * 0.35f, 1.0f), ang = hash01(e.seed, n, 2) * kTau + t * 0.9f, r = 0.3f * k;
      const glm::vec3 p = feet + glm::vec3(std::cos(ang) * r, h * (0.2f + phase * 1.0f), std::sin(ang) * r);
      motes_.push_back(mote(pulled(p, eye, kGroundPull), 0.07f * k, std::sin(kPi * phase) * env * 0.8f, kViolet));
    }
  }
  // a copy shattering: motes flung out from where it stood
  for (const auto& [when, slot] : e.shatters) {
    const float age = now - when;
    if (age < 0.0f || age > 0.9f) continue;
    const glm::vec3 feet = copyFeet(e.centre, slot, std::max(e.copies, slot + 1), camera, t);
    const glm::vec3 body = feet + kUp * (h * 0.5f);
    if (age < 0.2f) streaks_.push_back(streak(pulled(body, eye, kPull), glm::vec3(0.0f), 1.1f * k * (1.0f - age), 1.0f - ease(0.0f, 0.2f, age), kCore, 2.4f));
    for (int i = 0; i < 24; ++i) {
      const uint32_t n = static_cast<uint32_t>(i) + 500u + static_cast<uint32_t>(slot) * 100u;
      const float a = hash01(e.seed, n, 1) * kTau, lift = (hash01(e.seed, n, 2) - 0.3f) * h, speed = 0.8f + 1.2f * hash01(e.seed, n, 3);
      const glm::vec3 p = body + glm::vec3(std::cos(a) * speed * age, lift * age * 2.0f - 1.5f * age * age, std::sin(a) * speed * age);
      motes_.push_back(mote(pulled(p, eye, kPull), 0.09f * k, (1.0f - ease(0.3f, 0.9f, age)), (i & 1) ? kViolet : kCore));
    }
    lights.push_back({body, {0.62f, 0.45f, 1.0f}, 8.0f * (1.0f - ease(0.0f, 0.5f, age)), 2.5f});
  }
  if (e.copies > 0 && env > 0.0f) lights.push_back({e.centre + kUp * (h * 0.6f), {0.5f, 0.35f, 0.9f}, 2.2f * env, 3.0f * k});
}

// Imagem Espelhada 02 (2026-11-27, the user: "comece usando esses novos shaders para uma nova versão de mirror image"): the same
// spell out of the arcane kit's grey textures read through the purple ramp (VfxMaterial::ArcaneSurface), on real meshes only.
// The cast: two bands of runes close in round the ally, turning against each other, while a wall of energy burns in round it; on
// the beat the wall is eaten away outward, the bands fly apart, a ring of energy races out over the ground and shards of the
// broken image are flung off.
void ConjurerFx::buildMirrorBurst2(const Effect& e, float now, const Camera& camera, VfxFrame& frame, std::vector<VfxLight>& lights) {
  const SurfaceDraw surface{frame};
  const glm::vec3 eye = camera.position;
  const float h = e.height, k = std::clamp(h / 2.0f, 0.7f, 1.4f);
  const glm::vec3 chest = e.centre + kUp * (h * 0.5f);
  const float begin = e.impact - kMirrorLead, age = now - e.impact, t = now - begin;
  const float gather = ease(begin, e.impact, now), after = std::max(age, 0.0f);
  const float seed = hash01(e.seed, 0, 9) * 10.0f;
  const glm::vec3 base = pulled(e.centre, eye, kPull);
  // the wall of energy round the ally: it burns in while the spell gathers, swells and is eaten away after the beat
  {
    const float r = 0.58f * k * (1.0f + 0.9f * easeOut(0.0f, 0.5f, after)), tall = h * 1.08f;
    const float gone = age < 0.0f ? 1.0f - gather : ease(0.0f, 0.55f, age);
    surface(bandFirst_, bandCount_, scaled(base + kUp * (tall * 0.5f), {r, tall, r}), kSurfaceBody, t, 1.1f, 0.75f, {3.0f, 2.0f}, -0.45f, seed, 0.14f, 0.0f, gone, e.centre);
  }
  // the two bands of runes: they close in turning against each other, then fly apart, one up and one down
  for (int band = 0; band < 2; ++band) {
    const float side = band == 0 ? 1.0f : -1.0f;
    const float r = glm::mix(1.55f, 0.66f, gather) * k * (1.0f + 1.6f * easeOut(0.0f, 0.6f, after));
    const float y = h * (band == 0 ? 0.78f : 0.2f) + side * h * 0.35f * easeOut(0.0f, 0.6f, after);
    const float gone = age < 0.0f ? 1.0f - ease(begin, begin + kMirrorLead * 0.6f, now) : ease(0.1f, 0.7f, age);
    const glm::mat4 m = at(base + kUp * y) * glm::rotate(glm::mat4(1.0f), side * 0.12f, glm::vec3(1.0f, 0.0f, 0.0f)) * glm::scale(glm::mat4(1.0f), {r, 0.3f * k, r});
    surface(bandFirst_, bandCount_, m, kSurfaceRunes, t, 1.5f, 0.95f, {2.0f, 1.0f}, side * 0.55f, seed + static_cast<float>(band), 0.0f, 0.0f, gone, e.centre);
  }
  if (age >= 0.0f) {
    // the ring of energy racing out over the ground, and a second, slower, at the chest
    for (int ring = 0; ring < 2; ++ring) {
      const float a = age - 0.08f * static_cast<float>(ring);
      if (a < 0.0f || a > 0.9f) continue;
      const float r = (0.35f + (ring == 0 ? 2.1f : 1.3f) * easeOut(0.0f, 0.7f, a)) * k;
      const glm::vec3 centre = ring == 0 ? pulled(e.centre + kUp * 0.12f, eye, kGroundPull) : pulled(chest, eye, kPull);
      surface(ringTubeFirst_, ringTubeCount_, scaled(centre, {r, 1.6f * k, r}), kSurfaceTrail, t, 1.6f, 1.0f - ease(0.25f, 0.9f, a), {4.0f, 1.0f}, 1.4f,
              seed + 3.0f * static_cast<float>(ring), 0.06f, 0.0f, ease(0.3f, 0.9f, a) * 0.8f, e.centre);
    }
    // shards of the broken image flung off, turning, burning away as they go
    for (int i = 0; i < 14 && age < 1.0f; ++i) {
      const uint32_t n = static_cast<uint32_t>(i) + 40u;
      const float a = (static_cast<float>(i) + hash01(e.seed, n, 1)) / 14.0f * kTau, speed = (1.4f + 1.6f * hash01(e.seed, n, 2)) * k;
      const float lift = (hash01(e.seed, n, 3) - 0.35f) * h * 1.2f, travel = easeOut(0.0f, 0.9f, age);
      const glm::vec3 p = chest + glm::vec3(std::cos(a) * speed * travel, lift * travel - 0.9f * age * age, std::sin(a) * speed * travel);
      const float size = (0.07f + 0.07f * hash01(e.seed, n, 4)) * k;
      const glm::vec3 axis = glm::normalize(glm::vec3(hash01(e.seed, n, 5) - 0.5f, 1.0f, hash01(e.seed, n, 6) - 0.5f));
      const glm::mat4 m = at(pulled(p, eye, kPull)) * glm::rotate(glm::mat4(1.0f), a + age * (5.0f + 6.0f * hash01(e.seed, n, 7)), axis) *
                          glm::scale(glm::mat4(1.0f), {size * 0.55f, size * 1.5f, size * 0.55f});
      surface(crystalFirst_, crystalCount_, m, kSurfaceBody, t, 1.5f, 1.0f, {1.5f, 1.5f}, -0.3f, seed + static_cast<float>(i), 0.1f, 1.0f, ease(0.45f, 1.0f, age), e.centre);
    }
  }
  const float intensity = age >= 0.0f ? 14.0f * (1.0f - ease(0.0f, 0.5f, age)) + 3.0f * (1.0f - ease(0.5f, 1.2f, age)) : 2.0f + 5.0f * gather;
  if (intensity > 0.01f) lights.push_back({chest, {0.66f, 0.3f, 1.0f}, intensity, 3.0f * k});
}

// The copies standing: each a body of energy (the smoke rising over it, the cells' cracks lit in it, a bright rim), a slower
// heart inside it, a band of runes turning at its feet and a tilted one at its chest, shards in orbit. It burns in when it
// appears and is eaten away when it ends; a copy that takes a hit breaks: its body swells and burns away, a ring of energy and
// its shards fly off.
void ConjurerFx::buildMirror2(const Effect& e, float now, const Camera& camera, VfxFrame& frame, std::vector<VfxLight>& lights) {
  const SurfaceDraw surface{frame};
  const glm::vec3 eye = camera.position;
  const float h = e.height, k = std::clamp(h / 2.0f, 0.7f, 1.4f);
  const float t = now - e.start;
  const float appear = ease(e.start, e.start + 0.6f, now), leave = e.endAt < 0.0f ? 0.0f : ease(e.endAt, e.endAt + 0.6f, now);
  const float gone = std::max(1.0f - appear, leave), env = appear * (1.0f - leave);
  const glm::vec3 toward = flatDir(camera.position - e.centre, glm::vec3(0.0f, 0.0f, 1.0f));
  const float yaw = std::atan2(toward.x, toward.z), seed0 = hash01(e.seed, 0, 9) * 10.0f;
  auto body = [&](glm::vec3 feet, float slotSeed, float tt, float swell, float eaten, float light) {
    const glm::vec3 base = pulled(feet, eye, kGroundPull);
    const glm::mat4 turn = glm::rotate(glm::mat4(1.0f), yaw, kUp);
    const glm::mat4 m = at(base) * turn * glm::scale(glm::mat4(1.0f), {0.42f * k * swell, h * 0.95f, 0.42f * k * swell});
    surface(phantomFirst_, phantomCount_, m, kSurfaceBody, tt, 1.0f * light, 0.85f, {2.0f, 2.4f}, -0.2f, slotSeed, 0.13f, 0.6f, eaten, e.centre);
    const glm::mat4 inner = at(base + kUp * 0.1f) * turn * glm::scale(glm::mat4(1.0f), {0.25f * k * swell, h * 0.8f, 0.25f * k * swell});
    surface(phantomFirst_, phantomCount_, inner, kSurfaceBody, tt * 0.7f + 3.0f, 0.75f * light, 0.5f, {1.0f, 1.4f}, -0.32f, slotSeed + 4.0f, 0.2f, 0.0f, eaten, e.centre);
  };
  for (int slot = 0; slot < e.copies && gone < 0.999f; ++slot) {
    const float fs = static_cast<float>(slot), slotSeed = seed0 + fs * 1.7f;
    const glm::vec3 feet = copyFeet(e.centre, slot, e.copies, camera, t);
    const float sway = 1.0f + 0.03f * std::sin(t * 2.2f + fs), hover = 0.06f + 0.04f * std::sin(t * 1.7f + fs * 1.3f);
    body(feet + kUp * hover, slotSeed, t, sway, gone, 1.0f);
    // the runes: a band turning at its feet, a tilted one at its chest turning the other way
    const glm::vec3 base = pulled(feet, eye, kGroundPull);
    surface(bandFirst_, bandCount_, scaled(base + kUp * 0.16f, {0.52f * k, 0.2f * k, 0.52f * k}), kSurfaceRunes, t, 1.3f, 0.9f, {2.0f, 1.0f}, 0.16f, slotSeed, 0.0f, 0.0f, gone,
            e.centre);
    const glm::mat4 tilted = at(base + kUp * (h * 0.62f + hover)) * glm::rotate(glm::mat4(1.0f), 0.3f, glm::vec3(std::cos(fs * 2.0f), 0.0f, std::sin(fs * 2.0f))) *
                             glm::scale(glm::mat4(1.0f), {0.46f * k, 0.13f * k, 0.46f * k});
    surface(bandFirst_, bandCount_, tilted, kSurfaceRunes, t, 1.1f, 0.7f, {2.0f, 1.0f}, -0.22f, slotSeed + 2.0f, 0.0f, 0.0f, gone, e.centre);
    // three shards in orbit
    for (int i = 0; i < 3; ++i) {
      const float fi = static_cast<float>(i), ang = t * (0.9f + 0.15f * fi) + fi * kTau / 3.0f + fs;
      const glm::vec3 p = feet + glm::vec3(std::cos(ang) * 0.5f * k, h * (0.35f + 0.22f * fi) + 0.08f * std::sin(t * 1.3f + fi * 2.0f), std::sin(ang) * 0.5f * k);
      const float size = 0.075f * k;
      const glm::mat4 m = at(pulled(p, eye, kGroundPull)) * glm::rotate(glm::mat4(1.0f), t * 1.6f + fi, glm::normalize(glm::vec3(0.3f, 1.0f, 0.2f))) *
                          glm::scale(glm::mat4(1.0f), {size * 0.55f, size * 1.5f, size * 0.55f});
      surface(crystalFirst_, crystalCount_, m, kSurfaceBody, t, 1.4f, 0.95f, {1.5f, 1.5f}, -0.3f, slotSeed + fi, 0.1f, 1.0f, gone, e.centre);
    }
  }
  // a copy breaking
  for (const auto& [when, slot] : e.shatters) {
    const float age = now - when;
    if (age < 0.0f || age > 0.9f) continue;
    const float fs = static_cast<float>(slot), slotSeed = seed0 + fs * 1.7f;
    const glm::vec3 feet = copyFeet(e.centre, slot, std::max(e.copies, slot + 1), camera, t);
    const glm::vec3 mid = feet + kUp * (h * 0.5f);
    body(feet + kUp * 0.06f, slotSeed, t, 1.0f + 0.5f * easeOut(0.0f, 0.5f, age), ease(0.0f, 0.5f, age), 1.0f + 1.5f * (1.0f - ease(0.0f, 0.3f, age)));
    {
      const float r = (0.3f + 1.4f * easeOut(0.0f, 0.6f, age)) * k;
      const glm::mat4 m = at(pulled(mid, eye, kPull)) * glm::rotate(glm::mat4(1.0f), 0.5f * (hash01(e.seed, static_cast<uint32_t>(slot), 8) - 0.5f), glm::vec3(1.0f, 0.0f, 0.0f)) *
                          glm::scale(glm::mat4(1.0f), {r, 1.5f * k, r});
      surface(ringTubeFirst_, ringTubeCount_, m, kSurfaceTrail, t, 1.6f, 1.0f - ease(0.2f, 0.8f, age), {4.0f, 1.0f}, 1.4f, slotSeed, 0.06f, 0.0f, ease(0.3f, 0.85f, age) * 0.8f,
              e.centre);
    }
    for (int i = 0; i < 16; ++i) {
      const uint32_t n = static_cast<uint32_t>(i) + 500u + static_cast<uint32_t>(slot) * 100u;
      const float a = hash01(e.seed, n, 1) * kTau, lift = (hash01(e.seed, n, 2) - 0.3f) * h, speed = 0.9f + 1.3f * hash01(e.seed, n, 3);
      const glm::vec3 p = mid + glm::vec3(std::cos(a) * speed * age, lift * age * 2.0f - 1.5f * age * age, std::sin(a) * speed * age);
      const float size = (0.06f + 0.06f * hash01(e.seed, n, 4)) * k;
      const glm::vec3 axis = glm::normalize(glm::vec3(hash01(e.seed, n, 5) - 0.5f, 1.0f, hash01(e.seed, n, 6) - 0.5f));
      const glm::mat4 m = at(pulled(p, eye, kPull)) * glm::rotate(glm::mat4(1.0f), a + age * (6.0f + 6.0f * hash01(e.seed, n, 7)), axis) *
                          glm::scale(glm::mat4(1.0f), {size * 0.55f, size * 1.5f, size * 0.55f});
      surface(crystalFirst_, crystalCount_, m, kSurfaceBody, t, 1.5f, 1.0f, {1.5f, 1.5f}, -0.3f, slotSeed + static_cast<float>(i), 0.1f, 1.0f, ease(0.4f, 0.9f, age), e.centre);
    }
    lights.push_back({mid, {0.66f, 0.3f, 1.0f}, 8.0f * (1.0f - ease(0.0f, 0.5f, age)), 2.5f});
  }
  if (e.copies > 0 && env > 0.0f) lights.push_back({e.centre + kUp * (h * 0.6f), {0.55f, 0.25f, 0.9f}, 2.2f * env, 3.0f * k});
}

// --- Detonar Invocação -----------------------------------------------------------------------------------------------------

void ConjurerFx::buildDetonate(const Effect& e, float now, const Camera& camera, VfxFrame& frame, std::vector<VfxLight>& lights) {
  const CombatDraw combat{frame};
  const HolyDraw holy{frame};
  const glm::vec3 eye = camera.position;
  const float R = e.radius, h = e.height, k = std::clamp(h / 2.0f, 0.7f, 1.4f);
  const glm::vec3 body = e.centre + kUp * (h * 0.5f);
  const float begin = e.impact - kDetonateLead, age = now - e.impact, t = now - begin;
  const float gather = ease(begin, e.impact, now);
  if (age < 0.0f) {
    // energy drawn into the summon: motes converging, its shell swelling and brightening
    for (int i = 0; i < 40; ++i) {
      const uint32_t n = static_cast<uint32_t>(i);
      const float phase = std::fmod(hash01(e.seed, n, 1) + t * 1.4f, 1.0f), ang = hash01(e.seed, n, 2) * kTau + phase * 2.0f;
      const float r = glm::mix(R * 0.8f, 0.1f, phase);
      const glm::vec3 p = e.centre + glm::vec3(std::cos(ang) * r, glm::mix(0.1f, h * 0.5f, phase), std::sin(ang) * r);
      motes_.push_back(mote(pulled(p, eye, kGroundPull), 0.1f, std::sin(kPi * phase) * gather, (i & 1) ? kViolet : kCore));
    }
    const float swell = 0.45f * k * (1.0f + 0.6f * gather) * (1.0f + 0.05f * std::sin(t * 18.0f));
    combat(sphereFirst_, sphereCount_, scaled(pulled(body, eye, kPull * 0.5f), glm::vec3(swell, swell * 1.3f, swell)), kModeEnergy, t, 0.5f * (0.4f + 0.6f * gather), 0.5f * gather,
           kViolet, 0.3f, glm::vec4(kCore, 0.0f), e.centre, VfxBlend::Additive);
    lights.push_back({body, {0.62f, 0.45f, 1.0f}, 2.0f + 10.0f * gather, 3.0f * k});
    return;
  }
  // the blast: a flash, a dark pressure shell to the edge, two rings, rays, ash lifting, embers of violet; the light flares
  if (age < 0.25f) streaks_.push_back(streak(pulled(body, eye, kPull), glm::vec3(0.0f), 2.0f * k * (0.6f + 0.4f * (1.0f - age / 0.25f)), 1.0f - ease(0.0f, 0.25f, age), kCore, 3.0f));
  if (age < kDetonateSpread + 0.2f) {
    const float r = 0.3f + (R - 0.3f) * easeOut(0.0f, kDetonateSpread + 0.05f, age);
    combat(sphereFirst_, sphereCount_, scaled(body, glm::vec3(r, r * 0.8f, r)), kModeEnergy, age, 0.6f, 0.6f * (1.0f - ease(0.1f, kDetonateSpread + 0.2f, age)), kViolet, 0.03f,
           glm::vec4(kCore, 0.0f), e.centre, VfxBlend::Additive);
  }
  for (int ring = 0; ring < 2; ++ring) {
    const float a = age - 0.1f * static_cast<float>(ring);
    if (a < 0.0f || a > 0.85f) continue;
    const float r = 0.4f + (R * (1.05f - 0.08f * static_cast<float>(ring)) - 0.4f) * easeOut(0.0f, 0.5f, a);
    combat(discFirst_, discCount_, scaled(pulled(e.centre + kUp * 0.045f, eye, kGroundPull), {r, 1.0f, r}), kModeRing, a, ring == 0 ? 0.65f : 0.4f,
           (ring == 0 ? 0.85f : 0.5f) * (1.0f - ease(0.2f, 0.85f, a)), ring == 0 ? kViolet : kIndigo, 0.0f, glm::vec4(kCore, 0.9f), e.centre, VfxBlend::Additive);
  }
  constexpr int kRays = 20;
  if (age < 0.8f)
    for (int i = 0; i < kRays; ++i) {
      const uint32_t n = static_cast<uint32_t>(i) + 100u;
      const float a = (static_cast<float>(i) + hash01(e.seed, n, 1) * 0.7f) / kRays * kTau;
      const glm::vec3 dir{std::cos(a), 0.0f, std::sin(a)};
      const float reach = R * (0.9f + 0.2f * hash01(e.seed, n, 2));
      const float head = 0.3f + reach * easeOut(0.0f, 0.5f, age);
      const float len = std::min(head - 0.2f, 0.8f + 0.9f * hash01(e.seed, n, 3));
      if (len <= 0.05f) continue;
      streaks_.push_back(streak(pulled(e.centre + dir * (head - len * 0.5f) + kUp * 0.12f, eye, kGroundPull), dir * len, 0.07f, 1.0f - ease(0.25f, 0.8f, age), kViolet, 2.4f));
    }
  for (int i = 0; i < 24; ++i) {  // ash
    const uint32_t n = static_cast<uint32_t>(i) + 400u;
    const float a = hash01(e.seed, n, 1) * kTau, r = R * (0.1f + 0.8f * hash01(e.seed, n, 2));
    const float life = 1.6f * (0.8f + 0.4f * hash01(e.seed, n, 3)), s = (age - (r / R) * kDetonateSpread) / life;
    if (s < 0.0f || s > 1.0f) continue;
    const glm::vec3 p = e.centre + glm::vec3(std::cos(a) * r, 0.2f + 1.4f * easeOut(0.0f, 1.0f, s), std::sin(a) * r);
    puffs_.push_back(puff(pulled(p, eye, kGroundPull), 0.5f + 0.8f * s, a + age * 0.6f, hash01(e.seed, n, 4) * 37.0f, 0.45f * ease(0.0f, 0.1f, s) * (1.0f - ease(0.3f, 1.0f, s)), kAsh));
  }
  for (int i = 0; i < 30 && age < 1.4f; ++i) {  // embers of violet thrown up and out
    const uint32_t n = static_cast<uint32_t>(i) + 600u;
    const float a = hash01(e.seed, n, 1) * kTau, out = 0.6f + 1.4f * hash01(e.seed, n, 2), lift = 1.5f + 2.5f * hash01(e.seed, n, 3);
    const glm::vec3 p = body + glm::vec3(std::cos(a) * out * age * 1.5f, lift * age - 3.0f * age * age, std::sin(a) * out * age * 1.5f);
    if (p.y < e.centre.y + 0.05f) continue;
    motes_.push_back(mote(pulled(p, eye, kGroundPull), 0.1f, 1.0f - ease(0.5f, 1.4f, age), (i & 1) ? kViolet : kCore));
  }
  lights.push_back({body, {0.65f, 0.45f, 1.0f}, 28.0f * (1.0f - ease(0.0f, 0.4f, age)) + 6.0f * (1.0f - ease(0.4f, 1.6f, age)), glm::mix(3.0f, R * 1.3f, ease(0.0f, kDetonateSpread, age))});
  // a flash on every body the blast reaches
  for (size_t bi = 0; bi < e.bodies.size(); ++bi) {
    const Target& u = e.bodies[bi];
    const float hu = bodyHeight(u.height), ku = std::clamp(hu / 2.0f, 0.7f, 1.4f);
    const float dist = glm::length(glm::vec2(u.feet.x - e.centre.x, u.feet.z - e.centre.z));
    const float tau = age - std::min(dist / R, 1.0f) * kDetonateSpread;
    if (tau < 0.0f || tau > 0.6f) continue;
    const glm::vec3 b = u.feet + kUp * (hu * 0.5f);
    if (tau < 0.2f) streaks_.push_back(streak(pulled(b, eye, kPull), glm::vec3(0.0f), 1.1f * ku * (1.0f - tau), 1.0f - ease(0.0f, 0.2f, tau), kCore, 2.6f));
    const float r = (0.3f + 0.9f * easeOut(0.0f, 0.5f, tau)) * ku;
    combat(discFirst_, discCount_, scaled(pulled(u.feet + kUp * 0.05f, eye, kGroundPull), {r, 1.0f, r}), kModeRing, tau, 0.5f, 0.8f * (1.0f - ease(0.1f, 0.6f, tau)), kViolet, 0.0f,
           glm::vec4(kCore, 0.85f), u.feet, VfxBlend::Additive);
  }
}

// --- Elo de Sacrifício -----------------------------------------------------------------------------------------------------

void ConjurerFx::buildBond(const Effect& e, float now, const Camera& camera, VfxFrame& frame, std::vector<VfxLight>& lights) {
  const CombatDraw combat{frame};
  const HolyDraw holy{frame};
  const glm::vec3 eye = camera.position;
  const float h = e.fromHeight, k = std::clamp(h / 2.0f, 0.7f, 1.4f);
  const glm::vec3 chest = e.from + kUp * (h * 0.55f);
  const float begin = e.impact - kBondLead, age = now - e.impact, t = now - begin;
  const float gather = ease(begin, e.impact, now);
  const float env = gather * (1.0f - ease(e.impact + 1.2f, e.impact + 2.0f, now));
  // the halo closing round the caster, dark motes drawn to its chest
  if (env > 0.002f) {
    const float r = glm::mix(1.1f, 0.45f, ease(begin, e.impact + 0.2f, now)) * k;
    const glm::vec3 side = flatDir(glm::vec3(camera.right.x, 0.0f, camera.right.z), glm::vec3(1.0f, 0.0f, 0.0f));
    const glm::vec3 fwd = flatDir(glm::vec3(camera.forward.x, 0.0f, camera.forward.z), glm::vec3(0.0f, 0.0f, 1.0f));

    // Back half: behind card
    glm::mat4 mBack(1.0f);
    mBack[0] = glm::vec4(side * r, 0.0f);
    mBack[1] = glm::vec4(0.0f, 1.0f, 0.0f, 0.0f);
    mBack[2] = glm::vec4(fwd * r, 0.0f);
    mBack[3] = glm::vec4(chest, 1.0f);
    holy(halfHaloFirst_, halfHaloCount_, mBack, kHolyLine, t * 1.5f, 1.0f, env, kIndigo, kViolet, 0.0f, e.from);
    frame.draws.back().behindCard = true;
    frame.draws.back().cardAt = e.from;

    // Front half: in front of card
    glm::mat4 mFront(1.0f);
    mFront[0] = glm::vec4(side * r, 0.0f);
    mFront[1] = glm::vec4(0.0f, 1.0f, 0.0f, 0.0f);
    mFront[2] = glm::vec4(-fwd * r, 0.0f);
    mFront[3] = glm::vec4(chest, 1.0f);
    holy(halfHaloFirst_, halfHaloCount_, mFront, kHolyLine, t * 1.5f, 1.0f, env, kIndigo, kViolet, 0.0f, e.from);
    frame.draws.back().behindCard = false;
  }
  for (int i = 0; i < 20; ++i) {
    const uint32_t n = static_cast<uint32_t>(i);
    const float phase = std::fmod(hash01(e.seed, n, 1) + t * 1.1f, 1.0f), ang = hash01(e.seed, n, 2) * kTau + phase * 2.5f, r = glm::mix(1.2f, 0.1f, phase) * k;
    const glm::vec3 p = e.from + glm::vec3(std::cos(ang) * r, glm::mix(0.1f, h * 0.55f, phase), std::sin(ang) * r);
    motes_.push_back(mote(pulled(p, eye, kGroundPull), 0.09f * k, std::sin(kPi * phase) * env, (i & 1) ? kIndigo : kViolet));
  }
  // the chains: a tube from the caster's chest to each summon's chest, a pulse running along it at the impact
  for (size_t bi = 0; bi < e.bodies.size() && age >= -0.2f; ++bi) {
    const Target& u = e.bodies[bi];
    const float hu = bodyHeight(u.height);
    const glm::vec3 to = u.feet + kUp * (hu * 0.5f);
    const glm::vec3 mid = glm::mix(chest, to, 0.5f) + kUp * (0.6f + 0.15f * std::sin(t * 2.0f + static_cast<float>(bi)));
    const three::CatmullRom curve{{chest, glm::mix(chest, mid, 0.5f), mid, glm::mix(mid, to, 0.5f), to}};
    const std::vector<VfxVertex> tube = vfxgeo::tube(curve, 36, 0.045f * k, 6);
    const float chainEnv = ease(e.impact - 0.2f, e.impact + 0.1f, now) * (1.0f - ease(e.impact + 1.3f, e.impact + 2.0f, now));
    holy(frame.addVertices(tube), static_cast<uint32_t>(tube.size()), glm::mat4(1.0f), kHolyTube, t, 0.9f, chainEnv, kIndigo, kViolet, 0.0f, e.from);
    // the pulse: a bright bead running from the caster to the summon
    if (age >= 0.0f && age < 0.8f) {
      const glm::vec3 bead = curve.getPoint(easeOut(0.0f, 0.8f, age));
      streaks_.push_back(streak(pulled(bead, eye, kGroundPull), glm::vec3(0.0f), 0.3f, 1.0f - ease(0.6f, 0.8f, age), kCore, 2.6f));
    }
    if (age >= 0.7f && age < 1.2f) {  // it lands: a ring at the summon's feet
      const float tau = age - 0.7f, r = 0.3f + 0.7f * easeOut(0.0f, 0.4f, tau);
      combat(discFirst_, discCount_, scaled(pulled(u.feet + kUp * 0.05f, eye, kGroundPull), {r, 1.0f, r}), kModeRing, tau, 0.5f, 0.7f * (1.0f - ease(0.1f, 0.5f, tau)), kViolet,
             0.0f, glm::vec4(kCore, 0.85f), u.feet, VfxBlend::Additive);
    }
  }
  if (env > 0.0f) lights.push_back({chest, {0.45f, 0.3f, 0.9f}, 6.0f * env + (age >= 0.0f ? 8.0f * (1.0f - ease(0.0f, 0.4f, age)) : 0.0f), 3.5f * k});
}

void ConjurerFx::buildTwinResonance(const Effect& e, float now, const Camera& camera, VfxFrame& frame, std::vector<VfxLight>& lights) {
  if (e.bodies.size() != 2 || now < e.start) return;
  const HolyDraw holy{frame};
  const glm::vec3 eye = camera.position;
  const float age = std::max(0.0f, now - e.start);
  const float fade = e.endAt < 0.0f ? 1.0f : 1.0f - ease(e.endAt, e.endAt + 0.35f, now);
  const Target& a = e.bodies[0];
  const Target& b = e.bodies[1];
  const glm::vec3 from = a.feet + kUp * (bodyHeight(a.height) * 0.56f);
  const glm::vec3 to = b.feet + kUp * (bodyHeight(b.height) * 0.56f);
  const glm::vec3 side = flatDir(glm::cross(to - from, kUp), glm::vec3(1.0f, 0.0f, 0.0f));
  const float pulse = std::fmod(age, 2.0f) / 2.0f;
  const int filaments = e.tier >= 4 ? 3 : e.tier >= 2 ? 2 : 1;
  for (int strand = 0; strand < filaments; ++strand) {
    const float offset = (static_cast<float>(strand) - (filaments - 1) * 0.5f) * (e.tier >= 4 ? 0.12f : 0.07f);
    const glm::vec3 lift = kUp * (0.18f + 0.035f * e.tier);
    const glm::vec3 c1 = glm::mix(from, to, 0.32f) + lift + side * offset;
    const glm::vec3 c2 = glm::mix(from, to, 0.68f) + lift - side * offset;
    const three::CatmullRom curve{{from + side * offset, c1, c2, to + side * offset}};
    const std::vector<VfxVertex> tube = vfxgeo::tube(curve, e.tier >= 4 ? 44 : 32, (0.025f + 0.006f * std::min(e.tier, 5)) * (strand == 0 ? 1.0f : 0.65f), 5);
    holy(frame.addVertices(tube), static_cast<uint32_t>(tube.size()), glm::mat4(1.0f), kHolyTube, age, 0.8f,
         fade * (strand == 0 ? 0.9f : 0.62f), kResonanceAmber, kResonanceCore, 0.0f, from);
    const glm::vec3 bead = curve.getPoint(std::fmod(pulse + strand * 0.16f, 1.0f));
    streaks_.push_back(streak(pulled(bead, eye, kPull), glm::vec3(0.0f), 0.23f + 0.05f * e.tier, fade, kResonanceCore, 2.6f));
    for (int i = 0; i < 5; ++i) {
      const uint32_t n = static_cast<uint32_t>(i + strand * 5);
      const float phase = std::fmod(pulse + hash01(e.seed, n, 1), 1.0f);
      motes_.push_back(mote(pulled(curve.getPoint(phase), eye, kPull), 0.04f, fade * (1.0f - phase * 0.35f), kResonanceAmber));
    }
  }
  const float intensity = fade * (2.2f + 2.2f * (0.5f + 0.5f * std::sin(pulse * kTau)));
  lights.push_back({from, {1.0f, 0.43f, 0.08f}, intensity, 1.8f});
  lights.push_back({to, {1.0f, 0.43f, 0.08f}, intensity, 1.8f});
}

// --- Pesadelo ----------------------------------------------------------------------------------------------------------

void ConjurerFx::buildNightmare(const Effect& e, float now, const Camera& camera, VfxFrame& frame, std::vector<VfxLight>& lights) {
  const CombatDraw combat{frame};
  const HolyDraw holy{frame};
  const glm::vec3 eye = camera.position;
  const float R = e.radius;
  const float begin = e.impact - kNightmareLead, age = now - e.impact, t = now - begin;
  const float gather = ease(begin, e.impact, now);
  const float env = ease(begin, begin + 0.3f, now) * (1.0f - ease(e.impact + 1.4f, e.impact + 2.4f, now));
  // the cloud: dark puffs rolling low over the whole area, denser as it gathers, lifting and thinning as it goes
  for (int i = 0; i < 46; ++i) {
    const uint32_t n = static_cast<uint32_t>(i);
    const float a = hash01(e.seed, n, 1) * kTau + t * 0.25f * (hash01(e.seed, n, 2) > 0.5f ? 1.0f : -1.0f), r = R * (0.1f + 0.85f * hash01(e.seed, n, 3));
    const float y = 0.5f + 0.9f * hash01(e.seed, n, 4) + 0.15f * std::sin(t * 1.4f + static_cast<float>(i)) + (age > 0.0f ? 0.5f * ease(0.8f, 2.4f, age) : 0.0f);
    const float size = 1.0f + 1.0f * hash01(e.seed, n, 5);
    const glm::vec3 p = e.centre + glm::vec3(std::cos(a) * r, y, std::sin(a) * r);
    puffs_.push_back(puff(pulled(p, eye, kGroundPull), size, a + t * 0.3f, hash01(e.seed, n, 6) * 37.0f, 0.55f * env * (age >= 0.0f ? 1.0f : 0.5f + 0.5f * gather), kShadow));
  }
  // the pool of violet under the cloud and its ring at the edge
  if (env > 0.002f) {
    const float rad = R * (0.5f + 0.5f * easeOut(begin, begin + 0.5f, now));
    holy(discFirst_, discCount_, scaled(pulled(e.centre + kUp * 0.045f, eye, kGroundPull), {rad, 1.0f, rad}), kHolyPool, t, 0.35f * (1.0f + (age >= 0.0f ? 1.5f * (1.0f - ease(0.0f, 0.5f, age)) : 0.0f)),
         0.6f * env, kIndigo, kViolet, age >= 0.0f ? 0.3f + 0.7f * easeOut(0.0f, kNightmareSpread, age) : 0.3f, e.centre);
  }
  // eyes of light opening in the dark: pairs of dots blinking
  for (int i = 0; i < 7; ++i) {
    const uint32_t n = static_cast<uint32_t>(i) + 200u;
    const float open = ease(begin + 0.1f + hash01(e.seed, n, 1) * 0.4f, begin + 0.5f + hash01(e.seed, n, 1) * 0.4f, now);
    const float blink = std::fmod(t * 0.7f + hash01(e.seed, n, 2), 1.0f) < 0.85f ? 1.0f : 0.0f;
    const float a = hash01(e.seed, n, 3) * kTau, r = R * (0.2f + 0.7f * hash01(e.seed, n, 4));
    const glm::vec3 p = e.centre + glm::vec3(std::cos(a) * r, 0.9f + 0.7f * hash01(e.seed, n, 5), std::sin(a) * r);
    const glm::vec3 side = flatDir(glm::vec3(camera.right.x, 0.0f, camera.right.z), glm::vec3(1.0f, 0.0f, 0.0f));
    const float alpha = open * blink * env;
    if (alpha > 0.002f) {
      streaks_.push_back(streak(pulled(p - side * 0.09f, eye, kGroundPull), glm::vec3(0.0f), 0.08f, alpha, kEye, 2.6f));
      streaks_.push_back(streak(pulled(p + side * 0.09f, eye, kGroundPull), glm::vec3(0.0f), 0.08f, alpha, kEye, 2.6f));
    }
  }
  // the light: violet, pulsing, flaring at the impact
  {
    const float pulse = 0.8f + 0.2f * std::sin(t * 7.0f);
    const float intensity = (2.0f + 5.0f * gather) * pulse + (age >= 0.0f ? 16.0f * (1.0f - ease(0.0f, 0.4f, age)) + 4.0f * (1.0f - ease(0.4f, 2.0f, age)) : 0.0f);
    if (env > 0.0f) lights.push_back({e.centre + kUp * 1.2f, {0.55f, 0.35f, 1.0f}, intensity * env, R * 1.2f});
  }
  if (age >= 0.0f) {
    if (age < 0.25f) streaks_.push_back(streak(pulled(e.centre + kUp * 0.9f, eye, kGroundPull), glm::vec3(0.0f), 1.8f * (1.0f - age), 1.0f - ease(0.0f, 0.25f, age), kViolet, 2.6f));
    if (age < 0.9f) {
      const float r = 0.4f + (R * 1.03f - 0.4f) * easeOut(0.0f, 0.55f, age);
      combat(discFirst_, discCount_, scaled(pulled(e.centre + kUp * 0.05f, eye, kGroundPull), {r, 1.0f, r}), kModeRing, age, 0.55f, 0.8f * (1.0f - ease(0.2f, 0.9f, age)), kViolet,
             0.0f, glm::vec4(kCore, 0.9f), e.centre, VfxBlend::Additive);
    }
  }
  // on each foe the terror reaches: tendrils of shadow rise round it, a flash, its own flicker of violet
  int lit = 0;
  for (size_t bi = 0; bi < e.bodies.size(); ++bi) {
    const Target& u = e.bodies[bi];
    const float h = bodyHeight(u.height), k = std::clamp(h / 2.0f, 0.7f, 1.4f);
    const float dist = glm::length(glm::vec2(u.feet.x - e.centre.x, u.feet.z - e.centre.z));
    const float tau = age - std::min(dist / R, 1.0f) * kNightmareSpread;
    if (tau < 0.0f) continue;
    const uint32_t seed = e.seed + static_cast<uint32_t>(bi) * 7919u;
    const glm::vec3 body = u.feet + kUp * (h * 0.5f);
    const float tenv = ease(0.0f, 0.15f, tau) * (1.0f - ease(1.0f, 1.7f, tau));
    if (tau < 0.22f) streaks_.push_back(streak(pulled(body, eye, kPull), glm::vec3(0.0f), 1.1f * k * (1.0f - tau), 1.0f - ease(0.0f, 0.22f, tau), kViolet, 2.6f));
    for (int j = 0; j < 4 && tenv > 0.002f; ++j) {
      const float a = hash01(seed, static_cast<uint32_t>(j) + 300u, 1) * kTau + tau * 0.8f, r = 0.35f * k;
      const float rise = easeOut(0.0f, 0.5f, tau) * h * (1.1f + 0.2f * hash01(seed, static_cast<uint32_t>(j) + 300u, 2));
      const glm::vec3 root = u.feet + glm::vec3(std::cos(a) * r, 0.0f, std::sin(a) * r);
      const glm::vec3 tip = u.feet + glm::vec3(std::cos(a + 1.2f) * r * 0.5f, rise, std::sin(a + 1.2f) * r * 0.5f);
      const three::CatmullRom curve{{root, glm::mix(root, tip, 0.35f) + glm::vec3(std::cos(a + 2.0f), 0.0f, std::sin(a + 2.0f)) * (0.2f * k), glm::mix(root, tip, 0.7f), tip}};
      const std::vector<VfxVertex> tube = vfxgeo::tube(curve, 16, 0.035f * k, 5);
      holy(frame.addVertices(tube), static_cast<uint32_t>(tube.size()), glm::mat4(1.0f), kHolyTube, tau, 0.8f, tenv * 0.9f, kIndigo, kViolet, 0.0f, u.feet);
    }
    for (int j = 0; j < 8; ++j) {
      const uint32_t n = static_cast<uint32_t>(j) + 500u;
      const float phase = std::fmod(hash01(seed, n, 1) + tau * 0.9f, 1.0f), ang = hash01(seed, n, 2) * kTau + tau * 2.0f, r = (0.2f + 0.2f * hash01(seed, n, 3)) * k;
      const glm::vec3 p = u.feet + glm::vec3(std::cos(ang) * r, h * (0.1f + phase * 1.1f), std::sin(ang) * r);
      motes_.push_back(mote(pulled(p, eye, kPull), 0.08f * k, std::sin(kPi * phase) * tenv, kViolet));
    }
    if (lit < 4 && tenv > 0.0f) {
      ++lit;
      lights.push_back({body, {0.55f, 0.35f, 1.0f}, 7.0f * tenv * (0.8f + 0.2f * std::sin(tau * 11.0f)), 2.6f * k});
    }
  }
}

// --- Fortalecer Invocações ---------------------------------------------------------------------------------------------------

void ConjurerFx::buildEmpower(const Effect& e, float now, const Camera& camera, VfxFrame& frame, std::vector<VfxLight>& lights) {
  const CombatDraw combat{frame};
  const HolyDraw holy{frame};
  const glm::vec3 eye = camera.position;
  const float h = e.fromHeight, k = std::clamp(h / 2.0f, 0.7f, 1.4f);
  const glm::vec3 chest = e.from + kUp * (h * 0.55f);
  const float begin = e.impact - kEmpowerLead, age = now - e.impact, t = now - begin;
  const float gather = ease(begin, e.impact, now);
  // the caster: motes gathering at the chest, a pulse out across the ground at the impact
  for (int i = 0; i < 22 && age < 0.2f; ++i) {
    const uint32_t n = static_cast<uint32_t>(i);
    const float phase = std::fmod(hash01(e.seed, n, 1) + t * 1.2f, 1.0f), ang = hash01(e.seed, n, 2) * kTau + phase * 2.5f, r = glm::mix(1.0f, 0.1f, phase) * k;
    const glm::vec3 p = e.from + glm::vec3(std::cos(ang) * r, glm::mix(0.1f, h * 0.55f, phase), std::sin(ang) * r);
    motes_.push_back(mote(pulled(p, eye, kGroundPull), 0.09f * k, std::sin(kPi * phase) * gather * (1.0f - ease(0.0f, 0.2f, age)), (i & 1) ? kViolet : kCore));
  }
  if (age >= 0.0f && age < 0.9f) {
    float reach = 2.0f;
    for (const Target& u : e.bodies) reach = std::max(reach, glm::length(glm::vec2(u.feet.x - e.from.x, u.feet.z - e.from.z)) + 1.0f);
    const float r = 0.3f + (reach - 0.3f) * easeOut(0.0f, 0.6f, age);
    combat(discFirst_, discCount_, scaled(pulled(e.from + kUp * 0.045f, eye, kGroundPull), {r, 1.0f, r}), kModeRing, age, 0.5f, 0.7f * (1.0f - ease(0.2f, 0.9f, age)), kViolet, 0.0f,
           glm::vec4(kCore, 0.9f), e.from, VfxBlend::Additive);
    if (age < 0.2f) streaks_.push_back(streak(pulled(chest, eye, kPull), glm::vec3(0.0f), 1.1f * k * (1.0f - age), 1.0f - ease(0.0f, 0.2f, age), kCore, 2.4f));
  }
  lights.push_back({chest, {0.62f, 0.45f, 1.0f}, 2.0f + 6.0f * gather * (1.0f - ease(0.3f, 1.0f, age)), 3.0f * k});
  // on each summon as the pulse reaches it: a violet shaft rises, a halo climbs the body, motes converge, a light
  int lit = 0;
  for (size_t bi = 0; bi < e.bodies.size(); ++bi) {
    const Target& u = e.bodies[bi];
    const float hu = bodyHeight(u.height), ku = std::clamp(hu / 2.0f, 0.7f, 1.4f);
    const float dist = glm::length(glm::vec2(u.feet.x - e.from.x, u.feet.z - e.from.z));
    const float tau = age - std::min(dist / 6.0f, 1.0f) * 0.4f;
    if (tau < 0.0f) continue;
    const uint32_t seed = e.seed + static_cast<uint32_t>(bi) * 7919u;
    const glm::vec3 body = u.feet + kUp * (hu * 0.5f);
    const float env = ease(0.0f, 0.12f, tau) * (1.0f - ease(1.0f, 1.8f, tau));
    if (env > 0.002f) {
      const float rise = easeOut(0.0f, 0.3f, tau), r = 0.34f * ku * (1.0f + 0.04f * std::sin(tau * 6.0f));
      holy(columnFirst_, columnCount_, scaled(u.feet, {r, hu * 1.5f * rise + 1e-3f, r}), kHolyShaft, tau, 0.35f, env, kViolet, kCore, 0.0f, u.feet);
      frame.draws.back().behindCard = true;
      frame.draws.back().cardAt = u.feet;
      holy(columnFirst_, columnCount_, scaled(u.feet, {r * 0.45f, hu * 1.35f * rise + 1e-3f, r * 0.45f}), kHolyShaft, tau, 0.3f, env * 0.8f, kCore,
           kCore, 0.0f, u.feet);
      frame.draws.back().behindCard = true;
      frame.draws.back().cardAt = u.feet;

      const float climb = ease(0.1f, 1.0f, tau);
      const float haloR = glm::mix(0.7f, 0.4f, climb) * ku;
      const glm::vec3 haloCenter = u.feet + kUp * glm::mix(0.08f, hu * 1.1f, climb);
      const glm::vec3 side = flatDir(glm::vec3(camera.right.x, 0.0f, camera.right.z), glm::vec3(1.0f, 0.0f, 0.0f));
      const glm::vec3 fwd = flatDir(glm::vec3(camera.forward.x, 0.0f, camera.forward.z), glm::vec3(0.0f, 0.0f, 1.0f));

      // Back half: curves away from camera, behind summon card
      glm::mat4 mBack(1.0f);
      mBack[0] = glm::vec4(side * haloR, 0.0f);
      mBack[1] = glm::vec4(0.0f, 1.0f, 0.0f, 0.0f);
      mBack[2] = glm::vec4(fwd * haloR, 0.0f);
      mBack[3] = glm::vec4(haloCenter, 1.0f);
      holy(halfHaloFirst_, halfHaloCount_, mBack, kHolyLine, tau * 2.5f, 1.0f, env, kViolet, kCore, 0.0f, u.feet);
      frame.draws.back().behindCard = true;
      frame.draws.back().cardAt = u.feet;

      // Front half: curves towards camera, in front of summon card
      glm::mat4 mFront(1.0f);
      mFront[0] = glm::vec4(side * haloR, 0.0f);
      mFront[1] = glm::vec4(0.0f, 1.0f, 0.0f, 0.0f);
      mFront[2] = glm::vec4(-fwd * haloR, 0.0f);
      mFront[3] = glm::vec4(haloCenter, 1.0f);
      holy(halfHaloFirst_, halfHaloCount_, mFront, kHolyLine, tau * 2.5f, 1.0f, env, kViolet, kCore, 0.0f, u.feet);
      frame.draws.back().behindCard = false;

      const float grow = ease(0.0f, 0.4f, tau), radius = 0.7f * ku * (0.6f + 0.4f * grow);
      holy(discFirst_, discCount_, scaled(u.feet + kUp * 0.035f, {radius, 1.0f, radius}), kHolyPool, tau, 0.4f, env, kViolet, kCore, 0.25f + 0.6f * grow,
           u.feet);
      frame.draws.back().underCards = true;
    }
    if (tau < 0.25f) streaks_.push_back(streak(pulled(body, eye, kPull), glm::vec3(0.0f), 1.0f * ku * (1.0f - tau), 1.0f - ease(0.0f, 0.25f, tau), kCore, 2.4f));
    for (int i = 0; i < 16; ++i) {
      const uint32_t n = static_cast<uint32_t>(i) + 200u;
      const float phase = std::fmod(hash01(seed, n, 1) + tau * 0.8f, 1.0f), ang = hash01(seed, n, 2) * kTau + phase * 3.0f, r = glm::mix(0.9f, 0.1f, phase) * ku;
      const glm::vec3 p = u.feet + glm::vec3(std::cos(ang) * r, glm::mix(hu * 1.2f, hu * 0.5f, phase), std::sin(ang) * r);
      motes_.push_back(mote(pulled(p, eye, kPull), 0.09f * ku, std::sin(kPi * phase) * env, (i & 1) ? kViolet : kCore));
    }
    if (lit < 4 && env > 0.0f) {
      ++lit;
      lights.push_back({body, {0.62f, 0.45f, 1.0f}, 7.0f * env, 2.8f * ku});
    }
  }
}

}  // namespace ember
