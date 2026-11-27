#pragma once

// A ball of fire thrown straight from a caster's palm (ours, 3D; the user, 2026-11-26, of the Bruxa: "a fire ball ... to match the size
// of the fire effect on her casting, it would be a projetile for her ignite only, and also a smaller version for her ranged ATT"; the
// same as the Sahagin's jet: "fly straight from his hands on the casting animation"). All of it real fire volume (VfxMaterial::
// FireVolume body 1, the ball in flight, as Bola de Fogo 02's head), no flat cards:
//   - from `gather` it kindles in the palm, a small ball of fire growing to its size, licking and wobbling;
//   - at `release` it flies straight to the target, its tail of flame streaming back along the way it came;
//   - at `arrive` it either ends there (the Ignite's: the area catches fire as it lands) or bursts on the body (`burst`: the ball
//     thrown open, a puff of fire swelling and burning out in a quarter of a second).
// `radius`: the head's, world units (her cast's fireball 0.17, measured on the art; her attack's smaller).

#include <cstdint>
#include <vector>

#include <glm/glm.hpp>

#include "render/Camera.h"
#include "render/VfxDraw.h"

namespace ember {

class FireBolt {
 public:
  static constexpr float kSpeed = 7.0f;  // world units a second
  static float flightSeconds(glm::vec3 from, glm::vec3 to);

  FireBolt(glm::vec3 from, glm::vec3 to, float gather, float release, float arrive, float radius, bool burst, uint32_t seed);

  bool done(float now) const { return now > end(); }
  float end() const { return arrive_ + (burst_ ? kBurst : 0.05f); }
  void build(float now, const Camera& camera, VfxFrame& frame, std::vector<VfxLight>& lights) const;

 private:
  static constexpr float kBurst = 0.3f;
  glm::vec3 from_, to_;
  float gather_, release_, arrive_, radius_, seed_;
  bool burst_;
};

}  // namespace ember
