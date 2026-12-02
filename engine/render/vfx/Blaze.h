#pragma once

// Blaze 02, the monsters' tier-1 fire (ours, 3D; the user, 2026-11-29: "o efeito da magia blaze está exatamente igual da fireball sem
// explosão que sem graça, e ela precisa de um pequeno impacto que não seja por area apenas na unidade atingida"). Its own look, not the
// Fireball's head and long tail (01, vfx/FireBolt, stays as it was):
//   - from `gather` a small ball of fire kindles in front of the caster, a white-hot core pulsing inside it;
//   - at `release` it flies straight to the foe spinning round its line (a small corkscrew), a short tongue of flame behind it and a
//     trail of sparks it sheds along the way, falling and dying out;
//   - at `arrive` the impact (FireStrike), on the struck unit's body only (nothing on the ground, no area): a white flash, the ball
//     thrown open in a puff, sparks spat out a little way from the body, and small flames clinging to the body that rise and burn out.
// `radius`: the ball's, world units; `height`: the struck unit's (SpellEffects::heightOf), the clinging flames sized to it.
//
// BurningBeak, Rocco The Bird's Burning Beak (ours, 3D; the user, 2026-11-29: "faz um efeito novo para a magia do Rocco Burning Beak in
// 3D no mesmo espirito"): the rules' Mãos Flamejantes cone, its own look (everyone else's Mãos Flamejantes, vfx/BurningHands, untouched):
//   - from `gather` fire kindles at the beak, the same white-hot core;
//   - at `release` a gout of fire breathed from the beak through the cone: puffs of real fire volume streaming out to the cone's hexes,
//     swelling as they go and burning out at the cone's end, sparks shed along the way;
//   - every struck unit takes the Blaze's FireStrike on its body as the fire first reaches it, the flames clinging a while.

#include <cstdint>
#include <vector>

#include <glm/glm.hpp>

#include "render/Camera.h"
#include "render/VfxDraw.h"

namespace ember {

// The fire's sparks (the ImpactParticle material's soft hot dot): where it is born, when, how long, how big, how it flies.
struct FireSpark {
  float born, life, size;
  glm::vec3 at, velocity;
};

// The impact on one struck body (no area): flash, puff, sparks spat out a little way, small flames clinging to the body.
class FireStrike {
 public:
  static constexpr float kLength = 0.8f;  // from `at`

  FireStrike(glm::vec3 body, float at, float radius, float height, uint32_t seed);
  float end() const { return at_ + kLength; }
  void build(float now, const Camera& camera, VfxFrame& frame, std::vector<VfxLight>& lights) const;

 private:
  struct Tongue {
    glm::vec3 offset;
    float delay, radius, tall;
  };
  glm::vec3 body_;
  float at_, radius_, height_, seed_;
  std::vector<FireSpark> sparks_;
  std::vector<Tongue> tongues_;
};

class BlazeBolt {
 public:
  BlazeBolt(glm::vec3 from, glm::vec3 to, float gather, float release, float arrive, float radius, float height, uint32_t seed);

  bool done(float now) const { return now > end(); }
  float end() const { return strike_.end(); }
  void build(float now, const Camera& camera, VfxFrame& frame, std::vector<VfxLight>& lights) const;

 private:
  glm::vec3 pathAt(float s) const;  // the flight's point at s (0..1): the straight line and the corkscrew round it

  glm::vec3 from_, to_, side_, lift_;
  float gather_, release_, arrive_, radius_, seed_;
  std::vector<FireSpark> trail_;  // the sparks shed in flight
  FireStrike strike_;
};

class BurningBeak {
 public:
  static constexpr float kKindle = 0.3f;   // the fire gathering at the beak
  static constexpr float kBreath = 0.6f;   // the gout's length: puffs keep leaving the beak this long
  static constexpr float kSpeed = 6.0f;    // a puff's, world units a second
  static float firstReach(glm::vec3 beak, const std::vector<glm::vec3>& struck);  // from `release` to the nearest struck body

  // `cells`: the cone's hexes (their ground); `struck`: the bodies it burns, with their heights.
  BurningBeak(glm::vec3 beak, std::vector<glm::vec3> cells, const std::vector<glm::vec3>& struck, const std::vector<float>& heights,
              float gather, float release, uint32_t seed);

  bool done(float now) const { return now > end(); }
  float end() const;
  void build(float now, const Camera& camera, VfxFrame& frame, std::vector<VfxLight>& lights) const;

 private:
  struct Puff {
    float leave, arrive, seed;
    glm::vec3 to;
  };
  glm::vec3 beak_;
  float gather_, release_, seed_;
  std::vector<Puff> puffs_;
  std::vector<FireSpark> sparks_;
  std::vector<FireStrike> strikes_;
};

}  // namespace ember
