#include "render/vfx/DarknessFx.h"

#include <algorithm>
#include <cmath>
#include <numbers>

#include <glm/gtc/matrix_transform.hpp>

#include "render/VfxGeometry.h"
#include "render/vfx/IceParts.h"

namespace ember {

using namespace icefx;  // ease, hash01

namespace {

constexpr float kPi = std::numbers::pi_v<float>, kTau = 2.0f * kPi;
constexpr glm::vec3 kUp{0.0f, 1.0f, 0.0f};
// The rims: the black itself has no colour.
constexpr glm::vec3 kViolet{0.5f, 0.18f, 1.0f}, kSick{1.0f, 0.06f, 0.1f}, kBone{0.93f, 0.9f, 0.8f}, kPale{0.72f, 0.88f, 1.0f}, kAsh{0.5f, 0.45f, 0.6f};
constexpr float kRim = 3.0f;
// The Darkness material's modes (shaders/vfx.hlsl).
constexpr float kBody = 0.0f, kTendril = 1.0f, kFragments = 2.0f, kTheft = 3.0f;

glm::vec3 unit(glm::vec3 v, glm::vec3 otherwise = {1.0f, 0.0f, 0.0f}) {
  const float l = glm::length(v);
  return l > 1e-5f ? v / l : otherwise;
}
float fract(float x) { return x - std::floor(x); }

const std::vector<VfxVertex>& ballGeometry() {
  static const std::vector<VfxVertex> g = vfxgeo::sphere(1.0f, 28, 18);
  return g;
}
// A facetted shard (radius 1, flat faces): a fragment, a blade, the lance.
const std::vector<VfxVertex>& shardGeometry() {
  static const std::vector<VfxVertex> g = vfxgeo::octahedron(1.0f, 0);
  return g;
}
// A band (radius 1, lying flat, round +y).
const std::vector<VfxVertex>& bandGeometry() {
  static const std::vector<VfxVertex> g = [] {
    std::vector<VfxVertex> t = vfxgeo::torus(1.0f, 0.09f, 10, 40, kTau);
    for (VfxVertex& v : t) v.position = {v.position.x, v.position.z, v.position.y}, v.normal = {v.normal.x, v.normal.z, v.normal.y};
    return t;
  }();
  return g;
}

// A tube along world points (u from its root, the first point, to its tip; v round it), `r0` thick at the root and `r1` at the tip.
std::vector<VfxVertex> tendrilGeometry(const std::vector<glm::vec3>& pts, float r0, float r1) {
  constexpr int around = 8;
  std::vector<VfxVertex> out;
  const int n = static_cast<int>(pts.size());
  if (n < 2) return out;
  std::vector<VfxVertex> rings(static_cast<size_t>(n) * (around + 1));
  glm::vec3 normal{0.0f};
  for (int i = 0; i < n; ++i) {
    const glm::vec3 t = unit(pts[std::min(i + 1, n - 1)] - pts[std::max(i - 1, 0)], kUp);
    if (i == 0) normal = unit(glm::cross(t, std::abs(t.y) < 0.9f ? kUp : glm::vec3(1.0f, 0.0f, 0.0f)));
    else normal = unit(normal - t * glm::dot(normal, t), unit(glm::cross(t, std::abs(t.y) < 0.9f ? kUp : glm::vec3(1.0f, 0.0f, 0.0f))));
    const glm::vec3 b = glm::cross(t, normal);
    const float u = static_cast<float>(i) / static_cast<float>(n - 1), r = glm::mix(r0, r1, u);
    for (int j = 0; j <= around; ++j) {
      const float a = static_cast<float>(j) / around * kTau;
      const glm::vec3 dir = normal * std::cos(a) + b * std::sin(a);
      rings[static_cast<size_t>(i) * (around + 1) + j] = {pts[i] + dir * r, u, dir, static_cast<float>(j) / around};
    }
  }
  for (int i = 1; i < n; ++i)
    for (int j = 1; j <= around; ++j) {
      const VfxVertex &a = rings[static_cast<size_t>(i - 1) * (around + 1) + j - 1], &b = rings[static_cast<size_t>(i) * (around + 1) + j - 1],
                      &c = rings[static_cast<size_t>(i) * (around + 1) + j], &d = rings[static_cast<size_t>(i - 1) * (around + 1) + j];
      out.insert(out.end(), {a, b, d, b, c, d});
    }
  return out;
}

glm::mat4 scaled(glm::vec3 p, glm::vec3 s) { return glm::translate(glm::mat4(1.0f), p) * glm::scale(glm::mat4(1.0f), s); }
// A frame at `p` whose +x runs along `dir`, turned `roll` about it, scaled.
glm::mat4 alongX(glm::vec3 p, glm::vec3 dir, float roll, glm::vec3 s) {
  glm::mat4 m = alongAxis(unit(dir), roll);  // +y along dir
  const glm::vec4 x = m[1], y = m[2], z = m[0];
  m[0] = x * s.x, m[1] = y * s.y, m[2] = z * s.z, m[3] = glm::vec4(p, 1.0f);
  return m;
}

// Everything one spell draws this frame.
struct Pen {
  VfxFrame& frame;
  std::vector<VfxLight>& lights;
  float time;
  uint32_t seed;
  uint32_t ball, shard, band;
  uint32_t ballCount, shardCount, bandCount;
  struct Bits {
    glm::vec3 colour;
    std::vector<VfxInstance> list;
  };
  std::vector<Bits> bits;

  Pen(VfxFrame& f, std::vector<VfxLight>& l, float t, uint32_t s) : frame(f), lights(l), time(t), seed(s) {
    ball = frame.addVertices(ballGeometry()), ballCount = static_cast<uint32_t>(ballGeometry().size());
    shard = frame.addVertices(shardGeometry()), shardCount = static_cast<uint32_t>(shardGeometry().size());
    band = frame.addVertices(bandGeometry()), bandCount = static_cast<uint32_t>(bandGeometry().size());
  }

  void draw(uint32_t first, uint32_t count, const glm::mat4& model, float mode, float rim, float opacity, glm::vec2 repeats, float creep, float seedAt, glm::vec3 colour,
            float eaten, glm::vec3 sight, uint32_t firstInstance = 0xFFFFFFFFu, uint32_t instances = 1) const {
    if (count == 0 || opacity <= 0.003f || eaten >= 0.999f) return;
    VfxDraw d;
    d.gpu.model = model;
    d.gpu.params0 = {time, mode, rim, std::min(opacity, 1.0f)};
    d.gpu.params1 = {repeats.x, repeats.y, creep, seedAt};
    d.gpu.color = glm::vec4(colour, std::clamp(eaten, 0.0f, 1.0f));
    d.gpu.firstVertex = first, d.gpu.vertexCount = count, d.gpu.firstInstance = firstInstance;
    d.gpu.material = static_cast<uint32_t>(VfxMaterial::Darkness);
    d.gpu.sightAt = sight;
    d.instances = instances;
    d.blend = VfxBlend::Alpha;  // darkness covers; it is never added
    d.depthTest = true;
    frame.draws.push_back(d);
  }
  // The light stolen round `at`: drawn before what stands inside it.
  void theft(glm::vec3 at, float radius, float strength) const {
    if (radius <= 0.05f) return;
    draw(ball, ballCount, scaled(at, glm::vec3(radius)), kTheft, 0.0f, strength, {1.0f, 1.0f}, 0.3f, static_cast<float>(seed & 255u) * 0.1f, kViolet, 0.0f, at);
  }
  void orb(glm::vec3 at, glm::vec3 size, glm::vec3 colour, float eaten, float seedAt, float opacity = 1.0f, float rim = kRim) const {
    if (std::min({size.x, size.y, size.z}) <= 0.005f) return;
    draw(ball, ballCount, scaled(at, size), kBody, rim, opacity, {1.3f, 1.0f}, 0.35f, seedAt, colour, eaten, at);
  }
  void blade(const glm::mat4& model, glm::vec3 colour, float eaten, float seedAt, float opacity = 1.0f, float rim = kRim * 1.3f) const {
    draw(shard, shardCount, model, kBody, rim, opacity, {1.6f, 1.0f}, 0.5f, seedAt, colour, eaten, glm::vec3(model[3]));
  }
  // A band lying flat round `at`, tilted `tilt` about x and turned `turn` about y.
  void ring(glm::vec3 at, float radius, float thick, float tilt, float turn, glm::vec3 colour, float eaten, float seedAt, float opacity = 1.0f) const {
    if (radius <= 0.02f) return;
    const glm::mat4 m = glm::translate(glm::mat4(1.0f), at) * glm::rotate(glm::mat4(1.0f), turn, kUp) * glm::rotate(glm::mat4(1.0f), tilt, glm::vec3(1.0f, 0.0f, 0.0f)) *
                        glm::scale(glm::mat4(1.0f), glm::vec3(radius, radius * thick, radius));
    draw(band, bandCount, m, kBody, kRim, opacity, {2.0f, 1.0f}, 0.6f, seedAt, colour, eaten, at);
  }
  void tendril(const std::vector<glm::vec3>& pts, float r0, float r1, glm::vec3 colour, float eaten, float seedAt, float creep = 0.9f, float opacity = 1.0f) const {
    if (pts.size() < 2 || glm::length(pts.back() - pts.front()) < 0.03f) return;
    const std::vector<VfxVertex> g = tendrilGeometry(pts, r0, r1);
    const uint32_t first = frame.addVertices(g);
    draw(first, static_cast<uint32_t>(g.size()), glm::mat4(1.0f), kTendril, kRim, opacity, {3.0f + glm::length(pts.back() - pts.front()) * 0.8f, 0.6f}, creep, seedAt, colour,
         eaten, pts[pts.size() / 2]);
  }
  // A fragment: a shard of `size` at `at`, tumbling.
  void bit(glm::vec3 colour, glm::vec3 at, float size, float alpha, uint32_t n, bool solid = false) {
    if (alpha <= 0.01f || size <= 0.002f) return;
    Bits* into = nullptr;
    for (Bits& b : bits)
      if (b.colour == colour) into = &b;
    if (!into) bits.push_back({colour, {}}), into = &bits.back();
    VfxInstance inst;
    const glm::vec3 axis = unit(glm::vec3(hash01(seed, n * 3 + 1) - 0.5f, hash01(seed, n * 3 + 2) - 0.5f, hash01(seed, n * 3 + 3) - 0.5f));
    inst.matrix = glm::translate(glm::mat4(1.0f), at) * glm::rotate(glm::mat4(1.0f), time * (0.6f + hash01(seed, n + 900)) + static_cast<float>(n), axis) *
                  glm::scale(glm::mat4(1.0f), glm::vec3(size, size * (1.6f + hash01(seed, n + 700)), size * 0.55f));
    inst.c = {std::min(alpha, 1.0f), hash01(seed, n + 500) * 9.0f, solid ? 1.0f : 0.0f, 0.0f};
    into->list.push_back(inst);
  }
  // A fragment that is simply there (no drifting in and out): a drop, a splinter thrown out.
  void solidBit(glm::vec3 colour, glm::vec3 at, float size, float alpha, uint32_t n) {
    bit(colour, at, size, alpha, n, true);
  }
  void flush(glm::vec3 sight) {
    for (Bits& b : bits) {
      if (b.list.empty()) continue;
      const uint32_t first = static_cast<uint32_t>(frame.instances.size());
      frame.instances.insert(frame.instances.end(), b.list.begin(), b.list.end());
      draw(shard, shardCount, glm::mat4(1.0f), kFragments, kRim * 1.2f, 1.0f, {1.0f, 1.0f}, 0.0f, 0.0f, b.colour, 0.0f, sight, first, static_cast<uint32_t>(b.list.size()));
    }
    bits.clear();
  }
  void light(glm::vec3 at, glm::vec3 colour, float intensity, float distance) const {
    if (intensity > 0.02f) lights.push_back({at, colour, intensity, distance});
  }
  // Fragments falling in a spiral into `at` (strength 0..1).
  void drawnIn(glm::vec3 at, float reach, float strength, glm::vec3 colour, int count, uint32_t salt) {
    for (int i = 0; i < count; ++i) {
      const uint32_t n = static_cast<uint32_t>(i) + salt;
      const float phase = fract(hash01(seed, n) + time * 0.9f);
      const float ang = hash01(seed, n + 40) * kTau + phase * 3.4f, r = glm::mix(reach, reach * 0.08f, phase);
      const glm::vec3 p = at + glm::vec3(std::cos(ang) * r, (hash01(seed, n + 80) - 0.5f) * reach * 0.9f * (1.0f - phase), std::sin(ang) * r);
      bit(colour, p, 0.045f + 0.03f * hash01(seed, n + 120), std::sin(kPi * phase) * strength, n);
    }
  }
  // Fragments thrown out of `at` since `age` seconds, over `life`.
  void thrown(glm::vec3 at, float age, float life, float speed, glm::vec3 colour, int count, uint32_t salt, float size = 0.06f) {
    if (age < 0.0f || age > life) return;
    for (int i = 0; i < count; ++i) {
      const uint32_t n = static_cast<uint32_t>(i) + salt;
      const float a = hash01(seed, n) * kTau, up = hash01(seed, n + 30) * 1.4f - 0.3f, v = speed * (0.45f + 0.55f * hash01(seed, n + 60));
      const glm::vec3 dir = unit(glm::vec3(std::cos(a), up, std::sin(a)));
      const float slowed = 1.0f - std::exp(-age * 3.2f);  // thrown hard, then hanging
      glm::vec3 p = at + dir * (v * slowed / 3.2f) + glm::vec3(0.0f, -1.6f * age * age, 0.0f);
      solidBit(colour, p, size * (0.6f + 0.8f * hash01(seed, n + 90)), 1.0f - ease(life * 0.45f, life, age), n);
    }
  }
};

// Points from `a` to `b` (as far as `reach` of the way), lifted in an arc and swaying slowly.
std::vector<glm::vec3> swayPath(glm::vec3 a, glm::vec3 b, float reach, float lift, float sway, float time, float phase, int count = 18) {
  std::vector<glm::vec3> pts;
  const glm::vec3 way = b - a, side = unit(glm::cross(unit(way, kUp), kUp), glm::vec3(1.0f, 0.0f, 0.0f));
  const float far = std::clamp(reach, 0.0f, 1.0f);
  for (int i = 0; i <= count; ++i) {
    const float s = far * static_cast<float>(i) / count, held = std::sin(kPi * s);  // still at both ends
    pts.push_back(a + way * s + kUp * (lift * 4.0f * s * (1.0f - s) + sway * 0.5f * held * std::sin(s * 5.0f - time * 1.3f + phase * 2.0f)) +
                  side * (sway * held * std::sin(s * 7.0f + time * 1.1f + phase)));
  }
  return pts;
}
glm::vec3 pathAt(const std::vector<glm::vec3>& pts, float u) {
  if (pts.empty()) return glm::vec3(0.0f);
  const float x = std::clamp(u, 0.0f, 1.0f) * static_cast<float>(pts.size() - 1);
  const size_t i = std::min(static_cast<size_t>(x), pts.size() - 1), j = std::min(i + 1, pts.size() - 1);
  return glm::mix(pts[i], pts[j], x - static_cast<float>(i));
}

constexpr float kExit = 0.7f;  // how long a spell takes to be eaten away at its end

}  // namespace

DarknessSpell::DarknessSpell(Style style, glm::vec3 casterFeet, float casterHeight, std::vector<Target> targets, float start, float impact, uint32_t seed)
    : style_(style),
      feet_(casterFeet),
      hand_(casterFeet + glm::vec3(0.0f, std::max(casterHeight, 1.2f) * 0.66f, 0.0f)),
      start_(start),
      impact_(std::max(impact, start + 0.05f)),
      targets_(std::move(targets)),
      seed_(seed) {
  centre_ = feet_;
  if (!targets_.empty()) {
    // an area's middle is its aimed hex (the first); a field's the mean of its hexes
    centre_ = targets_.front().feet;
    if (style_ == Style::ShroudZone || style_ == Style::ShroudCast) {
      centre_ = glm::vec3(0.0f);
      for (const Target& t : targets_) centre_ += t.feet;
      centre_ /= static_cast<float>(targets_.size());
    }
    for (const Target& t : targets_) radius_ = std::max(radius_, glm::length(glm::vec2(t.feet.x - centre_.x, t.feet.z - centre_.z)) + 1.0f);
  }
  switch (style_) {
    case Style::Mark: end_ = impact_ + 3.2f + kExit; break;
    case Style::Lance: end_ = impact_ + 1.0f; break;
    case Style::Drain: end_ = impact_ + 1.9f; break;
    case Style::ShroudCast: end_ = impact_ + 1.7f; break;
    case Style::ShroudZone: impact_ = start_, end_ = 1.0e9f; break;
    case Style::Hemorrhage: end_ = impact_ + 1.9f; break;
    case Style::Silence: end_ = impact_ + 2.4f; break;
    case Style::Decay: end_ = impact_ + 2.3f; break;
    case Style::Harvest: end_ = impact_ + 1.9f; break;
    case Style::Void: end_ = impact_ + 0.95f; break;
  }
}

void DarknessSpell::stop(float now) {
  if (stopped_) return;
  stopped_ = true;
  stopAt_ = now;
  end_ = std::min(end_, now + 1.0f);
}

void DarknessSpell::build(float now, const Camera& camera, VfxFrame& frame, std::vector<VfxLight>& lights) const {
  (void)camera;
  constexpr float kLead = 0.3f;  // the Lance gathers this long before it lets go
  if (done(now) || now < start_ - (style_ == Style::Lance ? kLead : 0.0f)) return;
  Pen pen(frame, lights, now - start_ + hash01(seed_, 7) * 20.0f, seed_);
  const float since = now - impact_, s0 = hash01(seed_, 1) * 40.0f;
  const Target none{centre_, 0.0f};
  const Target& foe = targets_.empty() ? none : targets_.front();
  const float foeHeight = foe.height > 0.0f ? foe.height : 1.8f;
  const glm::vec3 chest = foe.feet + kUp * (foeHeight * 0.55f);

  // Black gathering in the caster's hand (0..1): the light round it going, a knot of black, fragments falling in.
  auto gatherAtHand = [&](float g, glm::vec3 colour) {
    if (g <= 0.0f) return;
    pen.theft(hand_, 0.9f * g, 0.5f * g);
    pen.orb(hand_, glm::vec3(0.24f * g), colour, 0.15f, s0);
    pen.drawnIn(hand_, 0.9f, g, colour, 10, 100);
    pen.light(hand_, colour, 4.0f * g, 3.0f);
  };

  switch (style_) {
    case Style::Mark: {
      const glm::vec3 way = chest - hand_;
      const float dist = glm::length(way);
      const glm::vec3 dir = unit(way), from = hand_ + dir * 0.3f;
      const float launch = std::max(start_ + 0.05f, impact_ - std::clamp(dist / 16.0f, 0.25f, 0.55f));
      const float arc = std::min(dist * 0.06f, 0.6f);
      auto flight = [&](float k) { return glm::mix(from, chest, k) + kUp * (arc * 4.0f * k * (1.0f - k)); };
      if (now < launch) {
        gatherAtHand(ease(start_, launch, now), kViolet);
      } else if (since < 0.0f) {
        const float k = (now - launch) / std::max(impact_ - launch, 1e-3f);
        const glm::vec3 p = flight(k);
        pen.theft(p, 0.85f, 0.55f);
        std::vector<glm::vec3> trail;
        for (int i = 0; i <= 12; ++i) trail.push_back(flight(std::max(k - 0.4f * static_cast<float>(i) / 12.0f, 0.0f)));
        pen.tendril(trail, 0.15f, 0.02f, kViolet, 0.1f, s0, -1.4f);
        pen.orb(p, glm::vec3(0.27f), kViolet, 0.1f, s0);
        pen.drawnIn(p, 0.6f, 1.0f, kViolet, 8, 100);
        pen.light(p, kViolet, 6.0f, 3.0f);
      } else {
        const float hit = 1.0f - ease(0.0f, 0.5f, since), out = ease(3.2f, 3.2f + kExit, since), closed = ease(0.0f, 0.35f, since);
        pen.theft(chest, 1.5f + 0.7f * hit, (0.3f + 0.4f * hit) * (1.0f - out));
        pen.orb(chest, glm::vec3(0.2f * (1.0f + 0.12f * std::sin(since * 3.0f)) + 0.25f * hit), kViolet, std::max(out, 0.12f), s0);
        const float r = foeHeight * 0.24f * glm::mix(1.7f, 1.0f, closed);
        for (int i = 0; i < 3; ++i)
          pen.ring(chest, r * (1.0f + 0.12f * static_cast<float>(i)), 1.0f, 0.5f + 1.05f * static_cast<float>(i), since * (i == 1 ? -0.9f : 0.7f) + static_cast<float>(i) * 2.1f,
                   kViolet, glm::mix(0.22f, 1.0f, out), s0 + static_cast<float>(i) * 3.0f, closed);
        pen.thrown(chest, since, 0.7f, 5.0f, kViolet, 14, 300);
        for (int i = 0; i < 6; ++i) {
          const float a = since * 0.8f + static_cast<float>(i) * kTau / 6.0f;
          pen.bit(kViolet, chest + glm::vec3(std::cos(a) * r * 1.5f, 0.25f * std::sin(a * 1.7f), std::sin(a) * r * 1.5f), 0.05f, 1.0f - out, 400u + static_cast<uint32_t>(i));
        }
        pen.light(chest, kViolet, 14.0f * hit + 2.5f * (1.0f - out), 4.0f);
      }
      break;
    }
    case Style::Lance: {
      // The caller's start is the release; the far end of the line is reached at the impact.
      const glm::vec3 last = (targets_.empty() ? feet_ : targets_.back().feet) + kUp * 0.9f;
      const glm::vec3 way = last - hand_, dir = unit(way);
      const float length = glm::length(way);
      if (now < start_) {
        gatherAtHand(ease(start_ - kLead, start_, now), kBone);
        break;
      }
      const float k = std::clamp((now - start_) / std::max(impact_ - start_, 1e-3f), 0.0f, 1.0f);
      const glm::vec3 tip = hand_ + way * k;
      if (since < 0.0f) {
        pen.theft(tip - dir * 0.6f, 1.1f, 0.5f);
        for (int w = 0; w < 2; ++w) {  // two tendrils winding behind it
          std::vector<glm::vec3> pts;
          const glm::vec3 side = unit(glm::cross(dir, kUp)), over = glm::cross(side, dir);
          for (int i = 0; i <= 16; ++i) {
            const float back = static_cast<float>(i) / 16.0f, a = back * 7.0f + (now - start_) * 9.0f + static_cast<float>(w) * kPi, r = 0.1f + 0.22f * back;
            pts.push_back(tip - dir * (0.9f + back * std::min(2.6f, length * k)) + (side * std::cos(a) + over * std::sin(a)) * r);
          }
          pen.tendril(pts, 0.09f, 0.015f, kViolet, 0.12f, s0 + static_cast<float>(w) * 5.0f, -1.6f);
        }
        pen.blade(alongX(tip - dir * 0.9f, dir, (now - start_) * 5.0f, {1.0f, 0.085f, 0.085f}), kBone, 0.0f, s0);
        pen.light(tip, kBone, 7.0f, 3.5f);
      }
      // splinters at every body it has run through
      for (size_t i = 0; i < targets_.size(); ++i) {
        if (targets_[i].height <= 0.0f) continue;
        const glm::vec3 body = targets_[i].feet + kUp * (targets_[i].height * 0.5f);
        const float at = start_ + (impact_ - start_) * std::clamp(glm::dot(body - hand_, dir) / std::max(length, 1e-3f), 0.0f, 1.0f);
        pen.thrown(body, now - at, 0.6f, 4.5f, kBone, 9, 200u + static_cast<uint32_t>(i) * 16u, 0.05f);
        pen.light(body, kBone, 8.0f * (1.0f - ease(0.0f, 0.4f, now - at)) * (now >= at ? 1.0f : 0.0f), 3.0f);
      }
      if (since >= 0.0f) {
        // it bursts at the line's far end
        const float hit = 1.0f - ease(0.0f, 0.5f, since);
        pen.theft(last, 1.4f + 1.0f * ease(0.0f, 0.4f, since), 0.6f * hit);
        pen.orb(last, glm::vec3(0.5f * hit), kViolet, ease(0.0f, 0.5f, since), s0);
        pen.thrown(last, since, 0.9f, 7.0f, kBone, 22, 600, 0.07f);
        pen.thrown(last, since, 0.8f, 5.0f, kViolet, 12, 700);
        pen.light(last, kBone, 16.0f * hit, 4.5f);
      }
      break;
    }
    case Style::Drain: {
      // The tendrils' root is the caster's hand: the smoke runs back to it.
      const float out = ease(1.1f, 1.7f, since), reach = since < 0.0f ? ease(start_, impact_, now) : 1.0f - out;
      const float hold = since < 0.0f ? 0.0f : 1.0f - out, hit = since < 0.0f ? 0.0f : 1.0f - ease(0.0f, 0.5f, since);
      if (hold > 0.0f) pen.theft(chest, 1.4f, 0.5f * hold);
      pen.theft(hand_, 0.8f, 0.35f * std::max(reach, hold));
      std::vector<glm::vec3> first;
      for (int w = 0; w < 3; ++w) {
        const std::vector<glm::vec3> pts = swayPath(hand_, chest + glm::vec3(0.0f, (static_cast<float>(w) - 1.0f) * 0.18f, 0.0f), reach, 0.25f, 0.22f, pen.time, static_cast<float>(w) * 2.1f);
        if (w == 0) first = pts;
        pen.tendril(pts, 0.085f, 0.05f, kSick, 0.05f, s0 + static_cast<float>(w) * 4.0f, 1.8f);
      }
      if (since >= 0.0f) {
        pen.orb(chest, glm::vec3(0.2f * hold), kSick, 0.2f, s0 + 9.0f);
        for (int i = 0; i < 16; ++i) {  // drops running back along the tendrils
          const uint32_t n = 100u + static_cast<uint32_t>(i);
          const float phase = fract(hash01(seed_, n) + since * 0.9f);
          pen.solidBit(kSick, pathAt(first, 1.0f - phase) + glm::vec3(0.0f, (hash01(seed_, n + 40) - 0.5f) * 0.2f, 0.0f), 0.05f, std::sin(kPi * phase) * hold, n);
        }
        const float swell = ease(0.2f, 0.9f, since) * (1.0f - ease(1.3f, 1.9f, since));
        pen.orb(hand_, glm::vec3(0.12f + 0.2f * swell), kSick, ease(1.3f, 1.9f, since), s0);
        pen.light(chest, kSick, 9.0f * hit, 3.0f);
        pen.light(hand_, kSick, 13.0f * swell, 4.0f);
      } else {
        pen.orb(hand_, glm::vec3(0.12f * reach), kSick, 0.1f, s0);
        pen.light(hand_, kSick, 3.0f * reach, 2.5f);
      }
      break;
    }
    case Style::ShroudCast: {
      if (since < 0.0f) {
        gatherAtHand(ease(start_, impact_, now), kViolet);
        break;
      }
      const float grown = ease(0.0f, 0.5f, since), gone = ease(0.4f, 1.6f, since);
      pen.theft(centre_ + kUp * 0.6f, radius_ * 1.3f * grown, 0.6f * (1.0f - gone));
      pen.orb(centre_ + kUp * 0.1f, glm::vec3(radius_, radius_ * 0.6f, radius_) * grown, kViolet, glm::mix(0.2f, 1.0f, gone), s0, 0.9f, kRim * 0.8f);
      pen.thrown(centre_ + kUp * 0.5f, since, 1.0f, 4.0f, kViolet, 18, 300);
      pen.light(centre_ + kUp * 1.5f, kViolet, 12.0f * (1.0f - ease(0.0f, 0.8f, since)), 5.0f);
      break;
    }
    case Style::ShroudZone: {
      const float vis = ease(0.0f, 0.8f, now - start_) * (stopped_ ? 1.0f - ease(stopAt_, stopAt_ + 0.9f, now) : 1.0f);
      pen.theft(centre_ + kUp * 0.5f, radius_ * 1.25f, 0.5f * vis);
      for (size_t i = 0; i < targets_.size(); ++i) {
        const uint32_t n = static_cast<uint32_t>(i);
        const glm::vec3 at = targets_[i].feet + glm::vec3((hash01(seed_, n + 10) - 0.5f) * 0.3f, 0.32f, (hash01(seed_, n + 50) - 0.5f) * 0.3f);
        // low smoke, eaten through: the bodies standing in it still show
        pen.orb(at, glm::vec3(1.05f, 0.48f + 0.1f * hash01(seed_, n + 90), 1.05f), kViolet, 0.4f + 0.1f * std::sin(pen.time * 0.5f + static_cast<float>(i)) + (1.0f - vis) * 0.6f,
                s0 + static_cast<float>(i) * 1.7f, 0.85f, kRim * 0.55f);
        for (uint32_t b = 0; b < 2; ++b) {
          const uint32_t m = 200u + n * 2u + b;
          const float phase = fract(hash01(seed_, m) + pen.time * 0.12f);
          pen.bit(kViolet, targets_[i].feet + glm::vec3((hash01(seed_, m + 300) - 0.5f) * 1.4f, 0.3f + 1.5f * phase, (hash01(seed_, m + 600) - 0.5f) * 1.4f), 0.05f,
                  std::sin(kPi * phase) * vis, m);
        }
      }
      pen.light(centre_ + kUp * 1.5f, kViolet, 3.0f * vis, radius_ * 2.0f);
      break;
    }
    case Style::Hemorrhage: {
      if (since < -0.08f) {
        gatherAtHand(ease(std::max(start_, impact_ - 0.45f), impact_ - 0.08f, now), kSick);
        break;
      }
      const float hit = 1.0f - ease(0.0f, 0.5f, since), out = ease(1.2f, 1.9f, since);
      const glm::vec3 across = unit(glm::cross(unit(glm::vec3(foe.feet.x - feet_.x, 0.0f, foe.feet.z - feet_.z), glm::vec3(0.0f, 0.0f, 1.0f)), kUp));
      const glm::vec3 cut = unit(across * 0.8f + kUp * 0.6f);  // a diagonal across the body
      pen.theft(chest, 1.3f, 0.45f * hit + 0.15f * (1.0f - out));
      // the blade crosses the body ...
      const float sweep = ease(-0.08f, 0.14f, since);
      if (since < 0.3f)
        pen.blade(alongX(chest + cut * ((sweep - 0.5f) * foeHeight * 0.9f), cut, 0.6f, {foeHeight * 0.55f, 0.03f, 0.16f}), kSick, ease(0.14f, 0.3f, since), s0, 1.0f, kRim * 1.8f);
      // ... and the gash stays
      if (since > 0.02f) pen.blade(alongX(chest, cut, 0.6f, {foeHeight * 0.36f * ease(0.02f, 0.14f, since), 0.014f, 0.05f}), kSick, glm::mix(0.2f, 1.0f, out), s0 + 3.0f);
      pen.thrown(chest, since, 0.6f, 3.5f, kSick, 10, 300, 0.045f);
      for (int i = 0; i < 14; ++i) {  // drops
        const uint32_t n = 100u + static_cast<uint32_t>(i);
        const float t = since - 0.05f - 0.07f * static_cast<float>(i);
        if (t < 0.0f) continue;
        const glm::vec3 from = chest + cut * ((hash01(seed_, n) - 0.5f) * foeHeight * 0.6f);
        const float y = std::max(from.y - 0.4f * t - 2.6f * t * t, foe.feet.y + 0.04f);
        pen.solidBit(kSick, {from.x, y, from.z}, 0.04f, (y > foe.feet.y + 0.05f ? 1.0f : 1.0f - ease(0.0f, 0.5f, t - 0.6f)) * (1.0f - out), n);
      }
      for (int w = 0; w < 3; ++w) {  // thin tendrils running down from the gash
        const glm::vec3 from = chest + cut * ((static_cast<float>(w) - 1.0f) * foeHeight * 0.22f);
        const glm::vec3 to{from.x + (hash01(seed_, 50u + static_cast<uint32_t>(w)) - 0.5f) * 0.3f, foe.feet.y + 0.03f, from.z};
        pen.tendril(swayPath(from, to, ease(0.1f + 0.1f * static_cast<float>(w), 0.9f, since), 0.0f, 0.06f, pen.time, static_cast<float>(w) * 1.7f, 12), 0.04f, 0.012f, kSick,
                    out, s0 + static_cast<float>(w) * 6.0f, -0.9f);
      }
      pen.light(chest, kSick, 10.0f * hit + 2.0f * (1.0f - out), 3.0f);
      break;
    }
    case Style::Silence: {
      if (since < 0.0f) {
        gatherAtHand(ease(start_, impact_, now), kViolet);
        break;
      }
      const float hit = 1.0f - ease(0.0f, 0.6f, since), out = ease(1.7f, 2.4f, since), spread = ease(0.0f, 0.7f, since);
      pen.theft(centre_ + kUp * 0.8f, (radius_ + 0.5f) * ease(0.0f, 0.4f, since), 0.6f * (1.0f - ease(0.9f, 2.0f, since)));
      pen.ring(centre_ + kUp * 0.12f, (radius_ + 1.0f) * spread, 1.0f, 0.0f, since * 0.4f, kViolet, glm::mix(0.1f, 1.0f, ease(0.3f, 0.9f, since)), s0);
      for (size_t i = 0; i < targets_.size(); ++i) {
        const Target& t = targets_[i];
        if (t.height <= 0.0f) continue;  // the bands close only on those standing there
        const float at = since - 0.1f - 0.05f * glm::length(glm::vec2(t.feet.x - centre_.x, t.feet.z - centre_.z)) / 1.7320508f;
        if (at < 0.0f) continue;
        const glm::vec3 head = t.feet + kUp * (t.height * 0.82f);
        const float closed = ease(0.0f, 0.35f, at);
        pen.ring(head, t.height * glm::mix(0.5f, 0.2f, closed), 1.6f, 0.0f, at * (i % 2 ? -1.3f : 1.3f), kViolet, glm::mix(0.15f, 1.0f, out), s0 + static_cast<float>(i) * 2.0f, closed);
        pen.ring(head, t.height * glm::mix(0.6f, 0.24f, closed), 1.0f, 1.2f, at * (i % 2 ? 1.0f : -1.0f), kViolet, glm::mix(0.3f, 1.0f, out), s0 + static_cast<float>(i) * 2.0f + 1.0f, closed);
        pen.thrown(head, at, 0.6f, 2.5f, kViolet, 6, 300u + static_cast<uint32_t>(i) * 8u, 0.04f);
      }
      pen.light(centre_ + kUp * 1.5f, kViolet, 11.0f * hit, 5.0f);
      break;
    }
    case Style::Decay: {
      // Out of the ground and up round the body; they let go and sink back.
      const float out = ease(1.6f, 2.3f, since), climbed = ease(start_, impact_ + 0.2f, now), hold = climbed * (1.0f - out);
      pen.theft(foe.feet + kUp * (foeHeight * 0.5f), foeHeight * 0.9f, 0.5f * hold);
      for (int w = 0; w < 5; ++w) {
        std::vector<glm::vec3> pts;
        const float a0 = static_cast<float>(w) * kTau / 5.0f + s0, turns = 1.1f + 0.3f * hash01(seed_, 20u + static_cast<uint32_t>(w));
        const float reach = climbed * (1.0f - 0.15f * hash01(seed_, 30u + static_cast<uint32_t>(w))) * (1.0f - out);
        for (int i = 0; i <= 22; ++i) {
          const float s = reach * static_cast<float>(i) / 22.0f, a = a0 + s * turns * kTau + 0.25f * std::sin(pen.time * 0.9f + static_cast<float>(w));
          const float r = foeHeight * 0.3f * (1.0f - 0.35f * s) + 0.05f * std::sin(s * 9.0f + pen.time);
          pts.push_back(foe.feet + glm::vec3(std::cos(a) * r, s * foeHeight * 1.05f, std::sin(a) * r));
        }
        pen.tendril(pts, 0.085f, 0.02f, kViolet, 0.08f + 0.5f * out, s0 + static_cast<float>(w) * 3.0f, -0.7f);
      }
      if (since >= 0.0f) {
        for (int i = 0; i < 14; ++i) {  // the body wasting: fragments falling from its head to its feet
          const uint32_t n = 100u + static_cast<uint32_t>(i);
          const float phase = fract(hash01(seed_, n) + since * 0.7f);
          pen.bit(kAsh, foe.feet + glm::vec3((hash01(seed_, n + 40) - 0.5f) * 0.7f, foeHeight * (1.0f - phase), (hash01(seed_, n + 80) - 0.5f) * 0.5f), 0.04f,
                  std::sin(kPi * phase) * (1.0f - out), n);
        }
      }
      pen.light(foe.feet + kUp * (foeHeight * 0.5f), kViolet, 6.0f * hold + 5.0f * (since >= 0.0f ? 1.0f - ease(0.0f, 0.5f, since) : 0.0f), 3.5f);
      break;
    }
    case Style::Harvest: {
      if (since < -0.3f) gatherAtHand(ease(start_, impact_ - 0.3f, now), kViolet);
      const float hit = since < 0.0f ? 0.0f : 1.0f - ease(0.0f, 0.6f, since);
      if (since >= -0.3f) {
        pen.theft(centre_ + kUp * 0.8f, radius_ + 0.5f, 0.5f * (1.0f - ease(0.5f, 1.4f, since)) * ease(-0.3f, 0.0f, since));
        // the scythes: two blades of black sweeping round the area at the waist, thick at their leading edge
        const float swept = ease(-0.3f, 0.45f, since), gone = ease(0.3f, 0.7f, since), reachR = radius_ + 0.6f;
        for (int w = 0; w < 2; ++w) {
          std::vector<glm::vec3> pts;
          const float lead = s0 + static_cast<float>(w) * kPi + swept * kTau * 0.6f;
          for (int i = 0; i <= 20; ++i) {
            const float a = lead - 1.9f * static_cast<float>(i) / 20.0f;
            pts.push_back(centre_ + glm::vec3(std::cos(a) * reachR, 0.85f + 0.1f * std::sin(a * 2.0f), std::sin(a) * reachR));
          }
          pen.tendril(pts, 0.2f, 0.01f, kViolet, 0.05f + gone, s0 + static_cast<float>(w) * 7.0f, -2.2f);
        }
      }
      for (size_t i = 0; i < targets_.size(); ++i) {
        const Target& t = targets_[i];
        if (t.height <= 0.0f) continue;
        const glm::vec3 body = t.feet + kUp * (t.height * 0.55f);
        const float at = since - 0.03f * glm::length(glm::vec2(t.feet.x - centre_.x, t.feet.z - centre_.z)) / 1.7320508f;
        pen.thrown(body, at, 0.6f, 3.5f, kViolet, 8, 300u + static_cast<uint32_t>(i) * 10u, 0.05f);
        // the soul: pulled out of the body, hanging a beat, then flying to the caster's hand
        const float k = ease(0.35f, 1.25f, at), lifted = ease(0.05f, 0.4f, at);
        if (at < 0.05f || at > 1.35f) continue;
        const float arc = 0.9f + 0.3f * hash01(seed_, 50u + static_cast<uint32_t>(i));
        auto flight = [&](float u) { return glm::mix(body + kUp * (0.6f * lifted), hand_, u) + kUp * (arc * 4.0f * u * (1.0f - u)); };
        std::vector<glm::vec3> trail;
        for (int j = 0; j <= 10; ++j) trail.push_back(flight(std::max(k - 0.3f * static_cast<float>(j) / 10.0f, 0.0f)));
        const float fade = 1.0f - ease(1.2f, 1.35f, at);
        pen.tendril(trail, 0.07f, 0.01f, kPale, 0.1f + (1.0f - fade), s0 + static_cast<float>(i), -1.5f);
        pen.orb(flight(k), glm::vec3(0.13f * lifted * fade), kPale, 0.1f, s0 + static_cast<float>(i) * 2.0f, 1.0f, kRim * 1.4f);
        pen.light(flight(k), kPale, 3.0f * lifted * fade, 2.0f);
      }
      pen.light(centre_ + kUp * 1.2f, kViolet, 12.0f * hit, 5.0f);
      pen.light(hand_, kPale, 12.0f * ease(0.8f, 1.3f, since) * (1.0f - ease(1.4f, 1.9f, since)), 3.5f);
      break;
    }
    case Style::Void: {
      const float swell = std::min(0.9f, impact_ - start_), g = ease(impact_ - swell, impact_, now);
      if (now < impact_ - swell) gatherAtHand(ease(start_, impact_ - swell, now), kViolet);
      if (since < 0.0f) {
        if (g <= 0.0f) break;
        const float r = 0.12f + 1.15f * g;
        pen.theft(chest, 1.2f + 2.4f * g, 0.78f * g);
        for (int w = 0; w < 8; ++w) {  // tendrils reaching out of it and drawing back
          const uint32_t n = 20u + static_cast<uint32_t>(w);
          const float a = hash01(seed_, n) * kTau, lift = hash01(seed_, n + 10) * 1.2f - 0.4f;
          const float reach = std::abs(std::sin(kPi * fract(pen.time * 0.7f + hash01(seed_, n + 20))));
          const glm::vec3 dir = unit(glm::vec3(std::cos(a), lift, std::sin(a)));
          pen.tendril(swayPath(chest + dir * (r * 0.6f), chest + dir * (r + 1.3f + 0.5f * foeHeight), reach * g, 0.0f, 0.18f, pen.time, static_cast<float>(w) * 1.3f, 14), 0.1f, 0.015f,
                      kViolet, 0.1f, s0 + static_cast<float>(w) * 2.0f, 1.2f);
        }
        pen.orb(chest, glm::vec3(r), kViolet, 0.08f, s0, 1.0f, kRim * 1.2f);
        pen.drawnIn(chest, 2.6f, g, kViolet, 16, 100);
        pen.light(chest, kViolet, 3.0f * g, 4.0f);
      } else {
        // it folds in on itself and throws its fragments out
        const float fold = ease(0.0f, 0.22f, since), flash = 1.0f - ease(0.0f, 0.6f, since);
        pen.theft(chest, 3.6f * (1.0f + 0.5f * fold), 0.78f * flash);
        pen.orb(chest, glm::vec3(1.27f * (1.0f - fold)), kViolet, fold, s0, 1.0f, kRim * 2.0f);
        pen.thrown(chest, since, 0.9f, 9.0f, kViolet, 28, 300, 0.08f);
        pen.light(chest, kViolet, 30.0f * flash, 6.0f);
      }
      break;
    }
  }
  pen.flush(style_ == Style::ShroudZone || style_ == Style::ShroudCast || style_ == Style::Silence || style_ == Style::Harvest ? centre_ : chest);
}

}  // namespace ember
