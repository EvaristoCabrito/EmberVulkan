#include "render/vfx/FireBolt.h"

#include <algorithm>
#include <cmath>

#include "render/vfx/ThreeMath.h"

namespace ember {

namespace {

// The fire volume's bound (shaders/vfx.hlsl kMaterialFireVolume walks the eye's ray through the fire inside it; nothing flat is drawn).
const std::vector<VfxVertex>& boundGeometry() {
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

}  // namespace

float FireBolt::flightSeconds(glm::vec3 from, glm::vec3 to) { return std::max(glm::length(to - from) / kSpeed, 0.12f); }

FireBolt::FireBolt(glm::vec3 from, glm::vec3 to, float gather, float release, float arrive, float radius, bool burst, uint32_t seed)
    : from_(from),
      to_(to),
      gather_(std::min(gather, release)),
      release_(release),
      arrive_(std::max(arrive, release + 0.05f)),
      radius_(radius),
      seed_(static_cast<float>(seed % 997u) * 0.1f),
      burst_(burst) {}

void FireBolt::build(float now, const Camera&, VfxFrame& frame, std::vector<VfxLight>& lights) const {
  if (now < gather_ || done(now)) return;
  auto ball = [&](glm::vec3 at, glm::vec3 tail, float radius, float strength, float age) {
    VfxDraw d;
    glm::mat4 model(1.0f);
    model[0] = glm::vec4(tail, 0.0f);  // the ball's tail of flame (FireVolume body 1)
    d.gpu.model = model;
    d.gpu.params0 = {now + seed_, strength, 0.0f, radius};
    d.gpu.params1 = {at, seed_};
    d.gpu.color = {1.0f, 0.0f, 1.0f, age};
    d.gpu.firstVertex = frame.addVertices(boundGeometry());
    d.gpu.vertexCount = static_cast<uint32_t>(boundGeometry().size());
    d.gpu.firstInstance = 0xFFFFFFFFu;  // no instance matrices
    d.gpu.material = static_cast<uint32_t>(VfxMaterial::FireVolume);
    d.gpu.sightAt = at;
    d.blend = VfxBlend::Alpha;
    d.depthTest = true;
    frame.draws.push_back(d);
  };
  const glm::vec3 light = three::hex(0xff8a38);
  const float k = radius_ / 0.36f;  // Bola de Fogo 02's head is 0.36: its light and tail scaled to this ball
  if (now < release_) {
    // kindling in the palm: a small ball of fire growing to its size, licking and wobbling
    const float f = ease(gather_, release_, now);
    const float r = radius_ * (0.25f + 0.75f * f) * (1.0f + 0.08f * std::sin(now * 23.0f + seed_));
    ball(from_, glm::vec3(0.0f, 0.18f * k * f, 0.0f), r, 2.2f + 0.8f * f, 0.0f);
    lights.push_back({from_, light, (6.0f + 18.0f * f) * k, 2.2f + 2.0f * k});
    return;
  }
  if (now < arrive_) {
    // the flight: straight from the palm to the target, the tail streaming back along the way it came
    const float s = (now - release_) / (arrive_ - release_);
    const glm::vec3 at = glm::mix(from_, to_, s), way = to_ - from_;
    const float len = glm::length(way);
    const glm::vec3 back = len > 1e-4f ? -way / len * std::min(1.7f * k, 0.25f + s * len) : glm::vec3(0.0f);
    ball(at, back, radius_, 3.0f, 0.0f);
    lights.push_back({at, light, 39.0f * k * (0.94f + std::sin(now * 7.2f) * 0.06f), 2.5f + 2.5f * k});
    return;
  }
  if (burst_) {
    // it bursts on the body: the ball thrown open, a puff of fire swelling and burning out
    const float a = (now - arrive_) / kBurst;
    ball(to_, glm::vec3(0.0f, 0.12f * k * a, 0.0f), radius_ * (1.0f + 1.4f * a), 3.0f * (1.0f - a), a);
    lights.push_back({to_, light, 45.0f * k * (1.0f - a), 2.5f + 2.5f * k});
  }
}

}  // namespace ember
