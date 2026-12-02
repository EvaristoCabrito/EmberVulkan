#include "render/vfx/Blaze.h"

#include <algorithm>
#include <cmath>
#include <numbers>

#include "render/vfx/ThreeMath.h"

namespace ember {

namespace {

constexpr float kPi = std::numbers::pi_v<float>;

const std::vector<VfxVertex>& quadGeometry() {
  static const std::vector<VfxVertex> g = [] {
    const VfxVertex a{{-0.5f, -0.5f, 0}, 0, {0, 0, 1}, 0}, b{{0.5f, -0.5f, 0}, 1, {0, 0, 1}, 0}, c{{0.5f, 0.5f, 0}, 1, {0, 0, 1}, 1},
        d{{-0.5f, 0.5f, 0}, 0, {0, 0, 1}, 1};
    return std::vector<VfxVertex>{a, b, c, a, c, d};
  }();
  return g;
}

float ease(float a, float b, float x) {
  const float t = std::clamp((x - a) / std::max(b - a, 1e-5f), 0.0f, 1.0f);
  return t * t * (3.0f - 2.0f * t);
}

const glm::vec3 kFireLight = three::hex(0xff8a38);
constexpr float kTrailDrag = 2.0f, kTrailGravity = 3.0f, kBurstDrag = 5.0f, kBurstGravity = 4.0f;

// A real fire volume (FireVolume): body 1 a ball of fire with its tongue along `tail`, body 0 a flame standing on its foot `at`.
void drawVolume(VfxFrame& frame, float now, glm::vec3 at, glm::vec3 tail, float radius, float tall, float strength, float body, float pull,
                float seed) {
  VfxDraw d;
  glm::mat4 model(1.0f);
  model[0] = glm::vec4(tail, 0.0f);
  d.gpu.model = model;
  d.gpu.params0 = {now + seed, strength, tall, radius};
  d.gpu.params1 = {at, seed};
  d.gpu.color = {1.0f, pull, body, 0.0f};
  d.gpu.firstVertex = frame.addVertices(quadGeometry());
  d.gpu.vertexCount = 6;
  d.gpu.firstInstance = 0xFFFFFFFFu;
  d.gpu.material = static_cast<uint32_t>(VfxMaterial::FireVolume);
  d.gpu.sightAt = at;
  d.blend = VfxBlend::Alpha;
  d.depthTest = true;
  frame.draws.push_back(d);
}

// A camera-facing glow (ImpactFlash): the white-hot core, the impact's flash.
void drawGlow(VfxFrame& frame, const Camera& camera, glm::vec3 at, float size, float opacity, float intensity) {
  const glm::vec3 up = glm::cross(camera.right, camera.forward);
  std::vector<VfxVertex> quad = quadGeometry();
  for (VfxVertex& v : quad) v.position = at + camera.right * (v.position.x * size) + up * (v.position.y * size);
  VfxDraw d;
  d.gpu.model = glm::mat4(1.0f);
  d.gpu.params0 = {opacity, intensity, 0.0f, 0.0f};
  d.gpu.color = glm::vec4(three::hex(0xfff2c1), 1.0f);
  d.gpu.firstVertex = frame.addVertices(quad);
  d.gpu.vertexCount = static_cast<uint32_t>(quad.size());
  d.gpu.firstInstance = 0xFFFFFFFFu;
  d.gpu.material = static_cast<uint32_t>(VfxMaterial::ImpactFlash);
  d.gpu.sightAt = at;
  d.blend = VfxBlend::Additive;
  d.depthTest = true;
  frame.draws.push_back(d);
}

// The sparks alive now (the ImpactParticle material's soft hot dot), in one instanced draw.
void drawSparks(VfxFrame& frame, float now, const std::vector<FireSpark>& list, float drag, float gravity, glm::vec3 sight) {
  std::vector<VfxInstance> live;
  for (const FireSpark& p : list) {
    const float age = now - p.born;
    if (age < 0.0f || age >= p.life) continue;
    const float tt = age / p.life;
    const glm::vec3 pos = p.at + p.velocity * ((1.0f - std::exp(-drag * age)) / drag) - glm::vec3(0.0f, 0.5f * gravity * age * age, 0.0f);
    VfxInstance inst;
    inst.a = {pos, p.size * (0.7f + (1.0f - tt) * 0.5f)};
    inst.b = {0.0f, 0.0f, std::pow(std::sin(kPi * std::max(tt, 0.08f)), 0.6f), 5.5f * (1.0f - tt)};
    inst.c = {1.0f, 0.95f - tt * 0.6f, 0.7f - tt * 0.6f, 1.0f};
    live.push_back(inst);
  }
  if (live.empty()) return;
  const uint32_t firstInstance = static_cast<uint32_t>(frame.instances.size());
  frame.instances.insert(frame.instances.end(), live.begin(), live.end());
  VfxDraw d;
  d.gpu.model = glm::mat4(1.0f);
  d.gpu.firstVertex = frame.addVertices(quadGeometry());
  d.gpu.vertexCount = 6;
  d.gpu.firstInstance = firstInstance;
  d.gpu.material = static_cast<uint32_t>(VfxMaterial::ImpactParticle);
  d.gpu.sightAt = sight;
  d.instances = static_cast<uint32_t>(live.size());
  d.blend = VfxBlend::Alpha;
  d.depthTest = true;
  frame.draws.push_back(d);
}

}  // namespace

// --- FireStrike: the impact on one struck body ---

FireStrike::FireStrike(glm::vec3 body, float at, float radius, float height, uint32_t seed)
    : body_(body), at_(at), radius_(radius), height_(std::max(height, 0.6f)), seed_(static_cast<float>(seed % 997u) * 0.1f) {
  three::Lcg rand;
  rand.state = seed * 2246822519u + 7u;
  // the sparks spat out of the body: a little way only (speed / drag ~ half a hex at most)
  for (int i = 0; i < 22; ++i) {
    const float a = rand.next() * kPi * 2.0f, h = std::acos(2.0f * rand.next() - 1.0f);
    glm::vec3 d{std::sin(h) * std::cos(a), std::cos(h), std::sin(h) * std::sin(a)};
    d.y = std::abs(d.y) * 0.7f + 0.2f;  // up and out, never into the ground
    FireSpark p{};
    p.born = at_ + rand.next() * 0.03f;
    p.life = 0.3f + rand.next() * 0.22f;
    p.size = radius_ * (0.3f + rand.next() * 0.3f);
    p.at = body_;
    p.velocity = glm::normalize(d) * (1.2f + rand.next() * 1.4f);
    sparks_.push_back(p);
  }
  // the flames clinging to the body: small tongues round the struck point, sized to the unit
  const float spread = std::min(0.07f * height_, 0.14f);
  for (int i = 0; i < 3; ++i) {
    const float a = (i / 3.0f + rand.next() * 0.2f) * kPi * 2.0f, r = spread * (0.4f + rand.next() * 0.6f);
    Tongue t{};
    t.offset = {std::cos(a) * r, -0.08f * height_ * (0.6f + rand.next() * 0.8f), std::sin(a) * r};
    t.delay = 0.02f + i * 0.05f;
    t.radius = std::min(0.055f * height_, 0.1f) * (0.8f + rand.next() * 0.4f);
    t.tall = std::min(0.22f * height_, 0.42f) * (0.8f + rand.next() * 0.4f);
    tongues_.push_back(t);
  }
}

void FireStrike::build(float now, const Camera& camera, VfxFrame& frame, std::vector<VfxLight>& lights) const {
  const float ti = now - at_;
  if (ti < 0.0f || ti > kLength) return;
  const float k = radius_ / 0.36f;
  drawSparks(frame, now, sparks_, kBurstDrag, kBurstGravity, body_);
  // the flash
  if (ti < 0.12f) {
    const float f = ti / 0.12f;
    drawGlow(frame, camera, body_, (0.3f + 0.45f * f) * std::min(height_ / 1.6f, 1.4f), std::pow(1.0f - f, 2.0f), 9.0f);
  }
  // the fire thrown open: a puff swelling and burning out
  if (ti < 0.22f) {
    const float a = ti / 0.22f;
    drawVolume(frame, now, body_, glm::vec3(0.0f, 0.1f * k * a, 0.0f), radius_ * (1.0f + 1.6f * a), 0.0f, 3.4f * (1.0f - a), 1.0f, 0.2f, seed_);
  }
  // the flames clinging to the body, rising and burning out
  for (const Tongue& t : tongues_) {
    const float age = ti - t.delay, life = kLength - t.delay - 0.04f;
    if (age < 0.0f || age >= life) continue;
    const float grow = ease(0.0f, 0.12f, age) * (1.0f - ease(life * 0.45f, life, age));
    if (grow < 0.02f) continue;
    drawVolume(frame, now, body_ + t.offset, glm::vec3(0.0f), t.radius * (0.5f + 0.5f * grow), t.tall * grow, 2.6f * grow, 0.0f, 0.2f,
               seed_ + t.tall * 13.0f);
  }
  // its light: a flare, then the clinging flames' flicker
  const float flare = 30.0f * ease(0.0f, 0.04f, ti) * (1.0f - ease(0.08f, 0.35f, ti));
  const float burning = 9.0f * (1.0f - ease(kLength * 0.5f, kLength, ti)) * (0.8f + 0.2f * std::sin(now * 23.0f));
  lights.push_back({body_, kFireLight, (flare + burning) * std::max(k, 0.35f), 2.0f});
}

// --- BlazeBolt ---

BlazeBolt::BlazeBolt(glm::vec3 from, glm::vec3 to, float gather, float release, float arrive, float radius, float height, uint32_t seed)
    : from_(from),
      to_(to),
      gather_(std::min(gather, release)),
      release_(release),
      arrive_(std::max(arrive, release + 0.05f)),
      radius_(radius),
      seed_(static_cast<float>(seed % 997u) * 0.1f),
      strike_(to, std::max(arrive, release + 0.05f), radius, height, seed) {
  const glm::vec3 way = to_ - from_;
  const float len = glm::length(way);
  const glm::vec3 dir = len > 1e-4f ? way / len : glm::vec3(1.0f, 0.0f, 0.0f);
  const glm::vec3 side = glm::cross(dir, glm::vec3(0.0f, 1.0f, 0.0f));
  side_ = glm::length(side) > 1e-4f ? glm::normalize(side) : glm::vec3(1.0f, 0.0f, 0.0f);
  lift_ = glm::normalize(glm::cross(side_, dir));

  three::Lcg rand;
  rand.state = seed * 2654435761u + 1u;
  // the sparks it sheds along the way: one every ~10 cm of the flight, each falling from where the ball was
  const int shed = std::clamp(static_cast<int>(len * 10.0f), 8, 32);
  for (int i = 0; i < shed; ++i) {
    const float s = (i + 0.5f) / shed;
    FireSpark p{};
    p.born = release_ + s * (arrive_ - release_);
    p.life = 0.28f + rand.next() * 0.2f;
    p.size = radius_ * (0.35f + rand.next() * 0.25f);
    p.at = pathAt(s);
    p.velocity = -dir * (0.3f + rand.next() * 0.5f) + side_ * ((rand.next() - 0.5f) * 0.8f) + lift_ * ((rand.next() - 0.3f) * 0.8f);
    trail_.push_back(p);
  }
}

glm::vec3 BlazeBolt::pathAt(float s) const {
  const float len = glm::length(to_ - from_);
  const float turns = std::max(1.0f, len / 1.4f);
  const float a = s * turns * kPi * 2.0f + seed_;
  const float amp = radius_ * 0.7f * std::sin(kPi * s);  // none at the hand, none on the body
  return glm::mix(from_, to_, s) + (side_ * std::cos(a) + lift_ * std::sin(a)) * amp;
}

void BlazeBolt::build(float now, const Camera& camera, VfxFrame& frame, std::vector<VfxLight>& lights) const {
  if (now < gather_ || done(now)) return;
  const float k = radius_ / 0.36f;
  drawSparks(frame, now, trail_, kTrailDrag, kTrailGravity, to_);
  if (now < release_) {
    // kindling: a small ball of fire growing to its size, its white-hot core beating inside it
    const float f = ease(gather_, release_, now);
    const float r = radius_ * (0.25f + 0.75f * f) * (1.0f + 0.1f * std::sin(now * 27.0f + seed_));
    drawVolume(frame, now, from_, glm::vec3(0.0f, 0.15f * k * f, 0.0f), r, 0.0f, 2.4f + 0.8f * f, 1.0f, 0.0f, seed_);
    drawGlow(frame, camera, from_, radius_ * 3.0f * (0.4f + 0.6f * f), 0.55f + 0.25f * std::sin(now * 31.0f), 4.0f);
    lights.push_back({from_, kFireLight, (6.0f + 18.0f * f) * k, 2.2f + 2.0f * k});
    return;
  }
  if (now < arrive_) {
    // the flight: straight to the foe, spinning round its line, a short tongue of flame behind it (not the Fireball's long tail)
    const float s = (now - release_) / (arrive_ - release_);
    const glm::vec3 at = pathAt(s), before = pathAt(std::max(0.0f, s - 0.06f));
    const glm::vec3 back = before - at;
    const float moved = glm::length(back);
    const glm::vec3 tail = moved > 1e-5f ? back / moved * std::min(radius_ * 2.2f, moved * 3.0f + radius_) : glm::vec3(0.0f);
    drawVolume(frame, now, at, tail, radius_, 0.0f, 3.2f, 1.0f, 0.0f, seed_);
    drawGlow(frame, camera, at, radius_ * 2.6f, 0.75f + 0.2f * std::sin(now * 37.0f + seed_), 5.0f);
    lights.push_back({at, kFireLight, 39.0f * k * (0.9f + std::sin(now * 19.0f) * 0.1f), 2.5f + 2.5f * k});
    return;
  }
  strike_.build(now, camera, frame, lights);  // the impact, on the struck body only
}

// --- BurningBeak ---

float BurningBeak::firstReach(glm::vec3 beak, const std::vector<glm::vec3>& struck) {
  float best = -1.0f;
  for (const glm::vec3& b : struck) {
    const float d = glm::length(b - beak);
    if (best < 0.0f || d < best) best = d;
  }
  return best < 0.0f ? 0.15f : std::max(best / kSpeed, 0.08f);
}

BurningBeak::BurningBeak(glm::vec3 beak, std::vector<glm::vec3> cells, const std::vector<glm::vec3>& struck, const std::vector<float>& heights,
                         float gather, float release, uint32_t seed)
    : beak_(beak), gather_(std::min(gather, release)), release_(release), seed_(static_cast<float>(seed % 997u) * 0.1f) {
  three::Lcg rand;
  rand.state = seed * 2654435761u + 3u;
  // where the fire goes: over every hex of the cone (a little above its ground) and into every struck body
  std::vector<glm::vec3> aims;
  for (const glm::vec3& c : cells) aims.push_back(c + glm::vec3(0.0f, 0.3f, 0.0f));
  for (const glm::vec3& b : struck) aims.push_back(b);
  if (aims.empty()) aims.push_back(beak_ + glm::vec3(1.0f, -0.5f, 0.0f));
  // the gout: a puff leaves the beak every 1/40 s while it breathes, each to the next aim in a scattered order
  const int count = static_cast<int>(kBreath * 40.0f);
  for (int j = 0; j < count; ++j) {
    Puff p{};
    p.leave = release_ + kBreath * j / count;
    p.to = aims[(static_cast<size_t>(j) * 7u + static_cast<size_t>(rand.next() * 3.0f)) % aims.size()] +
           glm::vec3((rand.next() - 0.5f) * 0.3f, (rand.next() - 0.5f) * 0.16f, (rand.next() - 0.5f) * 0.3f);
    p.arrive = p.leave + std::max(glm::length(p.to - beak_) / kSpeed, 0.08f);
    p.seed = seed_ + j * 3.7f;
    puffs_.push_back(p);
    // two sparks shed along its way
    for (int s = 0; s < 2; ++s) {
      const float f = 0.2f + rand.next() * 0.7f;
      FireSpark k{};
      k.born = p.leave + f * (p.arrive - p.leave);
      k.life = 0.3f + rand.next() * 0.2f;
      k.size = 0.04f + rand.next() * 0.03f;
      k.at = glm::mix(beak_, p.to, f);
      k.velocity = glm::vec3((rand.next() - 0.5f) * 1.2f, 0.2f + rand.next() * 0.8f, (rand.next() - 0.5f) * 1.2f);
      sparks_.push_back(k);
    }
  }
  // every struck body: the Blaze's impact as the fire first reaches it
  for (size_t i = 0; i < struck.size(); ++i)
    strikes_.emplace_back(struck[i], release_ + std::max(glm::length(struck[i] - beak_) / kSpeed, 0.08f), 0.12f, i < heights.size() ? heights[i] : 1.2f,
                          seed + static_cast<uint32_t>(i) * 7919u + 11u);
}

float BurningBeak::end() const {
  float end = release_ + kBreath + 0.5f;
  for (const Puff& p : puffs_) end = std::max(end, p.arrive + 0.25f);
  for (const FireSpark& s : sparks_) end = std::max(end, s.born + s.life);
  for (const FireStrike& s : strikes_) end = std::max(end, s.end());
  return end;
}

void BurningBeak::build(float now, const Camera& camera, VfxFrame& frame, std::vector<VfxLight>& lights) const {
  if (now < gather_ || done(now)) return;
  drawSparks(frame, now, sparks_, kTrailDrag, kTrailGravity, beak_);
  // the fire at the beak: kindling until it lets go, then burning there while it breathes, fading as the gout ends
  const float kindle = ease(gather_, release_, now), fade = 1.0f - ease(release_ + kBreath * 0.8f, release_ + kBreath + 0.1f, now);
  if (kindle * fade > 0.02f) {
    const float r = 0.1f * (0.3f + 0.7f * kindle) * (1.0f + 0.1f * std::sin(now * 27.0f + seed_)) * (0.4f + 0.6f * fade);
    drawVolume(frame, now, beak_, glm::vec3(0.0f, 0.06f, 0.0f), r, 0.0f, (2.4f + 0.8f * kindle) * fade, 1.0f, 0.0f, seed_);
    drawGlow(frame, camera, beak_, 0.32f * (0.4f + 0.6f * kindle), (0.55f + 0.25f * std::sin(now * 31.0f)) * fade, 4.5f);
    lights.push_back({beak_, kFireLight, 14.0f * kindle * fade, 2.4f});
  }
  // the gout: each puff swells as it streams out, its tongue toward the beak, and burns out where it lands
  glm::vec3 mid(0.0f);
  int live = 0;
  for (const Puff& p : puffs_) {
    const float u = (now - p.leave) / (p.arrive - p.leave);
    if (u < 0.0f || u > 1.3f) continue;
    const float s = std::min(u, 1.0f);
    const glm::vec3 at = glm::mix(beak_, p.to, s) + glm::vec3(0.0f, 0.12f * std::max(0.0f, u - 0.7f), 0.0f);  // rising as it burns out
    const glm::vec3 home = beak_ - at;
    const float back = glm::length(home);
    const glm::vec3 tail = back > 1e-4f ? home / back * std::min(0.32f, back * 0.6f) : glm::vec3(0.0f);
    const float radius = 0.06f + 0.18f * s + 0.06f * std::max(0.0f, u - 1.0f);
    const float strength = 3.2f * (1.0f - ease(0.75f, 1.3f, u));
    drawVolume(frame, now, at, tail, radius, 0.0f, strength, 1.0f, 0.0f, p.seed);
    mid += at;
    ++live;
  }
  if (live > 0) lights.push_back({mid / static_cast<float>(live), kFireLight, 26.0f, 3.0f});
  for (const FireStrike& s : strikes_) s.build(now, camera, frame, lights);
}

}  // namespace ember
