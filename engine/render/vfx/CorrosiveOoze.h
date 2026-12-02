#pragma once

// Corrosive Slime's spell visual (ours, 3D; the user, 2026-11-29: "the slime also doesnt have any 3D visuals for his spell"):
// An arching glob of boiling corrosive slime spat from the slime, leaving a trail of acidic motes and gas;
// upon landing at the target, an explosive burst of corrosive acid geysers upward, acidic droplets fling out,
// a pool of sizzling slime expands across the struck hex, and a sickly green light illuminates the scene.
// Strictly volumetric 3D gas volumes, 3D meshes, 3D particles and real scene lighting.

#include <cstdint>
#include <vector>

#include <glm/glm.hpp>

#include "render/Camera.h"
#include "render/VfxDraw.h"

namespace ember {

class CorrosiveOoze {
 public:
  static constexpr float kFlightSpeed = 7.5f;

  CorrosiveOoze(glm::vec3 from, glm::vec3 to, float start, float impact, uint32_t seed);

  bool done(float now) const { return now > end(); }
  float end() const { return impact_ + 1.8f; }
  void build(float now, const Camera& camera, VfxFrame& frame, std::vector<VfxLight>& lights) const;

 private:
  struct AcidDrip {
    float born, life, size;
    glm::vec3 at, velocity;
  };

  glm::vec3 from_, to_;
  float start_, impact_, seed_;
  float distance_, flightArc_;
  std::vector<AcidDrip> trailDrips_;
  std::vector<AcidDrip> burstDrips_;
};

}  // namespace ember
