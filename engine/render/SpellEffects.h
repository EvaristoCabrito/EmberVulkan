#pragma once

// Spell and strike visuals on the battle board, built from Ember's effect art (the fx clips: flipbook sheets of
// arcane / lightning / frost / holy / fire / ... in three versions, bolts, an arrow, impact sparks; cooked into the
// battle pack, set "fx", by tools/scripts/fx_sprites.py). Each cast becomes a few timed elements (a charge at the
// caster, a projectile or a strike from the sky, an eruption and a burst at the target), each a flipbook played on
// a quad (render/EffectDraw.h) with a light of its own (the clustered local lights: spells light the board and the
// units around them). The look is ours: Ember drew these spells with canvas strokes; only its art and its
// timings (SPELL_TRAVEL, LIGHTNING_*_DUR, holyDuration, FROST_FLASH) are used.
//
// Times are on the stage's clock. The rules decide when a hit lands (the step's impact); a cast is laid out so its
// projectile or strike arrives exactly then. Main thread only.

#include <array>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include <glm/glm.hpp>

#include "render/Camera.h"
#include "render/EffectDraw.h"
#include "render/SpriteSystem.h"
#include "render/VfxDraw.h"
#include "render/vfx/Bless.h"
#include "render/vfx/BurningHands.h"
#include "render/vfx/BurialWeightFx.h"
#include "render/vfx/CausticVenom.h"
#include "render/vfx/AcidCloud.h"
#include "render/vfx/CombatFx.h"
#include "render/vfx/Fireball.h"
#include "render/vfx/Ignite.h"
#include "render/vfx/HolyLight.h"
#include "render/vfx/FrostLine.h"
#include "render/vfx/IceFx.h"
#include "render/vfx/WaterFx.h"
#include "render/vfx/Blaze.h"
#include "render/vfx/CorrosiveOoze.h"
#include "render/vfx/FireBolt.h"
#include "render/vfx/PoisonFx.h"
#include "render/vfx/DarknessFx.h"
#include "render/vfx/EmberFx.h"
#include "render/vfx/HolyFx.h"
#include "render/vfx/ArcaneFx.h"
#include "render/vfx/IceStorm.h"
#include "render/vfx/Lightning.h"
#include "render/vfx/StormBolt.h"
#include "render/vfx/ChainLightning.h"
#include "render/vfx/PrimordialEmber.h"
#include "render/vfx/SpellBolts.h"
#include "render/vfx/MagicMissileV2.h"
#include "render/vfx/PhantasmalForce.h"
#include "render/vfx/Sweeps.h"
#include "render/vfx/TurnUndead.h"
#include "render/vfx/ArcaneKitFx.h"
#include "render/vfx/ConjurerFx.h"
#include "render/vfx/HandBoltFx.h"
#include "render/vfx/HealerFx.h"
#include "render/vfx/CrusaderFx.h"
#include "render/vfx/SeleneFx.h"
#include "render/vfx/WitchStitchFx.h"
#include "render/vfx/LancerFx.h"
#include "render/vfx/StatusFx.h"
#include "render/vfx/DaggerFx.h"
#include "render/vfx/MageFx.h"
#include "render/vfx/RangerFx.h"
#include "render/vfx/WarriorFx.h"
#include "render/vfx/MoonwardenFx.h"
#include "render/vfx/VanguardFx.h"
#include "render/vfx/ArmsFx.h"
#include "render/vfx/DreamWeb.h"
#include "render/vfx/WebOfDreams.h"
#include "render/vfx/LightingSpellFx.h"

namespace ember {

class SpellEffects {
 public:
  explicit SpellEffects(SpriteSystem& sprites) : sprites_(sprites) {}

  // Where an effect meets a unit or a hex: its feet on the ground and the middle of its body (a hex with nobody on
  // it: a body's height above the ground).
  struct Spot {
    glm::vec3 feet{0.0f};
    glm::vec3 body{0.0f};
    float cardHeight = 0.0f;  // the unit's card as drawn (0 = a hex, or not known)
    bool fromBody = false;    // a caster's: its spell leaves from `body` itself (the mouth, cast-hands.json "beam"), not the sky
  };
  // A light an effect gives off this frame, in Ember's terms (the stage turns it into a LocalLight).
  struct Light {
    glm::vec3 at{0.0f};
    std::array<float, 3> color{1.0f, 1.0f, 1.0f};
    float intensity = 0.0f, radius = 3.0f, height = 1.0f;
  };

  // Every spell's saved versions ("looks"), numbered from 1 per spell and never renumbered or removed (the Spells menu
  // shows them as "Míssil Mágico 01", ...; content/fx/README.md lists what each one is). 0 = OFF. Version 01 of every
  // spell that has one is this file's flipbook-card set (2026-10-16).
  static int looks(const std::string& kind);
  // The heroes' default version (user, 2026-10-16): Ember's own effect, ported (render/vfx/*); for the cures, the meal
  // and the potion, whose Ember art was 2D only, our 3D light (HolyLight); 0 = none (the first version).
  static int classicLook(const std::string& kind);
  // A spell or weapon skill (Ember kinds) in version `look`: the caster's pose starts at `start`, its first hit
  // lands at `impact`. `targets` are the hexes / units it reaches in the rules' order (Frost: its whole area). False =
  // nothing drawn (OFF, or no such version).
  // `owner`: who casts it (the stage's unit index, -1 = nobody): castEnd(owner) says when what it cast is over (the
  // stage holds a caster turned away from the camera until then).
  // A ball of fire thrown straight from a palm (vfx/FireBolt): kindles from `gather`, flies at `release`, lands at `arrive`; `burst`: it
  // bursts on the body (an attack), else it ends as it lands (the Ignite catching fire there).
  void fireBolt(glm::vec3 from, glm::vec3 to, float gather, float release, float arrive, float radius, bool burst) {
    fireBolts_.emplace_back(from, to, gather, release, arrive, radius, burst, static_cast<uint32_t>(fireBolts_.size() * 7919u + 17u));
  }
  bool cast(const std::string& kind, int look, const Spot& caster, const std::vector<Spot>& targets, float start, float impact,
            int owner = -1);
  // A unit's own arrows (the user, 2026-11-24, Neera: "can you copy the arrow from the bow?"): the arrow its video lets go, cut out of
  // the frame where it leaves the bow (an fx clip; content/fx/arrow-art.json): "plain" flies for its plain shot, "multi" (three arrows)
  // for its Tiro Múltiplo. `height`: the card's height in world units (the arrow's real size beside the unit); `angle`: the art's own
  // axis (radians from +u). A unit with none, or art not cooked yet, keeps the game's arrows.
  struct ArrowArt {
    std::string clip;
    float height = 0.0f, angle = 0.0f;
  };
  void setArrowArt(int owner, const std::string& which, ArrowArt art) { arrowArt_[{owner, which}] = std::move(art); }
  float castEnd(int owner) const;  // the latest end of `owner`'s casts (-1: none)
  bool castEffect(const std::string& kind, int look, const Spot& caster, const std::vector<Spot>& targets, float start, float impact);
  // One fx clip on its own (the Spells menu's loose effects): played once at the spot, placed by what the art is
  // (a pillar stands on the feet, a ring lies around them, a burst sits on the body), with a light of its colour.
  void play(const std::string& clipName, const Spot& at, float start);
  // Preview an existing complete elemental effect, without changing any spell's selected look.
  void previewElement(VfxElement element, int version, const Spot& at, float start);
  // A potion handed over or drunk (kind "potion", version `look`): its colour by what it does (Ember POTIONS effect:
  // "heal", "disease", "mana").
  bool potion(const std::string& effect, int look, const Spot& target, float start, float impact, int owner = -1);
  // A weapon blow that landed (a plain attack, a counter, a blade skill's strike): sparks on the body. The flipbook
  // version (random "impact-N" art); no longer played since 2026-10-17: the game uses combat() (CombatFx).
  void strike(const Spot& target, float at, bool crit);
  // The combat's own 3D effects (2026-10-17): every blow's impact and the mage's Arcano attack.
  CombatFx& combat() { return combat_; }
  // Lightning's echo striking again at the start of the struck unit's turn.
  void echo(const Spot& target, float at);
  // The Guerreiro's skills (vfx/WarriorFx, ours, 3D): cast() plays the blow of each; these are the parts the stage times
  // itself: the Salto Devastador's flight from the caster to the landing hex over [start, impact] (its crater at impact),
  // and the Grito de Guerra's dark pulse on the foes it frightens.
  void leapFlight(const Spot& caster, const Spot& landing, float start, float impact, int owner = -1);
  void warCryFear(const std::vector<Spot>& foes, float impact);
  // The Lanceiro's skills (vfx/LancerFx, ours, 3D): cast() plays the lance's blow of each; the stage times the board moves
  // itself once the rules decided them. lancer() for the standing vigil (vigilStart / vigilMove / vigilEnd) and the tests.
  LancerFx& lancer() { return lancer_; }
  // The vault from `caster` over `over` onto `landing` over [start, land] (the card flies in the stage).
  void vaultFlight(const Spot& caster, const Spot& over, const Spot& landing, float start, float land, int owner = -1);
  // A body's flight after a landed hit of `kind` ("spearToss", "hookPull", "impaleDrag"): from `from` to `to` over [start, finish]
  // on an arc `arc` high; `caster`: where the lancer stands (the hook's chain), or for the drag where it runs from and `casterTo`
  // where it ends; `collided`: the thrown body lands against another.
  void lancerFlight(const std::string& kind, const Spot& from, const Spot& to, float arc, float start, float finish, const Spot& caster, const Spot& casterTo,
                    bool collided);
  // Troca de Posto: `a` and `b` change places over [start, finish].
  void swapFlight(const Spot& a, const Spot& b, float start, float finish);
  // Desarmar landed: the foe's weapon knocked away at `at`, from the striker at `from`.
  void disarmed(const Spot& foe, const Spot& from, float at);

  // --- EmberEngine's own spells (SpellEffectsEmber.cpp: the Bruxo's and the Elementalista's, version 01 = flipbook cards) ---
  // A zone that stays on the board (burning ground, the Mortalha de Sombras, a Meteoro's mark): `kind` as the rules name
  // it ("burning" with its element, "shroudOfShadows", "meteor"), one spot per hex (the centre first). Returns its id;
  // zoneEnd fades it out from `now`.
  int zoneStart(const std::string& kind, const std::string& element, const std::vector<Spot>& hexes, float now);
  void zoneEnd(int id, float now);
  // Meteoro falls: the rock from the sky onto the centre (hexes.front()), the blast over every hex; it lands at `impact`.
  void meteorFall(const std::vector<Spot>& hexes, float start, float impact);

  // Tempestade de Gelo (vfx/IceStorm): cast("iceStorm", ...) with every hex of the field as the targets starts a storm at
  // the impact; newestStorm() is its id (0 = none yet), stormEnd fades it when the rules drop the field.
  int newestStorm() const { return stormSerial_; }
  void stormEnd(int id, float now);
  void stormStand(int id);  // held until stormEnd (the rules keep the field); without it the storm plays its 9 s (--fx-test)

  // Teia dos Sonhos 02 (vfx/DreamWeb): a web the rules keep for rounds. Before cast("webOfDreams", 2, ...) call webUnits() with the
  // units standing in the zone; after it, newestWeb() is its id (0 = none yet) and webStand(id) holds it until webEnd(id, now) (the
  // rules dropped the zone); webUnits(id, ...) keeps its occupants current. Without webStand it holds 2.6 s and lets go (--fx-test).
  struct WebUnit {
    int key = 0;
    Spot at;
  };
  void webUnits(const std::vector<WebUnit>& units) { webPending_ = units; }
  void webUnits(int id, const std::vector<WebUnit>& units);
  int newestWeb() const { return webSerial_; }
  void webStand(int id);
  void webEnd(int id, float now);

  // This frame's quads (sorted far to near) and lights. `flatTop`: in the 2D view (Tática) every quad lies face up
  // at this height instead of standing.
  // Ember's ported effects (render/vfx/*) are drawn from vfx() (Renderer::setVfx), filled by the same call.
  void build(float now, const Camera& camera, bool flat, float flatTop, std::vector<EffectInstance>& out, std::vector<Light>& lights);
  const VfxFrame& vfx() const { return vfx_; }
  bool active(float now) const;
  // The Mago Negro's plain ranged attack and counter as a small bolt of arcane energy (vfx/ArcaneFx, the Missile with every part at
  // `scale` of its size and light: a lesser blow than the spell).
  // The Mago Negro's plain attack out of the arcane texture kit (vfx/ArcaneKitFx::plainBolt, 2026-11-27): smaller than the old
  // arcaneAttack below, which stays the Cultista Negro's.
  void arcaneKitAttack(glm::vec3 from, float fromHeight, glm::vec3 to, float toHeight, float start, float release, float impact) {
    arcaneKit_.plainBolt({from, fromHeight}, {to, toHeight}, start, release, impact);
  }
  void arcaneAttack(glm::vec3 from, float fromHeight, glm::vec3 to, float toHeight, float start, float release, float impact, float scale, int unit = -1,
                    float palmUntil = 0.0f, float palmScale = 0.0f) {
    arcanes_.emplace_back(ArcaneSpell::Style::Missile, from, fromHeight, to, toHeight, start, impact, static_cast<uint32_t>(random() * 4294967295.0f));
    arcanes_.back().asAttack(start, release, impact, scale, unit, palmUntil, palmScale);
  }
  // The arcane energy on a palm alone (ArcaneSpell::asCharge: a pose with a measured palm that throws no bolt), facing `toward`.
  void arcaneCharge(glm::vec3 from, float fromHeight, glm::vec3 toward, float start, float release, float palmUntil, float palmScale, int unit) {
    arcanes_.emplace_back(ArcaneSpell::Style::Missile, from, fromHeight, toward, fromHeight, start, release, static_cast<uint32_t>(random() * 4294967295.0f));
    arcanes_.back().asCharge(start, release, palmUntil, palmScale, unit);
  }
  // The striker's palm as drawn this frame (MapStage addCard): its arcane attack gathers there until it lets go.
  void arcaneAimFrom(int unit, glm::vec3 hand, float now) {
    for (ArcaneSpell& a : arcanes_) a.aimFrom(unit, hand, now);
  }
  void clear() { arcaneKit_.clear(), arcanes_.clear(), holySpells_.clear(), poisons_.clear(), darks_.clear(), ices_.clear(),waters_.clear(), fireBolts_.clear(), blazes_.clear(), burningBeaks_.clear(), oozes_.clear(), combat_.clear(), elements_.clear(), missiles_.clear(), fireballs_.clear(), ignites_.clear(), blesses_.clear(), venoms_.clear(), phantasms_.clear(), webs_.clear(), dreamWebs_.clear(), burns_.clear(), cleaves_.clear(), sweeps_.clear(), holies_.clear(), storms_.clear(), bolts_.clear(), lightnings_.clear(), stormBolts_.clear(), chainBolts_.clear(), frosts_.clear(), warrior_.clear(), vanguard_.clear(), arms_.clear(), ranger_.clear(), lancer_.clear(), turnUndead_.clear(), healer_.clear(), conjurer_.clear(), status_.clear(), daggers_.clear(), mage_.clear(), lightingCasts_.clear(), crusader_.clear(), selene_.clear(), handBolts_.clear(), witchStitch_.clear(), burialWeight_.clear(), moonwarden_.clear(); embers_.clear(); }
  // The Mago Negro's Nuvem de Adagas standing round its caster (vfx/DaggerFx, ours, 3D): the stage keeps one cloud per unit (MapStage
  // syncDaggers); cast() plays the conjuring, the thrown dagger ("daggerStrike") and, through intercept(), the shot knocked down.
  DaggerFx& daggers() { return daggers_; }
  // ... and his Dissipar Magia / Globo de Invulnerabilidade (vfx/MageFx): the stage keeps the standing globes (MapStage syncGlobes) and
  // flashes a blocked spell on the bubble (globeRipple); cast() plays the dispel's wave and the bubble's rise.
  MageFx& mage() { return mage_; }
  // The Conjurador's standing illusions (Imagem Espelhada) and the swap of Troca de Lugar: the stage times them (MapStage syncMirrors / animateFlights).
  ConjurerFx& conjurer() { return conjurer_; }
  ArmsFx& arms() { return arms_; }  // Reflexo Arcano's bounce, timed by the stage
  // Poison and disease standing on a unit (vfx/StatusFx, ours, 3D): the stage keeps one per condition per unit (MapStage syncStatus).
  StatusFx& status() { return status_; }
  // The Cruzado's (vfx/CrusaderFx, ours, 3D): cast() plays the casts; the stage times the holy flash and the mantle's sparks on the blows
  // that land and keeps the standing Juramento / Manto (MapStage syncCrusader).
  CrusaderFx& crusader() { return crusader_; }
  MoonwardenFx& moonwarden() { return moonwarden_; }  // Garam's techniques (the Guardião da Lua, ours, 3D)
  // The Ember element (vfx/EmberFx, ours, 3D; the user's spec of 2026-11-27): the stage starts an ember sword's blow with its pose and
  // its hit (the sparks off the body, the smouldering) when it lands.
  EmberFx& embers() { return embers_; }
  VanguardFx& vanguard() { return vanguard_; }  // Kael's techniques: the Riposta, the movement reactions, the stone's impact, timed by the stage
  // Selene's Lâmina Arcana (vfx/SeleneFx, ours, 3D): cast() plays the blade's glow and the mark's burst; the stage times the mark laid on
  // a landed blow and keeps the standing mark (MapStage syncArcaneMarks).
  SeleneFx& selene() { return selene_; }
  // Bolts finishing what a unit's art begins (vfx/HandBoltFx: the Aparição's attack, Telesm's cast): the stage starts them with the
  // pose and passes the striker's card every frame (MapStage handBoltFor / follow).
  HandBoltFx& handBolts() { return handBolts_; }
  WitchStitchFx& witchStitch() { return witchStitch_; }
  BurialWeightFx& burialWeight() { return burialWeight_; }
  // A version that keeps Ember's own timeline decides when the hit lands: seconds from the cast (Míssil Mágico 02:
  // Ember's charge, then the flight). Below 0: the version lands on the caller's impact (the pose's).
  float impactDelay(const std::string& kind, int look, const Spot& caster, const std::vector<Spot>& targets) const;
  // A spell cast after its caster's whole pose (the user, 2026-10-17: the effect only appears once the cast animation is
  // over): seconds from the effect's start to its first hit. impactDelay's timeline when the version has one; the cures'
  // light gathers for HolyLight::leadIn; every other version kKindLead (Ember's SPELL_TRAVEL at most).
  float leadIn(const std::string& kind, int look, const Spot& caster, const std::vector<Spot>& targets) const;
  static constexpr float kKindLead = 0.6f;

 private:
  enum class Facing : uint8_t {
    Upright,  // stands on the board turned to the camera (a unit's way): pillars, rings, bursts, bolts
    Along,    // lies in the screen along its flight (an arrow)
  };
  struct Element {
    SpriteClipId clip = kNoSpriteClip;
    std::vector<SpriteClipId> flicker;  // alternatives swapped every kFlickerStep (a bolt's shapes)
    Facing facing = Facing::Upright;
    float start = 0.0f, end = 0.0f;      // alive
    float moveStart = 0.0f, moveEnd = 0.0f;  // travel from -> to (outside: holds the nearer end)
    glm::vec3 from{0.0f}, to{0.0f};
    float arc = 0.0f;                    // height of the flight's arch at its middle
    glm::vec2 pivot{0.5f, 0.0f};         // the point of the art (u, v up, of the whole cell) placed on the position
    float height = 1.0f, endHeight = -1.0f;  // world size of the whole cell (endHeight < 0: same)
    float fps = 0.0f;                    // > 0: loops at this rate; 0: plays its frames once over its life
    float fadeIn = 0.0f, fadeOut = 0.0f;
    glm::vec3 color{1.0f};
    float opacity = 0.0f;                // 0 additive .. 1 covers
    float pull = 0.0f;                   // drawn this much nearer the camera (in depth only, same size on screen)
    float softness = 0.0f;
    float angle = 0.0f;                  // Along: the art's own axis, radians from +u (the arrow art points up-right)
    bool mirror = false, lit = false;
    // Its light (intensity 0 = none), following it and fading with it.
    std::array<float, 3> lightColor{1.0f, 1.0f, 1.0f};
    float lightIntensity = 0.0f, lightRadius = 3.0f, lightDecay = 0.0f;  // decay: intensity x (1 - age)^decay
    int zone = 0;                         // part of a standing zone (zoneStart): lives until zoneEnd
    float flickerLight = 0.0f;            // > 0: the light wavers by this share (flames)
  };

  // The cures', the meal's and the potion's light (HolyLight) plays this version.
  static bool isHoly(const std::string& kind, int look);
  SpriteClipId clip(const char* name) const { return sprites_.find("fx", name); }
  Element& add(const char* clipName, float start, float duration);
  glm::vec3 position(const Element& e, float now) const;
  void burst(const char* clipName, glm::vec3 at, float start, float duration, float height, glm::vec3 color, float pull = 0.05f);

  void magicMissile(const Spot& caster, const Spot& target, float start, float impact);
  void lightning(const Spot& caster, const std::vector<Spot>& targets, float start, float impact, bool shock);
  void bolt(const Spot& target, float impact, float scale);
  void frost(const Spot& caster, const std::vector<Spot>& targets, float start, float impact);
  void cure(const Spot& caster, const std::vector<Spot>& targets, float start, float impact);
  void arrow(const Spot& caster, const std::vector<Spot>& targets, float start, float impact, bool piercing, const ArrowArt* art = nullptr);
  // The casting unit's own arrow art of that kind ("plain" / "multi"), when it has some and it is cooked; else nullptr.
  const ArrowArt* arrowArtOf(const char* which) const {
    const auto it = arrowArt_.find({castOwner_, which});
    return it != arrowArt_.end() && clip(it->second.clip.c_str()) != kNoSpriteClip ? &it->second : nullptr;
  }
  std::map<std::pair<int, std::string>, ArrowArt> arrowArt_;
  int castOwner_ = -1;  // the unit whose cast is being made (cast()), for its own arrow art
  void bladeSkill(const Spot& caster, float start, float impact);
  void lightingSpellCast(const std::string& kind, int look, const Spot& caster, const std::vector<Spot>& targets, float start, float impact);
  // Ours (SpellEffectsEmber.cpp). True when `kind` is one of them.
  bool emberCast(const std::string& kind, const Spot& caster, const std::vector<Spot>& targets, float start, float impact);
  void markOfRuin(const Spot& caster, const Spot& target, float start, float impact);
  void creepingPlague(const Spot& caster, const Spot& target, float start, float impact);
  void lifeDrain(const Spot& caster, const Spot& target, float start, float impact);
  void shroudCast(const Spot& caster, const std::vector<Spot>& hexes, float start, float impact);
  void hemorrhage(const Spot& caster, const Spot& target, float start, float impact);
  void profaneSilence(const Spot& caster, const std::vector<Spot>& hexes, float start, float impact);
  void blackPestilence(const Spot& caster, const std::vector<Spot>& hexes, float start, float impact);
  void curseOfDecay(const Spot& caster, const Spot& target, float start, float impact);
  void soulHarvest(const Spot& caster, const std::vector<Spot>& hexes, float start, float impact);
  void devouringVoid(const Spot& caster, const Spot& target, float start, float impact);
  void pillarOfFlame(const Spot& caster, const std::vector<Spot>& hexes, float start, float impact);
  void iceLance(const Spot& caster, const std::vector<Spot>& line, float start, float impact);
  void thunderstorm(const Spot& caster, const std::vector<Spot>& hexes, float start, float impact);
  void meteorMark(const Spot& caster, const std::vector<Spot>& hexes, float start, float impact);
  void absoluteZero(const Spot& caster, const std::vector<Spot>& hexes, float start, float impact);
  void chainLightning(const Spot& caster, const std::vector<Spot>& chain, float start, float impact);
  void eruption(const Spot& caster, const std::vector<Spot>& hexes, float start, float impact);
  void glacialGale(const Spot& caster, const std::vector<Spot>& cone, float start, float impact);
  void wrathOfTheSkies(const Spot& caster, const std::vector<Spot>& targets, float start, float impact);
  void primordialEmber(const Spot& caster, const std::vector<Spot>& hexes, float start, float impact);
  void warp(const Spot& caster, const std::vector<Spot>& targets, float start, float impact);
  // A streak of sparks flowing from one point to another (drains, harvested souls), `count` of them over the flight.
  void stream(const char* clipName, glm::vec3 from, glm::vec3 to, float start, float duration, int count, glm::vec3 color, float size);
  int zoneSerial_ = 0;

  SpriteSystem& sprites_;
  std::vector<Element> elements_;
  struct Cast {
    int owner;
    float end;
  };
  std::vector<Cast> casts_;  // who is casting, until when
  // Ember's ported effects in play (Míssil Mágico 02 = MagicMissileV2VFX) and this frame's draws.
  std::vector<MagicMissileV2> missiles_;
  std::vector<Fireball> fireballs_;  // Bola de Fogo 01 = FireballVFX
  std::vector<Ignite> ignites_;      // Ignite 01 (ours, 3D): the air over the area catches fire
  std::vector<Bless> blesses_;       // Bênção 01 = BlessVFX
  std::vector<CausticVenom> venoms_; // Veneno Cáustico 01 = CausticVenomVFX
  std::vector<AcidCloud> acidClouds_; // Névoa Ácida: low, persistent 3D field
  std::vector<PhantasmalForce> phantasms_;  // Força Fantasmagórica 01 = PhantasmalForceVFX
  std::vector<WebOfDreams> webs_;           // Teia dos Sonhos 01 = WebOfDreamsVFX
  std::vector<DreamWeb> dreamWebs_;         // Teia dos Sonhos 02 (ours, 3D): the shot, the floor, the net
  std::vector<WebUnit> webPending_;         // the units in the zone about to be cast
  int webSerial_ = 0;
  std::vector<CleaveSweep> cleaves_;  // Cleave 01 = CleaveSweepVFX
  std::vector<Varredura> sweeps_;     // Varredura 01 = VarreduraVFX
  std::vector<HolyLight> holies_;     // the cures', the meal's and the potions' light (ours, 3D)
  std::vector<IceStorm> storms_;      // Tempestade de Gelo 01 (Ember's Blizzard2D) / 02 (ours, 3D)
  std::vector<SpellBolt> bolts_;      // Míssil Mágico 03, Raio Divino 01 (ours, 3D)
  std::vector<Lightning> lightnings_;
  std::vector<StormBolt> stormBolts_;  // Relâmpago / Choque 05, Tempestade Elétrica 02, Ira dos Céus 02, the echo (vfx/StormBolt)
  std::vector<ChainBolt> chainBolts_;  // Cadeia de Raios 03 (vfx/StormBolt)
  bool stormEcho_ = false;             // the last bolt cast was a 05: its echo strikes the same way
  std::vector<ChainLightning> chainLightnings_; // Cadeia de Raios 02 (ours, 3D)
  std::vector<PrimordialEmber> primordialEmbers_; // Brasa Primordial 02 (ours, 3D) // Relâmpago / Relâmpago Maior / Choque 02 (ours, 3D)
  std::vector<FrostLine> frosts_;     // Frost 02 (ours, 3D)
  std::vector<ArcaneSpell> arcanes_;   // the arcane energy of 2026-11-13 (vfx/ArcaneFx): Míssil Mágico 05, Força Fantasmagórica 02
  std::vector<HolySpell> holySpells_;  // the holy light of 2026-11-13 (vfx/HolyFx): Cura Menor 03, Cura Média / Mãos Curativas / Curar
                                       // Doença 02, Raio Divino 02
  std::vector<PoisonSpell> poisons_;  // the poison gas of 2026-11-13 (vfx/PoisonFx): Sopro Venenoso 03, Veneno Cáustico 03, Veneno Menor 01,
                                      // Praga Rastejante / Peste Negra 02, Névoa Ácida 02 (a field: it stands until its zone ends)
  int acidCloudLook_ = 1;             // the version of the last Névoa Ácida cast: its field (zoneStart) is drawn in it
  std::vector<DarknessSpell> darks_;  // the darkness of 2026-11-27 (vfx/DarknessFx): the Bruxo's eight and Lança de Ossos, 02 (the Mortalha's
                                      // field among them: it stands until its zone ends)
  int emberGroundLook_ = 1;           // the version of the last Brasa Primordial cast: the ground it leaves in embers is drawn in it
  int shroudLook_ = 1;                // the version of the last Mortalha de Sombras cast: its field (zoneStart) is drawn in it
  // The darkness spells in 3D (vfx/DarknessFx): the heroes'; the enemies keep each spell's first version.
  static bool isDarkness(const std::string& kind, int look) {
    return look == 2 && (kind == "markOfRuin" || kind == "boneLance" || kind == "lifeDrain" || kind == "shroudOfShadows" || kind == "hemorrhage" ||
                         kind == "profaneSilence" || kind == "curseOfDecay" || kind == "soulHarvest" || kind == "devouringVoid");
  }
  std::vector<BurningBeak> burningBeaks_;  // Rocco The Bird's Burning Beak (vfx/Blaze, 2026-11-29): a gout of fire from the beak through the cone
  std::vector<CorrosiveOoze> oozes_;       // Corrosive Slime's spell (vfx/CorrosiveOoze, 2026-11-29): 3D boiling corrosive ooze glob and geyser splash
  std::vector<BlazeBolt> blazes_;    // Blaze 02 (vfx/Blaze, 2026-11-29): its own ball of fire, a small impact on the struck unit only
  std::vector<FireBolt> fireBolts_;  // a ball of fire thrown straight from a palm (vfx/FireBolt, 2026-11-26): the Bruxa's Ignite and attack
  std::vector<WaterSpell> waters_;  // the water spells (vfx/WaterFx, 2026-11-26): Jato d'Água (the Sahagin's), Maremoto (the Elementalista's T6)
  std::vector<IceSpell> ices_;        // the ice look of 2026-11-12 (vfx/IceFx): Frost 03, Lança de Gelo / Zero Absoluto / Vendaval Glacial 02
  // Frost's 3D version (02).
  static bool isFrost(const std::string& kind, int look) { return look == 2 && kind == "frost"; }
  // The arcane energy (vfx/ArcaneFx): the heroes'; the enemies keep each spell's first version.
  static bool isArcane(const std::string& kind, int look) {
    return (look == 5 && (kind == "magicMissile" || kind == "magicMissileV2")) || (look == 2 && kind == "phantasmalForce") ||
           (look == 1 && kind == "phantasmalForce2");  // (Força Fantasmagórica II: the Necromante's T6, 02's effect)
  }
  // The arcane texture kit (vfx/ArcaneKitFx, 2026-11-27: every arcane spell out of the kit's grey textures through the purple ramp,
  // its size by its tier): the version of each spell that is the kit's, its newest, the heroes'; 0 = the spell has none.
  static int arcaneKitLook(const std::string& kind) {
    if (kind == "magicMissile" || kind == "magicMissileV2") return 6;
    if (kind == "phantasmalForce" || kind == "webOfDreams") return 3;
    if (kind == "phantasmalForce2" || kind == "fantomForce" || kind == "witchStitch" || kind == "arcaneReflection" || kind == "globeOfInvulnerability" ||
        kind == "cloudOfDaggers" || kind == "sacrificeBond" || kind == "detonateSummon" || kind == "nightmare" || kind == "dispelMagic" || kind == "placeSwap" ||
        kind == "warp" || kind == "arcaneBlade")
      return 2;
    return 0;
  }
  static bool isArcaneKit(const std::string& kind, int look) { return look > 0 && look == arcaneKitLook(kind); }
  // The holy light (vfx/HolyFx): the heroes'; the enemies keep each spell's first version.
  static bool isHolyLight(const std::string& kind, int look) {
    return (look == 3 && kind == "cureMinor") || (look == 2 && (kind == "cureWounds" || kind == "cureLight" || kind == "cureDisease" || kind == "divineBolt"));
  }
  static HolySpell::Style holyStyle(const std::string& kind) {
    return kind == "cureMinor" ? HolySpell::Style::Minor : kind == "cureWounds" ? HolySpell::Style::Medium : kind == "cureLight" ? HolySpell::Style::Hands
           : kind == "cureDisease" ? HolySpell::Style::Disease : HolySpell::Style::Bolt;
  }
  // The poison spells as volumes of gas (vfx/PoisonFx): the heroes'; the enemies keep each spell's first version.
  static bool isPoison(const std::string& kind, int look) {
    return (look == 3 && (kind == "poisonBreath" || kind == "causticVenom")) || (look == 1 && kind == "minorVenom") ||
           (look == 2 && (kind == "creepingPlague" || kind == "blackPestilence"));
  }
  // The ice spells in the ice look (vfx/IceFx): Frost 03; the Elementalista's three 02.
  static bool isWater(const std::string& kind, int look) {
    return look == 1 && (kind == "waterJet" || kind == "tidalWave" || kind == "geyser" || kind == "waterPrison" || kind == "deluge" || kind == "maelstrom" ||
                         kind == "tsunami" || kind == "brineGeysers");
  }
  // Which of vfx/WaterFx's shapes a water spell is drawn with.
  static WaterSpell::Style waterStyle(const std::string& kind) {
    return kind == "waterJet" ? WaterSpell::Style::Jet : kind == "geyser" || kind == "brineGeysers" ? WaterSpell::Style::Geyser
           : kind == "waterPrison" ? WaterSpell::Style::Bubble : kind == "deluge" ? WaterSpell::Style::Deluge
           : kind == "maelstrom" ? WaterSpell::Style::Whirlpool : WaterSpell::Style::Wave;
  }
  // The six ice spells of 2026-11-27 (one version each, vfx/IceFx).
  static bool isNewIce(const std::string& kind) {
    return kind == "iceShard" || kind == "iceShackle" || kind == "hail" || kind == "shatter" || kind == "iceAge" || kind == "frostNova";
  }
  static bool isIce(const std::string& kind, int look) {
    return (look == 3 && kind == "frost") || (look == 2 && (kind == "iceLance" || kind == "absoluteZero" || kind == "glacialGale")) || (look == 1 && isNewIce(kind));
  }
  // The lightning spells' 3D version (02).
  // Relâmpago / Choque 02, and 03 = the same at a small size (the enemies', the user 2026-10-20: "tiny ... thunder").
  // 04 (2026-11-25): 02's design struck as real lightning is (vfx/Lightning `refined`), the heroes'.
  static bool isLightning(const std::string& kind, int look) {
    // 05 (2026-11-25): a second version to choose from, its own effect (vfx/StormBolt).
    return (look >= 2 && look <= 5) && (kind == "lightning" || kind == "lightningTier3" || kind == "shock");
  }
  // The bolt of Míssil Mágico 03 (04 = the same at a small size, the enemies') / Raio Divino 01, or none.
  static bool isBolt(const std::string& kind, int look) {
    return ((kind == "magicMissile" || kind == "magicMissileV2") && (look == 3 || look == 4)) || (kind == "divineBolt" && look == 1);
  }
  // The size of the small versions (Míssil Mágico 04, Relâmpago / Choque 03).
  static constexpr float kTinyFx = 0.55f;
  // Blaze (the monsters' tier-1 fire, 2026-11-28, "um efeito visual modesto"): its ball of fire's radius (the Bruxa's attack ball is
  // 0.17) and how long it kindles at the caster before it flies.
  static constexpr float kBlazeRadius = 0.12f;
  static constexpr float kBlazeKindle = 0.35f;
  // Raio Divino's struck hex: the one nearest the middle of its area (the rules list the area row by row).
  static const Spot& areaCentre(const std::vector<Spot>& hexes);
  static glm::vec3 aimedHex(const std::vector<Spot>& targets);  // the area's aimed hex, ground + 0.04 (Veneno Cáustico's flight ends there)
  static float heightOf(const Spot& s) { return s.cardHeight > 0.0f ? s.cardHeight : std::max(1.2f, (s.body.y - s.feet.y) / 0.45f); }
  int stormSerial_ = 0;
  CombatFx combat_;
  WarriorFx warrior_;  // the Guerreiro's skills (ours, 3D)
  VanguardFx vanguard_;  // Kael's techniques (ours, 3D)
  ArmsFx arms_;        // the weapon skills, auras and summons that had no effect (ours, 3D, 2026-10-20)
  RangerFx ranger_;    // the Arqueiro's skills (ours, 3D)
  LancerFx lancer_;    // the Lanceiro's skills (ours, 3D)
  TurnUndead turnUndead_;  // Expulsar Mortos-Vivos 01 (ours, 3D)
  HealerFx healer_;        // the Curandeiro's Círculo de Cura / Ressurreição / Julgamento (ours, 3D)
  static bool isHealer(const std::string& kind) { return kind == "circleOfHealing" || kind == "resurrection" || kind == "judgment"; }
  MoonwardenFx moonwarden_;  // Garam's techniques: moonlight crescents, shield shells, threads, barriers (ours, 3D)
  EmberFx embers_;           // the Ember element: sparks, glowing threads, soot (ours, 3D)
  CrusaderFx crusader_;    // the Cruzado's Golpe Consagrado / Toque Sagrado / Juramento / Manto do Cruzado (ours, 3D)
  static bool isCrusader(const std::string& kind) { return kind == "holyStrike" || kind == "holyTouch" || kind == "crusaderMantle"; }
  SeleneFx selene_;        // Selene's Lâmina Arcana and its mark (ours, 3D)
  HandBoltFx handBolts_;   // the Aparição's attack bolt, Telesm's cast (ours, 3D)
  WitchStitchFx witchStitch_;
  BurialWeightFx burialWeight_;
  static bool isSelene(const std::string& kind) { return kind == "arcaneBlade" || kind == "arcaneMarkBurst"; }
  ConjurerFx conjurer_;    // the Conjurador's seven (ours, 3D)
  ArcaneKitFx arcaneKit_;  // the arcane spells out of the arcane texture kit (ours, 3D)
  StatusFx status_;        // poison / disease on the units (ours, 3D)
  DaggerFx daggers_;       // the Mago Negro's Nuvem de Adagas (ours, 3D)
  MageFx mage_;            // ... and his Dissipar Magia / Globo de Invulnerabilidade (ours, 3D)
  LightingSpellCastFx lightingCasts_;  // Feixe de Luz / Luz Ancorada / Halo Luminoso (ours, 3D)
  static bool isDagger(const std::string& kind) { return kind == "cloudOfDaggers" || kind == "daggerStrike"; }
  static bool isMage(const std::string& kind) { return kind == "dispelMagic" || kind == "globeOfInvulnerability"; }
  static bool isConjurer(const std::string& kind) {
    return kind == "placeSwap" || kind == "abyssalSwap" || kind == "boneLance" || kind == "mirrorImage" || kind == "detonateSummon" || kind == "sacrificeBond" || kind == "nightmare" ||
           kind == "empowerSummons";
  }
  std::string potionEffect_ = "heal";  // the potion being cast (potion())
  std::vector<std::pair<BurningHands, bool>> burns_;  // Mãos Flamejantes 01 / Sopro Venenoso 01 (poison) = BurningHandsV2VFX
  // An fx clip of the battle pack as the effect runtime samples it (requested on screen; empty while not loaded).
  VfxFlipbook flipbook(const char* clipName);
  ElementSpritesV2 elementV2(VfxElement element, int version = 2);
  struct ElementPreview { VfxElement element; int version; glm::vec3 at; float start; };
  std::vector<ElementPreview> elementPreviews_;
  // Bless's allies as BlessVFX takes them: anchor + 0.9, hex distance from the caster.
  static std::vector<Bless::Ally> blessAllies(const Spot& caster, const std::vector<Spot>& targets);
  // Fireball's flight goes to the target hex's ground (BattleSpells3D at(): 0.04 up); its area's radius (the farthest
  // struck cell + 1; one target alone = Ember's FIREBALL.size, 2 hexes around it).
  static glm::vec3 fireballTarget(const std::vector<Spot>& targets) { return targets.front().feet + glm::vec3(0.0f, 0.04f, 0.0f); }
  static float fireballArea(const std::vector<Spot>& targets);
  VfxFrame vfx_;
  // Ember's caster point (battleSpells3d unit(): the anchor, 0.9 above the ground).
  static glm::vec3 classicOrigin(const Spot& caster) { return caster.feet + glm::vec3(0.0f, 0.9f, 0.0f); }
  // Rocco's beak: the caster's mouth when cast-hands.json gives it ("beam"), else the classic origin a little toward the cone
  static glm::vec3 beakOf(const Spot& caster, const std::vector<Spot>& targets) {
    if (caster.fromBody) return caster.body;
    glm::vec3 mean(0.0f);
    for (const Spot& s : targets) mean += s.feet;
    if (!targets.empty()) mean /= static_cast<float>(targets.size());
    glm::vec3 way(mean.x - caster.feet.x, 0.0f, mean.z - caster.feet.z);
    const float len = glm::length(way);
    return classicOrigin(caster) + (len > 1e-4f ? way / len * 0.2f : glm::vec3(0.0f));
  }
  // the bodies an area burns: its spots with a card (the units it reaches), not its bare hexes
  static std::vector<glm::vec3> struckBodies(const std::vector<Spot>& targets) {
    std::vector<glm::vec3> bodies;
    for (const Spot& s : targets)
      if (s.cardHeight > 0.0f) bodies.push_back(s.body);
    return bodies;
  }
  uint32_t seed_ = 0x9e3779b9u;
  float random();  // 0..1, the visuals' own sequence (never the rules')
  // build()'s tally since the last report (logged once a second while something is not drawn)
  int drawn_ = 0, notResident_ = 0;
  float lastReport_ = -10.0f;
};

}  // namespace ember
