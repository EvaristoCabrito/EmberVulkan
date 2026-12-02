#include "render/vfx/LightingSpellFx.h"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <vector>

#include <glm/gtc/matrix_transform.hpp>

#include "render/VfxGeometry.h"
#include "world/LightingSpells.h"

namespace ember {

namespace {

constexpr float kPiF = std::numbers::pi_v<float>;
constexpr float kTau = 2.0f * kPiF;
constexpr glm::vec3 kUp{0.0f, 1.0f, 0.0f};
constexpr float kModeCombatSphere = 2.0f;

float easeSmooth(float edge0, float edge1, float x) {
  const float t = std::clamp((x - edge0) / std::max(edge1 - edge0, 1e-5f), 0.0f, 1.0f);
  return t * t * (3.0f - 2.0f * t);
}

float hash01(uint32_t seed, uint32_t i, uint32_t salt) {
  uint32_t h = seed ^ (i * 0x9e3779b9u) ^ (salt * 0x85ebca6bu);
  h ^= h >> 16;
  h *= 0x7feb352du;
  h ^= h >> 15;
  h *= 0x846ca68bu;
  h ^= h >> 16;
  return static_cast<float>(h & 0xFFFFFFu) / static_cast<float>(0x1000000u);
}

glm::vec3 safeFlatNormalize(glm::vec3 v, glm::vec3 fallback) {
  v.y = 0.0f;
  const float len2 = glm::dot(v, v);
  return len2 > 1e-6f ? (v / std::sqrt(len2)) : fallback;
}

const std::vector<VfxVertex>& sphereGeometry() {
  static const std::vector<VfxVertex> g = vfxgeo::sphere(1.0f, 20, 14);
  return g;
}

const std::vector<VfxVertex>& moteGeometry() {
  static const std::vector<VfxVertex> g = vfxgeo::octahedron(1.0f, 0);
  return g;
}

struct Mote3D {
  glm::vec3 pos{0.0f};
  float radius = 0.024f;
  float rotY = 0.0f;
  float rotX = 0.0f;
};

void push3dMotes(VfxFrame& frame, uint32_t& moteFirst, uint32_t& moteCount, bool& addedMote,
                 std::vector<Mote3D>& batch, float time, glm::vec3 tint, float intensity, float opacity, glm::vec3 sightAt) {
  if (batch.empty() || opacity <= 0.002f) {
    batch.clear();
    return;
  }
  if (!addedMote) {
    moteFirst = frame.addVertices(moteGeometry());
    moteCount = static_cast<uint32_t>(moteGeometry().size());
    addedMote = true;
  }
  const uint32_t firstInst = static_cast<uint32_t>(frame.instances.size());
  uint32_t emitted = 0;
  for (const Mote3D& m : batch) {
    if (m.radius < 0.004f) continue;
    VfxInstance inst{};
    glm::mat4 mat = glm::translate(glm::mat4(1.0f), m.pos);
    mat = glm::rotate(mat, m.rotY, kUp);
    mat = glm::rotate(mat, m.rotX, glm::vec3(1.0f, 0.0f, 0.0f));
    mat = glm::scale(mat, glm::vec3(m.radius));
    inst.matrix = mat;
    frame.instances.push_back(inst);
    ++emitted;
  }
  batch.clear();
  if (emitted == 0) return;

  VfxDraw d;
  d.gpu.model = glm::mat4(1.0f);
  d.gpu.params0 = {time, kModeCombatSphere, intensity, opacity};
  d.gpu.params1 = glm::vec4(1.0f, 0.99f, 0.96f, 0.92f);
  d.gpu.color = glm::vec4(tint, 0.0f);
  d.gpu.firstVertex = moteFirst;
  d.gpu.vertexCount = moteCount;
  d.gpu.firstInstance = firstInst;
  d.gpu.material = static_cast<uint32_t>(VfxMaterial::Combat);
  d.gpu.sightAt = sightAt;
  d.instances = emitted;
  d.blend = VfxBlend::Additive;
  d.depthTest = true;
  frame.draws.push_back(d);
}

void pushCombatSurface(VfxFrame& frame, uint32_t firstVert, uint32_t vertCount, const glm::mat4& model,
                       float time, float intensity, float opacity, glm::vec3 tint, float coreWeight,
                       float boilAmp, glm::vec3 sightAt, std::optional<glm::vec3> cardAt = std::nullopt) {
  if (opacity <= 0.002f) return;
  VfxDraw d;
  d.gpu.model = model;
  d.gpu.params0 = {time, kModeCombatSphere, intensity, opacity};
  d.gpu.params1 = glm::vec4(1.0f, 0.99f, 0.97f, coreWeight);
  d.gpu.color = glm::vec4(tint, boilAmp);
  d.gpu.firstVertex = firstVert;
  d.gpu.vertexCount = vertCount;
  d.gpu.firstInstance = 0xFFFFFFFFu;
  d.gpu.material = static_cast<uint32_t>(VfxMaterial::Combat);
  d.gpu.sightAt = sightAt;
  d.blend = VfxBlend::Additive;
  d.depthTest = true;
  if (cardAt) d.cardAt = *cardAt;
  frame.draws.push_back(d);
}

// Organic 3D glowing light source: concentric solid-heart orbs (coreWeight = 1.0f, zero soap-bubble rim shell)
// whose HDR intensity engages the engine's real bloom pass for a natural optical halo without any 2D quads or rings.
void pushLuminousOrb(VfxFrame& frame, uint32_t sphereFirst, uint32_t sphereCount, glm::vec3 pos,
                     float heartR, float bodyR, float time, glm::vec3 tint,
                     float heartIntensity, float bodyIntensity, float opacityMul, glm::vec3 sightAt) {
  if (opacityMul <= 0.002f) return;
  pushCombatSurface(frame, sphereFirst, sphereCount, glm::scale(glm::translate(glm::mat4(1.0f), pos), glm::vec3(bodyR)),
                    time, bodyIntensity, 0.50f * opacityMul, tint, 1.0f, 0.02f, sightAt, pos);
  pushCombatSurface(frame, sphereFirst, sphereCount, glm::scale(glm::translate(glm::mat4(1.0f), pos), glm::vec3(heartR)),
                    time, heartIntensity, 0.96f * opacityMul, tint, 1.0f, 0.02f, sightAt, pos);
}

}  // namespace

void LightingSpellCastFx::cast(const std::string& kind, int look, glm::vec3 casterFeet, float casterHeight,
                               glm::vec3 targetFeet, float start, float impact) {
  Cast c;
  c.kind = kind;
  c.look = std::clamp(look <= 0 ? 2 : look, 1, 2);
  c.casterFeet = casterFeet;
  c.casterHeight = std::clamp(casterHeight > 0.0f ? casterHeight : 2.0f, 1.2f, 4.0f);
  c.facing = safeFlatNormalize(targetFeet - casterFeet, glm::vec3(0.0f, 0.0f, 1.0f));
  c.origin = (kind == kSpellArcaneBeam)    ? casterFeet + c.facing * 0.35f + kUp * 1.45f
           : (kind == kSpellAnchoredLight) ? targetFeet + kUp * 1.45f
                                           : casterFeet;
  c.targetPos = (kind == kSpellAnchoredLight) ? (targetFeet + kUp * 1.45f) : targetFeet;
  c.start = start;
  c.impact = std::max(impact, start + 0.08f);
  c.seed = 0x71ab3u + 7919u * ++seedSerial_;

  // Align cast metadata with the newly registered LightSpellInstance
  const auto& instances = LightingSpellRegistry::get().instances();
  const glm::vec3 refPos = (kind == kSpellAnchoredLight) ? targetFeet : casterFeet;
  for (auto it = instances.rbegin(); it != instances.rend(); ++it) {
    if (it->spellKind != kind) continue;
    const glm::vec2 dxz{it->position.x - refPos.x, it->position.z - refPos.z};
    if (glm::dot(dxz, dxz) <= 3.5f * 3.5f) {
      c.power = it->power;
      c.origin = it->position;
      if (kind == kSpellArcaneBeam) {
        c.facing = safeFlatNormalize(it->facing, c.facing);
      } else if (kind == kSpellAnchoredLight) {
        c.targetPos = glm::vec3(it->position.x, std::max(it->position.y, it->groundY + 1.45f), it->position.z);
      }
      c.range = std::max(it->range, 2.0f);
      c.coneAngleDeg = it->coneAngleDeg;
      break;
    }
  }

  c.end = c.impact + 0.45f;
  casts_.push_back(std::move(c));
}

bool LightingSpellCastFx::active(float now) const {
  return std::any_of(casts_.begin(), casts_.end(), [&](const Cast& c) { return c.end > now; });
}

float LightingSpellCastFx::latestEnd() const {
  float e = -1.0f;
  for (const Cast& c : casts_) e = std::max(e, c.end);
  return e;
}

void LightingSpellCastFx::build(float now, const Camera& camera, VfxFrame& frame, std::vector<VfxLight>& lights) {
  (void)camera;
  std::erase_if(casts_, [&](const Cast& c) { return now >= c.end; });
  if (casts_.empty()) return;

  uint32_t sphereFirst = 0, sphereCount = 0;
  bool addedSphere = false;
  auto ensureSphere = [&]() {
    if (addedSphere) return;
    sphereFirst = frame.addVertices(sphereGeometry());
    sphereCount = static_cast<uint32_t>(sphereGeometry().size());
    addedSphere = true;
  };

  uint32_t moteFirst = 0, moteCount = 0;
  bool addedMote = false;
  std::vector<Mote3D> motes;

  for (const Cast& c : casts_) {
    if (now < c.start || now >= c.end) continue;
    const float tPower = std::clamp(static_cast<float>(c.power - 1) / 14.0f, 0.0f, 1.0f);
    const float age = now - c.start;

    if (c.kind == kSpellArcaneBeam) {
      ensureSphere();
      const glm::vec3 fwd = safeFlatNormalize(c.facing, glm::vec3(0.0f, 0.0f, 1.0f));
      const glm::vec3 right = glm::normalize(glm::cross(kUp, fwd));
      const float halfRad = glm::radians(c.coneAngleDeg * 0.5f);
      const glm::vec3 col = kColorArcaneBeam;
      const glm::vec3 sourcePos{c.origin.x, std::max(c.origin.y, c.casterFeet.y + 1.45f), c.origin.z};
      const float heartR = (c.look == 2 ? 0.11f : 0.095f) + 0.04f * tPower;
      const float bodyR = heartR * 1.60f;

      if (now < c.impact) {
        const float gatherDur = std::max(c.impact - c.start, 0.05f);
        const float q = std::clamp(age / gatherDur, 0.0f, 1.0f);
        const float g = easeSmooth(0.0f, 1.0f, q);

        pushLuminousOrb(frame, sphereFirst, sphereCount, sourcePos, heartR * (0.4f + 0.6f * g), bodyR * (0.4f + 0.6f * g),
                        age, col, c.look == 2 ? 4.0f : 3.2f, c.look == 2 ? 2.0f : 1.6f, g, c.casterFeet);

        // Organically scattered 3D light embers drawing inward toward focal source (zero hoops or bubbles)
        for (int i = 0; i < 8; ++i) {
          const float phase = std::clamp(q * 1.1f - 0.12f * hash01(c.seed, static_cast<uint32_t>(i), 1), 0.0f, 1.0f);
          const float dist = 0.20f + 0.65f * (1.0f - phase) * hash01(c.seed, static_cast<uint32_t>(i), 2);
          const float lat = (hash01(c.seed, static_cast<uint32_t>(i), 3) * 2.0f - 1.0f) * 0.45f * (1.0f - phase * 0.6f);
          const float vert = (hash01(c.seed, static_cast<uint32_t>(i), 4) * 2.0f - 1.0f) * 0.35f * (1.0f - phase * 0.6f);
          const glm::vec3 p = sourcePos + fwd * dist + right * lat + kUp * vert;
          const float fade = easeSmooth(0.0f, 0.25f, phase) * (1.0f - easeSmooth(0.75f, 1.0f, phase));
          motes.push_back({p, (0.022f + 0.008f * tPower) * fade, age * 1.5f + static_cast<float>(i), static_cast<float>(i) * 0.7f});
        }
        push3dMotes(frame, moteFirst, moteCount, addedMote, motes, age, col, 1.90f, 0.72f * g, c.casterFeet);

        lights.push_back({sourcePos, col, 4.2f * g, 4.2f});
      } else {
        const float relDur = std::max(c.end - c.impact, 0.1f);
        const float since = now - c.impact;
        const float q = std::clamp(since / relDur, 0.0f, 1.0f);
        const float decay = std::pow(1.0f - q, 1.4f);

        pushLuminousOrb(frame, sphereFirst, sphereCount, sourcePos, heartR, bodyR, age, col,
                        c.look == 2 ? 4.0f : 3.2f, c.look == 2 ? 2.0f : 1.6f, 1.0f - 0.85f * q, c.casterFeet);

        // Readable silver-white 3D light embers streaming down the beam (zero cone smear or hoops)
        const float reach = std::min(c.range * 0.72f, 14.0f);
        const float maxSpread = std::tan(std::clamp(halfRad * 0.72f, 0.15f, 0.90f));
        for (int i = 0; i < 10; ++i) {
          const float f = (static_cast<float>(i) + 0.5f) / 10.0f;
          const float dist = 0.5f + (0.25f + 0.75f * q) * reach * (0.15f + 0.85f * hash01(c.seed, static_cast<uint32_t>(i), 5));
          const float lat = (hash01(c.seed, static_cast<uint32_t>(i), 6) * 2.0f - 1.0f) * maxSpread * 0.65f;
          const float vert = -0.35f + 0.65f * hash01(c.seed, static_cast<uint32_t>(i), 7);
          const glm::vec3 p = sourcePos + fwd * dist + right * (dist * lat) + kUp * vert;
          const float fade = (1.0f - easeSmooth(0.3f, 1.0f, q)) * std::sin(kPiF * f * 0.85f);
          motes.push_back({p, (0.024f + 0.008f * tPower) * fade, age * 1.1f + static_cast<float>(i), static_cast<float>(i) * 0.4f});
        }
        push3dMotes(frame, moteFirst, moteCount, addedMote, motes, age, col, 1.90f, 0.72f, c.casterFeet);

        lights.push_back({sourcePos, col, 5.0f * decay, 4.8f});
      }

    } else if (c.kind == kSpellAnchoredLight) {
      ensureSphere();
      const glm::vec3 startPos = c.casterFeet + kUp * (c.casterHeight * 0.62f);
      const glm::vec3 anchorPos = c.targetPos;
      const glm::vec3 col = kColorAnchoredLight;
      const float heartR = (c.look == 2 ? 0.14f : 0.12f) + 0.05f * tPower;
      const float bodyR = heartR * 1.55f;

      auto arcPos = [&](float t) {
        const glm::vec3 base = glm::mix(startPos, anchorPos, t);
        const float arc = 0.85f * 4.0f * t * (1.0f - t);
        return base + kUp * arc;
      };

      if (now < c.impact) {
        const float flyDur = std::max(c.impact - c.start, 0.08f);
        const float q = std::clamp(age / flyDur, 0.0f, 1.0f);
        const glm::vec3 pos = arcPos(q);
        const float env = easeSmooth(0.0f, 0.12f, q);

        // Unmistakable gliding 3D warm-pearl orb (zero CAD tube or rim bubble)
        pushLuminousOrb(frame, sphereFirst, sphereCount, pos, heartR, bodyR, age, col,
                        c.look == 2 ? 4.2f : 3.4f, c.look == 2 ? 2.1f : 1.7f, env, pos);

        // 8 readable warm-pearl 3D embers trailing along the arc
        for (int i = 0; i < 8; ++i) {
          const float back = (static_cast<float>(i) + 0.5f) / 8.0f * 0.34f;
          const float tSample = q - back;
          if (tSample <= 0.01f) continue;
          const float a = age * 2.4f + static_cast<float>(i) * 1.7f + hash01(c.seed, static_cast<uint32_t>(i), 3) * kTau;
          const float rad = (0.06f + 0.16f * hash01(c.seed, static_cast<uint32_t>(i), 4)) * (0.4f + 0.6f * (back / 0.34f));
          const float yOff = (hash01(c.seed, static_cast<uint32_t>(i), 5) * 2.0f - 1.0f) * 0.14f;
          const glm::vec3 sp = arcPos(tSample) + glm::vec3(std::cos(a) * rad, yOff, std::sin(a) * rad);
          const float fade = 1.0f - (back / 0.34f);
          motes.push_back({sp, (0.024f + 0.008f * tPower) * fade * env, a, a * 0.6f});
        }
        push3dMotes(frame, moteFirst, moteCount, addedMote, motes, age, col, 1.95f, 0.76f, pos);

        lights.push_back({pos, col, 4.8f * env, 4.4f});
      } else {
        const float setDur = std::max(c.end - c.impact, 0.1f);
        const float since = now - c.impact;
        const float q = std::clamp(since / setDur, 0.0f, 1.0f);
        const float decay = std::pow(1.0f - q, 1.4f);

        pushLuminousOrb(frame, sphereFirst, sphereCount, anchorPos, heartR, bodyR, age, col,
                        c.look == 2 ? 4.2f : 3.4f, c.look == 2 ? 2.1f : 1.7f, 1.0f - 0.85f * q, anchorPos);

        // 8 organically scattered 3D embers settling around the anchored orb
        for (int i = 0; i < 8; ++i) {
          const float u = hash01(c.seed, static_cast<uint32_t>(i), 11);
          const float v = hash01(c.seed, static_cast<uint32_t>(i), 12);
          const float z = 2.0f * u - 1.0f;
          const float rho = std::sqrt(std::max(0.0f, 1.0f - z * z));
          const float phi = v * kTau;
          const glm::vec3 dir{rho * std::cos(phi), z * 0.7f, rho * std::sin(phi)};
          const float dist = (0.22f + 0.55f * hash01(c.seed, static_cast<uint32_t>(i), 13)) * (0.4f + 0.6f * easeSmooth(0.0f, 1.0f, q));
          const float fade = 1.0f - easeSmooth(0.25f, 1.0f, q);
          motes.push_back({anchorPos + dir * dist, (0.025f + 0.008f * tPower) * fade, age * 1.4f + phi, phi * 0.5f});
        }
        push3dMotes(frame, moteFirst, moteCount, addedMote, motes, age, col, 1.95f, 0.76f, anchorPos);

        lights.push_back({anchorPos, col, 5.2f * decay, 4.8f});
      }

    } else if (c.kind == kSpellLuminousHalo) {
      ensureSphere();
      const glm::vec3 feet = c.casterFeet;
      const glm::vec3 sideOffset = glm::vec3(std::cos(age * 0.45f) * 0.58f, 1.48f, std::sin(age * 0.45f) * 0.58f);
      const glm::vec3 wispPos = feet + sideOffset;
      const glm::vec3 chest = feet + kUp * 1.50f;
      const glm::vec3 col = kColorLuminousHalo;
      const float heartR = (c.look == 2 ? 0.11f : 0.095f) + 0.04f * tPower;
      const float bodyR = heartR * 1.60f;

      if (now < c.impact) {
        const float riseDur = std::max(c.impact - c.start, 0.05f);
        const float q = std::clamp(age / riseDur, 0.0f, 1.0f);
        const float g = easeSmooth(0.0f, 1.0f, q);

        // Warm-golden lantern wisp kindling beside caster's shoulder (NEVER on/above head, ZERO rings)
        pushLuminousOrb(frame, sphereFirst, sphereCount, wispPos, heartR * (0.45f + 0.55f * g), bodyR * (0.45f + 0.55f * g),
                        age, col, c.look == 2 ? 4.0f : 3.2f, c.look == 2 ? 1.95f : 1.6f, g, feet);

        // 8 organically scattered warm 3D embers around wisp & torso height (never circular ring, never above head)
        for (int i = 0; i < 8; ++i) {
          const float ox = (hash01(c.seed, static_cast<uint32_t>(i), 21) * 2.0f - 1.0f) * 0.75f;
          const float oz = (hash01(c.seed, static_cast<uint32_t>(i), 22) * 2.0f - 1.0f) * 0.75f;
          const float y = 0.50f + 1.15f * hash01(c.seed, static_cast<uint32_t>(i), 23) + 0.15f * q;
          motes.push_back({feet + glm::vec3(ox, y, oz), (0.022f + 0.008f * tPower) * g, age + static_cast<float>(i), static_cast<float>(i) * 0.4f});
        }
        push3dMotes(frame, moteFirst, moteCount, addedMote, motes, age, col, 1.85f, 0.72f, feet);

        lights.push_back({chest, col, 4.4f * g, 4.6f});
      } else {
        const float bloomDur = std::max(c.end - c.impact, 0.1f);
        const float since = now - c.impact;
        const float q = std::clamp(since / bloomDur, 0.0f, 1.0f);
        const float decay = std::pow(1.0f - q, 1.4f);

        pushLuminousOrb(frame, sphereFirst, sphereCount, wispPos, heartR, bodyR, age, col,
                        c.look == 2 ? 4.0f : 3.2f, c.look == 2 ? 1.95f : 1.6f, 1.0f - 0.85f * q, feet);

        // 8 organically scattered warm 3D embers drifting softly at torso/shoulder height
        for (int i = 0; i < 8; ++i) {
          const float ox = (hash01(c.seed, static_cast<uint32_t>(i), 31) * 2.0f - 1.0f) * (0.65f + 0.35f * q);
          const float oz = (hash01(c.seed, static_cast<uint32_t>(i), 32) * 2.0f - 1.0f) * (0.65f + 0.35f * q);
          const float y = 0.55f + 1.10f * hash01(c.seed, static_cast<uint32_t>(i), 33) + 0.10f * q;
          const float fade = 1.0f - easeSmooth(0.25f, 1.0f, q);
          motes.push_back({feet + glm::vec3(ox, y, oz), (0.024f + 0.008f * tPower) * fade, age + static_cast<float>(i), static_cast<float>(i) * 0.5f});
        }
        push3dMotes(frame, moteFirst, moteCount, addedMote, motes, age, col, 1.85f, 0.72f, feet);

        lights.push_back({chest, col, 4.8f * decay, 4.8f});
      }
    }
  }
}

void appendLightingSpellVfx(
    VfxFrame& frame,
    float time,
    const Camera& camera,
    const std::string& currentFloor,
    const std::string& currentLogicalMap,
    int64_t currentMinute,
    const std::function<std::optional<glm::vec3>(const std::string& casterId)>& getCasterPos,
    const std::function<std::optional<glm::vec3>(const std::string& casterId)>& getCasterHead) {
  (void)camera;
  (void)getCasterHead;
  const auto& instances = LightingSpellRegistry::get().instances();
  if (instances.empty()) return;

  uint32_t sphereFirst = 0, sphereCount = 0;
  bool addedSphere = false;
  auto ensureSphere = [&]() {
    if (addedSphere) return;
    sphereFirst = frame.addVertices(sphereGeometry());
    sphereCount = static_cast<uint32_t>(sphereGeometry().size());
    addedSphere = true;
  };

  uint32_t moteFirst = 0, moteCount = 0;
  bool addedMote = false;
  std::vector<Mote3D> motes;

  for (size_t idx = 0; idx < instances.size(); ++idx) {
    const LightSpellInstance& inst = instances[idx];
    if (inst.isExpired(currentMinute)) continue;
    if (!currentLogicalMap.empty() && inst.logicalMapId != currentLogicalMap) continue;
    const float seedOffset = static_cast<float>(idx) * 1.37f + static_cast<float>(inst.power) * 0.53f;
    const uint32_t moteSeed = 0x517cc1b7u + static_cast<uint32_t>(idx) * 2654435761u;
    const float tPower = std::clamp(static_cast<float>(inst.power - 1) / 14.0f, 0.0f, 1.0f);

    if (inst.spellKind == kSpellAnchoredLight) {
      if (inst.floorId != currentFloor) continue;
      ensureSphere();

      const float breathe = 0.04f * std::sin(time * 2.1f + seedOffset);
      const glm::vec3 orbPos{inst.position.x, std::max(inst.position.y, inst.groundY + 1.45f) + breathe, inst.position.z};
      const float heartR = (inst.look == 2 ? 0.14f : 0.12f) + 0.05f * tPower;
      const float bodyR = heartR * 1.55f;

      pushLuminousOrb(frame, sphereFirst, sphereCount, orbPos, heartR, bodyR, time, kColorAnchoredLight,
                      inst.look == 2 ? 4.2f : 3.4f, inst.look == 2 ? 2.1f : 1.7f, 1.0f, inst.position);

      // Organically scattered 3D embers (hash-varied radii, speeds, and heights — ZERO circular ring)
      const int moteCountN = 10 + static_cast<int>(std::round(8.0f * tPower));
      for (int m = 0; m < moteCountN; ++m) {
        const uint32_t mi = static_cast<uint32_t>(m);
        const float r = 0.35f + 0.80f * hash01(moteSeed, mi, 1);
        const float speed = (0.28f + 0.34f * hash01(moteSeed, mi, 2)) * (hash01(moteSeed, mi, 3) > 0.5f ? 1.0f : -1.0f);
        const float a = hash01(moteSeed, mi, 4) * kTau + time * speed + 0.4f * std::sin(time * 0.7f + static_cast<float>(m));
        const float yBase = -0.45f + 1.10f * hash01(moteSeed, mi, 5);
        const float yDrift = 0.14f * std::sin(time * (0.85f + 0.4f * hash01(moteSeed, mi, 6)) + hash01(moteSeed, mi, 7) * kTau);
        motes.push_back({orbPos + glm::vec3(std::cos(a) * r, yBase + yDrift, std::sin(a) * r),
                         0.025f + 0.009f * tPower, a * 1.1f, a * 0.7f});
      }
      push3dMotes(frame, moteFirst, moteCount, addedMote, motes, time, kColorAnchoredLight,
                  1.95f, 0.76f, inst.position);

    } else if (inst.spellKind == kSpellArcaneBeam) {
      if (inst.floorId != currentFloor) continue;
      ensureSphere();

      // Visible floating silver-white arcane focal source right at the beam origin + streaming 3D light embers
      const float hover = 0.025f * std::sin(time * 2.0f + seedOffset);
      const glm::vec3 sourcePos{inst.position.x, std::max(inst.position.y, inst.groundY + 1.45f) + hover, inst.position.z};
      const float heartR = (inst.look == 2 ? 0.11f : 0.095f) + 0.04f * tPower;
      const float bodyR = heartR * 1.60f;

      pushLuminousOrb(frame, sphereFirst, sphereCount, sourcePos, heartR, bodyR, time, kColorArcaneBeam,
                      inst.look == 2 ? 4.0f : 3.2f, inst.look == 2 ? 2.0f : 1.6f, 1.0f, inst.position);

      const glm::vec3 fwd = safeFlatNormalize(inst.facing, glm::vec3(0.0f, 0.0f, 1.0f));
      const glm::vec3 right = glm::normalize(glm::cross(kUp, fwd));
      const float halfRad = glm::radians(inst.coneAngleDeg * 0.5f);
      const float coneReach = std::min(inst.range * 0.80f, 18.0f);
      const int moteCountN = 12 + static_cast<int>(std::round(10.0f * tPower));
      for (int m = 0; m < moteCountN; ++m) {
        const uint32_t mi = static_cast<uint32_t>(m);
        const float phase = std::fmod(time * (0.12f + 0.06f * hash01(moteSeed, mi, 11)) + hash01(moteSeed, mi, 12), 1.0f);
        const float dist = 0.45f + phase * std::max(coneReach - 0.45f, 1.0f);
        const float spread = (hash01(moteSeed, mi, 13) * 2.0f - 1.0f) * std::tan(std::clamp(halfRad * 0.78f, 0.15f, 1.00f)) * 0.72f;
        const float heightOff = -0.55f + 0.85f * hash01(moteSeed, mi, 14) + 0.14f * std::sin(time * 0.9f + static_cast<float>(m) * 1.7f);
        const glm::vec3 p = sourcePos + fwd * dist + right * (dist * spread) + glm::vec3(0.0f, heightOff, 0.0f);
        const float edgeFade = std::sin(kPiF * phase);
        motes.push_back({p, (0.024f + 0.008f * tPower) * edgeFade, time * 0.8f + static_cast<float>(m), static_cast<float>(m) * 0.5f});
      }
      push3dMotes(frame, moteFirst, moteCount, addedMote, motes, time, kColorArcaneBeam,
                  1.90f, 0.72f, inst.position);

    } else if (inst.spellKind == kSpellLuminousHalo) {
      // Follows caster across floors; visible floating warm-golden lantern-wisp beside shoulder (NEVER a halo/ring on head!)
      ensureSphere();
      const std::optional<glm::vec3> casterPos = getCasterPos ? getCasterPos(inst.casterId) : std::nullopt;
      const glm::vec3 feet = casterPos ? *casterPos : glm::vec3(inst.position.x, inst.groundY, inst.position.z);

      const float wispAngle = time * 0.45f + seedOffset;
      const glm::vec3 wispPos = feet + glm::vec3(std::cos(wispAngle) * 0.58f,
                                                 1.48f + 0.05f * std::sin(time * 2.2f + seedOffset),
                                                 std::sin(wispAngle) * 0.58f);
      const float heartR = (inst.look == 2 ? 0.11f : 0.095f) + 0.04f * tPower;
      const float bodyR = heartR * 1.60f;

      pushLuminousOrb(frame, sphereFirst, sphereCount, wispPos, heartR, bodyR, time, kColorLuminousHalo,
                      inst.look == 2 ? 4.0f : 3.2f, inst.look == 2 ? 1.95f : 1.6f, 1.0f, feet);

      // Organically scattered 3D embers around the floating lantern-wisp & torso (varied height & offset, ZERO circular ring)
      const int moteCountN = 10 + static_cast<int>(std::round(6.0f * tPower));
      for (int m = 0; m < moteCountN; ++m) {
        const uint32_t mi = static_cast<uint32_t>(m);
        const float r = 0.28f + 0.85f * hash01(moteSeed, mi, 21);
        const float speed = (0.24f + 0.30f * hash01(moteSeed, mi, 22)) * (hash01(moteSeed, mi, 23) > 0.5f ? 1.0f : -1.0f);
        const float a = hash01(moteSeed, mi, 24) * kTau + time * speed;
        const float yWorld = 0.50f + 1.25f * hash01(moteSeed, mi, 25) + 0.12f * std::sin(time * 1.05f + static_cast<float>(m) * 1.9f);
        const glm::vec3 baseXZ = (m % 2 == 0) ? wispPos : feet;
        motes.push_back({glm::vec3(baseXZ.x + std::cos(a) * r * (m % 2 == 0 ? 0.55f : 1.0f), feet.y + yWorld,
                                   baseXZ.z + std::sin(a) * r * (m % 2 == 0 ? 0.55f : 1.0f)),
                         0.024f + 0.009f * tPower, a * 1.1f, a * 0.6f});
      }
      push3dMotes(frame, moteFirst, moteCount, addedMote, motes, time, kColorLuminousHalo,
                  1.85f, 0.72f, feet);
    }
  }
}

}  // namespace ember
