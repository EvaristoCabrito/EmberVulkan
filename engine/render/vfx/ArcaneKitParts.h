#pragma once

// The arcane texture kit's parts (2026-11-27): the meshes that carry the kit's grey textures (VfxMaterial::ArcaneSurface, read through
// the purple ramp) and the one way each is drawn. vfx/ArcaneKitFx builds the arcane spells out of them; the effects that live in
// other classes (the Globo's bubble, the Reflexo's bounce, the familiars' spells) draw their kit versions with the same parts.

#include <algorithm>
#include <cmath>
#include <numbers>
#include <vector>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include "render/VfxDraw.h"
#include "render/VfxGeometry.h"

namespace ember::arcanekit {


constexpr float kPi = std::numbers::pi_v<float>;
constexpr float kTau = 2.0f * kPi;
constexpr glm::vec3 kUp{0.0f, 1.0f, 0.0f};
constexpr float kPull = 1.3f, kGroundPull = 0.7f;  // as the other effects: in front of the card, which is drawn 1.2 units nearer
constexpr glm::vec3 kLight{0.66f, 0.3f, 1.0f};
constexpr float kBody = 0.0f, kRunes = 1.0f, kTrail = 2.0f;  // ArcaneSurface's modes

inline float ease(float edge0, float edge1, float x) {
  const float t = std::clamp((x - edge0) / std::max(edge1 - edge0, 1e-5f), 0.0f, 1.0f);
  return t * t * (3.0f - 2.0f * t);
}
inline float easeOut(float edge0, float edge1, float x) {
  const float t = std::clamp((x - edge0) / std::max(edge1 - edge0, 1e-5f), 0.0f, 1.0f);
  return 1.0f - (1.0f - t) * (1.0f - t) * (1.0f - t);
}
inline float hash01(uint32_t seed, uint32_t i, uint32_t salt) {
  uint32_t h = seed ^ (i * 0x9e3779b9u) ^ (salt * 0x85ebca6bu);
  h ^= h >> 16, h *= 0x7feb352du, h ^= h >> 15, h *= 0x846ca68bu, h ^= h >> 16;
  return static_cast<float>(h & 0xFFFFFFu) / static_cast<float>(0x1000000u);
}
inline glm::vec3 pulled(glm::vec3 p, glm::vec3 eye, float by) {
  const glm::vec3 d = eye - p;
  const float len = glm::length(d);
  return len > by + 0.5f ? p + d * (by / len) : p;
}
inline float bodyHeight(float h) { return std::clamp(h > 0.0f ? h : 1.8f, 1.0f, 4.0f); }
inline glm::mat4 at(glm::vec3 p) { return glm::translate(glm::mat4(1.0f), p); }
inline glm::mat4 scaled(glm::vec3 p, glm::vec3 s) { return glm::translate(glm::mat4(1.0f), p) * glm::scale(glm::mat4(1.0f), s); }
// A frame at p whose +y points along `axis` (a ring or a band standing across a flight).
inline glm::mat4 facing(glm::vec3 p, glm::vec3 axis) {
  const glm::vec3 y = glm::normalize(axis);
  glm::vec3 x = glm::cross(y, std::abs(y.y) < 0.95f ? kUp : glm::vec3(1.0f, 0.0f, 0.0f));
  x = glm::normalize(x);
  const glm::vec3 z = glm::cross(x, y);
  glm::mat4 m(1.0f);
  m[0] = glm::vec4(x, 0.0f), m[1] = glm::vec4(y, 0.0f), m[2] = glm::vec4(z, 0.0f), m[3] = glm::vec4(p, 1.0f);
  return m;
}

// A band round the y axis (radius 1, y -0.5 .. 0.5), open at both ends: u round it, v from its top (0) to its foot (1).
inline const std::vector<VfxVertex>& bandGeometry() {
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
inline const std::vector<VfxVertex>& ringGeometry() {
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
inline const std::vector<VfxVertex>& tubeGeometry() {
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
inline const std::vector<VfxVertex>& sphereGeometry() {
  static const std::vector<VfxVertex> g = vfxgeo::sphere(1.0f, 28, 18);
  return g;
}
inline const std::vector<VfxVertex>& shardGeometry() {
  static const std::vector<VfxVertex> g = vfxgeo::octahedron(1.0f, 0);
  return g;
}

// This frame's meshes and the one way a part is drawn.
struct Parts {
  VfxFrame& frame;
  glm::vec3 eye;
  uint32_t band = 0, ring = 0, tube = 0, sphere = 0, shard = 0;
  uint32_t bandCount = 0, ringCount = 0, tubeCount = 0, sphereCount = 0, shardCount = 0;
  uint32_t tint = 0;        // the spell's own colour, 0xRRGGBB (vfx.hlsl kitRamp); 0 = the purple ramp
  glm::vec3 light = kLight;  // its lights' colour

  // The colour as a tint, and the parts in that colour.
  static uint32_t pack(glm::vec3 c) {
    const glm::vec3 q = glm::clamp(c, 0.0f, 1.0f) * 255.0f + 0.5f;
    return (static_cast<uint32_t>(q.x) << 16) | (static_cast<uint32_t>(q.y) << 8) | static_cast<uint32_t>(q.z);
  }
  Parts in(glm::vec3 colour) const {
    Parts p = *this;
    p.tint = pack(colour), p.light = colour;
    return p;
  }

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
    d.gpu.pad[0] = tint;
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

// The parts for this frame: their meshes added to `frame`. `eye`: the camera (what stands on a body is drawn a little toward it).
inline Parts begin(VfxFrame& frame, glm::vec3 eye) {
  Parts p{frame, eye};
  p.band = frame.addVertices(bandGeometry()), p.bandCount = static_cast<uint32_t>(bandGeometry().size());
  p.ring = frame.addVertices(ringGeometry()), p.ringCount = static_cast<uint32_t>(ringGeometry().size());
  p.tube = frame.addVertices(tubeGeometry()), p.tubeCount = static_cast<uint32_t>(tubeGeometry().size());
  p.sphere = frame.addVertices(sphereGeometry()), p.sphereCount = static_cast<uint32_t>(sphereGeometry().size());
  p.shard = frame.addVertices(shardGeometry()), p.shardCount = static_cast<uint32_t>(shardGeometry().size());
  return p;
}

}  // namespace ember::arcanekit
