#include "render/vfx/EmberFx.h"

#include <algorithm>
#include <cmath>
#include <numbers>

#include <glm/gtc/matrix_transform.hpp>

#include "render/VfxGeometry.h"
#include "render/vfx/IceParts.h"

namespace ember {

using namespace icefx;  // ease, alongAxis

namespace {

constexpr float kPi = std::numbers::pi_v<float>, kTau = 2.0f * kPi;
constexpr glm::vec3 kUp{0.0f, 1.0f, 0.0f};
constexpr glm::vec3 kRed{1.0f, 0.11f, 0.09f};  // the light: deep red, never orange
// The Ember material's modes (shaders/vfx.hlsl).
constexpr float kSparkMode = 0.0f, kThreadMode = 1.0f, kArcMode = 2.0f;
// The spec's simulation: thrown hard, then slowed until they float (drag); sparks barely sink (gravity).
constexpr float kDrag = 1.8f, kGravity = 0.35f;
// The spec's sizes are a close-up's; the board is seen from far: sizes x kBoard, speeds x kReach (its "tune by eye").
constexpr float kBoard = 2.2f, kReach = 0.7f;
constexpr float kPull = 1.3f;          // toward the eye: over the cards (CombatFx kPull)
constexpr int kTrail = 16;             // a thread's trail points (the spec's ring)
constexpr float kTrailSeconds = 0.85f; // how far back the trail reaches
constexpr float kSoot = 0.9f;          // the soot outlives the glow by this
constexpr float kSwing = 0.24f, kArcLife = 0.5f;
constexpr float kArcFrom = 2.05f, kArcTo = -0.55f;  // the swing: from up and behind, down and through
constexpr float kSparkGlow = 5.0f, kThreadGlow = 4.0f, kArcGlow = 6.0f;  // above 1: the bloom picks them up

glm::vec3 unit(glm::vec3 v, glm::vec3 otherwise = {1.0f, 0.0f, 0.0f}) {
  const float l = glm::length(v);
  return l > 1e-5f ? v / l : otherwise;
}
glm::vec3 pulled(glm::vec3 p, glm::vec3 eye, float by) {
  const glm::vec3 d = eye - p;
  const float len = glm::length(d);
  return len > by + 0.5f ? p + d * (by / len) : p;
}

struct Rng {
  uint32_t s;
  float next() {
    s = s * 1664525u + 1013904223u;
    return static_cast<float>((s >> 8) & 0xFFFFFFu) / 16777216.0f;
  }
  float in(float a, float b) { return a + (b - a) * next(); }
  glm::vec3 unit() {
    const float z = in(-1.0f, 1.0f);
    const float a = next() * kTau;
    const float r = std::sqrt(std::max(0.0f, 1.0f - z * z));
    return {r * std::cos(a), z, r * std::sin(a)};
  }
};

// Where a spark or a thread is at `age`: thrown, slowed by the drag, drifting, carried round on a slow swirl that grows as it slows.
glm::vec3 moteAt(const EmberFx::Mote& m, float age) {
  age = std::max(age, 0.0f);
  const float slowed = (1.0f - std::exp(-kDrag * age)) / kDrag;
  glm::vec3 p = m.from + m.vel * slowed;
  p.y += m.rise * (age - slowed);
  const float a = m.swirl * (1.0f - std::exp(-age * 1.6f)), w = m.turn;
  const float p0 = m.phase, p1 = m.phase * 1.7f + 1.3f, p2 = m.phase * 2.3f + 4.1f;
  p += glm::vec3(std::sin(age * w + p0) + 0.45f * std::sin(age * w * 2.3f + p1), std::sin(age * w * 0.8f + p1) + 0.45f * std::cos(age * w * 2.1f + p2),
                 std::cos(age * w * 1.1f + p2) + 0.45f * std::sin(age * w * 1.9f + p0)) * a;
  p.y = std::max(p.y, m.floor);
  return p;
}

const std::vector<VfxVertex>& sparkGeometry() {
  static const std::vector<VfxVertex> g = vfxgeo::sphere(1.0f, 8, 6);
  return g;
}

// A thread: a tube through world points (u = 0 at its head, the first point, 1 at its tail; v round it), `r0` thick at the head.
std::vector<VfxVertex> threadGeometry(const std::vector<glm::vec3>& pts, float r0, float r1) {
  constexpr int around = 6;
  std::vector<VfxVertex> out;
  const int n = static_cast<int>(pts.size());
  if (n < 2) return out;
  std::vector<VfxVertex> rings(static_cast<size_t>(n) * (around + 1));
  glm::vec3 normal{0.0f};
  for (int i = 0; i < n; ++i) {
    const glm::vec3 t = unit(pts[std::min(i + 1, n - 1)] - pts[std::max(i - 1, 0)], kUp);
    const glm::vec3 fresh = unit(glm::cross(t, std::abs(t.y) < 0.9f ? kUp : glm::vec3(1.0f, 0.0f, 0.0f)));
    normal = i == 0 ? fresh : unit(normal - t * glm::dot(normal, t), fresh);
    const glm::vec3 b = glm::cross(t, normal);
    const float u = static_cast<float>(i) / static_cast<float>(n - 1), r = glm::mix(r0, r1, u);
    for (int j = 0; j <= around; ++j) {
      const float a = static_cast<float>(j) / around * kTau;
      const glm::vec3 dir = normal * std::cos(a) + b * std::sin(a);
      rings[static_cast<size_t>(i) * (around + 1) + j] = {pts[i] + dir * r, u, dir, static_cast<float>(j) / around};
    }
  }
  out.reserve(static_cast<size_t>(n - 1) * around * 6);
  for (int i = 1; i < n; ++i)
    for (int j = 1; j <= around; ++j) {
      const VfxVertex &a = rings[static_cast<size_t>(i - 1) * (around + 1) + j - 1], &b = rings[static_cast<size_t>(i) * (around + 1) + j - 1],
                      &c = rings[static_cast<size_t>(i) * (around + 1) + j], &d = rings[static_cast<size_t>(i - 1) * (around + 1) + j];
      out.insert(out.end(), {a, b, d, b, c, d});
    }
  return out;
}

// A point of the swing: angle `a` round the centre, `reach` of the radius out.
glm::vec3 arcPoint(glm::vec3 centre, glm::vec3 dir, glm::vec3 lift, float radius, float a, float reach) {
  return centre + (dir * std::cos(a) + lift * std::sin(a)) * (radius * reach);
}
// The way the blade moves there.
glm::vec3 arcMotion(glm::vec3 dir, glm::vec3 lift, float a) { return dir * std::sin(a) - lift * std::cos(a); }

// The swing's body: a lens swept along the blade's path (u = 0 where the swing began, 1 at its end; v round it), a closed mesh with its
// own thickness, the blade's outer half wide.
std::vector<VfxVertex> arcGeometry(glm::vec3 centre, glm::vec3 dir, glm::vec3 lift, float radius, glm::vec3 eye) {
  constexpr int along = 28, around = 8;
  const glm::vec3 normal = unit(glm::cross(dir, lift));
  std::vector<VfxVertex> rings(static_cast<size_t>(along + 1) * (around + 1));
  for (int i = 0; i <= along; ++i) {
    const float u = static_cast<float>(i) / along, a = glm::mix(kArcFrom, kArcTo, u);
    const glm::vec3 radial = dir * std::cos(a) + lift * std::sin(a);
    const float taper = 0.2f + 0.8f * std::sin(kPi * std::clamp(u * 0.85f + 0.15f, 0.0f, 1.0f));
    const float half = radius * 0.24f * taper, thick = 0.055f * taper;
    const glm::vec3 mid = centre + radial * (radius * 0.74f);
    for (int j = 0; j <= around; ++j) {
      const float t = static_cast<float>(j) / around * kTau;
      const glm::vec3 n = unit(radial * (std::cos(t) * thick) + normal * (std::sin(t) * half));
      rings[static_cast<size_t>(i) * (around + 1) + j] = {pulled(mid + radial * (std::cos(t) * half) + normal * (std::sin(t) * thick), eye, kPull), u, n,
                                                           static_cast<float>(j) / around};
    }
  }
  std::vector<VfxVertex> out;
  out.reserve(static_cast<size_t>(along) * around * 6);
  for (int i = 1; i <= along; ++i)
    for (int j = 1; j <= around; ++j) {
      const VfxVertex &a = rings[static_cast<size_t>(i - 1) * (around + 1) + j - 1], &b = rings[static_cast<size_t>(i) * (around + 1) + j - 1],
                      &c = rings[static_cast<size_t>(i) * (around + 1) + j], &d = rings[static_cast<size_t>(i - 1) * (around + 1) + j];
      out.insert(out.end(), {a, b, d, b, c, d});
    }
  return out;
}

void draw(VfxFrame& frame, uint32_t first, uint32_t count, float time, float mode, float glow, float opacity, glm::vec4 params1, float eaten, glm::vec3 sight,
          uint32_t firstInstance = 0xFFFFFFFFu, uint32_t instances = 1) {
  if (count == 0 || opacity <= 0.003f || instances == 0) return;
  VfxDraw d;
  d.gpu.model = glm::mat4(1.0f);
  d.gpu.params0 = {time, mode, glow, std::min(opacity, 1.0f)};
  d.gpu.params1 = params1;
  d.gpu.color = {0.0f, 0.0f, 0.0f, std::clamp(eaten, 0.0f, 1.0f)};
  d.gpu.firstVertex = first, d.gpu.vertexCount = count, d.gpu.firstInstance = firstInstance;
  d.gpu.material = static_cast<uint32_t>(VfxMaterial::Ember);
  d.gpu.sightAt = sight;
  d.instances = instances;
  d.blend = VfxBlend::Alpha;  // the soot covers: it can never be added
  d.depthTest = true;
  frame.draws.push_back(d);
}

EmberFx::Mote mote(Rng& r, bool thread, glm::vec3 from, glm::vec3 vel, float born, float life, float size, float heat, float rise, float swirl, float turn, float floor) {
  EmberFx::Mote m;
  m.thread = thread, m.from = from, m.vel = vel, m.born = born, m.life = life, m.size = size * kBoard, m.heat = heat;
  m.rise = rise, m.swirl = swirl, m.turn = turn, m.floor = floor;
  m.phase = r.next() * kTau;
  return m;
}
// What a spark sinks at once it floats; a thread drifts up a little.
constexpr float kSink = -kGravity / kDrag, kDrift = 0.08f;

}  // namespace

void EmberFx::swordAttack(const Target& striker, const Target& foe, float start, float impact) {
  Effect e;
  e.kind = Kind::Sword;
  e.seed = (++serial_) * 2654435761u + 0x9e37u;
  Rng r{e.seed};
  const float h = std::clamp(striker.height, 1.2f, 3.2f);
  glm::vec3 way = foe.feet - striker.feet;
  way.y = 0.0f;
  const float dist = glm::length(way);
  e.dir = dist > 1e-3f ? way / dist : glm::vec3(0.0f, 0.0f, 1.0f);
  const glm::vec3 side = glm::cross(e.dir, kUp);
  e.lift = glm::normalize(kUp * 0.82f + side * (r.next() < 0.5f ? -0.57f : 0.57f));  // a diagonal cut, either way
  e.centre = striker.feet + kUp * (h * 0.56f);
  e.radius = std::clamp(dist * 0.8f, 0.9f, 1.7f);
  e.ground = striker.feet.y;
  e.sight = striker.feet;
  e.start = start;
  e.impact = std::max(impact, start + 0.05f);
  e.swingAt = std::max(start, e.impact - kSwing * 0.75f);  // the blade crosses the body three quarters into its swing
  e.hilt = striker.feet + kUp * (h * 0.5f) + e.dir * 0.28f;
  e.tip = e.hilt + unit(arcPoint(e.centre, e.dir, e.lift, e.radius, kArcFrom, 1.0f) - e.hilt, kUp) * (h * 0.5f);
  const float floor = e.ground + 0.02f;

  // The charge: threads coiling on the blade (20 a second), sparks off it (30 a second)
  const float charge = e.swingAt - start;
  if (charge > 0.08f) {
    const int threads = std::max(3, static_cast<int>(std::lround(20.0f * charge))), sparks = std::max(4, static_cast<int>(std::lround(30.0f * charge)));
    for (int i = 0; i < threads; ++i) {
      const float born = start + charge * (static_cast<float>(i) + r.next()) / static_cast<float>(threads);
      const glm::vec3 from = glm::mix(e.hilt, e.tip, r.next());
      const glm::vec3 vel = r.unit() * (r.in(0.2f, 0.5f) * kReach);
      const float life = r.in(0.4f, 0.7f);
      e.motes.push_back(mote(r, true, from, vel, born, life, 0.006f, 0.9f, 0.04f, r.in(0.07f, 0.11f), r.in(7.0f, 10.0f), floor));
    }
    for (int i = 0; i < sparks; ++i) {
      const float born = start + charge * (static_cast<float>(i) + r.next()) / static_cast<float>(sparks);
      const glm::vec3 from = glm::mix(e.hilt, e.tip, r.next());
      const glm::vec3 vel = r.unit() * (r.in(0.5f, 1.5f) * kReach);
      const float life = r.in(0.3f, 0.6f);
      e.motes.push_back(mote(r, false, from, vel, born, life, 0.010f, r.in(0.8f, 1.0f), kSink, r.in(0.04f, 0.09f), r.in(2.0f, 4.0f), floor));
    }
  }
  // The swing: sparks peeling off the arc's tail (200 a second), the blade's own speed in them
  const float bladeSpeed = e.radius * (kArcFrom - kArcTo) / kSwing;
  const int peeled = static_cast<int>(std::lround(200.0f * kSwing));
  for (int i = 0; i < peeled; ++i) {
    const float u = r.next(), a = glm::mix(kArcFrom, kArcTo, u);
    const glm::vec3 from = arcPoint(e.centre, e.dir, e.lift, e.radius, a, r.in(0.5f, 1.0f));
    const glm::vec3 out = unit(from - e.centre, kUp);
    const glm::vec3 vel = arcMotion(e.dir, e.lift, a) * (bladeSpeed * 0.3f * kReach) + unit(out + r.unit() * 0.8f, out) * (r.in(1.0f, 3.0f) * kReach);
    const float life = r.in(0.6f, 1.2f);
    e.motes.push_back(mote(r, false, from, vel, e.swingAt + kSwing * u, life, r.in(0.010f, 0.012f), r.in(0.8f, 1.0f), kSink, r.in(0.08f, 0.18f), r.in(1.4f, 3.0f), floor));
  }
  // The burst at the swing's end: 250 sparks sprayed along the swing, 40 threads (the ones that turn into the soot curls)
  const float burst = e.swingAt + kSwing;
  for (int i = 0; i < 250; ++i) {
    const float a = glm::mix(kArcFrom, kArcTo, r.next());
    const glm::vec3 from = arcPoint(e.centre, e.dir, e.lift, e.radius, a, r.in(0.55f, 1.0f));
    const glm::vec3 out = unit(from - e.centre, kUp);
    const glm::vec3 way3 = unit(arcMotion(e.dir, e.lift, a) * 0.55f + out * 0.35f + r.unit() * 0.6f, out);
    const float speed = r.in(2.0f, 6.0f) * kReach, life = r.in(1.2f, 2.0f);
    e.motes.push_back(mote(r, false, from, way3 * speed, burst + r.next() * 0.06f, life, r.in(0.010f, 0.014f), r.in(0.7f, 1.0f), kSink, r.in(0.12f, 0.25f), r.in(1.2f, 2.8f), floor));
  }
  for (int i = 0; i < 40; ++i) {
    const float a = glm::mix(kArcFrom, kArcTo, r.next());
    const glm::vec3 from = arcPoint(e.centre, e.dir, e.lift, e.radius, a, r.in(0.5f, 1.0f));
    const glm::vec3 out = unit(from - e.centre, kUp);
    const glm::vec3 way3 = unit(arcMotion(e.dir, e.lift, a) * 0.5f + out * 0.4f + r.unit() * 0.7f, out);
    const float speed = r.in(1.0f, 3.0f) * kReach, life = r.in(0.8f, 1.2f);
    e.motes.push_back(mote(r, true, from, way3 * speed, burst + r.next() * 0.08f, life, 0.008f, 1.0f, kDrift, r.in(0.12f, 0.2f), r.in(5.0f, 8.0f), floor));
  }
  e.end = e.impact + 0.5f;
  for (const Mote& m : e.motes) e.end = std::max(e.end, m.born + m.life + (m.thread ? kSoot : 0.0f));
  effects_.push_back(std::move(e));
}

void EmberFx::hit(const Target& body, glm::vec3 from, float at, float seconds) {
  Effect e;
  e.kind = Kind::Hit;
  e.seed = (++serial_) * 2654435761u + 0x51edu;
  Rng r{e.seed};
  const float h = std::clamp(body.height, 1.0f, 3.2f);
  glm::vec3 way = body.feet - from;
  way.y = 0.0f;
  e.dir = unit(way, glm::vec3(0.0f, 0.0f, 1.0f));
  e.body = body.feet + kUp * (h * 0.55f);
  e.sight = body.feet;
  e.start = e.impact = at;
  e.seconds = seconds;
  e.ground = body.feet.y;
  const float floor = e.ground + 0.02f;
  // the contact: sparks thrown away from the striker, a few threads
  for (int i = 0; i < 36; ++i) {
    const glm::vec3 vel = unit(e.dir * 0.7f + kUp * 0.25f + r.unit() * 0.8f, e.dir) * (r.in(1.5f, 4.0f) * kReach);
    const float life = r.in(0.6f, 1.2f);
    e.motes.push_back(mote(r, false, e.body, vel, at + r.next() * 0.04f, life, r.in(0.010f, 0.013f), r.in(0.8f, 1.0f), kSink, r.in(0.08f, 0.18f), r.in(1.4f, 3.0f), floor));
  }
  for (int i = 0; i < 8; ++i) {
    const glm::vec3 vel = unit(e.dir * 0.6f + r.unit() * 0.8f, e.dir) * (r.in(1.0f, 2.5f) * kReach);
    const float life = r.in(0.7f, 1.0f);
    e.motes.push_back(mote(r, true, e.body, vel, at + r.next() * 0.05f, life, 0.008f, 1.0f, kDrift, r.in(0.1f, 0.18f), r.in(5.0f, 8.0f), floor));
  }
  // the burn: thin soot curls rising slowly from the wound (3 a second), a spark now and then (1 a second)
  const int curls = std::max(1, static_cast<int>(std::lround(3.0f * seconds))), sparks = std::max(1, static_cast<int>(std::lround(seconds)));
  for (int i = 0; i < curls; ++i) {
    const float born = at + 0.15f + seconds * (static_cast<float>(i) + r.next()) / static_cast<float>(curls);
    const glm::vec3 from3 = e.body + glm::vec3(r.in(-0.22f, 0.22f), r.in(-0.25f, 0.2f) * h * 0.5f, r.in(-0.22f, 0.22f));
    const glm::vec3 vel = r.unit() * 0.08f;
    const float rise = r.in(0.2f, 0.4f), life = r.in(1.5f, 2.5f);
    e.motes.push_back(mote(r, true, from3, vel, born, life, 0.007f, 0.3f, rise, r.in(0.05f, 0.1f), r.in(2.0f, 3.2f), floor));
  }
  for (int i = 0; i < sparks; ++i) {
    const float born = at + 0.3f + seconds * (static_cast<float>(i) + r.next()) / static_cast<float>(sparks);
    const glm::vec3 from3 = e.body + glm::vec3(r.in(-0.2f, 0.2f), r.in(-0.2f, 0.2f), r.in(-0.2f, 0.2f));
    const glm::vec3 vel = unit(kUp + r.unit() * 0.8f, kUp) * (r.in(0.3f, 0.7f) * kReach);
    const float life = r.in(0.3f, 0.5f);
    e.motes.push_back(mote(r, false, from3, vel, born, life, 0.008f, 0.9f, 0.1f, r.in(0.04f, 0.08f), r.in(2.0f, 4.0f), floor));
  }
  e.end = at + seconds + 0.8f;
  for (const Mote& m : e.motes) e.end = std::max(e.end, m.born + m.life + (m.thread ? kSoot : 0.0f));
  effects_.push_back(std::move(e));
}

void EmberFx::streak(const Target& striker, const Target& foe, float release, float impact) {
  Effect e;
  e.kind = Kind::Streak;
  e.seed = (++serial_) * 2654435761u + 0x7a11u;
  Rng r{e.seed};
  e.hilt = striker.feet + kUp * (std::clamp(striker.height, 1.2f, 3.2f) * 0.6f);
  e.tip = foe.feet + kUp * (std::clamp(foe.height, 1.0f, 3.2f) * 0.55f);
  e.dir = unit(e.tip - e.hilt, glm::vec3(0.0f, 0.0f, 1.0f));
  e.sight = striker.feet;
  e.start = release;
  e.impact = std::max(impact, release + 0.05f);
  e.ground = std::min(striker.feet.y, foe.feet.y);
  // the soot trail: threads shed along the flight (60 a second)
  const float flight = e.impact - release;
  const int shed = std::max(4, static_cast<int>(std::lround(60.0f * flight)));
  for (int i = 0; i < shed; ++i) {
    const float k = (static_cast<float>(i) + r.next()) / static_cast<float>(shed);
    const glm::vec3 vel = e.dir * 0.6f + r.unit() * 0.3f;
    const float life = r.in(0.5f, 0.8f);
    e.motes.push_back(mote(r, true, glm::mix(e.hilt, e.tip, k), vel, release + flight * k, life, 0.007f, 0.8f, kDrift, r.in(0.06f, 0.12f), r.in(5.0f, 8.0f), e.ground + 0.02f));
  }
  e.end = e.impact;
  for (const Mote& m : e.motes) e.end = std::max(e.end, m.born + m.life + kSoot);
  effects_.push_back(std::move(e));
}

void EmberFx::primordial(const Target& caster, const std::vector<glm::vec3>& hexes, float start, float impact) {
  if (hexes.empty()) return;
  Effect e;
  e.kind = Kind::Primordial;
  e.seed = (++serial_) * 2654435761u + 0xb7a5u;
  Rng r{e.seed};
  e.cells = hexes;
  e.body = hexes.front();
  e.hilt = caster.feet + kUp * (std::clamp(caster.height, 1.2f, 3.2f) * 0.66f);
  e.sight = e.body;
  e.start = start;
  e.impact = std::max(impact, start + 0.1f);
  e.ground = e.body.y;
  e.radius = 1.0f;
  for (const glm::vec3& h : hexes) e.radius = std::max(e.radius, glm::length(glm::vec2(h.x - e.body.x, h.z - e.body.z)));
  const float lead = e.impact - start;
  // the caster's hand: threads coiling, sparks
  const int handThreads = std::max(3, static_cast<int>(std::lround(20.0f * lead))), handSparks = std::max(4, static_cast<int>(std::lround(30.0f * lead)));
  for (int i = 0; i < handThreads + handSparks; ++i) {
    const bool thread = i < handThreads;
    const float born = start + lead * r.next();
    const glm::vec3 from = e.hilt + r.unit() * 0.12f;
    const glm::vec3 vel = r.unit() * ((thread ? r.in(0.2f, 0.5f) : r.in(0.5f, 1.5f)) * kReach);
    const float life = thread ? r.in(0.4f, 0.7f) : r.in(0.3f, 0.6f);
    e.motes.push_back(mote(r, thread, from, vel, born, life, thread ? 0.006f : 0.010f, 0.9f, thread ? 0.04f : kSink, r.in(0.06f, 0.11f), thread ? r.in(7.0f, 10.0f) : r.in(2.0f, 4.0f),
                           caster.feet.y + 0.02f));
  }
  const float rise = std::min(0.9f, std::max(lead - 0.05f, 0.3f));
  for (const glm::vec3& h : hexes) {
    const float ring = std::round(glm::length(glm::vec2(h.x - e.body.x, h.z - e.body.z)) / 1.7320508f);
    const bool middle = ring < 0.5f;
    const float erupt = e.impact + ring * 0.055f, floor = h.y + 0.02f;
    glm::vec3 out{h.x - e.body.x, 0.0f, h.z - e.body.z};
    out = unit(out, glm::vec3(0.0f));
    // before: embers rising from the ground, a thread creeping up
    for (int i = 0; i < 6; ++i) {
      const glm::vec3 from = h + glm::vec3(r.in(-0.7f, 0.7f), 0.04f, r.in(-0.7f, 0.7f));
      const glm::vec3 vel = glm::vec3(r.in(-0.15f, 0.15f), r.in(0.3f, 0.8f), r.in(-0.15f, 0.15f));
      const float born = e.impact - rise + r.next() * rise * 0.85f, life = r.in(0.6f, 1.1f);
      e.motes.push_back(mote(r, false, from, vel, born, life, 0.010f, r.in(0.7f, 1.0f), r.in(0.3f, 0.6f), r.in(0.05f, 0.1f), r.in(2.0f, 4.0f), floor));
    }
    {
      const glm::vec3 from = h + glm::vec3(r.in(-0.6f, 0.6f), 0.05f, r.in(-0.6f, 0.6f));
      const float born = e.impact - rise + r.next() * rise * 0.6f;
      e.motes.push_back(mote(r, true, from, r.unit() * 0.1f, born, r.in(0.5f, 0.8f), 0.007f, 0.9f, r.in(0.3f, 0.5f), r.in(0.07f, 0.12f), r.in(5.0f, 8.0f), floor));
    }
    // the burst: sparks sprayed up and out in sharp sprays, the threads that turn into soot curls
    const int sprayed = middle ? 150 : 28, curls = middle ? 22 : 3;
    for (int i = 0; i < sprayed; ++i) {
      const glm::vec3 from = h + glm::vec3(r.in(-0.5f, 0.5f), r.in(0.05f, 0.5f), r.in(-0.5f, 0.5f));
      const glm::vec3 way = unit(kUp * 1.0f + out * 0.5f + r.unit() * 0.75f, kUp);
      const float speed = r.in(2.0f, 6.0f) * kReach * (middle ? 1.5f : 1.0f), life = r.in(1.2f, 2.0f);
      e.motes.push_back(mote(r, false, from, way * speed, erupt + r.next() * 0.08f, life, r.in(0.010f, 0.014f), r.in(0.7f, 1.0f), kSink, r.in(0.12f, 0.25f), r.in(1.2f, 2.8f), floor));
    }
    for (int i = 0; i < curls; ++i) {
      const glm::vec3 from = h + glm::vec3(r.in(-0.5f, 0.5f), r.in(0.1f, 0.6f), r.in(-0.5f, 0.5f));
      const glm::vec3 way = unit(kUp * 0.8f + out * 0.5f + r.unit() * 0.8f, kUp);
      const float speed = r.in(1.0f, 3.0f) * kReach * (middle ? 1.4f : 1.0f), life = r.in(0.8f, 1.2f);
      e.motes.push_back(mote(r, true, from, way * speed, erupt + r.next() * 0.1f, life, 0.008f, 1.0f, kDrift, r.in(0.12f, 0.2f), r.in(5.0f, 8.0f), floor));
    }
    // after: ash falling (cold flecks: no light of their own)
    for (int i = 0; i < 5; ++i) {
      const glm::vec3 from = h + glm::vec3(r.in(-0.8f, 0.8f), r.in(1.6f, 3.0f), r.in(-0.8f, 0.8f));
      const float born = erupt + r.in(0.3f, 1.4f), life = r.in(1.8f, 2.8f);
      e.motes.push_back(mote(r, false, from, r.unit() * 0.1f, born, life, 0.009f, 0.03f, -r.in(0.5f, 0.9f), r.in(0.1f, 0.2f), r.in(1.0f, 2.0f), floor));
    }
  }
  e.end = e.impact + 2.2f;
  for (const Mote& m : e.motes) e.end = std::max(e.end, m.born + m.life + (m.thread ? kSoot : 0.0f));
  effects_.push_back(std::move(e));
}

void EmberFx::rain(const Target& caster, const std::vector<glm::vec3>& hexes, float start, float impact) {
  if (hexes.empty()) return;
  Effect e;
  e.kind = Kind::Rain;
  e.seed = (++serial_) * 2654435761u + 0x3a17u;
  Rng r{e.seed};
  e.cells = hexes;
  e.body = glm::vec3(0.0f);
  for (const glm::vec3& h : hexes) e.body += h;
  e.body /= static_cast<float>(hexes.size());
  e.hilt = caster.feet + kUp * (std::clamp(caster.height, 1.2f, 3.2f) * 0.66f);
  e.sight = e.body;
  e.start = start;
  e.impact = std::max(impact, start + 0.1f);
  e.ground = e.body.y;
  e.radius = 1.0f;
  for (const glm::vec3& h : hexes) e.radius = std::max(e.radius, glm::length(glm::vec2(h.x - e.body.x, h.z - e.body.z)));
  const float lead = e.impact - start;
  // the caster's hand: threads coiling, sparks (small: the gesture, there the whole of it)
  const int handThreads = std::max(3, static_cast<int>(std::lround(16.0f * lead))), handSparks = std::max(4, static_cast<int>(std::lround(26.0f * lead)));
  for (int i = 0; i < handThreads + handSparks; ++i) {
    const bool thread = i < handThreads;
    const float born = start + lead * r.next();
    const glm::vec3 from = e.hilt + r.unit() * 0.12f;
    const glm::vec3 vel = r.unit() * ((thread ? r.in(0.2f, 0.5f) : r.in(0.5f, 1.5f)) * kReach);
    const float life = thread ? r.in(0.4f, 0.7f) : r.in(0.3f, 0.6f);
    e.motes.push_back(mote(r, thread, from, vel, born, life, thread ? 0.006f : 0.010f, 0.9f, thread ? 0.04f : kSink, r.in(0.06f, 0.11f), thread ? r.in(7.0f, 10.0f) : r.in(2.0f, 4.0f),
                           caster.feet.y + 0.02f));
  }
  // ... which throws them up to the sky, toward the area: long sparks leaving the hand over the second half of the gesture
  glm::vec3 toward{e.body.x - e.hilt.x, 0.0f, e.body.z - e.hilt.z};
  toward = unit(toward, glm::vec3(0.0f));
  const int thrown = std::max(8, static_cast<int>(std::lround(34.0f * lead)));
  for (int i = 0; i < thrown; ++i) {
    const float born = start + lead * r.in(0.45f, 1.0f);
    const glm::vec3 way = unit(kUp * 1.0f + toward * 0.22f + r.unit() * 0.14f, kUp);
    e.motes.push_back(mote(r, false, e.hilt + r.unit() * 0.08f, way * r.in(9.0f, 15.0f), born, r.in(0.35f, 0.55f), r.in(0.011f, 0.015f), 1.0f, 0.0f, 0.02f, 2.0f, caster.feet.y + 0.02f));
  }
  // the rain: every drop falls on a slant from high over its hex and lands between the impact and kRainSeconds after it; where it lands,
  // a small spray of sparks, and for some a thread that turns into a soot curl
  const glm::vec3 slant = unit(glm::vec3(0.22f, -1.0f, 0.12f), -kUp);
  for (const glm::vec3& h : hexes) {
    const float floor = h.y + 0.02f;
    const bool middle = glm::length(glm::vec2(h.x - e.body.x, h.z - e.body.z)) < 0.9f;
    const int drops = middle ? 16 : 11;
    for (int i = 0; i < drops; ++i) {
      const float a = r.next() * kTau, d = std::sqrt(r.next()) * 0.85f;
      const glm::vec3 land = h + glm::vec3(std::cos(a) * d, 0.03f, std::sin(a) * d);
      const float lands = e.impact + r.next() * kRainSeconds, fall = r.in(0.38f, 0.5f), height = r.in(4.2f, 5.6f);
      // thrown hard and slowed by the drag (moteAt): what it covers in `fall` seconds is `height` down the slant
      const float slowed = (1.0f - std::exp(-kDrag * fall)) / kDrag;
      const glm::vec3 vel = slant * (height / slowed);
      // (it lives half as long again: still at full glow when it touches the ground, dying as it skids)
      e.motes.push_back(mote(r, false, land - vel * slowed, vel, lands - fall, fall * 1.5f, r.in(0.012f, 0.016f), 1.0f, 0.0f, 0.0f, 1.0f, floor));
      const int spray = 5 + static_cast<int>(r.next() * 3.0f);
      for (int k = 0; k < spray; ++k) {
        const glm::vec3 way = unit(kUp * 1.0f + r.unit() * 0.9f, kUp);
        e.motes.push_back(mote(r, false, land, way * (r.in(1.2f, 3.2f) * kReach), lands + r.next() * 0.03f, r.in(0.5f, 0.95f), r.in(0.008f, 0.011f), r.in(0.7f, 1.0f), kSink, r.in(0.06f, 0.14f),
                               r.in(1.5f, 3.0f), floor));
      }
      if (i % 4 == 0) {
        const glm::vec3 way = unit(kUp * 0.9f + r.unit() * 0.7f, kUp);
        e.motes.push_back(mote(r, true, land + kUp * 0.05f, way * (r.in(0.6f, 1.6f) * kReach), lands + r.next() * 0.05f, r.in(0.7f, 1.0f), 0.007f, 0.9f, kDrift, r.in(0.1f, 0.18f), r.in(5.0f, 8.0f),
                               floor));
      }
    }
    // after: ash falling (cold flecks: no light of their own)
    for (int i = 0; i < 4; ++i) {
      const glm::vec3 from = h + glm::vec3(r.in(-0.8f, 0.8f), r.in(1.6f, 3.0f), r.in(-0.8f, 0.8f));
      const float born = e.impact + kRainSeconds * 0.5f + r.in(0.0f, 1.0f), life = r.in(1.6f, 2.4f);
      e.motes.push_back(mote(r, false, from, r.unit() * 0.1f, born, life, 0.009f, 0.03f, -r.in(0.5f, 0.9f), r.in(0.1f, 0.2f), r.in(1.0f, 2.0f), floor));
    }
  }
  e.end = e.impact + kRainSeconds + 1.2f;
  for (const Mote& m : e.motes) e.end = std::max(e.end, m.born + m.life + (m.thread ? kSoot : 0.0f));
  effects_.push_back(std::move(e));
}

void EmberFx::lance(const Target& caster, const Target& foe, float start, float impact, bool blood) {
  Effect e;
  e.kind = Kind::Lance;
  e.blood = blood;
  e.seed = (++serial_) * 2654435761u + 0x1a9ceu;
  Rng r{e.seed};
  const float tall = std::clamp(caster.height, 1.2f, 3.2f), big = blood ? 1.5f : 1.0f;
  e.hilt = caster.feet + kUp * (tall * 0.66f);
  e.body = caster.feet + kUp * (tall * 0.5f);
  e.tip = foe.feet + kUp * (std::clamp(foe.height, 1.0f, 3.2f) * 0.55f);
  e.dir = unit(e.tip - e.hilt, glm::vec3(0.0f, 0.0f, 1.0f));
  e.sight = caster.feet;
  e.start = start;
  e.impact = std::max(impact, start + 0.15f);
  e.swingAt = std::max(start + 0.05f, e.impact - kLanceFlight);
  e.ground = std::min(caster.feet.y, foe.feet.y);
  const float lead = e.swingAt - start, flight = e.impact - e.swingAt;
  // the hand: threads coiling and sparks, there for the whole gesture
  const int handThreads = std::max(4, static_cast<int>(std::lround(24.0f * lead))), handSparks = std::max(6, static_cast<int>(std::lround(40.0f * lead)));
  for (int i = 0; i < handThreads + handSparks; ++i) {
    const bool thread = i < handThreads;
    const float born = start + lead * r.next();
    const glm::vec3 vel = r.unit() * ((thread ? r.in(0.2f, 0.5f) : r.in(0.5f, 1.5f)) * kReach);
    const float life = thread ? r.in(0.4f, 0.7f) : r.in(0.3f, 0.6f);
    e.motes.push_back(mote(r, thread, e.hilt + r.unit() * 0.12f, vel, born, life, thread ? 0.006f : 0.010f, 0.95f, thread ? 0.04f : kSink, r.in(0.06f, 0.11f),
                           thread ? r.in(7.0f, 10.0f) : r.in(2.0f, 4.0f), caster.feet.y + 0.02f));
  }
  // Brasa de Sangue: the embers leave his own body (anywhere from the knees to the shoulders) and run to the hand, all through the gesture
  if (blood) {
    const int drawn = std::max(30, static_cast<int>(std::lround(70.0f * lead)));
    for (int i = 0; i < drawn; ++i) {
      const bool thread = i % 4 == 0;
      const float a = r.next() * kTau;
      const glm::vec3 from = caster.feet + glm::vec3(std::cos(a) * r.in(0.1f, 0.28f), tall * r.in(0.22f, 0.85f), std::sin(a) * r.in(0.1f, 0.28f));
      const float life = r.in(0.3f, 0.48f), born = start + (lead - life * 0.7f) * r.next();
      const float slowed = (1.0f - std::exp(-kDrag * life)) / kDrag;  // thrown so the drag leaves it at the hand as it dies
      e.motes.push_back(mote(r, thread, from, (e.hilt - from) / slowed, born, life, thread ? 0.007f : 0.011f, 1.0f, 0.0f, 0.03f, r.in(3.0f, 6.0f), caster.feet.y + 0.02f));
    }
  }
  // the flight: soot threads and stray sparks shed all along it
  const int shed = std::max(8, static_cast<int>(std::lround(110.0f * flight * big)));
  for (int i = 0; i < shed; ++i) {
    const float k = (static_cast<float>(i) + r.next()) / static_cast<float>(shed);
    const bool thread = i % 2 == 0;
    const glm::vec3 vel = e.dir * (thread ? 0.6f : 1.4f) + r.unit() * (thread ? 0.35f : 0.9f);
    e.motes.push_back(mote(r, thread, glm::mix(e.hilt, e.tip, k) + r.unit() * 0.05f, vel, e.swingAt + flight * k, thread ? r.in(0.5f, 0.85f) : r.in(0.35f, 0.7f), thread ? 0.008f : 0.010f, 0.9f,
                           thread ? kDrift : kSink, r.in(0.06f, 0.13f), r.in(4.0f, 8.0f), e.ground + 0.02f));
  }
  // the burst on the foe: sharp sprays thrown on past it and up, the threads that turn into soot curls
  const int sprayed = static_cast<int>(100.0f * big), curls = static_cast<int>(12.0f * big);
  for (int i = 0; i < sprayed; ++i) {
    const glm::vec3 way = unit(e.dir * 0.7f + kUp * 0.55f + r.unit() * 0.9f, kUp);
    e.motes.push_back(mote(r, false, e.tip + r.unit() * 0.15f, way * (r.in(2.0f, 6.5f) * kReach * big), e.impact + r.next() * 0.06f, r.in(1.0f, 1.8f), r.in(0.010f, 0.014f), r.in(0.7f, 1.0f), kSink,
                           r.in(0.12f, 0.25f), r.in(1.2f, 2.8f), foe.feet.y + 0.02f));
  }
  for (int i = 0; i < curls; ++i) {
    const glm::vec3 way = unit(e.dir * 0.5f + kUp * 0.8f + r.unit() * 0.8f, kUp);
    e.motes.push_back(mote(r, true, e.tip + r.unit() * 0.2f, way * (r.in(1.0f, 3.0f) * kReach * big), e.impact + r.next() * 0.1f, r.in(0.8f, 1.2f), 0.008f, 1.0f, kDrift, r.in(0.12f, 0.2f),
                           r.in(5.0f, 8.0f), foe.feet.y + 0.02f));
  }
  e.end = e.impact + 1.4f;
  for (const Mote& m : e.motes) e.end = std::max(e.end, m.born + m.life + (m.thread ? kSoot : 0.0f));
  const float at = e.impact;
  effects_.push_back(std::move(e));
  hit(foe, caster.feet, at, blood ? 3.4f : 2.6f);  // the foe left smouldering
}

// Isolde's ranged attack and counter (the user, 2026-12-05: "o efeito especial do ATT a distancia de Isolde com o efeito de ember mais
// apurado", "ela sai do cajado dela, no ponto central que tem um ruby", "manter o mesmo vermelho dos outros efeitos de ember"): the
// Lança de Brasa's shape at a plain blow's size, from the ruby. Threads coil and sparks fly off the gem from `start` (while her art's own
// glow is on it); at `release` the shot leaves it, one spark with a soot trail shed behind it, and reaches the foe at `impact`. What it
// does to the body is the stage's (hit, on a blow that lands).
void EmberFx::staffShot(glm::vec3 gem, const Target& caster, const Target& foe, float start, float release, float impact) {
  constexpr float big = 0.55f;  // a plain blow: smaller than any spell of hers
  Effect e;
  e.kind = Kind::Lance;
  e.seconds = big;
  e.seed = (++serial_) * 2654435761u + 0x57affu;
  Rng r{e.seed};
  e.hilt = gem;
  e.body = caster.feet + kUp * (std::clamp(caster.height, 1.2f, 3.2f) * 0.5f);
  e.tip = foe.feet + kUp * (std::clamp(foe.height, 1.0f, 3.2f) * 0.55f);
  e.dir = unit(e.tip - e.hilt, glm::vec3(0.0f, 0.0f, 1.0f));
  e.sight = caster.feet;
  e.swingAt = release;
  e.start = std::min(start, release - 0.05f);
  e.impact = std::max(impact, release + 0.05f);
  e.ground = std::min(caster.feet.y, foe.feet.y);
  const float lead = e.swingAt - e.start, flight = e.impact - e.swingAt;
  // the ruby: threads coiling and sparks, for as long as it glows
  const int gemThreads = std::max(4, static_cast<int>(std::lround(22.0f * lead))), gemSparks = std::max(8, static_cast<int>(std::lround(40.0f * lead)));
  for (int i = 0; i < gemThreads + gemSparks; ++i) {
    const bool thread = i < gemThreads;
    const float born = e.start + lead * r.next();
    const glm::vec3 vel = r.unit() * ((thread ? r.in(0.2f, 0.45f) : r.in(0.4f, 1.1f)) * kReach);
    const float life = thread ? r.in(0.35f, 0.6f) : r.in(0.25f, 0.5f);
    e.motes.push_back(mote(r, thread, e.hilt + r.unit() * 0.06f, vel, born, life, thread ? 0.006f : 0.009f, 0.95f, thread ? 0.04f : kSink, r.in(0.05f, 0.09f),
                           thread ? r.in(7.0f, 10.0f) : r.in(2.0f, 4.0f), caster.feet.y + 0.02f));
  }
  // the flight: soot threads and stray sparks shed all along it
  const int shed = std::max(6, static_cast<int>(std::lround(110.0f * flight * big)));
  for (int i = 0; i < shed; ++i) {
    const float k = (static_cast<float>(i) + r.next()) / static_cast<float>(shed);
    const bool thread = i % 2 == 0;
    const glm::vec3 vel = e.dir * (thread ? 0.6f : 1.2f) + r.unit() * (thread ? 0.3f : 0.7f);
    e.motes.push_back(mote(r, thread, glm::mix(e.hilt, e.tip, k) + r.unit() * 0.03f, vel, e.swingAt + flight * k, thread ? r.in(0.45f, 0.75f) : r.in(0.3f, 0.6f),
                           thread ? 0.007f : 0.009f, 0.9f, thread ? kDrift : kSink, r.in(0.05f, 0.1f), r.in(4.0f, 8.0f), e.ground + 0.02f));
  }
  e.end = e.impact + 0.3f;
  for (const Mote& m : e.motes) e.end = std::max(e.end, m.born + m.life + (m.thread ? kSoot : 0.0f));
  effects_.push_back(std::move(e));
}

void EmberFx::burst(const std::vector<glm::vec3>& hexes, float at, float scale) {
  if (hexes.empty()) return;
  Effect e;
  e.kind = Kind::Burst;
  e.seed = (++serial_) * 2654435761u + 0xb0057u;
  Rng r{e.seed};
  e.cells = hexes;
  e.body = hexes.front();
  e.sight = e.body;
  e.start = e.impact = at;
  e.ground = e.body.y;
  e.seconds = scale;
  e.radius = 1.0f;
  for (const glm::vec3& h : hexes) e.radius = std::max(e.radius, glm::length(glm::vec2(h.x - e.body.x, h.z - e.body.z)));
  for (const glm::vec3& h : hexes) {
    const float ring = std::round(glm::length(glm::vec2(h.x - e.body.x, h.z - e.body.z)) / 1.7320508f);
    const bool middle = ring < 0.5f;
    const float erupt = at + ring * 0.07f, floor = h.y + 0.02f;
    glm::vec3 out{h.x - e.body.x, 0.0f, h.z - e.body.z};
    out = unit(out, glm::vec3(0.0f));
    // sparks sprayed up and out in sharp sprays, the threads that turn into soot curls
    const int sprayed = static_cast<int>((middle ? 70.0f : 22.0f) * scale), curls = static_cast<int>((middle ? 9.0f : 2.0f) * scale + 0.5f);
    for (int i = 0; i < sprayed; ++i) {
      const glm::vec3 from = h + glm::vec3(r.in(-0.5f, 0.5f), r.in(0.05f, 0.4f), r.in(-0.5f, 0.5f));
      const glm::vec3 way = unit(kUp * 1.0f + out * 0.6f + r.unit() * 0.75f, kUp);
      const float speed = r.in(1.8f, 5.0f) * kReach * (middle ? 1.3f : 1.0f) * std::sqrt(scale);
      e.motes.push_back(mote(r, false, from, way * speed, erupt + r.next() * 0.08f, r.in(0.9f, 1.6f), r.in(0.010f, 0.014f), r.in(0.7f, 1.0f), kSink, r.in(0.12f, 0.25f), r.in(1.2f, 2.8f), floor));
    }
    for (int i = 0; i < curls; ++i) {
      const glm::vec3 from = h + glm::vec3(r.in(-0.5f, 0.5f), r.in(0.1f, 0.5f), r.in(-0.5f, 0.5f));
      const glm::vec3 way = unit(kUp * 0.8f + out * 0.5f + r.unit() * 0.8f, kUp);
      e.motes.push_back(mote(r, true, from, way * (r.in(1.0f, 2.8f) * kReach * std::sqrt(scale)), erupt + r.next() * 0.1f, r.in(0.8f, 1.2f), 0.008f, 1.0f, kDrift, r.in(0.12f, 0.2f), r.in(5.0f, 8.0f),
                             floor));
    }
    // a big one leaves ash falling after (cold flecks: no light of their own)
    if (scale > 1.3f)
      for (int i = 0; i < 4; ++i) {
        const glm::vec3 from = h + glm::vec3(r.in(-0.8f, 0.8f), r.in(1.6f, 3.2f), r.in(-0.8f, 0.8f));
        e.motes.push_back(mote(r, false, from, r.unit() * 0.1f, erupt + r.in(0.4f, 1.5f), r.in(1.8f, 2.8f), 0.009f, 0.03f, -r.in(0.5f, 0.9f), r.in(0.1f, 0.2f), r.in(1.0f, 2.0f), floor));
      }
  }
  e.end = at + 1.8f;
  for (const Mote& m : e.motes) e.end = std::max(e.end, m.born + m.life + (m.thread ? kSoot : 0.0f));
  effects_.push_back(std::move(e));
}

void EmberFx::cataclysm(const Target& caster, const std::vector<glm::vec3>& hexes, float start, float impact) {
  if (hexes.empty()) return;
  // The star and its fall are a lance's (the heavy one's three sparks): its "hand" the point high over the area, its "foe" the middle hex
  Effect e;
  e.kind = Kind::Lance;
  e.blood = true;
  e.seed = (++serial_) * 2654435761u + 0xca7au;
  Rng r{e.seed};
  const float tall = std::clamp(caster.height, 1.2f, 3.2f);
  const glm::vec3 middle = hexes.front();
  e.hilt = middle + kUp * 6.5f;
  e.tip = middle + kUp * 0.3f;
  e.body = caster.feet + kUp * (tall * 0.5f);
  e.dir = unit(e.tip - e.hilt, -kUp);
  e.sight = middle;
  e.start = start;
  e.impact = std::max(impact, start + 0.3f);
  e.swingAt = std::max(start + 0.1f, e.impact - kLanceFlight);
  e.ground = middle.y;
  const float lead = e.swingAt - start;
  // thrown so the drag leaves it at the star as it dies (moteAt)
  auto risen = [&](glm::vec3 from, bool thread, float floor) {
    const float life = r.in(0.55f, 0.9f), born = start + std::max(lead - life * 0.75f, 0.05f) * r.next();
    const float slowed = (1.0f - std::exp(-kDrag * life)) / kDrag;
    e.motes.push_back(mote(r, thread, from, (e.hilt - from) / slowed, born, life, thread ? 0.008f : 0.012f, 1.0f, 0.0f, thread ? 0.06f : 0.03f, r.in(3.0f, 6.0f), floor));
  };
  // torn off the ground of every hex ...
  for (const glm::vec3& h : hexes) {
    const int torn = std::max(6, static_cast<int>(std::lround(9.0f * lead)));
    for (int i = 0; i < torn; ++i) risen(h + glm::vec3(r.in(-0.8f, 0.8f), 0.05f, r.in(-0.8f, 0.8f)), i % 3 == 0, h.y + 0.02f);
  }
  // ... and off the caster's own body
  const int drawn = std::max(20, static_cast<int>(std::lround(40.0f * lead)));
  for (int i = 0; i < drawn; ++i) {
    const float a = r.next() * kTau;
    risen(caster.feet + glm::vec3(std::cos(a) * r.in(0.1f, 0.3f), tall * r.in(0.3f, 1.0f), std::sin(a) * r.in(0.1f, 0.3f)), i % 4 == 0, caster.feet.y + 0.02f);
  }
  // the star itself: threads coiling and sparks seething round the point, thicker as it grows
  const int seething = std::max(30, static_cast<int>(std::lround(90.0f * lead)));
  for (int i = 0; i < seething; ++i) {
    const bool thread = i % 3 == 0;
    const float born = start + lead * std::sqrt(r.next());
    e.motes.push_back(mote(r, thread, e.hilt + r.unit() * 0.25f, r.unit() * (r.in(0.4f, 1.6f) * kReach), born, thread ? r.in(0.4f, 0.7f) : r.in(0.3f, 0.6f), thread ? 0.008f : 0.012f, 1.0f, 0.0f,
                           r.in(0.1f, 0.2f), r.in(6.0f, 10.0f), middle.y + 0.02f));
  }
  e.end = e.impact + 0.3f;
  for (const Mote& m : e.motes) e.end = std::max(e.end, m.born + m.life + (m.thread ? kSoot : 0.0f));
  const float at = e.impact;
  effects_.push_back(std::move(e));
  burst(hexes, at, 1.9f);
  burst(hexes, at + 0.5f, 1.1f);  // the second wave
}

void EmberFx::groundStart(int id, const std::vector<glm::vec3>& hexes, float now) {
  if (hexes.empty()) return;
  Effect e;
  e.kind = Kind::Ground;
  e.id = id;
  e.seed = (++serial_) * 2654435761u + 0x6c0au;
  e.cells = hexes;
  e.body = glm::vec3(0.0f);
  for (const glm::vec3& h : hexes) e.body += h;
  e.body /= static_cast<float>(hexes.size());
  e.sight = hexes.front();
  e.start = e.impact = now;
  e.end = 1.0e9f;
  effects_.push_back(std::move(e));
}

void EmberFx::groundEnd(int id, float now) {
  for (Effect& e : effects_)
    if (e.kind == Kind::Ground && e.id == id && !e.stopped) e.stopped = true, e.stopAt = now, e.end = now + 4.0f;  // its last sparks and curls die out
}

bool EmberFx::active(float now) const {
  return std::any_of(effects_.begin(), effects_.end(), [&](const Effect& e) { return e.kind != Kind::Ground && now < e.end; });
}

float EmberFx::latestEnd() const {
  float end = 0.0f;
  for (const Effect& e : effects_)
    if (e.kind != Kind::Ground) end = std::max(end, e.end);
  return end;
}

void EmberFx::build(float now, const Camera& camera, VfxFrame& frame, std::vector<VfxLight>& lights) {
  std::erase_if(effects_, [&](const Effect& e) { return now >= e.end; });
  if (effects_.empty()) return;
  const glm::vec3 eye = camera.position;
  // A pixel's size in the world at `p` (a 1080-line picture): nothing is drawn thinner than about one, it would shimmer.
  const float focal = std::max(std::abs(camera.projection[1][1]), 0.1f);
  auto pixelAt = [&](glm::vec3 p) { return 2.0f * glm::length(p - eye) / (focal * 1080.0f); };
  const uint32_t ball = frame.addVertices(sparkGeometry()), ballCount = static_cast<uint32_t>(sparkGeometry().size());
  std::vector<VfxInstance> sparks;
  std::vector<glm::vec3> pts(kTrail);

  for (const Effect& e : effects_) {
    if (now < e.start) continue;
    const float time = now - e.start, seedAt = static_cast<float>(e.seed & 1023u) * 0.37f;
    sparks.clear();

    // The threads first (the soot and the hot heads), then the arc, then the sparks over them
    auto emit = [&](const Mote& m, size_t i) {
      const float age = now - m.born;
      if (age < 0.0f) return;
      if (m.thread) {
        const float total = m.life + kSoot;
        if (age >= total) return;
        float length = 0.0f;
        for (int k = 0; k < kTrail; ++k) {
          pts[static_cast<size_t>(k)] = pulled(moteAt(m, age - kTrailSeconds * static_cast<float>(k) / (kTrail - 1)), eye, kPull);
          if (k > 0) length += glm::length(pts[static_cast<size_t>(k)] - pts[static_cast<size_t>(k - 1)]);
        }
        if (length < 0.02f) return;
        const float thin = pixelAt(pts[0]) * 0.6f;
        const float radius = std::max(m.size, thin), kept = m.size / radius;  // widened to be seen = dimmed by as much
        const std::vector<VfxVertex> g = threadGeometry(pts, radius, radius * 0.4f);
        const uint32_t first = frame.addVertices(g);
        const float hot = 0.45f * (1.0f - ease(0.0f, m.life, age));  // how much of its length still glows
        draw(frame, first, static_cast<uint32_t>(g.size()), time, kThreadMode, kThreadGlow, ease(0.0f, 0.06f, age) * kept,
             {hot, 2.0f + length * 3.0f, seedAt + static_cast<float>(i) * 1.3f, m.heat}, ease(m.life * 0.55f, total, age), e.sight);
      } else {
        if (age >= m.life) return;
        const float t = age / m.life;
        const glm::vec3 p = moteAt(m, age), before = moteAt(m, age - 0.035f);
        const glm::vec3 v = (p - before) / 0.035f;
        const float speed = glm::length(v);
        const float thin = pixelAt(p) * 0.8f;
        const float width = std::max(m.size, thin), kept = m.size / width;
        const float half = std::clamp(speed * 0.03f, width, width * 10.0f);  // a dash along its motion; a dot once it floats
        VfxInstance inst;
        inst.matrix = glm::translate(glm::mat4(1.0f), pulled(p, eye, kPull)) * alongAxis(speed > 1e-4f ? v / speed : kUp, 0.0f) *
                      glm::scale(glm::mat4(1.0f), glm::vec3(width, half, width));
        // nothing pops: in over a blink, out over its last third, cooling as it goes
        inst.c = {m.heat * (1.0f - 0.8f * t * t), ease(0.0f, 0.04f, age) * (1.0f - ease(0.65f, 1.0f, t)) * kept, static_cast<float>(i) * 0.61f + seedAt, 0.0f};
        sparks.push_back(inst);
      }
    };
    for (size_t i = 0; i < e.motes.size(); ++i) emit(e.motes[i], i);
    // A coal lying on the ground: a small lump glowing at `heat`.
    auto coal = [&](glm::vec3 at, float size, float heat, float alpha, float n) {
      if (alpha <= 0.01f) return;
      const float width = std::max(size, pixelAt(at) * 0.8f);
      VfxInstance inst;
      inst.matrix = glm::translate(glm::mat4(1.0f), pulled(at, eye, 0.7f)) * glm::scale(glm::mat4(1.0f), glm::vec3(width, width * 0.6f, width));
      inst.c = {heat, alpha * size / width, n, 0.0f};
      sparks.push_back(inst);
    };
    // The coals of one hex, each pulsing at its own pace.
    auto coals = [&](glm::vec3 cell, uint32_t c, int count, float alpha) {
      for (int j = 0; j < count; ++j) {
        const uint32_t n = c * 16u + static_cast<uint32_t>(j);
        const float a = hash01(e.seed, n * 5u + 1u) * kTau, d = std::sqrt(hash01(e.seed, n * 5u + 2u)) * 0.78f;
        const float pulse = 0.5f + 0.5f * std::sin(now * (1.4f + 1.8f * hash01(e.seed, n * 5u + 3u)) + hash01(e.seed, n * 5u + 4u) * kTau);
        coal(cell + glm::vec3(std::cos(a) * d, 0.035f, std::sin(a) * d), 0.035f + 0.03f * hash01(e.seed, n * 5u + 5u), 0.3f + 0.5f * pulse, alpha, static_cast<float>(n));
      }
    };

    if (e.kind == Kind::Primordial) {
      const float since = now - e.impact, gather = ease(e.start, e.impact, now);
      for (size_t c = 0; c < e.cells.size(); ++c) {
        const float erupt = std::round(glm::length(glm::vec2(e.cells[c].x - e.body.x, e.cells[c].z - e.body.z)) / 1.7320508f) * 0.055f;
        // the ground heating before the burst (a few dim coals), then every hex left with its coals
        const float lit = since < erupt ? 0.5f * ease(e.start, e.impact, now) : 1.0f - ease(e.end - e.impact - 0.9f, e.end - e.impact, since);
        coals(e.cells[c], static_cast<uint32_t>(c), since < erupt ? 3 : 7, lit);
      }
      const float flicker = 0.88f + 0.12f * std::sin(now * 21.0f) * std::sin(now * 8.7f + 1.3f);
      if (since < 0.15f) lights.push_back({e.hilt, kRed, (4.0f + 14.0f * gather) * (1.0f - ease(0.0f, 0.15f, since)), 3.5f});
      const float flare = since < 0.0f ? 8.0f * gather : 85.0f * ease(0.0f, 0.08f, since) * (1.0f - ease(0.18f, 1.8f, since)) + 5.0f * (1.0f - ease(1.2f, e.end - e.impact, since));
      if (flare > 0.05f) lights.push_back({e.body + kUp * 1.5f, kRed, flare * flicker, e.radius + 5.5f});
    } else if (e.kind == Kind::Burst) {
      // every hex left with its coals from the moment it bursts, dying out with the effect; one flash over the area
      const float since = now - e.impact, out = 1.0f - ease(e.end - e.impact - 0.9f, e.end - e.impact, since);
      for (size_t c = 0; c < e.cells.size(); ++c) {
        const float erupt = std::round(glm::length(glm::vec2(e.cells[c].x - e.body.x, e.cells[c].z - e.body.z)) / 1.7320508f) * 0.07f;
        if (since >= erupt) coals(e.cells[c], static_cast<uint32_t>(c), 5, out);
      }
      const float flicker = 0.88f + 0.12f * std::sin(now * 21.0f) * std::sin(now * 8.7f + 1.3f);
      const float flare = 42.0f * e.seconds * ease(0.0f, 0.08f, since) * (1.0f - ease(0.15f, 1.5f, since)) + 3.0f * out;
      if (flare > 0.05f) lights.push_back({e.body + kUp * 1.3f, kRed, flare * flicker, e.radius + 4.5f});
    } else if (e.kind == Kind::Rain) {
      // the coals the drops leave: more and more of them as the rain goes on, dying out with the effect (the zone's ground takes over)
      const float since = now - e.impact, gather = ease(e.start, e.impact, now);
      const float wet = ease(0.0f, kRainSeconds, since), out = 1.0f - ease(e.end - e.impact - 0.9f, e.end - e.impact, since);
      if (since > 0.0f)
        for (size_t c = 0; c < e.cells.size(); ++c) coals(e.cells[c], static_cast<uint32_t>(c), 1 + static_cast<int>(std::lround(6.0f * wet)), out);
      const float flicker = 0.86f + 0.14f * std::sin(now * 23.0f) * std::sin(now * 8.3f + 1.1f);
      // the hand's light (the gesture), then the area's: rising with the first drops, held while it rains, gone with the last sparks
      if (since < 0.15f) lights.push_back({e.hilt, kRed, (3.0f + 10.0f * gather) * (1.0f - ease(0.0f, 0.15f, since)), 3.2f});
      const float glow = since < 0.0f ? 0.0f : 34.0f * ease(0.0f, 0.2f, since) * (1.0f - ease(kRainSeconds, kRainSeconds + 0.9f, since)) + 4.0f * out;
      if (glow > 0.05f) lights.push_back({e.body + kUp * 1.4f, kRed, glow * flicker, e.radius + 4.5f});
    } else if (e.kind == Kind::Ground) {
      const float vis = ease(e.start, e.start + 0.6f, now) * (e.stopped ? 1.0f - ease(e.stopAt, e.stopAt + 0.9f, now) : 1.0f);
      for (size_t c = 0; c < e.cells.size(); ++c) {
        const uint32_t cu = static_cast<uint32_t>(c);
        const glm::vec3 cell = e.cells[c];
        coals(cell, cu, 7, vis);
        // a spark rising now and then (two a hex, each on its own clock), a thin soot curl
        for (uint32_t slot = 0; slot < 3; ++slot) {
          const bool thread = slot == 2;
          const uint32_t s = cu * 8u + slot + 4000u;
          const float period = thread ? 3.4f + 1.8f * hash01(e.seed, s) : 1.5f + 1.2f * hash01(e.seed, s), offset = hash01(e.seed, s + 77u) * period;
          const float k = std::floor((now - e.start + offset) / period);
          for (float back = 0.0f; back < 2.0f; back += 1.0f) {  // this one and the one before it (a curl outlives its turn)
            const float born = e.start - offset + (k - back) * period;
            if (born < e.start || (e.stopped && born > e.stopAt)) continue;
            const uint32_t q = s * 131u + static_cast<uint32_t>(static_cast<int>(k - back) & 0xFFFF) * 7u;
            Mote m;
            m.thread = thread, m.born = born, m.floor = cell.y + 0.02f;
            m.from = cell + glm::vec3((hash01(e.seed, q + 1u) - 0.5f) * 1.3f, 0.05f, (hash01(e.seed, q + 2u) - 0.5f) * 1.3f);
            m.vel = glm::vec3((hash01(e.seed, q + 3u) - 0.5f) * 0.3f, thread ? 0.1f : 0.5f + 0.5f * hash01(e.seed, q + 4u), (hash01(e.seed, q + 5u) - 0.5f) * 0.3f);
            m.life = thread ? 1.6f + 0.8f * hash01(e.seed, q + 6u) : 0.7f + 0.5f * hash01(e.seed, q + 6u);
            m.size = (thread ? 0.007f : 0.010f) * kBoard, m.heat = thread ? 0.3f : 0.9f;
            m.rise = thread ? 0.25f + 0.15f * hash01(e.seed, q + 7u) : 0.3f;
            m.swirl = thread ? 0.08f : 0.07f, m.turn = thread ? 2.6f : 2.5f, m.phase = hash01(e.seed, q + 8u) * kTau;
            emit(m, static_cast<size_t>(q & 0xFFFu));
          }
        }
      }
      const float flicker = 0.82f + 0.18f * std::sin(now * 5.3f) * std::sin(now * 2.1f + 0.7f);
      const float count = static_cast<float>(std::min<size_t>(e.cells.size(), 37));
      if (vis > 0.01f) lights.push_back({e.body + kUp * 1.2f, kRed, (6.0f + 1.2f * count) * vis * flicker, 3.0f + 0.9f * std::sqrt(static_cast<float>(e.cells.size()))});
    }

    if (e.kind == Kind::Sword) {
      const float mid = e.swingAt + kSwing * 0.5f, swept = ease(e.swingAt, e.swingAt + kSwing, now);
      // the light: 0 -> 30 % over the charge, 100 % in the middle of the swing, gone 0.4 s after the burst
      const float level = now < e.swingAt ? 0.3f * ease(e.start, e.swingAt, now)
                          : now < mid     ? glm::mix(0.3f, 1.0f, ease(e.swingAt, mid, now))
                                          : 1.0f - ease(e.impact + 0.05f, e.impact + 0.45f, now);
      const glm::vec3 blade = now < e.swingAt ? (e.hilt + e.tip) * 0.5f : arcPoint(e.centre, e.dir, e.lift, e.radius, glm::mix(kArcFrom, kArcTo, swept), 0.7f);
      const float flicker = 0.88f + 0.12f * std::sin(now * 27.0f) * std::sin(now * 9.1f + 1.3f);
      if (level > 0.004f) {
        lights.push_back({blade, kRed, 18.0f * level * flicker, 4.5f});
        lights.push_back({{blade.x, e.ground + 0.22f, blade.z}, kRed, 9.0f * level * flicker, 2.4f});  // the pool of red on the floor under the blade
      }
      const float age = now - e.swingAt;
      if (age >= 0.0f && age < kArcLife) {
        const std::vector<VfxVertex> g = arcGeometry(e.centre, e.dir, e.lift, e.radius, eye);
        const uint32_t first = frame.addVertices(g);
        draw(frame, first, static_cast<uint32_t>(g.size()), time, kArcMode, kArcGlow, 1.0f, {age / kArcLife, 9.0f, seedAt, swept}, 0.0f, e.sight);
      }
    } else if (e.kind == Kind::Hit) {
      const float since = now - e.start;
      const float flash = 8.0f * (1.0f - ease(0.0f, 0.35f, since));
      const float glow = ease(0.0f, 0.3f, since) * (1.0f - ease(e.seconds, e.seconds + 0.8f, since));
      lights.push_back({e.body, kRed, flash + 2.2f * glow * (0.75f + 0.25f * std::sin(kTau * since)), 2.4f});  // the body's weak glow, pulsing once a second
    } else if (e.kind == Kind::Lance) {
      // (its size: the Lança 1, the Brasa de Sangue 1.5; a staffShot gives its own, a plain blow's)
      const float since = now - e.impact, gather = ease(e.start, e.swingAt, now), big = e.seconds > 0.0f ? e.seconds : e.blood ? 1.5f : 1.0f;
      const float flicker = 0.88f + 0.12f * std::sin(now * 25.0f) * std::sin(now * 8.9f + 1.3f);
      if (now < e.swingAt) {
        // the hand's light rising over the gesture; the Necromante's own body glowing as it is drained, a pulse twice a second
        lights.push_back({e.hilt, kRed, (4.0f + 16.0f * gather) * big * flicker, 3.5f * big});
        if (e.blood) lights.push_back({e.body, kRed, 7.0f * ease(e.start, e.start + 0.25f, now) * (0.65f + 0.35f * std::sin(kTau * 2.0f * (now - e.start))), 2.8f});
      } else if (now < e.impact) {
        // the lance itself: one long thick spark flying straight (the blood one with two thinner beside it, a little behind)
        const glm::vec3 head = glm::mix(e.hilt, e.tip, (now - e.swingAt) / std::max(e.impact - e.swingAt, 1e-3f));
        auto spark = [&](glm::vec3 at, float thick, float half, float n) {
          const float width = std::max(thick, pixelAt(at) * 0.8f);
          VfxInstance inst;
          inst.matrix = glm::translate(glm::mat4(1.0f), pulled(at, eye, kPull)) * alongAxis(e.dir, 0.0f) * glm::scale(glm::mat4(1.0f), glm::vec3(width, half, width));
          inst.c = {1.0f, 1.0f, seedAt + n, 0.0f};
          sparks.push_back(inst);
        };
        spark(head, 0.075f * big, 0.75f * big, 0.0f);
        if (e.blood) {
          const glm::vec3 side = unit(glm::cross(e.dir, kUp), glm::vec3(1.0f, 0.0f, 0.0f));
          spark(head + side * 0.2f - e.dir * 0.35f, 0.045f, 0.5f, 1.7f);
          spark(head - side * 0.2f - e.dir * 0.5f, 0.045f, 0.5f, 3.1f);
        }
        lights.push_back({head, kRed, 16.0f * big, 4.0f * big});
      } else {
        const float flash = 70.0f * big * ease(0.0f, 0.06f, since) * (1.0f - ease(0.12f, 1.2f, since));
        if (flash > 0.05f) lights.push_back({e.tip, kRed, flash * flicker, 5.0f * big});
      }
    } else if (e.kind == Kind::Streak && now < e.impact) {
      // the streak itself: one long spark flying straight
      const glm::vec3 head = glm::mix(e.hilt, e.tip, (now - e.start) / std::max(e.impact - e.start, 1e-3f));
      const float width = std::max(0.045f, pixelAt(head) * 0.8f);
      VfxInstance inst;
      inst.matrix = glm::translate(glm::mat4(1.0f), pulled(head, eye, kPull)) * alongAxis(e.dir, 0.0f) * glm::scale(glm::mat4(1.0f), glm::vec3(width, 0.42f, width));
      inst.c = {1.0f, 1.0f, seedAt, 0.0f};
      sparks.push_back(inst);
      lights.push_back({head, kRed, 9.0f, 3.5f});
    }

    if (!sparks.empty()) {
      const uint32_t first = static_cast<uint32_t>(frame.instances.size());
      frame.instances.insert(frame.instances.end(), sparks.begin(), sparks.end());
      draw(frame, ball, ballCount, time, kSparkMode, kSparkGlow, 1.0f, {0.0f, 0.0f, seedAt, 0.0f}, 0.0f, e.sight, first, static_cast<uint32_t>(sparks.size()));
    }
  }
}

}  // namespace ember
