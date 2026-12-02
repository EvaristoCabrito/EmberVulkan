#pragma once

// The arcane spells out of the arcane texture kit (2026-11-27, the user: "recriar o efeito de todas as magias arcanas com o novo
// shader", "sem exageros elas crescem de acordo com o tier de cada magia"). Every part is a real mesh carrying the kit's grey
// textures read through a colour ramp (purple for the plain arcane spells, each other spell its own colour) (VfxMaterial::ArcaneSurface, shaders/vfx.hlsl; the textures: content/fx/arcane-kit,
// tools/scripts/fx/arcane_textures.py): bands of runes, walls and shells of energy, rings and trails of it, shards. No flat 2D part.
//
// One spell = one recipe at its tier's size (tier 0 the familiars' and monsters', 1 .. 6 the heroes'):
//
//   Bolt     Míssil Mágico: runes turn in front of the hand while a knot of energy grows there; it lets go and flies with a trail
//            behind it; on the body a ring of energy, a shell eaten away, shards.
//   Seize    Força Fantasmagórica (I, II), Força Fantasma, Costura da Bruxa: runes close under the foe and over its head, a wall
//            of energy burns in round it and tightens; on the beat it folds in on the body and is gone.
//   Ward     Reflexo Arcano, Globo de Invulnerabilidade (its cast), Nuvem de Adagas (what comes before the daggers): a shell of
//            energy burns in round the caster with a band of runes at its waist; on the beat it flares and is eaten away.
//   Bond     Elo de Sacrifício: the Ward on the caster and a trail of energy from it to every summon, runes at their feet.
//   Blast    Detonar Invocação, Pesadelo, Dissipar Magia: runes close in over the area while energy swells at its middle; on the
//            beat a shell of energy runs out to the area's edge and is eaten away, rings race over the ground, shards fly, every
//            body in it flares.
//   Swap     Troca de Lugar: a wall of energy burns in round both bodies, a trail joins them while they change places, the walls
//            are eaten away.
//   Blade    Lâmina Arcana (the light on the blade before the blow): runes turn round the weapon hand and a short trail of energy
//            runs along the blade toward the foe, growing as the blow comes; where it lands a small ring and a few shards.
//   Gate     Portal: at every hex it names a gate stands up facing the eye: a ring of energy, runes turning round it, a lens of
//            energy inside; it opens before the beat, holds, and closes.
//
// World space (y up), one hex radius = 1. The hit lands at `impact`; the cast began at `start`.

#include <cstdint>
#include <string>
#include <vector>

#include <glm/glm.hpp>

#include "render/Camera.h"
#include "render/VfxDraw.h"

namespace ember {

namespace arcanekit {
struct Parts;
}

class ArcaneKitFx {
 public:
  struct Target {
    glm::vec3 feet{0.0f};
    float height = 1.8f;
  };
  // A spell this draws.
  static bool handles(const std::string& kind);
  // The spell's tier (0 the familiars' and the monsters'), which sets its size.
  static int tier(const std::string& kind);
  // The size a tier draws at: 1 at tier 3, a little smaller below, a little larger above.
  // The spell's own colour (x < 0: the purple ramp).
  static glm::vec3 colour(const std::string& kind);
  static float tierScale(int tier) { return 0.8f + 0.07f * static_cast<float>(tier); }

  // `targets`: the foe (Bolt, Seize); the summons (Bond); the area's middle first (Blast: `radius` its reach, `bodies` who stands
  // in it); the two bodies changing places (Swap); the hexes a gate opens on (Gate). `release`: when a Bolt leaves the hand.
  void cast(const std::string& kind, const Target& caster, const std::vector<Target>& targets, const std::vector<Target>& bodies, float radius, float start,
            float release, float impact);

  // The Mago Negro's plain attack (Voss's ATT; the user, 2026-11-27: "crie um efeito novo para o ATT de Voss usando as novas texturas
  // arcanas, mantenha o tamanho do efeito menor do que o atual"): the Bolt, purple, at the plain blow's size (kPlainScale: under every
  // spell's, the old one of vfx/ArcaneFx stays the Cultista Negro's).
  void plainBolt(const Target& caster, const Target& foe, float start, float release, float impact);
  static constexpr float kPlainScale = 0.65f;

  bool active(float now) const;
  float latestEnd() const;
  void clear() { effects_.clear(); }
  void build(float now, const Camera& camera, VfxFrame& frame, std::vector<VfxLight>& lights);

 private:
  enum class Recipe { Bolt, Seize, Ward, Bond, Blast, Swap, Gate, Blade };
  struct Effect {
    Recipe recipe = Recipe::Ward;
    Target caster;
    std::vector<Target> targets, bodies;
    float radius = 2.0f, scale = 1.0f;
    int tier = 1;
    float start = 0.0f, release = 0.0f, impact = 0.0f, end = 0.0f;
    uint32_t seed = 0;
    glm::vec3 colour{-1.0f};
  };
  using Parts = arcanekit::Parts;
  void bolt(const Effect& e, float now, const Parts& p, std::vector<VfxLight>& lights) const;
  void seize(const Effect& e, float now, const Parts& p, std::vector<VfxLight>& lights) const;
  void ward(const Effect& e, float now, const Parts& p, std::vector<VfxLight>& lights) const;
  void blast(const Effect& e, float now, const Parts& p, std::vector<VfxLight>& lights) const;
  void swap(const Effect& e, float now, const Parts& p, std::vector<VfxLight>& lights) const;
  void gate(const Effect& e, float now, const Parts& p, std::vector<VfxLight>& lights) const;
  void blade(const Effect& e, float now, const Parts& p, std::vector<VfxLight>& lights) const;

  std::vector<Effect> effects_;
  uint32_t serial_ = 0;
};

}  // namespace ember
