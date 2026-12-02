#include "render/vfx/CorrosiveOoze.h"

#include <algorithm>
#include <cmath>
#include <numbers>

#include <glm/gtc/matrix_transform.hpp>

#include "render/vfx/IceParts.h"

namespace ember {

using namespace icefx;

namespace {

constexpr float kPi = std::numbers::pi_v<float>;
constexpr float kTau = 2.0f * kPi;
const glm::vec3 kUp{0.0f, 1.0f, 0.0f};
const glm::vec3 kOlive{0.22f, 0.32f, 0.08f};
const glm::vec3 kAcid{0.48f, 0.98f, 0.16f};
const glm::vec3 kAcidLight{0.35f, 0.88f, 0.12f};

constexpr float kPuff = 0.0f, kStream = 1.0f, kPool = 2.0f, kCone = 3.0f;

float easeOut(float edge0, float edge1, float x) {
  const float t = std::clamp((x - edge0) / std::max(edge1 - edge0, 1e-5f), 0.0f, 1.0f);
  return 1.0f - (1.0f - t) * (1.0f - t) * (1.0f - t);
}

void gas(VfxFrame& frame, uint32_t quad, float time, float body, glm::vec3 origin, float radius, float depth,
         glm::vec3 along, float thick, float fade, float glow, glm::vec3 tint, glm::vec3 shine, float seed) {
  if (fade >= 0.995f || radius <= 0.02f || thick <= 0.0f) return;
  VfxDraw d;
  d.gpu.model = glm::mat4(0.0f);
  d.gpu.model[0] = glm::vec4(along, 0.0f);
  d.gpu.model[1] = glm::vec4(tint, 0.0f);
  d.gpu.model[2] = glm::vec4(shine, 0.0f);
  d.gpu.params0 = {time, thick, depth, radius};
  d.gpu.params1 = {origin, seed};
  d.gpu.color = {body, std::max(fade, 0.0f), glow, 0.0f};
  d.gpu.firstVertex = quad, d.gpu.vertexCount = 6, d.gpu.firstInstance = 0xFFFFFFFFu;
  d.gpu.material = static_cast<uint32_t>(VfxMaterial::GasVolume);
  d.gpu.sightAt = origin;
  d.blend = VfxBlend::Alpha;
  d.depthTest = false;
  frame.draws.push_back(d);
}

VfxInstance speck(glm::vec3 at, float size, float alpha, glm::vec3 tint, float intensity) {
  VfxInstance inst;
  inst.a = glm::vec4(at, size);
  inst.b = {0.0f, 0.0f, alpha, intensity};
  inst.c = glm::vec4(tint, 1.0f);
  return inst;
}

}  // namespace

CorrosiveOoze::CorrosiveOoze(glm::vec3 from, glm::vec3 to, float start, float impact, uint32_t seed)
    : from_(from), to_(to), start_(start), impact_(impact), seed_(static_cast<float>(seed & 0xFFFFu)) {
  distance_ = glm::length(glm::vec2(to.x - from.x, to.z - from.z));
  flightArc_ = std::max(1.5f, distance_ * 0.28f);

  constexpr int kTrailCount = 20;
  trailDrips_.reserve(kTrailCount);
  for (int i = 0; i < kTrailCount; ++i) {
    const float u = static_cast<float>(i) / static_cast<float>(kTrailCount);
    const float born = glm::mix(start_, impact_, u);
    const float life = 0.35f + 0.25f * hash01(seed_, i + 10);
    const float size = 0.08f + 0.06f * hash01(seed_, i + 30);
    const float a = hash01(seed_, i + 50) * kTau;
    const glm::vec3 vel{std::cos(a) * 0.4f, -0.8f - 1.2f * hash01(seed_, i + 70), std::sin(a) * 0.4f};
    trailDrips_.push_back({born, life, size, glm::vec3(0.0f), vel});
  }

  constexpr int kBurstCount = 36;
  burstDrips_.reserve(kBurstCount);
  for (int i = 0; i < kBurstCount; ++i) {
    const float life = 0.5f + 0.5f * hash01(seed_, i + 100);
    const float size = 0.09f + 0.11f * hash01(seed_, i + 130);
    const float a = hash01(seed_, i + 160) * kTau;
    const float spd = 1.2f + 2.8f * hash01(seed_, i + 190);
    const float up = 3.5f + 3.0f * hash01(seed_, i + 220);
    burstDrips_.push_back({impact_, life, size, to_, glm::vec3(std::cos(a) * spd, up, std::sin(a) * spd)});
  }
}

void CorrosiveOoze::build(float now, const Camera& camera, VfxFrame& frame, std::vector<VfxLight>& lights) const {
  (void)camera;
  if (now < start_ || done(now)) return;
  const uint32_t quad = frame.addVertices(quadGeometry());
  const float s0 = seed_ * 0.001f;

  std::vector<VfxInstance> specks;

  if (now < impact_) {
    const float flightDuration = std::max(impact_ - start_, 1e-4f);
    const float t = std::clamp((now - start_) / flightDuration, 0.0f, 1.0f);
    const float p = ease(0.05f, 0.95f, t);

    const glm::vec3 at = glm::mix(from_, to_, p) + kUp * (std::sin(kPi * p) * flightArc_);
    const float prevP = std::max(0.0f, p - 0.08f);
    const glm::vec3 prevAt = glm::mix(from_, to_, prevP) + kUp * (std::sin(kPi * prevP) * flightArc_);
    const glm::vec3 tail = glm::length(prevAt - at) > 1e-4f ? (prevAt - at) * 1.5f : glm::vec3(0.0f);

    const float blobRadius = 0.65f * (0.8f + 0.2f * std::sin(now * 18.0f + seed_));
    gas(frame, quad, now, kPuff, at, blobRadius, 0.0f, tail, 3.8f, 0.0f, 1.8f, kOlive, kAcid, s0);
    gas(frame, quad, now, kStream, at, blobRadius * 0.65f, 0.0f, tail * 1.8f, 2.4f, 0.2f, 1.2f, kOlive, kAcid, s0 + 1.5f);

    for (size_t i = 0; i < trailDrips_.size(); ++i) {
      const auto& d = trailDrips_[i];
      if (now < d.born || now > d.born + d.life) continue;
      const float age = now - d.born;
      const float u = (d.born - start_) / flightDuration;
      const glm::vec3 birthPos = glm::mix(from_, to_, u) + kUp * (std::sin(kPi * u) * flightArc_);
      const glm::vec3 dropPos = birthPos + d.velocity * age - kUp * (4.9f * age * age);
      if (dropPos.y < to_.y) continue;
      const float alpha = 1.0f - (age / d.life);
      specks.push_back(speck(dropPos, d.size, alpha, kAcid, 2.2f));
    }

    lights.push_back({at, kAcidLight, 8.0f * (0.6f + 0.4f * p), 3.8f});
  } else {
    const float since = now - impact_;
    const float linger = 1.8f;
    const float out = ease(linger * 0.55f, linger, since);

    const float geyserUp = 3.8f * easeOut(0.0f, 0.25f, since) * (1.0f - ease(0.35f, 0.95f, since));
    if (geyserUp > 0.05f) {
      gas(frame, quad, now, kCone, to_, 1.3f, 0.0f, kUp * geyserUp, 3.0f, ease(0.4f, 1.0f, since), 1.6f, kOlive, kAcid, s0 + 2.0f);
    }

    const float lift = 0.7f * std::sin(kPi * std::min(since / 0.85f, 1.0f));
    const float puffRadius = 1.7f * (0.4f + 0.6f * easeOut(0.0f, 0.35f, since));
    gas(frame, quad, now, kPuff, to_ + kUp * lift, puffRadius, 0.0f, {}, 2.6f, std::max(ease(0.6f, linger, since), out), 1.2f, kOlive, kAcid, s0 + 4.0f);

    const float poolSpread = easeOut(0.04f, 0.7f, since);
    const float poolRadius = (1.5f + distance_ * 0.1f) * (0.3f + 0.7f * poolSpread);
    gas(frame, quad, now, kPool, to_, poolRadius, 0.8f * ease(0.1f, 0.6f, since), {}, 2.2f, out, 0.8f, kOlive, kAcid, s0 + 6.0f);

    for (const auto& d : burstDrips_) {
      if (now > d.born + d.life) continue;
      const glm::vec3 dropPos = d.at + d.velocity * since - kUp * (5.5f * since * since);
      if (dropPos.y < to_.y + 0.02f) continue;
      const float alpha = 1.0f - (since / d.life);
      specks.push_back(speck(dropPos, d.size, alpha, kAcid, 2.5f));
    }

    const float flash = 16.0f * std::exp(-since * 6.0f);
    const float steady = 3.2f * (1.0f - out);
    lights.push_back({to_ + kUp * 0.7f, kAcidLight, flash + steady, poolRadius + 2.5f});
  }

  if (!specks.empty()) {
    VfxDraw d;
    d.gpu.model = glm::mat4(1.0f);
    d.gpu.color = {1, 1, 0, 0};
    d.gpu.params1 = {1, 1, 0, 0};
    d.gpu.firstVertex = quad;
    d.gpu.vertexCount = 6;
    d.gpu.firstInstance = static_cast<uint32_t>(frame.instances.size());
    frame.instances.insert(frame.instances.end(), specks.begin(), specks.end());
    d.instances = static_cast<uint32_t>(specks.size());
    d.gpu.material = static_cast<uint32_t>(VfxMaterial::ImpactParticle);
    d.gpu.sightAt = now < impact_ ? from_ : to_;
    d.blend = VfxBlend::Alpha;
    d.depthTest = true;
    frame.draws.push_back(d);
  }
}

}  // namespace ember
