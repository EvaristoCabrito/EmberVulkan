#include "world/CampaignTime.h"
#include "world/Spells.h"

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <array>
#include <cmath>
#include <format>
#include <fstream>
#include <limits>
#include <map>
#include <set>

#include <functional>

#include "core/Log.h"
#include "world/ActionPoints.h"
#include "world/BattleExport.h"
#include "world/Combat.h"
#include "world/HeroForms.h"
#include "world/Progression.h"
#include "world/LightingSpells.h"

namespace ember {

namespace {

// The Hipóstase's Swipe (the user, 2026-11-28: "swipe deveria ser uma habilidade dele similar a Cleave, adiciona ai"): Cleave's arc of 3
// hexes in front, foes only, ×2 on large bodies, its numbers and talent; its own name, claw pose (specialAttack) and sound.
bool cleaveLike(const std::string& kind) { return kind == "cleave" || kind == "swipe"; }

constexpr double kSqrt3 = 1.7320508075688772;  // Math.sqrt(3)

// --- Ember data.ts numbers --------------------------------------------------------------------------------------

struct SpellData {
  const char* kind;
  const char* name;
  int tier;             // SPELL_TIER (0 = none)
  const char* element;  // spellElement ("" = physical / utility)
  bool weaponAbility;   // isWeaponAbility
};
constexpr SpellData kSpells[] = {
    {"magicMissile", "Míssil Mágico", 1, "arcane", false},
    {"magicMissileV2", "Míssil Mágico", 1, "arcane", false},
    {"longShot", "Tiro Longo", 1, "", true},
    {"piercing", "Tiro Perfurante", 2, "", true},
    {"piercingThrust", "Investida Perfurante", 1, "", true},
    {"doubleStrike", "Golpe Duplo", 1, "", true},
    {"lightning", "Relâmpago", 2, "lightning", false},
    {"frost", "Frost", 2, "ice", false},
    {"shock", "Choque", 0, "lightning", false},
    {"cureMinor", "Cura Menor", 1, "", false},
    {"cureWounds", "Cura Média", 2, "", false},
    {"cureLight", "Mãos Curativas", 4, "", false},  // Ember CURES.cureLight "Healing Hands"
    {"cureDisease", "Curar Doença", 3, "", false},
    {"createFoodAndWater", "Criar Comida e Água", 4, "", false},
    {"fantomForce", "Força Fantasma", 0, "arcane", false},
    {"spectralBolt", "Raio Espectral", 0, "darkness", false},  // the Espectro em Brasa's, the Aparição's, the Boi Zumbi's (ours, 2026-10-20)
    {"waterJet", "Jato d'Água", 1, "water", false},  // the Sahagin's, twice a fight (the user, 2026-11-26: "make it a Sahagin Spell", "and a tier 6 elementalist feel free do design")
    // listed (a unit's own spell bar) but not ported yet
    {"bloodyShot", "Tiro Sangrento", 2, "", true},
    {"multiShot", "Tiro Múltiplo", 3, "", true},
    {"provoke", "Provocar", 1, "", false},
    {"cleave", "Cleave", 2, "", true},
    {"swipe", "Swipe", 2, "", true},
    {"sweep", "Varredura", 2, "", true},
    {"trip", "Rasteira", 3, "", true},
    {"bullRush", "Investida", 1, "", true},
    {"shieldBash", "Golpe de Escudo", 2, "", false},
    {"executionerStrike", "Golpe do Carrasco", 3, "", true},
    {"fireball", "Bola de Fogo", 3, "fire", false},
    {"iceStorm", "Tempestade de Gelo", 4, "ice", false},
    {"acidCloud", "Névoa Ácida", 3, "poison", false},
    {"acidArrow", "MILF's Magic Arrow", 2, "poison", false},  // the Corrosive Slime's (AD&D 2e's 2nd-level wizard spell; ours, 2026-10-22)
    {"causticVenom", "Veneno Cáustico", 5, "poison", false},
    {"poisonBreath", "Sopro Venenoso", 1, "poison", false},
    {"warp", "Portal", 3, "arcane", false},
    {"bless", "Bênção", 1, "", false},
    {"burningHands", "Mãos Flamejantes", 2, "fire", false},
    {"blaze", "Blaze", 1, "fire", false},  // the monsters' weak fire (the user, 2026-11-28): one small ball of fire at one foe, tier 1, its own uses
    {"ignite", "Ignite", 2, "fire", false},  // the monsters' and the Elementalista's (the user, 2026-11-17): the air over the aimed hex catches fire, radius 1 always (the user, 2026-11-25: smaller than the old 2)
    {"turnUndead", "Expulsar Mortos-Vivos", 3, "holy", false},
    {"divineBolt", "Raio Divino", 4, "holy", false},
    {"summonFamiliar", "Invocar Familiar", 1, "", false},
    {"phantasmalForce", "Força Fantasmagórica", 1, "arcane", false},
    {"webOfDreams", "Teia dos Sonhos", 2, "arcane", false},
    {"summonFamiliar2", "Familiar Maior", 2, "", false},
    {"summonFamiliar3", "Invocar Numen", 4, "", false},  // the old Familiar Titã (the user, 2026-10-27: "Summon Numen")
    {"summonFamiliar4", "Familiar Radiante", 3, "", false},
    {"summonZombieDog", "Cão Zumbi", 5, "", false},
    {"lightningTier3", "Relâmpago 3", 5, "lightning", false},
    {"minorVenom", "Veneno Menor", 4, "poison", false},
    {"familiarLifeDrain", "Dreno de Vida", 0, "darkness", false},
    {"witchStitch", "Costura da Bruxa", 0, "arcane", false},
    {"burialWeight", "Peso Sepulcral", 0, "arcane", false},
    {"abyssalSwap", "Permuta Abissal", 0, "arcane", false},
    {"arcaneBanquet", "Banquete Arcano", 0, "arcane", false},
    {"twinResonance", "Ressonância Geminada", 0, "arcane", false},
    {"divineWrath", "Ira Divina", 6, "holy", false},
    {"shoulderSmash", "Investida de Ombro", 4, "", false},
    {"stampede", "Debandada", 6, "", false},
    {"auraOfProtection", "Aura de Proteção", 5, "", false},
    {"intimidatingPresence", "Presença Intimidante", 5, "", false},
    {"secondWind", "Segundo Fôlego", 3, "", false},
    {"tendrilSwipe", "Golpe do Tentáculo", 0, "", false},
    {"arcaneBeam", "Feixe de Luz", 2, "arcane", false},
    {"anchoredLight", "Luz Ancorada", 3, "arcane", false},
    {"luminousHalo", "Halo Luminoso", 3, "holy", false},
};
constexpr int kMageIceStormLevel = 8;  // T4's first use in the Mago Negro's tier table.
// EmberEngine's own spells: the Mago Negro's promotions, two per tier from T6 to T10 (docs/SPELLS_PROMOTIONS.md).
struct EmberSpell {
  SpellData data;
  const char* cls;  // the class that learns it
  int learn;        // at this level
  const char* hero = nullptr;  // only this hero of the class learns it (a hero's exclusive), else every one
};
constexpr EmberSpell kEmberSpells[] = {
    // Bruxo: enfeeblement and damage over time
    {{"markOfRuin", "Marca da Ruína", 6, "darkness", false}, "warlock", 15},
    {{"creepingPlague", "Praga Rastejante", 6, "poison", false}, "warlock", 15},
    {{"lifeDrain", "Dreno de Vida", 7, "darkness", false}, "warlock", 16},
    {{"shroudOfShadows", "Mortalha de Sombras", 7, "darkness", false}, "warlock", 17},
    {{"hemorrhage", "Hemorragia", 8, "darkness", false}, "warlock", 18},
    {{"profaneSilence", "Silêncio Profano", 8, "darkness", false}, "warlock", 19},
    {{"blackPestilence", "Peste Negra", 9, "poison", false}, "warlock", 21},
    {{"curseOfDecay", "Maldição da Decadência", 9, "darkness", false}, "warlock", 22},
    {{"soulHarvest", "Colheita de Almas", 10, "darkness", false}, "warlock", 23},
    {{"devouringVoid", "Vazio Devorador", 10, "darkness", false}, "warlock", 25},
    // Elementalista: pure damage and area
    {{"pillarOfFlame", "Coluna de Fogo", 6, "fire", false}, "elementalist", 15},
    {{"iceLance", "Lança de Gelo", 6, "ice", false}, "elementalist", 15},
    // Maremoto (the user, 2026-11-26: "make it a Sahagin Spell", "and a tier 6 elementalist feel free do design"): a wave that rolls out from the caster over a cone of
    // hexes, striking the foes in it and pushing them back (vfx/WaterFx Wave)
    {{"tidalWave", "Maremoto", 6, "water", false}, "elementalist", 15},
    // The water spells (the user, 2026-11-27: "faz mais 6 magias de agua de tiers variados, 1 delas exclusiva dos inimigos"), drawn by
    // vfx/WaterFx. The Mago Negro's (the Bruxo and the Elementalista keep them): Gêiser (T2, at 3: a column of water under one foe, which
    // is thrown a hex away) and Prisão d'Água (T4, at 8: a ball of water closes on one foe and bursts, its MOV down). The Elementalista's:
    // Dilúvio (T7, at 16: water falls on an area, the foes in it thrown a hex away), Turbilhão (T8, at 18: a whirlpool on an area, heavy,
    // the foes' MOV down) and Tsunami (T10, at 23: the Maremoto's cone, longer, taller, a push of 2). The enemies' own, never learned by
    // a class (a monster carries it in its class's spellList and casts it from its tier-5 uses): Gêiseres de Salmoura (radius 1, foes only)
    {{"geyser", "Gêiser", 2, "water", false}, "mage", 3},
    {{"waterPrison", "Prisão d'Água", 4, "water", false}, "mage", 8},
    {{"deluge", "Dilúvio", 7, "water", false}, "elementalist", 16},
    {{"maelstrom", "Turbilhão", 8, "water", false}, "elementalist", 18},
    {{"tsunami", "Tsunami", 10, "water", false}, "elementalist", 23},
    {{"brineGeysers", "Gêiseres de Salmoura", 5, "water", false}, "", 99},
    // The ice spells (the user, 2026-11-27: "make a new 6-pack one exclusive for enemies"), drawn by vfx/IceFx. The Mago Negro's (the
    // Bruxo and the Elementalista keep them): Estilhaço de Gelo (T1, at 1: a shard thrown at one foe, its MOV down a little), Grilhão de
    // Gelo (T3, at 6: ice closes round one foe's legs, it cannot move) and Granizo (T5, at 11: hail on an area, the foes' MOV down). The
    // Elementalista's: Estilhaçar (T7, at 17: one foe frozen whole and burst; half as much again on a foe already slowed or held) and
    // Era do Gelo (T10, at 25: a field of ice spikes over a wide area, heavy, the foes in it held). The enemies' own, never learned by a
    // class (a monster carries it in its class's spellList and casts it from its tier-4 uses): Explosão Gélida (radius 1, MOV down)
    {{"iceShard", "Estilhaço de Gelo", 1, "ice", false}, "mage", 1},
    {{"iceShackle", "Grilhão de Gelo", 3, "ice", false}, "mage", 6},
    {{"hail", "Granizo", 5, "ice", false}, "mage", 11},
    {{"shatter", "Estilhaçar", 7, "ice", false}, "elementalist", 17},
    {{"iceAge", "Era do Gelo", 10, "ice", false}, "elementalist", 25},
    {{"frostNova", "Explosão Gélida", 4, "ice", false}, "", 99},
    {{"thunderstorm", "Tempestade Elétrica", 7, "lightning", false}, "elementalist", 16},
    {{"meteor", "Meteoro", 7, "fire", false}, "elementalist", 17},
    {{"absoluteZero", "Zero Absoluto", 8, "ice", false}, "elementalist", 18},
    {{"chainLightning", "Cadeia de Raios", 8, "lightning", false}, "elementalist", 19},
    {{"eruption", "Erupção", 9, "fire", false}, "elementalist", 21},
    {{"glacialGale", "Vendaval Glacial", 9, "ice", false}, "elementalist", 22},
    {{"wrathOfTheSkies", "Fúria dos Céus", 10, "lightning", false}, "elementalist", 23},
    {{"primordialEmber", "Brasa Primordial", 10, "ember", false}, "elementalist", 25},
    // Guerreiro (docs/SKILLS_WARRIOR.md, 2026-10-18): weapon skills (the weapon's own roll + bonus dice), two per tier T4 / T5
    {{"steelWhirlwind", "Redemoinho de Aço", 4, "", true}, "swordsman", 11},
    {{"guardBreak", "Quebra-Guarda", 4, "", true}, "swordsman", 13},
    {{"warCry", "Grito de Guerra", 5, "", false}, "swordsman", 15},
    {{"leapingStrike", "Salto Devastador", 5, "", true}, "swordsman", 17},
    // Kael (docs/SKILLS_VANGUARD.md, the user 2026-11-13): the Vanguarda's ten, two a tier of the Conjuração Média (T1-T5 open at 1, 4,
    // 7, 10, 13; the second of a tier a level later); the Mestre da Espada's and the Arauto da Guerra's ten each from 15 (T5 at 15, T6
    // at 16 / 17, T7 at 19 / 20, T8 at 22 / 23 and, Média having no T9 / T10, at 25 / 27). The prestige keeps the Vanguarda's.
    {{"measuredCut", "Corte Medido", 1, "", true}, "vanguard", 1},
    {{"longstepSlash", "Passo Longo", 1, "", true}, "vanguard", 2},
    {{"crossguard", "Guarda Cruzada", 2, "", true}, "vanguard", 4},
    {{"pommelCheck", "Golpe de Pomo", 2, "", true}, "vanguard", 5},
    {{"lowCut", "Corte Baixo", 3, "", true}, "vanguard", 7},
    {{"partingCut", "Corte de Saída", 3, "", true}, "vanguard", 8},
    {{"overheadHew", "Talho por Cima", 4, "", true}, "vanguard", 10},
    {{"steadyFooting", "Pé Firme", 4, "", true}, "vanguard", 11},
    {{"challenge", "Desafio", 5, "", true}, "vanguard", 13},
    {{"breakGuard", "Romper a Guarda", 5, "", true}, "vanguard", 14},
    {{"feint", "Finta", 5, "", true}, "swordmaster", 15},
    {{"riposte", "Riposta", 5, "", true}, "swordmaster", 15},
    {{"passingStep", "Passo de Passagem", 6, "", true}, "swordmaster", 16},
    {{"needlePoint", "Ponta de Agulha", 6, "", true}, "swordmaster", 17},
    {{"secondIntention", "Segunda Intenção", 7, "", true}, "swordmaster", 19},
    {{"readTheBlade", "Ler a Lâmina", 7, "", true}, "swordmaster", 20},
    {{"severTheRhythm", "Quebrar o Ritmo", 8, "", true}, "swordmaster", 22},
    {{"perfectCut", "Corte Perfeito", 8, "", true}, "swordmaster", 23},
    {{"deadMeasure", "Medida Mortal", 8, "", true}, "swordmaster", 25},
    {{"masterstroke", "Golpe de Mestre", 8, "", true}, "swordmaster", 27},
    {{"drivingCut", "Corte Impulsionado", 5, "", true}, "warbringer", 15},
    {{"wideCleave", "Talho Largo", 5, "", true}, "warbringer", 15},
    {{"sidecast", "Desvio Lateral", 6, "", true}, "warbringer", 16},
    {{"plantTheLine", "Firmar a Linha", 6, "", true}, "warbringer", 17},
    {{"shoulderThrough", "Ombrada", 7, "", true}, "warbringer", 19},
    {{"crushAgainstStone", "Esmagar na Pedra", 7, "", true}, "warbringer", 20},
    {{"splitTheRank", "Rachar a Fileira", 8, "", true}, "warbringer", 22},
    {{"reapTheFlanks", "Ceifar os Flancos", 8, "", true}, "warbringer", 23},
    {{"rollingAdvance", "Avanço Rolante", 8, "", true}, "warbringer", 25},
    {{"shatterTheLine", "Estilhaçar a Linha", 8, "", true}, "warbringer", 27},
    // Garam, the Guardião da Lua (docs/SKILLS_MOONWARDEN.md, the user 2026-11-13: "Moonwarden — Permanent Skills, T1–T10"): one
    // class from 1 to 30, one permanent skill a tier, on the casters' table (T1-T10 open at 1, 3, 6, 8, 11, 13, 16, 18, 21, 23)
    {{"steadyStrike", "Golpe Firme", 1, "", true}, "moonwarden", 1},
    {{"digIn", "Firmar o Pé", 2, "", true}, "moonwarden", 3},
    {{"flankStep", "Passo de Flanco", 3, "", true}, "moonwarden", 6},
    {{"closeRanks", "Cerrar Fileiras", 4, "", true}, "moonwarden", 8},
    {{"breakStride", "Quebrar o Passo", 5, "", true}, "moonwarden", 11},
    {{"watchTheGap", "Vigiar a Brecha", 6, "", true}, "moonwarden", 13},
    {{"followThrough", "Golpe Seguido", 7, "", true}, "moonwarden", 16},
    {{"pullClear", "Puxar para Longe", 8, "", true}, "moonwarden", 18},
    {{"takeTheWeight", "Assumir o Peso", 9, "", true}, "moonwarden", 21},
    {{"reckoning", "Acerto de Contas", 10, "", true}, "moonwarden", 23},
    // ... and his forms (world/HeroForms.h; the user, 2026-11-28: "can we make him switch mid battle ... the transformation sequence could
    // be the loading sequence too"): Transformar, from the form he is in to the other one he may choose; no tier use (tierRemaining),
    // locked when the moon forced his form
    {{"shiftForm", "Transformar", 1, "", true}, "moonwarden", 1, "Garam"},
    // Arqueiro (docs/SKILLS_ARCHER.md, 2026-10-18): bow skills (the bow's own roll + bonus dice), the second of T1 / T3, two of T4 / T5
    {{"venomArrow", "MILF's Magic Arrow", 1, "", true}, "archer", 2},  // the user's name (2026-10-21, a gag), both languages
    {{"arrowRain", "Chuva de Flechas", 3, "", true}, "archer", 7},
    {{"explosiveArrow", "Flecha Explosiva", 4, "", true}, "archer", 10},
    {{"cripplingShot", "Tiro Paralisante", 4, "", true}, "archer", 12},
    {{"arrowStorm", "Tempestade de Flechas", 5, "", true}, "archer", 13},
    {{"deathShot", "Tiro Mortal", 5, "", true}, "archer", 15},
    // Lanceiro (docs/SKILLS_LANCER.md, 2026-10-18; Aldric, class `aldric`): lance skills that move the board (the lance's own
    // roll + bonus dice), two of T4 / T5, one of T1-T3; the Sentinela and the Templário keep them
    {{"spearToss", "Arremesso", 1, "", true}, "aldric", 2},
    {{"hookPull", "Gancho", 2, "", true}, "aldric", 4},
    {{"poleVault", "Salto de Vara", 3, "", true}, "aldric", 8},
    {{"disarm", "Desarmar", 4, "", true}, "aldric", 11},
    {{"swapPost", "Troca de Posto", 4, "", true}, "aldric", 13},
    {{"impaleDrag", "Empalar e Arrastar", 5, "", true}, "aldric", 15},
    {{"sentinelVigil", "Vigília da Sentinela", 5, "", false}, "aldric", 17},
    // ... and the Vigília's own thrust (never learned: the stance plays it when an enemy attacks)
    {{"sentinelStrike", "Estocada da Sentinela", 5, "", true}, "", 99},
    // Curandeiro (docs/SKILLS_HEALER.md, 2026-10-20; Salazar, class `salazar`): the second spell of T4 and both of T5, holy; the
    // Clérigo and the Bispo keep them. The field spells (Consagrar Acampamento, Prece do Caminho) live in world/FieldSpells.
    {{"circleOfHealing", "Círculo de Cura", 4, "holy", false}, "healer", 9},
    {{"resurrection", "Ressurreição", 5, "holy", false}, "healer", 12},
    {{"judgment", "Julgamento", 5, "holy", false}, "healer", 14},
    // Conjurador: combat spells open with their tier (1 / 3 / 6 / 8 / 11); their existing scaling tracks keep their dates.
    // The Arcanista and the Necromante keep them. The field spells (Marcar Runa, Retornar) live in world/FieldSpells.
    // Detonar Invocação is T5; Reflexo Arcano is T3 and Imagem Espelhada T2, both for every Conjurador (the user, 2026-10-25).
    {{"placeSwap", "Troca de Lugar", 1, "", false}, "conjurer", 1},
    {{"arcaneReflection", "Reflexo Arcano", 3, "arcane", false}, "conjurer", 6},
    {{"mirrorImage", "Imagem Espelhada", 2, "", false}, "conjurer", 3},
    {{"detonateSummon", "Detonar Invocação", 5, "arcane", false}, "conjurer", 11},
    {{"sacrificeBond", "Elo de Sacrifício", 5, "", false}, "conjurer", 11},
    {{"nightmare", "Pesadelo", 4, "arcane", false}, "conjurer", 8},
    {{"boneLance", "Lança de Ossos", 6, "darkness", false}, "necromancer", 15},  // the Necromante's T6 (the user, 2026-10-20)
    // Força Fantasmagórica II (the user, 2026-11-25: "phantasmal force II as a necro Tier 6 spell ... with new improved stats that match
    // the level its gained"): the illusion that wounds a foe in sight, at T6 strength; drawn with Força Fantasmagórica 02's effect
    // (vfx/ArcaneFx Phantasmal: the two sigils, the energy closing round the body and folding in on it)
    {{"phantasmalForce2", "Força Fantasmagórica II", 6, "arcane", false}, "necromancer", 15},
    // Chuva de Brasas (the user, 2026-11-27: "uma nova magia tier 7 de Ember para sorcerer e Necro"): the Arcanista's and the Necromante's T7,
    // at 16 (T7 opens); the Necromante's in grantClassSpells. Embers thrown to the sky rain on the aimed area: the foes in it take Brasa
    // damage and the ground stays in embers (zone `burning`, ember). Drawn by vfx/EmberFx (rain): sparks, glowing threads, soot, no flames
    {{"emberRain", "Chuva de Brasas", 7, "ember", false}, "sorcerer", 16},
    // The T9 of Brasa, one version each (the user, 2026-11-27: "crie mais uma tier 9 onde o Necro e o Sorcerer ganham uma versão diferente,
    // a do Necro faz ele sacrificar pontos de vida para ter um beneficio superior a do Sorcerer que é mais balanceada e não custa vida"),
    // at 21 (T9 opens). Lança de Brasa, the Arcanista's: one lance of embers at a foe in sight. Brasa de Sangue, the Necromante's: he
    // burns a share of his own max HP (never his last point; not enough HP = no cast) into a heavier lance that reaches further.
    // Drawn by vfx/EmberFx (lance): sparks, glowing threads, soot, no flames
    {{"emberLance", "Lança de Brasa", 9, "ember", false}, "sorcerer", 21},
    {{"bloodEmber", "Brasa de Sangue", 9, "ember", false}, "necromancer", 21},
    // The enemies' Brasa (the user, 2026-11-27: "make a weaker tier 3, moderate tier 6 and a scary badass tier 9 ember spells for the
    // enemies"): never learned by a class; a monster carries one in its class's spellList and casts it from its uses of that tier
    // (content/ember-classes.json "spells"), the AI's ember casters (aiSpell). Fixed numbers, no track: the caster's MAG carries them.
    // Fagulha: one spark at a foe. Estouro de Brasa: a spark lobbed at a hex that bursts over radius 1, the ground left in embers.
    // Cataclismo de Brasa: the embers of the whole area rise into a red star over it, which falls and bursts twice over radius 2,
    // the ground left in embers. Foes of the caster only. Drawn by vfx/EmberFx (streak / burst / cataclysm)
    {{"emberSpit", "Fagulha", 3, "ember", false}, "", 99},
    {{"emberBurst", "Estouro de Brasa", 6, "ember", false}, "", 99},
    {{"emberCataclysm", "Cataclismo de Brasa", 9, "ember", false}, "", 99},
    // the Arcanista's T8 summon (the user, 2026-10-27), beside the Necromante's Cão Zumbi (T8 since the same day, grantClassSpells)
    {{"summonSwampDeer", "Cervo Azul do Pântano", 8, "", false}, "sorcerer", 20},
    // Telesm, the shell defender (the user: "a new defender familiar, T2 for Selene, T3 for the others", docs/SKILLS_CONJURER.md): every
    // Conjurador at 6 (T3); Selene from 3 as her T2 (grantClassSpells, unitTierOf)
    {{"summonTelesm", "Invocar Telesm", 3, "", false}, "conjurer", 6},
    // the Hipóstase, the ultimate summon of Ember I (the user, 2026-11-12): the Arcanista's and the Necromante's T10, at 23 (T10 opens);
    // the Necromante's in grantClassSpells
    {{"summonHypostasis", "Invocar Hipóstase", 10, "", false}, "sorcerer", 23},
    {{"empowerSummons", "Fortalecer Invocações", 4, "", false}, "conjurer", 8},
    // Mago Negro (docs/SKILLS_MAGE.md, 2026-10-21; Voss, class `mage` / `voss`): the Bruxo and the Elementalista keep them
    {{"cloudOfDaggers", "Nuvem de Adagas", 4, "arcane", false}, "mage", 8},
    {{"dispelMagic", "Dissipar Magia", 3, "arcane", false}, "mage", 6},
    {{"globeOfInvulnerability", "Globo de Invulnerabilidade", 5, "arcane", false}, "mage", 11},
    // ... and the cloud's own dagger (never learned: the cloud throws it at whoever comes at its caster)
    {{"daggerStrike", "Adaga", 4, "arcane", false}, "", 99},
    // Cruzado (docs/SKILLS_CRUSADER.md, 2026-10-25; young Salazar's class, level 10 at most): T1 at 1, T2 at 4, T3 at 7, beside the
    // Bênção (T1) and the Cleave (T2) it takes from the Curandeiro and the Guerreiro (grantClassSpells); never a shield
    {{"holyStrike", "Golpe Consagrado", 1, "holy", true}, "crusader", 1},
    {{"holyTouch", "Toque Sagrado", 2, "", false}, "crusader", 4},
    {{"crusaderOath", "Juramento", 3, "", false}, "crusader", 7},
    {{"crusaderMantle", "Manto do Cruzado", 3, "holy", false}, "crusader", 7},
    // Selene's own (the user, 2026-10-26): Lâmina Arcana, her T1, no other Conjurador learns it
    {{"arcaneBlade", "Lâmina Arcana", 1, "arcane", true}, "conjurer", 1, "Selene"},
    // ... and its mark going off (never learned: the marked foe walks)
    {{"arcaneMarkBurst", "Marca Arcana", 1, "arcane", false}, "", 99},
    // The basic Familiar and the old Titan/Numen keep exclusive spells from their own charge pool.
    {{"witchStitch", "Costura da Bruxa", 0, "arcane", false}, "familiar", 1},
    {{"burialWeight", "Peso Sepulcral", 0, "arcane", false}, "familiar3", 15},
    {{"abyssalSwap", "Permuta Abissal", 0, "arcane", false}, "familiar2", 5},
    {{"arcaneBanquet", "Banquete Arcano", 0, "arcane", false}, "familiar2", 5},
};
// The base class a promotion keeps the skills of (the Guerreiro's go on into the Paladino and the Cavaleiro Pesado, the
// Arqueiro's into the Patrulheiro and the Assassino, the Lanceiro's into the Sentinela and the Templário).
const char* emberClassFamily(const std::string& classId) {
  if (classId == "paladin" || classId == "heavyKnight") return "swordsman";
  if (classId == "swordmaster" || classId == "warbringer") return "vanguard";  // Kael's prestige keeps the Vanguarda's techniques
  // Neera's own class id in most battle files is "neera" (an archer with her sprite; "archer" in a few older exports)
  if (classId == "ranger" || classId == "assassin" || classId == "neera") return "archer";
  if (classId == "sentinel" || classId == "templar" || classId == "lancer") return "aldric";
  // Salazar's own class id is "salazar" (a healer with his sprite); the Clérigo and the Bispo are the healer's promotions
  if (classId == "salazar" || classId == "cleric" || classId == "bishop" || classId == "priest") return "healer";
  if (classId == "sorcerer" || classId == "necromancer") return "conjurer";
  // Voss's own class id is "voss" in most battle files ("mage" in a few); the Bruxo and the Elementalista are the Mago Negro's promotions
  if (classId == "voss" || classId == "warlock" || classId == "elementalist") return "mage";
  return classId.c_str();
}
// The spells and skills whose hit is an arrow or a bolt from a bow (the Nuvem de Adagas intercepts them).
bool arrowKind(const std::string& kind) {
  return kind == "longShot" || kind == "piercing" || kind == "bloodyShot" || kind == "multiShot" || kind == "venomArrow" || kind == "explosiveArrow" ||
         kind == "cripplingShot" || kind == "deathShot";
}
// The Conjurador's spells (docs/SKILLS_CONJURER.md).
bool conjurerKind(const std::string& kind) {
  return kind == "placeSwap" || kind == "boneLance" || kind == "arcaneReflection" || kind == "mirrorImage" || kind == "detonateSummon" || kind == "sacrificeBond" ||
         kind == "nightmare" || kind == "empowerSummons";
}
// The living summons of a unit (its familiars, its Cão Zumbi), in the battle's order.
std::vector<size_t> summonsOf(const Battle& b, size_t owner) {
  std::vector<size_t> out;
  const std::string& id = b.units()[owner].id;
  for (size_t i = 0; i < b.units().size(); ++i)
    if (b.units()[i].alive && b.units()[i].summoned && b.units()[i].summonerId == id) out.push_back(i);
  return out;
}
// The Cruzado's (docs/SKILLS_CRUSADER.md).
bool crusaderKind(const std::string& kind) {
  return kind == "holyStrike" || kind == "holyTouch" || kind == "crusaderOath" || kind == "crusaderMantle";
}
// The Curandeiro's spells (docs/SKILLS_HEALER.md): a group heal over an area, a fallen ally raised, holy judgment over an area.
bool healerKind(const std::string& kind) { return kind == "circleOfHealing" || kind == "resurrection" || kind == "judgment"; }
// The Lanceiro's skills (docs/SKILLS_LANCER.md).
bool lancerKind(const std::string& kind) {
  return kind == "spearToss" || kind == "hookPull" || kind == "poleVault" || kind == "disarm" || kind == "swapPost" || kind == "impaleDrag" ||
         kind == "sentinelVigil" || kind == "sentinelStrike";
}
// The Arqueiro's shots aimed at one foe within the bow's reach (+ the skill's extra hexes), with a clear line of fire.
bool archerShot(const std::string& kind) {
  return kind == "venomArrow" || kind == "explosiveArrow" || kind == "cripplingShot" || kind == "deathShot";
}
// ... and its volleys over an area (no line of fire: the arrows come down from above).
bool archerVolley(const std::string& kind) { return kind == "arrowRain" || kind == "arrowStorm"; }
const EmberSpell* emberSpell(const std::string& kind) {
  for (const EmberSpell& s : kEmberSpells)
    if (kind == s.data.kind) return &s;
  return nullptr;
}
const SpellData* spellData(const std::string& kind) {
  for (const SpellData& s : kSpells)
    if (kind == s.kind) return &s;
  if (const EmberSpell* e = emberSpell(kind)) return &e->data;
  return nullptr;
}
int spellTierOf(const std::string& kind) {
  const SpellData* s = spellData(kind);
  return s ? s->tier : 0;
}
// Ours (the user, 2026-10-18: "faça a investida de touro ficar como T3 e dê um boost no dano"): a hero's Investida Touro is a
// tier-3 skill (Ember: tier 1); an enemy's (the Ox's three charges) keeps Ember's tier 1. Off in the Cooker's checks.
bool bullRushTier3() { return progressionEnabled(); }
int unitTierOf(const BattleUnit& u, const std::string& kind) {
  if (kind == "bullRush" && u.side == "player" && bullRushTier3()) return 3;
  if (kind == "summonFamiliar3" && progressionEnabled()) return 6;  // Numen (the old Familiar Titã): the Arcanista's and the Necromante's T6 (the user, 2026-10-27)
  if (kind == "summonZombieDog" && progressionEnabled()) return 8;  // the Necromante's Cão Zumbi: T8 (the user, 2026-10-27)
  if (kind == "summonTelesm" && u.name == "Selene") return 2;  // her T2, everyone else's T3
  return spellTierOf(kind);
}
bool weaponAbility(const std::string& kind) {
  const SpellData* s = spellData(kind);
  return s && s->weaponAbility;
}

constexpr int kLongShotRange = 7;  // LONG_SHOT.range
struct Dice {
  int dice = 0, faces = 0;
};
Dice longShotPower(int level);
Dice longShotPowerE2(int level) {
  if (level >= 14) return {2, 12};
  if (level >= 12) return {2, 10};
  if (level >= 9) return {2, 8};
  if (level >= 7) return {2, 6};
  if (level >= 5) return {1, 12};
  if (level >= 3) return {1, 10};
  if (level >= 2) return {2, 4};
  return {1, 8};
}
constexpr int kMissileRange = 5, kMissileDice = 1, kMissileFaces = 4, kMissileBonus = 0;  // MAGIC_MISSILE
constexpr double kMissileMul = 1.15;
// Based on AD&D 2e's Magic Missile, not a copy: one missile, then more on its track (kSpellTracks), five at the end.
int magicMissileCount(int level);
double missileMul(int level);
double piercingMul(int level) { return level >= 13 ? 2.5 : level >= 10 ? 2.25 : level >= 6 ? 2 : 1.5; }
constexpr double kThrustArmorIgnore = 0.2;  // PIERCING_THRUST.armorIgnore
Dice doubleStrikePower(int level);
Dice doubleStrikePowerE2(int level) {
  if (level >= 14) return {2, 8};
  if (level >= 13) return {2, 6};
  if (level >= 11) return {1, 12};
  if (level >= 9) return {1, 10};
  if (level >= 7) return {2, 4};
  if (level >= 5) return {1, 8};
  if (level >= 3) return {1, 6};
  if (level >= 2) return {1, 4};
  return {0, 0};
}
// LIGHTNING / SHOCK
constexpr int kLightningRange = 5, kLightningDice = 2, kLightningFaces = 8, kLightningBonus = 0;
// AD&D 2e Lightning Bolt gains dice with the caster's level: here on its track (kSpellTracks).
int lightningDice(int level);
double lightningMul(int level);
constexpr double kLightningMul = 2.0;
constexpr BattleUnit::Echo kLightningEcho{1, 12, 2, 0};
// Blaze (the user, 2026-11-28: "uma nova magia de fogo para monstros mais fraca chamada Blaze com um efeito visual modesto ... equivalente
// a tier 1"): one foe in reach and in sight, a small ball of fire; weaker than Ignite (one foe, never an area), as strong as a tier-1 bolt.
constexpr int kBlazeRange = 5, kBlazeDice = 1, kBlazeFaces = 8, kBlazeBonus = 0;
constexpr double kBlazeMul = 1.0;
constexpr int kShockRange = 5, kShockDice = 1, kShockFaces = 6, kShockBonus = 0;
constexpr double kShockMul = 0.67;
constexpr BattleUnit::Echo kShockEcho{1, 4, 0, 0};
// FROST (frost.ts)
struct FrostPower {
  int length, dice, faces;
  double mul;
};
FrostPower frostPower(int level);
// CURES: rollCure = floor(floor(MAG / 2) * mul + dice)
struct CureData {
  const char* kind;
  int dice, faces, bonus;
  double mul;
  int range;
};
constexpr CureData kCures[] = {
    {"cureMinor", 1, 6, 0, 1.0, 2},
    {"cureWounds", 2, 6, 0, 1.6, 3},
    {"cureLight", 1, 8, 0, 1.2, 1},
};
const CureData* cureData(const std::string& kind) {
  for (const CureData& c : kCures)
    if (kind == c.kind) return &c;
  return nullptr;
}
constexpr int kCureDiseaseRange = 2;  // CURE_DISEASE.range
// DISEASE
constexpr double kDiseaseBiteChance = 0.2, kDiseaseZombieChance = 0.3, kDiseasePenalty = 0.1;
// CREATE_FOOD_AND_WATER, createFoodAndWaterPower (hunger.ts INN_FULLNESS 120 from level 10)
constexpr int kFoodRadius = 2;
constexpr double kInnFullness = 120;
struct FoodPower {
  int dice, faces, bonus;
  double fullness;
};
FoodPower foodPower(int level) {
  const double full = level >= 10 ? kInnFullness : 100;
  if (level >= 15) return {2, 4, 2, full};
  if (level >= 13) return {1, 6, 2, full};
  if (level >= 11) return {1, 6, 1, full};
  if (level >= 9) return {1, 4, 1, full};
  if (level >= 7) return {1, 4, 0, full};
  if (level >= 5) return {1, 3, 0, full};
  if (level >= 3) return {1, 2, 0, full};
  return {0, 0, 0, full};
}
double fullnessOf(const BattleUnit& u) { return u.fullness ? std::max(0.0, std::min(120.0, *u.fullness)) : 100; }  // hunger.ts fullness
// POTIONS
struct PotionData {
  const char* id;
  const char* name;
  const char* enName;
  int dice, faces, bonus;
  char effect;  // 'h' heal, 'd' disease, 'm' mana
  int manaRestore;
};
constexpr PotionData kPotions[] = {
    {"weak", "Poção Fraca", "Minor Healing Potion", 1, 8, 2, 'h', 0},
    {"mid", "Poção Média", "Medium Healing Potion", 2, 8, 4, 'h', 0},
    {"potent", "Poção De Cura Potente", "Potent Healing Potion", 2, 12, 6, 'h', 0},
    {"disease", "Poção De Curar Doenças", "Cure Disease Potion", 0, 0, 0, 'd', 0},
    {"manaSmall", "Poção De Mana Pequena", "Small Mana Potion", 0, 0, 0, 'm', 1},
    {"manaMid", "Poção De Mana Média", "Medium Mana Potion", 0, 0, 0, 'm', 2},
    {"manaLarge", "Poção De Mana Grande", "Large Mana Potion", 0, 0, 0, 'm', 3},
};
const PotionData* potionData(const std::string& id) {
  for (const PotionData& p : kPotions)
    if (id == p.id) return &p;
  return nullptr;
}
// Ember poisonTiers (overworld.json tables.poisonTiers): the tick's dice and the resistance penalty, by tier.
struct PoisonTier {
  const char* id;
  const char* name;
  const char* enName;
  int dice, faces, penalty;
  int rank;
};
constexpr PoisonTier kPoisonTiers[] = {
    {"lesser", "Veneno Menor", "Lesser Poison", 1, 4, 0, 1},
    {"poison", "Veneno", "Poison", 1, 10, 10, 2},
    {"greater", "Veneno Maior", "Greater Poison", 1, 10, 20, 3},
    {"deadly", "Veneno Mortal", "Deadly Poison", 2, 8, 40, 4},
    {"lethal", "Veneno Letal", "Lethal Poison", 3, 6, 50, 5},
};
const PoisonTier* poisonTier(const std::string& id) {
  for (const PoisonTier& t : kPoisonTiers)
    if (id == t.id) return &t;
  return nullptr;
}

// --- Each spell's own scaling (the user, 2026-10-20: "refazer todas as magias uma por uma com sentido real baseado no Advanced
// Dungeons & Dragons second edition", based on, never copied; "cada nível é uma pequena melhoria, apenas uma pequena"; "são 15 níveis
// de escalonamento"). A spell is learned on its tier's first level for the class; each of the 14 levels after it brings one small
// improvement (a hex of reach, a ring of area, a die, a missile, a little more weight on MAG ...), never two on one level. Ember
// Ashes I stops at level 30 (kMaxLevel); a spell learned after 16 keeps scaling past it in Ember Ashes II (cap 60): nothing here
// stops at 30. The reach never passes 13 hexes (12, the party's sight, until the user, 2026-11-03: "max range for spells should be
// increased to 13"); an area starts as 3 hexes (a size-3 body) and grows a ring at a time (the Veneno Cáustico the most, four; the
// Bola de Fogo three). Off in the Cooker's checks. Docs: docs/SPELLS_SCALING.md. ---
constexpr int kReachCap = 13;
struct SpellTrack {
  const char* kind;
  int learn;          // scaling anchor; class learning can be earlier while these improvement dates stay fixed
  const char* steps;  // 14 tokens, one per level after `learn`: a letter and the step ("r1" = +1 hex of reach), "-" = none
};
// TRACKS-BEGIN (written by tools/scripts/spells/tracks.py; the level each token lands on = learn + its place, 1 to 14)
constexpr SpellTrack kSpellTracks[] = {
    {"magicMissile", 1, "r1 m0.05 c1 r1 m0.05 r1 r2 c1 r1 m0.05 r1 c1 m0.05 r1"},
    {"lightning", 3, "r1 m0.1 d1 r1 m0.1 r1 r2 d1 r1 m0.1 r1 d1 m0.1 r1"},
    {"frost", 5, "l1 m0.05 d1 l1 m0.05 l1 d1 m0.05 l1 m0.05 l1 d1 m0.05 l1"},
    {"poisonBreath", 3, "m0.04 l1 m0.04 d1 m0.04 f2 m0.04 m0.04 l1 m0.04 d1 m0.04 f2 m0.04"},
    {"fireball", 6, "r1 d1 a1 r1 d1 r1 - r2 r1 d1 r1 a1 d1 r1"},
    {"ignite", 3, "m0.05 r1 d1 m0.05 r1 d1 m0.05 m0.05 r1 d1 m0.05 r1 d1 m0.05"},
    {"causticVenom", 11, "r1 a1 m0.1 d1 r1 r2 - a1 m0.1 r1 d1 a1 m0.1 r1"},
    {"lightningTier3", 15, "m0.1 r1 d1 m0.1 r1 m0.1 r2 d1 m0.1 r1 m0.1 d1 r1 m0.1"},
    {"cureMinor", 1, "m0.05 r1 d1 m0.05 m0.05 r1 d1 m0.05 r1 m0.05 m0.05 d1 r1 m0.05"},
    {"bless", 3, "p1 t1 p1 t1 p1 a1 - p1 t1 p1 t1 p1 t1 p1"},
    {"cureWounds", 3, "m0.05 d1 m0.05 m0.05 r1 m0.05 d1 m0.05 m0.05 m0.05 r1 m0.05 d1 m0.05"},
    {"burningHands", 5, "m0.05 d1 m0.05 l1 f2 m0.05 d1 m0.05 m0.05 l1 f2 m0.05 d1 m0.05"},
    {"turnUndead", 6, "d1 a1 m0.175 d1 a1 m0.175 - d1 a1 m0.175 d1 a1 m0.175 d1"},
    {"cureDisease", 6, "- - - r1 - - - - - - r1 - - -"},
    {"divineBolt", 8, "r1 d1 m0.1 r1 r2 a1 - r1 d1 m0.1 r1 d1 m0.1 r1"},
    {"circleOfHealing", 9, "r1 d1 m0.1 r1 a1 r1 - d1 m0.1 r1 r1 d1 m0.1 r1"},
    {"resurrection", 12, "m0.1 r1 d1 m0.1 m0.1 f2 r1 m0.1 d1 m0.1 m0.1 r1 d1 m0.1"},
    {"judgment", 14, "r1 m0.15 d1 a1 r1 m0.15 - d1 T0.25 r1 m0.15 d1 r1 m0.15"},
    {"cureLight", 11, "m0.05 d1 m0.05 m0.05 r1 m0.05 d1 m0.05 m0.05 m0.05 r1 m0.05 d1 m0.05"},
    {"auraOfProtection", 15, "p2 t1 p2 p2 t1 p2 - a1 p2 t1 p2 p2 t1 p2"},
    {"intimidatingPresence", 15, "p2 t1 p2 p2 p2 a1 - p2 t1 p2 p2 p2 t1 p2"},
    {"divineWrath", 18, "r1 d1 r1 d1 r1 r2 r1 d1 f2 r1 d1 r1 d1 r1"},
    {"summonFamiliar", 1, "- r1 - r1 - r1 - - r1 - r1 - r1 -"},
    {"phantasmalForce", 2, "r1 f2 d1 m0.1 r1 f2 r1 r2 f2 r1 d1 m0.1 f2 r1"},
    {"webOfDreams", 3, "x5 r1 x5 r2 x5 r1 - x5 a1 x5 r1 x5 r1 x5"},
    {"summonFamiliar2", 3, "- r1 - r1 - r1 - - r1 - r1 - r1 -"},
    {"placeSwap", 3, "- r1 - - - r1 - - r1 - - - r1 -"},
    {"arcaneReflection", 5, "p10 t1 Z1 p10 t1 x10 p10 x10 t1 x10 p10 t1 x10 p10"},
    {"summonFamiliar4", 6, "- r1 - r1 - r1 - - r1 - r1 - r1 -"},
    {"mirrorImage", 7, "p3 r1 R1 c1 p3 r1 R1 p3 r1 p3 c1 R1 r1 p3"},
    {"detonateSummon", 9, "m0.12 r1 d1 m0.12 r1 a1 - m0.12 d1 r1 m0.12 d1 r1 m0.12"},
    {"summonFamiliar3", 15, "- r1 - r1 - r1 - - r1 - r1 - r1 -"},
    {"sacrificeBond", 11, "p-3 p-3 p-3 p-3 p-3 p-3 p-3 p-3 p-3 p-3 p-3 p-3 p-3 p-3"},
    {"nightmare", 13, "r1 d1 m0.15 r1 r2 a1 - r1 p10 t1 r1 d1 m0.15 r1"},
    {"summonZombieDog", 20, "- r1 - r1 - r1 - - r1 - r1 - r1 -"},
    {"summonSwampDeer", 20, "- r1 - r1 - r1 - - r1 - r1 - r1 -"},
    {"summonTelesm", 6, "- r1 - r1 - r1 - - r1 - r1 - r1 -"},
    {"summonHypostasis", 23, "- r1 - r1 - r1 - - r1 - r1 - r1 -"},
    {"empowerSummons", 15, "p1 p1 p1 R1 p1 p1 p1 p1 p1 p1 R1 p1 p1 p1"},
    {"boneLance", 15, "m0.1 l1 d1 f2 Z1 m0.1 t1 p10 m0.1 l1 d1 f2 p10 m0.1"},
    {"phantasmalForce2", 15, "r1 m0.05 d1 r1 m0.05 f2 r1 m0.05 d1 r1 m0.05 f2 r1 m0.05"},
    {"emberRain", 16, "r1 m0.1 a1 r1 d1 R1 - r1 m0.1 h1 r1 f2 m0.1 r1"},
    {"iceShard", 1, "r1 m0.05 d1 r1 m0.05 f2 r1 m0.05 p5 r1 m0.05 f2 r1 m0.05"},
    {"iceShackle", 6, "r1 m0.05 d1 r1 m0.05 f2 t1 m0.05 r1 d1 m0.05 f2 r1 m0.05"},
    {"hail", 11, "r1 m0.1 a1 r1 d1 p5 - r1 m0.1 f2 r1 p5 m0.1 r1"},
    {"shatter", 17, "r1 m0.05 d1 r1 m0.05 f2 r1 m0.05 d1 r1 m0.05 f2 r1 m0.05"},
    {"iceAge", 25, "r1 m0.1 a1 d1 r1 a1 - m0.1 r1 f2 m0.1 d1 r1 m0.1"},
    {"geyser", 3, "r1 m0.05 d1 r1 m0.05 f2 r1 m0.05 d1 r1 m0.05 f2 r1 m0.05"},
    {"waterPrison", 8, "r1 m0.05 d1 p5 m0.05 r1 f2 m0.05 t1 r1 d1 p5 m0.05 r1"},
    {"deluge", 16, "r1 m0.1 a1 r1 d1 m0.1 - r1 f2 m0.1 r1 P1 m0.1 r1"},
    {"maelstrom", 18, "m0.05 r1 m0.05 a1 r1 p5 - d1 m0.05 r1 f2 p5 r1 m0.05"},
    {"tsunami", 23, "m0.05 l1 m0.05 f2 m0.05 d1 m0.05 l1 P1 m0.05 f2 m0.05 l1 m0.05"},
    {"emberLance", 21, "r1 m0.1 d1 r1 m0.1 f2 r1 m0.1 d1 r1 m0.1 f2 r1 m0.1"},
    {"bloodEmber", 21, "r1 m0.1 d1 r1 m0.1 f2 r1 m0.1 d1 r1 m0.1 f2 r1 m0.1"},
    {"arcaneBlade", 1, "r1 - - r1 - - r1 - - r1 - r1 - -"},
    {"markOfRuin", 15, "r1 p5 m0.05 r1 t1 d1 r1 p5 m0.05 f2 r1 p5 m0.05 r1"},
    {"creepingPlague", 15, "r1 m0.05 d1 r1 m0.05 v1 r1 s1 f2 m0.05 r1 d1 m0.05 r1"},
    {"lifeDrain", 16, "m0.05 r1 m0.05 f2 p25 m0.05 m0.05 d1 m0.05 r1 f2 m0.05 p25 m0.05"},
    {"shroudOfShadows", 17, "r1 p5 R1 r1 r2 a1 - r1 p5 k1 r1 R1 p5 r1"},
    {"hemorrhage", 18, "m0.05 r1 m0.05 k1 r1 m0.05 K2 u1 m0.05 r1 d1 m0.05 r1 m0.05"},
    {"profaneSilence", 19, "r1 m0.05 t1 a1 r1 m0.05 - d1 f2 r1 m0.05 t1 r1 m0.05"},
    {"blackPestilence", 21, "m0.05 r1 d1 f2 m0.05 a1 - m0.05 v1 m0.05 r1 d1 f2 m0.05"},
    {"curseOfDecay", 22, "m0.05 r1 p10 T0.1 m0.05 t1 d1 k1 K2 m0.05 r1 p10 T0.1 m0.05"},
    {"soulHarvest", 23, "r1 m0.1 p2 r1 r2 a1 - r1 d1 f2 r1 m0.1 p2 r1"},
    {"devouringVoid", 25, "r1 m0.05 p5 s5 r1 m0.05 d1 f2 r1 m0.05 p5 s5 r1 m0.05"},
    {"pillarOfFlame", 15, "r1 m0.1 a1 r1 d1 R1 - r1 m0.1 h1 r1 f2 m0.1 r1"},
    {"iceLance", 15, "m0.05 r1 p25 m0.05 r1 r2 m0.05 d1 f2 r1 m0.05 p25 r1 m0.05"},
    {"tidalWave", 15, "m0.05 l1 m0.05 d1 f2 m0.05 P1 m0.05 l1 d1 m0.05 f2 m0.05 m0.05"},
    {"thunderstorm", 16, "r1 m0.1 r2 r1 a1 d1 - r1 m0.1 k1 r1 b2 m0.1 r1"},
    {"meteor", 17, "r1 m0.1 M0.2 r2 a1 d1 - r1 m0.1 g1 f2 M0.2 r1 m0.1"},
    {"absoluteZero", 18, "m0.05 r1 m0.05 a1 r1 m0.05 - d1 m0.05 r1 f2 m0.05 r1 m0.05"},
    {"chainLightning", 19, "r1 m0.05 j1 e-0.025 r1 r2 m0.05 d1 l1 r1 j1 e-0.025 m0.05 r1"},
    {"eruption", 21, "m0.05 R1 m0.05 a1 d1 m0.05 - h1 m0.05 f2 H2 m0.05 R1 m0.05"},
    {"glacialGale", 22, "m0.05 l1 m0.05 f2 m0.05 d1 m0.05 l1 P1 m0.05 f2 m0.05 l1 m0.05"},
    {"wrathOfTheSkies", 23, "m0.1 b1 r1 r2 m0.1 b1 r1 c1 d1 m0.1 b1 r1 m0.1 b1"},
    {"primordialEmber", 25, "r1 m0.1 a1 d1 h1 R1 - r1 m0.1 f2 H2 b1 r1 m0.1"},
    {"longShot", 1, "r1 b1 d1 f2 r1 b1 r2 d1 r1 b1 f2 d1 r1 b1"},
    {"venomArrow", 2, "r1 v1 m0.05 d1 f2 r1 v1 m0.05 r1 d1 f2 v1 m0.05 r1"},
    {"bloodyShot", 5, "m0.15 r1 m0.15 r1 r2 m0.15 r1 k1 m0.15 K2 r1 m0.15 r1 m0.15"},
    {"multiShot", 7, "r1 f2 d1 r1 f2 r2 r1 d1 c1 f2 r1 d1 f2 r1"},
    {"arrowRain", 7, "r1 m0.05 r2 r1 m0.05 a1 - r1 d1 m0.05 r1 f2 m0.05 r1"},
    {"explosiveArrow", 10, "r1 m0.15 p5 d1 f2 r1 m0.15 p5 r1 d1 f2 m0.15 p5 r1"},
    {"cripplingShot", 12, "p5 r1 m0.1 p5 r1 d1 p5 m0.1 t1 r1 p5 m0.1 r1 p5"},
    {"arrowStorm", 13, "r1 m0.1 f2 r2 r1 m0.1 - a1 d1 r1 m0.1 f2 r1 m0.1"},
    {"deathShot", 15, "r1 m0.15 p2 f2 r1 m0.15 p2 d1 r1 m0.15 f2 p2 r1 m0.15"},
    {"minorVenom", 8, "- - r1 - - - - a1 - - - r1 - -"},
    {"doubleStrike", 1, "m0.05 m0.05 d1 m0.05 f2 m0.05 m0.05 Z1 m0.05 m0.05 d1 m0.05 f2 m0.05"},
    {"provoke", 3, "r1 p10 r1 p10 Z1 r1 - p10 r1 p10 r1 p10 r1 p10"},
    {"cleave", 4, "m0.05 m0.05 f2 m0.05 m0.05 d1 m0.05 m0.05 Z1 m0.05 m0.05 f2 m0.05 m0.05"},
    {"swipe", 4, "m0.05 m0.05 f2 m0.05 m0.05 d1 m0.05 m0.05 Z1 m0.05 m0.05 f2 m0.05 m0.05"},
    {"shieldBash", 4, "m0.05 f2 m0.05 d1 m0.05 f2 t1 m0.05 Z1 m0.05 f2 m0.05 f2 m0.05"},
    {"bullRush", 8, "m0.05 r1 f2 K2 m0.05 d1 k1 m0.05 Z1 m0.05 r1 f2 K2 m0.05"},
    {"executionerStrike", 8, "M0.15 m0.05 f2 p5 M0.15 d1 M0.15 m0.05 Z1 M0.15 f2 p5 m0.05 M0.15"},
    {"steelWhirlwind", 11, "m0.05 m0.05 d1 m0.05 f2 m0.05 m0.05 Z1 m0.05 m0.05 d1 m0.05 f2 m0.05"},
    {"guardBreak", 13, "m0.05 p5 m0.05 d1 m0.05 t1 m0.05 p5 m0.05 m0.05 Z1 m0.05 p5 m0.05"},
    {"warCry", 15, "p1 p1 t1 p1 p1 p1 - Z1 p1 p1 p1 t1 p1 p1"},
    {"leapingStrike", 17, "m0.1 r1 f2 m0.1 b1 m0.1 d1 Z1 m0.1 r1 m0.1 f2 b1 m0.1"},
    {"shoulderSmash", 11, "m0.05 c1 m0.05 f2 m0.05 d1 m0.05 Z1 m0.05 m0.05 c1 m0.05 f2 m0.05"},
    {"stampede", 18, "m0.05 r1 d1 m0.05 r1 m0.05 f2 Z1 m0.05 r1 m0.05 d1 r1 m0.05"},
    {"piercingThrust", 1, "m0.05 x5 m0.05 l1 m0.05 x5 m0.05 Z1 x5 m0.05 l1 m0.05 x5 m0.05"},
    {"spearToss", 2, "m0.05 d1 f2 b1 m0.05 r1 k1 K2 Z1 m0.05 d1 f2 b1 m0.05"},
    {"sweep", 4, "m0.05 f2 m0.05 m0.05 d1 m0.05 m0.05 f2 m0.05 Z1 m0.05 m0.05 f2 m0.05"},
    {"hookPull", 4, "m0.05 r1 m0.05 f2 m0.05 d1 m0.05 t1 Z1 m0.05 r1 m0.05 f2 m0.05"},
    {"trip", 8, "m0.05 m0.05 d1 m0.05 m0.05 f2 m0.05 m0.05 Z1 m0.05 m0.05 d1 m0.05 m0.05"},
    {"poleVault", 8, "m0.1 b1 f2 m0.1 b1 m0.1 d1 Z1 m0.1 b1 m0.1 f2 b1 m0.1"},
    {"disarm", 11, "m0.05 p5 f2 m0.05 p5 d1 m0.05 t1 Z1 p5 m0.05 f2 p5 m0.05"},
    {"swapPost", 13, "m0.05 r1 f2 m0.05 b1 m0.05 d1 Z1 m0.05 r1 m0.05 f2 b1 m0.05"},
    {"impaleDrag", 15, "e0.01 m0.05 f2 e0.01 m0.05 l1 e0.01 d1 Z1 m0.05 e0.01 f2 m0.05 e0.01"},
    {"sentinelVigil", 17, "m0.1 b1 f2 m0.1 d1 m0.1 - b1 m0.1 Z1 m0.1 f2 b1 m0.1"},
    {"cloudOfDaggers", 8, "- - - c1 - - c1 - - - - - - -"},
};
// The talents (Z): name and what it does, PT / EN
struct SpellTalent {
  const char *kind, *pt, *ptAbout, *en, *enAbout;
};
constexpr SpellTalent kSpellTalents[] = {
    {"doubleStrike", "Terceiro Golpe", "um terceiro golpe com metade do dano, sem contra-ataque", "Third Blow", "a third blow at half damage, no counter"},
    {"provoke", "Fúria Contida", "o guerreiro ganha +10% de ATK por 2 turnos", "Held Fury", "the warrior gains +10% ATK for 2 turns"},
    {"cleave", "Corte Baixo", "os atingidos ficam Paralisados (-25% de MOV) por 1 turno", "Low Cut", "the struck are Crippled (-25% MOV) for 1 turn"},
    {"swipe", "Corte Baixo", "os atingidos ficam Paralisados (-25% de MOV) por 1 turno", "Low Cut", "the struck are Crippled (-25% MOV) for 1 turn"},
    {"shieldBash", "Empurrão de Escudo", "o alvo é empurrado 1 hex para longe", "Shield Shove", "the target is pushed 1 hex away"},
    {"bullRush", "Contra a Parede", "se o empurrão bate em algo, o alvo fica atordoado 1 turno", "Into the Wall", "if the shove hits something, the target is stunned 1 turn"},
    {"executionerStrike", "Sentença", "se o golpe mata, o uso da habilidade volta", "Sentence", "if the blow kills, the skill's use comes back"},
    {"steelWhirlwind", "Lâminas Abertas", "os atingidos sangram (1D6 por turno, por 1D3 turnos)", "Open Wounds", "the struck bleed (1D6 a turn, for 1D3 turns)"},
    {"guardBreak", "Sem Resposta", "o alvo não contra-ataca este golpe", "No Answer", "the target cannot counter this blow"},
    {"warCry", "Terror", "os inimigos no raio ficam com medo por 1 turno", "Terror", "the foes in the radius are afraid for 1 turn"},
    {"leapingStrike", "Onda de Choque", "os outros inimigos ao lado do pouso levam metade de um golpe", "Shockwave", "the other foes beside the landing take half a blow"},
    {"shoulderSmash", "Derrubar", "os atingidos ficam Desequilibrados (sem contra-ataque) até o próximo turno deles", "Knock Down", "the struck are Off balance (no counter) until their next turn"},
    {"stampede", "Pisoteio", "os atingidos são empurrados 1 hex", "Trample", "the struck are pushed 1 hex"},
    {"piercingThrust", "Atravessar", "os alvos depois do primeiro levam 75% do dano, não 50%", "Run Through", "the targets after the first take 75% of the damage, not 50%"},
    {"spearToss", "Colisão Atordoante", "quando o corpo bate em outro, os dois ficam atordoados 1 turno", "Stunning Crash", "when the body hits another, both are stunned 1 turn"},
    {"sweep", "Varrer Longe", "empurra 2 hexes em vez de 1", "Sweep Away", "pushes 2 hexes instead of 1"},
    {"hookPull", "Gancho Farpado", "o puxado fica Paralisado (-30% de MOV) por 1 turno", "Barbed Hook", "the pulled foe is Crippled (-30% MOV) for 1 turn"},
    {"trip", "Tendão Cortado", "a Rasteira tira 20% de todos os atributos, não 10%", "Cut Tendon", "the Trip takes 20% off every stat, not 10%"},
    {"poleVault", "Queda do Alto", "50% de chance de atordoar o alvo por 1 turno", "From Above", "a 50% chance to stun the target for 1 turn"},
    {"disarm", "Mão Ferida", "o desarmado perde também 1 uso de habilidade", "Wounded Hand", "the disarmed foe also loses 1 use of a skill"},
    {"swapPost", "Coragem do Posto", "o aliado trocado ganha +10% de ATK por 1 turno", "Post's Courage", "the swapped ally gains +10% ATK for 1 turn"},
    {"impaleDrag", "Ferida Aberta", "o arrastado sangra (1D8 por turno, por 1D3 turnos)", "Open Wound", "the dragged foe bleeds (1D8 a turn, for 1D3 turns)"},
    {"arcaneReflection", "Absorção", "do dano que não volta, uma parte vira cura em vez de ferir, de 10% a 50%", "Absorption", "of the damage that does not go back, a share heals instead of hurting, from 10% to 50%"},
    {"boneLance", "Estilhaços", "os ossos explodem na ponta da reta: os outros vizinhos dela levam de 50% a 70% do dano", "Shards", "the bones burst at the line's far end: its other neighbours take 50% to 70% of the damage"},
    {"sentinelVigil", "Contra-Golpe Firme", "quem a Vigília interrompe fica Desequilibrado (sem contra-ataque)", "Firm Riposte", "whoever the Vigil interrupts is Off balance (no counter)"},
};
// TRACKS-END
struct ParsedTrack {
  int learn = 0;
  std::vector<std::pair<char, double>> steps;  // in level order: learn + 1, learn + 2 ...
};
const ParsedTrack* parsedTrack(const std::string& kind) {
  static const std::map<std::string, ParsedTrack> all = [] {
    std::map<std::string, ParsedTrack> out;
    for (const SpellTrack& t : kSpellTracks) {
      ParsedTrack& p = out[t.kind];
      p.learn = t.learn;
      for (const char* c = t.steps; *c;) {
        while (*c == ' ') ++c;
        if (!*c) break;
        const char letter = *c++;
        char* end = const_cast<char*>(c);
        const double step = letter == '-' ? 0 : std::strtod(c, &end);
        c = end;
        p.steps.emplace_back(letter, step);
      }
    }
    return out;
  }();
  const auto it = all.find(kind == "magicMissileV2" ? "magicMissile" : kind);
  return it == all.end() ? nullptr : &it->second;
}
// What a spell has gained by this level: the sum of its steps per letter, from the level after it is learned up to `level`.
struct TrackGains {
  std::array<double, 52> v{};
  static int slot(char c) { return c >= 'a' && c <= 'z' ? c - 'a' : c >= 'A' && c <= 'Z' ? 26 + (c - 'A') : -1; }
  double operator()(char c) const { return slot(c) < 0 ? 0 : v[static_cast<size_t>(slot(c))]; }
  int n(char c) const { return static_cast<int>(std::lround((*this)(c))); }
};
TrackGains spellGains(const std::string& kind, int level) {
  TrackGains g;
  const ParsedTrack* t = progressionEnabled() ? parsedTrack(kind) : nullptr;
  if (!t) return g;
  for (size_t i = 0; i < t->steps.size() && t->learn + 1 + static_cast<int>(i) <= level; ++i)
    if (const int at = TrackGains::slot(t->steps[i].first); at >= 0) g.v[static_cast<size_t>(at)] += t->steps[i].second;
  return g;
}
// The spell's track grows this at all (an area spell's rings: its area starts as 3 hexes).
bool trackGrows(const std::string& kind, char letter) {
  if (const ParsedTrack* t = parsedTrack(kind))
    for (const auto& [c, step] : t->steps)
      if (c == letter) return true;
  return false;
}
// The hexes of reach gained since the spell was learned.
int reachGain(const std::string& kind, int level) { return spellGains(kind, level).n('r'); }
// A spell's reach at this level: its own plus what it gained, never past kReachCap (nor below its own).
int grownReach(const std::string& kind, int base, int level) { return std::max(base, std::min(kReachCap, base + reachGain(kind, level))); }
// A bow skill's reach: the bow's own plus the skill's extra hexes, never past kReachCap (nor below the bow's).
int shotReach(int bow, int extra) { return std::max(bow, std::min(kReachCap, bow + extra)); }
// Areas: stage 0 = 3 hexes (the aimed one and two beside it, a size-3 body), stage N = every hex within N rings. An area spell's
// stage = the rings its track gave by this level; any other kind keeps its own radius.
int areaRadius(const std::string& kind, int base, int level) {
  if (!progressionEnabled() || !trackGrows(kind, 'a')) return base;
  return spellGains(kind, level).n('a');
}
const char* pick(const char* pt, const char* en);
// What an area stage reads as ("3 hexes", "raio 2" / "radius 2").
std::string areaLabel(int stage) { return stage <= 0 ? std::string("3 hexes") : std::format("{} {}", pick("raio", "radius"), stage); }
// A skill's talent (Z on its track) is open at this level.
bool hasTalent(const std::string& kind, int level) { return spellGains(kind, level).n('Z') > 0; }
// The track drives a skill from its learning level on; under it (an enemy's) the skill keeps its old table.
bool trackActive(const std::string& kind, int level) {
  const ParsedTrack* t = progressionEnabled() ? parsedTrack(kind) : nullptr;
  return t && level >= t->learn;
}
// A weapon skill's weight on the weapon's roll (its track's m), 1 off the track.
double skillMul(const std::string& kind, int level) { return trackActive(kind, level) ? 1 + spellGains(kind, level)('m') : 1; }
const SpellTalent* talentOf(const std::string& kind) {
  for (const SpellTalent& t : kSpellTalents)
    if (kind == t.kind) return &t;
  return nullptr;
}
// The poison tier `steps` above `base` (Veneno Menor, Veneno, Veneno Maior, Veneno Mortal, Veneno Letal).
const char* poisonTierUp(const char* base, int steps) {
  static const char* kOrder[] = {"lesser", "poison", "greater", "deadly", "lethal"};
  int at = 0;
  for (int i = 0; i < 5; ++i)
    if (std::string(base) == kOrder[i]) at = i;
  return kOrder[std::clamp(at + steps, 0, 4)];
}
bool emberAreaGrows(const std::string& kind);
// --- The first spells on their tracks (with the progression off, the Cooker's checks: Ember's own numbers) ---
int magicMissileCount(int level) {
  if (!progressionEnabled()) return level >= 6 ? 3 : level >= 3 ? 2 : 1;
  return std::min(4, 1 + spellGains("magicMissile", level).n('c'));  // at most 4 (the user, 2026-10-20)
}
double missileMul(int level) { return kMissileMul + spellGains("magicMissile", level)('m'); }
Dice doubleStrikePower(int level) {
  if (!trackActive("doubleStrike", level)) return doubleStrikePowerE2(level);
  const TrackGains g = spellGains("doubleStrike", level);
  return {g.n('d'), 4 + g.n('f')};
}
Dice longShotPower(int level) {
  if (!progressionEnabled()) return longShotPowerE2(level);
  const TrackGains g = spellGains("longShot", level);
  return {1 + g.n('d'), 8 + g.n('f')};
}
int lightningDice(int level) { return kLightningDice + spellGains("lightning", level).n('d'); }
double lightningMul(int level) { return kLightningMul + spellGains("lightning", level)('m'); }
FrostPower frostPower(int level) {
  if (!progressionEnabled()) {
    const int lv = std::max(1, std::min(30, level));
    return {2 + std::max(0, lv - 5) / 4, 1 + std::max(0, lv - 5) / 6, 6, 1.1};
  }
  const TrackGains g = spellGains("frost", level);
  return {2 + g.n('l'), 1 + g.n('d'), 6, 1.1 + g('m')};
}

// --- EmberEngine's own spells: their numbers by the caster's level (docs/SPELLS_PROMOTIONS.md) -------------------------
}  // namespace

EmberNumbers emberNumbers(const std::string& kind, int level) {
  const int lv = std::max(1, level);
  // the spells: their numbers on the level they are learned, plus what their track gave since (spellGains, one step a level)
  const TrackGains g = spellGains(kind, lv);
  const auto mul = [&](double base) { return base + g('m'); };
  const auto dice = [&](int base) { return base + g.n('d'); };
  const auto faces = [&](int base) { return base + g.n('f'); };
  EmberNumbers n;
  // Bruxo
  if (kind == "markOfRuin") {
    n.range = 6, n.mul = mul(1.15), n.dice = dice(1), n.faces = faces(6);
    n.pct = 20 + g.n('p'), n.turns = 3 + g.n('t');
  } else if (kind == "creepingPlague") {
    n.range = 6, n.mul = mul(1.3), n.dice = dice(1), n.faces = faces(8);
    n.tier = poisonTierUp("greater", g.n('v'));
    n.spread = 1 + g.n('s');
  } else if (kind == "lifeDrain") {
    n.range = 5, n.mul = mul(1.6), n.dice = dice(2), n.faces = faces(6);
    n.pct = 50 + g.n('p');
  } else if (kind == "shroudOfShadows") {
    n.range = 6, n.tickMul = 0.7, n.tickDice = 1 + g.n('k'), n.tickFaces = 6;
    n.radius = 1;  // an area (its stage: areaRadius)
    n.rounds = 2 + g.n('R'), n.pct = 20 + g.n('p');
  } else if (kind == "hemorrhage") {
    n.range = 5, n.mul = mul(1.4), n.dice = dice(2), n.faces = faces(6);
    n.tickDice = 2 + g.n('k'), n.tickFaces = 6 + g.n('K');
    n.durDice = 1 + g.n('u'), n.durFaces = 6;
  } else if (kind == "profaneSilence") {
    n.range = 6, n.radius = 1, n.mul = mul(1.1), n.dice = dice(1), n.faces = faces(8);
    n.turns = 2 + g.n('t');
  } else if (kind == "blackPestilence") {
    n.range = 7, n.radius = 1, n.mul = mul(1.2), n.dice = dice(2), n.faces = faces(6);
    n.tier = poisonTierUp("deadly", g.n('v'));
  } else if (kind == "curseOfDecay") {
    n.range = 6, n.mul = mul(1.5), n.dice = dice(2), n.faces = faces(8);
    n.tickMul = 0.5 + g('T'), n.tickDice = 1 + g.n('k'), n.tickFaces = 8 + g.n('K');
    n.pct = 30 + g.n('p');  // the cap
    n.turns = 3 + g.n('t');
    n.spread = 10;  // the step per turn
  } else if (kind == "soulHarvest") {
    n.range = 6, n.radius = 2, n.mul = mul(1.7), n.dice = dice(3), n.faces = faces(6);
    n.pct = 10 + g.n('p');
  } else if (kind == "devouringVoid") {
    n.range = 7, n.mul = mul(2.2), n.dice = dice(3), n.faces = faces(8);
    n.pct = 15 + g.n('p');
    n.spread = 30 + g.n('s');  // Escuridão resistance shred
  }
  // Guerreiro (docs/SKILLS_WARRIOR.md): dice = the bonus on the weapon's own roll, mul = the weight on it; Z = its talent
  else if (kind == "steelWhirlwind") {
    n.radius = 1;
    n.mul = mul(1.0), n.dice = dice(1), n.faces = faces(6);
  } else if (kind == "guardBreak") {
    n.mul = mul(1.0), n.dice = dice(1), n.faces = 8;
    n.pct = 20 + g.n('p');  // DEF off
    n.turns = 2 + g.n('t');
  } else if (kind == "warCry") {
    n.radius = 2 + g.n('a');
    n.pct = 15 + g.n('p');  // ATK up
    n.turns = 2 + g.n('t');
    n.spread = g.n('Z') > 0 ? 1 : 0;  // its talent (Terror): the foes' turns of fear
  } else if (kind == "leapingStrike") {
    n.range = 3;  // + its track's reach (grownReach below)
    n.mul = mul(1.5), n.dice = dice(2), n.faces = faces(6), n.bonus = g.n('b');
    n.pct = g.n('Z') > 0 ? 50 : 0;  // its talent (Onda de Choque): the landing's other neighbours take this share of a weapon roll
  }
  // Arqueiro (docs/SKILLS_ARCHER.md): mul = the weight on the bow's roll, dice = the bonus; length = hexes past the bow's reach
  else if (kind == "venomArrow") {
    n.mul = mul(1), n.dice = dice(1), n.faces = faces(4);
    n.tier = poisonTierUp("lesser", g.n('v'));
  } else if (kind == "arrowRain") {
    n.range = 6, n.radius = 1;  // an area (its stage: areaRadius)
    n.mul = mul(0.75), n.dice = dice(1), n.faces = faces(4);
  } else if (kind == "explosiveArrow") {
    n.mul = mul(1.3), n.dice = dice(2), n.faces = faces(6);
    n.pct = 50 + g.n('p');  // the neighbours' share
  } else if (kind == "cripplingShot") {
    n.mul = mul(1), n.dice = dice(1), n.faces = faces(8);
    n.pct = 50 + g.n('p');  // MOV off
    n.turns = 2 + g.n('t');
  } else if (kind == "arrowStorm") {
    n.range = 7, n.radius = 1;
    n.mul = mul(0.9), n.dice = dice(1), n.faces = faces(6);
  } else if (kind == "deathShot") {
    n.length = 2;
    n.mul = mul(2.0), n.dice = dice(2), n.faces = faces(8);
    n.pct = 25 + g.n('p');  // a foe left under this share of its HP dies
  }
  // Lanceiro (docs/SKILLS_LANCER.md): mul = the weight on the lance's roll, dice = the bonus on it; Z = its talent
  else if (kind == "spearToss") {
    n.range = 2;  // hexes thrown (+ its track: grownReach below)
    n.mul = mul(0.9), n.dice = dice(0), n.faces = faces(4), n.bonus = g.n('b');
    n.tickDice = 1 + g.n('k'), n.tickFaces = 6 + g.n('K');  // the collision, on both bodies
  } else if (kind == "hookPull") {
    n.range = 3;
    n.mul = mul(0.8), n.dice = dice(1), n.faces = faces(4);
    n.turns = g.n('t');  // Desequilibrado for this many more of its own turns (always until its next one)
  } else if (kind == "poleVault") {
    n.mul = mul(1.2), n.dice = dice(1), n.faces = faces(6), n.bonus = g.n('b');
  } else if (kind == "disarm") {
    n.mul = mul(1.0), n.dice = dice(1), n.faces = faces(4);
    n.pct = 40 + g.n('p');  // ATK off
    n.turns = 2 + g.n('t');
  } else if (kind == "swapPost") {
    n.range = 3;
    n.mul = mul(1.0), n.dice = dice(1), n.faces = faces(6), n.bonus = g.n('b');
  } else if (kind == "impaleDrag") {
    n.length = 3 + g.n('l');                  // hexes dragged at most
    n.mul = mul(1.0), n.decay = 0.25 + g('e');  // + this per hex dragged
    n.dice = dice(1), n.faces = faces(8);
  } else if (kind == "sentinelVigil") {
    n.radius = 1 + g.n('a');
    n.mul = mul(1.0), n.dice = dice(0), n.faces = faces(6), n.bonus = g.n('b');
  }
  // Curandeiro (docs/SKILLS_HEALER.md): the cures' formula, floor(floor(MAG / 2) x mul) + dice (+1 % per healing skill point)
  else if (kind == "circleOfHealing") {
    n.range = 4, n.radius = 1;
    n.mul = mul(1.2), n.dice = dice(1), n.faces = 8;
  } else if (kind == "resurrection") {
    n.range = 1;  // the fallen ally's hex
    n.mul = mul(1.5), n.dice = dice(2), n.faces = faces(8);
  } else if (kind == "judgment") {
    n.range = 6, n.radius = 1;
    n.mul = mul(1.8), n.dice = dice(2), n.faces = 8;
    n.tickMul = 1.5 + g('T');  // the undead's weight
  }
  // Conjurador (docs/SKILLS_CONJURER.md): the game's damage formula on the arcane ones; the rest move the board or last rounds
  else if (kind == "placeSwap") {
    n.range = 6;
  } else if (kind == "arcaneReflection") {
    n.turns = 2 + g.n('t');                         // the ward lasts this many of the caster's turns
    n.pct = 40 + g.n('p');                          // the share of the spell that goes back to its caster (90 % at most: never all of it)
    n.spread = g.n('Z') > 0 ? 10 + g.n('x') : 0;    // its talent (Absorção): this share of what is left heals instead of hurting (50 % at most)
  } else if (kind == "phantasmalForce2") {
    n.range = 6, n.mul = mul(2.3), n.dice = dice(2), n.faces = faces(10);
  } else if (kind == "boneLance") {
    n.length = 4 + g.n('l');                        // the line of lances from the caster
    n.mul = mul(1.8), n.dice = dice(2), n.faces = faces(8);
    n.turns = 1 + g.n('t');                         // Empalado: no move for this many of its turns
    n.pct = g.n('Z') > 0 ? 50 + g.n('p') : 0;       // its talent (Estilhaços): the far end's neighbours take this share
  } else if (kind == "mirrorImage") {
    n.range = 6;
    n.count = 2 + g.n('c');  // the copies
    n.rounds = 3 + g.n('R');
    n.pct = 33 + g.n('p');  // the chance a hostile hit strikes a copy
  } else if (kind == "detonateSummon") {
    n.range = 6, n.radius = 1;
    n.mul = mul(1.8), n.dice = dice(2), n.faces = 8;
  } else if (kind == "sacrificeBond") {
    n.pct = 100 + g.n('p');  // the share the summon takes (the rest is gone): it falls on the track
  } else if (kind == "nightmare") {
    n.range = 6, n.radius = 1;
    n.mul = mul(1.5), n.dice = dice(2), n.faces = 8;
    n.pct = 25 + g.n('p');  // the chance of fear
    n.turns = 1 + g.n('t');  // ... for this many turns
    n.tickMul = 2.0;         // a sleeper's weight
  } else if (kind == "empowerSummons") {
    n.pct = 25 + g.n('p');
    n.rounds = 3 + g.n('R');
  }
  // Cruzado (docs/SKILLS_CRUSADER.md): the user's own numbers, no track (the class stops at level 10)
  else if (kind == "holyStrike") {
    n.dice = 1, n.faces = 8;  // the holy dice on a landed blow ...
    n.tickMul = 1.5;          // ... times this on an undead
  } else if (kind == "holyTouch") {
    n.range = 1;  // an ally beside him
    n.mul = 0.9, n.dice = 1, n.faces = 6;
  } else if (kind == "crusaderOath") {
    n.pct = kOathAtkPct, n.spread = kOathHpPct;
  } else if (kind == "crusaderMantle") {
    n.radius = 1;  // (2 until the user, 2026-11-03: every AOE one radius smaller at its max)
    n.turns = 2;
    n.dice = 1, n.faces = 4;  // holy on every blow
  }
  // Selene's (the user's numbers, 2026-10-26): a blow beside her; the mark bursts for 1D8 arcane when the foe walks, and holds
  // through 1 of its turns, 2 from level 4, 3 from 7, 4 at 10 (her cap)
  else if (kind == "arcaneBlade" || kind == "arcaneMarkBurst") {
    // the blade's reach: 2 hexes, growing on its track (the user, 2026-11-11: "scalable range"; it was a foe beside her)
    n.range = kind == "arcaneBlade" ? 2 : 1;
    n.dice = 1, n.faces = 8;
    n.turns = 1 + (lv >= 4) + (lv >= 7) + (lv >= 10);
  }
  // Mago Negro (docs/SKILLS_MAGE.md): the user's own numbers (3 daggers, 4 from 12, 5 from 15; each MAG/2 x 0.8 + 1D6, no track)
  else if (kind == "cloudOfDaggers" || kind == "daggerStrike") {
    n.count = 3 + g.n('c');
    n.mul = 0.8, n.dice = 1, n.faces = 6;
  } else if (kind == "dispelMagic") {  // the user's own levels: radius 1, 2 from level 10
    n.range = 6, n.radius = 1;  // (2 from level 10 until the user, 2026-11-03: every AOE one radius smaller at its max)
  } else if (kind == "globeOfInvulnerability") {  // the user's own levels: radius 1 / 2 rounds / tiers 1-3, all one step up from 14
    // radius 1 at every level (2 from 14 until the user, 2026-11-03: every AOE one radius smaller at its max)
    n.radius = 1, n.rounds = lv >= 14 ? 3 : 2, n.pct = lv >= 14 ? 4 : 3;
  }
  // Elementalista
  else if (kind == "pillarOfFlame") {
    n.range = 6, n.radius = 1, n.mul = mul(2.0), n.dice = dice(2), n.faces = faces(8);
    n.hazardDice = 1 + g.n('h'), n.hazardFaces = 8, n.rounds = 1 + g.n('R');
  } else if (kind == "iceShard") {  // the Mago Negro's T1: one foe, its MOV down a little
    n.range = 5, n.mul = mul(1.1), n.dice = dice(1), n.faces = faces(6);
    n.pct = 20 + g.n('p'), n.turns = 1;
  } else if (kind == "iceShackle") {  // the Mago Negro's T3: one foe, held (it cannot move)
    n.range = 5, n.mul = mul(1.3), n.dice = dice(2), n.faces = faces(6);
    n.pct = 100, n.turns = 1 + g.n('t');
  } else if (kind == "hail") {  // the Mago Negro's T5: an area, foes only, their MOV down
    n.range = 6, n.radius = 1, n.mul = mul(1.7), n.dice = dice(2), n.faces = faces(8);
    n.pct = 30 + g.n('p'), n.turns = 2;
    n.jumps = 25;  // (the fear's chance, %: each struck foe, 1 turn; what it adds over the Tempestade de Gelo)
  } else if (kind == "shatter") {  // the Elementalista's T7: one foe; tickMul times on a foe already slowed or held
    n.range = 6, n.mul = mul(2.4), n.dice = dice(3), n.faces = faces(10);
    n.tickMul = 1.5;
  } else if (kind == "iceAge") {  // the Elementalista's T10: an area, foes only, heavy, held a turn
    n.range = 7, n.radius = 1, n.mul = mul(3.0), n.dice = dice(5), n.faces = faces(8);
    n.pct = 100, n.turns = 1;
    n.spread = 25;  // (the mark, %: frozen brittle, more damage from any source for 2 turns; what it adds over the Zero Absoluto)
  } else if (kind == "frostNova") {  // the enemies' T4: radius 1, fixed numbers (the caster's MAG carries them)
    n.range = 5, n.radius = 1, n.mul = 1.5, n.dice = 2, n.faces = 6;
    n.pct = 30, n.turns = 1;
  } else if (kind == "geyser") {  // the Mago Negro's T2: one foe, thrown a hex away
    n.range = 5, n.mul = mul(1.6), n.dice = dice(2), n.faces = faces(6);
    n.push = 1;
  } else if (kind == "waterPrison") {  // the Mago Negro's T4: one foe, its MOV down
    n.range = 6, n.mul = mul(1.6), n.dice = dice(2), n.faces = faces(8);
    n.pct = 40 + g.n('p'), n.turns = 2 + g.n('t');
    n.rounds = 1;  // (its turns unable to cast, and one use of its strongest tier lost; what it adds over a Tiro Paralisante)
  } else if (kind == "deluge") {  // the Elementalista's T7: an area, foes only, thrown away
    n.range = 6, n.radius = 1, n.mul = mul(2.0), n.dice = dice(3), n.faces = faces(8);
    n.push = 1 + g.n('P');
  } else if (kind == "maelstrom") {  // the Elementalista's T8: an area, foes only, heavy, their MOV down
    n.range = 6, n.radius = 1, n.mul = mul(2.5), n.dice = dice(3), n.faces = faces(10);
    n.pct = 40 + g.n('p'), n.turns = 2;
    n.spread = 15;  // (the mark, %, 2 turns)
  } else if (kind == "tsunami") {  // the Elementalista's T10: the Maremoto's cone, 6 rows, a push of 2
    n.length = 6 + g.n('l'), n.mul = mul(3.0), n.dice = dice(5), n.faces = faces(8);
    n.push = 2 + g.n('P');
    n.pct = 50, n.turns = 2;  // (the swept are left slowed: what it adds over the Maremoto)
  } else if (kind == "brineGeysers") {  // the enemies' T5: radius 1, fixed numbers (the caster's MAG carries them)
    n.range = 6, n.radius = 1, n.mul = 1.7, n.dice = 2, n.faces = 8;
    n.tickDice = 1, n.tickFaces = 6, n.durDice = 1, n.durFaces = 3;  // (salt in the wounds: the bleed, heals halved)
  } else if (kind == "emberSpit") {  // the enemies' T3: weak, one foe
    n.range = 5, n.mul = 1.2, n.dice = 1, n.faces = 8;
    n.pct = 10, n.turns = 2;  // (the mark: more damage from any source)
  } else if (kind == "emberBurst") {  // the enemies' T6: moderate, radius 1
    n.range = 6, n.radius = 1, n.mul = 1.8, n.dice = 2, n.faces = 8;
    n.hazardDice = 1, n.hazardFaces = 6, n.rounds = 1;
    n.jumps = 30;  // (the fear's chance, %: each struck foe, 1 turn)
  } else if (kind == "emberCataclysm") {  // the enemies' T9: radius 2, heavy
    n.range = 7, n.radius = 2, n.mul = 2.8, n.dice = 4, n.faces = 10;
    n.hazardDice = 2, n.hazardFaces = 8, n.rounds = 2;
    n.jumps = 40, n.spread = 20;  // (the fear's chance, 2 turns; the mark, %, 2 turns)
  } else if (kind == "emberLance") {  // the Arcanista's T9: one foe, no price
    n.range = 7, n.mul = mul(3.2), n.dice = dice(4), n.faces = faces(10);
    n.tickDice = 2, n.tickFaces = 6, n.durDice = 1, n.durFaces = 4;  // (the wound keeps burning: the bleed, heals halved)
  } else if (kind == "bloodEmber") {  // the Necromante's T9: one foe, heavier and further, for pct % of his max HP
    n.range = 8, n.mul = mul(4.2), n.dice = dice(6), n.faces = faces(10);
    n.pct = 20;
  } else if (kind == "emberRain") {  // the Arcanista's and the Necromante's T7: foes only, the ground left in embers
    n.range = 6, n.radius = 1, n.mul = mul(2.1), n.dice = dice(2), n.faces = faces(10);
    n.hazardDice = 1 + g.n('h'), n.hazardFaces = 8, n.rounds = 2 + g.n('R');
    n.spread = 15;  // (the mark, %, 2 turns: what it adds over the Coluna de Fogo, the summoners' opening for their summons)
  } else if (kind == "tidalWave") {  // a cone of 4 rows (the Vendaval Glacial's shape, the T9 has 5), foes only, a push of 1
    n.length = 4 + g.n('l'), n.mul = mul(2.0), n.dice = dice(3), n.faces = faces(8);
    n.push = 1 + g.n('P');
  } else if (kind == "iceLance") {
    n.range = 7, n.mul = mul(2.4), n.dice = dice(2), n.faces = faces(10);
    n.pct = 50 + g.n('p');  // the hexes past the first
  } else if (kind == "thunderstorm") {
    n.range = 6, n.radius = 1, n.mul = mul(1.8), n.dice = dice(2), n.faces = 12;
    n.tickDice = 1 + g.n('k'), n.tickFaces = 12, n.bonus = 4 + g.n('b');  // the echo: tickDice D12 + bonus
  } else if (kind == "meteor") {
    n.range = 8, n.radius = 2, n.mul = mul(3.0), n.dice = dice(4), n.faces = faces(6);
    n.ringMul = 2.0 + g('M'), n.ringDice = 2 + g.n('g'), n.ringFaces = 6;
  } else if (kind == "absoluteZero") {
    n.range = 6, n.radius = 1, n.mul = mul(2.2), n.dice = dice(3), n.faces = faces(8);
  } else if (kind == "chainLightning") {
    n.range = 7, n.mul = mul(2.8), n.dice = dice(3), n.faces = 10;
    n.jumps = 3 + g.n('j');
    n.decay = 0.15 + g('e');
    n.length = 3 + g.n('l');  // a jump's reach
  } else if (kind == "eruption") {
    n.radius = 2 /* round the caster */, n.mul = mul(2.6), n.dice = dice(4), n.faces = faces(8);
    n.hazardDice = 1 + g.n('h'), n.hazardFaces = 8 + g.n('H'), n.rounds = 2 + g.n('R');
  } else if (kind == "glacialGale") {
    n.length = 5 + g.n('l'), n.mul = mul(2.4), n.dice = dice(4), n.faces = faces(6);
    n.push = 1 + g.n('P');
  } else if (kind == "wrathOfTheSkies") {
    n.range = 8, n.count = 4 + g.n('c'), n.mul = mul(2.6), n.dice = dice(3), n.faces = 12, n.bonus = g.n('b');
  } else if (kind == "primordialEmber") {
    n.range = 7, n.radius = 1, n.mul = mul(3.4), n.dice = dice(4), n.faces = faces(10), n.bonus = g.n('b');
    n.hazardDice = 2 + g.n('h'), n.hazardFaces = 8 + g.n('H'), n.rounds = 2 + g.n('R');
  }
  // The reach that grows with the level, gradually (reachGain): the spells cast at a distance (their range) and the Arqueiro's
  // shots (the hexes past the bow's reach). The Guerreiro's leap and the Lanceiro's throws, pulls and swaps keep theirs.
  static const std::set<std::string> kLengthGrows = {"venomArrow", "explosiveArrow", "cripplingShot", "deathShot"};
  if (kLengthGrows.contains(kind)) n.length += reachGain(kind, lv);  // capped with the bow's reach (shotReach)
  else n.range = grownReach(kind, n.range, lv);
  if (emberAreaGrows(kind)) n.radius = areaRadius(kind, n.radius, lv);  // only a spell with an area grows one
  return n;
}

namespace {
// Both sides stand in its area (else the caster's foes only).
bool emberBothSides(const std::string& kind) {
  return kind == "shroudOfShadows" || kind == "blackPestilence" || kind == "meteor" || kind == "glacialGale" || kind == "primordialEmber" ||
         kind == "detonateSummon";
}
// Aimed at a hex of the board (an area) rather than at a unit.
bool emberAreaSpell(const std::string& kind) {
  return kind == "shroudOfShadows" || kind == "profaneSilence" || kind == "blackPestilence" || kind == "soulHarvest" || kind == "pillarOfFlame" ||
         kind == "thunderstorm" || kind == "meteor" || kind == "absoluteZero" || kind == "primordialEmber" || kind == "circleOfHealing" ||
         kind == "judgment" || kind == "nightmare" || kind == "emberRain" || kind == "emberBurst" || kind == "emberCataclysm" ||
         kind == "deluge" || kind == "maelstrom" || kind == "brineGeysers" || kind == "hail" || kind == "iceAge" || kind == "frostNova";
}
// The classes' spells with an area, whose area grows (areaRadius); single-target spells and the weapon skills never gain one.
bool emberAreaGrows(const std::string& kind) { return emberAreaSpell(kind) || kind == "eruption" || kind == "detonateSummon" || archerVolley(kind); }
// Ressurreição: the fallen ally (the party's, not a summon) lying on the hex, or -1. The dead keep the hex they fell on.
int fallenAllyAt(const Battle& b, size_t caster, BattleHex cell) {
  const std::string& side = b.units()[caster].side;
  for (size_t i = 0; i < b.units().size(); ++i) {
    const BattleUnit& t = b.units()[i];
    if (!t.alive && !t.summoned && t.side == side && t.x == cell.x && t.y == cell.y) return static_cast<int>(i);
  }
  return -1;
}
// Aimed at a visible foe.
bool emberBoltSpell(const std::string& kind) {
  return kind == "markOfRuin" || kind == "creepingPlague" || kind == "lifeDrain" || kind == "hemorrhage" || kind == "curseOfDecay" ||
         kind == "devouringVoid" || kind == "chainLightning" || kind == "wrathOfTheSkies" || kind == "phantasmalForce2" || kind == "emberLance" || kind == "bloodEmber" || kind == "emberSpit" ||
         kind == "geyser" || kind == "waterPrison" || kind == "iceShard" || kind == "iceShackle" || kind == "shatter";
}
// Brasa de Sangue: the HP the Necromante burns to cast it (a share of his max HP).
int bloodPrice(const BattleUnit& u, const EmberNumbers& n) { return std::max(1, static_cast<int>(std::floor(u.maxHp * n.pct / 100.0))); }

// Experience (data.ts)
constexpr int kMaxLevel = 30;
int expToLevel(int level) {
  const int c = std::max(1, std::min(kMaxLevel - 1, level));
  if (c >= 28) return 600;
  if (c >= 23) return 500;
  if (c >= 18) return 400;
  if (c >= 13) return 300;
  if (c >= 8) return 225;
  if (c >= 3) return 150;
  return 100;
}
int expForHit(int attackerLevel, int defenderLevel) { return std::max(1, 13 + 3 * (defenderLevel - attackerLevel)); }
constexpr double kKillExpBonus = 1.25;
// Enmity (enmity.ts)
constexpr double kHealCe = 0.5, kHealVe = 3;
constexpr double kKillDropChance = 0.01;  // KILL_DROP_CHANCE
constexpr int kFantomForceRange = 6;      // FANTOM_FORCE
constexpr double kFantomForceMul = 0.82;
// Skills (skills.ts)
constexpr double kSkillCap = 100, kSkillGain = 0.1;

int rollDice(int dice, int faces, int bonus, Mulberry32& rng) {
  int total = bonus;
  for (int i = 0; i < dice; ++i) total += 1 + static_cast<int>(std::floor(rng() * faces));
  return total;
}

// --- Board geometry (pathfinding.ts) -------------------------------------------------------------------------------

struct Cube {
  double q = 0, r = 0, s = 0;
};
Cube oddrToCube(int col, int row) {
  const int q = col - (row - (row & 1)) / 2;
  return {static_cast<double>(q), static_cast<double>(row), static_cast<double>(-q - row)};
}
BattleHex cubeToOddr(int q, int r) { return {q + (r - (r & 1)) / 2, r}; }
Cube cubeRound(double q, double r, double s) {
  double rq = jsRound(q), rr = jsRound(r), rs = jsRound(s);
  const double dq = std::abs(rq - q), dr = std::abs(rr - r), ds = std::abs(rs - s);
  if (dq > dr && dq > ds) rq = -rr - rs;
  else if (dr > ds) rr = -rq - rs;
  else rs = -rq - rr;
  return {rq, rr, rs};
}
int hexDist(BattleHex a, BattleHex b) { return Battle::distance(a, b); }
// Whether any hex of unit `who`'s body lies within `range` of `from` (a blow beside a big body reaches it by any of its hexes).
bool besideUnit(const Battle& b, BattleHex from, size_t who, int range) {
  const BattleUnit& t = b.units()[who];
  const std::vector<BattleHex> body = Battle::footprint(t, t.x, t.y);
  return std::any_of(body.begin(), body.end(), [&](const BattleHex& c) { return hexDist(from, c) <= range; });
}

// piercingLine: from `from` through `through` and on to the board's edge, any angle.
std::vector<BattleHex> piercingLine(const Battle& b, BattleHex from, BattleHex through) {
  const int n = hexDist(from, through);
  if (n <= 0) return {};
  const Cube A = oddrToCube(from.x, from.y), B = oddrToCube(through.x, through.y);
  const double stepQ = (B.q - A.q) / n, stepR = (B.r - A.r) / n, stepS = (B.s - A.s) / n;
  std::vector<BattleHex> out;
  bool havePrev = false;
  BattleHex prev{};
  const int maxSteps = b.cols() + b.rows() + 4;
  for (int i = 1; i <= maxSteps; ++i) {
    const Cube c = cubeRound(A.q + stepQ * i, A.r + stepR * i, A.s + stepS * i);
    const BattleHex p = cubeToOddr(static_cast<int>(c.q), static_cast<int>(c.r));
    if (havePrev && p == prev) continue;
    havePrev = true, prev = p;
    if (!b.inBounds(p.x, p.y)) break;
    out.push_back(p);
  }
  return out;
}

bool occupies(const BattleUnit& u, int x, int y) {
  for (const BattleHex& p : Battle::footprint(u, u.x, u.y))
    if (p.x == x && p.y == y) return true;
  return false;
}
// occupancy(units).get(key): the last living unit whose body covers the hex.
int occAt(const Battle& b, BattleHex c) {
  int who = -1;
  for (size_t i = 0; i < b.units().size(); ++i)
    if (b.units()[i].alive && occupies(b.units()[i], c.x, c.y)) who = static_cast<int>(i);
  return who;
}
// units.find(alive && occupies): the first one.
int firstAt(const Battle& b, BattleHex c) {
  for (size_t i = 0; i < b.units().size(); ++i)
    if (b.units()[i].alive && occupies(b.units()[i], c.x, c.y)) return static_cast<int>(i);
  return -1;
}
// targetable: the party may aim at it (alive, an enemy or neutral, not under the fog; debugFreeCast: any side).
bool targetable(const Battle& b, int u) {
  if (u < 0) return false;
  const BattleUnit& v = b.units()[static_cast<size_t>(u)];
  return v.alive && (b.debugFreeCast() || v.side == "enemy" || v.side == "neutral") && !v.hidden;
}

// Detonar Invocação: the caster's own living summon standing on the hex, or -1.
int ownSummonAt(const Battle& b, size_t caster, BattleHex cell) {
  for (size_t i : summonsOf(b, caster))
    if (occupies(b.units()[i], cell.x, cell.y)) return static_cast<int>(i);
  return -1;
}
// Lança de Osso: the line from the caster through the aimed hex, `length` hexes long (it stops at the board's edge only).
std::vector<BattleHex> boneLine(const Battle& b, BattleHex from, BattleHex through, int length) {
  std::vector<BattleHex> line = piercingLine(b, from, through);
  if (line.size() > static_cast<size_t>(length)) line.resize(static_cast<size_t>(length));
  return line;
}
// piercingRay: stops at a barricade, a shot-blocking hex, or high ground the shooter is not on.
std::vector<BattleHex> piercingRay(const Battle& b, BattleHex from, BattleHex through) {
  const std::vector<BattleHex> raw = piercingLine(b, from, through);
  const bool fromHigh = b.cell(from.x, from.y).shot.height != 0;
  std::vector<BattleHex> out;
  for (const BattleHex& p : raw) {
    const BattleCell& t = b.cell(p.x, p.y);
    if (t.terrain == "barricade" || t.shot.blocksShot) break;
    if (t.shot.height && !fromHigh) break;
    out.push_back(p);
  }
  return out;
}
std::vector<BattleHex> piercingThrustRay(const Battle& b, const BattleUnit& caster, BattleHex through) {
  std::vector<BattleHex> raw = piercingRay(b, {caster.x, caster.y}, through);
  const int reach = caster.maxRange + 1 + spellGains("piercingThrust", caster.level).n('l');  // + its track's hexes
  if (raw.size() > static_cast<size_t>(reach)) raw.resize(static_cast<size_t>(reach));
  return raw;
}
// frostAreaTiles (game/frost.ts): one hex wide from next to the caster straight toward the aimed hex at any angle (a
// hair off-centre, so a line between two hexes always picks the same side), as long as its level gives.
std::vector<BattleHex> frostArea(const Battle& b, BattleHex origin, BattleHex through, int level) {
  const int n = hexDist(origin, through);
  if (!n) return {};
  const Cube A = oddrToCube(origin.x, origin.y), B = oddrToCube(through.x, through.y);
  const double aq = A.q + 1e-6, ar = A.r + 2e-6, as = A.s - 3e-6;
  std::vector<BattleHex> out;
  // The line grows with the level like every other spell's reach (reachGrowth; the user, 2026-10-19: "frost really need to scale
  // the distance like the others").
  // The line is Frost's area: it keeps its own growth (+1 hex every 4 levels) and one more at 10 and at 15.
  const int length = frostPower(level).length;
  for (int i = 1; i <= length; ++i) {
    const double t = static_cast<double>(i) / n;
    const Cube c = cubeRound(aq + (B.q - A.q) * t, ar + (B.r - A.r) * t, as + (B.s - A.s) * t);
    const BattleHex p = cubeToOddr(static_cast<int>(c.q), static_cast<int>(c.r));
    if (p.x < 0 || p.y < 0 || p.x >= b.cols() || p.y >= b.rows()) break;
    out.push_back(p);
  }
  return out;
}
// frostTiles: that line, cut at void or where a bolt from the caster is blocked.
std::vector<BattleHex> frostTiles(const Battle& b, BattleHex origin, BattleHex through, int level) {
  const std::vector<BattleHex> cells = frostArea(b, origin, through, level);
  std::vector<BattleHex> out;
  for (const BattleHex& c : cells) {
    if (b.cell(c.x, c.y).terrain == "void" || !clearShot(b, origin, c, false)) break;
    out.push_back(c);
  }
  return out;
}

// --- Charges ----------------------------------------------------------------------------------------------------------

int tierRemaining(const BattleUnit& u, const std::string& kind) {
  if (isLightingSpell(kind)) return (u.level >= lightingSpellLearnLevel(kind) && u.mana >= lightingSpellManaCost(kind)) ? 1 : 0;
  if (kind == "frost" && u.side == "enemy") return u.frostCharges;
  if (kind == "acidArrow" && u.acidArrowCharges) return *u.acidArrowCharges;  // its own casts, never its tier-2 uses
  if (kind == "ignite" && u.igniteCharges) return *u.igniteCharges;            // its own casts, never its tier-2 uses
  if (kind == "blaze") return u.blazeCharges.value_or(0);                       // its own casts a fight (a class's "blazeCharges")
  if (kind == "poisonBreath" && u.level < 3) return 0;  // POISON_BREATH.unlockLevel
  if (kind == "burningHands" && u.level < 5) return 0;
  if (kind == "shiftForm") return heroFormCanShift(u) ? 1 : 0;  // Garam's Transformar: no tier use, only a form he may leave
  const int tier = unitTierOf(u, kind);
  return tier ? u.spells[tier - 1] : 0;
}
void spendTier(BattleUnit& u, const std::string& kind) {
  if (kind == "shiftForm") return;  // Garam's Transformar spends no tier use (its AP only)
  if (kind == "swipe" && u.classId == "hypostasis") return;  // its Swipe, as its Ressonância Geminada: AP only, no tier pool
  if (isLightingSpell(kind)) {
    u.mana = std::max(0, u.mana - lightingSpellManaCost(kind));
    return;
  }
  if (kind == "frost" && u.side == "enemy") {
    u.frostCharges = std::max(0, u.frostCharges - 1);
    return;
  }
  if (kind == "acidArrow" && u.acidArrowCharges) {
    u.acidArrowCharges = std::max(0, *u.acidArrowCharges - 1);
    return;
  }
  if (kind == "ignite" && u.igniteCharges) {
    u.igniteCharges = std::max(0, *u.igniteCharges - 1);
    return;
  }
  if (kind == "blaze") {
    if (u.blazeCharges) u.blazeCharges = std::max(0, *u.blazeCharges - 1);
    return;
  }
  const int tier = unitTierOf(u, kind);
  if (tier) u.spells[tier - 1] -= 1;
}

// --- Facing (faceSpriteToward / BattleEngine.face) --------------------------------------------------------------------

void faceToward(BattleUnit& u, BattleHex to) {
  if (u.x == to.x && u.y == to.y) return;
  const auto [dx, dy] = heading({u.x, u.y}, to);
  if (dx == 0 && dy == 0) return;
  u.faceDx = dx, u.faceDy = dy;
  if (dx > 1e-6) u.facing = 1;
  else if (dx < -1e-6) u.facing = -1;
}

// --- Training, experience, death -----------------------------------------------------------------------------------

double* skillSlot(BattleUnit& u, const std::string& id) {
  for (auto& [k, v] : u.skills)
    if (k == id) return &v;
  u.skills.emplace_back(id, 0.0);
  return &u.skills.back().second;
}
// The combat log's notes made while a step resolves (skill points gained, levels reached); the wrappers around
// resolveStrike / resolveStep / startOfTurnEffects hand them to the battle's log (Ember logSkillGain, the level-up tip).
std::vector<std::string> gNotes;
std::vector<LevelUpEvent> gLevelUpEvents;
bool gLogEnglish = false;  // the combat log's language, set by the window (setCombatLogEnglish)
const char* pick(const char* pt, const char* en) { return gLogEnglish ? en : pt; }
// toLocaleString("pt-BR", { maximumFractionDigits: 2 }): a comma, no trailing zeros.
std::string numberPt(double v, int digits = 2) {
  std::string t = std::format("{:.{}f}", v, digits);
  if (t.find('.') != std::string::npos) {
    while (t.back() == '0') t.pop_back();
    if (t.back() == '.') t.pop_back();
  }
  if (const size_t dot = t.find('.'); dot != std::string::npos && !gLogEnglish) t[dot] = ',';
  return t;
}
std::string weaponTypeLabelPt(const std::string& type) {
  static const std::pair<const char*, const char*> kLabels[] = {{"sword", "Espadas"},   {"axe", "Machados"},  {"mace", "Maças"},
                                                                {"hammer", "Martelos"}, {"staff", "Cajados"},  {"spear", "Lanças e Armas de Haste"},
                                                                {"bow", "Arcos"},       {"crossbow", "Bestas"}, {"dagger", "Adagas"}};
  static const std::pair<const char*, const char*> kEnglish[] = {{"sword", "Swords"},   {"axe", "Axes"},  {"mace", "Maces"},
                                                                 {"hammer", "Hammers"}, {"staff", "Staves"},  {"spear", "Spears & Polearms"},
                                                                 {"bow", "Bows"},       {"crossbow", "Crossbows"}, {"dagger", "Daggers"}};
  for (const auto& [id, label] : gLogEnglish ? kEnglish : kLabels)
    if (type == id) return label;
  return type;
}
void noteSkillGain(const BattleUnit& u, const std::string& skill, double before, double after) {
  const std::string a = numberPt(after), d = numberPt(after - before);
  gNotes.push_back(gLogEnglish ? std::format("{} improved {}: {} (+{})", u.name, skill, a, d) : std::format("{} melhorou {}: {} (+{})", u.name, skill, a, d));
}
// trainingGainForLevel: none 10 levels above the foe, half 5 above, else the usual.
std::optional<double> trainingGain(int unitLevel, int enemyLevel, bool& skip) {
  const int d = unitLevel - enemyLevel;
  skip = d == 10;
  if (d == 5) return 0.05;
  return std::nullopt;
}
double skillGainChance(double v) { return std::max(0.0, std::min(1.0, (kSkillCap - v) / kSkillCap)); }

// Weapon mastery as weaponModifiers reads it for a hero (75 + skill accuracy, (100 + skill) % damage).
void applyWeaponSkill(BattleUnit& u) {
  if (u.side != "player") return;
  if (u.trainsWeapon) {
    const double v = std::max(0.0, std::min(100.0, u.weaponSkill));
    u.combat.accuracy = 75 + v;
    u.combat.damageMul = (100 + v) / 100;
  }
  if (u.offTrainsWeapon) {
    const double v = std::max(0.0, std::min(100.0, u.offWeaponSkill));
    u.combat.offAccuracy = 75 + v;
    u.combat.offDamageMul = (100 + v) / 100;
  }
}

// trainWeapon: the weapon that struck (the off-hand one on an off-hand counter) may gain a skill point.
void trainWeapon(BattleUnit& u, int enemyLevel, Mulberry32& rng, bool offHand = false) {
  const std::string& type = offHand ? u.offWeaponType : u.weaponType;
  if (type.empty() || u.side != "player" || u.summoned || !(offHand ? u.offTrainsWeapon : u.trainsWeapon)) return;
  bool skip = false;
  const std::optional<double> amount = trainingGain(u.level, enemyLevel, skip);
  if (skip) return;
  const double current = std::max(0.0, std::min(100.0, offHand ? u.offWeaponSkill : u.weaponSkill));  // rollWeaponSkillGain
  if (current >= kSkillCap || rng() >= skillGainChance(current)) return;
  const double gained = std::min(kSkillCap, jsRound((current + amount.value_or(kSkillGain)) * 100) / 100);
  // one skill per weapon type: both hands share it when they hold the same type
  if (type == u.weaponType) u.weaponSkill = gained;
  if (type == u.offWeaponType) u.offWeaponSkill = gained;
  *skillSlot(u, type + "Weapon") = gained;
  noteSkillGain(u, weaponTypeLabelPt(type), current, gained);
  applyWeaponSkill(u);
}

// Esquiva (ours, the user, 2026-10-18): a hero an enemy strikes at may gain a point, by trainWeapon's rule (the foe's level,
// the chance falling as the skill rises). Off in the Cooker's checks (no extra draw from Ember's random numbers).
void trainDodge(BattleUnit& u, int enemyLevel, Mulberry32& rng) {
  if (u.side != "player" || u.summoned || !u.alive || !progressionEnabled()) return;
  bool skip = false;
  const std::optional<double> amount = trainingGain(u.level, enemyLevel, skip);
  if (skip) return;
  double* slot = skillSlot(u, "dodging");
  const double current = std::max(0.0, std::min(kSkillCap, *slot));
  if (current >= kSkillCap || rng() >= skillGainChance(current)) return;
  *slot = std::min(kSkillCap, jsRound((current + amount.value_or(kSkillGain)) * 100) / 100);
  noteSkillGain(u, pick("Esquiva", "Dodging"), current, *slot);
}

void trainResistance(BattleUnit& u, const std::string& element, std::optional<int> enemyLevel, Mulberry32& rng) {
  if (u.side != "player" || u.summoned) return;
  std::optional<double> amount;
  if (enemyLevel) {
    bool skip = false;
    amount = trainingGain(u.level, *enemyLevel, skip);
    if (skip) return;
  }
  const std::string effective = element == "water" ? "ice" : (element == "moon" || element == "lunar") ? "arcane" : element;
  double* slot = skillSlot(u, effective + "Resistance");
  const double current = *slot;
  if (rng() >= skillGainChance(current)) return;  // rollSkillGain
  const double gained = std::min(kSkillCap, jsRound((current + amount.value_or(kSkillGain)) * 100) / 100);
  *slot = gained;
  noteSkillGain(u, gLogEnglish ? elementLabelPt(effective) + " Resistance" : "Resistência a " + elementLabelPt(effective), current, gained);
  bool found = false;
  for (auto& [e, v] : u.combat.resistances)
    if (e == effective) v = jsRound((v + gained - current) * 100) / 100, found = true;  // Number(x.toFixed(2))
  if (!found) u.combat.resistances.emplace_back(effective, jsRound((gained - current) * 100) / 100);
}

void trainHealing(BattleUnit& u, Mulberry32& rng) {
  if (u.side != "player" || u.summoned) return;
  const double current = u.healingSkill;
  if (rng() >= skillGainChance(current)) return;
  u.healingSkill = std::min(kSkillCap, jsRound((current + kSkillGain) * 100) / 100);
  noteSkillGain(u, pick("Cura", "Healing"), current, u.healingSkill);
}

// healingPower: healingAmount(base, healing skill) = +1% per skill point.
int healingPower(const BattleUnit& u, int base) {
  const double points = std::max(0.0, std::min(kSkillCap, u.healingSkill));
  return static_cast<int>(std::floor(std::max(0, base) * (1 + points / 100) + 1e-9));
}

constexpr double kSupportCe = 20, kSupportVe = 120;  // enmity.ts ENMITY.support

// curePlayerDisease: poison gone, the disease's stats given back.
void curePlayerDisease(BattleUnit& u) {
  u.poisoned = false;
  u.poisonMinutesLeft = u.diseaseMinutesLeft = -1;
  u.poisonTier.clear();
  u.cond.poisonMag = 0, u.cond.plagueSpread = 0, u.cond.plagueBurst = false;
  if (!u.diseaseBase) {
    u.diseased = false;
    return;
  }
  u.atk = u.diseaseBase->atk, u.mag = u.diseaseBase->mag, u.def = u.diseaseBase->def, u.dex = u.diseaseBase->dex, u.mov = u.diseaseBase->mov;
  u.diseaseBase.reset();
  u.diseased = false;
}

// maybeInflictDisease: a wardog's bite (20%) or a zombie's hit (30%) sickens a surviving target.
void maybeInflictDisease(const BattleUnit& actor, BattleUnit& target, Mulberry32& rng) {
  const std::string& c = actor.classId;
  const double chance = c == "wardog" || c == "wardog2"                                                     ? kDiseaseBiteChance
                        : c == "zombie" || c == "zombie2" || c == "undeadOx" || c == "plagueBearingCattle" ? kDiseaseZombieChance
                                                                                                             : 0;
  if (chance <= 0 || !target.alive || target.diseased) return;
  if (rng() >= chance) return;
  inflictDisease(target, "lesser", c == "wardog" || c == "wardog2" ? "bite" : "rot");
}

// levelUpUnit: the next level's class stats (plus gear), the level's HP gain, and the tier uses it adds.
void levelUp(BattleUnit& u) {
  const int from = u.level, to = from + 1;
  if (u.growth.size() < static_cast<size_t>(to)) {
    u.level = to;
    return;
  }
  const std::array<int, 16>& before = u.growth[static_cast<size_t>(from - 1)];
  const std::array<int, 16>& after = u.growth[static_cast<size_t>(to - 1)];
  u.level = to;
  u.maxHp = after[0] + u.pointHp + u.gearHp;
  u.atk = after[1] + u.pointAtk + u.gearAtk, u.mag = after[2] + u.pointMag + u.gearMag, u.def = after[3] + u.pointDef + u.gearDef, u.dex = after[4] + u.pointDex + u.gearDex;
  u.hp = std::min(u.maxHp, u.hp + (after[0] - before[0]));
  u.mov = after[15] + u.gearMov;
  for (int t = 0; t < 10; ++t) {
    const int gain = after[5 + t] - before[5 + t];
    if (gain > 0) u.spells[t] = std::min(after[5 + t], u.spells[t] + gain);
  }
  grantClassSpells(u);  // a promotion's spell learned at this level
}

std::string levelUpLog(const BattleUnit& before, const BattleUnit& after) {
  std::vector<std::string> gains;
  const auto stat = [&](const char* pt, const char* en, int delta) {
    if (delta > 0) gains.push_back(std::format("{} {:+}", gLogEnglish ? en : pt, delta));
  };
  stat("VIT", "HP", after.maxHp - before.maxHp);
  stat("ATK", "ATK", after.atk - before.atk);
  stat("MAG", "MAG", after.mag - before.mag);
  stat("DEF", "DEF", after.def - before.def);
  stat("DEX", "DEX", after.dex - before.dex);
  stat("MOV", "MOV", after.mov - before.mov);
  for (int tier = 0; tier < 10; ++tier) {
    const int delta = after.spells[tier] - before.spells[tier];
    if (delta > 0)
      gains.push_back(gLogEnglish ? std::format("+{} Tier {} {}", delta, tier + 1, delta == 1 ? "use" : "uses")
                                  : std::format("+{} uso{} T{}", delta, delta == 1 ? "" : "s", tier + 1));
  }
  for (const std::string& spell : after.spellList)
    if (std::find(before.spellList.begin(), before.spellList.end(), spell) == before.spellList.end())
      gains.push_back(std::format("{} {}", gLogEnglish ? "Learned" : "Aprendeu", spellNameIn(spell, gLogEnglish)));
  if (after.side == "player") gains.push_back(gLogEnglish ? "+3 attribute points" : "+3 pontos de atributo");

  std::string line = gLogEnglish ? std::format("{} reached level {}", after.name, after.level)
                                 : std::format("{} subiu para o nível {}", after.name, after.level);
  for (const std::string& gain : gains) line += " · " + gain;
  return line + ".";
}

}  // namespace

std::string elementOf(const std::string& kind) {
  const SpellData* s = spellData(kind);
  return s ? s->element : "";
}

std::string elementLabelPt(const std::string& element) {
  static const std::pair<const char*, const char*> kLabels[] = {{"fire", "Fogo"},   {"lightning", "Raio"},   {"ice", "Gelo"},       {"arcane", "Arcana"},
                                                                {"darkness", "Trevas"}, {"holy", "Sagrado"}, {"poison", "Veneno"}, {"ember", "Brasa"}, {"water", "Água"}, {"moon", "Lua"}};
  static const std::pair<const char*, const char*> kEnglish[] = {{"fire", "Fire"},   {"lightning", "Lightning"},   {"ice", "Ice"},       {"arcane", "Arcane"},
                                                                 {"darkness", "Darkness"}, {"holy", "Holy"}, {"poison", "Poison"}, {"ember", "Ember"}, {"water", "Water"}, {"moon", "Moon"}};
  for (const auto& [id, label] : gLogEnglish ? kEnglish : kLabels)
    if (element == id) return label;
  return element;
}

std::vector<LevelUpEvent> takeLevelUpEvents() {
  std::vector<LevelUpEvent> events = std::move(gLevelUpEvents);
  gLevelUpEvents.clear();
  return events;
}

// The Cruzado stops at level 10 (the user, 2026-10-25: young Salazar's interlude class); every other class at the game's cap.
int classLevelCap(const std::string& classId) { return classId == "crusader" ? 10 : kMaxLevel; }
// Selene stops at 10 too, though a Conjurador (the user, 2026-10-25: "her level cap is 10"); every other hero at the class's cap.
int heroLevelCap(const std::string& name, const std::string& classId) {
  return name == "Selene" ? std::min(10, classLevelCap(classId)) : classLevelCap(classId);
}

void raiseToLevel(BattleUnit& u, int level, int xp) {
  const int cap = heroLevelCap(u.name, u.classId);
  while (u.level < std::min(level, cap)) levelUp(u);
  u.xp = u.level >= cap ? 0 : std::max(0, xp);
}

namespace {

void grantExp(BattleUnit& u, int amount) {
  const int cap = heroLevelCap(u.name, u.classId);
  if (u.level >= cap || amount <= 0) return;
  const int fromLevel = u.level;
  u.xp += amount;
  while (u.xp >= expToLevel(u.level) && u.level < cap) {
    u.xp -= expToLevel(u.level);
    const BattleUnit before = u;
    levelUp(u);
    gNotes.push_back(levelUpLog(before, u));
  }
  if (u.level > fromLevel) gLevelUpEvents.push_back({u.id, fromLevel, u.level});
  if (u.level >= cap) u.xp = 0;
}
void gainExp(BattleUnit& u, int targetLevel, int amount, double mul = 1, bool kill = false) {
  if (amount <= 0 || u.side != "player" || !u.alive) return;
  grantExp(u, static_cast<int>(jsRound(expForHit(u.level, targetLevel) * mul * (kill ? kKillExpBonus : 1))));
}
void gainCounterExp(BattleUnit& u) {
  if (u.side != "player" || !u.alive) return;
  grantExp(u, 1);
}

// markDead: an enemy's kill-drop roll (the loot itself is not kept yet).
void markDead(BattleUnit& u, Mulberry32& rng) {
  u.alive = false;
  if (u.classId == "hypostasis") u.cond.twinResonancePercent = 0, u.cond.twinResonanceTargets.clear();
  if (u.side != "enemy") return;
  if (u.guaranteedDrop) {
    rng();  // weightedLootPick
  } else if (rng() < kKillDropChance) {
    rng();  // weightedWeaponPick
  }
}

// staffElementalDamage / staffLifeSteal
double staffBonus(const CombatProfile& p, const std::string& element) {
  if (!p.staff) return 0;
  for (const auto& [e, v] : p.staffBonuses)
    if (e == element) return v;
  return 0;
}
void staffDrain(BattleUnit& u, int actual) {
  if (!u.combat.staff || !u.alive) return;
  const int heal = std::max(0, std::min(u.maxHp - u.hp, static_cast<int>(std::floor(actual * u.combat.staffLifeStealPct / 100))));
  if (heal > 0) u.hp += heal;
}

// spellDamage: the caster's power weighted by the spell plus its dice, never worse than a plain attack.
int spellDamage(Battle& b, size_t att, size_t foe, double mul, int roll, Mulberry32& rng) {
  const BattleUnit& a = b.units()[att];
  const BattleUnit& f = b.units()[foe];
  const Fighter A = fighterAt(b, att, a.x, a.y);
  const BattleCell &attTile = b.cell(a.x, a.y), &defTile = b.cell(f.x, f.y);
  const double spell = std::floor(powerOf(A) * mul) + roll + attTile.atk - 0 - defTile.cover;
  const double weapon = a.combat.hasWeapon ? rollDice(a.combat.dice, a.combat.faces, a.combat.bonus, rng) + a.combat.enh : 0;  // weaponRoll
  const double plain = powerOf(A) + weapon + attTile.atk - 0 - defTile.def;
  return static_cast<int>(std::max(1.0, std::floor(std::max(spell, plain))));
}

std::vector<size_t> unitsOnLine(const Battle& b, size_t caster, const std::vector<BattleHex>& line) {
  std::vector<size_t> ids;
  for (const BattleHex& t : line) {
    const int who = firstAt(b, t);
    if (who >= 0 && static_cast<size_t>(who) != caster && std::find(ids.begin(), ids.end(), static_cast<size_t>(who)) == ids.end())
      ids.push_back(static_cast<size_t>(who));
  }
  return ids;
}

bool contains(const std::vector<std::string>& list, const std::string& kind) { return std::find(list.begin(), list.end(), kind) != list.end(); }

// --- EmberEngine's own spells: helpers ---------------------------------------------------------------------------------

std::vector<BattleHex> hexesWithin(const Battle& b, BattleHex centre, int radius, bool ring = false) {
  std::vector<BattleHex> out;
  for (int y = 0; y < b.rows(); ++y)
    for (int x = 0; x < b.cols(); ++x) {
      const int d = hexDist(centre, {x, y});
      if (ring ? d == radius : d <= radius) out.push_back({x, y});
    }
  return out;
}
bool inArea(const std::vector<BattleHex>& area, BattleHex h) { return std::find(area.begin(), area.end(), h) != area.end(); }
// An area stage's hexes round a centre (areaRadius): 0 = the centre and the first two hexes beside it on the board (a size-3 body),
// N = every hex within N rings.
std::vector<BattleHex> areaTiles(const Battle& b, BattleHex centre, int stage) {
  if (stage >= 1) return hexesWithin(b, centre, stage);
  std::vector<BattleHex> out{centre};
  for (const BattleHex& n : Battle::neighbors(centre.x, centre.y)) {
    if (out.size() >= 3) break;
    if (b.inBounds(n.x, n.y)) out.push_back(n);
  }
  return out;
}
// Everyone standing on the hexes but the caster, in the battle's order (queueFrost's way); the caster's foes only unless
// bothSides.
std::vector<size_t> unitsOn(const Battle& b, size_t caster, const std::vector<BattleHex>& hexes, bool bothSides) {
  std::vector<size_t> ids;
  const std::string& side = b.units()[caster].side;
  for (size_t i = 0; i < b.units().size(); ++i) {
    const BattleUnit& t = b.units()[i];
    if (!t.alive || i == caster) continue;
    if (!bothSides && t.side == side) continue;
    if (std::any_of(hexes.begin(), hexes.end(), [&](const BattleHex& c) { return occupies(t, c.x, c.y); })) ids.push_back(i);
  }
  return ids;
}
// A hex's centre on the board plane (odd-r: odd rows half a hex to the right).
std::pair<double, double> hexCentre(BattleHex h) { return {h.x + 0.5 * (h.y & 1), h.y * (kSqrt3 / 2)}; }
// Cone of hexes from origin in direction of aim within length and opening angle
std::vector<BattleHex> coneHexes(const Battle& b, BattleHex origin, BattleHex aim, int length, float angleDegrees = 65.0f) {
  std::vector<BattleHex> out;
  if (origin == aim) return out;
  const auto [ox, oz] = hexCentre(origin);
  const auto [ax, az] = hexCentre(aim);
  const double dx = ax - ox, dz = az - oz, dl = std::hypot(dx, dz);
  const double halfAngleRad = (static_cast<double>(angleDegrees) * 0.5) * (std::numbers::pi / 180.0);
  const double minCos = std::cos(halfAngleRad);
  for (const BattleHex& h : hexesWithin(b, origin, length)) {
    if (h == origin) continue;
    const auto [hx, hz] = hexCentre(h);
    const double vx = hx - ox, vz = hz - oz, vl = std::hypot(vx, vz);
    if (vl < 1e-6) continue;
    if ((vx * dx + vz * dz) / (vl * dl) >= minCos) out.push_back(h);
  }
  return out;
}
// Pushes a one-hex unit `steps` hexes away from `from` onto free, passable ground (the hex farthest from `from`, the
// straightest when tied). False when it did not move.
bool pushAway(Battle& b, size_t unit, BattleHex from, int steps) {
  BattleUnit& u = b.units()[unit];
  if (u.size > 1 || u.footprintOffsets) return false;
  bool moved = false;
  for (int s = 0; s < steps; ++s) {
    const int here = hexDist(from, {u.x, u.y});
    const auto [fx, fz] = hexCentre(from);
    const auto [ux, uz] = hexCentre({u.x, u.y});
    const double awayX = ux - fx, awayZ = uz - fz;
    std::optional<BattleHex> best;
    int bestD = here;
    double bestDot = -1e9;
    for (const BattleHex& n : Battle::neighbors(u.x, u.y)) {
      if (!b.inBounds(n.x, n.y)) continue;
      const int d = hexDist(from, n);
      if (d <= here) continue;
      const BattleCell& c = b.cell(n.x, n.y);
      if (!c.passable || c.blocked || c.terrain == "void" || c.terrain == "water" || c.terrain == "barricade") continue;
      if (b.unitAt(n.x, n.y) >= 0) continue;
      const auto [nx, nz] = hexCentre(n);
      const double dot = (nx - ux) * awayX + (nz - uz) * awayZ;
      if (!best || d > bestD || (d == bestD && dot > bestDot)) best = n, bestD = d, bestDot = dot;
    }
    if (!best) break;
    u.x = best->x, u.y = best->y;
    moved = true;
  }
  return moved;
}
// Poisons a unit with a tier (a weaker tier never replaces a stronger one), remembering the poisoner's MAG, whether it
// spreads (Praga Rastejante) and whether it bursts on death (Peste Negra).
void applyPoison(BattleUnit& t, const std::string& tier, double mag, int spread, bool burst) {
  const PoisonTier* nt = poisonTier(tier);
  if (!nt) return;
  const PoisonTier* ot = t.poisoned ? poisonTier(t.poisonTier) : nullptr;
  if (!ot || nt->rank >= ot->rank) { t.poisonTier = tier; t.poisonMinutesLeft = ailmentDays(tier) * kMinutesPerDay; }
  t.poisoned = true;
  t.cond.poisonMag = std::max(t.cond.poisonMag, mag);
  t.cond.plagueSpread = std::max(t.cond.plagueSpread, spread);
  t.cond.plagueBurst = t.cond.plagueBurst || burst;
}
BattleEffect statusEffect(size_t unit, std::string text) {
  BattleEffect e;
  e.unit = unit;
  e.status = true;
  e.text = std::move(text);
  return e;
}
// The Cruzado's Juramento says its name the first time it wakes in a fight (it works by itself: oathActive, Battle.h).
void noteOaths(Battle& b, std::vector<BattleEffect>& out) {
  for (size_t i = 0; i < b.units().size(); ++i) {
    BattleUnit& u = b.units()[i];
    if (u.cond.oathShown || !oathActive(u)) continue;
    u.cond.oathShown = true;
    out.push_back(statusEffect(i, std::format("{} +{}% ATK", gLogEnglish ? "Oath" : "Juramento", kOathAtkPct)));
  }
}
// Imagem Espelhada (the Conjurador's): a hostile blow on a unit with illusions standing has one chance in three of striking a copy
// instead, which vanishes (the attack is spent: nothing lands). Draws one random number when a copy stands.
// Nuvem de Adagas (the Mago Negro's): an arrow or a bolt aimed at a unit with daggers left is met by one of them and never lands
// ("Interceptado"; the dagger is spent). The caller has checked the shot is an arrow and the shooter is of the other side.
bool daggerIntercepts(BattleUnit& target, size_t id, std::vector<BattleEffect>& out) {
  if (target.cond.daggers <= 0) return false;
  target.cond.daggers -= 1;
  BattleEffect m{id, 0, false, true, false, false, false};
  m.text = pick("Interceptado", "Intercepted");
  out.push_back(m);
  return true;
}
bool mirrorAbsorbs(BattleUnit& target, Mulberry32& rng, size_t id, std::vector<BattleEffect>& out) {
  if (target.cond.mirrorCopies <= 0) return false;
  if (rng() * 3.0 >= 1.0) return false;
  target.cond.mirrorCopies -= 1;
  if (target.cond.mirrorCopies <= 0) target.cond.mirrorRounds = 0;
  BattleEffect e = statusEffect(id, pick("Ilusão", "Illusion"));
  e.miss = true;  // the window shows it as a blow that found nothing; the log says why
  out.push_back(e);
  return true;
}
// Elo de Sacrifício (the Conjurador's): the unit's nearest living summon takes the hit's share instead (the rest of it is gone); the
// effects of what the summon suffers go to `out`. False when nothing stands between.
bool bondRedirects(Battle& b, size_t target, int dmg, Mulberry32& rng, std::vector<BattleEffect>& out) {
  BattleUnit& t = b.units()[target];
  if (t.cond.bondPct <= 0 || dmg <= 0) return false;
  int nearest = -1, best = 1 << 30;
  for (size_t i : summonsOf(b, target)) {
    const int d = hexDist({t.x, t.y}, {b.units()[i].x, b.units()[i].y});
    if (d < best) best = d, nearest = static_cast<int>(i);
  }
  if (nearest < 0) return false;
  BattleUnit& s = b.units()[static_cast<size_t>(nearest)];
  const int taken = std::max(0, static_cast<int>(std::floor(dmg * t.cond.bondPct / 100.0)));
  s.hp = std::max(0, s.hp - taken);
  out.push_back(statusEffect(target, pick("Elo de Sacrifício", "Sacrifice Bond")));
  BattleEffect e{static_cast<size_t>(nearest), taken, false, false, false, false, false};
  if (s.hp <= 0) markDead(s, rng), e.died = true;
  out.push_back(e);
  return true;
}
// Marca da Ruína: the marked take +pct% from everything.
int marked(const BattleUnit& t, int dmg) {
  return t.cond.markTurns > 0 ? static_cast<int>(std::floor(dmg * (1 + t.cond.markPct / 100.0))) : dmg;
}
// Maldição da Decadência: its stats at the curse's current percentage off what they were.
void applyDecay(BattleUnit& u) {
  if (!u.decayBase) u.decayBase = BattleUnit::Stats{u.atk, u.mag, u.def, u.dex, u.mov};
  const double keep = 1 - u.cond.decayPct / 100.0;
  auto r = [&](int v) { return static_cast<int>(jsRound(v * keep)); };
  u.atk = r(u.decayBase->atk), u.mag = r(u.decayBase->mag), u.def = r(u.decayBase->def), u.dex = r(u.decayBase->dex);
  u.mov = std::max(1, r(u.decayBase->mov));
}
// Tiro Paralisante (the Arqueiro's): MOV at hobblePct % off what it was, given back when the condition lifts.
void applyHobble(BattleUnit& u) {
  if (!u.hobbleBase) u.hobbleBase = u.mov;
  u.mov = std::max(1, static_cast<int>(jsRound(*u.hobbleBase * (1 - u.cond.hobblePct / 100.0))));
}
void liftHobble(BattleUnit& u) {
  if (u.hobbleBase) u.mov = *u.hobbleBase;
  u.hobbleBase.reset();
  u.cond.hobblePct = u.cond.hobbleTurns = 0;
}
// Desarmar (the Lanceiro's): ATK at disarmPct % off what it was, given back when the condition lifts.
void applyDisarm(BattleUnit& u) {
  if (!u.disarmBase) u.disarmBase = u.atk;
  u.atk = std::max(0, static_cast<int>(jsRound(*u.disarmBase * (1 - u.cond.disarmPct / 100.0))));
}
void liftDisarm(BattleUnit& u) {
  if (u.disarmBase) u.atk = *u.disarmBase;
  u.disarmBase.reset();
  u.cond.disarmPct = u.cond.disarmTurns = 0;
}
void liftDecay(BattleUnit& u) {
  if (u.decayBase) u.atk = u.decayBase->atk, u.mag = u.decayBase->mag, u.def = u.decayBase->def, u.dex = u.decayBase->dex, u.mov = u.decayBase->mov;
  u.decayBase.reset();
  u.cond.decayTurns = u.cond.decayPct = u.cond.decayCap = u.cond.decayStep = u.cond.decayDice = u.cond.decayFaces = 0;
  u.cond.decayMul = u.cond.decayMag = 0;
}
// Peste Negra: a unit dying poisoned by it leaves Veneno Maior on its neighbours of its own side.
void afterDeath(Battle& b, size_t dead, std::vector<BattleEffect>& out) {
  BattleUnit& d = b.units()[dead];
  if (!d.cond.plagueBurst || !d.poisoned) return;
  d.cond.plagueBurst = false;
  const std::vector<BattleHex> body = Battle::footprint(d, d.x, d.y);
  for (size_t i = 0; i < b.units().size(); ++i) {
    BattleUnit& t = b.units()[i];
    if (i == dead || !t.alive || t.side != d.side) continue;
    const std::vector<BattleHex> theirs = Battle::footprint(t, t.x, t.y);
    const bool adjacent = std::any_of(body.begin(), body.end(), [&](const BattleHex& p) {
      return std::any_of(theirs.begin(), theirs.end(), [&](const BattleHex& q) { return hexDist(p, q) == 1; });
    });
    if (!adjacent) continue;
    applyPoison(t, "greater", d.cond.poisonMag, 0, false);
    out.push_back(statusEffect(i, "Veneno Maior"));
  }
}
// What eats at a unit at the start of its turn (and again, at once, under Colheita de Almas: countDown = false): its
// poison (Ember's rule: the tier's dice, its resistance less the tier's penalty, the poisoner's MAG / 2 penetrating),
// its bleeding, its curse's tick and the curse's next step.
void tickConditions(Battle& b, size_t id, Mulberry32& rng, std::vector<BattleEffect>& out, bool countDown, bool withPoison = true) {
  BattleUnit& u = b.units()[id];
  auto hurt = [&](int dmg, const std::string& element, const char* cause) {
    if (!u.alive) return;
    dmg = marked(u, std::max(0, dmg));
    u.hp = std::max(0, u.hp - dmg);
    if (!element.empty()) trainResistance(u, element, std::nullopt, rng);
    BattleEffect e;
    e.unit = id, e.amount = dmg, e.cause = cause;
    if (u.hp <= 0) markDead(u, rng), e.died = true;
    out.push_back(e);
    if (!u.alive) afterDeath(b, id, out);
  };
  if (u.alive && u.poisoned && withPoison)
    if (const PoisonTier* t = poisonTier(u.poisonTier.empty() ? "lesser" : u.poisonTier)) {
      // poisonTickDamage(roll, effectivePoisonResistance(PR, tier, MAG)): rounded once, after the resistance
      const int roll = rollDice(t->dice, t->faces, 0, rng);
      const double eff = std::max(-50.0, std::min(100.0, u.combat.resistance("poison") - t->penalty - u.cond.poisonMag / 2));
      hurt(std::max(0, static_cast<int>(jsRound(roll * (1 - eff / 100)))), "poison", pick("Veneno consome", "Poison consumes"));
    }
  if (u.alive && u.cond.bleedTurns > 0) {
    hurt(rollDice(u.cond.bleedDice, u.cond.bleedFaces, 0, rng), "", pick("Sangramento fere", "Bleeding hurts"));
    if (countDown && --u.cond.bleedTurns <= 0) u.cond.bleedDice = u.cond.bleedFaces = 0;
  }
  // Milf's Acid Arrow: the acid left on the body burns again (Veneno, the caster's MAG penetrating the resistance)
  if (u.alive && u.cond.acidTurns > 0) {
    const int roll = rollDice(u.cond.acidDice, u.cond.acidFaces, 0, rng);
    hurt(static_cast<int>(std::floor(elementalDamage(roll, u.combat.resistance("poison"), u.cond.acidMag))), "poison",
         pick("Ácido corrói", "Acid burns"));
    if (countDown && --u.cond.acidTurns <= 0) u.cond.acidDice = u.cond.acidFaces = 0, u.cond.acidMag = 0;
  }
  if (u.alive && u.cond.decayTurns > 0) {
    const int roll = rollDice(u.cond.decayDice, u.cond.decayFaces, 0, rng);
    const int base = static_cast<int>(std::floor(std::floor(u.cond.decayMag / 2) * u.cond.decayMul)) + roll;
    hurt(static_cast<int>(std::floor(elementalDamage(base, u.combat.resistance("darkness"), u.cond.decayMag))), "darkness", pick("Decadência consome", "Decay consumes"));
    if (countDown && u.alive) {
      if (--u.cond.decayTurns <= 0) {
        liftDecay(u);
      } else {
        u.cond.decayPct = std::min(u.cond.decayCap, u.cond.decayPct + u.cond.decayStep);
        applyDecay(u);
      }
    }
  }
}
// A zone's hazard or tick on whoever starts a turn inside it.
void zoneEffects(Battle& b, size_t id, Mulberry32& rng, std::vector<BattleEffect>& out) {
  BattleUnit& u = b.units()[id];
  if (b.shielded(u)) return;  // a Globo de Invulnerabilidade: zones do nothing inside
  const std::vector<BattleHex> body = Battle::footprint(u, u.x, u.y);
  for (const Battle::Zone& z : std::vector<Battle::Zone>(b.zones())) {  // a copy: a death may change the list
    if (!u.alive) return;
    if (z.kind == "acidCloud") continue;
    if (z.kind == "meteor" || (z.hazardDice <= 0 && z.dice <= 0)) continue;
    if (std::none_of(body.begin(), body.end(), [&](const BattleHex& h) { return z.covers(h); })) continue;
    int dmg = 0;
    if (z.hazardDice > 0) dmg = static_cast<int>(std::floor(elementalDamage(rollDice(z.hazardDice, z.hazardFaces, 0, rng), u.combat.resistance(z.element), 0)));
    else dmg = static_cast<int>(std::floor(elementalDamage(std::floor(std::floor(z.mag / 2) * z.mul) + rollDice(z.dice, z.faces, 0, rng), u.combat.resistance(z.element), z.mag)));
    dmg = marked(u, std::max(0, dmg));
    u.hp = std::max(0, u.hp - dmg);
    trainResistance(u, z.element, std::nullopt, rng);
    BattleEffect e;
    e.unit = id, e.amount = dmg, e.cause = gLogEnglish ? elementLabelPt(z.element) + " zone hurts" : "Zona de " + elementLabelPt(z.element) + " fere";
    if (u.hp <= 0) markDead(u, rng), e.died = true;
    out.push_back(e);
    if (!u.alive) afterDeath(b, id, out);
  }
}
// Meteoro lands: the zones this caster left fall now, on everyone inside (the centre hex takes the heavier blow).
void landMeteors(Battle& b, size_t caster, Mulberry32& rng, std::vector<BattleEffect>& out) {
  BattleUnit& att = b.units()[caster];
  std::vector<int> falling;
  for (const Battle::Zone& z : b.zones())
    if (z.kind == "meteor" && z.caster == caster) falling.push_back(z.id);
  for (const int id : falling) {
    const auto it = std::find_if(b.zones().begin(), b.zones().end(), [&](const Battle::Zone& z) { return z.id == id; });
    if (it == b.zones().end()) continue;
    const Battle::Zone z = *it;
    b.removeZone(id);
    b.noteLanded(z);
    const std::vector<BattleHex> area = z.cells.empty() ? hexesWithin(b, z.centre, z.radius) : z.cells;
    bool first = true;
    for (size_t i : unitsOn(b, caster, area, true)) {
      BattleUnit& foe = b.units()[i];
      const bool centre = occupies(foe, z.centre.x, z.centre.y);
      const int roll = centre ? rollDice(z.centreDice, z.centreFaces, 0, rng) : rollDice(z.ringDice, z.ringFaces, 0, rng);
      const double base = std::floor(std::floor(z.mag / 2) * (centre ? z.centreMul : z.ringMul)) + roll - b.cell(foe.x, foe.y).cover;
      int dmg = static_cast<int>(std::floor(elementalDamage(std::max(1.0, base), foe.combat.resistance("fire"), z.mag)));
      dmg = marked(foe, std::max(1, dmg));
      foe.hp = std::max(0, foe.hp - dmg);
      trainResistance(foe, "fire", att.alive ? std::optional<int>(att.level) : std::nullopt, rng);
      if (att.alive) {
        b.noteDamage(caster, i, dmg, true);
        if (foe.side != att.side) gainExp(att, foe.level, dmg, first ? 1 : 0.5, foe.hp <= 0);
      }
      first = false;
      BattleEffect e;
      e.unit = i, e.amount = dmg, e.cause = pick("Meteoro atinge", "Meteor strikes");
      if (foe.hp <= 0) markDead(foe, rng), e.died = true;
      out.push_back(e);
      if (!foe.alive) afterDeath(b, i, out);
    }
  }
}
// The cast of one of ours (castSpell's branch): the steps to play, or nothing with the reason.
// Salto Devastador: where the caster lands to strike the foe: its own hex when the weapon already reaches it, else the
// free, passable hex beside the foe nearest to the caster (the first in the neighbours' order on a tie) within `range`
// hexes of the caster; none when there is no such hex.
std::optional<BattleHex> leapLanding(const Battle& b, size_t caster, size_t foe, int range) {
  const BattleUnit &u = b.units()[caster], &t = b.units()[foe];
  const BattleHex from{u.x, u.y};
  if (canHitFrom(b, caster, from, foe)) return from;
  std::optional<BattleHex> best;
  int bestD = 1 << 30;
  for (const BattleHex& h : Battle::neighbors(t.x, t.y)) {
    if (!b.inBounds(h.x, h.y) || !b.cell(h.x, h.y).passable || b.cell(h.x, h.y).terrain == "void" || occAt(b, h) >= 0) continue;
    const int d = hexDist(from, h);
    if (d > range || d >= bestD) continue;
    if (!canHitFrom(b, caster, h, foe)) continue;
    bestD = d, best = h;
  }
  return best;
}

// --- The Lanceiro's board moves (docs/SKILLS_LANCER.md) ----------------------------------------------------------------------
// A hex a body may be thrown, pulled or dragged onto: on the board, walkable ground, nobody on it.
bool landable(const Battle& b, BattleHex h) {
  if (!b.inBounds(h.x, h.y)) return false;
  const BattleCell& c = b.cell(h.x, h.y);
  if (!c.passable || c.blocked || c.terrain == "void" || c.terrain == "water" || c.terrain == "barricade") return false;
  return b.unitAt(h.x, h.y) < 0;
}
// One body on one hex (a bigger one cannot be thrown about).
bool oneHex(const BattleUnit& u) { return u.size <= 1 && !u.footprintOffsets; }
// What the hook can pull: a body of at most two hexes (a wolf, whose authored shape is two; the user, 2026-10-19: "why I cant pull the wolf
// with the hook? ... the max size he can pull is body type 2").
bool pullable(const BattleUnit& u) { return u.size <= 2 && Battle::footprint(u, u.x, u.y).size() <= 2; }
// Every hex of `u`'s body with its anchor on `at` is on the board, walkable and free (its own hexes count as free).
bool bodyFitsAt(const Battle& b, const BattleUnit& u, size_t self, BattleHex at) {
  for (const BattleHex& p : Battle::footprint(u, at.x, at.y)) {
    if (!b.inBounds(p.x, p.y)) return false;
    const BattleCell& c = b.cell(p.x, p.y);
    if (!c.passable || c.blocked || c.terrain == "void" || c.terrain == "water" || c.terrain == "barricade") return false;
    if (const int who = b.unitAt(p.x, p.y); who >= 0 && who != static_cast<int>(self)) return false;
  }
  return true;
}

}  // namespace

// The hex past `through` on the straight line from `from` (for neighbours: the next hex in that direction).
BattleHex hexBeyond(BattleHex from, BattleHex through) {
  const Cube a = oddrToCube(from.x, from.y), t = oddrToCube(through.x, through.y);
  return cubeToOddr(static_cast<int>(std::lround(2 * t.q - a.q)), static_cast<int>(std::lround(2 * t.r - a.r)));
}

namespace {
// The neighbour foe standing on `aim` itself, when the aim is a click on it (-1: the aim is a hex): Arremesso then throws that very foe,
// Empalar e Arrastar drags that very foe, straight away from the caster as far as it goes (the user, 2026-10-19: "should allow me to aim
// in different targets ... I can't ever fire anything where I want").
int aimedNeighbour(const Battle& b, const BattleUnit& u, BattleHex aim) {
  if (hexDist({u.x, u.y}, aim) != 1) return -1;
  const int foe = occAt(b, aim);
  return targetable(b, foe) && oneHex(b.units()[static_cast<size_t>(foe)]) ? foe : -1;
}
// The hex `steps` past `through` on the line from `from`, stopping at the board's edge.
BattleHex farAlong(const Battle& b, BattleHex from, BattleHex through, int steps) {
  BattleHex prev = from, at = through;
  for (int k = 0; k < steps; ++k) {
    const BattleHex next = hexBeyond(prev, at);
    if (!b.inBounds(next.x, next.y)) break;
    prev = at, at = next;
  }
  return at;
}
// Arremesso: the neighbour to be thrown toward `aim` (the one nearest it), its flight, where it ends and what it hits.
struct TossPlan {
  size_t foe = 0;
  std::optional<BattleHex> landing;  // where it ends (none: it never leaves its hex)
  std::optional<size_t> collide;     // the unit it lands against
  std::vector<BattleHex> tiles;      // the foe's hex, its flight, the body it hits
  int hexes = 0;                     // how far it flies
};
std::optional<TossPlan> tossPlan(const Battle& b, size_t caster, BattleHex aim, const EmberNumbers& n, std::string* why = nullptr) {
  const BattleUnit& u = b.units()[caster];
  const BattleHex from{u.x, u.y};
  auto fail = [&](const std::string& w) {
    if (why) *why = w;
    return std::optional<TossPlan>();
  };
  if (!b.inBounds(aim.x, aim.y)) return fail("Fora do mapa.");
  if (aim == from) return fail("Escolha para onde lançar o inimigo vizinho.");
  std::optional<TossPlan> best;
  int bestD = 1 << 30;
  const int aimed = aimedNeighbour(b, u, aim);  // a click on the neighbour itself: that one, straight away from the caster
  for (const BattleHex& h : Battle::neighbors(u.x, u.y)) {
    const int foe = occAt(b, h);
    if (!targetable(b, foe) || !oneHex(b.units()[static_cast<size_t>(foe)])) continue;
    if (aimed >= 0 && foe != aimed) continue;
    const BattleHex goal = aimed >= 0 ? farAlong(b, from, h, n.range) : aim;
    const int d = hexDist(h, goal);
    if (d < 1 || d > n.range || d >= bestD) continue;
    const std::vector<BattleHex> line = hexLine(h, goal);
    if (std::any_of(line.begin(), line.end(), [&](const BattleHex& c) { return c == from; })) continue;  // never through the thrower
    TossPlan p;
    p.foe = static_cast<size_t>(foe);
    p.tiles.push_back(h);
    BattleHex at = h;
    for (size_t k = 1; k < line.size(); ++k) {
      const BattleHex& c = line[k];
      if (!b.inBounds(c.x, c.y)) break;
      if (const int who = b.unitAt(c.x, c.y); who >= 0) {
        p.collide = static_cast<size_t>(who);
        p.tiles.push_back(c);
        break;
      }
      if (!landable(b, c)) break;
      at = c, p.tiles.push_back(c), ++p.hexes;
    }
    if (p.hexes == 0 && !p.collide) continue;  // nowhere to go that way
    if (p.hexes > 0) p.landing = at;
    best = p, bestD = d;
  }
  if (!best) return fail(std::format("Escolha um hex a até {} hexes de um inimigo vizinho, sem passar por você.", n.range));
  return best;
}
// Gancho: the foe hooked at `aim` and the free hex on the line it is pulled to (the nearest to the caster).
struct HookPlan {
  size_t foe = 0;
  BattleHex dest;
  std::vector<BattleHex> line;
};
std::optional<HookPlan> hookPlan(const Battle& b, size_t caster, BattleHex aim, const EmberNumbers& n, std::string* why = nullptr) {
  const BattleUnit& u = b.units()[caster];
  const BattleHex from{u.x, u.y};
  auto fail = [&](const std::string& w) {
    if (why) *why = w;
    return std::optional<HookPlan>();
  };
  if (!b.inBounds(aim.x, aim.y)) return fail("Fora do mapa.");
  const int foe = occAt(b, aim);
  if (!targetable(b, foe)) return fail(foe < 0 ? "Não há unidade na casa selecionada." : "Escolha um inimigo visível.");
  if (!pullable(b.units()[static_cast<size_t>(foe)])) return fail("Grande demais para ser puxado.");
  const int d = hexDist(from, aim);
  if (d < 2) return fail("Alvo perto demais: o gancho pega a 2 hexes ou mais.");
  if (d > n.range) return fail(std::format("Alvo fora de alcance (máximo {} hexes).", n.range));
  if (!clearShot(b, from, aim, true)) return fail("O gancho está bloqueado.");
  HookPlan p;
  p.foe = static_cast<size_t>(foe);
  p.line = hexLine(from, aim);
  for (size_t k = 1; k + 1 < p.line.size(); ++k)
    if (bodyFitsAt(b, b.units()[static_cast<size_t>(foe)], static_cast<size_t>(foe), p.line[k])) {
      p.dest = p.line[k];
      return p;
    }
  return fail("Não há espaço para puxá-lo até você.");
}
// Salto de Vara: the hex behind the neighbour at `aim` (on the line through it), where the caster lands.
std::optional<BattleHex> vaultLanding(const Battle& b, size_t caster, BattleHex aim, std::string* why = nullptr) {
  const BattleUnit& u = b.units()[caster];
  auto fail = [&](const char* w) {
    if (why) *why = w;
    return std::optional<BattleHex>();
  };
  if (!b.inBounds(aim.x, aim.y)) return fail("Fora do mapa.");
  const int foe = occAt(b, aim);
  if (!targetable(b, foe)) return fail(foe < 0 ? "Não há unidade na casa selecionada." : "Escolha um inimigo visível.");
  if (hexDist({u.x, u.y}, aim) != 1) return fail("O salto passa por cima de um inimigo vizinho.");
  if (!oneHex(u) || !oneHex(b.units()[static_cast<size_t>(foe)])) return fail("Não dá para saltar por cima desse inimigo.");
  const BattleHex landing = hexBeyond({u.x, u.y}, aim);
  if (!landable(b, landing)) return fail("Não há hex livre atrás do inimigo.");
  return landing;
}
// Troca de Posto: the ally at `aim` the caster changes places with (-1 with the reason).
int swapAlly(const Battle& b, size_t caster, BattleHex aim, const EmberNumbers& n, std::string* why = nullptr) {
  const BattleUnit& u = b.units()[caster];
  auto fail = [&](const std::string& w) {
    if (why) *why = w;
    return -1;
  };
  if (!b.inBounds(aim.x, aim.y)) return fail("Fora do mapa.");
  const int ally = occAt(b, aim);
  if (ally < 0) return fail("Não há aliado na casa selecionada.");
  const BattleUnit& a = b.units()[static_cast<size_t>(ally)];
  if (ally == static_cast<int>(caster) || !a.alive || a.side != u.side) return fail("Escolha um aliado para trocar de lugar.");
  if (!oneHex(u) || !oneHex(a)) return fail("Não dá para trocar de lugar com esse aliado.");
  if (hexDist({u.x, u.y}, aim) > n.range) return fail(std::format("Aliado fora de alcance (máximo {} hexes).", n.range));
  return ally;
}
// Empalar e Arrastar: the neighbour dragged in a straight line away from the caster until `aim`; the caster follows one hex behind.
struct DragPlan {
  size_t foe = 0;
  BattleHex foeTo, casterTo;
  std::vector<BattleHex> tiles;  // the foe's hex and the hexes it is dragged over
  int hexes = 0;
};
std::optional<DragPlan> dragPlan(const Battle& b, size_t caster, BattleHex aim, const EmberNumbers& n, std::string* why = nullptr) {
  const BattleUnit& u = b.units()[caster];
  const BattleHex from{u.x, u.y};
  auto fail = [&](const std::string& w) {
    if (why) *why = w;
    return std::optional<DragPlan>();
  };
  if (!b.inBounds(aim.x, aim.y)) return fail("Fora do mapa.");
  if (!oneHex(u)) return fail("Não dá para arrastar ninguém assim.");
  const int aimed = aimedNeighbour(b, u, aim);  // a click on the neighbour itself: dragged as far as the line stays free
  for (const BattleHex& h : Battle::neighbors(u.x, u.y)) {
    const int foe = occAt(b, h);
    if (!targetable(b, foe) || !oneHex(b.units()[static_cast<size_t>(foe)])) continue;
    if (aimed >= 0 && foe != aimed) continue;
    DragPlan p;
    p.foe = static_cast<size_t>(foe);
    p.tiles.push_back(h);
    BattleHex prev = from, at = h;
    for (int k = 0; k < n.length; ++k) {
      const BattleHex next = hexBeyond(prev, at);
      if (!landable(b, next)) break;
      prev = at, at = next;
      p.tiles.push_back(at), ++p.hexes;
      if (aimed < 0 && at == aim) {
        p.foeTo = at, p.casterTo = prev;
        return p;
      }
    }
    if (aimed >= 0 && p.hexes > 0) {
      p.foeTo = at, p.casterTo = prev;
      return p;
    }
    if (aimed >= 0) return fail("Não há espaço livre atrás dele para arrastá-lo.");
  }
  return fail(std::format("Escolha um inimigo vizinho ou um hex em linha reta atrás dele, a até {} hexes.", n.length));
}

std::optional<std::vector<BattleStep>> castEmber(Battle& b, size_t caster, const std::string& kind, const std::vector<BattleHex>& cells, std::string* error) {
  BattleUnit& u = b.units()[caster];
  auto fail = [&](const std::string& why) -> std::optional<std::vector<BattleStep>> {
    if (error) *error = why;
    return std::nullopt;
  };
  const EmberNumbers n = emberNumbers(kind, u.level);
  const BattleHex from{u.x, u.y}, cell = cells[0];
  std::vector<BattleStep> steps;
  BattleStep s;
  s.att = caster, s.kind = kind;
  s.dice = n.dice, s.faces = n.faces, s.bonus = 0, s.spellMul = n.mul;
  auto spend = [&] { spendTier(u, kind); };
  if (emberBoltSpell(kind) && kind != "wrathOfTheSkies") {
    const int foe = occAt(b, cell);
    if (foe < 0) return fail("Não há inimigo visível nessa casa.");
    s.tiles = {cell}, s.ids = {static_cast<size_t>(foe)};
    if (kind == "markOfRuin") s.markPct = n.pct, s.markTurns = n.turns;
    else if (kind == "creepingPlague") s.poisonTier = n.tier, s.plagueSpread = n.spread;
    else if (kind == "lifeDrain") s.drainPct = n.pct;
    // (What each of the day's spells adds over the older spell it resembled: the user, 2026-11-27, "voce vai ter que fazer as dupes
    // valerem a pena com novos efeitos no jogo sem mudar os graficos", "versoes melhoradas de tier maior qualquer coisa para valer a
    // pena". Lança de Brasa: the wound keeps burning (the bleed: damage a turn, heals halved). Fagulha: the foe is marked. Prisão
    // d'Água: it cannot cast while it drowns. Estilhaço de Gelo: it cannot counter.)
    else if (kind == "geyser") s.push = n.push;
    else if (kind == "emberLance") s.bleedDice = n.tickDice, s.bleedFaces = n.tickFaces, s.bleedTurnsDice = n.durDice, s.bleedTurnsFaces = n.durFaces;
    else if (kind == "emberSpit") s.markPct = n.pct, s.markTurns = n.turns;
    else if (kind == "iceShard") s.hobblePct = n.pct, s.hobbleTurns = n.turns, s.stagger = true;
    else if (kind == "iceShackle") s.hobblePct = n.pct, s.hobbleTurns = n.turns;
    else if (kind == "shatter") s.perTargetMul = {b.units()[static_cast<size_t>(foe)].cond.hobblePct > 0 ? n.tickMul : 1.0};
    else if (kind == "waterPrison") s.hobblePct = n.pct, s.hobbleTurns = n.turns, s.silenceTurns = n.rounds;
    else if (kind == "bloodEmber") {
      s.lifeCost = bloodPrice(u, n);
      if (u.hp <= s.lifeCost) return fail(std::format("Vida insuficiente para o sacrifício ({} HP).", s.lifeCost));
    }
    else if (kind == "hemorrhage") s.bleedDice = n.tickDice, s.bleedFaces = n.tickFaces, s.bleedTurnsDice = n.durDice, s.bleedTurnsFaces = n.durFaces;
    else if (kind == "devouringVoid") s.execPct = n.pct, s.shredDarkness = n.spread;
    else if (kind == "curseOfDecay")
      s.decayStep = n.spread, s.decayCap = n.pct, s.decayTurns = n.turns, s.decayDice = n.tickDice, s.decayFaces = n.tickFaces, s.decayMul = n.tickMul;
    else if (kind == "chainLightning") {
      // The chain: from each struck unit to the nearest foe within reach not struck yet, each jump weaker.
      s.perTargetMul = {1.0};
      BattleHex last = cell;
      for (int j = 0; j < n.jumps; ++j) {
        int next = -1, bestD = 1 << 30;
        for (size_t i = 0; i < b.units().size(); ++i) {
          const BattleUnit& t = b.units()[i];
          if (!t.alive || t.side == u.side || std::find(s.ids.begin(), s.ids.end(), i) != s.ids.end()) continue;
          const int d = hexDist(last, {t.x, t.y});
          if (d >= 1 && d <= n.length && d < bestD) bestD = d, next = static_cast<int>(i);
        }
        if (next < 0) break;
        s.ids.push_back(static_cast<size_t>(next));
        s.tiles.push_back({b.units()[static_cast<size_t>(next)].x, b.units()[static_cast<size_t>(next)].y});
        s.perTargetMul.push_back(s.perTargetMul.back() * (1 - n.decay));
        last = s.tiles.back();
      }
    }
    spend();
    steps.push_back(s);
  } else if (kind == "wrathOfTheSkies") {
    // One bolt per aimed hex, each with its own roll and Relâmpago Maior's echo (castMagicMissile's way).
    std::vector<std::pair<size_t, BattleHex>> bolts;
    for (const BattleHex& c : cells) {
      const int foe = occAt(b, c);
      if (foe < 0) return fail("Não há inimigo visível nessa casa.");
      bolts.emplace_back(static_cast<size_t>(foe), c);
    }
    spend();
    for (const auto& [foe, c] : bolts) {
      BattleStep m = s;
      m.tiles = {c}, m.ids = {foe};
      m.echo = BattleUnit::Echo{2, 12, 8, 0};
      steps.push_back(m);
    }
  } else if (kind == "circleOfHealing") {
    // Holy light over an area: every ally standing in it (the caster too) heals its own roll of the cure's formula. A Heal step
    // with the whole list in `ids` (def = the caster: nobody to turn to).
    const std::vector<BattleHex> area = areaTiles(b, cell, n.radius);
    s.type = BattleStep::Type::Heal;
    s.def = caster;
    s.tiles = area;
    for (size_t i = 0; i < b.units().size(); ++i) {
      const BattleUnit& t = b.units()[i];
      if (!t.alive || t.side != u.side) continue;
      if (!b.debugFreeCast() && t.hp >= t.maxHp) continue;  // the cures' rule: only the hurt are healed (nothing to say for the rest)
      if (std::any_of(area.begin(), area.end(), [&](const BattleHex& c) { return occupies(t, c.x, c.y); })) s.ids.push_back(i);
    }
    if (s.ids.empty()) return fail("Não há aliado ferido nessa área.");
    spend();
    steps.push_back(s);
  } else if (kind == "placeSwap") {
    // Troca de Lugar (the Conjurador's): places changed with an ally or a summon in reach; nothing else.
    std::string why;
    const int ally = swapAlly(b, caster, cell, n, &why);
    if (ally < 0) return fail(why);
    spend();
    s.type = BattleStep::Type::Effect;
    s.ids = {static_cast<size_t>(ally)}, s.tiles = {cell, from};
    s.dice = 0, s.spellMul = 1;
    steps.push_back(s);
  } else if (kind == "boneLance") {
    // Lances of bone burst from the ground along the line, foes only: Escuridão, and every foe struck is Empalado (it cannot move);
    // its talent: the bones burst at the far end, the end's other neighbours take a share.
    const std::vector<BattleHex> line = boneLine(b, from, cell, n.length);
    if (line.empty()) return fail("Escolha uma reta a partir do personagem.");
    s.tiles = line;
    s.ids = unitsOn(b, caster, line, false);
    s.hobblePct = 100, s.hobbleTurns = n.turns;
    spend();
    steps.push_back(s);
    if (n.pct > 0) {
      const BattleHex end = line.back();
      BattleStep w;
      w.type = BattleStep::Type::Spell, w.att = caster, w.kind = kind;
      for (const BattleHex& h : Battle::neighbors(end.x, end.y))
        if (b.inBounds(h.x, h.y) && std::none_of(line.begin(), line.end(), [&](const BattleHex& l) { return l == h; })) w.tiles.push_back(h);
      w.dice = n.dice, w.faces = n.faces, w.bonus = 0, w.spellMul = n.mul;
      for (size_t id : unitsOn(b, caster, w.tiles, false))
        if (std::find(s.ids.begin(), s.ids.end(), id) == s.ids.end()) w.ids.push_back(id), w.perTargetMul.push_back(n.pct / 100.0);
      if (!w.ids.empty()) steps.push_back(w);
    }
  } else if (kind == "arcaneReflection") {
    // A ward on the caster: the first hostile spell to reach it while it lasts goes back to its caster in part (its talent heals a share).
    if (!(cell == from)) return fail("Esta magia não precisa de alvo.");
    spend();
    s.type = BattleStep::Type::Effect;
    s.ids = {caster}, s.tiles = {from};
    s.dice = 0, s.spellMul = 1;
    s.reflectTurns = n.turns, s.reflectPct = n.pct, s.reflectHealPct = n.spread;
    steps.push_back(s);
  } else if (kind == "mirrorImage") {
    // Illusions round an ally (the caster itself too) for some rounds.
    const int ally = occAt(b, cell);
    if (ally < 0 || !b.units()[static_cast<size_t>(ally)].alive || b.units()[static_cast<size_t>(ally)].side != u.side) return fail("Escolha um aliado.");
    if (hexDist(from, cell) > n.range) return fail(std::format("Aliado fora de alcance (máximo {} hexes).", n.range));
    spend();
    s.type = BattleStep::Type::Effect;
    s.ids = {static_cast<size_t>(ally)}, s.tiles = {cell};
    s.dice = 0, s.spellMul = 1;
    s.mirrorCopies = n.count, s.mirrorRounds = n.rounds;
    steps.push_back(s);
  } else if (kind == "detonateSummon") {
    // One of the caster's own summons blows up: everyone within the radius of it (both sides) takes the roll; the summon is gone.
    const int summon = ownSummonAt(b, caster, cell);
    if (summon < 0) return fail("Escolha uma invocação sua.");
    if (hexDist(from, cell) > n.range) return fail(std::format("Invocação fora de alcance (máximo {} hexes).", n.range));
    const BattleUnit& sm = b.units()[static_cast<size_t>(summon)];
    const std::vector<BattleHex> area = areaTiles(b, {sm.x, sm.y}, n.radius);
    s.tiles = area;
    for (size_t id : unitsOn(b, caster, area, true))
      if (id != static_cast<size_t>(summon)) s.ids.push_back(id);
    s.sacrifice = static_cast<size_t>(summon);
    spend();
    steps.push_back(s);
  } else if (kind == "cloudOfDaggers") {
    // The Mago Negro's: the daggers circle the caster until used or the fight ends; cast again, they are the whole count once more
    // (never added up).
    if (!(cell == from)) return fail("Esta magia não precisa de alvo.");
    spend();
    s.type = BattleStep::Type::Effect;
    s.ids = {caster}, s.tiles = {from};
    s.dice = 0, s.spellMul = 1;
    s.daggers = n.count;
    steps.push_back(s);
  } else if (kind == "dispelMagic") {
    // Over an area: the foes in it lose their spells' blessings, the allies their spells' afflictions, the foes' zones touching it are
    // erased. No damage, no line of fire.
    if (hexDist(from, cell) > n.range) return fail(std::format("Fora de alcance (máximo {} hexes).", n.range));
    spend();
    s.type = BattleStep::Type::Effect;
    s.tiles = hexesWithin(b, cell, n.radius);
    s.ids = unitsOn(b, caster, s.tiles, true);
    if (std::any_of(s.tiles.begin(), s.tiles.end(), [&](const BattleHex& h) { return h == from; })) s.ids.push_back(caster);  // himself too
    s.dice = 0, s.spellMul = 1;
    steps.push_back(s);
  } else if (kind == "globeOfInvulnerability") {
    // The bubble round the caster, fixed where it was cast (the stage shows the area first: spellSelfArea).
    if (!(cell == from)) return fail("Esta magia não precisa de alvo.");
    spend();
    s.type = BattleStep::Type::Effect;
    s.tiles = hexesWithin(b, from, n.radius);
    s.dice = 0, s.spellMul = 1;
    s.globeRadius = n.radius, s.globeRounds = n.rounds, s.globeTier = n.pct;
    steps.push_back(s);
  } else if (kind == "sacrificeBond") {
    // On the caster, for the rest of the fight: what hits it goes to its nearest summon.
    if (!(cell == from)) return fail("Esta magia não precisa de alvo.");
    spend();
    s.type = BattleStep::Type::Effect;
    s.ids = summonsOf(b, caster), s.tiles = {from};  // the summons it chains to (the window shows them); the bond itself is the caster's
    s.dice = 0, s.spellMul = 1;
    s.bondPct = n.pct;
    steps.push_back(s);
  } else if (kind == "empowerSummons") {
    // Every living summon of the caster, stronger for some rounds.
    if (!(cell == from)) return fail("Esta magia não precisa de alvo.");
    s.ids = summonsOf(b, caster);
    if (s.ids.empty()) return fail("Nenhuma invocação em campo.");
    spend();
    s.type = BattleStep::Type::Effect;
    s.tiles = {from};
    s.dice = 0, s.spellMul = 1;
    s.empowerPct = n.pct, s.empowerRounds = n.rounds;
    steps.push_back(s);
  } else if (kind == "resurrection") {
    // The fallen ally on the hex beside the caster stands again with its own roll of HP and acts on its next turn.
    const int fallen = fallenAllyAt(b, caster, cell);
    if (fallen < 0) return fail("Não há aliado caído nessa casa.");
    if (occAt(b, cell) >= 0) return fail("Alguém está sobre o aliado caído.");
    spend();
    s.type = BattleStep::Type::Heal;
    s.def = static_cast<size_t>(fallen);
    s.tiles = {cell};
    steps.push_back(s);
  } else if (emberAreaSpell(kind)) {
    const std::vector<BattleHex> area = areaTiles(b, cell, n.radius);
    s.tiles = area;
    if (kind == "meteor") {
      s.delayed = true;  // its zone is laid at the impact; it falls at the caster's next turn
    } else if (kind == "shroudOfShadows") {
      s.dice = 0, s.spellMul = 0;  // the zone alone (laid at the impact)
    } else {
      s.ids = unitsOn(b, caster, area, emberBothSides(kind));
      if (kind == "judgment")  // the undead take the heavier weight
        for (size_t id : s.ids) s.perTargetMul.push_back(b.units()[id].undead ? n.tickMul : 1.0);
      if (kind == "nightmare") {  // a sleeper takes double (the hit's own +25 % on a sleeper folded in), and each struck foe may be afraid
        for (size_t id : s.ids) s.perTargetMul.push_back(b.units()[id].asleep ? n.tickMul / 1.25 : 1.0);  // 1.25 = kWebSleepBonusDamage (SpellsCore.inc)
        s.fearPct = n.pct, s.fearTurns = n.turns;
      }
      if (kind == "deluge") s.push = n.push;
      if (kind == "maelstrom" || kind == "hail" || kind == "iceAge" || kind == "frostNova") s.hobblePct = n.pct, s.hobbleTurns = n.turns;
      // What each adds over the older spell it resembled (the user, 2026-11-27: the note in the one-foe spells above). Chuva de
      // Brasas, Turbilhão, Era do Gelo: the struck are marked (more damage from any source: the summons', the party's). Estouro de
      // Brasa, Cataclismo, Granizo: each struck foe may be afraid. Cataclismo marks too. Gêiseres de Salmoura: salt in the wounds
      // (the bleed). Dilúvio, Explosão Gélida: knocked off their feet, they cannot counter.
      if (kind == "emberRain" || kind == "maelstrom" || kind == "iceAge" || kind == "emberCataclysm") s.markPct = n.spread, s.markTurns = 2;
      if (kind == "emberBurst" || kind == "emberCataclysm" || kind == "hail") s.fearPct = n.jumps, s.fearTurns = kind == "emberCataclysm" ? 2 : 1;
      if (kind == "brineGeysers") s.bleedDice = n.tickDice, s.bleedFaces = n.tickFaces, s.bleedTurnsDice = n.durDice, s.bleedTurnsFaces = n.durFaces;
      if (kind == "deluge" || kind == "frostNova") s.stagger = true;
      if (kind == "profaneSilence") s.silenceTurns = n.turns;
      else if (kind == "blackPestilence") s.poisonTier = n.tier, s.plagueBurst = true;
      else if (kind == "soulHarvest") s.harvest = true, s.harvestHealPct = n.pct;
      else if (kind == "thunderstorm") {
        s.echoDice = n.tickDice, s.echoFaces = n.tickFaces, s.echoBonus = n.bonus;
        for (size_t id : s.ids) {
          const BattleUnit& t = b.units()[id];
          for (size_t i = 0; i < b.units().size(); ++i) {
            const BattleUnit& v = b.units()[i];
            if (!v.alive || v.side == u.side || i == caster) continue;
            if (std::find(s.ids.begin(), s.ids.end(), i) != s.ids.end() || std::find(s.echoIds.begin(), s.echoIds.end(), i) != s.echoIds.end()) continue;
            if (hexDist({t.x, t.y}, {v.x, v.y}) == 1) {
              s.echoIds.push_back(i);
              break;
            }
          }
        }
      } else if (kind == "absoluteZero") {
        for (size_t id : s.ids) s.perTargetMul.push_back(b.inZoneOf(b.units()[id], "ice") ? 1.5 : 1.0);
      }
    }
    spend();
    steps.push_back(s);
  } else if (kind == "eruption") {
    if (!(cell == from)) return fail("Esta magia não precisa de alvo.");
    const std::vector<BattleHex> area = areaTiles(b, from, n.radius);
    s.tiles = area;
    s.ids = unitsOn(b, caster, area, false);
    spend();
    steps.push_back(s);
  } else if (kind == "iceLance") {
    const std::vector<BattleHex> line = piercingRay(b, from, cell);
    if (line.empty()) return fail("Escolha uma reta válida.");
    s.ids = unitsOnLine(b, caster, line);
    s.tiles = line;
    for (size_t k = 0; k < s.ids.size(); ++k) s.perTargetMul.push_back(k == 0 ? 1.0 : n.pct / 100.0);
    spend();
    steps.push_back(s);
  } else if (kind == "tidalWave" || kind == "tsunami") {
    const std::vector<BattleHex> cone = coneHexes(b, from, cell, n.length);
    if (cone.empty()) return fail("Escolha uma direção a partir do personagem.");
    s.tiles = cone;
    s.ids = unitsOn(b, caster, cone, false);
    s.push = n.push;
    if (kind == "tsunami") s.hobblePct = n.pct, s.hobbleTurns = n.turns;  // what it adds over the Maremoto: the swept are left slowed
    spend();
    steps.push_back(s);
  } else if (kind == "glacialGale") {
    const std::vector<BattleHex> cone = coneHexes(b, from, cell, n.length);
    if (cone.empty()) return fail("Escolha uma direção a partir do personagem.");
    s.tiles = cone;
    s.ids = unitsOn(b, caster, cone, true);
    s.push = n.push;
    spend();
    steps.push_back(s);
  } else if (kind == "steelWhirlwind") {
    // One turn of the blade: a weapon blow (+ the bonus dice) on every foe round the caster; nobody strikes back.
    if (!(cell == from)) return fail("Esta habilidade gira em volta de quem a usa.");
    std::vector<BattleHex> ring = hexesWithin(b, from, n.radius);
    std::erase_if(ring, [&](const BattleHex& h) { return h == from; });
    s.tiles = ring;
    s.ids = unitsOn(b, caster, ring, false);
    s.dice = 0, s.spellMul = 1;
    s.weaponBonusDice = n.dice, s.weaponBonusFaces = n.faces, s.weaponBonusBonus = 0;
    s.dmgMul = n.mul;
    if (hasTalent(kind, u.level)) s.bleedDice = 1, s.bleedFaces = 6, s.bleedTurnsDice = 1, s.bleedTurnsFaces = 3;  // Lâminas Abertas
    spend();
    steps.push_back(s);
  } else if (kind == "guardBreak") {
    // A weapon blow (+ the bonus dice) on a foe in reach that leaves its guard broken: DEF down for some of its turns.
    const int foe = occAt(b, cell);
    if (foe < 0 || !targetable(b, foe)) return fail("Escolha um inimigo visível.");
    if (!canHitFrom(b, caster, from, static_cast<size_t>(foe))) return fail("Esse inimigo não está ao alcance da arma.");
    spend();
    s.type = BattleStep::Type::Combat, s.def = static_cast<size_t>(foe);
    s.dice = 0, s.spellMul = 1;
    s.bonusDice = n.faces, s.bonusDiceCount = n.dice, s.bonusFlat = 0;
    s.sunderPct = n.pct, s.sunderTurns = n.turns;
    s.dmgMul = n.mul;
    s.noCounter = hasTalent(kind, u.level);  // Sem Resposta
    steps.push_back(s);
  } else if (kind == "holyStrike") {
    // The Cruzado's: a weapon blow on a foe in reach that adds holy dice when it lands (x1.5 on an undead).
    const int foe = occAt(b, cell);
    if (foe < 0 || !targetable(b, foe)) return fail("Escolha um inimigo visível.");
    if (!canHitFrom(b, caster, from, static_cast<size_t>(foe))) return fail("Esse inimigo não está ao alcance da arma.");
    spend();
    s.type = BattleStep::Type::Combat, s.def = static_cast<size_t>(foe);
    s.dice = 0, s.spellMul = 1;
    s.holyDice = n.dice, s.holyFaces = n.faces, s.holyUndeadMul = n.tickMul;
    steps.push_back(s);
  } else if (kind == "arcaneBlade") {
    // Selene's: a blow of her weapon on a foe in the blade's reach; landed, it leaves the arcane mark (it bursts if the foe walks).
    const int foe = occAt(b, cell);
    if (foe < 0 || !targetable(b, foe)) return fail("Escolha um inimigo visível.");
    if (!besideUnit(b, from, static_cast<size_t>(foe), n.range)) return fail(std::format("Alvo fora de alcance (máximo {} hexes).", n.range));
    spend();
    s.type = BattleStep::Type::Combat, s.def = static_cast<size_t>(foe);
    s.dice = 0, s.spellMul = 1;
    s.arcaneMarkDice = n.dice, s.arcaneMarkFaces = n.faces, s.arcaneMarkTurns = n.turns;
    steps.push_back(s);
  } else if (kind == "holyTouch") {
    // The Cruzado's: an ally beside him heals the cure's formula (MAG/2 x mul + the dice).
    const int ally = occAt(b, cell);
    if (ally < 0 || static_cast<size_t>(ally) == caster || b.units()[static_cast<size_t>(ally)].side != u.side) return fail("Escolha um aliado ao lado.");
    if (hexDist(from, cell) > n.range) return fail("O aliado precisa estar ao lado.");
    spend();
    s.type = BattleStep::Type::Heal;
    s.def = static_cast<size_t>(ally);
    s.tiles = {cell};
    steps.push_back(s);
  } else if (kind == "crusaderMantle") {
    // The Cruzado's: he and every ally within the radius add holy dice to each weapon blow for some of their turns.
    if (!(cell == from)) return fail("Esta magia não precisa de alvo.");
    const std::vector<BattleHex> area = hexesWithin(b, from, n.radius);
    s.type = BattleStep::Type::Effect;
    s.tiles = area;
    s.dice = 0, s.spellMul = 1;
    for (size_t i = 0; i < b.units().size(); ++i) {
      const BattleUnit& t = b.units()[i];
      if (t.alive && t.side == u.side && std::any_of(area.begin(), area.end(), [&](const BattleHex& c) { return occupies(t, c.x, c.y); })) s.ids.push_back(i);
    }
    s.mantleTurns = n.turns, s.mantleDice = n.dice, s.mantleFaces = n.faces;
    spend();
    steps.push_back(s);
  } else if (kind == "warCry") {
    // Around the caster: every ally (itself too) rallied for some of its turns; from level 22 the foes in the radius are afraid.
    if (!(cell == from)) return fail("Esta habilidade não precisa de alvo.");
    const std::vector<BattleHex> area = hexesWithin(b, from, n.radius);
    s.type = BattleStep::Type::Effect;
    s.tiles = area;
    s.dice = 0, s.spellMul = 1;
    for (size_t i = 0; i < b.units().size(); ++i) {
      const BattleUnit& t = b.units()[i];
      if (!t.alive) continue;
      const bool inside = std::any_of(area.begin(), area.end(), [&](const BattleHex& c) { return occupies(t, c.x, c.y); });
      if (!inside) continue;
      if (t.side == u.side) s.ids.push_back(i);
      else if (n.spread > 0 && t.side != "neutral") s.fearIds.push_back(i);
    }
    s.rallyPct = n.pct, s.rallyTurns = n.turns, s.fearTurns = n.spread;
    spend();
    steps.push_back(s);
  } else if (kind == "leapingStrike") {
    // A leap over everything onto a free hex beside the foe, then the blow (x mul, + the bonus dice; nobody strikes back);
    // from level 25 a shockwave: the landing's other neighbours take half a weapon roll each.
    const int foe = occAt(b, cell);
    if (foe < 0 || !targetable(b, foe)) return fail("Escolha um inimigo visível.");
    const std::optional<BattleHex> landing = leapLanding(b, caster, static_cast<size_t>(foe), n.range);
    if (!landing) return fail("Não há hex livre ao lado do alvo ao alcance do salto.");
    spend();
    if (!(*landing == from)) {
      BattleStep m;
      m.type = BattleStep::Type::Move, m.att = caster, m.kind = kind;
      m.path = {from, *landing};
      steps.push_back(m);
    }
    BattleStep c;
    c.type = BattleStep::Type::Combat, c.att = caster, c.def = static_cast<size_t>(foe), c.kind = kind, c.noCounter = true;
    c.dmgMul = n.mul;
    c.bonusDice = n.faces, c.bonusDiceCount = n.dice, c.bonusFlat = n.bonus;
    steps.push_back(c);
    if (n.pct > 0) {
      std::vector<BattleHex> ring;
      for (const BattleHex& h : Battle::neighbors(landing->x, landing->y))
        if (b.inBounds(h.x, h.y)) ring.push_back(h);
      BattleStep w;
      w.type = BattleStep::Type::Spell, w.att = caster, w.kind = kind;
      w.tiles = ring;
      w.dice = 0, w.spellMul = 1;
      for (size_t id : unitsOn(b, caster, ring, false))
        if (id != static_cast<size_t>(foe)) w.ids.push_back(id), w.perTargetMul.push_back(n.pct / 100.0);
      if (!w.ids.empty()) steps.push_back(w);
    }
  } else if (kind == "spearToss") {
    // The lance under the neighbour: a lance blow (x mul + the dice); on a hit the body flies to the chosen hex, and against
    // whoever stands in the way: both take the collision dice.
    std::string why;
    const std::optional<TossPlan> p = tossPlan(b, caster, cell, n, &why);
    if (!p) return fail(why);
    spend();
    s.ids = {p->foe}, s.tiles = p->tiles;
    s.dice = 0, s.spellMul = 1, s.dmgMul = n.mul;
    s.weaponBonusDice = n.dice, s.weaponBonusFaces = n.faces, s.weaponBonusBonus = n.bonus;
    s.throwTo = p->landing, s.arc = 1.4f + 0.25f * static_cast<float>(p->hexes);
    s.collideWith = p->collide, s.collideDice = n.tickDice, s.collideFaces = n.tickFaces;
    steps.push_back(s);
  } else if (kind == "hookPull") {
    // The hook on a foe 2+ hexes away: a lance blow (x mul + the dice); on a hit it is dragged to the free hex nearest the
    // caster on the line, off its feet (no counter until its next turn).
    std::string why;
    const std::optional<HookPlan> p = hookPlan(b, caster, cell, n, &why);
    if (!p) return fail(why);
    spend();
    s.ids = {p->foe}, s.tiles = p->line;
    s.dice = 0, s.spellMul = 1, s.dmgMul = n.mul;
    s.weaponBonusDice = n.dice, s.weaponBonusFaces = n.faces, s.weaponBonusBonus = 0;
    s.throwTo = p->dest, s.arc = 0.0f;
    s.stagger = true, s.staggerTurns = n.turns;
    if (hasTalent(kind, u.level)) s.hobblePct = 30, s.hobbleTurns = 1;  // Gancho Farpado
    steps.push_back(s);
  } else if (kind == "poleVault") {
    // Over the neighbour onto the hex behind it, then the blow from behind (x mul + the dice; the rear bonus is sure; no counter).
    std::string why;
    const int foe = occAt(b, cell);
    const std::optional<BattleHex> landing = vaultLanding(b, caster, cell, &why);
    if (!landing || foe < 0) return fail(why);
    spend();
    BattleStep m;
    m.type = BattleStep::Type::Move, m.att = caster, m.kind = kind;
    m.path = {from, *landing};
    steps.push_back(m);
    BattleStep c;
    c.type = BattleStep::Type::Combat, c.att = caster, c.def = static_cast<size_t>(foe), c.kind = kind, c.noCounter = true, c.rearSure = true;
    c.dmgMul = n.mul;
    c.bonusDice = n.faces, c.bonusDiceCount = n.dice, c.bonusFlat = n.bonus;
    if (hasTalent(kind, u.level)) c.stunChance = 0.5;  // Queda do Alto
    steps.push_back(c);
  } else if (kind == "disarm") {
    // A lance blow (+ the dice) on a foe in reach that knocks its weapon away: ATK down and no counter for some of its turns.
    const int foe = occAt(b, cell);
    if (foe < 0 || !targetable(b, foe)) return fail("Escolha um inimigo visível.");
    if (!canHitFrom(b, caster, from, static_cast<size_t>(foe))) return fail("Esse inimigo não está ao alcance da arma.");
    spend();
    s.type = BattleStep::Type::Combat, s.def = static_cast<size_t>(foe);
    s.dice = 0, s.spellMul = 1;
    s.bonusDice = n.faces, s.bonusDiceCount = n.dice, s.bonusFlat = 0;
    s.disarmPct = n.pct, s.disarmTurns = n.turns;
    s.dmgMul = n.mul;
    if (hasTalent(kind, u.level)) s.drainUses = 1;  // Mão Ferida
    steps.push_back(s);
  } else if (kind == "swapPost") {
    // Places changed with an ally in reach; then, from the new post, a lance blow (x mul + the dice) on the weakest foe the lance reaches.
    std::string why;
    const int ally = swapAlly(b, caster, cell, n, &why);
    if (ally < 0) return fail(why);
    spend();
    s.type = BattleStep::Type::Effect;
    s.ids = {static_cast<size_t>(ally)}, s.tiles = {cell, from};
    s.dice = 0, s.spellMul = 1;
    steps.push_back(s);
    // Beside the ally (one hex away) the swap is only a swap: no blow (the user, 2026-10-19: "troca de posto when you do that besides an
    // ally should not trigger an ATT"); from farther away the blow from the new post stays.
    int target = -1;
    for (size_t i = 0; i < b.units().size() && hexDist(from, cell) > 1; ++i) {
      if (!targetable(b, static_cast<int>(i)) || !canHitFrom(b, caster, cell, i)) continue;
      if (target < 0 || b.units()[i].hp < b.units()[static_cast<size_t>(target)].hp) target = static_cast<int>(i);
    }
    if (target >= 0) {
      BattleStep c;
      c.type = BattleStep::Type::Combat, c.att = caster, c.def = static_cast<size_t>(target), c.kind = kind;
      c.dmgMul = n.mul;
      c.bonusDice = n.faces, c.bonusDiceCount = n.dice, c.bonusFlat = n.bonus;
      steps.push_back(c);
    }
  } else if (kind == "impaleDrag") {
    // The neighbour impaled and dragged in a straight line to the chosen hex: a lance blow x (mul + the share per hex) + the
    // dice; the caster runs one hex behind it.
    std::string why;
    const std::optional<DragPlan> p = dragPlan(b, caster, cell, n, &why);
    if (!p) return fail(why);
    spend();
    s.ids = {p->foe}, s.tiles = p->tiles;
    s.dice = 0, s.spellMul = 1, s.dmgMul = n.mul + n.decay * p->hexes;
    s.weaponBonusDice = n.dice, s.weaponBonusFaces = n.faces, s.weaponBonusBonus = 0;
    s.throwTo = p->foeTo, s.arc = 0.0f, s.dragTo = p->casterTo;
    if (hasTalent(kind, u.level)) s.bleedDice = 1, s.bleedFaces = 8, s.bleedTurnsDice = 1, s.bleedTurnsFaces = 3;  // Ferida Aberta
    steps.push_back(s);
  } else if (kind == "sentinelVigil") {
    // The stance: until its next turn, whoever attacks the caster or an ally within the radius takes its thrust first.
    if (!(cell == from)) return fail("Esta habilidade não precisa de alvo.");
    spend();
    s.type = BattleStep::Type::Effect;
    s.tiles = hexesWithin(b, from, n.radius);
    s.dice = 0, s.spellMul = 1;
    s.vigilPct = static_cast<int>(std::lround(n.mul * 100)), s.vigilRadius = n.radius;
    steps.push_back(s);
  } else if (archerShot(kind)) {
    // One arrow at a foe within the bow's reach (+ the skill's extra hexes), a clear line of fire; the bow's own roll.
    const int foe = occAt(b, cell);
    if (foe < 0 || !targetable(b, foe)) return fail("Escolha um inimigo visível.");
    const int d = hexDist(from, cell);
    if (d < u.minRange) return fail(std::format("Alvo perto demais (alcance mínimo {} hexes).", u.minRange));
    if (d > shotReach(u.maxRange, n.length)) return fail(std::format("Alvo fora de alcance (máximo {} hexes).", shotReach(u.maxRange, n.length)));
    if (!clearShot(b, from, cell, true)) return fail("O tiro está bloqueado.");
    s.dice = 0, s.spellMul = 1;
    s.tiles = {cell}, s.ids = {static_cast<size_t>(foe)};
    s.dmgMul = n.mul;
    s.weaponBonusDice = n.dice, s.weaponBonusFaces = n.faces, s.weaponBonusBonus = 0;
    if (kind == "venomArrow") s.poisonTier = n.tier;
    else if (kind == "cripplingShot") s.hobblePct = n.pct, s.hobbleTurns = n.turns;
    else if (kind == "deathShot") s.execPct = n.pct;
    else if (kind == "explosiveArrow") {  // the burst: the foes on the neighbouring hexes take a share of their own roll
      s.perTargetMul = {1.0};
      for (const BattleHex& h : Battle::neighbors(cell.x, cell.y)) {
        if (!b.inBounds(h.x, h.y)) continue;
        s.tiles.push_back(h);
        for (size_t id : unitsOn(b, caster, {h}, false))
          if (id != static_cast<size_t>(foe) && std::find(s.ids.begin(), s.ids.end(), id) == s.ids.end()) s.ids.push_back(id), s.perTargetMul.push_back(n.pct / 100.0);
      }
    }
    spend();
    steps.push_back(s);
  } else if (archerVolley(kind)) {
    // Arrows from above over an area round the aimed hex: every foe in it takes a share of the bow's roll (+ the dice).
    if (hexDist(from, cell) > n.range) return fail(std::format("Alvo fora de alcance (máximo {} hexes).", n.range));
    if (b.cell(cell.x, cell.y).terrain == "void") return fail("Não há chão nessa casa.");
    const std::vector<BattleHex> area = areaTiles(b, cell, n.radius);
    s.dice = 0, s.spellMul = 1;
    s.tiles = area;
    s.ids = unitsOn(b, caster, area, false);
    s.dmgMul = n.mul;
    s.weaponBonusDice = n.dice, s.weaponBonusFaces = n.faces, s.weaponBonusBonus = 0;
    spend();
    steps.push_back(s);
  } else {
    return fail("Esta habilidade ainda não existe aqui.");
  }
  return steps;
}
// The zone one of ours leaves where it landed (resolveStep: at the impact, with the caster's numbers then).
void layZone(Battle& b, const BattleStep& step, const Fighter& A) {
  const BattleUnit& att = b.units()[step.att];
  const EmberNumbers n = emberNumbers(step.kind, att.level);
  if (step.tiles.empty()) return;
  Battle::Zone z;
  z.kind = step.kind, z.caster = step.att, z.mag = A.mag;
  z.centre = step.kind == "eruption" ? BattleHex{att.x, att.y} : step.tiles.front();
  z.radius = n.radius, z.rounds = n.rounds;
  z.cells = areaTiles(b, z.centre, n.radius);  // its own area stage (3 hexes, then rings)
  z.element = elementOf(step.kind);
  if (step.kind == "pillarOfFlame" || step.kind == "primordialEmber" || step.kind == "emberRain" || step.kind == "emberBurst" || step.kind == "emberCataclysm") {
    z.kind = "burning", z.hazardDice = n.hazardDice, z.hazardFaces = n.hazardFaces;
  } else if (step.kind == "eruption") {
    z.kind = "burning", z.ring = true, z.hazardDice = n.hazardDice, z.hazardFaces = n.hazardFaces;
  } else if (step.kind == "shroudOfShadows") {
    z.statPct = n.pct, z.dice = n.tickDice, z.faces = n.tickFaces, z.mul = n.tickMul;
  } else if (step.kind == "meteor") {
    z.rounds = 99, z.centreMul = n.mul, z.centreDice = n.dice, z.centreFaces = n.faces, z.ringMul = n.ringMul, z.ringDice = n.ringDice, z.ringFaces = n.ringFaces;
  } else {
    return;
  }
  b.addZone(z);
}
bool leavesZone(const std::string& kind) {
  return kind == "pillarOfFlame" || kind == "primordialEmber" || kind == "emberRain" || kind == "emberBurst" || kind == "emberCataclysm" || kind == "eruption" || kind == "shroudOfShadows" || kind == "meteor";
}

#include "SpellsCore.inc"
#include "SpellsVanguard.inc"  // Kael's techniques (docs/SKILLS_VANGUARD.md)

}  // namespace

// --- Public ----------------------------------------------------------------------------------------------------------

bool spellIsSummon(const std::string& kind) { return summonSpec(kind) != nullptr; }
int summonRange(const std::string& kind) { const SummonSpec* sp = summonSpec(kind); return sp ? sp->range : 4; }

std::string emberSpellClass(const std::string& kind) {
  const EmberSpell* e = emberSpell(kind);
  return e ? e->cls : "";
}
int spellLearnLevel(const std::string& kind) {
  if (isLightingSpell(kind)) return lightingSpellLearnLevel(kind);
  if (kind == "iceStorm") return kMageIceStormLevel;
  if (kind == "arcaneBanquet") return arcaneBanquetPower(0).unlock;
  const EmberSpell* e = emberSpell(kind);
  return e ? e->learn : 0;
}
std::vector<std::string> emberSpells(const std::string& classId, int level, const std::string& hero) {
  std::vector<std::string> out;
  const std::string family = emberClassFamily(classId);
  for (const EmberSpell& e : kEmberSpells) {
    const int unlock = std::string(e.data.kind) == "arcaneBanquet" ? arcaneBanquetPower(level).unlock : e.learn;
    if ((classId == e.cls || family == e.cls) && level >= unlock && (!e.hero || hero == e.hero)) out.push_back(e.data.kind);
  }
  return out;
}
std::vector<std::string> checkSpellTracks(std::vector<std::string>* report) {
  const bool was = progressionEnabled();
  setProgressionEnabled(true);
  // what a cast reads of the spell at a level (its reach, area, dice, weights, counts, rounds ...)
  const auto numbers = [](const std::string& kind, int lv) {
    std::vector<double> v = {static_cast<double>(grownReach(kind, 0, lv)), static_cast<double>(areaRadius(kind, 0, lv)), spellGains(kind, lv)('Z')};
    const auto add = [&](std::initializer_list<double> x) { v.insert(v.end(), x); };
    if (emberSpell(kind)) {
      const EmberNumbers n = emberNumbers(kind, lv);
      add({double(n.range), double(n.radius), n.mul, double(n.dice), double(n.faces), double(n.bonus), double(n.pct), double(n.turns),
           double(n.rounds), double(n.spread), double(n.jumps), double(n.length), double(n.push), double(n.count), n.tickMul,
           double(n.tickDice), double(n.tickFaces), double(n.hazardDice), double(n.hazardFaces), n.ringMul, double(n.ringDice),
           double(n.ringFaces), double(n.durDice), double(n.durFaces), n.decay});
      v.push_back(static_cast<double>(std::hash<std::string>{}(n.tier) % 1000003));  // the poison tier, one number
    } else if (kind == "magicMissile") {
      add({double(magicMissileCount(lv)), missileMul(lv)});
    } else if (kind == "lightning") {
      add({double(lightningDice(lv)), lightningMul(lv)});
    } else if (kind == "frost") {
      const FrostPower p = frostPower(lv);
      add({double(p.length), double(p.dice), double(p.faces), p.mul});
    } else if (kind == "fireball") {
      add({double(fireballDice(lv))});
    } else if (kind == "ignite") {
      const IgniteP p = ignitePower(lv);
      add({double(p.dice), p.mul});
    } else if (kind == "causticVenom" || kind == "minorVenom" || kind == "divineBolt") {
      const BoltData d = boltPower(kind, lv);
      add({double(d.centerDice), d.centerMul, double(d.splashDice), d.splashMul});
    } else if (kind == "lightningTier3") {
      const TrackGains g = spellGains(kind, lv);
      add({double(kLightningT3Dice + g.n('d')), kLightningT3Mul + g('m')});
    } else if (const CureData* c = cureData(kind)) {
      const TrackGains g = spellGains(kind, lv);
      add({double(c->dice + g.n('d')), c->mul + g('m')});
    } else if (kind == "burningHands" || kind == "poisonBreath") {
      const ConeP p = kind == "burningHands" ? burningHandsPower(lv) : poisonBreathPower(lv);
      add({double(p.radius), double(p.dice), double(p.faces), p.mul});  // the cone's depth (its range is the same number)
    } else if (kind == "turnUndead") {
      const UndeadP p = turnUndeadPower(lv);
      add({double(p.dice), double(p.faces), p.mul});
    } else if (kind == "bless") {
      add({double(blessHitBonusPct(lv)), double(blessDuration(lv))});
    } else if (kind == "auraOfProtection" || kind == "intimidatingPresence") {
      const AuraP p = auraPower(kind, lv);
      add({double(p.radius), p.pct, double(p.duration)});
    } else if (kind == "divineWrath") {
      const DiceFaces p = divineWrathPower(lv);
      add({double(p.dice), double(p.faces)});
    } else if (kind == "phantasmalForce") {
      const DiceFaces p = phantasmalForceDice(lv);
      add({double(p.dice), double(p.faces), 1 + spellGains(kind, lv)('m')});
    } else if (kind == "webOfDreams") {
      add({webOfDreamsSleepChance(lv), double(webOfDreamsSize(lv))});
    } else if (kind == "longShot") {
      const Dice p = longShotPower(lv);
      add({double(p.dice), double(p.faces), double(spellGains(kind, lv).n('b'))});
    } else if (kind == "bloodyShot") {
      const DiceFaces p = bloodyShotBleed(lv);
      add({bloodyShotMul(lv), double(p.dice), double(p.faces)});
    } else if (kind == "multiShot") {
      const DiceFaces p = multiShotPower(lv);
      add({double(multiShotTargets(lv)), double(p.dice), double(p.faces)});
    } else if (kind == "doubleStrike") {
      const Dice p = doubleStrikePower(lv);
      add({double(p.dice), double(p.faces), skillMul(kind, lv)});
    } else if (cleaveLike(kind)) {
      const DiceFaces p = cleavePower(lv);
      add({double(p.dice), double(p.faces), skillMul(kind, lv)});
    } else if (kind == "shieldBash") {
      const ShieldP p = shieldBashPower(lv);
      add({double(p.dice), double(p.faces), double(p.stunTurns), skillMul(kind, lv)});
    } else if (kind == "provoke") {
      const ProvokeP p = provokePower(lv);
      add({double(p.range), double(p.radius), spellGains(kind, lv)('p')});
    } else if (kind == "bullRush") {
      const BullRushP p = bullRushPower(lv);
      add({double(p.dice), double(p.faces), double(p.wallDice), double(p.wallFaces), skillMul(kind, lv)});
    } else if (kind == "executionerStrike") {
      const ExecP p = executionerStrikePower(lv);
      add({double(p.dice), double(p.faces), p.threshold, p.mult, skillMul(kind, lv)});
    } else if (kind == "shoulderSmash") {
      const SmashP p = shoulderSmashPower(lv);
      add({double(p.dice), double(p.faces), double(p.hexes), skillMul(kind, lv)});
    } else if (kind == "stampede") {
      const DiceFaces p = stampedePower(lv);
      add({double(p.dice), double(p.faces), skillMul(kind, lv)});
    } else if (kind == "piercingThrust" || kind == "sweep" || kind == "trip") {
      const TrackGains g = spellGains(kind, lv);
      add({g('l'), g('x'), g('d'), g('f'), skillMul(kind, lv)});
    }
    return v;
  };
  std::vector<std::string> fails;
  constexpr int kLastLevel = 60;  // Ember Ashes II's cap
  for (const SpellTrack& t : kSpellTracks) {
    const ParsedTrack* p = parsedTrack(t.kind);
    std::vector<double> prev = numbers(t.kind, t.learn);
    std::string line = std::format("{} (aprendida no {}):", t.kind, t.learn);
    int steps = 0;
    for (int lv = t.learn + 1; lv <= kLastLevel; ++lv) {
      const std::vector<double> now = numbers(t.kind, lv);
      int changed = 0;
      for (size_t i = 0; i < now.size(); ++i)
        if (std::abs(now[i] - prev[i]) > 1e-9) ++changed;
      const size_t at = static_cast<size_t>(lv - t.learn - 1);
      const bool step = at < p->steps.size() && p->steps[at].first != '-';
      // a ring of area moves two numbers (its stage and the spell's radius); a dice-only spell's reach / area keep one each
      if (step && changed == 0) fails.push_back(std::format("{}: nível {} devia melhorar e não mudou nada", t.kind, lv));
      if (!step && changed > 0) fails.push_back(std::format("{}: nível {} mudou {} números sem passo na trilha", t.kind, lv, changed));
      if (step && changed > 1 && !(p->steps[at].first == 'a' && changed == 2) && !(p->steps[at].first == 'r' && changed == 2) &&
          !(p->steps[at].first == 'Z' && changed == 2))
        fails.push_back(std::format("{}: nível {} mudou {} números de uma vez", t.kind, lv, changed));
      if (step) {
        ++steps;
        line += std::format(" {}={}", lv, p->steps[at].first);
      }
      prev = now;
    }
    if (p->steps.size() != 14) fails.push_back(std::format("{}: trilha com {} passos (devem ser 14)", t.kind, p->steps.size()));
    if (report) {
      report->push_back(line + std::format(" ({} melhorias)", steps));
      BattleUnit u;  // the status sheet's line at the learning level, half way and at the end (MAG 40)
      u.mag = 40;
      for (const int lv : {t.learn, t.learn + 7, t.learn + 14})
        if (u.level = lv; !spellScaleText(u, t.kind, false).empty()) report->push_back(std::format("    nível {}: {}", lv, spellScaleText(u, t.kind, false)));
    }
  }
  setProgressionEnabled(was);
  return fails;
}
void grantClassSpells(BattleUnit& u) {
  const std::string fam = emberClassFamily(u.classId);
  if (u.side == "player") {
    auto syncLight = [&](const char* kind, bool has) {
      if (!has) std::erase(u.spellList, std::string(kind));
      else if (!contains(u.spellList, std::string(kind))) u.spellList.push_back(kind);
    };
    syncLight("arcaneBeam", fam == "mage" && u.level >= lightingSpellLearnLevel("arcaneBeam"));
    syncLight("anchoredLight", fam == "conjurer" && u.level >= lightingSpellLearnLevel("anchoredLight"));
    syncLight("luminousHalo", fam == "healer" && u.level >= lightingSpellLearnLevel("luminousHalo"));
  }
  if (u.maxMana <= 0) {
    u.maxMana = std::max(20, u.mag * 3 + u.level * 2);
    u.mana = u.maxMana;
  }
  // a hero's exclusive leaves everyone else's list, even one from an older save or battle file
  for (const EmberSpell& e : kEmberSpells)
    if (e.hero && u.name != e.hero) std::erase(u.spellList, std::string(e.data.kind));
  // The Cruzado (docs/SKILLS_CRUSADER.md): the Curandeiro's Bênção from 1 and the Guerreiro's Cleave from 4 come before his own;
  // he never uses a shield, so Golpe de Escudo is never his
  if (u.classId == "crusader") {
    std::erase(u.spellList, std::string("shieldBash"));
    if (!contains(u.spellList, std::string("bless"))) u.spellList.push_back("bless");
    if (u.level >= 4 && !contains(u.spellList, std::string("cleave"))) u.spellList.push_back("cleave");
  }
  // Kael's classes (docs/SKILLS_VANGUARD.md): of the Guerreiro's skills his battle files list, only Golpe Duplo stays (the user, 2026-11-13)
  if (emberClassFamily(u.classId) == std::string("vanguard"))
    std::erase_if(u.spellList, [](const std::string& k) { return k != "doubleStrike" && !techniqueKind(k); });
  for (const std::string& k : emberSpells(u.classId, u.level, u.name))
    if (!contains(u.spellList, k)) u.spellList.push_back(k);
  // Garam's Guardião da Lua (the user, 2026-11-29: "make sure his class also learns the basic shiled Bash Skill"): the Guerreiro's
  // Golpe de Escudo, at the Guerreiro's level (4, battle-rules.json swordsman); it asks for a shield in his off hand, as anyone's
  if (u.classId == "moonwarden" && u.level >= 4 && !contains(u.spellList, std::string("shieldBash"))) u.spellList.push_back("shieldBash");
  if (u.classId == "hypostasis" && !contains(u.spellList, std::string("twinResonance"))) u.spellList.push_back("twinResonance");
  // its Swipe (the user, 2026-11-28: "swipe deveria ser uma habilidade dele similar a Cleave, adiciona ai")
  if (u.classId == "hypostasis" && !contains(u.spellList, std::string("swipe"))) u.spellList.push_back("swipe");
  // Selene summons Telesm from 3 (her T2), the other Conjuradores from 6 (kEmberSpells)
  if (u.side == "player" && u.name == "Selene" && u.level >= 3 && !contains(u.spellList, std::string("summonTelesm"))) u.spellList.push_back("summonTelesm");
  // the Necromante summons the Hipóstase from 23 as the Arcanista does (kEmberSpells)
  if (u.classId == "necromancer" && u.level >= 23 && !contains(u.spellList, std::string("summonHypostasis"))) u.spellList.push_back("summonHypostasis");
  // ... and casts the Chuva de Brasas from 16 as the Arcanista does (kEmberSpells)
  if (u.classId == "necromancer" && u.level >= 16 && !contains(u.spellList, std::string("emberRain"))) u.spellList.push_back("emberRain");
  // The ordinary spell bar and casting checks must grant Voss the same storm the effects preview can play.
  // Keep its existing casting implementation; this is a class unlock, not a new spell formula.
  if (u.side == "player" && emberClassFamily(u.classId) == std::string("mage") && u.level >= kMageIceStormLevel &&
      !contains(u.spellList, std::string("iceStorm")))
    u.spellList.push_back("iceStorm");
  // Ignite (the monsters' T2 fire): the Elementalista gains it as one more spell once he takes the specialization (the user,
  // 2026-11-17: "make elementalist gain access to it as additional spell when he picks the specialization"); his tier-2 uses
  if (u.classId == "elementalist" && !contains(u.spellList, std::string("ignite"))) u.spellList.push_back("ignite");
  if (progressionEnabled() && u.side == "player") {
    // the user, 2026-10-27: the Numen (the old Familiar Titã) is a T6 the Arcanista and the Necromante share (T6 opens at 15), the Cão Zumbi the
    // Necromante's T8, both T8 summons from 20 (the user, 2026-10-27: "espaçar mais o ganho de familiares"), beside the Arcanista's Cervo
    // Azul do Pântano (kEmberSpells)
    auto grant = [&](const char* kind, bool has) {
      if (!has) std::erase(u.spellList, std::string(kind));
      else if (!contains(u.spellList, std::string(kind))) u.spellList.push_back(kind);
    };
    grant("summonFamiliar3", (u.classId == "sorcerer" || u.classId == "necromancer") && u.level >= 15);
    grant("summonZombieDog", u.classId == "necromancer" && u.level >= 20);
  }
}
std::string promotionName(const std::string& classId) {
  if (classId == "warlock") return "Bruxo";
  if (classId == "elementalist") return "Elementalista";
  if (classId == "mage" || classId == "voss" || classId.empty()) return "Mago Negro";
  if (classId == "swordsman") return "Guerreiro";
  if (classId == "vanguard") return pick("Vanguarda", "Vanguard");
  if (classId == "swordmaster") return pick("Mestre da Espada", "Swordmaster");
  if (classId == "warbringer") return pick("Arauto da Guerra", "Warbringer");
  if (classId == "moonwarden") return pick("Guardião da Lua", "Moonwarden");
  if (classId == "paladin") return "Paladino";
  if (classId == "heavyKnight") return "Cavaleiro Pesado";
  if (classId == "archer") return "Arqueira";  // Neera, the only one
  if (classId == "ranger") return "Patrulheira";
  if (classId == "assassin") return "Assassina";
  if (classId == "aldric" || classId == "lancer") return "Lanceiro";
  if (classId == "sentinel") return "Sentinela";
  if (classId == "templar") return "Templário";
  if (classId == "healer" || classId == "salazar") return "Curandeiro";
  if (classId == "cleric") return "Clérigo";
  if (classId == "bishop") return "Bispo";
  if (classId == "conjurer") return "Conjurador";
  if (classId == "sorcerer") return "Arcanista";
  if (classId == "necromancer") return "Necromante";
  return classId;
}
void setPromotion(BattleUnit& u, const std::string& classId) {
  std::string targetClass = classId.empty() ? "mage" : classId;
  if (u.name == "Kael" && (targetClass == "swordsman" || targetClass == "paladin" || targetClass == "heavyKnight" || targetClass == "kaelFinal" || targetClass == "kaelEarly")) {
    targetClass = "vanguard";
  }
  u.classId = targetClass;
  u.className = promotionName(u.classId);
  std::erase_if(u.spellList, [](const std::string& k) { return emberSpell(k) != nullptr; });
  // A hero whose new class draws its uses from another tier table (Kael: the Guerreiro's Conjuração Lenta -> the Vanguarda's Média):
  // its growth rows take the class's table, and its uses are the new table's at its level (the save's spent uses come off after).
  if (u.side == "player" && !u.growth.empty())
    if (const std::vector<std::array<int, 10>> table = classTierTable(u.classId); !table.empty()) {
      bool changed = false;
      for (size_t i = 0; i < u.growth.size(); ++i)
        for (size_t t = 0; t < 10; ++t)
          if (const int uses = table[std::min(i, table.size() - 1)][t]; u.growth[i][5 + t] != uses) u.growth[i][5 + t] = uses, changed = true;
      if (changed && u.level >= 1 && static_cast<size_t>(u.level) <= u.growth.size())
        for (size_t t = 0; t < 10; ++t) u.spells[t] = u.growth[static_cast<size_t>(u.level - 1)][5 + t];
    }
  grantClassSpells(u);
}
std::vector<std::string> conditionsDetailedList(const BattleUnit& u) {
  std::vector<std::string> list;
  const std::function<void(const std::string&)> add = [&](const std::string& part) { if (!part.empty()) list.push_back(part); };
  const bool en = gLogEnglish;
  const bool fem = !en && u.isFemale();
  if (const LightSpellInstance* inst = LightingSpellRegistry::get().findCasterSpell(u.id)) {
    const int64_t rem = inst->minutesRemaining(LightingSpellRegistry::get().currentMinute());
    const std::string spell = spellNameIn(inst->spellKind, en);
    add(en ? std::format("{}: illuminates the surrounding area ({} min)", spell, rem)
           : std::format("{}: ilumina a área ao redor ({} min)", spell, rem));
  }
  if (u.cond.markTurns > 0)
    add(en ? std::format("Mark of Ruin: +{}% damage taken from all sources ({} rounds)", u.cond.markPct, u.cond.markTurns)
           : std::format("Marca da Ruína: +{}% de dano recebido de todas as fontes ({} rodadas)", u.cond.markPct, u.cond.markTurns));
  if (u.poisoned) {
    if (const PoisonTier* t = poisonTier(u.poisonTier))
      add(en ? std::format("{}: takes damage at turn start{}", t->enName, u.cond.plagueSpread > 0 ? " (spreads to adjacent allies)" : "")
             : std::format("{}: sofre dano no início de cada turno{}", t->name, u.cond.plagueSpread > 0 ? " (contagia aliados adjacentes)" : ""));
    else
      add(pick(fem ? "Envenenada: sofre dano no início de cada turno" : "Envenenado: sofre dano no início de cada turno", "Poisoned: takes damage at turn start"));
  }
  if (u.cond.bleedTurns > 0)
    add(en ? std::format("Bleeding: takes {}D{} damage on each action or move ({} rounds)", u.cond.bleedDice, u.cond.bleedFaces, u.cond.bleedTurns)
           : std::format("Sangrando: sofre {}D{} de dano a cada ação ou movimento ({} rodadas)", u.cond.bleedDice, u.cond.bleedFaces, u.cond.bleedTurns));
  if (u.cond.acidTurns > 0)
    add(en ? std::format("Acid: takes {}D{} acid damage per turn ({} rounds)", u.cond.acidDice, u.cond.acidFaces, u.cond.acidTurns)
           : std::format("Ácido: sofre {}D{} de dano ácido por turno ({} rodadas)", u.cond.acidDice, u.cond.acidFaces, u.cond.acidTurns));
  if (u.cond.silenceTurns > 0)
    add(en ? std::format("Silenced: unable to cast spells ({} rounds)", u.cond.silenceTurns)
           : std::format("{}: {} de conjurar magias ({} rodadas)", fem ? "Silenciada" : "Silenciado", fem ? "impedida" : "impedido", u.cond.silenceTurns));
  if (u.cond.decayTurns > 0)
    add(en ? std::format("Decay: -{}% to all attributes ({} rounds)", u.cond.decayPct, u.cond.decayTurns)
           : std::format("Decadência: -{}% em todos os atributos ({} rodadas)", u.cond.decayPct, u.cond.decayTurns));
  if (u.cond.sunderPct > 0)
    add(en ? std::format("Guard Broken: -{}% Defense ({} rounds)", u.cond.sunderPct, u.cond.sunderTurns + 1)
           : std::format("Guarda Quebrada: -{}% de Defesa ({} rodadas)", u.cond.sunderPct, u.cond.sunderTurns + 1));
  if (u.cond.arcaneMarkDice > 0)
    add(en ? std::format("Arcane Mark: detonates for {}D{} arcane damage on next hit ({} rounds)", u.cond.arcaneMarkDice, u.cond.arcaneMarkFaces, u.cond.arcaneMarkTurns + 1)
           : std::format("Marca Arcana: detona sofrendo {}D{} de dano arcano no próximo acerto ({} rodadas)", u.cond.arcaneMarkDice, u.cond.arcaneMarkFaces, u.cond.arcaneMarkTurns + 1));
  if (u.cond.witchStitchDice > 0)
    add(pick("Costura da Bruxa: sofre dano sombrio e rompe ao mudar de hex", "Witch's Stitch: ruptures and takes shadow damage on move"));
  if (!u.cond.burialRootSources.empty())
    add(pick("Peso Sepulcral: enraizado pela terra, incapaz de mover", "Burial Weight: rooted in earth, unable to move"));
  if (u.burialWeightActive)
    add(pick("Peso Sepulcral: ancorado e incapaz de mover", "Burial Weight: anchored, unable to move"));
  if (u.cond.rallyPct > 0)
    add(en ? std::format("War Cry: +{}% attack damage ({} rounds)", u.cond.rallyPct, u.cond.rallyTurns + 1)
           : std::format("Grito de Guerra: +{}% de dano nos ataques ({} rodadas)", u.cond.rallyPct, u.cond.rallyTurns + 1));
  if (u.cond.mantleDice > 0)
    add(en ? std::format("Crusader's Mantle: +{}D{} holy damage on attacks ({} rounds)", u.cond.mantleDice, u.cond.mantleFaces, u.cond.mantleTurns + 1)
           : std::format("Manto do Cruzado: +{}D{} de dano sagrado nos ataques ({} rodadas)", u.cond.mantleDice, u.cond.mantleFaces, u.cond.mantleTurns + 1));
  if (oathActive(u))
    add(en ? std::format("Oath: +{}% damage against the sworn target", kOathAtkPct)
           : std::format("Juramento: +{}% de dano contra o alvo jurado", kOathAtkPct));
  if (u.cond.hobblePct >= 100)
    add(en ? std::format("Impaled: movement completely prevented ({} rounds)", u.cond.hobbleTurns + 1)
           : std::format("{}: movimento completamente impedido ({} rodadas)", fem ? "Empalada" : "Empalado", u.cond.hobbleTurns + 1));
  else if (u.cond.hobblePct > 0)
    add(en ? std::format("Crippled: -{}% movement range ({} rounds)", u.cond.hobblePct, u.cond.hobbleTurns + 1)
           : std::format("{}: -{}% de alcance de movimento ({} rodadas)", fem ? "Aleijada" : "Aleijado", u.cond.hobblePct, u.cond.hobbleTurns + 1));
  if (u.cond.disarmPct > 0)
    add(en ? std::format("Disarmed: -{}% attack damage and cannot counter ({} rounds)", u.cond.disarmPct, u.cond.disarmTurns + 1)
           : std::format("{}: -{}% de dano de ataque e sem contra-ataque ({} rodadas)", fem ? "Desarmada" : "Desarmado", u.cond.disarmPct, u.cond.disarmTurns + 1));
  if (u.cond.staggered)
    add(en ? std::format("Off Balance: cannot react or counter ({} rounds)", u.cond.staggerTurns + 1)
           : std::format("{}: {}, sem reação ou contra-ataque ({} rodadas)", fem ? "Desequilibrada" : "Desequilibrado", fem ? "desequilibrada" : "desequilibrado", u.cond.staggerTurns + 1));
  if (u.cond.vigilPct > 0)
    add(en ? std::format("Sentinel's Vigil: reaction strike ({:g}× ATK) if an ally within {} hexes is attacked", u.cond.vigilPct / 100.0, u.cond.vigilRadius)
           : std::format("Vigília da Sentinela: golpe de reação ({:g}× ATK) se atacarem aliado a até {} hexes", u.cond.vigilPct / 100.0, u.cond.vigilRadius));
  if (u.cond.mirrorCopies > 0)
    add(en ? std::format("Mirror Image: {} illusory {} absorb{} direct hits ({} rounds)", u.cond.mirrorCopies, u.cond.mirrorCopies > 1 ? "copies" : "copy", u.cond.mirrorCopies > 1 ? "" : "s", u.cond.mirrorRounds)
           : std::format("Imagem Espelhada: {} cópia{} ilusória{} absorve{} ataques diretos ({} rodadas)", u.cond.mirrorCopies, u.cond.mirrorCopies > 1 ? "s" : "", u.cond.mirrorCopies > 1 ? "s" : "", u.cond.mirrorCopies > 1 ? "m" : "", u.cond.mirrorRounds));
  if (u.cond.bondPct > 0)
    add(en ? std::format("Sacrifice Bond: redirects {}% of damage taken to the caster", u.cond.bondPct)
           : std::format("Elo de Sacrifício: redireciona {}% do dano sofrido para o conjurador", u.cond.bondPct));
  if (u.cond.reflectTurns > 0)
    add(en ? std::format("Arcane Reflection: reflects {}% of spell damage to attacker{} ({} rounds)", u.cond.reflectPct,
                         u.cond.reflectHealPct > 0 ? std::format(" and heals {}%", u.cond.reflectHealPct) : "", u.cond.reflectTurns)
           : std::format("Reflexo Arcano: reflete {}% do dano mágico ao atacante{} ({} rodadas)", u.cond.reflectPct,
                         u.cond.reflectHealPct > 0 ? std::format(" e regenera {}%", u.cond.reflectHealPct) : "", u.cond.reflectTurns));
  if (u.cond.empowerPct > 0)
    add(en ? std::format("Empowered: +{}% spell power ({} rounds)", u.cond.empowerPct, u.cond.empowerRounds)
           : std::format("{}: +{}% de poder mágico nos feitiços ({} rodadas)", fem ? "Fortalecida" : "Fortalecido", u.cond.empowerPct, u.cond.empowerRounds));
  if (u.cond.daggers > 0)
    add(en ? std::format("Cloud of Daggers: {} blade{} intercept{} projectiles and strike{} adjacent foes", u.cond.daggers, u.cond.daggers > 1 ? "s" : "", u.cond.daggers > 1 ? "" : "s", u.cond.daggers > 1 ? "" : "s")
           : std::format("Nuvem de Adagas: {} lâmina{} intercepta{} projéteis e fere{} inimigos adjacentes", u.cond.daggers, u.cond.daggers > 1 ? "s" : "", u.cond.daggers > 1 ? "m" : "", u.cond.daggers > 1 ? "m" : ""));
  if (u.diseased)
    add(pick("Doente: -10% em todos os atributos", "Diseased: -10% to all attributes"));
  // Ember's statuses
  if (u.stunned)
    add(en ? std::format("Stunned: loses turn ({} rounds)", u.stunTurns)
           : std::format("{}: {}, perde o turno ({} rodadas)", fem ? "Atordoada" : "Atordoado", fem ? "atordoada" : "atordoado", u.stunTurns));
  if (u.asleep)
    add(en ? std::format("Asleep: helpless until damaged ({} rounds)", u.sleepTurns)
           : std::format("{}: dormindo, {} até sofrer dano ({} rodadas)", fem ? "Adormecida" : "Adormecido", fem ? "indefesa" : "indefeso", u.sleepTurns));
  if (u.bleeding)
    add(u.bleedRoundsLeft ? (en ? std::format("Bleeding: takes 1D8 damage on each action ({} rounds)", *u.bleedRoundsLeft)
                                : std::format("Sangrando: sofre 1D8 de dano a cada ação ({} rodadas)", *u.bleedRoundsLeft))
                          : pick("Sangrando: sofre 1D8 de dano a cada ação", "Bleeding: takes 1D8 damage on each action"));
  if (u.crippled)
    add(pick(fem ? "Aleijada: -10% de movimento" : "Aleijado: -10% de movimento", "Crippled: -10% movement"));
  if (u.fearTurns > 0)
    add(en ? std::format("Afraid: frightened, tries to flee ({} rounds)", u.fearTurns)
           : std::format("Com Medo: amedrontado, tenta fugir ({} rodadas)", u.fearTurns));
  if (u.blessedRoundsLeft > 0)
    add(en ? std::format("Blessed: +{}% attack hit chance ({} rounds)", static_cast<int>(jsRound(u.blessedHitBonusPct * 100)), u.blessedRoundsLeft)
           : std::format("{}: +{}% de chance de acerto nos ataques ({} rodadas)", fem ? "Abençoada" : "Abençoado", static_cast<int>(jsRound(u.blessedHitBonusPct * 100)), u.blessedRoundsLeft));
  techniqueConditions(u, add);  // Kael's guards and stances, Garam's wards, the marks on foes
  if (u.cond.twinResonancePercent > 0)
    add(en ? std::format("Twin Resonance: transfers {}% of shock damage to linked ally", u.cond.twinResonancePercent)
           : std::format("Ressonância Geminada: transfere {}% do dano de choque ao aliado vinculado", u.cond.twinResonancePercent));
  return list;
}

std::string conditionsText(const BattleUnit& u) {
  const auto list = conditionsDetailedList(u);
  std::string s;
  for (const auto& item : list) {
    s += (s.empty() ? "" : " · ") + item;
  }
  return s;
}
std::string spellExplain(const std::string& kind, bool en) {
  struct Line {
    const char* kind;
    const char* pt;
    const char* en;
  };
  static const Line kLines[] = {
      {"magicMissile", "Dispara mísseis de força arcana. Cada míssil escolhe o seu alvo (pode ser o mesmo inimigo mais de uma vez); só precisa ver o inimigo.",
       "Fires missiles of arcane force. Each missile picks its own target (the same foe more than once is fine); it only needs to see the foe."},
      {"lightning", "Um raio num inimigo que você vê; o choque fica nele e volta a atingi-lo no começo do turno dele.",
       "A bolt at a foe you can see; the shock stays on it and strikes it again at the start of its turn."},
      {"lightningTier3", "Um raio maior num inimigo; o choque fica nele e volta a atingi-lo, mais forte, no começo do turno dele.",
       "A greater bolt at a foe; the shock stays on it and strikes it again, harder, at the start of its turn."},
      {"frost", "Uma linha de gelo que sai do seu lado na direção que você mira e atinge todos sobre ela, aliados também.",
       "A line of ice from beside you toward where you aim; it strikes everyone on it, allies too."},
      {"arcaneBeam", "Cone fixo projetado à frente a partir da posição e direção de lançamento. Vínculo fixo ao ambiente. Encerra ao sair do mapa lógico.",
       "Fixed cone projected forward from caster position and facing. Anchored to world. Ends upon leaving logical map."},
      {"anchoredLight", "Esfera luminosa que ilumina uma área circular a partir do ponto escolhido. Vínculo fixo ao chão. Encerra ao sair do mapa lógico.",
       "Luminous sphere illuminating a circular area around selected point. Anchored to ground. Ends upon leaving logical map."},
      {"luminousHalo", "Luz centrada no conjurador, iluminando seu corpo e o entorno. Acompanha os movimentos e andares. Encerra ao sair do mapa lógico.",
       "Light centered on caster, illuminating body and surroundings. Moves with caster between floors. Ends upon leaving logical map."},
      {"poisonBreath", "Um cone de veneno à sua frente: todos dentro levam dano e ficam envenenados, aliados também.",
       "A cone of poison in front of you: everyone in it takes damage and is poisoned, allies too."},
      {"acidCloud", "Uma nuvem baixa de ácido permanece no chão: atinge todos quando cai, no início do turno e ao entrar nela. Cada acerto pode causar Veneno Menor.",
       "A low acid cloud stays on the ground: it strikes everyone when it lands, at turn start and on entry. Each hit may inflict Lesser Poison."},
      {"acidArrow", "Uma flecha de ácido num inimigo à vista: dano ao acertar, e o ácido continua corroendo no início dos turnos dele (um turno a mais a cada 3 níveis de quem lança).",
       "An arrow of acid at a foe in sight: damage on the hit, and the acid keeps burning at the start of its turns (one more turn per 3 caster levels)."},
      {"burningHands", "Um cone de fogo à sua frente: todos dentro levam dano, aliados também.",
       "A cone of fire in front of you: everyone in it takes damage, allies too."},
      {"fireball", "Explode no hex que você mira: todos na área levam o mesmo dano, aliados também. Precisa de linha de tiro até o hex.",
       "Bursts on the hex you aim at: everyone in the area takes the same damage, allies too. Needs a clear shot to the hex."},
      {"blaze", "Uma pequena bola de fogo num inimigo à vista: dano de fogo em um só alvo. Usos próprios por combate.",
       "A small ball of fire at one foe in sight: fire damage to a single target. Its own uses a fight."},
      {"ignite", "O ar sobre o hex mirado pega fogo, raio 1 em todo nível; só os inimigos de quem lança levam o dano. Precisa de linha de tiro até o hex.",
       "The air over the aimed hex catches fire, radius 1 at every level; only the caster's foes take the damage. Needs a clear shot to the hex."},
      {"causticVenom", "Ácido venenoso no hex mirado: quem está no centro leva o golpe forte, os outros na área levam o respingo; todos ficam envenenados, aliados também.",
       "Poisonous acid on the aimed hex: whoever stands in the centre takes the strong hit, the others in the area the splash; all are poisoned, allies too."},
      {"minorVenom", "Veneno fraco no hex mirado: o centro leva o golpe, a área em volta o respingo; todos ficam envenenados.",
       "Weak venom on the aimed hex: the centre takes the hit, the area around the splash; all are poisoned."},
      {"divineBolt", "Luz sagrada no hex mirado: o centro leva o golpe forte, a área em volta leva menos, aliados também.",
       "Holy light on the aimed hex: the centre takes the strong hit, the area around less, allies too."},
      {"cureMinor", "Cura um aliado (ou você) até o alcance. Cada ponto da perícia Cura soma 1% à cura.",
       "Heals an ally (or yourself) within reach. Each point of the Healing skill adds 1% to it."},
      {"cureWounds", "Cura forte num aliado (ou você) até o alcance. Cada ponto da perícia Cura soma 1% à cura.",
       "A strong heal on an ally (or yourself) within reach. Each point of the Healing skill adds 1% to it."},
      {"cureLight", "Imposição de mãos: cura um aliado bem perto. Cada ponto da perícia Cura soma 1% à cura.",
       "Laying on of hands: heals an ally close by. Each point of the Healing skill adds 1% to it."},
      {"cureDisease", "Tira a doença e o veneno de um aliado (ou de você) até o alcance.", "Removes disease and poison from an ally (or yourself) within reach."},
      {"bless", "Abençoa os aliados na área em volta de você: acertam mais por algumas rodadas.",
       "Blesses the allies in the area around you: they hit more often for a few rounds."},
      {"turnUndead", "Luz sagrada em volta do sacerdote: só os mortos-vivos na área levam dano, e os que sobrevivem fogem com medo por 2 turnos.",
       "Holy light around the priest: only the undead in the area take damage, and the ones left standing flee in fear for 2 turns."},
      {"auraOfProtection", "Uma aura em volta de você: aliados dentro dela levam menos dano enquanto durar.",
       "An aura around you: allies inside it take less damage while it lasts."},
      {"intimidatingPresence", "Uma presença em volta de você: inimigos dentro dela levam mais dano enquanto durar.",
       "A presence around you: foes inside it take more damage while it lasts."},
      {"divineWrath", "Uma linha reta de fúria sagrada a partir de você: os inimigos sobre ela levam o dano, somado à metade da sua MAG.",
       "A straight line of holy wrath from you: the foes on it take the damage, plus half your MAG."},
      {"phantasmalForce", "Uma ilusão que fere um inimigo que você vê.", "An illusion that wounds a foe you can see."},
      {"phantasmalForce2", "Uma ilusão mais forte que fere um inimigo que você vê.", "A stronger illusion that wounds a foe you can see."},
      {"tidalWave", "Uma onda que avança em leque, fere os inimigos nela e os empurra.", "A wave rolling out in a cone that strikes the foes in it and pushes them back."},
      {"emberSpit", "Uma fagulha de brasa num inimigo à vista.", "A spark of ember at a foe in sight."},
      {"emberBurst", "Uma brasa lançada no hex mirado estoura: fere os inimigos de quem lança na área e deixa o chão em brasa.",
       "An ember lobbed at the aimed hex bursts: it wounds the caster's foes in the area and leaves the ground in embers."},
      {"emberCataclysm", "As brasas de toda a área sobem numa estrela vermelha que cai e estoura duas vezes: fere os inimigos de quem lança e deixa o chão em brasa.",
       "The embers of the whole area rise into a red star that falls and bursts twice: it wounds the caster's foes and leaves the ground in embers."},
      {"emberLance", "Uma lança de brasas num inimigo que você vê.", "A lance of embers at a foe you can see."},
      {"bloodEmber", "O Necromante queima parte da própria vida numa lança de brasas mais forte, num inimigo que ele vê. Nunca gasta o último ponto de vida.",
       "The Necromancer burns part of his own life into a heavier lance of embers at a foe he can see. It never takes his last hit point."},
      {"emberRain", "Brasas lançadas ao céu chovem sobre a área mirada: ferem os inimigos nela e deixam o chão em brasa.",
       "Embers thrown to the sky rain on the aimed area: they wound the foes in it and leave the ground in embers."},
      {"waterJet", "Um jato de água num inimigo que você vê.", "A jet of water at a foe you can see."},
      {"iceShard", "Um estilhaço de gelo num inimigo que você vê: ele fica um pouco mais lento por um turno.",
       "A shard of ice at a foe you can see: it is slowed a little for a turn."},
      {"iceShackle", "O gelo se fecha nas pernas de um inimigo que você vê: ele não consegue andar.",
       "Ice closes round the legs of a foe you can see: it cannot move."},
      {"hail", "Granizo sobre a área mirada: fere os inimigos nela e os deixa mais lentos.", "Hail on the aimed area: it wounds the foes in it and slows them."},
      {"shatter", "Congela um inimigo que você vê por inteiro e estoura o gelo. Fere muito mais quem já está lento ou preso.",
       "Freezes a foe you can see whole and bursts the ice. It wounds a foe already slowed or held far more."},
      {"iceAge", "Um campo de espinhos de gelo rompe o chão de toda a área mirada: fere forte os inimigos nela e os prende no lugar.",
       "A field of ice spikes breaks the ground all over the aimed area: it wounds the foes in it heavily and holds them in place."},
      {"frostNova", "Uma explosão de gelo na área mirada: fere os inimigos de quem lança e os deixa mais lentos.",
       "A burst of ice on the aimed area: it wounds the caster's foes and slows them."},
      {"geyser", "Uma coluna de água rompe o chão sob um inimigo que você vê e o joga um hex para longe.",
       "A column of water breaks the ground under a foe you can see and throws it a hex away."},
      {"waterPrison", "Uma esfera de água se fecha sobre um inimigo que você vê e estoura: ele fica mais lento por alguns turnos.",
       "A ball of water closes on a foe you can see and bursts: it is slowed for a few turns."},
      {"deluge", "Uma massa de água cai sobre a área mirada: fere os inimigos nela e os arrasta para longe.",
       "A mass of water falls on the aimed area: it wounds the foes in it and sweeps them away."},
      {"maelstrom", "Um redemoinho na área mirada: fere forte os inimigos nela e os deixa mais lentos.",
       "A whirlpool on the aimed area: it wounds the foes in it heavily and slows them."},
      {"tsunami", "Uma muralha de água avança em leque: fere os inimigos nela e os empurra longe.",
       "A wall of water rolling out in a cone: it strikes the foes in it and pushes them far back."},
      {"brineGeysers", "Colunas de água salgada rompem o chão de toda a área mirada e ferem os inimigos de quem lança.",
       "Columns of brine break the ground all over the aimed area and wound the caster's foes."},
      {"webOfDreams", "Uma teia no hex mirado que fica 3 rodadas: quem está nela pode adormecer (1D4 turnos), aliados também; quem dorme leva 25% a mais de dano.",
       "A web on the aimed hex that stays 3 rounds: whoever is in it may fall asleep (1D4 turns), allies too; sleepers take 25% more damage."},
      {"twinResonance", "Vincula dois inimigos visíveis. Até o começo do próximo turno da Hipóstase, cada um ecoa no outro parte do dano que realmente sofreu, após as resistências; dano de aliados não ecoa.",
       "Links two visible foes. Until the Hipóstase's next turn begins, each echoes part of the actual damage it takes to the other, after resistances; allied damage does not echo."},
      {"summonFamiliar", "Invoca um familiar num hex livre até o alcance; ele luta ao seu lado.", "Summons a familiar on a free hex within reach; it fights at your side."},
      {"summonFamiliar2", "Invoca um familiar maior num hex livre até o alcance.", "Summons a greater familiar on a free hex within reach."},
      {"summonFamiliar4", "Invoca um familiar radiante num hex livre até o alcance.", "Summons a radiant familiar on a free hex within reach."},
      {"summonFamiliar3", "Invoca o Numen num hex livre até o alcance.", "Summons the Numen on a free hex within reach."},
      {"summonZombieDog", "Invoca um Cão Zumbi num hex livre até o alcance; a mordida dele envenena.", "Summons a Zombie Dog on a free hex within reach; its bite poisons."},
      {"summonSwampDeer", "Invoca o Cervo Azul do Pântano num hex livre até o alcance; ele luta ao seu lado.", "Summons the Swamp Blue Deer on a free hex within reach; it fights at your side."},
      {"summonTelesm", "Invoca o Telesm num hex livre até o alcance: a concha que fica entre os inimigos e você.", "Summons Telesm on a free hex within reach: the shell that stands between the enemies and you."},
      {"summonHypostasis", "Invoca a Hipóstase num hex livre até o alcance: a invocação suprema, com a Ressonância Geminada.", "Summons the Hypostasis on a free hex within reach: the ultimate summon, with its Twin Resonance."},
      {"longShot", "Um tiro de arco de longe: o dano da arma mais os dados da habilidade.", "A long bow shot: the weapon's damage plus the skill's dice."},
      {"bloodyShot", "Um tiro que multiplica o dano da arma e deixa o alvo sangrando por algumas rodadas.",
       "A shot that multiplies the weapon's damage and leaves the target bleeding for some rounds."},
      {"multiShot", "Várias flechas de uma vez, cada uma mirada num inimigo (pode repetir).", "Several arrows at once, each aimed at a foe (the same one is fine)."},
      {"doubleStrike", "Dois golpes de arma seguidos no mesmo inimigo; o primeiro não recebe contra-ataque.",
       "Two weapon blows in a row on the same foe; the first cannot be countered."},
      {"provoke", "Chama a atenção dos inimigos na área mirada: eles passam a querer atacar você.",
       "Draws the attention of the foes in the aimed area: they turn to attack you."},
      {"cleave", "Um golpe em arco nos 3 hexes à sua frente, só nos inimigos; contra corpos grandes (3 hexes ou mais) o dano dobra.",
       "A sweeping blow over the 3 hexes in front of you, foes only; against large bodies (3 hexes or more) the damage doubles."},
      {"swipe", "Um golpe de garras em arco nos 3 hexes à sua frente, só nos inimigos; contra corpos grandes (3 hexes ou mais) o dano dobra.",
       "A claw swipe over the 3 hexes in front of you, foes only; against large bodies (3 hexes or more) the damage doubles."},
      {"shieldBash", "Um golpe com o escudo (precisa de escudo): dano e o alvo fica atordoado.",
       "A blow with the shield (needs a shield): damage, and the target is stunned."},
      {"bullRush", "Corre em linha até o inimigo, tirando do caminho quem estiver nele, e empurra o alvo; se ele bater em algo, leva o dano da parede. Sem contra-ataque.",
       "Charges in a line at the foe, shoving aside whoever is in the way, and pushes the target; if it hits something, it takes the wall damage. No counter."},
      {"executionerStrike", "Um golpe que, num inimigo com pouco HP, multiplica o dano no lugar do crítico.",
       "A blow that, on a foe with little HP left, multiplies the damage instead of a critical."},
      {"shoulderSmash", "Uma investida de ombro (mãos livres, sem escudo) nos hexes à sua frente: dano e empurra 2 hexes.",
       "A shoulder charge (free hands, no shield) over the hexes in front of you: damage and a 2-hex push."},
      {"stampede", "Uma corrida em linha reta: todos sobre ela levam o golpe, aliados também.",
       "A straight-line charge: everyone on it takes the blow, allies too."},
      {"piercingThrust", "Uma estocada em linha que atravessa os inimigos e ignora parte da DEF; depois do primeiro, cada um leva metade.",
       "A thrust in a line that runs through the foes and ignores part of their DEF; after the first, each takes half."},
      {"sweep", "Um giro da lança em volta de você: os inimigos ao lado levam o golpe e são empurrados.",
       "A turn of the lance around you: the foes beside you take the blow and are pushed."},
      {"trip", "Uma rasteira sem contra-ataque: o alvo sangra 1D8 a cada ação e perde 10% de todos os atributos pelo resto da luta.",
       "A trip that cannot be countered: the target bleeds 1D8 on each action and loses 10% of every stat for the rest of the fight."},
  };
  for (const Line& l : kLines)
    if (kind == l.kind) return en ? l.en : l.pt;
  return {};
}
std::string spellTrackNote(const std::string& kind, int level, bool en) {
  const ParsedTrack* t = parsedTrack(kind);
  if (!t) return {};
  const int last = t->learn + static_cast<int>(t->steps.size());
  // its talent, on a line of its own: what it does, open or the level it opens at
  std::string talent;
  if (const SpellTalent* tl = talentOf(kind)) {
    int at = 0;
    for (size_t i = 0; i < t->steps.size(); ++i)
      if (t->steps[i].first == 'Z') at = t->learn + 1 + static_cast<int>(i);
    const char* name = en ? tl->en : tl->pt;
    const char* about = en ? tl->enAbout : tl->ptAbout;
    talent = level >= at ? std::format("\n{}: {} ({})", en ? "Talent" : "Talento", name, about)
                         : std::format("\n{} {}: {} ({})", en ? "Talent at level" : "Talento no nível", at, name, about);
  }
  std::string s = en ? std::format("Scales from level {} to {}, one small improvement a level", t->learn, last)
                     : std::format("Escala do nível {} ao {}, uma melhoria pequena por nível", t->learn, last);
  for (size_t i = 0; i < t->steps.size(); ++i) {
    const int at = t->learn + 1 + static_cast<int>(i);
    const auto [c, step] = t->steps[i];
    if (at <= level || c == '-') continue;
    struct Name {
      char c;
      const char *pt, *en;
    };
    static const Name kNames[] = {{'r', "+1 hex de alcance", "+1 hex of range"}, {'a', "+1 anel de área", "+1 ring of area"},
                                  {'l', "+1 hex de comprimento", "+1 hex of length"}, {'d', "+1 dado de dano", "+1 damage die"},
                                  {'f', "dado maior", "a bigger die"}, {'b', "+1 de bônus", "+1 bonus"}, {'m', "mais peso da MAG", "more weight on MAG"},
                                  {'c', "+1 na quantidade", "+1 to the count"}, {'p', "porcentagem maior", "a higher percentage"},
                                  {'t', "+1 turno", "+1 turn"}, {'R', "+1 rodada", "+1 round"}, {'s', "espalha mais", "spreads further"},
                                  {'j', "+1 salto", "+1 jump"}, {'e', "perde menos por salto", "loses less per jump"}, {'P', "+1 de empurrão", "+1 push"},
                                  {'k', "+1 dado por turno", "+1 die per turn"}, {'K', "dado por turno maior", "a bigger die per turn"},
                                  {'T', "efeito mais forte", "a stronger effect"}, {'h', "+1 dado de fogo no chão", "+1 die of burning ground"},
                                  {'H', "fogo no chão mais forte", "stronger burning ground"}, {'g', "+1 dado no anel", "+1 ring die"},
                                  {'M', "anel mais forte", "a stronger ring"}, {'u', "dura mais", "lasts longer"}, {'v', "veneno mais forte", "a stronger poison"},
                                  {'x', "+5% de chance de sono", "+5% sleep chance"}};
    std::string what;
    for (const Name& n : kNames)
      if (n.c == c) what = en ? n.en : n.pt;
    if (c == 'c' && (kind == "magicMissile" || kind == "magicMissileV2")) what = en ? "+1 missile" : "+1 míssil";
    if (c == 'c' && kind == "multiShot") what = en ? "+1 arrow" : "+1 flecha";
    if (c == 'c' && kind == "mirrorImage") what = en ? "+1 copy" : "+1 cópia";
    if (c == 'c' && kind == "wrathOfTheSkies") what = en ? "+1 bolt" : "+1 raio";
    if (c == 'p' && kind == "sacrificeBond") what = en ? "the summon takes less" : "a invocação recebe menos";
    if (c == 'Z') {
      const SpellTalent* tl = talentOf(kind);
      what = std::string(en ? "talent " : "talento ") + (tl ? (en ? tl->en : tl->pt) : "");
    }
    return s + (en ? std::format(" · next: level {}, {}", at, what) : std::format(" · próximo: nível {}, {}", at, what)) + talent;
  }
  return s + (level >= t->learn ? (en ? " · complete" : " · completa") : "") + talent;
}
std::string spellScaleTextRaw(const BattleUnit& c, const std::string& kind, bool en);
std::string spellScaleText(const BattleUnit& c, const std::string& kind, bool en) {
  std::string s = spellScaleTextRaw(c, kind, en);
  // one of a thing reads singular ("1 míssil", "cone de 1 hex")
  for (const auto& [many, one] : {std::pair<const char*, const char*>{" 1 mísseis", " 1 míssil"}, {" 1 missiles", " 1 missile"}, {" 1 hexes", " 1 hex"},
                                  {" 1 rodadas", " 1 rodada"}, {" 1 rounds", " 1 round"}})
    for (size_t at = s.find(many); at != std::string::npos; at = s.find(many, at)) s.replace(at, std::strlen(many), one);
  return s;
}
std::string spellScaleTextRaw(const BattleUnit& c, const std::string& kind, bool en) {
  const int lv = c.level;
  const int half = static_cast<int>(std::floor(c.mag / 2.0));
  const auto pick = [&](const char* pt, const char* e) { return std::string(en ? e : pt); };
  const auto dmg = [&](double mul, int dice, int faces, int bonus = 0) {
    std::string r = std::format("{} + {}D{}", static_cast<int>(std::floor(half * mul)), dice, faces);
    return bonus ? r + std::format("+{}", bonus) : r;
  };
  const auto reach = [&](int base) { return std::format("{} {}", pick("alcance", "range"), grownReach(kind, base, lv)); };
  const auto area = [&](int base) {
    const int st = areaRadius(kind, base, lv);
    return st <= 0 ? std::string("3 hexes") : std::format("{} {}", pick("raio", "radius"), st);
  };
  const auto num = [&](double v) {
    std::string t = std::format("{:.2f}", v);
    while (t.back() == '0') t.pop_back();
    if (t.back() == '.') t.pop_back();
    if (!en) std::replace(t.begin(), t.end(), '.', ',');
    return t;
  };
  const std::string damage = pick("dano", "damage");
  if (kind == "magicMissile")
    return std::format("{} · {} {} · {} {}", reach(kMissileRange), magicMissileCount(lv), pick("mísseis", "missiles"), pick("cada um", "each"), dmg(missileMul(lv), kMissileDice, kMissileFaces));
  if (kind == "lightning") return std::format("{} · {} {}", reach(kLightningRange), damage, dmg(lightningMul(lv), lightningDice(lv), kLightningFaces));
  if (kind == "lightningTier3") {
    const TrackGains g = spellGains(kind, lv);
    return std::format("{} · {} {}", reach(kLightningT3Range), damage, dmg(kLightningT3Mul + g('m'), kLightningT3Dice + g.n('d'), kLightningT3Faces, kLightningT3Bonus));
  }
  if (kind == "frost") {
    const FrostPower p = frostPower(lv);
    return std::format("{} {} hexes · {} {}", pick("linha de", "line of"), p.length, damage, dmg(p.mul, p.dice, p.faces));
  }
  if (kind == "burningHands" || kind == "poisonBreath") {
    const ConeP p = kind == "burningHands" ? burningHandsPower(lv) : poisonBreathPower(lv);
    return std::format("{} {} hexes · {} {}", pick("cone de", "cone of"), p.radius, damage, dmg(p.mul, p.dice, p.faces));
  }
  if (kind == "fireball") return std::format("{} · {} · {} {}", reach(kFireballRange), area(kFireballSize), damage, dmg(kFireballMul, fireballDice(lv), kFireballFaces));
  if (kind == "blaze") return std::format("{} · {} {}", reach(kBlazeRange), damage, dmg(kBlazeMul, kBlazeDice, kBlazeFaces));
  if (kind == "ignite") {
    const IgniteP p = ignitePower(lv);
    return std::format("{} · {} · {} {}", reach(kIgniteRange), area(kIgniteRadius), damage, dmg(p.mul, p.dice, p.faces));
  }
  if (kind == "acidCloud") {
    const IceStormP p = acidCloudPower(lv);
    return std::format("{} · {} · {} · {}% {}", reach(p.range), area(p.size), dmg(p.mul, p.dice, p.faces),
                       static_cast<int>(acidCloudPoisonChance(lv)), pick("chance de Veneno Menor", "Lesser Poison chance"));
  }
  if (kind == "acidArrow")
    return std::format("{} · {} · {} {}D{} × {}", reach(kAcidArrowRange), dmg(kAcidArrowMul, kAcidArrowDice, kAcidArrowFaces),
                       pick("depois", "then"), kAcidArrowDice, kAcidArrowFaces, acidArrowTurns(lv));
  if (kind == "causticVenom" || kind == "minorVenom" || kind == "divineBolt") {
    const BoltData d = boltPower(kind, lv);
    return std::format("{} · {} · {} {} · {} {}", reach(d.range), area(d.size), pick("centro", "centre"), dmg(d.centerMul, d.centerDice, d.centerFaces),
                       pick("em volta", "around"), dmg(d.splashMul, d.splashDice, d.splashFaces));
  }
  if (const CureData* cure = cureData(kind)) {
    const TrackGains g = spellGains(kind, lv);
    return std::format("{} · {} {}", reach(cure->range), pick("cura", "heals"), dmg(cure->mul + g('m'), cure->dice + g.n('d'), cure->faces));
  }
  if (kind == "cureDisease") return std::format("{} · {}", reach(kCureDiseaseRange), pick("remove doença e veneno", "removes disease and poison"));
  if (kind == "bless")
    return std::format("{} {} · +{}% {} · {} {}", area(kBlessRadius), pick("em volta", "around"), blessHitBonusPct(lv), pick("acerto", "hit"), blessDuration(lv), pick("rodadas", "rounds"));
  if (kind == "turnUndead") {
    const UndeadP p = turnUndeadPower(lv);
    return std::format("{} {} · {} {} {}", area(3), pick("em volta", "around"), damage, dmg(p.mul, p.dice, p.faces), pick("nos mortos-vivos", "to the undead"));
  }
  if (kind == "auraOfProtection" || kind == "intimidatingPresence") {
    const AuraP p = auraPower(kind, lv);
    return std::format("{} {} · {}% · {} {}", area(p.radius), pick("em volta", "around"), static_cast<int>(jsRound(p.pct * 100)), p.duration, pick("rodadas", "rounds"));
  }
  if (kind == "divineWrath") {
    const DiceFaces p = divineWrathPower(lv);
    return std::format("{} {} hexes · {} {}D{} + {}", pick("linha de", "line of"), grownReach(kind, kWrathRange, lv), damage, p.dice, p.faces, half);
  }
  if (kind == "phantasmalForce") {
    const DiceFaces p = phantasmalForceDice(lv);
    return std::format("{} · {} {}", reach(kPhantasmalRange), damage, dmg(1 + spellGains(kind, lv)('m'), p.dice, p.faces));
  }
  if (kind == "webOfDreams")
    return std::format("{} · {} · {} {}%", reach(kWebRange), area(1), pick("sono", "sleep"), static_cast<int>(jsRound(webOfDreamsSleepChance(lv) * 100)));
  if (kind == "witchStitch") {
    const FamiliarSpellPower p = witchStitchPower(lv);
    return std::format("{} · {} · {} {}D{} · {}", reach(p.range), pick("um alvo", "one target"), damage, p.dice, p.faces,
                       pick("rompe no movimento voluntário", "ruptures on voluntary movement"));
  }
  if (kind == "abyssalSwap") {
    const AbyssalSwapPower p = abyssalSwapPower(lv);
    return std::format("{} · {} · -{}% {} · {} {}", reach(p.range), pick("troca um inimigo e você", "swap places with one enemy"), p.resistanceBonus,
                       pick("resistência arcana", "arcane resistance"), p.chargeCost, pick("cargas", "charges"));
  }
  if (kind == "arcaneBanquet") {
    const ArcaneBanquetPower p = arcaneBanquetPower(lv);
    return std::format("{} · {} · -{}% {} · {} {}", reach(p.range), pick("rouba um buff elegível", "steals one eligible boon"), p.resistanceBonus,
                       pick("resistência arcana", "arcane resistance"), p.chargeCost, pick("cargas", "charges"));
  }
  if (kind == "twinResonance") {
    const TwinResonancePower p = twinResonancePower(lv);
    return std::format("{} · 2 {} · {}% {} · -{}% {} · 8 PA", reach(p.range), pick("alvos vinculados", "linked targets"), p.percent,
                       pick("do dano real ecoa", "of actual damage echoes"), p.resistanceBonus, pick("resistência arcana", "arcane resistance"));
  }
  if (kind == "burialWeight") {
    const FamiliarSpellPower p = burialWeightPower(lv);
    return std::format("{} · 7 hexes · {} {}D{} · -{}% {}", reach(p.range), damage, p.dice, p.faces, p.rootBonus,
                       pick("resistência arcana no teste de raiz", "arcane resistance on the root check"));
  }
  if (kind == "longShot") {
    const Dice p = longShotPower(lv);
    const int bonus = spellGains(kind, lv).n('b');
    return std::format("{} · {} + {}D{}{}", reach(kLongShotRange), pick("arma", "weapon"), p.dice, p.faces, bonus ? std::format("+{}", bonus) : "");
  }
  if (kind == "bloodyShot") {
    const DiceFaces p = bloodyShotBleed(lv);
    return std::format("{} · ×{} {} · {} {}D{} {}", reach(kBloodyShotRange), num(bloodyShotMul(lv)), pick("da arma", "weapon"), pick("sangra", "bleeds"), p.dice, p.faces, pick("rodadas", "rounds"));
  }
  const auto weapon = [&](int dice, int faces, double mul) {
    std::string w = pick("arma", "weapon");
    if (dice > 0) w += std::format(" + {}D{}", dice, faces);
    if (std::abs(mul - 1) > 1e-9) w += std::format(" · ×{}", num(mul));
    return w;
  };
  if (kind == "doubleStrike") {
    const Dice p = doubleStrikePower(lv);
    return std::format("{} · {}", pick("2 golpes", "2 blows"), weapon(p.dice, p.faces, skillMul(kind, lv)));
  }
  if (cleaveLike(kind)) {
    const DiceFaces p = cleavePower(lv);
    return std::format("{} · {} · {}", pick("arco de 3 hexes", "3-hex arc"), weapon(p.dice, p.faces, skillMul(kind, lv)), pick("×2 nos grandes", "×2 on large bodies"));
  }
  if (kind == "shieldBash") {
    const ShieldP p = shieldBashPower(lv);
    return std::format("{} · {} {} {}", weapon(p.dice, p.faces, skillMul(kind, lv)), pick("atordoa", "stuns"), p.stunTurns, pick("turnos", "turns"));
  }
  if (kind == "provoke") {
    const ProvokeP p = provokePower(lv);
    const int more = static_cast<int>(std::lround(spellGains(kind, lv)('p')));
    return std::format("{} {} · {} {}{}", pick("alcance", "range"), p.range, pick("raio", "radius"), p.radius, more > 0 ? std::format(" · +{}% {}", more, pick("de inimizade", "enmity")) : "");
  }
  if (kind == "bullRush") {
    const BullRushP p = bullRushPower(lv);
    return std::format("{} {} hexes · {} · {} {}D{}", pick("investida até", "charge up to"), grownReach(kind, kBullRushRange, lv), weapon(p.dice, p.faces, skillMul(kind, lv)),
                       pick("parede", "wall"), p.wallDice, p.wallFaces);
  }
  if (kind == "executionerStrike") {
    const ExecP p = executionerStrikePower(lv);
    return std::format("{} · {} {}% {} ×{}", weapon(p.dice, p.faces, skillMul(kind, lv)), pick("abaixo de", "under"), static_cast<int>(std::lround(p.threshold * 100)),
                       pick("do HP", "HP"), num(p.mult));
  }
  if (kind == "shoulderSmash") {
    const SmashP p = shoulderSmashPower(lv);
    return std::format("{} {} hexes · {} · {}", pick("largura", "width"), p.hexes, weapon(p.dice, p.faces, skillMul(kind, lv)), pick("empurra 2", "pushes 2"));
  }
  if (kind == "stampede") {
    const DiceFaces p = stampedePower(lv);
    return std::format("{} {} hexes · {}", pick("linha de", "line of"), grownReach(kind, kWrathRange, lv), weapon(p.dice, p.faces, skillMul(kind, lv)));
  }
  if (kind == "piercingThrust" || kind == "sweep" || kind == "trip") {
    const TrackGains g = trackActive(kind, lv) ? spellGains(kind, lv) : TrackGains{};
    if (kind == "piercingThrust")
      return std::format("{} {} · {} · {} {}% {}", pick("linha: alcance da arma +", "line: weapon reach +"), 1 + g.n('l'), weapon(0, 0, skillMul(kind, lv)), pick("ignora", "ignores"),
                         static_cast<int>(std::lround(kThrustArmorIgnore * 100 + g('x'))), pick("da DEF", "of DEF"));
    if (kind == "sweep") return std::format("{} · {} · {}", pick("em volta", "around you"), weapon(g.n('d'), 4 + g.n('f'), skillMul(kind, lv)), pick("empurra", "pushes"));
    return std::format("{} · {}", weapon(1 + g.n('d'), kTripBonusFaces + g.n('f'), skillMul(kind, lv)), hasTalent(kind, lv) ? pick("sangra · -20% nos atributos", "bleeds · -20% to every stat") : pick("sangra · -10% nos atributos", "bleeds · -10% to every stat"));
  }
  if (kind == "multiShot") {
    const DiceFaces p = multiShotPower(lv);
    return std::format("{} · {} {} · {}{}", reach(kMultiShotRange), multiShotTargets(lv), pick("flechas", "arrows"), pick("arma", "weapon"),
                       p.dice > 0 ? std::format(" + {}D{}", p.dice, p.faces) : "");
  }
  return {};
}
std::string spellTooltip(const BattleUnit& c, const std::string& kind, int moon) {
  const bool en = gLogEnglish;
  if (isLightingSpell(kind)) {
    const int power = effectiveLightPower(kind, c.level);
    const int learn = lightingSpellLearnLevel(kind);
    const int cap = learn + kLightingScaleSteps - 1;
    const int tier = lightingSpellTier(kind);
    const LightSpellMetrics m = lightMetricsForPower(power);
    const int ap = lightingSpellApCost(kind, c.level);
    const int mana = lightingSpellManaCost(kind, c.level);
    const std::string display = spellNameIn(kind, en);
    if (kind == "arcaneBeam") {
      return en ? std::format("T{} · Arcane · {} AP · {} Mana · Rank {}/{} (levels {}–{}) ({})\n"
                              "Fixed cone projected forward from cast position and direction.\n"
                              "Spread: {:.0f}° · Length: {:g} hexes · Duration: {} min.\n"
                              "Binding: Fixed position and direction on the map.\n"
                              "Ends: On expiration or leaving the logical map.",
                              tier, ap, mana, power, kLightingScaleSteps, learn, cap, display,
                              m.coneAngleDegrees, m.coneLengthHex, m.durationMinutes)
                : std::format("T{} · Arcano · {} PA · {} Mana · Grau {}/{} (níveis {}–{}) ({})\n"
                              "Cone fixo projetado à frente a partir da posição e direção de lançamento.\n"
                              "Abertura: {:.0f}° · Comprimento: {:g} hexes · Duração: {} min.\n"
                              "Vínculo: Posição e direção fixas no mapa.\n"
                              "Encerramento: Ao expirar ou ao sair do mapa lógico.",
                              tier, ap, mana, power, kLightingScaleSteps, learn, cap, display,
                              m.coneAngleDegrees, m.coneLengthHex, m.durationMinutes);
    }
    if (kind == "anchoredLight") {
      return en ? std::format("T{} · Arcane · {} AP · {} Mana · Rank {}/{} (levels {}–{}) ({})\n"
                              "Luminous sphere placed at a chosen point.\n"
                              "Radius: {:g} hexes · Placement range: {:g} hexes · Duration: {} min.\n"
                              "Binding: Fixed position on the map.\n"
                              "Ends: On expiration or leaving the logical map.",
                              tier, ap, mana, power, kLightingScaleSteps, learn, cap, display,
                              m.conjurerRadiusHex, m.conjurerRangeHex, m.durationMinutes)
                : std::format("T{} · Arcano · {} PA · {} Mana · Grau {}/{} (níveis {}–{}) ({})\n"
                              "Esfera luminosa posicionada em um ponto escolhido.\n"
                              "Raio: {:g} hexes · Alcance de posicionamento: {:g} hexes · Duração: {} min.\n"
                              "Vínculo: Posição fixa no mapa.\n"
                              "Encerramento: Ao expirar ou ao sair do mapa lógico.",
                              tier, ap, mana, power, kLightingScaleSteps, learn, cap, display,
                              m.conjurerRadiusHex, m.conjurerRangeHex, m.durationMinutes);
    }
    if (kind == "luminousHalo") {
      return en ? std::format("T{} · Holy · {} AP · {} Mana · Rank {}/{} (levels {}–{}) ({})\n"
                              "Light centered on the caster, illuminating body and surroundings.\n"
                              "Radius: {:g} hexes · Follows character across floors · Duration: {} min.\n"
                              "Binding: Mobile (caster entity).\n"
                              "Ends: On expiration or leaving the logical map.",
                              tier, ap, mana, power, kLightingScaleSteps, learn, cap, display,
                              m.healerRadiusHex, m.durationMinutes)
                : std::format("T{} · Sagrado · {} PA · {} Mana · Grau {}/{} (níveis {}–{}) ({})\n"
                              "Luz centrada no conjurador, iluminando seu corpo e o entorno.\n"
                              "Raio: {:g} hexes · Acompanha o personagem entre andares · Duração: {} min.\n"
                              "Vínculo: Móvel (entidade do conjurador).\n"
                              "Encerramento: Ao expirar ou ao sair do mapa lógico.",
                              tier, ap, mana, power, kLightingScaleSteps, learn, cap, display,
                              m.healerRadiusHex, m.durationMinutes);
    }
  }
  if (techniqueKind(kind)) return techniqueTooltip(c, kind, moon);  // Kael's and Garam's techniques: their numbers at the rank (Garam's: the moon)
  const EmberSpell* e = emberSpell(kind);
  if (!e) return {};
  const EmberNumbers n = emberNumbers(kind, c.level);
  const int half = static_cast<int>(std::floor(c.mag / 2.0));
  auto dmg = [&](double mul, int dice, int faces) { return std::format("{} + {}D{}", static_cast<int>(std::floor(half * mul)), dice, faces); };
  static const std::map<std::string, const char*> kElementsPt = {{"darkness", "Escuridão"}, {"poison", "Veneno"}, {"fire", "Fogo"}, {"ice", "Gelo"},
                                                                 {"lightning", "Relâmpago"}, {"ember", "Brasa"}, {"holy", "Sagrado"}, {"arcane", "Arcano"}, {"water", "Água"}};
  static const std::map<std::string, const char*> kElementsEn = {{"darkness", "Darkness"}, {"poison", "Poison"}, {"fire", "Fire"}, {"ice", "Ice"},
                                                                 {"lightning", "Lightning"}, {"ember", "Ember"}, {"holy", "Holy"}, {"arcane", "Arcane"}, {"water", "Water"}};
  const auto& kElements = en ? kElementsEn : kElementsPt;
  const std::string element = e->data.element;
  std::string s = std::format("T{} · {}", e->data.tier, kElements.contains(element) ? std::string(kElements.at(element)) : element.empty() ? std::string(pick("Arma", "Weapon")) : element);
  if (n.range > 0 && kind != "leapingStrike") s += std::format(" · {} {}", pick("alcance", "range"), n.range);
  // The Guerreiro's (the weapon's own roll, hit chance and mastery, plus the dice)
  if (kind == "steelWhirlwind")
    return s + (en ? std::format("\nspins once: weapon strike + {}D{} to every adjacent foe · no counter", n.dice, n.faces)
                   : std::format("\ngira uma vez: golpe de arma + {}D{} em todo inimigo vizinho · sem contra-ataque", n.dice, n.faces));
  if (kind == "guardBreak")
    return s + (en ? std::format("\nweapon strike + {}D{} · Guard broken: -{}% DEF for {} turns", n.dice, n.faces, n.pct, n.turns)
                   : std::format("\ngolpe de arma + {}D{} · Guarda quebrada: -{}% DEF por {} turnos", n.dice, n.faces, n.pct, n.turns));
  if (kind == "warCry")
    return s + (en ? std::format("\naround caster, radius {} · allies +{}% ATK for {} turns{}", n.radius, n.pct, n.turns, n.spread > 0 ? " · foes in radius feared for 1 turn" : "")
                   : std::format("\nem volta de si, raio {} · aliados +{}% ATK por {} turnos{}", n.radius, n.pct, n.turns, n.spread > 0 ? " · inimigos no raio com medo 1 turno" : ""));
  if (kind == "leapingStrike")
    return s + (en ? std::format("\nleaps up to {} hexes beside the foe · ×{:g} weapon + {}D{} · no counter{}", n.range, n.mul, n.dice, n.faces,
                                 n.pct > 0 ? std::format(" · shockwave: other foes beside landing take {}%", n.pct) : "")
                   : std::format("\nsalta até {} hexes para junto do inimigo · ×{:g} da arma + {}D{} · sem contra-ataque{}", n.range, n.mul, n.dice, n.faces,
                                 n.pct > 0 ? std::format(" · onda de choque: os outros inimigos vizinhos do pouso levam {}%", n.pct) : ""));
  // The Cruzado's
  if (kind == "holyStrike")
    return s + (en ? std::format("\nweapon strike + {}D{} holy · undead: holy ×{:g}", n.dice, n.faces, n.tickMul)
                   : std::format("\ngolpe de arma + {}D{} sagrado · mortos-vivos: o sagrado ×{:g}", n.dice, n.faces, n.tickMul));
  // Selene's
  if (kind == "arcaneBlade")
    return s + (en ? std::format("\nweapon strike at a foe within {} hexes · on hit: Arcane Mark for {} {} · if it walks, detonates: {}D{} arcane", n.range,
                                 n.turns, n.turns == 1 ? "turn" : "turns", n.dice, n.faces)
                   : std::format("\ngolpe de arma num inimigo a até {} hexes · acertou: Marca Arcana por {} {} · se ele andar, explode: {}D{} arcano", n.range,
                                 n.turns, n.turns == 1 ? "turno" : "turnos", n.dice, n.faces));
  if (kind == "holyTouch")
    return s + (en ? std::format("\nan adjacent ally heals {} HP", dmg(n.mul, n.dice, n.faces))
                   : std::format("\num aliado ao lado cura {} HP", dmg(n.mul, n.dice, n.faces)));
  if (kind == "crusaderOath")
    return en ? std::format("T{} · passive\nbelow {}% HP: +{}% ATK until back above {}% · spends no use", e->data.tier, n.spread, n.pct, n.spread)
              : std::format("T{} · passiva\nabaixo de {}% do HP: +{}% ATK até voltar a passar de {}% · não gasta uso", e->data.tier, n.spread, n.pct, n.spread);
  if (kind == "crusaderMantle")
    return s + (en ? std::format("\naround caster, radius {} · caster and each ally add {}D{} holy to each hit for {} turns", n.radius, n.dice, n.faces, n.turns)
                   : std::format("\nem volta de si, raio {} · ele e cada aliado somam {}D{} sagrado a cada golpe por {} turnos", n.radius, n.dice, n.faces, n.turns));
  // The Arqueiro's (the bow's own roll, hit chance and mastery, plus the dice)
  if (archerShot(kind)) s += std::format(" · {}{}", pick("alcance do arco", "bow range"), n.length > 0 ? std::format(" + {}", n.length) : "");
  if (kind == "venomArrow") {
    const PoisonTier* pt = poisonTier(n.tier);
    return s + (en ? std::format("\nbow shot + {}D{} · {}", n.dice, n.faces, pt->enName)
                   : std::format("\ntiro de arco + {}D{} · {}", n.dice, n.faces, pt->name));
  }
  if (kind == "arrowRain")
    return s + (en ? std::format("\nrange {} · {} · ×{:g} bow + {}D{} per foe · no line of sight", n.range, areaLabel(n.radius), n.mul, n.dice, n.faces)
                   : std::format("\nalcance {} · {} · ×{:g} do arco + {}D{} em cada inimigo · sem linha de tiro", n.range, areaLabel(n.radius), n.mul, n.dice, n.faces));
  if (kind == "explosiveArrow")
    return s + (en ? std::format("\n×{:g} bow + {}D{} · foes adjacent to target take {}%", n.mul, n.dice, n.faces, n.pct)
                   : std::format("\n×{:g} do arco + {}D{} · os inimigos vizinhos do alvo levam {}%", n.mul, n.dice, n.faces, n.pct));
  if (kind == "cripplingShot")
    return s + (en ? std::format("\nbow shot + {}D{} · Crippled: -{}% MOV for {} turns", n.dice, n.faces, n.pct, n.turns)
                   : std::format("\ntiro de arco + {}D{} · Paralisado: -{}% MOV por {} turnos", n.dice, n.faces, n.pct, n.turns));
  if (kind == "arrowStorm")
    return s + (en ? std::format("\nrange {} · {} · ×{:g} bow + {}D{} per foe · no line of sight", n.range, areaLabel(n.radius), n.mul, n.dice, n.faces)
                   : std::format("\nalcance {} · {} · ×{:g} do arco + {}D{} em cada inimigo · sem linha de tiro", n.range, areaLabel(n.radius), n.mul, n.dice, n.faces));
  if (kind == "deathShot")
    return s + (en ? std::format("\n×{:g} bow + {}D{} · below {}% HP, dies", n.mul, n.dice, n.faces, n.pct)
                   : std::format("\n×{:g} do arco + {}D{} · abaixo de {}% do HP, morre", n.mul, n.dice, n.faces, n.pct));
  // The Lanceiro's (the lance's own roll, hit chance and mastery, plus the dice)
  auto bonus = [&] { return n.dice > 0 ? std::format(" + {}D{}", n.dice, n.faces) : std::string(); };
  if (kind == "spearToss")
    return s + (en ? std::format("\nlifts adjacent foe on lance and hurls {} hexes in chosen direction · ×{:g} lance{} · if it hits another unit, both take {}D{} collision",
                                 n.range, n.mul, bonus(), n.tickDice, n.tickFaces)
                   : std::format("\nergue o inimigo vizinho com a lança e o lança {} hexes na direção escolhida · ×{:g} da lança{} · se cair sobre outra unidade, as duas levam {}D{} de colisão",
                                 n.range, n.mul, bonus(), n.tickDice, n.tickFaces));
  if (kind == "hookPull")
    return s + (en ? std::format("\nhooks a foe 2–{} hexes away and pulls it beside you · ×{:g} lance{} · Off balance: cannot counter until next turn{}",
                                 n.range, n.mul, bonus(), n.turns > 0 ? " and one more" : "")
                   : std::format("\nengancha um inimigo a 2–{} hexes e o puxa para junto de si · ×{:g} da lança{} · Desequilibrado: não contra-ataca até o próximo turno{}",
                                 n.range, n.mul, bonus(), n.turns > 0 ? " e mais um" : ""));
  if (kind == "poleVault")
    return s + (en ? std::format("\nvaults over adjacent foe and lands behind it · guaranteed back attack · ×{:g} lance{} · no counter", n.mul, bonus())
                   : std::format("\nsalta por cima do inimigo vizinho e cai nas costas dele · golpe pela retaguarda garantido · ×{:g} da lança{} · sem contra-ataque", n.mul, bonus()));
  if (kind == "disarm")
    return s + (en ? std::format("\nlance strike{} · Disarmed: -{}% ATK and no counter for {} turns", bonus(), n.pct, n.turns)
                   : std::format("\ngolpe de lança{} · Desarmado: -{}% ATK e sem contra-ataque por {} turnos", bonus(), n.pct, n.turns));
  if (kind == "swapPost")
    return s + (en ? std::format("\nswaps places with an ally within {} hexes · then strikes a foe in reach from the new post · ×{:g} lance{}", n.range, n.mul, bonus())
                   : std::format("\ntroca de lugar com um aliado a até {} hexes · depois golpeia um inimigo ao alcance do novo posto · ×{:g} da lança{}", n.range, n.mul, bonus()));
  if (kind == "impaleDrag")
    return s + (en ? std::format("\nimpales adjacent foe and drags up to {} hexes · ×{:g} lance +{:g} per hex dragged{}", n.length, n.mul, n.decay, bonus())
                   : std::format("\nempala o inimigo vizinho e o arrasta até {} hexes · ×{:g} da lança +{:g} por hex arrastado{}", n.length, n.mul, n.decay, bonus()));
  if (kind == "sentinelVigil")
    return s + (en ? std::format("\nstance until next turn · anyone attacking you or an ally within {} hex{} takes your thrust first · ×{:g} lance{}", n.radius,
                                 n.radius > 1 ? "es" : "", n.mul, bonus())
                   : std::format("\npostura até o próximo turno · quem atacar você ou um aliado a até {} hex{} leva a sua estocada antes · ×{:g} da lança{}", n.radius,
                                 n.radius > 1 ? "es" : "", n.mul, bonus()));
  // The Conjurador's
  if (kind == "placeSwap")
    return s + (en ? "\nswaps places with an ally or summon within reach"
                   : "\ntroca de lugar com um aliado ou uma invocação ao alcance");
  if (kind == "arcaneReflection")
    return s + (en ? std::format("\non self, for {} of your turns: the first enemy spell that hits you reflects {}% back to the caster, and the ward ends · "
                                 "you take the rest{}", n.turns, n.pct, n.spread > 0 ? std::format(", minus {}% of it turned into healing", n.spread) : std::string())
                   : std::format("\nem si mesmo, por {} turnos seus: a primeira magia inimiga que o atingir volta {}% para quem lançou, e a guarda acaba · "
                                 "o resto você recebe{}", n.turns, n.pct, n.spread > 0 ? std::format(", menos {}% dele, que vira cura", n.spread) : std::string()));
  if (kind == "boneLance")
    return s + (en ? std::format("\nline of {} hexes from caster · {} to each foe on line · Impaled: cannot move for {} turn(s){}", n.length,
                                 dmg(n.mul, n.dice, n.faces), n.turns, n.pct > 0 ? std::format(" · Splinters: tip neighbors take {}%", n.pct) : std::string())
                   : std::format("\nreta de {} hexes a partir de si · {} em cada inimigo na reta · Empalado: não anda por {} turno(s){}", n.length,
                                 dmg(n.mul, n.dice, n.faces), n.turns, n.pct > 0 ? std::format(" · Estilhaços: os vizinhos da ponta levam {}%", n.pct) : std::string()));
  if (kind == "mirrorImage")
    return s + (en ? std::format("\n{} illusory copies on an ally for {} rounds · each attack has a 1 in 3 chance to hit a copy, destroying it", n.count, n.rounds)
                   : std::format("\n{} cópias ilusórias em um aliado por {} rodadas · cada ataque tem 1 chance em 3 de acertar uma cópia, que some", n.count, n.rounds));
  if (kind == "detonateSummon")
    return s + (en ? std::format("\ndetonates one of your summons · everyone within {} hex{} takes {} · the summon vanishes", n.radius, n.radius > 1 ? "es" : "", dmg(n.mul, n.dice, n.faces))
                   : std::format("\nexplode uma invocação sua · todos a até {} hex{} dela levam {} · a invocação some", n.radius, n.radius > 1 ? "es" : "", dmg(n.mul, n.dice, n.faces)));
  if (kind == "sacrificeBond")
    return s + (en ? std::format("\nuntil battle ends, {}% of damage you take goes to your nearest summon", n.pct)
                   : std::format("\naté o fim da batalha, {}% do dano que você recebe vai para a sua invocação mais próxima", n.pct));
  if (kind == "nightmare")
    return s + (en ? std::format("\n{} · {} to each foe · sleeping targets take double · {}% chance of fear for {} turn{}", areaLabel(n.radius), dmg(n.mul, n.dice, n.faces), n.pct, n.turns, n.turns > 1 ? "s" : "")
                   : std::format("\n{} · {} em cada inimigo · quem dorme leva o dobro · {}% de chance de medo por {} turno{}", areaLabel(n.radius), dmg(n.mul, n.dice, n.faces), n.pct, n.turns, n.turns > 1 ? "s" : ""));
  if (kind == "empowerSummons")
    return s + (en ? std::format("\nall your summons: +{}% to all attributes for {} rounds", n.pct, n.rounds)
                   : std::format("\ntodas as suas invocações: +{}% em todos os atributos por {} rodadas", n.pct, n.rounds));
  // The Mago Negro's
  if (kind == "cloudOfDaggers")
    return s + (en ? std::format("\n{} daggers spinning around you until spent · each reacts on its own, spending no action: a foe ending movement "
                                 "adjacent to you, a melee strike against you ({} immediately, before the blow) or an arrow aimed at you (intercepted, misses) · "
                                 "recasting restores the count",
                                 n.count, dmg(n.mul, n.dice, n.faces))
                   : std::format("\n{} adagas girando em volta de si até serem usadas · cada uma reage sozinha, sem gastar a sua ação: um inimigo que termina o movimento "
                                 "colado em você, um golpe corpo a corpo em você ({} na hora, antes do golpe) ou uma flecha mirada em você (interceptada, não acerta) · "
                                 "lançar de novo repõe o total",
                                 n.count, dmg(n.mul, n.dice, n.faces)));
  if (kind == "daggerStrike")
    return s + (en ? std::format("\na dagger from the Cloud flies at whoever moves against you · {}", dmg(n.mul, n.dice, n.faces))
                   : std::format("\numa adaga da Nuvem voa em quem vem contra você · {}", dmg(n.mul, n.dice, n.faces)));
  if (kind == "dispelMagic")
    return s + (en ? std::format("\nradius {} · no damage · on foes, removes Bless, War Cry, Vigil and auras · erases enemy zones in area · "
                                 "on allies, removes sleep, fear, silence, marks and curses (poison and bleed remain)", n.radius)
                   : std::format("\nraio {} · sem dano · nos inimigos, tira Bênção, Grito de Guerra, Vigília e auras · apaga as zonas dos inimigos na área · "
                                 "nos aliados, tira sono, medo, silêncio, marcas e maldições (veneno e sangramento ficam)", n.radius));
  if (kind == "globeOfInvulnerability")
    return s + (en ? std::format("\nbubble of radius {} around you, fixed where cast, for {} rounds · tier 1 to {} spells cast from outside cannot enter "
                                 "(both sides, healing too) · zones have no effect inside · strikes, arrows and lances pass · casters inside can cast out",
                                 n.radius, n.rounds, n.pct)
                   : std::format("\nbolha de raio {} em volta de si, parada onde foi lançada, por {} rodadas · magias de tier 1 a {} lançadas de fora não entram "
                                 "(dos dois lados, curas também) · zonas não fazem efeito dentro · golpes, flechas e lanças passam · quem está dentro lança para fora",
                                 n.radius, n.rounds, n.pct));
  // The Curandeiro's (the cures' formula; the healing skill adds +1 % a point)
  if (kind == "circleOfHealing")
    return s + (en ? std::format("\n{} · each ally in area heals {} HP", areaLabel(n.radius), dmg(n.mul, n.dice, n.faces))
                   : std::format("\n{} · cada aliado na área cura {} HP", areaLabel(n.radius), dmg(n.mul, n.dice, n.faces)));
  if (kind == "resurrection")
    return s + (en ? std::format("\nan adjacent fallen ally returns with {} HP · acts on its next turn", dmg(n.mul, n.dice, n.faces))
                   : std::format("\num aliado caído ao lado volta com {} HP · age no seu próximo turno", dmg(n.mul, n.dice, n.faces)));
  if (kind == "judgment")
    return s + (en ? std::format("\n{} · {} to each foe · undead ×{:g}", areaLabel(n.radius), dmg(n.mul, n.dice, n.faces), n.tickMul)
                   : std::format("\n{} · {} em cada inimigo · mortos-vivos ×{:g}", areaLabel(n.radius), dmg(n.mul, n.dice, n.faces), n.tickMul));
  if (kind == "markOfRuin")
    s += en ? std::format("\n{} · target takes +{}% damage for {} turns", dmg(n.mul, n.dice, n.faces), n.pct, n.turns)
            : std::format("\n{} · o alvo recebe +{}% de dano por {} turnos", dmg(n.mul, n.dice, n.faces), n.pct, n.turns);
  else if (kind == "creepingPlague") {
    const PoisonTier* pt = poisonTier(n.tier);
    s += en ? std::format("\n{} · {} that spreads to {} neighbor{} per turn", dmg(n.mul, n.dice, n.faces), pt->enName, n.spread, n.spread > 1 ? "s" : "")
            : std::format("\n{} · {} que passa a {} vizinho{} por turno", dmg(n.mul, n.dice, n.faces), pt->name, n.spread, n.spread > 1 ? "s" : "");
  } else if (kind == "lifeDrain")
    s += en ? std::format("\n{} · heals {}% of damage dealt", dmg(n.mul, n.dice, n.faces), n.pct)
            : std::format("\n{} · cura {}% do dano causado", dmg(n.mul, n.dice, n.faces), n.pct);
  else if (kind == "shroudOfShadows")
    s += en ? std::format("\n{} zone for {} rounds · -{}% ATK & MAG · {} per turn to those inside", areaLabel(n.radius), n.rounds, n.pct, dmg(n.tickMul, n.tickDice, n.tickFaces))
            : std::format("\nzona {} por {} rodadas · -{}% ATK e MAG · {} por turno a quem está dentro", areaLabel(n.radius), n.rounds, n.pct, dmg(n.tickMul, n.tickDice, n.tickFaces));
  else if (kind == "hemorrhage")
    s += en ? std::format("\n{} · bleeds {}D{} per turn for {}D{} turns · healing halved", dmg(n.mul, n.dice, n.faces), n.tickDice, n.tickFaces, n.durDice, n.durFaces)
            : std::format("\n{} · sangra {}D{} por turno durante {}D{} turnos · curas pela metade", dmg(n.mul, n.dice, n.faces), n.tickDice, n.tickFaces, n.durDice, n.durFaces);
  else if (kind == "profaneSilence")
    s += en ? std::format("\n{} · {} · silenced for {} turns, -1 use of highest tier", areaLabel(n.radius), dmg(n.mul, n.dice, n.faces), n.turns)
            : std::format("\n{} · {} · silenciados por {} turnos, -1 uso do maior tier", areaLabel(n.radius), dmg(n.mul, n.dice, n.faces), n.turns);
  else if (kind == "blackPestilence") {
    const PoisonTier* pt = poisonTier(n.tier);
    s += en ? std::format("\n{} (both sides) · {} · {} · poisoned deaths infect neighbors", areaLabel(n.radius), dmg(n.mul, n.dice, n.faces), pt->enName)
            : std::format("\n{} (os dois lados) · {} · {} · quem morre envenenado contagia os vizinhos", areaLabel(n.radius), dmg(n.mul, n.dice, n.faces), pt->name);
  } else if (kind == "curseOfDecay")
    s += en ? std::format("\n{} · -{}% to all stats per turn up to -{}% · {} per turn · {} turns", dmg(n.mul, n.dice, n.faces), n.spread, n.pct, dmg(n.tickMul, n.tickDice, n.tickFaces), n.turns)
            : std::format("\n{} · -{}% de todos os atributos por turno até -{}% · {} por turno · {} turnos", dmg(n.mul, n.dice, n.faces), n.spread, n.pct, dmg(n.tickMul, n.tickDice, n.tickFaces), n.turns);
  else if (kind == "soulHarvest")
    s += en ? std::format("\n{} · {} to each foe · poisons, bleeds and curses tick again · heals {}% HP per foe", areaLabel(n.radius), dmg(n.mul, n.dice, n.faces), n.pct)
            : std::format("\n{} · {} em cada inimigo · venenos, sangrias e maldições batem mais uma vez · cura {}% do HP por inimigo", areaLabel(n.radius), dmg(n.mul, n.dice, n.faces), n.pct);
  else if (kind == "phantasmalForce2") s += std::format("\n{}", dmg(n.mul, n.dice, n.faces));
  else if (kind == "devouringVoid")
    s += en ? std::format("\n{} · -{} Darkness resistance for rest of battle · below {}% HP, dies", dmg(n.mul, n.dice, n.faces), n.spread, n.pct)
            : std::format("\n{} · -{} de resistência a Escuridão pelo resto da batalha · abaixo de {}% do HP, morre", dmg(n.mul, n.dice, n.faces), n.spread, n.pct);
  else if (kind == "pillarOfFlame")
    s += en ? std::format("\n{} · {} · ground burns {}D{} for {} round{}", areaLabel(n.radius), dmg(n.mul, n.dice, n.faces), n.hazardDice, n.hazardFaces, n.rounds, n.rounds > 1 ? "s" : "")
            : std::format("\n{} · {} · o chão arde {}D{} por {} rodada{}", areaLabel(n.radius), dmg(n.mul, n.dice, n.faces), n.hazardDice, n.hazardFaces, n.rounds, n.rounds > 1 ? "s" : "");
  else if (kind == "iceLance")
    s += en ? std::format("\nline to edge · {} · subsequent targets take {}%", dmg(n.mul, n.dice, n.faces), n.pct)
            : std::format("\nreta até a borda · {} · os seguintes recebem {}%", dmg(n.mul, n.dice, n.faces), n.pct);
  else if (kind == "thunderstorm")
    s += en ? std::format("\n{} · {} · each hit echoes {}D{}+{} to a neighbor", areaLabel(n.radius), dmg(n.mul, n.dice, n.faces), n.tickDice, n.tickFaces, n.bonus)
            : std::format("\n{} · {} · cada atingido ecoa {}D{}+{} num vizinho", areaLabel(n.radius), dmg(n.mul, n.dice, n.faces), n.tickDice, n.tickFaces, n.bonus);
  else if (kind == "meteor")
    s += en ? std::format("\n{} · falls at start of your next turn · center {} · ring {}", areaLabel(n.radius), dmg(n.mul, n.dice, n.faces), dmg(n.ringMul, n.ringDice, n.ringFaces))
            : std::format("\n{} · cai no início do seu próximo turno · centro {} · anel {}", areaLabel(n.radius), dmg(n.mul, n.dice, n.faces), dmg(n.ringMul, n.ringDice, n.ringFaces));
  else if (kind == "absoluteZero")
    s += en ? std::format("\n{} · {} · ×1.5 inside an Ice Storm", areaLabel(n.radius), dmg(n.mul, n.dice, n.faces))
            : std::format("\n{} · {} · ×1.5 dentro de uma Tempestade de Gelo", areaLabel(n.radius), dmg(n.mul, n.dice, n.faces));
  else if (kind == "chainLightning")
    s += en ? std::format("\n{} · jumps up to {} times (within {} hexes), -{}% per jump", dmg(n.mul, n.dice, n.faces), n.jumps, n.length, static_cast<int>(n.decay * 100))
            : std::format("\n{} · salta até {} vezes (a {} hexes), -{}% por salto", dmg(n.mul, n.dice, n.faces), n.jumps, n.length, static_cast<int>(n.decay * 100));
  else if (kind == "eruption")
    s += en ? std::format("\naround caster, {} · {} to each foe · ring burns {} rounds", areaLabel(n.radius), dmg(n.mul, n.dice, n.faces), n.rounds)
            : std::format("\nem volta de si, {} · {} em cada inimigo · o anel arde {} rodadas", areaLabel(n.radius), dmg(n.mul, n.dice, n.faces), n.rounds);
  else if (kind == "glacialGale")
    s += en ? std::format("\n{} hex cone (both sides) · {} · pushes {} hex", n.length, dmg(n.mul, n.dice, n.faces), n.push)
            : std::format("\ncone de {} hexes (os dois lados) · {} · empurra {} hex", n.length, dmg(n.mul, n.dice, n.faces), n.push);
  else if (kind == "emberLance" || kind == "emberSpit") s += std::format("\n{}", dmg(n.mul, n.dice, n.faces));
  else if (kind == "emberBurst" || kind == "emberCataclysm")
    s += en ? std::format("\n{} (foes only) · {} · ground stays in embers {}D{} for {} round{}", areaLabel(n.radius), dmg(n.mul, n.dice, n.faces), n.hazardDice, n.hazardFaces, n.rounds, n.rounds > 1 ? "s" : "")
            : std::format("\n{} (só inimigos) · {} · o chão fica em brasa {}D{} por {} rodada{}", areaLabel(n.radius), dmg(n.mul, n.dice, n.faces), n.hazardDice, n.hazardFaces, n.rounds, n.rounds > 1 ? "s" : "");
  else if (kind == "bloodEmber")
    s += en ? std::format("\n{} · costs {}% max HP ({} HP)", dmg(n.mul, n.dice, n.faces), n.pct, std::max(1, static_cast<int>(std::floor(c.maxHp * n.pct / 100.0))))
            : std::format("\n{} · custa {}% da vida máxima ({} HP)", dmg(n.mul, n.dice, n.faces), n.pct, std::max(1, static_cast<int>(std::floor(c.maxHp * n.pct / 100.0))));
  else if (kind == "emberRain")
    s += en ? std::format("\n{} (foes only) · {} · ground stays in embers {}D{} for {} round{}", areaLabel(n.radius), dmg(n.mul, n.dice, n.faces), n.hazardDice, n.hazardFaces, n.rounds, n.rounds > 1 ? "s" : "")
            : std::format("\n{} (só inimigos) · {} · o chão fica em brasa {}D{} por {} rodada{}", areaLabel(n.radius), dmg(n.mul, n.dice, n.faces), n.hazardDice, n.hazardFaces, n.rounds, n.rounds > 1 ? "s" : "");
  else if (kind == "iceShard")
    s += en ? std::format("\n{} · -{}% MOV for {} turn", dmg(n.mul, n.dice, n.faces), n.pct, n.turns)
            : std::format("\n{} · -{}% MOV por {} turno", dmg(n.mul, n.dice, n.faces), n.pct, n.turns);
  else if (kind == "iceShackle")
    s += en ? std::format("\n{} · held (cannot move) for {} turn{}", dmg(n.mul, n.dice, n.faces), n.turns, n.turns > 1 ? "s" : "")
            : std::format("\n{} · preso (não anda) por {} turno{}", dmg(n.mul, n.dice, n.faces), n.turns, n.turns > 1 ? "s" : "");
  else if (kind == "hail" || kind == "frostNova")
    s += en ? std::format("\n{} (foes only) · {} · -{}% MOV for {} turn{}", areaLabel(n.radius), dmg(n.mul, n.dice, n.faces), n.pct, n.turns, n.turns > 1 ? "s" : "")
            : std::format("\n{} (só inimigos) · {} · -{}% MOV por {} turno{}", areaLabel(n.radius), dmg(n.mul, n.dice, n.faces), n.pct, n.turns, n.turns > 1 ? "s" : "");
  else if (kind == "shatter")
    s += en ? std::format("\n{} · ×{:g} on slowed or held targets", dmg(n.mul, n.dice, n.faces), n.tickMul)
            : std::format("\n{} · ×{:g} em quem já está lento ou preso", dmg(n.mul, n.dice, n.faces), n.tickMul);
  else if (kind == "iceAge")
    s += en ? std::format("\n{} (foes only) · {} · held (cannot move) for {} turn", areaLabel(n.radius), dmg(n.mul, n.dice, n.faces), n.turns)
            : std::format("\n{} (só inimigos) · {} · presos (não andam) por {} turno", areaLabel(n.radius), dmg(n.mul, n.dice, n.faces), n.turns);
  else if (kind == "geyser")
    s += en ? std::format("\n{} · pushes {} hex", dmg(n.mul, n.dice, n.faces), n.push)
            : std::format("\n{} · empurra {} hex", dmg(n.mul, n.dice, n.faces), n.push);
  else if (kind == "waterPrison")
    s += en ? std::format("\n{} · -{}% MOV for {} turns", dmg(n.mul, n.dice, n.faces), n.pct, n.turns)
            : std::format("\n{} · -{}% MOV por {} turnos", dmg(n.mul, n.dice, n.faces), n.pct, n.turns);
  else if (kind == "deluge")
    s += en ? std::format("\n{} (foes only) · {} · pushes {} hex", areaLabel(n.radius), dmg(n.mul, n.dice, n.faces), n.push)
            : std::format("\n{} (só inimigos) · {} · empurra {} hex", areaLabel(n.radius), dmg(n.mul, n.dice, n.faces), n.push);
  else if (kind == "maelstrom")
    s += en ? std::format("\n{} (foes only) · {} · -{}% MOV for {} turns", areaLabel(n.radius), dmg(n.mul, n.dice, n.faces), n.pct, n.turns)
            : std::format("\n{} (só inimigos) · {} · -{}% MOV por {} turnos", areaLabel(n.radius), dmg(n.mul, n.dice, n.faces), n.pct, n.turns);
  else if (kind == "brineGeysers")
    s += en ? std::format("\n{} (foes only) · {}", areaLabel(n.radius), dmg(n.mul, n.dice, n.faces))
            : std::format("\n{} (só inimigos) · {}", areaLabel(n.radius), dmg(n.mul, n.dice, n.faces));
  else if (kind == "tsunami")
    s += en ? std::format("\n{} hex cone (foes only) · {} · pushes {} hexes", n.length, dmg(n.mul, n.dice, n.faces), n.push)
            : std::format("\ncone de {} hexes (só inimigos) · {} · empurra {} hexes", n.length, dmg(n.mul, n.dice, n.faces), n.push);
  else if (kind == "tidalWave")
    s += en ? std::format("\n{} hex cone (foes only) · {} · pushes {} hex", n.length, dmg(n.mul, n.dice, n.faces), n.push)
            : std::format("\ncone de {} hexes (só inimigos) · {} · empurra {} hex", n.length, dmg(n.mul, n.dice, n.faces), n.push);
  else if (kind == "wrathOfTheSkies")
    s += en ? std::format("\n{} bolts of choice · {} each · echo 2D12+8", n.count, dmg(n.mul, n.dice, n.faces))
            : std::format("\n{} raios à escolha · {} cada · eco 2D12+8", n.count, dmg(n.mul, n.dice, n.faces));
  else if (kind == "primordialEmber")
    s += en ? std::format("\n{} (both sides) · {} · ground stays in embers {}D{} for {} rounds", areaLabel(n.radius), dmg(n.mul, n.dice, n.faces), n.hazardDice, n.hazardFaces, n.rounds)
            : std::format("\n{} (os dois lados) · {} · o chão fica em brasa {}D{} por {} rodadas", areaLabel(n.radius), dmg(n.mul, n.dice, n.faces), n.hazardDice, n.hazardFaces, n.rounds);
  // What each of the day's spells adds over the older spell it resembled (the user, 2026-11-27: "fazer as dupes valerem a pena")
  const auto burns = [&] {
    return en ? std::format("{}D{} per turn for {}D{} turns, healing halved", n.tickDice, n.tickFaces, n.durDice, n.durFaces)
              : std::format("{}D{} por turno durante {}D{} turnos, curas pela metade", n.tickDice, n.tickFaces, n.durDice, n.durFaces);
  };
  if (kind == "emberLance") s += (en ? " · wound keeps burning: " : " · a ferida segue queimando: ") + burns();
  else if (kind == "emberSpit") s += en ? std::format(" · Marked: +{}% damage taken for {} turns", n.pct, n.turns) : std::format(" · Marcado: +{}% de dano recebido por {} turnos", n.pct, n.turns);
  else if (kind == "emberRain" || kind == "maelstrom" || kind == "iceAge") s += en ? std::format(" · Marked: +{}% damage taken for 2 turns", n.spread) : std::format(" · Marcados: +{}% de dano recebido por 2 turnos", n.spread);
  else if (kind == "emberBurst" || kind == "hail") s += en ? std::format(" · {}% chance of fear for 1 turn", n.jumps) : std::format(" · {}% de chance de medo por 1 turno", n.jumps);
  else if (kind == "emberCataclysm") s += en ? std::format(" · {}% chance of fear for 2 turns · Marked: +{}% damage taken for 2 turns", n.jumps, n.spread) : std::format(" · {}% de chance de medo por 2 turnos · Marcados: +{}% de dano recebido por 2 turnos", n.jumps, n.spread);
  else if (kind == "waterPrison") s += en ? std::format(" · cannot cast for {} turn and loses 1 use of highest tier", n.rounds) : std::format(" · não conjura por {} turno e perde 1 uso do maior tier", n.rounds);
  else if (kind == "iceShard" || kind == "deluge" || kind == "frostNova") s += en ? " · cannot counter until its next turn" : " · sem contra-ataque até o próximo turno dele";
  else if (kind == "brineGeysers") s += (en ? " · salt in wounds: " : " · sal nas feridas: ") + burns();
  else if (kind == "tsunami") s += en ? std::format(" · -{}% MOV for {} turns", n.pct, n.turns) : std::format(" · -{}% MOV por {} turnos", n.pct, n.turns);
  return s;
}

std::string spellName(const std::string& kind) {
  const SpellData* s = spellData(kind);
  return s ? s->name : kind;
}

namespace {
// The English names, for the combat log in English (Ember's own names for its spells, ours for the promotions).
constexpr std::pair<const char*, const char*> kSpellNamesEnglish[] = {
    {"magicMissile", "Magic Missile"}, {"magicMissileV2", "Magic Missile"}, {"longShot", "Long Shot"}, {"piercing", "Piercing Shot"},
    {"piercingThrust", "Piercing Thrust"}, {"doubleStrike", "Double Strike"}, {"lightning", "Lightning"}, {"frost", "Frost"},
    {"shock", "Shock"}, {"cureMinor", "Cure Minor"}, {"cureWounds", "Cure Wounds"}, {"cureLight", "Healing Hands"},
    {"cureDisease", "Cure Disease"}, {"createFoodAndWater", "Create Food and Water"}, {"fantomForce", "Phantom Force"}, {"spectralBolt", "Spectral Bolt"},
    {"bloodyShot", "Bloody Shot"}, {"multiShot", "Multi Shot"}, {"provoke", "Provoke"}, {"cleave", "Cleave"}, {"swipe", "Swipe"}, {"sweep", "Sweep"},
    {"trip", "Trip"}, {"bullRush", "Bull Rush"}, {"shieldBash", "Shield Bash"}, {"executionerStrike", "Executioner's Strike"},
    {"fireball", "Fireball"}, {"blaze", "Blaze"}, {"ignite", "Ignite"}, {"iceStorm", "Ice Storm"}, {"acidCloud", "Acid Cloud"}, {"acidArrow", "MILF's Magic Arrow"}, {"causticVenom", "Caustic Venom"}, {"poisonBreath", "Poison Breath"},
    {"warp", "Warp"}, {"bless", "Bless"}, {"burningHands", "Burning Hands"}, {"turnUndead", "Turn Undead"},
    {"divineBolt", "Divine Bolt"}, {"summonFamiliar", "Summon Familiar"}, {"phantasmalForce", "Phantasmal Force"},
    {"webOfDreams", "Web of Dreams"}, {"summonFamiliar2", "Greater Familiar"}, {"summonFamiliar3", "Summon Numen"},
    {"summonFamiliar4", "Radiant Familiar"}, {"summonZombieDog", "Zombie Dog"}, {"summonSwampDeer", "Swamp Blue Deer"}, {"summonTelesm", "Summon Telesm"}, {"summonHypostasis", "Summon Hypostasis"}, {"lightningTier3", "Lightning 3"},
    {"minorVenom", "Minor Venom"}, {"familiarLifeDrain", "Life Drain"}, {"divineWrath", "Divine Wrath"},
    {"shoulderSmash", "Shoulder Smash"}, {"stampede", "Stampede"}, {"auraOfProtection", "Aura of Protection"},
    {"intimidatingPresence", "Intimidating Presence"}, {"secondWind", "Second Wind"},
    {"markOfRuin", "Mark of Ruin"}, {"creepingPlague", "Creeping Plague"}, {"lifeDrain", "Life Drain"},
    {"shroudOfShadows", "Shroud of Shadows"}, {"hemorrhage", "Hemorrhage"}, {"profaneSilence", "Profane Silence"},
    {"blackPestilence", "Black Pestilence"}, {"curseOfDecay", "Curse of Decay"}, {"soulHarvest", "Soul Harvest"},
    {"devouringVoid", "Devouring Void"}, {"pillarOfFlame", "Pillar of Flame"}, {"iceLance", "Ice Lance"},
    {"thunderstorm", "Thunderstorm"}, {"meteor", "Meteor"}, {"absoluteZero", "Absolute Zero"}, {"chainLightning", "Chain Lightning"},
    {"eruption", "Eruption"}, {"glacialGale", "Glacial Gale"}, {"tidalWave", "Tidal Wave"}, {"waterJet", "Water Jet"}, {"geyser", "Geyser"}, {"waterPrison", "Water Prison"}, {"deluge", "Deluge"},
    {"maelstrom", "Maelstrom"}, {"tsunami", "Tsunami"}, {"brineGeysers", "Brine Geysers"}, {"iceShard", "Ice Shard"}, {"iceShackle", "Ice Shackle"},
    {"hail", "Hail"}, {"shatter", "Shatter"}, {"iceAge", "Ice Age"}, {"frostNova", "Frost Nova"}, {"wrathOfTheSkies", "Wrath of the Skies"},
    {"primordialEmber", "Primordial Ember"}, {"emberRain", "Ember Rain"}, {"emberLance", "Ember Lance"}, {"bloodEmber", "Blood Ember"}, {"emberSpit", "Ember Spark"}, {"emberBurst", "Ember Burst"}, {"emberCataclysm", "Ember Cataclysm"},
    {"steelWhirlwind", "Steel Whirlwind"}, {"guardBreak", "Guard Break"}, {"warCry", "War Cry"}, {"leapingStrike", "Devastating Leap"},
    {"venomArrow", "MILF's Magic Arrow"}, {"arrowRain", "Arrow Rain"}, {"explosiveArrow", "Explosive Arrow"}, {"cripplingShot", "Crippling Shot"},
    {"arrowStorm", "Arrow Storm"}, {"deathShot", "Death Shot"},
    {"spearToss", "Spear Toss"}, {"hookPull", "Hook"}, {"poleVault", "Pole Vault"}, {"disarm", "Disarm"}, {"swapPost", "Change of Post"},
    {"impaleDrag", "Impale and Drag"}, {"sentinelVigil", "Sentinel's Vigil"}, {"sentinelStrike", "Sentinel's Thrust"},
    {"circleOfHealing", "Circle of Healing"}, {"resurrection", "Resurrection"}, {"judgment", "Judgment"},
    {"placeSwap", "Place Swap"}, {"abyssalSwap", "Abyssal Swap"}, {"arcaneBanquet", "Arcane Banquet"}, {"twinResonance", "Twin Resonance"}, {"boneLance", "Bone Lances"}, {"phantasmalForce2", "Phantasmal Force II"}, {"arcaneReflection", "Arcane Reflection"}, {"mirrorImage", "Mirror Image"}, {"detonateSummon", "Detonate Summon"},
    {"sacrificeBond", "Sacrifice Bond"}, {"nightmare", "Nightmare"}, {"empowerSummons", "Empower Summons"},
    {"cloudOfDaggers", "Cloud of Daggers"}, {"daggerStrike", "Dagger"}, {"dispelMagic", "Dispel Magic"}, {"globeOfInvulnerability", "Globe of Invulnerability"},
    {"holyStrike", "Consecrated Strike"}, {"holyTouch", "Holy Touch"}, {"crusaderOath", "Oath"}, {"crusaderMantle", "Crusader's Mantle"},
    {"arcaneBlade", "Arcane Blade"}, {"arcaneMarkBurst", "Arcane Mark"}, {"witchStitch", "Witch's Stitch"}, {"burialWeight", "Burial Weight"},
    {"arcaneBeam", "Arcane Beam"}, {"anchoredLight", "Anchored Light"}, {"luminousHalo", "Luminous Halo"},
    {"tendrilSwipe", "Tendril Swipe"}, {"shiftForm", "Transform"},
};
}  // namespace

std::string spellNameIn(const std::string& kind, bool english) {
  if (english)
    if (const TechniqueDef* t = techniqueDef(kind)) return t->en;
  if (english)
    for (const auto& [k, en] : kSpellNamesEnglish)
      if (kind == k) return en;
  return spellName(kind);
}

bool spellPorted(const std::string& kind) {
  if (isLightingSpell(kind)) return true;
  return kind == "magicMissile" || kind == "longShot" || kind == "piercing" || kind == "piercingThrust" || kind == "doubleStrike" || kind == "lightning" ||
         kind == "frost" || kind == "cureMinor" || kind == "cureWounds" || kind == "cureLight" || kind == "cureDisease" || kind == "createFoodAndWater" ||
         emberSpell(kind) != nullptr || e2Kind(kind);
}

bool spellWeaponAbility(const std::string& kind) { return weaponAbility(kind); }

bool spellInstant(const std::string& kind) {
  return kind == "createFoodAndWater" || kind == "auraOfProtection" || kind == "intimidatingPresence" || kind == "sacrificeBond" || kind == "arcaneReflection" ||
         kind == "empowerSummons" || kind == "cloudOfDaggers";
}
// An area around the caster, shown at once and cast on Confirmar. Grito de Guerra, Vigília da Sentinela and Erupção were instant (cast the
// moment the socket was pressed, the area never shown): the user, 2026-10-19: "how the fuck im going to cast something without knowing the
// area of effect".
bool spellSelfArea(const std::string& kind) {
  if (kind == "luminousHalo") return true;
  return kind == "sweep" || kind == "turnUndead" || kind == "steelWhirlwind" || kind == "warCry" || kind == "sentinelVigil" || kind == "eruption" ||
         kind == "globeOfInvulnerability" || kind == "crusaderMantle" || kind == "crossguard" || kind == "steadyFooting" || kind == "plantTheLine";
}
bool spellPassive(const std::string& kind) { return kind == "crusaderOath" || kind == "riposte"; }
bool spellAimsDirection(const std::string& kind) {
  if (kind == "arcaneBeam") return true;
  return kind == "piercing" || kind == "piercingThrust" || kind == "frost" || kind == "iceLance" || kind == "glacialGale" || kind == "tidalWave" || kind == "tsunami" ||
         kind == "burningHands" || kind == "poisonBreath" || kind == "divineWrath" || kind == "stampede" || kind == "boneLance";
}

int potionIndex(const std::string& id) {
  for (int i = 0; i < 7; ++i)
    if (id == kPotionIds[i]) return i;
  return -1;
}

std::string potionName(const std::string& id) {
  const PotionData* p = potionData(id);
  if (!p) return id;
  const char* label = pick(p->name, p->enName);
  return p->dice > 0 ? std::format("{} {}D{}{}", label, p->dice, p->faces, p->bonus ? std::format("+{}", p->bonus) : "") : label;  // potionLabel
}

bool potionTargetValid(const Battle& b, size_t actor, BattleHex cell, std::string* error) {
  const BattleUnit& a = b.units()[actor];
  auto fail = [&](const char* why) {
    if (error) *error = why;
    return false;
  };
  // validPotionTarget: an alive ally standing on the hex, the actor itself or one hex away; else potionTargetError.
  for (const BattleUnit& t : b.units())
    if (t.alive && t.side == "player" && t.x == cell.x && t.y == cell.y) {
      if (&t == &a || hexDist({a.x, a.y}, cell) == 1) return true;
      break;
    }
  const int occupant = firstAt(b, cell);
  if (occupant < 0) return fail(pick("Não há aliado nessa casa. Escolha você ou um aliado adjacente.", "No ally on that hex. Pick yourself or an adjacent ally."));
  const BattleUnit& o = b.units()[static_cast<size_t>(occupant)];
  if (o.side != "player") return fail(pick("Poções só podem ser usadas em você ou em um aliado.", "Potions can only be used on yourself or an ally."));
  if (static_cast<size_t>(occupant) != actor && hexDist({a.x, a.y}, cell) != 1)
    return fail(pick("Esse aliado está longe demais; poções alcançam apenas o próprio personagem ou um aliado adjacente.",
                     "That ally is too far; potions only reach yourself or an adjacent ally."));
  return fail(pick("Esse personagem não pode receber esta poção agora.", "That character cannot receive this potion now."));
}

std::optional<BattleStep> usePotion(const Battle& b, size_t actor, const std::string& id, BattleHex cell, std::string* error) {
  const BattleUnit& a = b.units()[actor];
  const PotionData* p = potionData(id);
  const int slot = potionIndex(id);
  auto fail = [&](const std::string& why) -> std::optional<BattleStep> {
    if (error) *error = why;
    return std::nullopt;
  };
  if (!p || slot < 0 || a.side != "player" || !a.alive || a.bag[slot] <= 0) return fail(pick("Sem essa poção.", "No such potion left."));
  if (!apCanAfford(a, apCost(b, a, ApAction::potion())))  // Action Points: 5 to drink or hand it
    return fail(gLogEnglish ? std::format("Not enough AP for potion ({} AP).", apCost(b, a, ApAction::potion()))
                            : std::format("Sem PA para a poção ({} PA).", apCost(b, a, ApAction::potion())));
  if (!potionTargetValid(b, actor, cell, error)) return std::nullopt;
  size_t target = actor;
  for (size_t i = 0; i < b.units().size(); ++i)
    if (b.units()[i].alive && b.units()[i].side == "player" && b.units()[i].x == cell.x && b.units()[i].y == cell.y) {
      target = i;
      break;
    }
  const BattleUnit& t = b.units()[target];
  // applyPotion's refusals (nothing spent, the turn goes on)
  if (p->effect == 'd' && !t.diseased && !t.poisoned)
    return fail(gLogEnglish ? std::format("{} · {} is not sick.", p->enName, t.name) : std::format("{} · {} não está doente.", p->name, t.name));
  if (p->effect == 'm') {
    bool room = false;
    for (int k = 0; k < 10 && !room; ++k) {
      const int cap = t.level >= 1 && static_cast<size_t>(t.level) <= t.growth.size() ? t.growth[static_cast<size_t>(t.level - 1)][static_cast<size_t>(5 + k)] : 0;
      room = cap > 0 && t.spells[k] < cap;
    }
    if (!room)
      return fail(gLogEnglish ? std::format("{} · {}'s spells are already full.", p->enName, t.name)
                              : std::format("{} · magias de {} já estão no máximo.", p->name, t.name));
  }
  if (p->effect == 'h' && t.hp >= t.maxHp)
    return fail(gLogEnglish ? std::format("{} is already at full HP.", t.name) : std::format("{} já está com HP cheio.", t.name));
  BattleStep s;
  s.type = BattleStep::Type::Potion;
  s.att = actor, s.def = target;
  s.kind = "potion";
  s.potion = id;
  return s;
}

void inflictDisease(BattleUnit& u, const std::string& tier, const std::string& type) {
  if (u.diseased) return;
  u.diseaseTier = tier; u.diseaseType = type;
  u.diseased = true;
  u.diseaseMinutesLeft = ailmentDays(u.diseaseTier) * kMinutesPerDay;
  u.diseaseBase = BattleUnit::Stats{u.atk, u.mag, u.def, u.dex, u.mov};
  auto pen = [](int n) { return static_cast<int>(jsRound(n * (1 - kDiseasePenalty))); };
  u.atk = pen(u.atk), u.mag = pen(u.mag), u.def = pen(u.def), u.dex = pen(u.dex);
  u.mov = std::max(1, pen(u.mov));
}

void reapplyGear(BattleUnit& u) {
  if (u.level < 1 || static_cast<size_t>(u.level) > u.growth.size()) return;
  const std::array<int, 16>& g = u.growth[static_cast<size_t>(u.level - 1)];
  const double keep = 1 - u.hungerPenaltyPct, sick = u.diseased ? 1 - kDiseasePenalty : 1;
  auto r = [](double v) { return static_cast<int>(jsRound(v)); };
  u.maxHp = r((g[0] + u.pointHp + u.gearHp) * keep);
  const BattleUnit::Stats base{r((g[1] + u.pointAtk + u.gearAtk) * keep), r((g[2] + u.pointMag + u.gearMag) * keep), r((g[3] + u.pointDef + u.gearDef) * keep),
                               r((g[4] + u.pointDex + u.gearDex) * keep), g[15] + u.gearMov};
  u.atk = r(base.atk * sick), u.mag = r(base.mag * sick), u.def = r(base.def * sick), u.dex = r(base.dex * sick);
  u.mov = u.diseased ? std::max(1, r(base.mov * sick)) : base.mov;
  u.diseaseBase = u.diseased ? std::optional(base) : std::nullopt;
  u.hp = std::min(u.maxHp, u.hp);
}

void spawnConditions(BattleUnit& u) {
  if (u.level < 1 || static_cast<size_t>(u.level) > u.growth.size()) return;
  const std::array<int, 16>& g = u.growth[static_cast<size_t>(u.level - 1)];
  const double keep = 1 - u.hungerPenaltyPct, sick = u.diseased ? 1 - kDiseasePenalty : 1;
  auto r = [](double v) { return static_cast<int>(jsRound(v)); };
  // spawnUnit: one rounding of class + points + gear, x hunger x disease (reapplyGear rounds twice)
  u.maxHp = r((g[0] + u.pointHp + u.gearHp) * keep);
  u.atk = r((g[1] + u.pointAtk + u.gearAtk) * keep * sick), u.mag = r((g[2] + u.pointMag + u.gearMag) * keep * sick);
  u.def = r((g[3] + u.pointDef + u.gearDef) * keep * sick), u.dex = r((g[4] + u.pointDex + u.gearDex) * keep * sick);
  u.mov = u.diseased ? std::max(1, r((g[15] + u.gearMov) * sick)) : g[15] + u.gearMov;
  u.diseaseBase = u.diseased ? std::optional(BattleUnit::Stats{r((g[1] + u.pointAtk + u.gearAtk) * keep), r((g[2] + u.pointMag + u.gearMag) * keep),
                                                               r((g[3] + u.pointDef + u.gearDef) * keep), r((g[4] + u.pointDex + u.gearDex) * keep), g[15] + u.gearMov})
                             : std::nullopt;
  u.hp = std::min(u.hp, u.maxHp);
}

void hurtScene(Battle& b) {
  for (size_t i = 0; i < b.units().size(); ++i) {
    BattleUnit& u = b.units()[i];
    if (u.alive) u.hp = std::max(1, u.maxHp / 2);
    if (i % 2 == 0 && u.side == "player") inflictDisease(u);
    if (i % 3 == 0) u.poisoned = true, u.poisonTier = "lesser";
    u.fullness = 0.0;
    for (int t = 0; t < 10; ++t) u.spells[t] /= 2;
  }
}

std::string spellPose(const std::string& kind) {
  if (kind == "cureMinor" || kind == "cureWounds" || kind == "cureLight" || kind == "cureDisease" || kind == "bless" || kind == "circleOfHealing" ||
      kind == "resurrection" || kind == "holyTouch")
    return "heal";
  if (kind == "longShot" || kind == "bloodyShot" || kind == "multiShot" || kind == "piercing" || kind == "doubleStrike" || kind == "piercingThrust" ||
      cleaveLike(kind) || kind == "sweep" || kind == "trip" || kind == "bullRush" || kind == "executionerStrike" || kind == "shieldBash" ||
      kind == "shoulderSmash" || kind == "stampede" || kind == "steelWhirlwind" || kind == "guardBreak" || kind == "warCry" || kind == "leapingStrike" || kind == "holyStrike" ||
      kind == "arcaneBlade" || techniqueKind(kind) ||
      archerShot(kind) || archerVolley(kind) || (lancerKind(kind) && kind != "sentinelVigil"))
    return "attack";
  // the holy damage spells play the caster's holy cast (the user, 2026-11-28, Salazar V2: "Holy bolt is when he is casting holy dmg
  // spells. the other casting is for the other spells"); a unit without a "castHoly" pose plays its "cast" (MapStage's fallback)
  if (kind == "divineBolt" || kind == "turnUndead" || kind == "judgment" || kind == "divineWrath") return "castHoly";
  return "cast";
}

int spellTierNumber(const std::string& kind) {
  if (kind == "bullRush" && bullRushTier3()) return 3;  // the heroes' (unitTierOf)
  if (kind == "summonFamiliar3" && progressionEnabled()) return 6;
  if (kind == "summonZombieDog" && progressionEnabled()) return 8;
  return spellTierOf(kind == "magicMissileV2" ? "magicMissile" : kind);
}

int spellUsesLeft(const Battle& b, size_t unit, const std::string& kind) {
  const BattleUnit& u = b.units()[unit];
  if (isLightingSpell(kind)) return (u.level >= lightingSpellLearnLevel(kind) && u.mana >= lightingSpellManaCost(kind)) ? 1 : 0;
  if (kind == "twinResonance" && u.classId == "hypostasis") return 1;  // every cast pays 8 AP, with no charge pool
  if (kind == "swipe" && u.classId == "hypostasis") return 1;          // its Swipe: AP only (a summon has no tier pool)
  if (kind == "abyssalSwap" && u.classId == "familiar2") return u.spellCharges / std::max(1, abyssalSwapPower(u.level).chargeCost);
  if (kind == "arcaneBanquet" && u.classId == "familiar2") return u.spellCharges / std::max(1, arcaneBanquetPower(u.level).chargeCost);
  if (kind == "shock" && u.classId != "familiar4") return u.shockCharges;
  if (kind == "fantomForce") return u.fantomForceCharges;
  if (kind == "spectralBolt") return u.spectralCharges;
  if (kind == "familiarLifeDrain") return u.lifeDrainCharges.value_or(1);
  if (familiarOwnSpell(u, kind == "magicMissileV2" ? "magicMissile" : kind)) return u.spellCharges;
  return tierRemaining(u, kind == "magicMissileV2" ? "magicMissile" : kind);
}

std::vector<ArcaneBanquetOption> arcaneBanquetOptions(const Battle& b, size_t caster, size_t target) {
  std::vector<ArcaneBanquetOption> out;
  if (caster >= b.units().size() || target >= b.units().size()) return out;
  const BattleUnit& familiar = b.units()[caster];
  const BattleUnit& foe = b.units()[target];
  auto add = [&](std::string id, std::string label, bool present, std::string reason = {}) {
    if (!present) return;
    ArcaneBanquetOption option{std::move(id), std::move(label), std::move(reason), false};
    option.available = option.reason.empty();
    out.push_back(std::move(option));
  };
  if (foe.blessedRoundsLeft > 0 && foe.blessedHitBonusPct > 0) {
    std::string reason;
    if (familiar.blessedHitBonusPct > foe.blessedHitBonusPct ||
        (familiar.blessedHitBonusPct == foe.blessedHitBonusPct && familiar.blessedRoundsLeft >= foe.blessedRoundsLeft))
      reason = pick("O familiar já tem uma Bênção igual ou superior.", "The familiar already has an equal or stronger Blessing.");
    add("bless", std::format("{} +{}% · {} {}", pick("Bênção", "Blessing"), static_cast<int>(jsRound(foe.blessedHitBonusPct * 100)), foe.blessedRoundsLeft,
                              pick("rodadas", "rounds")), true, std::move(reason));
  }
  if (foe.cond.rallyPct > 0) {
    std::string reason;
    if (familiar.cond.rallyPct > foe.cond.rallyPct ||
        (familiar.cond.rallyPct == foe.cond.rallyPct && familiar.cond.rallyTurns >= foe.cond.rallyTurns))
      reason = pick("O familiar já tem um aumento de ataque igual ou superior.", "The familiar already has an equal or stronger attack boon.");
    add("rally", std::format("{} +{}% ATK · {} {}", pick("Grito de Guerra", "War Cry"), foe.cond.rallyPct, foe.cond.rallyTurns + 1,
                              pick("rodadas", "rounds")), true, std::move(reason));
  }
  if (foe.cond.mantleDice > 0 && foe.cond.mantleTurns > 0) {
    std::string reason;
    if (familiar.cond.mantleDice > foe.cond.mantleDice ||
        (familiar.cond.mantleDice == foe.cond.mantleDice && familiar.cond.mantleFaces > foe.cond.mantleFaces) ||
        (familiar.cond.mantleDice == foe.cond.mantleDice && familiar.cond.mantleFaces == foe.cond.mantleFaces && familiar.cond.mantleTurns >= foe.cond.mantleTurns))
      reason = pick("O familiar já tem um Manto igual ou superior.", "The familiar already has an equal or stronger Mantle.");
    if (reason.empty()) reason = pick("Indisponível: esse efeito não pode ser dissipado no sistema atual.", "Unavailable: this effect cannot be dispelled in the current rules.");
    add("mantle", std::format("{} {}D{} · {} {}", pick("Manto do Cruzado", "Crusader's Mantle"), foe.cond.mantleDice, foe.cond.mantleFaces,
                                foe.cond.mantleTurns, pick("rodadas", "rounds")), true, std::move(reason));
  }
  if (foe.cond.mirrorCopies > 0 && foe.cond.mirrorRounds > 0) {
    std::string reason;
    if (familiar.cond.mirrorCopies > foe.cond.mirrorCopies ||
        (familiar.cond.mirrorCopies == foe.cond.mirrorCopies && familiar.cond.mirrorRounds >= foe.cond.mirrorRounds))
      reason = pick("O familiar já tem uma Imagem Espelhada igual ou superior.", "The familiar already has an equal or stronger Mirror Image.");
    if (reason.empty()) reason = pick("Indisponível: esse efeito não pode ser dissipado no sistema atual.", "Unavailable: this effect cannot be dispelled in the current rules.");
    add("mirror", std::format("{} ×{} · {} {}", pick("Imagem Espelhada", "Mirror Image"), foe.cond.mirrorCopies, foe.cond.mirrorRounds,
                               pick("rodadas", "rounds")), true, std::move(reason));
  }
  if (foe.cond.reflectTurns > 0) {
    std::string reason;
    if (familiar.cond.reflectPct > foe.cond.reflectPct ||
        (familiar.cond.reflectPct == foe.cond.reflectPct && familiar.cond.reflectTurns >= foe.cond.reflectTurns))
      reason = pick("O familiar já tem um Reflexo Arcano igual ou superior.", "The familiar already has an equal or stronger Arcane Reflection.");
    if (reason.empty()) reason = pick("Indisponível: esse efeito não pode ser dissipado no sistema atual.", "Unavailable: this effect cannot be dispelled in the current rules.");
    add("reflection", std::format("{} {}% · {} {}", pick("Reflexo Arcano", "Arcane Reflection"), foe.cond.reflectPct, foe.cond.reflectTurns,
                                  pick("rodadas", "rounds")), true, std::move(reason));
  }
  if (foe.cond.daggers > 0) {
    std::string reason;
    if (familiar.cond.daggers >= foe.cond.daggers)
      reason = pick("O familiar já tem tantas ou mais cargas de adagas.", "The familiar already has as many or more dagger charges.");
    if (reason.empty()) reason = pick("Indisponível: cargas persistentes não são dissipáveis.", "Unavailable: persistent charges cannot be dispelled.");
    add("daggers", std::format("{} ×{}", pick("Nuvem de Adagas", "Cloud of Daggers"), foe.cond.daggers), true, std::move(reason));
  }
  if (foe.cond.empowerPct > 0 && foe.cond.empowerRounds > 0) {
    std::string reason;
    if (!familiar.summoned) reason = pick("Este efeito só funciona em uma invocação.", "This effect only works on a summon.");
    else if (familiar.cond.empowerPct > foe.cond.empowerPct ||
             (familiar.cond.empowerPct == foe.cond.empowerPct && familiar.cond.empowerRounds >= foe.cond.empowerRounds))
      reason = pick("O familiar já tem Fortalecimento igual ou superior.", "The familiar already has equal or stronger Empowerment.");
    if (reason.empty()) reason = pick("Indisponível: esse efeito não pode ser dissipado no sistema atual.", "Unavailable: this effect cannot be dispelled in the current rules.");
    add("empower", std::format("{} +{}% · {} {}", pick("Fortalecer Invocações", "Empower Summons"), foe.cond.empowerPct, foe.cond.empowerRounds,
                                pick("rodadas", "rounds")), true, std::move(reason));
  }
  if (foe.cond.bondPct > 0)
    add("bond", pick("Elo de Sacrifício", "Sacrifice Bond"), true,
        pick("Indisponível: o vínculo depende do invocador original.", "Unavailable: the bond depends on its original summoner."));
  if (foe.cond.vigilPct > 0)
    add("vigil", pick("Vigília da Sentinela", "Sentinel's Vigil"), true,
        pick("Indisponível: postura passiva, dissipada ao fim do turno.", "Unavailable: passive stance, removed at turn end."));
  if (std::find(foe.spellList.begin(), foe.spellList.end(), std::string("crusaderOath")) != foe.spellList.end())
    add("oath", pick("Juramento do Cruzado", "Crusader's Oath"), true,
        pick("Indisponível: habilidade passiva ligada à classe.", "Unavailable: class-bound passive ability."));
  return out;
}

int spellTargetCount(const Battle& b, size_t unit, const std::string& kind) {
  if (kind == "twinResonance") return 2;
  if (techniqueKind(kind)) return techniqueTargetCount(b, unit, kind);  // Kael's step techniques: a hex and a foe (Garam's: by the moon)
  if (kind == "wrathOfTheSkies") return emberNumbers(kind, b.units()[unit].level).count;
  if (kind == "multiShot") return multiShotTargets(b.units()[unit].level);
  return kind == "magicMissile" || kind == "magicMissileV2" ? magicMissileCount(b.units()[unit].level) : 1;
}
int twinResonanceTargetGap(const BattleUnit& caster) { return twinResonancePower(caster.level).targetGap; }

std::vector<BattleHex> spellZone(const Battle& b, size_t caster, const std::string& kind) {
  const BattleUnit& u = b.units()[caster];
  const BattleHex from{u.x, u.y};
  std::vector<BattleHex> zone;
  if (spellInstant(kind)) return zone;
  int minRange = 0, maxRange = -1;
  bool shot = false, arrow = false;
  const auto grown = [&](int base) { return grownReach(kind, base, u.level); };
  if (techniqueKind(kind)) minRange = techniqueReach(b, kind) > 0 ? 1 : 0, maxRange = techniqueReach(b, kind);  // Kael's: beside him, or 2 hexes
  else if (kind == "longShot") minRange = u.minRange, maxRange = grown(kLongShotRange), shot = true, arrow = true;
  else if (kind == "lightning") maxRange = grown(kLightningRange);
  else if (kind == "shock") maxRange = kShockRange;
  else if (kind == "magicMissile" || kind == "magicMissileV2") maxRange = grown(kMissileRange), shot = true;
  else if (kind == "doubleStrike") minRange = u.minRange, maxRange = u.maxRange, shot = u.maxRange > 1, arrow = true;
  else if (const CureData* cure = cureData(kind)) maxRange = grownReach(kind, cure->range, u.level);
  else if (kind == "cureDisease") maxRange = grown(kCureDiseaseRange);
  else if (emberBoltSpell(kind) || emberAreaSpell(kind)) maxRange = emberNumbers(kind, u.level).range;  // ours: no line of fire needed
  else if (kind == "resurrection") maxRange = 1;  // the fallen ally beside the caster (or under its feet)
  // The Conjurador's: an ally / a summon in reach; the bone lance is a ray
  else if (kind == "placeSwap" || kind == "mirrorImage" || kind == "detonateSummon") maxRange = emberNumbers(kind, u.level).range;
  else if (kind == "boneLance") maxRange = -1;
  else if (kind == "dispelMagic") maxRange = emberNumbers(kind, u.level).range;  // the Mago Negro's: any hex in reach, no line of fire
  else if (kind == "globeOfInvulnerability") maxRange = 0;
  else if (kind == "guardBreak" || kind == "holyStrike") minRange = u.minRange, maxRange = u.maxRange, shot = u.maxRange > 1, arrow = true;  // the weapon's reach
  else if (kind == "holyTouch") minRange = 1, maxRange = 1;  // an ally beside him
  else if (kind == "arcaneBlade") minRange = 1, maxRange = emberNumbers(kind, u.level).range;  // Selene's: a foe in the blade's reach
  else if (kind == "crusaderMantle") maxRange = 0;
  else if (kind == "crusaderOath") return zone;  // a passive: nothing to aim
  else if (kind == "steelWhirlwind") maxRange = 1;
  else if (kind == "leapingStrike") maxRange = -1;  // wherever a landing exists
  else if (archerShot(kind)) minRange = u.minRange, maxRange = shotReach(u.maxRange, emberNumbers(kind, u.level).length), shot = true, arrow = true;
  else if (archerVolley(kind)) maxRange = emberNumbers(kind, u.level).range;  // from above: no line of fire
  // The Lanceiro's: the hook flies (a line of fire), the vault and the throw work on a neighbour, the swap reaches an ally
  else if (kind == "hookPull") minRange = 2, maxRange = emberNumbers(kind, u.level).range, shot = true, arrow = true;
  else if (kind == "poleVault") maxRange = 1;
  else if (kind == "disarm") minRange = u.minRange, maxRange = u.maxRange, shot = u.maxRange > 1, arrow = true;  // the weapon's reach
  else if (kind == "swapPost") maxRange = emberNumbers(kind, u.level).range;
  else if (kind == "spearToss" || kind == "impaleDrag") maxRange = -1;  // wherever a throw / a drag can end
  else if (kind == "fireball") maxRange = grown(kFireballRange), shot = true;
  else if (kind == "ignite") maxRange = grown(kIgniteRange), shot = true;
  else if (kind == "blaze") maxRange = kBlazeRange, shot = true;
  else if (kind == "causticVenom") maxRange = grown(kCausticVenom.range), shot = true;
  else if (kind == "minorVenom") maxRange = grown(kMinorVenom.range), shot = true;
  else if (kind == "divineBolt") maxRange = grown(kDivineBolt.range), shot = true;
  else if (kind == "webOfDreams") maxRange = grown(kWebRange), shot = true;
  else if (kind == "witchStitch") maxRange = witchStitchPower(u.level).range, shot = true;
  else if (kind == "burialWeight") maxRange = burialWeightPower(u.level).range, shot = true;
  else if (kind == "abyssalSwap") maxRange = abyssalSwapPower(u.level).range, shot = true;
  else if (kind == "arcaneBanquet") maxRange = arcaneBanquetPower(u.level).range, shot = true;
  else if (kind == "twinResonance") maxRange = twinResonancePower(u.level).range, shot = true;
  else if (kind == "iceStorm" || kind == "acidCloud") maxRange = grown(iceStormPower(u.level).range), shot = true;
  else if (kind == "bloodyShot") minRange = u.minRange, maxRange = grown(kBloodyShotRange), shot = true, arrow = true;
  else if (kind == "multiShot") minRange = u.minRange, maxRange = grown(kMultiShotRange), shot = true, arrow = true;
  else if (kind == "lightningTier3") maxRange = grown(kLightningT3Range);
  else if (kind == "phantasmalForce") maxRange = grown(kPhantasmalRange), shot = true;
  else if (kind == "trip" || kind == "executionerStrike" || kind == "shieldBash") minRange = u.minRange, maxRange = u.maxRange, shot = u.maxRange > 1, arrow = true;
  else if (kind == "familiarLifeDrain") maxRange = kLifeDrainRange;
  else if (kind == "provoke") maxRange = provokePower(u.level).range;
  else if (cleaveLike(kind) || kind == "shoulderSmash") maxRange = 1;
  else if (kind == "sweep") minRange = 1, maxRange = kSweepRadius;
  else if (kind == "arcaneBeam") minRange = 1, maxRange = static_cast<int>(std::round(lightMetricsForPower(effectiveLightPower("arcaneBeam", u.level)).coneLengthHex));
  else if (kind == "anchoredLight") minRange = 0, maxRange = static_cast<int>(std::floor(lightMetricsForPower(effectiveLightPower("anchoredLight", u.level)).conjurerRangeHex + 0.001f));
  else if (kind == "luminousHalo" || kind == "sentinelVigil") minRange = 0, maxRange = 0;
  else if (kind == "piercingThrust") minRange = 1, maxRange = u.maxRange + 1 + spellGains("piercingThrust", u.level).n('l');
  else if (kind == "piercing") minRange = 1, maxRange = shotReach(u.maxRange, emberNumbers("piercing", u.level).length);
  else if (kind == "frost") minRange = 1, maxRange = frostPower(u.level).length;
  else if (kind == "iceLance") minRange = 1, maxRange = 9;
  else if (kind == "glacialGale") minRange = 1, maxRange = emberNumbers("glacialGale", u.level).length;
  else if (kind == "tidalWave" || kind == "tsunami") minRange = 1, maxRange = emberNumbers(kind, u.level).length;
  else if (const SummonSpec* sp = summonSpec(kind)) minRange = 1, maxRange = grownReach(kind, sp->range, u.level);
  else if (kind == "bullRush") minRange = 1, maxRange = grownReach("bullRush", kBullRushRange, u.level);
  else if (kind == "spearToss") minRange = 1, maxRange = 1 + emberNumbers("spearToss", u.level).range;
  else if (kind == "impaleDrag") minRange = 1, maxRange = 1 + emberNumbers("impaleDrag", u.level).length;
  else if (kind == "poleVault") minRange = 1, maxRange = 1;
  else if (kind == "leapingStrike") minRange = 1, maxRange = emberNumbers("leapingStrike", u.level).range + 1;
  for (int y = 0; y < b.rows(); ++y)
    for (int x = 0; x < b.cols(); ++x) {
      const BattleHex cell{x, y};
      const int d = hexDist(from, cell);
      if (kind == "spearToss" || kind == "impaleDrag") {
        if (d >= minRange && (maxRange < 0 || d <= maxRange) && spellAimValid(b, caster, kind, cell)) zone.push_back(cell);
        continue;
      }
      if (kind == "poleVault") {
        if (d == 1) {
          zone.push_back(cell);
          if (const std::optional<BattleHex> landing = vaultLanding(b, caster, cell)) zone.push_back(*landing);
        }
        continue;
      }
      if (spellAimsDirection(kind)) {
        if (d >= minRange && (maxRange < 0 || d <= maxRange)) zone.push_back(cell);
        continue;
      }
      if (maxRange < 0) {
        if (d <= 9 && spellAimValid(b, caster, kind, cell)) zone.push_back(cell);
        continue;
      }
      if (d < minRange || d > maxRange) continue;
      if (shot && d > 0 && !clearShot(b, from, cell, arrow)) continue;
      zone.push_back(cell);
    }
  return zone;
}

bool spellAimValid(const Battle& b, size_t caster, const std::string& kind, BattleHex cell, std::string* error) {
  const BattleUnit& u = b.units()[caster];
  const BattleHex from{u.x, u.y};
  auto fail = [&](const char* why) {
    if (error) *error = why;
    return false;
  };
  if (!b.inBounds(cell.x, cell.y)) return fail("Fora do mapa.");
  if (kind == "arcaneBeam") {
    if (cell == from) return fail("Escolha uma direção.");
    return true;
  }
  if (kind == "anchoredLight") {
    const int power = effectiveLightPower("anchoredLight", u.level);
    const LightSpellMetrics m = lightMetricsForPower(power);
    const int d = hexDist(from, cell);
    if (d > static_cast<int>(std::floor(m.conjurerRangeHex + 0.001f))) {
      return fail(std::format("Alvo fora de alcance (máximo {:g} hexes).", m.conjurerRangeHex).c_str());
    }
    return true;
  }
  if (kind == "luminousHalo") {
    if (cell != from) return fail("O Halo Luminoso é conjurado sobre o próprio conjurador.");
    return true;
  }
  if (techniqueKind(kind)) return techniqueAimValid(b, caster, kind, cell, error);  // Kael's (SpellsVanguard.inc)
  const int here = occAt(b, cell);
  const int d = hexDist(from, cell);
  if (kind == "frost") return frostTiles(b, from, cell, u.level).empty() ? fail("Escolha uma reta a partir do personagem.") : true;
  if (kind == "longShot") {
    if (here < 0) return fail("Não há unidade na casa selecionada.");
    if (!targetable(b, here)) return fail("Escolha um inimigo visível.");
    if (d < u.minRange) return fail("Alvo perto demais.");
    if (const int reach = grownReach(kind, kLongShotRange, u.level); d > reach)
      return fail(std::format("Alvo fora de alcance (máximo {} hexes).", reach).c_str());
    return clearShot(b, from, cell, true) ? true : fail("O tiro está bloqueado.");
  }
  if (kind == "piercing") return piercingRay(b, from, cell).empty() ? fail("Escolha uma reta válida.") : true;
  if (kind == "piercingThrust") return piercingThrustRay(b, u, cell).empty() ? fail("Escolha uma reta na frente.") : true;
  if (kind == "lightning" || kind == "shock") {
    if (!targetable(b, here)) return fail(here < 0 ? "Não há unidade na casa selecionada." : "Escolha um inimigo visível.");
    const int reach = kind == "lightning" ? grownReach(kind, kLightningRange, u.level) : kShockRange;
    return d <= reach ? true : fail(std::format("Alvo fora de alcance (máximo {} hexes).", reach).c_str());
  }
  if (kind == "magicMissile" || kind == "magicMissileV2") {
    // magicMissileTargetError, then targetable
    if (here < 0 || !b.units()[static_cast<size_t>(here)].alive || b.units()[static_cast<size_t>(here)].hidden) return fail("Não há inimigo visível nessa casa.");
    const std::string& side = b.units()[static_cast<size_t>(here)].side;
    if (!b.debugFreeCast() && side != "enemy" && side != "neutral") return fail("Míssil Mágico não pode mirar em aliados.");
    if (const int reach = grownReach(kind, kMissileRange, u.level); d > reach)
      return fail(std::format("Alvo fora de alcance (máximo {} hexes).", reach).c_str());
    if (!clearShot(b, from, cell, false)) return fail("O tiro está bloqueado.");
    return targetable(b, here) ? true : fail("Não há inimigo visível nessa casa.");
  }
  if (kind == "doubleStrike") {
    if (here < 0) return fail("Não há unidade na casa selecionada.");
    const BattleUnit& f = b.units()[static_cast<size_t>(here)];
    if (!f.alive || f.side == u.side) return fail("Essa habilidade não pode mirar em uma aliada.");
    return canHitFrom(b, caster, from, static_cast<size_t>(here)) ? true : fail("Esse inimigo não está ao alcance ou não pode ser atingido daqui.");
  }
  if (const CureData* cure = cureData(kind)) {
    if (d > grownReach(kind, cure->range, u.level)) {
      const std::string why = std::format("Alvo fora de alcance (máximo {} hexes).", grownReach(kind, cure->range, u.level));
      if (error) *error = why;
      return false;
    }
    if (here < 0 || !b.units()[static_cast<size_t>(here)].alive) return fail("Escolha uma aliada na casa selecionada.");
    const BattleUnit& w = b.units()[static_cast<size_t>(here)];
    if (b.debugFreeCast()) return true;  // validHealTarget: anyone alive in range
    if (w.side != "player") return fail("Essa cura só pode ser usada em uma aliada.");
    return w.hp < w.maxHp ? true : fail("Essa aliada está com a vida cheia.");
  }
  if (kind == "cureDisease") {  // validCureDiseaseTarget, spellAimError
    if (const int reach = grownReach(kind, kCureDiseaseRange, u.level); d > reach)
      return fail(std::format("Alvo fora de alcance (máximo {} hexes).", reach).c_str());
    if (here < 0 || !b.units()[static_cast<size_t>(here)].alive) return fail("Escolha uma aliada na casa selecionada.");
    const BattleUnit& w = b.units()[static_cast<size_t>(here)];
    if (b.debugFreeCast()) return true;
    if (w.side != "player") return fail("A cura de doença só pode ser usada em uma aliada.");
    return w.diseased || w.poisoned ? true : fail("Essa aliada não está doente nem envenenada.");
  }
  if (kind == "createFoodAndWater") return cell == from ? true : fail("Esta magia não precisa de alvo.");  // no aim: self-centred
  // EmberEngine's own spells
  if (bool valid = false; aimE2(b, caster, kind, cell, valid, error)) return valid;
  if (emberSpell(kind)) {
    const EmberNumbers n = emberNumbers(kind, u.level);
    if (kind == "eruption") return cell == from ? true : fail("Esta magia não precisa de alvo.");
    // The Guerreiro's skills
    if (kind == "steelWhirlwind" || kind == "warCry") return cell == from ? true : fail("Esta habilidade não precisa de alvo.");
    if (kind == "guardBreak" || kind == "holyStrike") {
      if (!targetable(b, here)) return fail(here < 0 ? "Não há unidade na casa selecionada." : "Escolha um inimigo visível.");
      return canHitFrom(b, caster, from, static_cast<size_t>(here)) ? true : fail("Esse inimigo não está ao alcance da arma.");
    }
    // Selene's
    if (kind == "arcaneBlade") {
      if (!targetable(b, here)) return fail(here < 0 ? "Não há unidade na casa selecionada." : "Escolha um inimigo visível.");
      if (besideUnit(b, from, static_cast<size_t>(here), n.range)) return true;
      if (error) *error = std::format("Alvo fora de alcance (máximo {} hexes).", n.range);
      return false;
    }
    // The Cruzado's
    if (kind == "holyTouch") {
      if (here < 0 || static_cast<size_t>(here) == caster || !b.units()[static_cast<size_t>(here)].alive || b.units()[static_cast<size_t>(here)].side != u.side)
        return fail("Escolha um aliado ao lado.");
      if (d > n.range) return fail("O aliado precisa estar ao lado.");
      const BattleUnit& w = b.units()[static_cast<size_t>(here)];
      return b.debugFreeCast() || w.hp < w.maxHp ? true : fail("Esse aliado está com a vida cheia.");
    }
    if (kind == "crusaderMantle") return cell == from ? true : fail("Esta magia não precisa de alvo.");
    if (kind == "crusaderOath") return fail("Passiva: funciona sozinha.");
    // The Arqueiro's skills
    if (archerShot(kind)) {
      if (!targetable(b, here)) return fail(here < 0 ? "Não há unidade na casa selecionada." : "Escolha um inimigo visível.");
      if (d < u.minRange) return fail("Alvo perto demais.");
      if (d > shotReach(u.maxRange, n.length)) {
        if (error) *error = std::format("Alvo fora de alcance (máximo {} hexes).", shotReach(u.maxRange, n.length));
        return false;
      }
      return clearShot(b, from, cell, true) ? true : fail("O tiro está bloqueado.");
    }
    if (archerVolley(kind)) {
      if (d > n.range) {
        if (error) *error = std::format("Alvo fora de alcance (máximo {} hexes).", n.range);
        return false;
      }
      return b.cell(cell.x, cell.y).terrain == "void" ? fail("Não há chão nessa casa.") : true;
    }
    if (kind == "leapingStrike") {
      if (!targetable(b, here)) return fail(here < 0 ? "Não há unidade na casa selecionada." : "Escolha um inimigo visível.");
      if (d > n.range + 1) {
        if (error) *error = std::format("Alvo fora de alcance (salto de até {} hexes).", n.range);
        return false;
      }
      return leapLanding(b, caster, static_cast<size_t>(here), n.range) ? true : fail("Não há hex livre ao lado do alvo ao alcance do salto.");
    }
    if (kind == "iceLance") return piercingRay(b, from, cell).empty() ? fail("Escolha uma reta válida.") : true;
    if (kind == "glacialGale" || kind == "tidalWave" || kind == "tsunami") return coneHexes(b, from, cell, n.length).empty() ? fail("Escolha uma direção a partir do personagem.") : true;
    // The Lanceiro's skills
    if (kind == "spearToss") {
      std::string why;
      return tossPlan(b, caster, cell, n, &why) ? true : fail(why.c_str());
    }
    if (kind == "hookPull") {
      std::string why;
      return hookPlan(b, caster, cell, n, &why) ? true : fail(why.c_str());
    }
    if (kind == "poleVault") {
      std::string why;
      return vaultLanding(b, caster, cell, &why) ? true : fail(why.c_str());
    }
    if (kind == "disarm") {
      if (!targetable(b, here)) return fail(here < 0 ? "Não há unidade na casa selecionada." : "Escolha um inimigo visível.");
      return canHitFrom(b, caster, from, static_cast<size_t>(here)) ? true : fail("Esse inimigo não está ao alcance da arma.");
    }
    if (kind == "swapPost") {
      std::string why;
      return swapAlly(b, caster, cell, n, &why) >= 0 ? true : fail(why.c_str());
    }
    if (kind == "impaleDrag") {
      std::string why;
      return dragPlan(b, caster, cell, n, &why) ? true : fail(why.c_str());
    }
    if (kind == "sentinelVigil") return cell == from ? true : fail("Esta habilidade não precisa de alvo.");
    // The Conjurador's
    if (kind == "placeSwap") {
      std::string why;
      return swapAlly(b, caster, cell, n, &why) >= 0 ? true : fail(why.c_str());
    }
    if (kind == "boneLance") return boneLine(b, from, cell, n.length).empty() ? fail("Escolha uma reta a partir do personagem.") : true;
    if (kind == "mirrorImage") {
      if (here < 0 || !b.units()[static_cast<size_t>(here)].alive || b.units()[static_cast<size_t>(here)].side != u.side) return fail("Escolha um aliado.");
      if (d > n.range) {
        if (error) *error = std::format("Aliado fora de alcance (máximo {} hexes).", n.range);
        return false;
      }
      return true;
    }
    if (kind == "detonateSummon") {
      if (ownSummonAt(b, caster, cell) < 0) return fail("Escolha uma invocação sua.");
      if (d > n.range) {
        if (error) *error = std::format("Invocação fora de alcance (máximo {} hexes).", n.range);
        return false;
      }
      return true;
    }
    if (kind == "sacrificeBond" || kind == "empowerSummons" || kind == "arcaneReflection" || kind == "cloudOfDaggers" || kind == "globeOfInvulnerability")
      return cell == from ? true : fail("Esta magia não precisa de alvo.");
    if (kind == "dispelMagic") {
      if (d > n.range) {
        if (error) *error = std::format("Fora de alcance (máximo {} hexes).", n.range);
        return false;
      }
      return true;
    }
    // The Curandeiro's
    if (kind == "resurrection") {
      if (d > 1) return fail("O aliado caído precisa estar ao lado.");
      if (fallenAllyAt(b, caster, cell) < 0) return fail("Não há aliado caído nessa casa.");
      return occAt(b, cell) < 0 ? true : fail("Alguém está sobre o aliado caído.");
    }
    if (kind == "circleOfHealing") {
      if (d > n.range) {
        if (error) *error = std::format("Alvo fora de alcance (máximo {} hexes).", n.range);
        return false;
      }
      if (b.cell(cell.x, cell.y).terrain == "void") return fail("Não há chão nessa casa.");
      for (const BattleUnit& t : b.units())
        if (t.alive && t.side == u.side && (b.debugFreeCast() || t.hp < t.maxHp) && inArea(areaTiles(b, cell, n.radius), {t.x, t.y})) return true;
      return fail("Não há aliado ferido nessa área.");
    }
    if (emberBoltSpell(kind)) {
      if (kind == "bloodEmber" && u.hp <= bloodPrice(u, n)) {
        if (error) *error = std::format("Vida insuficiente para o sacrifício ({} HP).", bloodPrice(u, n));
        return false;
      }
      if (!targetable(b, here)) return fail(here < 0 ? "Não há unidade na casa selecionada." : "Escolha um inimigo visível.");
      if (d > n.range) {
        if (error) *error = std::format("Alvo fora de alcance (máximo {} hexes).", n.range);
        return false;
      }
      return true;
    }
    if (emberAreaSpell(kind)) {
      if (d > n.range) {
        if (error) *error = std::format("Alvo fora de alcance (máximo {} hexes).", n.range);
        return false;
      }
      return b.cell(cell.x, cell.y).terrain == "void" ? fail("Não há chão nessa casa.") : true;
    }
  }
  return fail("Esta habilidade ainda não existe aqui.");
}

std::vector<BattleHex> spellArea(const Battle& b, size_t caster, const std::string& kind, BattleHex cell) {
  const BattleUnit& u = b.units()[caster];
  if (kind == "arcaneBeam") {
    const int power = effectiveLightPower("arcaneBeam", u.level);
    const LightSpellMetrics m = lightMetricsForPower(power);
    return coneHexes(b, {u.x, u.y}, cell, static_cast<int>(std::round(m.coneLengthHex)), m.coneAngleDegrees);
  }
  if (kind == "anchoredLight") {
    const int power = effectiveLightPower("anchoredLight", u.level);
    const LightSpellMetrics m = lightMetricsForPower(power);
    return hexesWithin(b, cell, static_cast<int>(std::round(m.conjurerRadiusHex)));
  }
  if (kind == "luminousHalo") {
    const int power = effectiveLightPower("luminousHalo", u.level);
    const LightSpellMetrics m = lightMetricsForPower(power);
    return hexesWithin(b, {u.x, u.y}, static_cast<int>(std::round(m.healerRadiusHex)));
  }
  if (kind == "frost") return frostTiles(b, {u.x, u.y}, cell, u.level);
  if (kind == "piercing") return piercingRay(b, {u.x, u.y}, cell);
  if (kind == "piercingThrust") return piercingThrustRay(b, u, cell);
  if (techniqueKind(kind)) return techniqueArea(b, caster, kind, cell);  // Kael's: the arc, the line, the hex between
  if (emberSpell(kind)) {
    const EmberNumbers n = emberNumbers(kind, u.level);
    if (kind == "iceLance") return piercingRay(b, {u.x, u.y}, cell);
    if (kind == "glacialGale" || kind == "tidalWave" || kind == "tsunami") return coneHexes(b, {u.x, u.y}, cell, n.length);
    if (kind == "eruption") return areaTiles(b, {u.x, u.y}, n.radius);
    if (emberAreaSpell(kind)) return areaTiles(b, cell, n.radius);
    if (kind == "steelWhirlwind") {
      std::vector<BattleHex> ring = hexesWithin(b, {u.x, u.y}, n.radius);
      std::erase_if(ring, [&](const BattleHex& h) { return h.x == u.x && h.y == u.y; });
      return ring;
    }
    if (kind == "warCry" || kind == "crusaderMantle") return hexesWithin(b, {u.x, u.y}, n.radius);
    if (archerVolley(kind)) return areaTiles(b, cell, n.radius);
    if (kind == "explosiveArrow") return hexesWithin(b, cell, 1);
    if (kind == "leapingStrike") {  // the foe's hex and where the caster lands
      std::vector<BattleHex> out{cell};
      if (const int foe = occAt(b, cell); foe >= 0)
        if (const std::optional<BattleHex> landing = leapLanding(b, caster, static_cast<size_t>(foe), n.range); landing && !(*landing == cell)) out.push_back(*landing);
      return out;
    }
    // The Lanceiro's: the foe and where it (or the caster) ends up
    if (kind == "spearToss") {
      const std::optional<TossPlan> p = tossPlan(b, caster, cell, n);
      return p ? p->tiles : std::vector<BattleHex>{cell};
    }
    if (kind == "hookPull") {
      const std::optional<HookPlan> p = hookPlan(b, caster, cell, n);
      return p ? p->line : std::vector<BattleHex>{cell};
    }
    if (kind == "poleVault") {
      const std::optional<BattleHex> landing = vaultLanding(b, caster, cell);
      return landing ? std::vector<BattleHex>{cell, *landing} : std::vector<BattleHex>{cell};
    }
    if (kind == "swapPost") return {cell, {u.x, u.y}};
    if (kind == "impaleDrag") {
      const std::optional<DragPlan> p = dragPlan(b, caster, cell, n);
      return p ? p->tiles : std::vector<BattleHex>{cell};
    }
    if (kind == "sentinelVigil") return hexesWithin(b, {u.x, u.y}, n.radius);
    // The Mago Negro's
    if (kind == "dispelMagic") return hexesWithin(b, cell, n.radius);
    if (kind == "globeOfInvulnerability") return hexesWithin(b, {u.x, u.y}, n.radius);
    // The Conjurador's
    if (kind == "boneLance") return boneLine(b, {u.x, u.y}, cell, n.length);
    if (kind == "placeSwap") return {cell, {u.x, u.y}};
    if (kind == "detonateSummon") {
      const int sm = ownSummonAt(b, caster, cell);
      return sm >= 0 ? areaTiles(b, {b.units()[static_cast<size_t>(sm)].x, b.units()[static_cast<size_t>(sm)].y}, n.radius) : std::vector<BattleHex>{cell};
    }
  }
  return areaE2(b, caster, kind, cell);
}

std::optional<std::vector<BattleStep>> castSpell(Battle& b, size_t caster, const std::string& kind, const std::vector<BattleHex>& cells, std::string* error,
                                                 bool checkUses, const std::string& selectedBuff) {
  BattleUnit& u = b.units()[caster];
  auto fail = [&](const std::string& why) -> std::optional<std::vector<BattleStep>> {
    if (error) *error = why;
    return std::nullopt;
  };
  if (!u.alive) return fail("Unidade indisponível.");
  if (spellPassive(kind)) return fail("Passiva: funciona sozinha.");
  if (cells.empty()) return fail("A magia precisa de um alvo.");
  if (u.cond.silenceTurns > 0) return fail("Silenciado: não pode conjurar.");
  if (static_cast<int>(cells.size()) != spellTargetCount(b, caster, kind)) return fail("Escolha todos os alvos.");
  if (checkUses && u.side == "player" && !contains(u.spellList, kind)) return fail("A classe ou o nível não permite esta magia.");
  if (checkUses && spellUsesLeft(b, caster, kind) <= 0) return fail("Sem usos restantes.");
  // Kael's techniques: a cooldown blocks the next turns of his after a use (docs/SKILLS_VANGUARD.md)
  if (checkUses && techniqueCooling(b, u, kind))
    return fail(std::format("Em recarga ({} turno{}).", std::max(1, techniqueCooldownLeft(b, u, kind)), techniqueCooldownLeft(b, u, kind) > 1 ? "s" : ""));
  // Action Points (world/ActionPoints.h): the cast must be payable before any use is spent; its AP leave at the action's commit
  if (checkUses && !apCanAfford(u, apCost(b, u, ApAction::cast(kind)))) return fail(std::format("Sem PA para esta habilidade ({} PA).", apCost(b, u, ApAction::cast(kind))));
  for (const BattleHex& c : cells)
    if (!spellAimValid(b, caster, kind, c, error)) return std::nullopt;
  if (summonSpec(kind)) return castE2(b, caster, kind, cells, error, checkUses);  // every summon, the Cervo (one of ours) too
  if (e2Kind(kind)) return castE2(b, caster, kind, cells, error, checkUses, selectedBuff);
  if (techniqueKind(kind)) return castTechnique(b, caster, kind, cells, error);  // Kael's (SpellsVanguard.inc)
  if (emberSpell(kind)) return castEmber(b, caster, kind, cells, error);
  const BattleHex cell = cells[0];
  std::vector<BattleStep> steps;
  BattleStep s;
  s.att = caster;
  s.kind = kind;
  if (kind == "longShot") {
    const int foe = occAt(b, cell);
    if (foe < 0) return fail("Não há unidade na casa selecionada.");
    spendTier(u, kind);
    const Dice p = longShotPower(u.level);
    s.tiles = {cell}, s.ids = {static_cast<size_t>(foe)};
    s.weaponBonusDice = p.dice, s.weaponBonusFaces = p.faces, s.weaponBonusBonus = spellGains(kind, u.level).n('b');
    steps.push_back(s);
  } else if (kind == "piercing" || kind == "piercingThrust") {
    const std::vector<BattleHex> line = kind == "piercing" ? piercingRay(b, {u.x, u.y}, cell) : piercingThrustRay(b, u, cell);
    if (line.empty()) return fail("Escolha uma reta válida.");
    s.ids = unitsOnLine(b, caster, line);
    spendTier(u, kind);
    s.tiles = line;
    if (kind == "piercing") s.dmgMul = piercingMul(u.level);
    else s.dmgMul = skillMul(kind, u.level);
    steps.push_back(s);
  } else if (kind == "lightning") {
    const int foe = occAt(b, cell);
    if (foe < 0) return fail("Spell was not cast.");
    spendTier(u, kind);
    s.tiles = {cell}, s.ids = {static_cast<size_t>(foe)};
    s.dice = lightningDice(u.level), s.faces = kLightningFaces, s.bonus = kLightningBonus, s.spellMul = lightningMul(u.level), s.echo = kLightningEcho;
    steps.push_back(s);
  } else if (kind == "magicMissile" || kind == "magicMissileV2") {
    // One step per missile, each with its own roll (castMagicMissile collects them, then spends one use).
    std::vector<std::pair<size_t, BattleHex>> shots;
    for (const BattleHex& c : cells) {
      const int foe = occAt(b, c);
      if (foe < 0) return fail("Não há inimigo visível nessa casa.");
      shots.emplace_back(static_cast<size_t>(foe), c);
    }
    spendTier(u, "magicMissile");
    for (const auto& [foe, c] : shots) {
      BattleStep m = s;
      m.kind = "magicMissileV2";
      m.tiles = {c}, m.ids = {foe};
      m.dice = kMissileDice, m.faces = kMissileFaces, m.bonus = kMissileBonus, m.spellMul = missileMul(u.level);
      steps.push_back(m);
    }
  } else if (kind == "doubleStrike") {
    const int foe = occAt(b, cell);
    if (foe < 0) return fail("Spell was not cast.");
    spendTier(u, kind);
    const Dice p = doubleStrikePower(u.level);
    s.type = BattleStep::Type::Combat;
    s.def = static_cast<size_t>(foe);
    if (p.dice > 0) s.bonusDice = p.faces, s.bonusDiceCount = p.dice, s.bonusFlat = 0;
    s.dmgMul = skillMul(kind, u.level);
    BattleStep first = s;
    first.noCounter = true;
    steps.push_back(first);
    if (hasTalent(kind, u.level)) {  // Terceiro Golpe: half a blow more, no counter, before the last one
      BattleStep third = first;
      third.dmgMul = s.dmgMul * 0.5;
      steps.push_back(third);
    }
    steps.push_back(s);
  } else if (kind == "frost") {
    if (tierRemaining(u, "frost") <= 0) return fail("Spell was not cast.");
    const std::vector<BattleHex> area = frostTiles(b, {u.x, u.y}, cell, u.level);
    if (area.empty()) return fail("Spell was not cast.");
    // queueFrost: everyone standing on the line but the caster, in the battle's own order.
    for (size_t i = 0; i < b.units().size(); ++i) {
      const BattleUnit& t = b.units()[i];
      if (!t.alive || i == caster) continue;
      if (std::any_of(area.begin(), area.end(), [&](const BattleHex& c) { return occupies(t, c.x, c.y); })) s.ids.push_back(i);
    }
    const FrostPower p = frostPower(u.level);
    spendTier(u, "frost");
    s.tiles = area;
    s.dice = p.dice, s.faces = p.faces, s.bonus = 0, s.spellMul = p.mul;
    steps.push_back(s);
  } else if (cureData(kind) || kind == "cureDisease") {
    // castHeal / castCureDisease
    const int target = occAt(b, cell);
    if (target < 0) return fail("Spell was not cast.");
    spendTier(u, kind);
    s.type = kind == "cureDisease" ? BattleStep::Type::CureDisease : BattleStep::Type::Heal;
    s.def = static_cast<size_t>(target);
    steps.push_back(s);
  } else if (kind == "createFoodAndWater") {
    // startCreateFoodAndWater: the caster and every ally within 2 hexes who is hungrier than the spell feeds.
    const FoodPower p = foodPower(u.level);
    for (size_t i = 0; i < b.units().size(); ++i) {
      const BattleUnit& t = b.units()[i];
      if (t.alive && t.side == u.side && hexDist({u.x, u.y}, {t.x, t.y}) <= kFoodRadius && fullnessOf(t) < p.fullness) s.ids.push_back(i);
    }
    if (s.ids.empty()) return fail("Já está bem alimentado.");
    spendTier(u, kind);
    s.type = BattleStep::Type::Food;
    s.tiles = {cell};
    s.dice = p.dice, s.faces = p.faces, s.bonus = p.bonus, s.fullness = p.fullness;
    steps.push_back(s);
  } else if (isLightingSpell(kind)) {
    spendTier(u, kind);
    s.type = BattleStep::Type::Effect;
    s.tiles = spellArea(b, caster, kind, cell);
    steps.push_back(s);
  } else {
    // Choque (no player tier), and everything not ported yet.
    return fail("Esta habilidade ainda não existe aqui.");
  }
  return steps;
}

// Every rule of a counter but Quebrar o Ritmo's (Kael's): whether the defender could strike back now.
static bool counterAllowed(const Battle& b, const BattleStep& step) {
  if (step.noCounter) return false;
  const BattleUnit &u = b.units()[step.att], &t = b.units()[step.def];
  if (!u.alive || !t.alive || t.stunned) return false;
  if (t.cond.disarmPct > 0 || t.cond.staggered) return false;  // Desarmado / Desequilibrado (the Lanceiro's): no counter
  // NO AP, NO COUNTER (world/ActionPoints.h): a Staff Counter needs its 6, a Spell Counter its 7, every other its weapon's cost
  if (!apCanCounter(b, t, u, {u.x, u.y})) return false;
  const Fighter a = fighterAt(b, step.att, u.x, u.y), d = fighterAt(b, step.def, t.x, t.y);
  return canCounter(b, a, {u.x, u.y}, d);
}
bool strikesBack(const Battle& b, const BattleStep& step) {
  // Quebrar o Ritmo (docs/SKILLS_VANGUARD.md): its next weapon counter does not come (spent on this exchange: -1)
  if (step.def < b.units().size() && b.units()[step.def].cond.martial.severTurns != 0) return false;
  return counterAllowed(b, step);
}

namespace {

// The combat log's lines for the effects a step just produced (Ember engine.ts pushLog): `actor` is who acted (-1 for
// what befalls a unit at the start of its turn, which carries its own verb in `cause`).
void logEffects(Battle& b, const std::vector<BattleEffect>& out, size_t from, int actor, const BattleStep* step) {
  const auto nameOf = [&](size_t i) { return b.units()[i].name; };
  const std::string who = actor >= 0 ? nameOf(static_cast<size_t>(actor)) : std::string();
  const bool en = gLogEnglish;
  // What was used (user, 2026-10-17: the log names the spell or skill): the spell / skill, the off-hand blow, or nothing for the
  // weapon's plain attack. A counter is always the defender's plain blow.
  const std::string used = !step                 ? std::string()
                           : !step->kind.empty() ? spellNameIn(step->kind, en)
                           : step->customDice    ? std::string(en ? "Off-hand" : "Mão Secundária")
                                                 : std::string();
  for (size_t k = from; k < out.size(); ++k) {
    const BattleEffect& e = out[k];
    if (e.moved && e.amount == 0 && !e.died && !e.miss && e.text.empty()) continue;  // a charge's / a leap's walk, a hop or a dash: nothing to say
    const std::string target = nameOf(e.unit);
    const std::string crit = e.crit ? (en ? " (critical)" : " (crítico)") : "";
    // "Salazar usou Mãos Flamejantes em Kael" / "Orc contra-atacou Kael" / "Kael atacou Orc"
    const std::string action = e.counter     ? (en ? std::format("{} countered {}", who, target) : std::format("{} contra-atacou {}", who, target))
                               : used.empty() ? (en ? std::format("{} attacked {}", who, target) : std::format("{} atacou {}", who, target))
                                              : (en ? std::format("{} used {} on {}", who, used, target) : std::format("{} usou {} em {}", who, used, target));
    if (!e.cause.empty()) {
      b.pushLog(en ? std::format("{} {}: {} damage", e.cause, target, e.amount) : std::format("{} {}: {} dano", e.cause, target, e.amount));
    } else if (e.miss && (e.text == "Interceptado" || e.text == "Intercepted")) {  // Nuvem de Adagas: the shot knocked down
      b.pushLog(en ? std::format("{}: intercepted by a dagger of the Cloud", action) : std::format("{}: interceptado por uma adaga da Nuvem", action));
    } else if (e.miss && (e.text == "Bloqueado" || e.text == "Blocked")) {  // Globo de Invulnerabilidade: the spell never entered
      b.pushLog(en ? std::format("{}: blocked by the Globe of Invulnerability", action) : std::format("{}: bloqueado pelo Globo de Invulnerabilidade", action));
    } else if (e.miss) {
      b.pushLog(en ? std::format("{}: missed", action) : std::format("{}: errou", action));
    } else if (e.heal) {
      if (step && step->type == BattleStep::Type::Potion)
        b.pushLog(e.text.empty() ? (en ? std::format("{} used {} on {} and recovered {} HP.", who, potionName(step->potion), target, e.amount)
                                       : std::format("{} usou {} em {} e recuperou {} HP.", who, potionName(step->potion), target, e.amount))
                                 : (en ? std::format("{} used {} on {}: {}", who, potionName(step->potion), target, e.text)
                                       : std::format("{} usou {} em {}: {}", who, potionName(step->potion), target, e.text)));
      else if (!e.text.empty())
        b.pushLog(used.empty() ? std::format("{}: {}", target, e.text) : std::format("{}: {} ({})", target, e.text, used));
      else if (used.empty())
        b.pushLog(en ? std::format("{} healed {}: +{} HP", who, target, e.amount) : std::format("{} curou {}: +{} HP", who, target, e.amount));
      else
        b.pushLog(en ? std::format("{} healed {} with {}: +{} HP", who, target, used, e.amount)
                     : std::format("{} curou {} com {}: +{} HP", who, target, used, e.amount));
    } else if (e.status) {
      std::string text = e.text;
      const bool isFem = (e.unit < b.units().size()) ? b.units()[e.unit].isFemale() : isFemaleName(target);
      if (!en && isFem) {
        if (text == "Envenenado") text = "Envenenada";
        else if (text == "Paralisado") text = "Paralisada";
        else if (text == "Desequilibrado") text = "Desequilibrada";
        else if (text == "Adormecido") text = "Adormecida";
        else if (text == "Congelado") text = "Congelada";
        else if (text == "Atordoado") text = "Atordoada";
        else if (text == "Imobilizado") text = "Imobilizada";
        else if (text == "Provocado") text = "Provocada";
        else if (text == "Dissipado") text = "Dissipada";
        else if (text == "Fortalecido") text = "Fortalecida";
        else if (text == "Ressuscitado") text = "Ressuscitada";
        else if (text == "Executado") text = "Executada";
        else if (text == "Marcado") text = "Marcada";
        else if (text == "Silenciado") text = "Silenciada";
        else if (text == "Corroído") text = "Corroída";
        else if (text == "Exposto") text = "Exposta";
        else if (text == "Aparado") text = "Aparada";
        else if (text == "Desarmado") text = "Desarmada";
        else if (text == "Aleijado") text = "Aleijada";
        else if (text == "Empalado") text = "Empalada";
        else if (text == "Abençoado") text = "Abençoada";
        else if (text.rfind("Imobilizado", 0) == 0) text.replace(0, 11, "Imobilizada");
        else if (text.rfind("Fortalecido", 0) == 0) text.replace(0, 11, "Fortalecida");
        else if (text.rfind("Marcado", 0) == 0) text.replace(0, 7, "Marcada");
        else if (text.rfind("Desarmado", 0) == 0) text.replace(0, 9, "Desarmada");
        else if (text.rfind("Exposto", 0) == 0) text.replace(0, 7, "Exposta");
        else if (text.rfind("Paralisado", 0) == 0) text.replace(0, 10, "Paralisada");
      }
      b.pushLog(used.empty() || actor < 0 ? std::format("{}: {}", target, text) : std::format("{}: {} ({})", target, text, used));
    } else {
      b.pushLog(en ? std::format("{}: {} damage{}", action, e.amount, crit) : std::format("{}: {} dano{}", action, e.amount, crit));
    }
    if (e.died) {
      const bool isFem = (e.unit < b.units().size()) ? b.units()[e.unit].isFemale() : isFemaleName(target);
      b.pushLog(en ? std::format("{} was defeated.", target) : std::format("{} foi {}.", target, isFem ? "derrotada" : "derrotado"));
    }
  }
}

void flushNotes(Battle& b) {
  for (std::string& n : gNotes) b.pushLog(std::move(n));
  gNotes.clear();
}

// adjustAffinity(a, b, delta): between two heroes of the party only (a summon is nobody's friend).
void affinityDelta(Battle& b, size_t a, size_t t, double delta) {
  const BattleUnit &x = b.units()[a], &y = b.units()[t];
  if (a == t || x.side != "player" || y.side != "player" || x.summoned || y.summoned) return;
  if (delta < 0) b.hurtAllies()[a].insert(t);  // hurt by this action: no side-by-side +0.1 for it when the action ends
  b.adjustAffinity(x.name, y.name, delta);
}
// gainSupportAffinity: +0.2 once per helped unit per action.
void supportAffinity(Battle& b, size_t actor, size_t target) {
  const BattleUnit &x = b.units()[actor], &y = b.units()[target];
  if (x.side != "player" || y.side != "player" || x.summoned || y.summoned) return;
  std::set<size_t>& seen = b.supportRecipients()[actor];
  if (!seen.insert(target).second) return;
  affinityDelta(b, actor, target, 0.2);
}

// applyTileHazard: flames and embers hurt whoever ends a step (or starts its turn) on them.
void tileHazard(Battle& b, size_t unit, Mulberry32& rng, std::vector<BattleEffect>& out) {
  BattleUnit& u = b.units()[unit];
  const BattleCell& c = b.cell(u.x, u.y);
  if (!u.alive || c.hazardDice <= 0 || b.shielded(u)) return;  // a Globo: the flames do nothing inside
  int dmg = 0;
  for (int i = 0; i < c.hazardDice; ++i) dmg += 1 + static_cast<int>(std::floor(rng() * c.hazardFaces));
  const std::string element = c.terrain == "flame" ? "fire" : c.terrain == "ember" ? "ember" : "";
  if (!element.empty()) dmg = static_cast<int>(std::floor(elementalDamage(dmg, u.combat.resistance(element), 0)));
  dmg = marked(u, dmg);
  u.hp = std::max(0, u.hp - dmg);
  if (!element.empty()) trainResistance(u, element, std::nullopt, rng);
  BattleEffect e{unit, dmg, false, false, false, false, false};
  e.cause = c.terrain == "flame" ? pick("Chamas feriram", "Flames burned") : pick("Brasas feriram", "Embers burned");
  if (u.hp <= 0) markDead(u, rng), e.died = true;
  out.push_back(e);
  if (!u.alive) afterDeath(b, unit, out);
}

// Tempestade de Gelo (ours since 2026-10-21; the user: "cause um dano inicial imediato em todos ao ser lançada, e depois começa a contar
// o dano por turno parado ali dentro, ou se passar no meio da tempestade"): every field the unit's body stands in strikes it, at most
// once a round per field (struckRound): as the storm lands, at the start of its turn inside, or as it walks into it.
// MAG/2 x the storm's weight + its dice, the caster's staff, ice resistance.
// `from`: only the fields from this one on (the one just cast).
void iceStormsStrike(Battle& b, size_t unit, Mulberry32& rng, std::vector<BattleEffect>& out, size_t from = 0) {
  for (size_t zi = from; zi < b.iceZones().size(); ++zi) {
    BattleUnit& u = b.units()[unit];
    if (!u.alive || b.shielded(u)) return;  // a Globo: zones do nothing inside
    Battle::IceZone& z = b.iceZones()[zi];
    const std::vector<BattleHex> body = Battle::footprint(u, u.x, u.y);
    if (std::none_of(z.cells.begin(), z.cells.end(), [&](const BattleHex& c) { return std::any_of(body.begin(), body.end(), [&](const BattleHex& p) { return p == c; }); })) continue;
    if (const auto it = z.struckRound.find(u.id); it != z.struckRound.end() && it->second == b.round()) continue;
    z.struckRound[u.id] = b.round();
    const Battle::IceZone zone = z;  // a copy: a death may change the list
    const double base = std::floor(std::floor(zone.casterMag / 2) * zone.damageMul) + rollDice(zone.damageDice, zone.damageFaces, 0, rng);
    int casterIdx = -1;
    for (size_t i = 0; i < b.units().size(); ++i)
      if (b.units()[i].id == zone.casterId) casterIdx = static_cast<int>(i);
    const double staffed = casterIdx >= 0 ? base * (1 + staffBonus(b.units()[static_cast<size_t>(casterIdx)].combat, "ice") / 100) : base;
    const int dmg = static_cast<int>(std::floor(elementalDamage(staffed, u.combat.resistance("ice"), zone.casterMag)));
    const int actual = std::min(u.hp, dmg);
    u.hp = std::max(0, u.hp - dmg);
    if (casterIdx >= 0 && b.units()[static_cast<size_t>(casterIdx)].side != u.side) staffDrain(b.units()[static_cast<size_t>(casterIdx)], actual);
    trainResistance(u, "ice", zone.casterLevel, rng);
    if (casterIdx >= 0 && b.units()[static_cast<size_t>(casterIdx)].side == "player") trainResistance(b.units()[static_cast<size_t>(casterIdx)], "ice", u.level, rng);
    BattleEffect e{unit, dmg, false, false, false, false, false};
    e.cause = pick("Tempestade de Gelo atinge", "Ice Storm strikes");
    if (u.hp <= 0) markDead(u, rng), e.died = true;
    out.push_back(e);
    if (!u.alive) {
      afterDeath(b, unit, out);
      return;
    }
  }
}

void acidCloudsStrike(Battle& b, size_t unit, Mulberry32& rng, std::vector<BattleEffect>& out, int onlyId = -1) {
  if (unit >= b.units().size()) return;
  BattleUnit& target = b.units()[unit];
  if (!target.alive || b.shielded(target)) return;
  const std::vector<BattleHex> body = Battle::footprint(target, target.x, target.y);
  for (Battle::Zone& z : b.zonesMutable()) {
    if (z.kind != "acidCloud" || (onlyId >= 0 && z.id != onlyId) ||
        std::none_of(body.begin(), body.end(), [&](const BattleHex& h) { return z.covers(h); })) continue;
    if (const auto it = z.struckRound.find(target.id); it != z.struckRound.end() && it->second == b.round()) continue;
    z.struckRound[target.id] = b.round();
    const Battle::Zone cloud = z;
    const double base = std::floor(std::floor(cloud.mag / 2) * cloud.mul) + rollDice(cloud.dice, cloud.faces, 0, rng);
    const int damage = static_cast<int>(std::floor(elementalDamage(base, target.combat.resistance("poison"), cloud.mag)));
    target.hp = std::max(0, target.hp - damage);
    trainResistance(target, "poison", std::nullopt, rng);
    BattleEffect hit{unit, damage, false, false, false, false, false};
    hit.cause = pick("Névoa Ácida atinge", "Acid Cloud strikes");
    if (target.hp <= 0) markDead(target, rng), hit.died = true;
    out.push_back(hit);
    if (target.alive && rng() * 100.0 < cloud.poisonChance) {
      applyPoison(target, "lesser", cloud.mag, 0, false);
      out.push_back(statusEffect(unit, "Envenenado"));
    }
    if (!target.alive) {
      afterDeath(b, unit, out);
      return;
    }
  }
}

// provoke(target, attacker): a neutral struck by the party turns, and its whole pack with it.
void provokeNeutral(Battle& b, size_t target, size_t attacker, std::vector<BattleEffect>& out) {
  const BattleUnit& t = b.units()[target];
  if (t.side != "neutral" || b.units()[attacker].side != "player") return;
  std::vector<size_t> pack;
  for (size_t i = 0; i < b.units().size(); ++i)
    if (b.units()[i].alive && b.units()[i].side == "neutral" && b.units()[i].classId == t.classId) pack.push_back(i);
  for (size_t i : pack) b.units()[i].side = "enemy";
  BattleEffect e = statusEffect(target, pack.size() > 1 ? pick("reage, e todo o bando vem junto", "strikes back, and its whole pack with it")
                                                         : pick("se volta contra vocês", "turns on you"));
  out.push_back(e);
}

// stepCombat's "hit" / "counterHit": one strike of an exchange, with every skill's extras.
void resolveStrikeImpl(Battle& b, const BattleStep& step, bool counter, Mulberry32& rng, std::vector<BattleEffect>& out) {
  const size_t ai = counter ? step.def : step.att, ti = counter ? step.att : step.def;
  BattleUnit& actor = b.units()[ai];
  BattleUnit& target = b.units()[ti];
  // Kael's techniques (docs/SKILLS_VANGUARD.md): the blow he parried this exchange turns his counter into the Riposta (one counter per
  // event; a counter never opens another)
  const bool riposte = counter && riposteReady(b, ai, ti);
  if (counter) actor.cond.martial.parriedBy = -1;
  // Action Points: the counter's commit. Its AP leave the defender's reserve here, once, as the strike back resolves (strikesBack
  // checked them before the exchange began); without them there is no counter at all.
  if (counter && !step.counterPaid) {
    if (!apTrySpend(actor, apCounterCost(b, actor, target, {target.x, target.y}))) return;
    const_cast<BattleStep&>(step).counterPaid = true;
  }
  if (riposte) spendTier(actor, "riposte");
  const bool hitStage = !counter;
  // a new exchange on the target: what it parried before is forgotten (Segunda Intenção's second cut reads its first), Quebrar o
  // Ritmo's spent mark too
  bool firstParried = false;
  if (hitStage) {
    firstParried = target.cond.martial.parriedBy == static_cast<int>(ai);
    target.cond.martial.parriedBy = -1;
    if (target.cond.martial.severTurns < 0) target.cond.martial.severTurns = 0;
  }
  const bool bash = hitStage && step.kind == "shieldBash";
  // Explicit dice: the attacker's own off-hand strike, or the defender's off-hand counter when the attacker stands within
  // its reach.
  CustomDice custom;
  bool useCustom = false;
  const bool isNeera = actor.name == "Neera" || actor.sprite == "neera";
  const int offMin = actor.combat.offHandWeapon ? actor.combat.offMinRange : 1;
  const int offMax = actor.combat.offHandWeapon ? actor.combat.offMaxRange : (isNeera ? 1 : 0);
  if (hitStage) {
    if (step.customDice) custom = {step.customDiceCount, step.customFaces, step.customBonus}, useCustom = true;
  } else if ((actor.combat.offHandWeapon || isNeera) &&
             hitFrom(b, actor, offMin, offMax, actor.atkBlows ? 0 : actor.mag, {actor.x, actor.y}, target, {target.x, target.y}, false, true)) {
    if (actor.combat.offHandWeapon) custom = {actor.combat.offDice, actor.combat.offFaces, actor.combat.offBonus};
    else custom = {1, 4, 0};
    useCustom = true;
  }
  const bool arrowShot = actor.combat.arrow && !useCustom;
  const bool arcaneBolt = !arrowShot && actor.combat.arcane;
  if (hitStage && step.rearSure) {  // Salto de Vara (the Lanceiro's): the blow comes from behind, whichever way the foe faced
    const auto [dx, dy] = heading({target.x, target.y}, {actor.x, actor.y});
    if (dx != 0 || dy != 0) {
      target.faceDx = -dx, target.faceDy = -dy;
      if (-dx > 1e-6) target.facing = 1;
      else if (-dx < -1e-6) target.facing = -1;
    }
  }
  if (target.side != actor.side && mirrorAbsorbs(target, rng, ti, out)) return;  // Imagem Espelhada: the blow found a copy
  if (target.side != actor.side && arrowShot && daggerIntercepts(target, ti, out)) return;  // Nuvem de Adagas: the arrow was knocked down
  const Fighter A = fighterAt(b, ai, actor.x, actor.y), T = fighterAt(b, ti, target.x, target.y);
  const bool usesArcane = arcaneBolt && !useCustom && (counter || step.kind.empty());
  const bool usesStaff = actor.combat.staff && !useCustom && (counter || step.kind.empty());
  // Kael's techniques: the blow's points to hit and the armor it ignores (its own, Exposto, an open guard: the strongest)
  StrikeMods mods;
  const TechniqueStrike martial = techniqueBeforeRoll(b, step, counter, riposte, firstParried, ai, ti, usesArcane || usesStaff, mods);
  wardAccuracy(b, counter, ai, mods);  // Garam's Puxar para Longe: the ally's next weapon attack, its points to hit
  Hit hit = rollDamage(b, A, T, rng, !bash, useCustom ? &custom : nullptr, &mods);
  if (!bash) techniqueSpendAccuracy(b, ai, ti);  // Golpe de Pomo's / Desafio's points off: this weapon roll spent them
  if (target.side == "enemy" && !bash) trainWeapon(actor, target.level, rng, useCustom);  // the off-hand weapon on an off-hand strike
  if (actor.side == "enemy") trainDodge(target, actor.level, rng);
  if (!hit.landed) {
    BattleEffect m{ti, 0, false, true, false, false, counter};
    if (hitStage && step.kind == "bullRush") m.abortRush = true;  // a missed charge shoves nobody aside: the rest of it is dropped
    if (hitStage && (step.abortOnMiss || step.abortOnNoPush)) m.abortRush = true;  // Kael's: a missed blow ends the chain (no push, no follow)
    out.push_back(m);
    return;
  }
  const int ordinary = hit.dmg;  // the ordinary blow (Esmagar na Pedra's impact is a share of it, no second roll)
  int dmg = hit.dmg;
  int bonusRoll = 0;
  if (hitStage && step.bonusDice > 0) {
    bonusRoll = rollDice(step.bonusDiceCount, step.bonusDice, step.bonusFlat, rng);
    dmg += bonusRoll;
  }
  // Bull Rush's wall-impact dice: folded into this same hit (never a second hit, never a second counter).
  if (hitStage && step.wallDice > 0) dmg += rollDice(step.wallDice, step.wallFaces, 0, rng);
  // Executioner's Strike replaces, rather than stacks with, a normal crit.
  if (hitStage && step.kind == "executionerStrike") {
    const ExecP p = executionerStrikePower(actor.level);
    if (target.maxHp > 0 && static_cast<double>(target.hp) / target.maxHp <= p.threshold)
      dmg = std::max(1, static_cast<int>(std::floor((hit.preCritDmg + bonusRoll) * p.mult)));
  }
  // the skill's share of the blow (Corte Perfeito: more against Exposto; the Riposta: its own share)
  if (const double mul = hitStage ? step.dmgMul + martial.exposedDamagePct / 100.0 : riposte ? techniqueNumbers("riposte", actor).dmg / 100.0 : 1.0; mul != 1)
    dmg = std::max(1, static_cast<int>(std::floor(dmg * mul)));
  if (hitStage && step.stunChance > 0 && rng() < step.stunChance) target.stunned = true, target.stunTurns = 1;
  if (target.asleep) {  // a hit on a sleeper hurts 25% more and wakes it
    dmg = std::max(1, static_cast<int>(std::floor(dmg * (1 + kWebSleepBonusDamage))));
    target.asleep = false, target.sleepTurns = 0;
  }
  dmg = std::max(1, static_cast<int>(std::floor(dmg * b.zoneDamageMul(target))));
  // Kael's guards on a physical blow at him: the parry (Guarda Cruzada / Ler a Lâmina) and Pé Firme take their share off
  bool parried = false;
  int parryExpose = 0;
  if (!(usesArcane || usesStaff)) dmg = techniqueGuard(b, ai, ti, arrowShot, dmg, parried, parryExpose);
  // Garam's on a physical weapon hit (docs/SKILLS_MOONWARDEN.md): the strongest of his reductions, its charge alone spent
  std::vector<BattleEffect> wardAfter;
  if (!(usesArcane || usesStaff)) dmg = wardReduce(b, step, counter, ai, ti, arrowShot, dmg, wardAfter);
  if (usesArcane || usesStaff) {
    const std::string element = usesStaff ? actor.combat.staffElement : "arcane";
    const double staffed = dmg * (1 + (usesStaff ? staffBonus(actor.combat, element) : 0) / 100);
    dmg = static_cast<int>(std::floor(elementalDamage(staffed, target.combat.resistance(element), A.mag)));
    trainResistance(target, element, actor.level, rng);
  }
  // The Cruzado's holy on a landed blow: Golpe Consagrado's dice (x its weight on an undead) and the Manto do Cruzado's on every blow,
  // each against the holy resistance with the striker's MAG of penetration.
  {
    double holy = 0;
    if (hitStage && step.holyDice > 0) holy += rollDice(step.holyDice, step.holyFaces, 0, rng) * (target.undead ? step.holyUndeadMul : 1.0);
    if (actor.cond.mantleDice > 0) holy += rollDice(actor.cond.mantleDice, actor.cond.mantleFaces, 0, rng);
    if (holy > 0) dmg += static_cast<int>(std::floor(elementalDamage(holy, target.combat.resistance("holy"), A.mag)));
  }
  dmg = marked(target, dmg);  // Marca da Ruína
  dmg = wardWeight(b, step, counter, ai, ti, dmg, wardAfter, rng);  // Garam's Assumir o Peso: his share of the covered ally's hit
  if (hitStage && !step.kind.empty() && dmg > 0) affinityDelta(b, ai, ti, -1);  // a skill that hurts a friend costs affinity
  const bool bonded = target.side != actor.side && bondRedirects(b, ti, dmg, rng, out);  // Elo de Sacrifício: its summon takes it
  if (bonded) dmg = 0;
  const int actual = std::min(target.hp, dmg);
  target.hp = std::max(0, target.hp - dmg);
  if (target.side != actor.side && !useCustom) staffDrain(actor, actual);
  b.noteDamage(ai, ti, dmg, false);
  provokeNeutral(b, ti, ai, out);
  if (target.side != actor.side) {
    if (hitStage) gainExp(actor, target.level, dmg, 1, target.hp <= 0);
    else gainCounterExp(actor);
  }
  BattleEffect e{ti, dmg, hit.crit, false, false, false, counter};
  std::vector<BattleEffect> martialAfter = std::move(wardAfter);  // Kael's and Garam's words and impacts, shown after the blow's number
  if (parried) {
    martialAfter.push_back(statusEffect(ti, pick("Aparado", "Parried")));
    if (parryExpose > 0 && actor.alive) {  // Ler a Lâmina: the attacker left Exposto to him
      BattleUnit::Conditions::Martial& am = actor.cond.martial;
      am.exposedPct = std::max(am.exposedBy == static_cast<int>(ti) ? am.exposedPct : 0, parryExpose), am.exposedBy = static_cast<int>(ti), am.exposedTurns = 2;
      martialAfter.push_back(statusEffect(ai, std::format("{} {}%", pick("Exposto", "Exposed"), am.exposedPct)));
    }
  }
  if (target.hp <= 0) {
    markDead(target, rng);
    e.died = true;
    if (hitStage && step.abortOnNoPush) e.abortRush = true;  // nobody pushed out of the hex: no follow
  } else {
    techniqueOnHit(b, step, counter, riposte, martial, ai, ti, ordinary, e, martialAfter, rng);
    if (hitStage) maybeInflictDisease(actor, target, rng);
    if (hitStage && step.kind == "trip") {
      // Rasteira causes Bleeding (1D8 each action) and takes 10% off every stat for the rest of the fight.
      target.bleeding = true;
      target.bleedRoundsLeft.reset(), target.bleedRoundMarker.reset();
      if (!target.crippled) {
        target.crippled = true;
        const double keep = 1 - (hasTalent("trip", actor.level) ? 0.2 : kTripStatPenalty);  // Tendão Cortado
        target.atk = static_cast<int>(jsRound(target.atk * keep)), target.mag = static_cast<int>(jsRound(target.mag * keep));
        target.def = static_cast<int>(jsRound(target.def * keep)), target.dex = static_cast<int>(jsRound(target.dex * keep));
        target.mov = std::max(1, static_cast<int>(jsRound(target.mov * keep)));
      }
    }
    if (hitStage && step.kind == "shieldBash") target.stunned = true, target.stunTurns = shieldBashPower(actor.level).stunTurns;
    if (hitStage && step.sunderPct > 0) {  // Quebra-Guarda: the guard broken, DEF down for some of its turns
      target.cond.sunderPct = std::max(target.cond.sunderPct, step.sunderPct);
      target.cond.sunderTurns = std::max(target.cond.sunderTurns, step.sunderTurns);
    }
    if (hitStage && step.arcaneMarkDice > 0) {  // Lâmina Arcana: the arcane mark, until the foe walks or its turns run out
      target.cond.arcaneMarkDice = step.arcaneMarkDice, target.cond.arcaneMarkFaces = step.arcaneMarkFaces;
      target.cond.arcaneMarkTurns = step.arcaneMarkTurns, target.cond.arcaneMarkBy = static_cast<int>(ai);
    }
    if (hitStage && step.disarmPct > 0) {  // Desarmar: the weapon knocked away, ATK down and no counter for some of its turns
      target.cond.disarmPct = std::max(target.cond.disarmPct, step.disarmPct);
      target.cond.disarmTurns = std::max(target.cond.disarmTurns, step.disarmTurns);
      applyDisarm(target);
    }
    if (hitStage && step.kind == "bullRush" && step.knockTo) {
      if (target.cond.martial.footingPct > 0) target.cond.martial.footingPct = 0;  // Pé Firme: the one-hex shove comes to nothing
      else if (target.cond.martial.bracePush) target.cond.martial.bracePush = false;  // Erguer o Escudo (waning moon): the same
      else {
        target.x = step.knockTo->x, target.y = step.knockTo->y;
        e.pushed = true;
      }
    }
    // Empurrão de Escudo (the Golpe de Escudo's talent): the struck shoved away from the attacker
    if (hitStage && step.push > 0 && step.kind != "bullRush") {
      int hexes = step.push;
      if (target.cond.martial.bracePush) --hexes, target.cond.martial.bracePush = false;  // Erguer o Escudo (waning moon): one hex shorter
      if (hexes > 0 && pushAway(b, ti, {actor.x, actor.y}, hexes)) e.pushed = true;
    }
    if (hitStage && step.drainUses > 0)  // Mão Ferida (the Desarmar's talent): a use of its strongest skill lost
      for (int t = 9, left = step.drainUses; t >= 0 && left > 0; --t)
        if (target.spells[t] > 0) target.spells[t] -= 1, --left;
  }
  if (!bonded) out.push_back(e);
  out.insert(out.end(), martialAfter.begin(), martialAfter.end());
  // Quebrar o Ritmo: the foe that could strike back at this blow does not; the mark is spent on this exchange
  if (hitStage && target.alive && target.cond.martial.severTurns > 0 && counterAllowed(b, step)) target.cond.martial.severTurns = -1;
  if (!target.alive) {
    // Sentença (the Golpe do Carrasco's talent): a killing blow gives the skill's use back
    if (hitStage && step.kind == "executionerStrike" && hasTalent(step.kind, actor.level))
      if (const int tier = unitTierOf(actor, step.kind); tier >= 1 && tier <= 10) {
        actor.spells[tier - 1] += 1;
        out.push_back(statusEffect(ai, pick("Sentença: uso devolvido", "Sentence: use given back")));
      }
    afterDeath(b, ti, out);
  } else {
    if (hitStage && step.sunderPct > 0) out.push_back(statusEffect(ti, std::format("{} -{}%", pick("Guarda quebrada", "Guard broken"), step.sunderPct)));
    if (hitStage && step.arcaneMarkDice > 0) out.push_back(statusEffect(ti, pick("Marca Arcana", "Arcane Mark")));
    if (hitStage && step.disarmPct > 0) out.push_back(statusEffect(ti, std::format("{} -{}% ATK", pick("Desarmado", "Disarmed"), step.disarmPct)));
  }
}

void resolveStepImpl(Battle& b, const BattleStep& step, Mulberry32& rng, std::vector<BattleEffect>& out);

// Globo de Invulnerabilidade (the Mago Negro's, docs/SKILLS_MAGE.md): a spell of the globe's tier or under (a tier-less innate spell counts
// as tier 1), cast from outside it, fails on whoever stands inside; blows, arrows and weapon skills pass.
bool globeBlocksHit(const Battle& b, const BattleUnit& caster, const std::string& kind, const BattleUnit& target) {
  if (kind.empty() || weaponAbility(kind) || arrowKind(kind) || b.globes().empty()) return false;
  const Battle::Globe* g = b.globeAt({target.x, target.y});
  if (!g || g->covers({caster.x, caster.y})) return false;
  return std::max(1, unitTierOf(caster, kind)) <= g->maxTier;
}
// The step with the shielded targets dropped (each one "Bloqueado"); nothing when its one target was.
std::optional<BattleStep> globeFilter(const Battle& b, const BattleStep& step, std::vector<BattleEffect>& out) {
  using T = BattleStep::Type;
  if (step.type == T::Combat || step.type == T::Move || step.type == T::Potion || step.type == T::Food || b.globes().empty() || step.att >= b.units().size())
    return step;
  const BattleUnit& att = b.units()[step.att];
  auto blocked = [&](size_t id) { return id < b.units().size() && globeBlocksHit(b, att, step.kind, b.units()[id]); };
  auto note = [&](size_t id) {
    BattleEffect m{id, 0, false, true, false, false, false};
    m.text = pick("Bloqueado", "Blocked");
    out.push_back(m);
  };
  if ((step.type == T::Heal || step.type == T::CureDisease) && step.ids.empty()) {
    if (!blocked(step.def)) return step;
    note(step.def);
    return std::nullopt;
  }
  BattleStep s = step;
  s.ids.clear(), s.perTargetMul.clear();
  for (size_t k = 0; k < step.ids.size(); ++k) {
    if (blocked(step.ids[k])) {
      note(step.ids[k]);
      continue;
    }
    s.ids.push_back(step.ids[k]);
    if (k < step.perTargetMul.size()) s.perTargetMul.push_back(step.perTargetMul[k]);
  }
  std::erase_if(s.echoIds, blocked);
  std::erase_if(s.fearIds, blocked);
  return s;
}

}  // namespace

void setCombatLogEnglish(bool english) { gLogEnglish = english; }
bool combatLogEnglish() { return gLogEnglish; }

std::vector<BattleStep> vigilInterrupts(const Battle& b, size_t attacker, const std::vector<size_t>& targets) {
  std::vector<BattleStep> steps;
  if (attacker >= b.units().size()) return steps;
  const BattleUnit& a = b.units()[attacker];
  if (!a.alive) return steps;
  for (size_t i = 0; i < b.units().size(); ++i) {
    const BattleUnit& s = b.units()[i];
    if (i == attacker || !s.alive || s.cond.vigilPct <= 0 || s.side == a.side || s.side == "neutral") continue;
    bool covered = false;
    for (const size_t t : targets) {
      if (t >= b.units().size()) continue;
      const BattleUnit& v = b.units()[t];
      if (t == i || (v.alive && v.side == s.side && hexDist({s.x, s.y}, {v.x, v.y}) <= s.cond.vigilRadius)) {
        covered = true;
        break;
      }
    }
    if (!covered || !canHitFrom(b, i, {s.x, s.y}, attacker)) continue;
    BattleStep st;
    st.type = BattleStep::Type::Spell, st.att = i, st.kind = "sentinelStrike";
    st.ids = {attacker}, st.tiles = {{a.x, a.y}};
    st.dice = 0, st.spellMul = 1, st.dmgMul = s.cond.vigilPct / 100.0;
    const EmberNumbers n = emberNumbers("sentinelVigil", s.level);
    st.weaponBonusDice = n.dice, st.weaponBonusFaces = n.faces, st.weaponBonusBonus = n.bonus;
    st.stagger = hasTalent("sentinelVigil", s.level);  // Contra-Golpe Firme
    steps.push_back(st);
  }
  return steps;
}

bool daggerStrikeKind(const std::string& kind) { return kind == "daggerStrike"; }

bool spellCoolingDown(const Battle& b, size_t unit, const std::string& kind) {
  return unit < b.units().size() && techniqueCooling(b, b.units()[unit], kind);
}
int spellCooldownLeft(const Battle& b, size_t unit, const std::string& kind) {
  return unit < b.units().size() ? techniqueCooldownLeft(b, b.units()[unit], kind) : 0;
}
bool reactBeforeStep(Battle& b, size_t walker, BattleHex from, BattleHex to, Mulberry32& rng, std::vector<BattleEffect>& out) {
  return walker < b.units().size() && techniqueBeforeStep(b, walker, from, to, rng, out);
}
bool reactAfterStep(Battle& b, size_t walker, BattleHex from, BattleHex to, Mulberry32& rng, std::vector<BattleEffect>& out) {
  return walker < b.units().size() && techniqueAfterStep(b, walker, from, to, rng, out);
}
int moonForm(const Battle& b) { return moonFormOf(b.moonPhase()); }

bool globeBlocks(const Battle& b, size_t caster, const std::string& kind, size_t target) {
  if (caster >= b.units().size() || target >= b.units().size()) return false;
  return globeBlocksHit(b, b.units()[caster], kind, b.units()[target]);
}

std::vector<BattleStep> daggerInterrupts(const Battle& b, size_t attacker, const std::vector<size_t>& meleeTargets, bool arrived) {
  std::vector<BattleStep> steps;
  if (attacker >= b.units().size()) return steps;
  const BattleUnit& a = b.units()[attacker];
  if (!a.alive || a.side == "neutral") return steps;
  const bool aimsMelee = !a.combat.arrow;  // an archer's shot is met by the interception, not by a thrown dagger
  for (size_t i = 0; i < b.units().size(); ++i) {
    const BattleUnit& h = b.units()[i];
    if (i == attacker || !h.alive || h.cond.daggers <= 0 || h.side == a.side || h.side == "neutral") continue;
    if (hexDist({h.x, h.y}, {a.x, a.y}) > 1) continue;  // the daggers reach whoever stands against their caster
    int throws = arrived ? 1 : 0;
    if (aimsMelee && std::find(meleeTargets.begin(), meleeTargets.end(), i) != meleeTargets.end()) ++throws;
    throws = std::min(throws, h.cond.daggers);
    const EmberNumbers n = emberNumbers("daggerStrike", h.level);
    for (int k = 0; k < throws; ++k) {
      BattleStep st;
      st.type = BattleStep::Type::Spell, st.att = i, st.kind = "daggerStrike";
      st.ids = {attacker}, st.tiles = {{a.x, a.y}};
      st.dice = n.dice, st.faces = n.faces, st.bonus = 0, st.spellMul = n.mul;
      steps.push_back(st);
    }
  }
  return steps;
}

bool arcaneMarkBurstKind(const std::string& kind) { return kind == "arcaneMarkBurst"; }

std::vector<BattleStep> arcaneMarkInterrupts(const Battle& b, size_t walker, bool walked) {
  std::vector<BattleStep> steps;
  if (!walked || walker >= b.units().size()) return steps;
  const BattleUnit& w = b.units()[walker];
  const int by = w.cond.arcaneMarkBy;
  if (!w.alive || w.cond.arcaneMarkDice <= 0 || by < 0 || static_cast<size_t>(by) >= b.units().size() || !b.units()[static_cast<size_t>(by)].alive) return steps;
  BattleStep st;
  st.type = BattleStep::Type::Spell, st.att = static_cast<size_t>(by), st.kind = "arcaneMarkBurst";
  st.ids = {walker}, st.tiles = {{w.x, w.y}};
  st.dice = w.cond.arcaneMarkDice, st.faces = w.cond.arcaneMarkFaces, st.bonus = 0, st.spellMul = 0;
  steps.push_back(st);
  return steps;
}

std::optional<BattleStep> witchStitchInterrupt(const Battle& b, size_t walker) {
  if (walker >= b.units().size()) return std::nullopt;
  const BattleUnit& target = b.units()[walker];
  if (!target.alive || target.cond.witchStitchDice <= 0 || target.cond.witchStitchSource.empty()) return std::nullopt;
  for (size_t i = 0; i < b.units().size(); ++i) {
    const BattleUnit& source = b.units()[i];
    if (!source.alive || source.id != target.cond.witchStitchSource) continue;
    BattleStep step;
    step.type = BattleStep::Type::Spell, step.att = i, step.kind = "witchStitchRupture";
    step.ids = {walker}, step.tiles = {{target.x, target.y}};
    step.dice = target.cond.witchStitchDice, step.faces = target.cond.witchStitchFaces;
    step.spellPenetration = target.cond.witchStitchMag;
    step.stitchMul = target.cond.witchStitchMul;
    return step;
  }
  return std::nullopt;
}

void releaseFamiliarSpellEffects(Battle& b, const std::string& sourceId) {
  for (BattleUnit& u : b.units()) {
    if (u.id == sourceId) u.burialWeightActive = false;
    if (u.cond.witchStitchSource == sourceId) {
      u.cond.witchStitchDice = u.cond.witchStitchFaces = 0;
      u.cond.witchStitchMag = 0.0, u.cond.witchStitchMul = 1.0, u.cond.witchStitchSource.clear();
      u.cond.witchStitchAnchorX = u.cond.witchStitchAnchorY = 0;
    }
    std::erase(u.cond.burialRootSources, sourceId);
  }
}

void pruneFamiliarSpellEffects(Battle& b) {
  for (BattleUnit& u : b.units()) {
    if (u.cond.witchStitchDice > 0) {
      const auto source = std::find_if(b.units().begin(), b.units().end(), [&](const BattleUnit& owner) {
        return owner.id == u.cond.witchStitchSource && owner.alive;
      });
      if (source == b.units().end() || !u.alive) {
        u.cond.witchStitchDice = u.cond.witchStitchFaces = 0;
        u.cond.witchStitchMag = 0.0, u.cond.witchStitchMul = 1.0, u.cond.witchStitchSource.clear();
        u.cond.witchStitchAnchorX = u.cond.witchStitchAnchorY = 0;
      }
    }
    std::erase_if(u.cond.burialRootSources, [&](const std::string& sourceId) {
      return std::none_of(b.units().begin(), b.units().end(), [&](const BattleUnit& owner) { return owner.alive && owner.id == sourceId && owner.burialWeightActive; });
    });
  }
  for (BattleUnit& owner : b.units())
    if (!owner.alive && owner.burialWeightActive) releaseFamiliarSpellEffects(b, owner.id);
}

static void echoTwinResonance(Battle& b, size_t source, size_t struck, int hpLost, const std::string& element, Mulberry32& rng,
                              std::vector<BattleEffect>& out);
static void echoTwinResonanceEvents(Battle& b, size_t source, size_t from, const std::vector<int>& hpBefore, const std::string& element,
                                    Mulberry32& rng, std::vector<BattleEffect>& out);
void resolveStrike(Battle& b, const BattleStep& step, bool counter, Mulberry32& rng, std::vector<BattleEffect>& out) {
  gNotes.clear();
  const size_t from = out.size();
  std::vector<int> hpBefore;
  hpBefore.reserve(b.units().size());
  for (const BattleUnit& unit : b.units()) hpBefore.push_back(unit.hp);
  resolveStrikeImpl(b, step, counter, rng, out);
  const size_t source = counter ? step.def : step.att;
  const std::string element = source < b.units().size() && b.units()[source].combat.staff ? b.units()[source].combat.staffElement : "physical";
  echoTwinResonanceEvents(b, source, from, hpBefore, element, rng, out);
  noteOaths(b, out);
  logEffects(b, out, from, static_cast<int>(counter ? step.def : step.att), &step);
  flushNotes(b);
}

void playSteps(Battle& b, const std::vector<BattleStep>& steps, Mulberry32& rng, std::vector<BattleEffect>& out) {
  std::vector<BattleStep> queue = steps;
  bool finished = false;  // Ember's first finishCombat -> finishAction: the action is done (acted) and builds +0.1 with its neighbours
  for (size_t i = 0; i < queue.size(); ++i) {
    const size_t before = out.size();
    resolveStep(b, queue[i], rng, out);
    if (!finished && queue[i].type != BattleStep::Type::Move) {
      finished = true;
      // Ember's auras are a banner, not a finishCombat: they build no affinity with the neighbours.
      if (queue[i].kind != "auraOfProtection" && queue[i].kind != "intimidatingPresence") gainAdjacentAffinity(b, queue[i].att);
    }
    bool abort = false;
    for (size_t k = before; k < out.size(); ++k) abort = abort || out[k].abortRush;
    if (!abort) continue;
    const size_t actor = queue[i].att;
    std::vector<BattleStep> kept(queue.begin(), queue.begin() + static_cast<long>(i) + 1);
    for (size_t k = i + 1; k < queue.size(); ++k)
      if (!(queue[k].att == actor && (queue[k].type == BattleStep::Type::Move || (queue[k].type == BattleStep::Type::Combat && queue[k].kind == "bullRush") ||
                                      queue[k].chained)))  // Kael's: what needs the step before it
        kept.push_back(queue[k]);
    queue = std::move(kept);
  }
}

std::vector<double> unitStateNumbers(const BattleUnit& u) {
  int tier = 0;
  if (u.poisoned)
    if (const PoisonTier* t = poisonTier(u.poisonTier.empty() ? "lesser" : u.poisonTier)) tier = t->rank;
  std::vector<double> v = {static_cast<double>(u.hp), u.alive ? 1.0 : 0.0, static_cast<double>(u.x), static_cast<double>(u.y), u.stunned ? 1.0 : 0.0,
                           static_cast<double>(u.stunTurns), u.asleep ? 1.0 : 0.0, static_cast<double>(u.sleepTurns), u.bleeding ? 1.0 : 0.0,
                           static_cast<double>(u.bleedRoundsLeft.value_or(-1)), u.crippled ? 1.0 : 0.0, static_cast<double>(u.fearTurns), static_cast<double>(u.atk),
                           static_cast<double>(u.mag), static_cast<double>(u.def), static_cast<double>(u.dex), static_cast<double>(u.mov), u.poisoned ? 1.0 : 0.0,
                           static_cast<double>(tier), u.cond.poisonMag, u.side == "player" ? 0.0 : u.side == "enemy" ? 1.0 : 2.0, static_cast<double>(u.xp),
                           static_cast<double>(u.level), static_cast<double>(u.maxHp), u.shock ? 1.0 : 0.0, static_cast<double>(u.blessedRoundsLeft), u.blessedHitBonusPct,
                           static_cast<double>(u.spellCharges), static_cast<double>(u.lifeDrainCharges.value_or(-1))};
  for (int t = 0; t < 10; ++t) v.push_back(static_cast<double>(u.spells[t]));
  return v;
}

namespace {
std::pair<double, double> cellHash(const std::vector<BattleHex>& cells) {
  double h = 0;
  for (const BattleHex& c : cells) h += (c.x * 1009 + c.y * 7919) % 1000003;
  return {static_cast<double>(cells.size()), h};
}
double sideNumber(const std::string& s) { return s == "player" ? 0.0 : s == "enemy" ? 1.0 : 2.0; }
}  // namespace

nlohmann::json zoneStateNumbers(const Battle& b) {
  nlohmann::json ice = nlohmann::json::array(), web = nlohmann::json::array(), aura = nlohmann::json::array();
  for (const Battle::IceZone& z : b.iceZones()) {
    const auto [n, h] = cellHash(z.cells);
    ice.push_back({z.roundsLeft, n, h, z.damageDice, z.damageFaces, z.damageMul, z.casterMag, z.casterLevel, sideNumber(z.side)});
  }
  for (const Battle::WebZone& z : b.webZones()) {
    const auto [n, h] = cellHash(z.cells);
    web.push_back({z.roundsLeft, n, h, z.sleepChance});
  }
  for (const Battle::AuraZone& z : b.auraZones()) {
    const auto [n, h] = cellHash(z.cells);
    aura.push_back({z.roundsLeft, n, h, z.kind == "protection" ? 0 : 1, sideNumber(z.side), z.pct});
  }
  nlohmann::json warp = nlohmann::json::array();
  for (const Battle::WarpGate& g : b.warpGates()) warp.push_back({g.roundsLeft, g.a.x, g.a.y, g.b.x, g.b.y, g.level});
  return {{"ice", ice}, {"web", web}, {"aura", aura}, {"warp", warp}};
}

nlohmann::json enmityNumbers(const Battle& b) {
  nlohmann::json out = nlohmann::json::array();
  for (const auto& e : b.enmityDump()) out.push_back({e[0], e[1], e[2], e[3]});
  return out;
}

static void echoTwinResonance(Battle& b, size_t source, size_t struck, int hpLost, const std::string& element, Mulberry32& rng,
                              std::vector<BattleEffect>& out) {
  if (struck >= b.units().size()) return;
  const BattleUnit& victim = b.units()[struck];
  for (size_t caster = 0; caster < b.units().size(); ++caster) {
    BattleUnit& link = b.units()[caster];
    if (!link.alive || link.classId != "hypostasis" || link.cond.twinResonancePercent <= 0 || link.cond.twinResonanceTargets.size() != 2) continue;
    if (std::find(link.cond.twinResonanceTargets.begin(), link.cond.twinResonanceTargets.end(), victim.id) == link.cond.twinResonanceTargets.end()) continue;
    if (hpLost <= 0 || (source < b.units().size() && b.units()[source].side == victim.side)) continue; // allied damage never resonates
    const auto other = std::find_if(link.cond.twinResonanceTargets.begin(), link.cond.twinResonanceTargets.end(), [&](const std::string& id) { return id != victim.id; });
    if (other == link.cond.twinResonanceTargets.end()) continue;
    size_t paired = b.units().size();
    for (size_t i = 0; i < b.units().size(); ++i) if (b.units()[i].id == *other) { paired = i; break; }
    if (paired >= b.units().size() || !b.units()[paired].alive) continue;
    BattleUnit& target = b.units()[paired];
    int damage = hpLost * link.cond.twinResonancePercent / 100;
    if (damage <= 0) break;
    const std::string type = element.empty() ? "physical" : element;
    damage = static_cast<int>(std::floor(elementalDamage(damage, target.combat.resistance(type), 0)));
    damage = static_cast<int>(std::floor(damage * b.zoneDamageMul(target)));
    if (damage <= 0) break;
    const int actual = std::min(target.hp, damage);
    target.hp = std::max(0, target.hp - damage);
    BattleEffect echo;
    echo.unit = paired, echo.amount = actual, echo.text = pick("Ressonância Geminada", "Twin Resonance");
    if (target.hp <= 0) markDead(target, rng), echo.died = true;
    out.push_back(std::move(echo));
    b.noteDamage(caster, paired, actual, true);
    break;
  }
}

static void echoTwinResonanceEvents(Battle& b, size_t source, size_t from, const std::vector<int>& hpBefore, const std::string& element,
                                    Mulberry32& rng, std::vector<BattleEffect>& out) {
  const size_t originalEnd = out.size();
  std::vector<int> remaining = hpBefore;
  for (size_t i = from; i < originalEnd; ++i) {
    const BattleEffect& hit = out[i];
    if (hit.unit >= b.units().size() || hit.amount <= 0 || hit.miss || hit.heal || hit.status) continue;
    const int actual = std::min(std::max(0, remaining[hit.unit]), hit.amount);
    if (actual <= 0) continue;
    remaining[hit.unit] -= actual;
    echoTwinResonance(b, source, hit.unit, actual, element, rng, out);
  }
  for (BattleUnit& link : b.units()) {
    if (link.classId != "hypostasis" || link.cond.twinResonancePercent <= 0) continue;
    const bool targetDied = std::any_of(link.cond.twinResonanceTargets.begin(), link.cond.twinResonanceTargets.end(), [&](const std::string& id) {
      const auto it = std::find_if(b.units().begin(), b.units().end(), [&](const BattleUnit& u) { return u.id == id; });
      return it == b.units().end() || !it->alive;
    });
    if (targetDied) link.cond.twinResonancePercent = 0, link.cond.twinResonanceTargets.clear();
  }
}

void resolveStep(Battle& b, const BattleStep& step, Mulberry32& rng, std::vector<BattleEffect>& out) {
  std::vector<int> hpBefore;
  hpBefore.reserve(b.units().size());
  for (const BattleUnit& unit : b.units()) hpBefore.push_back(unit.hp);
  if (step.type == BattleStep::Type::Combat) {  // its strikes (and the counter) log themselves
    resolveStepImpl(b, step, rng, out);
    pruneFamiliarSpellEffects(b);
    return;
  }
  gNotes.clear();
  const size_t from = out.size();
  // Globo de Invulnerabilidade: whoever it shields from this spell is dropped from the step ("Bloqueado"); the rest of it plays.
  if (step.kind == "witchStitchRupture") resolveStepImpl(b, step, rng, out);  // a laid filament cannot be intercepted after movement begins
  else if (const std::optional<BattleStep> s = globeFilter(b, step, out)) resolveStepImpl(b, *s, rng, out);
  std::string damageType;
  if (const SpellData* data = spellData(step.kind)) damageType = data->element;
  echoTwinResonanceEvents(b, step.att, from, hpBefore, damageType, rng, out);
  pruneFamiliarSpellEffects(b);
  noteOaths(b, out);
  logEffects(b, out, from, static_cast<int>(step.att), &step);
  flushNotes(b);
}

namespace {

void resolveStepImpl(Battle& b, const BattleStep& step, Mulberry32& rng, std::vector<BattleEffect>& out) {
  BattleUnit& att = b.units()[step.att];
  if (step.type == BattleStep::Type::Combat) {
    BattleStep st = step;
    BattleUnit& def = b.units()[st.def];
    if (!att.alive || !def.alive) return;
    faceToward(att, {def.x, def.y});
    resolveStrike(b, st, false, rng, out);
    if (strikesBack(b, st)) {
      faceToward(def, {att.x, att.y});
      resolveStrike(b, st, true, rng, out);
    }
    return;
  }
  if (step.type == BattleStep::Type::Move) {  // a charge: the walk, hex by hex (a flame underfoot burns)
    if (!att.alive || step.path.size() < 2) return;
    // Kael's bundled step: its hex checked again as it resolves; taken (or he cannot move), he stays and the chain ends
    if (step.martialMove && (!techniqueStandable(b, step.path.back()) || att.burialWeightActive || !att.cond.burialRootSources.empty())) {
      BattleEffect stay;
      stay.unit = step.att, stay.moved = true, stay.abortRush = true;
      out.push_back(stay);
      return;
    }
    for (size_t k = 1; k < step.path.size() && att.alive; ++k) {
      att.x = step.path[k].x, att.y = step.path[k].y;
      stepOnHex(b, step.att, rng, out);
    }
    BattleEffect m;
    m.unit = step.att, m.moved = true;
    out.push_back(m);
    return;
  }
  if (step.type == BattleStep::Type::Spell && step.kind == "iceStorm") {  // the storm strikes everyone in it as it lands (iceStormsStrike)
    if (!att.alive || b.iceZones().empty()) return;
    const size_t newest = b.iceZones().size() - 1;  // castE2 laid it
    std::vector<size_t> inside;
    for (size_t i = 0; i < b.units().size(); ++i)
      if (b.units()[i].alive) inside.push_back(i);
    for (size_t i : inside)
      if (newest < b.iceZones().size()) iceStormsStrike(b, i, rng, out, newest);
    return;
  }
  if (step.type == BattleStep::Type::Spell && step.kind == "acidCloud") {
    if (!att.alive || b.zones().empty()) return;
    const int newest = b.zones().back().kind == "acidCloud" ? b.zones().back().id : -1;
    if (newest < 0) return;
    for (size_t i = 0; i < b.units().size(); ++i) acidCloudsStrike(b, i, rng, out, newest);
    return;
  }
  if (step.type == BattleStep::Type::Effect) {
    if (isLightingSpell(step.kind)) {
      out.push_back(statusEffect(step.att, lightingSpellDisplayName(step.kind)));
      return;
    }
    if (techniqueKind(step.kind)) {  // Kael's guards, stances and marks (SpellsVanguard.inc)
      techniqueEffect(b, step, out);
      return;
    }
    if (step.kind == "witchStitch") {
      if (!att.alive) return;
      for (size_t id : step.ids) {
        if (id >= b.units().size()) continue;
        BattleUnit& target = b.units()[id];
        if (!target.alive || target.side == att.side) continue;
        target.cond.witchStitchDice = step.dice, target.cond.witchStitchFaces = step.faces;
        target.cond.witchStitchMag = att.mag, target.cond.witchStitchMul = step.spellMul;
        target.cond.witchStitchSource = att.id;
        target.cond.witchStitchAnchorX = target.x, target.cond.witchStitchAnchorY = target.y;
        out.push_back(statusEffect(id, pick("Costura da Bruxa", "Witch's Stitch")));
        b.noteAware(step.att, kSupportCe, kSupportVe);
      }
      return;
    }
    if (step.kind == "abyssalSwap") {
      if (step.ids.empty() || !att.alive) return;
      const size_t targetId = step.ids.front();
      if (targetId >= b.units().size()) return;
      BattleUnit& target = b.units()[targetId];
      if (target.side == att.side || !targetable(b, static_cast<int>(targetId)) || step.tiles.size() < 2 ||
          target.x != step.tiles[0].x || target.y != step.tiles[0].y || att.x != step.tiles[1].x || att.y != step.tiles[1].y ||
          !canAbyssalSwap(b, step.att, targetId)) {
        out.push_back({targetId, 0, false, true, false, false, false, "Destino inválido"});
        return;
      }
      const double resistance = std::clamp(target.combat.resistance("arcane") - att.mag / 2.0 - step.resistanceBonus, 0.0, 100.0);
      if (rng() * 100.0 < resistance) {
        BattleEffect resisted;
        resisted.unit = targetId, resisted.miss = true, resisted.text = pick("Resistiu", "Resisted");
        out.push_back(std::move(resisted));
        return;
      }
      // Publish both new anchors together before hazard entry or presentation observes occupancy.
      const BattleHex targetOrigin{target.x, target.y}, familiarOrigin{att.x, att.y};
      att.x = targetOrigin.x, att.y = targetOrigin.y;
      target.x = familiarOrigin.x, target.y = familiarOrigin.y;
      for (const size_t who : {step.att, targetId}) {
        BattleEffect moved;
        moved.unit = who, moved.moved = true, moved.pushed = true, moved.arc = 0.55f;
        out.push_back(std::move(moved));
      }
      stepOnHex(b, step.att, rng, out);
      stepOnHex(b, targetId, rng, out);
      return;
    }
    if (step.kind == "twinResonance") {
      if (!att.alive || att.classId != "hypostasis" || step.ids.size() != 2 || step.tiles.size() != 2) return;
      const size_t first = step.ids[0], second = step.ids[1];
      if (first >= b.units().size() || second >= b.units().size() || first == second) return;
      BattleUnit& a = b.units()[first];
      BattleUnit& c = b.units()[second];
      if (!targetable(b, static_cast<int>(first)) || !targetable(b, static_cast<int>(second)) || a.side == att.side || c.side == att.side ||
          hexDist(step.tiles[0], step.tiles[1]) > twinResonancePower(att.level).targetGap) {
        BattleEffect invalid;
        invalid.unit = first, invalid.miss = true, invalid.text = pick("Alvos inválidos", "Invalid targets");
        out.push_back(std::move(invalid));
        return;
      }
      bool resisted = false;
      for (size_t targetId : {first, second}) {
        const BattleUnit& target = b.units()[targetId];
        const double base = target.combat.resistance("arcane");
        const double chance = base >= 100.0 ? 100.0 : std::clamp(base - att.mag / 2.0 - step.resistanceBonus, 0.0, 100.0);
        if (rng() * 100.0 < chance) {
          resisted = true;
          BattleEffect result;
          result.unit = targetId, result.miss = true, result.text = pick("Resistiu", "Resisted");
          out.push_back(std::move(result));
        }
      }
      if (resisted) {
        BattleEffect collapse;
        collapse.unit = step.att, collapse.status = true, collapse.text = pick("Vínculo colapsa", "Link collapses");
        out.push_back(std::move(collapse));
        return;
      }
      att.cond.twinResonanceTargets = {a.id, c.id};
      att.cond.twinResonancePercent = step.resonancePercent;
      for (size_t targetId : {first, second}) {
        BattleEffect linked;
        linked.unit = targetId, linked.status = true, linked.text = std::format("{} · {}%", pick("Ressonância Geminada", "Twin Resonance"), step.resonancePercent);
        out.push_back(std::move(linked));
      }
      return;
    }
    if (step.kind == "arcaneBanquet") {
      if (step.ids.empty() || !att.alive) return;
      const size_t targetId = step.ids.front();
      if (targetId >= b.units().size()) return;
      BattleUnit& foe = b.units()[targetId];
      const auto options = arcaneBanquetOptions(b, step.att, targetId);
      const auto selected = std::find_if(options.begin(), options.end(), [&](const ArcaneBanquetOption& o) { return o.id == step.stolenBuff; });
      if (foe.side == att.side || !targetable(b, static_cast<int>(targetId)) || selected == options.end() || !selected->available) {
        BattleEffect invalid;
        invalid.unit = targetId, invalid.miss = true, invalid.text = pick("Efeito indisponível", "Effect unavailable");
        out.push_back(std::move(invalid));
        return;
      }
      const double resistance = std::clamp(foe.combat.resistance("arcane") - att.mag / 2.0 - step.resistanceBonus, 0.0, 100.0);
      if (rng() * 100.0 < resistance) {
        BattleEffect resisted;
        resisted.unit = targetId, resisted.miss = true, resisted.text = pick("Resistiu", "Resisted");
        out.push_back(std::move(resisted));
        return;
      }
      const std::string buff = step.stolenBuff;
      if (buff == "bless") {
        att.blessedHitBonusPct = foe.blessedHitBonusPct, att.blessedRoundsLeft = foe.blessedRoundsLeft;
        foe.blessedHitBonusPct = 0, foe.blessedRoundsLeft = 0;
      } else if (buff == "rally") {
        att.cond.rallyPct = foe.cond.rallyPct, att.cond.rallyTurns = foe.cond.rallyTurns;
        foe.cond.rallyPct = foe.cond.rallyTurns = 0;
      } else if (buff == "mantle") {
        att.cond.mantleDice = foe.cond.mantleDice, att.cond.mantleFaces = foe.cond.mantleFaces, att.cond.mantleTurns = foe.cond.mantleTurns;
        foe.cond.mantleDice = foe.cond.mantleFaces = foe.cond.mantleTurns = 0;
      } else if (buff == "mirror") {
        att.cond.mirrorCopies = foe.cond.mirrorCopies, att.cond.mirrorRounds = foe.cond.mirrorRounds;
        foe.cond.mirrorCopies = foe.cond.mirrorRounds = 0;
      } else if (buff == "reflection") {
        att.cond.reflectTurns = foe.cond.reflectTurns, att.cond.reflectPct = foe.cond.reflectPct, att.cond.reflectHealPct = foe.cond.reflectHealPct;
        foe.cond.reflectTurns = foe.cond.reflectPct = foe.cond.reflectHealPct = 0;
      } else if (buff == "daggers") {
        att.cond.daggers = foe.cond.daggers;
        foe.cond.daggers = 0;
      } else if (buff == "empower") {
        const int pct = foe.cond.empowerPct, rounds = foe.cond.empowerRounds;
        if (foe.empowerBase)
          foe.atk = foe.empowerBase->atk, foe.mag = foe.empowerBase->mag, foe.def = foe.empowerBase->def, foe.dex = foe.empowerBase->dex,
          foe.mov = foe.empowerBase->mov;
        foe.empowerBase.reset(), foe.cond.empowerPct = foe.cond.empowerRounds = 0;
        if (!att.empowerBase) att.empowerBase = BattleUnit::Stats{att.atk, att.mag, att.def, att.dex, att.mov};
        const double factor = 1 + pct / 100.0;
        att.atk = static_cast<int>(jsRound(att.empowerBase->atk * factor)), att.mag = static_cast<int>(jsRound(att.empowerBase->mag * factor));
        att.def = static_cast<int>(jsRound(att.empowerBase->def * factor)), att.dex = static_cast<int>(jsRound(att.empowerBase->dex * factor));
        att.mov = std::max(1, static_cast<int>(jsRound(att.empowerBase->mov * factor)));
        att.cond.empowerPct = pct, att.cond.empowerRounds = rounds;
      }
      out.push_back(statusEffect(targetId, pick("Benefício roubado", "Boon stolen")));
      out.push_back(statusEffect(step.att, selected->label));
      b.noteAware(step.att, kSupportCe, kSupportVe);
      return;
    }
    if (step.kind == "burialWeight") {
      if (!att.alive) return;
      att.burialWeightActive = true;
      att.burialWeightAnchorX = att.x, att.burialWeightAnchorY = att.y;
      BattleStep impact = step;
      impact.type = BattleStep::Type::Spell;  // share spell damage, reflection, mirror images, immunity and death handling
      resolveStepImpl(b, impact, rng, out);
      for (size_t id : step.ids) {
        if (id >= b.units().size()) continue;
        BattleUnit& foe = b.units()[id];
        if (!att.alive || !foe.alive || foe.side == att.side) continue;
        const double resistance = std::clamp(foe.combat.resistance("arcane") - att.mag / 2.0 - step.burialRootBonus, 0.0, 100.0);
        if (rng() * 100.0 >= resistance) {
          if (std::find(foe.cond.burialRootSources.begin(), foe.cond.burialRootSources.end(), att.id) == foe.cond.burialRootSources.end())
            foe.cond.burialRootSources.push_back(att.id);
          out.push_back(statusEffect(id, pick("Imobilizado pelo Peso Sepulcral", "Rooted by Burial Weight")));
        }
      }
      b.noteAware(step.att, kSupportCe, kSupportVe);
      return;
    }
    if (const SummonSpec* sp = summonSpec(step.kind)) {  // the familiar steps out: its initiative is rolled as it appears
      const SummonData& data = summonData();
      const auto it = data.classes.find(sp->classId);
      if (it == data.classes.end() || step.tiles.empty() || !att.alive) return;
      const int roll = 1 + static_cast<int>(std::floor(rng() * 20));
      BattleUnit f = makeSummon(b, att, *sp, it->second, step.tiles.front(), roll);
      b.units().push_back(std::move(f));  // `att` and every reference into the battle's units end here
      BattleEffect e;
      e.unit = b.units().size() - 1, e.status = true, e.text = pick("Invocado", "Summoned");
      out.push_back(e);
      return;
    }
    if (step.kind == "webOfDreams") {  // whoever stands in the patch (its anchor hex) may fall asleep for 1D4 of its turns
      for (BattleUnit& v : b.units()) {
        if (!v.alive || b.shielded(v) || std::none_of(step.tiles.begin(), step.tiles.end(), [&](const BattleHex& c) { return c.x == v.x && c.y == v.y; })) continue;
        if (rng() < step.spellMul) {
          v.asleep = true;
          v.sleepTurns = rollDice(kWebSleepDice, kWebSleepFaces, 0, rng);
        }
      }
      return;
    }
    if (step.kind == "provoke") {  // castProvoke: no damage, a huge volatile enmity on every enemy it reaches
      const double more = 1 + spellGains("provoke", att.level)('p') / 100;  // its track's extra enmity
      for (size_t id : step.ids) {
        b.addEnmity(id, step.att, kProvokeCe, kProvokeVe * more);
        out.push_back(statusEffect(id, "Provocado"));
      }
      if (hasTalent("provoke", att.level)) {  // Fúria Contida: the warrior's own ATK up
        att.cond.rallyPct = std::max(att.cond.rallyPct, 10), att.cond.rallyTurns = std::max(att.cond.rallyTurns, 2);
        out.push_back(statusEffect(step.att, pick("Fúria Contida +10%", "Held Fury +10%")));
      }
    }
    if (step.kind == "warCry") {  // Grito de Guerra: the allies rallied (ATK up for some of their turns), the foes afraid
      for (size_t id : step.ids) {
        BattleUnit& t = b.units()[id];
        if (!t.alive) continue;
        t.cond.rallyPct = std::max(t.cond.rallyPct, step.rallyPct), t.cond.rallyTurns = std::max(t.cond.rallyTurns, step.rallyTurns);
        out.push_back(statusEffect(id, std::format("{} +{}%", pick("Grito de Guerra", "War Cry"), step.rallyPct)));
      }
      for (size_t id : step.fearIds) {
        BattleUnit& t = b.units()[id];
        if (!t.alive || step.fearTurns <= 0) continue;
        t.fearTurns = std::max(t.fearTurns, step.fearTurns), t.fearSourceId = att.id;
        out.push_back(statusEffect(id, pick("Com medo", "Afraid")));
      }
      b.noteAware(step.att, kSupportCe, kSupportVe);
    }
    if (step.kind == "crusaderMantle") {  // Manto do Cruzado: holy dice on every weapon blow of the unit for some of its turns
      for (size_t id : step.ids) {
        BattleUnit& t = b.units()[id];
        if (!t.alive) continue;
        t.cond.mantleDice = step.mantleDice, t.cond.mantleFaces = step.mantleFaces, t.cond.mantleTurns = std::max(t.cond.mantleTurns, step.mantleTurns);
        if (id != step.att) supportAffinity(b, step.att, id);
        out.push_back(statusEffect(id, pick("Manto do Cruzado", "Crusader's Mantle")));
      }
      b.noteAware(step.att, kSupportCe, kSupportVe);
      return;
    }
    // The Conjurador's (docs/SKILLS_CONJURER.md)
    if (step.kind == "mirrorImage") {
      for (size_t id : step.ids) {
        BattleUnit& t = b.units()[id];
        if (!t.alive) continue;
        t.cond.mirrorCopies = std::max(t.cond.mirrorCopies, step.mirrorCopies), t.cond.mirrorRounds = std::max(t.cond.mirrorRounds, step.mirrorRounds);
        if (id != step.att) supportAffinity(b, step.att, id);
        out.push_back(statusEffect(id, std::format("{} ×{}", pick("Imagem Espelhada", "Mirror Image"), step.mirrorCopies)));
      }
      b.noteAware(step.att, kSupportCe, kSupportVe);
      return;
    }
    if (step.kind == "arcaneReflection") {
      att.cond.reflectTurns = step.reflectTurns, att.cond.reflectPct = step.reflectPct, att.cond.reflectHealPct = step.reflectHealPct;
      out.push_back(statusEffect(step.att, pick("Reflexo Arcano", "Arcane Reflection")));
      b.noteAware(step.att, kSupportCe, kSupportVe);
      return;
    }
    if (step.kind == "sacrificeBond") {
      att.cond.bondPct = step.bondPct;
      out.push_back(statusEffect(step.att, pick("Elo de Sacrifício", "Sacrifice Bond")));
      b.noteAware(step.att, kSupportCe, kSupportVe);
      return;
    }
    if (step.kind == "cloudOfDaggers") {  // Nuvem de Adagas (the Mago Negro's): the whole count again, never added up
      att.cond.daggers = step.daggers;
      out.push_back(statusEffect(step.att, std::format("{} ×{}", pick("Nuvem de Adagas", "Cloud of Daggers"), step.daggers)));
      b.noteAware(step.att, kSupportCe, kSupportVe);
      return;
    }
    if (step.kind == "dispelMagic") {  // Dissipar Magia (the Mago Negro's, docs/SKILLS_MAGE.md)
      for (size_t id : step.ids) {
        BattleUnit& t = b.units()[id];
        if (!t.alive) continue;
        bool changed = false;
        if (t.side != att.side) {  // a foe's blessings of magic: Bênção, Grito de Guerra, the Vigília (its auras are zones, below)
          if (t.blessedRoundsLeft > 0 || t.blessedHitBonusPct > 0) t.blessedRoundsLeft = 0, t.blessedHitBonusPct = 0, changed = true;
          if (t.cond.rallyPct > 0) t.cond.rallyPct = t.cond.rallyTurns = 0, changed = true;
          if (t.cond.vigilPct > 0) t.cond.vigilPct = t.cond.vigilRadius = 0, changed = true;
        } else {  // an ally's afflictions of magic: sleep, fear, silence, marks, curses (poison and bleeding stay)
          if (t.asleep) t.asleep = false, t.sleepTurns = 0, changed = true;
          if (t.fearTurns > 0) t.fearTurns = 0, t.fearSourceId.clear(), changed = true;
          if (t.cond.silenceTurns > 0) t.cond.silenceTurns = 0, changed = true;
          if (t.cond.markTurns > 0) t.cond.markPct = t.cond.markTurns = 0, changed = true;
          if (t.cond.decayTurns > 0) liftDecay(t), changed = true;
          if (t.cond.witchStitchDice > 0) {
            t.cond.witchStitchDice = t.cond.witchStitchFaces = 0;
            t.cond.witchStitchMag = 0.0, t.cond.witchStitchMul = 1.0, t.cond.witchStitchSource.clear();
            t.cond.witchStitchAnchorX = t.cond.witchStitchAnchorY = 0;
            changed = true;
          }
          if (!t.cond.burialRootSources.empty()) t.cond.burialRootSources.clear(), changed = true;
        }
        if (changed) out.push_back(statusEffect(id, pick("Dissipado", "Dispelled")));
      }
      // The foes' zones touching the area are erased whole (webs, storms, auras, burning ground, a Mortalha, a Meteoro's mark).
      const std::string side = att.side;
      auto inArea = [&](BattleHex h) { return std::any_of(step.tiles.begin(), step.tiles.end(), [&](const BattleHex& t) { return t == h; }); };
      auto touches = [&](const std::vector<BattleHex>& cells) { return std::any_of(cells.begin(), cells.end(), inArea); };
      size_t gone = 0;
      gone += std::erase_if(b.webZones(), [&](const Battle::WebZone& z) { return z.side != side && touches(z.cells); });
      gone += std::erase_if(b.iceZones(), [&](const Battle::IceZone& z) { return z.side != side && touches(z.cells); });
      gone += std::erase_if(b.auraZones(), [&](const Battle::AuraZone& z) { return z.side != side && touches(z.cells); });
      std::vector<int> ours;
      for (const Battle::Zone& z : b.zones())
        if (z.caster < b.units().size() && b.units()[z.caster].side != side && std::any_of(step.tiles.begin(), step.tiles.end(), [&](const BattleHex& h) { return z.covers(h); }))
          ours.push_back(z.id);
      for (const int id : ours) b.removeZone(id);
      gone += ours.size();
      if (gone > 0) out.push_back(statusEffect(step.att, gone == 1 ? pick("Zona dissipada", "Zone dispelled") : std::format("{} ×{}", pick("Zonas dissipadas", "Zones dispelled"), gone)));
      b.noteAware(step.att, kSupportCe, kSupportVe);
      return;
    }
    if (step.kind == "globeOfInvulnerability") {  // Globo de Invulnerabilidade (the Mago Negro's): the bubble, fixed on these hexes
      Battle::Globe g;
      g.centre = {att.x, att.y}, g.radius = step.globeRadius, g.rounds = step.globeRounds, g.maxTier = step.globeTier, g.caster = step.att, g.cells = step.tiles;
      b.addGlobe(g);
      out.push_back(statusEffect(step.att, pick("Globo de Invulnerabilidade", "Globe of Invulnerability")));
      b.noteAware(step.att, kSupportCe, kSupportVe);
      return;
    }
    if (step.kind == "empowerSummons") {
      for (size_t id : step.ids) {
        BattleUnit& t = b.units()[id];
        if (!t.alive) continue;
        if (!t.empowerBase) t.empowerBase = BattleUnit::Stats{t.atk, t.mag, t.def, t.dex, t.mov};
        const double k = 1 + step.empowerPct / 100.0;
        t.atk = static_cast<int>(jsRound(t.empowerBase->atk * k)), t.mag = static_cast<int>(jsRound(t.empowerBase->mag * k));
        t.def = static_cast<int>(jsRound(t.empowerBase->def * k)), t.dex = static_cast<int>(jsRound(t.empowerBase->dex * k));
        t.mov = std::max(1, static_cast<int>(jsRound(t.empowerBase->mov * k)));
        t.cond.empowerPct = step.empowerPct, t.cond.empowerRounds = std::max(t.cond.empowerRounds, step.empowerRounds);
        out.push_back(statusEffect(id, std::format("{} +{}%", pick("Fortalecido", "Empowered"), step.empowerPct)));
      }
      b.noteAware(step.att, kSupportCe, kSupportVe);
      return;
    }
    if (step.kind == "swapPost" || step.kind == "placeSwap") {  // Troca de Posto (the Lanceiro's) / Troca de Lugar (the Conjurador's): the caster and the ally change hexes (both cards hop over)
      if (step.ids.empty() || !att.alive) return;
      BattleUnit& ally = b.units()[step.ids[0]];
      if (!ally.alive) return;
      std::swap(att.x, ally.x), std::swap(att.y, ally.y);
      for (const size_t who : {step.att, step.ids[0]}) {
        BattleEffect m;
        m.unit = who, m.moved = true, m.pushed = true, m.arc = 0.55f;
        out.push_back(m);
      }
      supportAffinity(b, step.att, step.ids[0]);
      if (step.kind == "swapPost" && hasTalent(step.kind, att.level)) {  // Coragem do Posto: the swapped ally's ATK up
        ally.cond.rallyPct = std::max(ally.cond.rallyPct, 10), ally.cond.rallyTurns = std::max(ally.cond.rallyTurns, 1);
        out.push_back(statusEffect(step.ids[0], pick("Coragem do Posto +10%", "Post's Courage +10%")));
      }
    }
    if (step.kind == "sentinelVigil") {  // Vigília da Sentinela: the stance, until the caster's next turn
      att.cond.vigilPct = step.vigilPct, att.cond.vigilRadius = step.vigilRadius;
      out.push_back(statusEffect(step.att, pick("Vigília", "Vigil")));
      b.noteAware(step.att, kSupportCe, kSupportVe);
    }
    return;
  }
  if (step.type == BattleStep::Type::Heal && step.kind == "resurrection") {
    // Ressurreição (the Curandeiro's): the fallen ally stands again with its own roll of HP (the cure's formula, +1 % per healing
    // skill point, never above its whole), what death left on it gone, and acts on its next turn (its turn this round is over).
    BattleUnit& target = b.units()[step.def];
    if (!att.alive || target.alive) return;
    const Fighter A = fighterAt(b, step.att, att.x, att.y);
    const EmberNumbers n = emberNumbers(step.kind, att.level);
    const int base = static_cast<int>(std::floor(std::floor(A.mag / 2) * n.mul + rollDice(n.dice, n.faces, 0, rng)));
    const int hp = std::max(1, std::min(target.maxHp, healingPower(att, base)));
    if (target.hobbleBase) target.mov = *target.hobbleBase;
    if (target.disarmBase) target.atk = *target.disarmBase;
    if (target.decayBase) target.atk = target.decayBase->atk, target.mag = target.decayBase->mag, target.def = target.decayBase->def, target.dex = target.decayBase->dex;
    target.hobbleBase.reset(), target.disarmBase.reset(), target.decayBase.reset();
    target.cond = BattleUnit::Conditions{};
    target.poisoned = false, target.poisonTier.clear();
    target.stunned = false, target.stunTurns = 0, target.asleep = false, target.sleepTurns = 0;
    target.bleeding = false, target.bleedRoundsLeft.reset(), target.bleedRoundMarker.reset(), target.bleedMovedThisTurn = false;
    target.fearTurns = 0, target.fearSourceId.clear(), target.shock.reset();
    target.alive = true, target.hp = hp;
    target.moved = true, target.acted = true, target.moveUsed = 0;
    supportAffinity(b, step.att, step.def);
    trainHealing(att, rng);
    b.noteAware(step.att, hp * kHealCe, hp * kHealVe);
    gainExp(att, target.level, hp);
    BattleEffect up = statusEffect(step.def, pick("Ressuscitado", "Revived"));
    up.revived = true;
    out.push_back(up);
    out.push_back({step.def, hp, false, false, true, false, false});
    return;
  }
  if (step.type == BattleStep::Type::Spell && step.kind == "witchStitchRupture") {
    if (step.ids.empty() || step.ids.front() >= b.units().size()) return;
    const size_t id = step.ids.front();
    BattleUnit& target = b.units()[id];
    if (!att.alive || !target.alive || target.cond.witchStitchSource != att.id || target.cond.witchStitchDice <= 0) return;
    const int dice = target.cond.witchStitchDice, faces = target.cond.witchStitchFaces;
    const double mag = target.cond.witchStitchMag, mul = target.cond.witchStitchMul;
    target.cond.witchStitchDice = target.cond.witchStitchFaces = 0;
    target.cond.witchStitchMag = 0.0, target.cond.witchStitchMul = 1.0, target.cond.witchStitchSource.clear();
    target.cond.witchStitchAnchorX = target.cond.witchStitchAnchorY = 0;
    int damage = static_cast<int>(std::floor(std::floor(mag / 2.0) * mul)) + rollDice(dice, faces, 0, rng);
    damage = static_cast<int>(std::floor(elementalDamage(damage, target.combat.resistance("arcane"), mag)));
    damage = marked(target, damage);
    damage = std::max(0, static_cast<int>(std::floor(damage * b.zoneDamageMul(target))));
    const int actual = std::min(target.hp, damage);
    target.hp = std::max(0, target.hp - damage);
    b.noteDamage(step.att, id, actual, true);
    if (actual > 0) gainExp(att, target.level, actual);
    BattleEffect hit{id, actual, false, false, false, false, false};
    hit.text = pick("Costura rompida", "Stitch ruptured");
    if (target.hp <= 0) { markDead(target, rng); hit.died = true; }
    out.push_back(hit);
    if (!target.alive) afterDeath(b, id, out);
    return;
  }
  if (step.type == BattleStep::Type::Heal) {
    // One unit (the cures: `def`), or every unit of `ids` with its own roll (Círculo de Cura, the Curandeiro's).
    const std::vector<size_t> healed = step.ids.empty() ? std::vector<size_t>{step.def} : step.ids;
    const EmberNumbers n = emberSpell(step.kind) ? emberNumbers(step.kind, att.level) : EmberNumbers{};
    const CureData* c = cureData(step.kind);
    if (!att.alive || (!c && !emberSpell(step.kind))) return;
    for (const size_t id : healed) {
      BattleUnit& target = b.units()[id];
      if (!target.alive) continue;
      const Fighter A = fighterAt(b, step.att, att.x, att.y);
      // rollCure (the cure's own numbers), then healingAmount (+1% per healing skill point)
      const TrackGains cg = spellGains(step.kind, att.level);
      const int base = c ? static_cast<int>(std::floor(std::floor(A.mag / 2) * (c->mul + cg('m')) + rollDice(c->dice + cg.n('d'), c->faces, c->bonus, rng)))
                         : static_cast<int>(std::floor(std::floor(A.mag / 2) * n.mul + rollDice(n.dice, n.faces, 0, rng)));
      int heal = healingPower(att, base);
      if (target.cond.bleedTurns > 0) heal /= 2;  // Hemorragia: heals received halved
      const int gained = std::min(heal, target.maxHp - target.hp);
      target.hp += gained;
      if (gained > 0) {
        supportAffinity(b, step.att, id);
        trainHealing(att, rng);
        b.noteAware(step.att, gained * kHealCe, gained * kHealVe);
      }
      gainExp(att, target.level, gained);
      out.push_back({id, gained, false, false, true, false, false});
    }
    return;
  }
  if (step.type == BattleStep::Type::CureDisease) {  // stepCureDisease
    BattleUnit& target = b.units()[step.def];
    if (!att.alive || !target.alive) return;
    curePlayerDisease(target);
    supportAffinity(b, step.att, step.def);
    trainHealing(att, rng);
    b.noteAware(step.att, kSupportCe, kSupportVe);
    BattleEffect e{step.def, 0, false, false, true, false, false};
    e.text = pick("curado", "cured");
    out.push_back(e);
    return;
  }
  if (step.type == BattleStep::Type::Food) {  // startCreateFoodAndWater's effect
    int gained = 0;
    for (size_t id : step.ids) {
      BattleUnit& t = b.units()[id];
      t.fullness = step.fullness;
      t.hungerPenaltyPct = 0;
      reapplyGear(t);
      gained += step.dice > 0 ? rollDice(step.dice, step.faces, step.bonus, rng) : 0;
      BattleEffect e{id, 0, false, false, true, false, false};
      e.text = pick("alimentado", "fed");
      out.push_back(e);
    }
    b.addLootRations(gained);
    b.noteAware(step.att, kSupportCe, kSupportVe);
    if (gained > 0 && !step.ids.empty()) {
      BattleEffect e{step.att, gained, false, false, true, false, false};
      e.text = std::format("+{} {}", gained, gained == 1 ? pick("ração", "ration") : pick("rações", "rations"));
      out.push_back(e);
    }
    return;
  }
  if (step.type == BattleStep::Type::Potion) {  // applyPotion
    BattleUnit& target = b.units()[step.def];
    const PotionData* p = potionData(step.potion);
    const int slot = potionIndex(step.potion);
    if (!p || slot < 0 || !att.alive || !target.alive || att.bag[slot] <= 0) return;
    if (p->effect == 'd') {
      if (!target.diseased && !target.poisoned) return;
      supportAffinity(b, step.att, step.def);
      att.bag[slot] -= 1;
      curePlayerDisease(target);
      trainHealing(att, rng);
      BattleEffect e{step.def, 0, false, false, true, false, false};
      e.text = pick("curado", "cured");
      out.push_back(e);
      return;
    }
    if (p->effect == 'm') {
      int restored = 0;
      for (int t = 0; t < 10; ++t) {
        const int cap = target.level >= 1 && static_cast<size_t>(target.level) <= target.growth.size()
                            ? target.growth[static_cast<size_t>(target.level - 1)][static_cast<size_t>(5 + t)]
                            : 0;  // tierUses(class, tier, level)
        if (cap <= 0) continue;
        const int next = std::min(cap, target.spells[t] + p->manaRestore);
        restored += next - target.spells[t];
        target.spells[t] = next;
      }
      if (restored <= 0) return;
      att.bag[slot] -= 1;
      BattleEffect e{step.def, restored, false, false, true, false, false};
      e.text = std::format("+{} {}", restored, pick("magia", restored == 1 ? "spell" : "spells"));
      out.push_back(e);
      return;
    }
    if (target.hp >= target.maxHp) return;
    int heal = healingPower(att, rollDice(p->dice, p->faces, p->bonus, rng));
    if (target.cond.bleedTurns > 0) heal /= 2;  // Hemorragia
    const int gained = std::min(heal, target.maxHp - target.hp);
    target.hp += gained;
    if (gained > 0) supportAffinity(b, step.att, step.def), trainHealing(att, rng);
    gainExp(att, target.level, gained);
    att.bag[slot] -= 1;
    out.push_back({step.def, gained, false, false, true, false, false});
    return;
  }
  // A spell's hits (stepSpell). The caster turns to its first target, every foe it hits turns to the caster.
  if (!att.alive) return;
  if (step.kind == "daggerStrike") {  // Nuvem de Adagas: the throw spends a dagger; none left (used up meanwhile), nothing flies
    if (att.cond.daggers <= 0) return;
    att.cond.daggers -= 1;
  }
  if (step.kind == "arcaneMarkBurst") {  // Marca Arcana: the mark goes off once; gone meanwhile (lifted, burst), nothing happens
    if (step.ids.empty() || b.units()[step.ids[0]].cond.arcaneMarkDice <= 0) return;
    BattleUnit::Conditions& c = b.units()[step.ids[0]].cond;
    c.arcaneMarkDice = c.arcaneMarkFaces = c.arcaneMarkTurns = 0, c.arcaneMarkBy = -1;
  }
  if (step.kind == "bless") {  // applyBless: +pct% to hit for some rounds, for every ally still standing
    for (size_t id : step.ids) {
      BattleUnit& ally = b.units()[id];
      if (!ally.alive || ally.side != att.side) continue;
      const double pct = blessHitBonusPct(att.level) / 100.0;
      ally.blessedHitBonusPct = std::max(ally.blessedHitBonusPct, pct);
      ally.blessedRoundsLeft = blessDuration(att.level);
      supportAffinity(b, step.att, id);
      out.push_back(statusEffect(id, std::format("Bênção +{}%", static_cast<int>(jsRound(pct * 100)))));
    }
    return;
  }
  if (!step.ids.empty()) faceToward(att, {b.units()[step.ids[0]].x, b.units()[step.ids[0]].y});
  else if (!step.tiles.empty()) faceToward(att, step.tiles[0]);
  for (size_t id : step.ids) {
    BattleUnit& r = b.units()[id];
    if (r.side != att.side) faceToward(r, {att.x, att.y});
  }
  const std::string element = elementOf(step.kind);
  // Every elemental spell trains its caster's matching resistance once, against the first enemy it reaches.
  if (!element.empty())
    for (size_t id : step.ids) {
      const BattleUnit& e = b.units()[id];
      if (e.alive && e.side == "enemy") {
        trainResistance(att, element, e.level, rng);
        break;
      }
    }
  const bool ember = emberSpell(step.kind) != nullptr;
  static const char* const kAoeKinds[] = {"turnUndead", "fireball", "ignite", "cleave", "swipe", "piercing", "causticVenom", "minorVenom", "piercingThrust", "sweep",
                                          "divineWrath", "shoulderSmash", "stampede", "burningHands", "poisonBreath", "tendrilSwipe"};
  const bool aoe = std::any_of(std::begin(kAoeKinds), std::end(kAoeKinds), [&](const char* k) { return step.kind == k; }) || (ember && step.ids.size() > 1);
  bool firstAoe = true;
  int thrustHits = 0, enemiesStruck = 0, drained = 0;
  // Brasa de Sangue: the caster pays first, in HP (never his last point)
  if (step.lifeCost > 0 && att.alive) {
    const int paid = std::min(step.lifeCost, att.hp - 1);
    if (paid > 0) {
      att.hp -= paid;
      out.push_back({step.att, paid, false, false, false, false, false});
    }
  }
  std::vector<size_t> struck;  // ours: who took the hit and stands (Colheita's extra ticks)
  bool thrown = false;         // the Lanceiro's: the struck body was moved
  std::optional<BattleHex> dragTo = step.dragTo;  // Empalar e Arrastar: where the caster follows (one hex shorter after Firmar o Pé)
  const bool ability = weaponAbility(step.kind);
  if (step.sacrifice && *step.sacrifice < b.units().size()) {  // Detonar Invocação: the summon blows up before its blast lands
    BattleUnit& sm = b.units()[*step.sacrifice];
    if (sm.alive) {
      sm.hp = 0;
      markDead(sm, rng);
      BattleEffect e{*step.sacrifice, 0, false, false, false, true, false};
      e.text = pick("Detonado", "Detonated");
      out.push_back(e);
    }
  }
  for (size_t k = 0; k < step.ids.size(); ++k) {
    const size_t id = step.ids[k];
    BattleUnit& foe = b.units()[id];
    if (!foe.alive || (step.kind == "turnUndead" && !foe.undead)) continue;
    if (b.cell(foe.x, foe.y).terrain == "barricade") continue;  // "bloqueado"
    if (foe.side != att.side && mirrorAbsorbs(foe, rng, id, out)) continue;  // Imagem Espelhada: a copy took it
    if (foe.side != att.side && arrowKind(step.kind) && daggerIntercepts(foe, id, out)) continue;  // Nuvem de Adagas: the arrow knocked down
    int dmg = 0;
    bool crit = false, landed = true, weaponRolled = false;
    if (step.centerId && id == *step.centerId) {
      const int roll = rollDice(step.centerDice, step.centerFaces, step.centerBonus, rng);
      dmg = spellDamage(b, step.att, id, step.centerMul, roll, rng);
    } else if (step.kind == "arcaneMarkBurst") {
      dmg = rollDice(step.dice, step.faces, 0, rng);  // Marca Arcana: its dice alone (the arcane resistance below, with the marker's MAG)
    } else if (step.dice > 0) {
      const int roll = rollDice(step.dice, step.faces, step.bonus, rng);
      dmg = spellDamage(b, step.att, id, step.spellMul, roll, rng);
    } else if (step.kind == "piercingThrust") {
      // Armour-piercing: the defender's DEF counts 20% lower for this hit.
      const Fighter A = fighterAt(b, step.att, att.x, att.y);
      Fighter F = fighterAt(b, id, foe.x, foe.y);
      const double ignore = kThrustArmorIgnore + spellGains("piercingThrust", att.level)('x') / 100;  // + its track's share
      const int softDef = std::max(0, static_cast<int>(std::floor(foe.def * (1 - ignore))));
      // affinityUnit on the softened copy: the same bonus, applied to the softened DEF
      F.def = foe.def != 0 ? softDef * (F.def / foe.def) : 0;
      const Hit h = rollDamage(b, A, F, rng, true);
      weaponRolled = true;
      landed = h.landed;
      const double later = hasTalent("piercingThrust", att.level) ? 0.75 : 0.5;  // Atravessar
      dmg = thrustHits == 0 ? h.dmg : std::max(1, static_cast<int>(std::floor(h.dmg * later)));
      crit = h.crit;
      if (landed) ++thrustHits;
    } else {
      const Fighter A = fighterAt(b, step.att, att.x, att.y), F = fighterAt(b, id, foe.x, foe.y);
      const Hit h = rollDamage(b, A, F, rng, ability);
      weaponRolled = true;
      landed = h.landed;
      dmg = h.dmg;
      crit = h.crit;
      if (step.weaponBonusDice > 0 && landed) dmg += rollDice(step.weaponBonusDice, step.weaponBonusFaces, step.weaponBonusBonus, rng);
    }
    if (ability) {
      if (!weaponRolled) {
        const double accuracy = std::max(0.0, std::min(100.0, weaponAccuracy(b, fighterAt(b, step.att, att.x, att.y), false) -
                                                                  fighterAt(b, id, foe.x, foe.y).dex));
        landed = accuracy >= 100 || rng() * 100 < accuracy;
      }
      if (foe.side == "enemy") trainWeapon(att, foe.level, rng);
      if (att.side == "enemy") trainDodge(foe, att.level, rng);
    }
    if (!landed) {
      out.push_back({id, 0, false, true, false, false, false});
      continue;
    }
    if (step.kind == "fantomForce") dmg = std::max(1, static_cast<int>(std::floor(dmg * kFantomForceMul)));
    if (step.dmgMul != 1 && step.dmgMul > 0) dmg = std::max(1, static_cast<int>(std::floor(dmg * step.dmgMul)));  // ours go under 1 too (the volleys)
    if (cleaveLike(step.kind) && occupiedHexCount(foe) >= kCleaveLargeHexes) dmg = std::max(1, static_cast<int>(std::floor(dmg * kCleaveLargeMul)));
    if (foe.asleep) {  // a hit on a sleeper hurts 25% more and wakes it
      dmg = std::max(1, static_cast<int>(std::floor(dmg * (1 + kWebSleepBonusDamage))));
      foe.asleep = false, foe.sleepTurns = 0;
    }
    if (k < step.perTargetMul.size() && step.perTargetMul[k] != 1.0) dmg = std::max(1, static_cast<int>(std::floor(dmg * step.perTargetMul[k])));
    dmg = std::max(1, static_cast<int>(std::floor(dmg * b.zoneDamageMul(foe))));
    if (!element.empty()) {
      const double staffed = dmg * (1 + staffBonus(att.combat, element) / 100);
      dmg = static_cast<int>(std::floor(elementalDamage(staffed, foe.combat.resistance(element), fighterAt(b, step.att, att.x, att.y).mag)));
    }
    dmg = marked(foe, dmg);  // Marca da Ruína
    if (dmg > 0 && !step.kind.empty()) affinityDelta(b, step.att, id, -1);
    // Reflexo Arcano: the first hostile spell to reach a warded unit goes back to its caster by the ward's share (no resistance: its
    // own spell); the warded one takes what is left, unless the talent (Absorção) turns a share of that into healing; the ward is spent.
    int reflectHeal = 0;
    if (dmg > 0 && foe.cond.reflectTurns > 0 && foe.side != att.side && !step.kind.empty() && !weaponAbility(step.kind)) {
      const int back = static_cast<int>(std::floor(dmg * foe.cond.reflectPct / 100.0));
      reflectHeal = static_cast<int>(std::floor((dmg - back) * foe.cond.reflectHealPct / 100.0));
      foe.cond.reflectTurns = 0, foe.cond.reflectPct = 0, foe.cond.reflectHealPct = 0;
      dmg -= back + reflectHeal;
      out.push_back(statusEffect(id, pick("Reflexo Arcano", "Arcane Reflection")));
      if (back > 0 && att.alive) {
        att.hp = std::max(0, att.hp - back);
        b.noteDamage(id, step.att, back, false);
        BattleEffect r{step.att, back, false, false, false, false, false};
        r.reflectFrom = static_cast<int>(id), r.delay = 0.35f, r.cause = pick("Reflexo Arcano devolve", "Arcane Reflection sends back");
        if (att.hp <= 0) {
          markDead(att, rng);
          r.died = true;
        }
        out.push_back(r);
        if (!att.alive) afterDeath(b, step.att, out);
      }
    }
    const bool bonded = foe.side != att.side && bondRedirects(b, id, dmg, rng, out);  // Elo de Sacrifício: its summon takes it
    if (bonded) dmg = 0;
    const int actual = std::min(foe.hp, dmg);
    foe.hp = std::max(0, foe.hp - dmg);
    if (reflectHeal > 0 && foe.hp > 0) {  // Absorção (the talent): a share of the spell heals the warded one
      const int healed = std::min(reflectHeal, foe.maxHp - foe.hp);
      foe.hp += healed;
      if (healed > 0) out.push_back({id, healed, false, false, true, false, false});
    }
    if (!element.empty() && foe.side != att.side) staffDrain(att, actual);
    if (step.kind == "turnUndead" && foe.hp > 0) {
      foe.fearTurns = std::max(foe.fearTurns, kTurnUndeadFearTurns);
      foe.fearSourceId = att.id;
    }
    b.noteDamage(step.att, id, dmg, !ability);
    provokeNeutral(b, id, step.att, out);
    if (step.poison) {
      // each landed hit may poison: 100 - the effective Poison Resistance (less the tier's penalty and half the caster's MAG)
      const std::string tierId = step.kind == "causticVenom" ? "poison" : "lesser";
      const PoisonTier* pt = poisonTier(tierId);
      const double casterMag = fighterAt(b, step.att, att.x, att.y).mag;
      const double eff = std::max(-50.0, std::min(100.0, foe.combat.resistance("poison") - pt->penalty - casterMag / 2));
      if (rng() * 100 < std::max(0.0, std::min(100.0, 100 - eff))) {
        const PoisonTier* cur = foe.poisoned ? poisonTier(foe.poisonTier.empty() ? "lesser" : foe.poisonTier) : nullptr;
        const PoisonTier* next = !cur || cur->rank >= pt->rank ? (cur ? cur : pt) : pt;
        const std::string nextId = next->id;
        if (!cur || nextId != foe.poisonTier) foe.cond.poisonMag = casterMag;
        else if (nextId == tierId) foe.cond.poisonMag = std::max(foe.cond.poisonMag, casterMag);
        if (!cur || next->rank <= pt->rank) foe.poisonMinutesLeft = ailmentDays(nextId) * kMinutesPerDay;
        foe.poisonTier = nextId;
        foe.poisoned = true;
      }
    }
    if (!element.empty()) trainResistance(foe, element, att.level, rng);
    if (step.kind == "familiarLifeDrain" && !att.summonerId.empty())
      for (size_t hi = 0; hi < b.units().size(); ++hi) {
        BattleUnit& healer = b.units()[hi];
        if (healer.id != att.summonerId || !healer.alive) continue;
        const int gained = std::min(static_cast<int>(jsRound(dmg * lifeDrainHealMul(att.level))), healer.maxHp - healer.hp);
        if (gained > 0) {
          healer.hp += gained;
          out.push_back({hi, gained, false, false, true, false, false});
        }
        break;
      }
    if (foe.side != att.side) {
      const bool kill = foe.hp <= 0;
      const bool mageClass = att.classId == "mage" || att.classId == "voss" || att.classId == "conjurer" || att.classId == "warlock" || att.classId == "elementalist" ||
                           att.classId == "sorcerer" || att.classId == "necromancer";
      const bool doubled = kill && !aoe && (mageClass || step.kind == "longShot" || step.kind == "bloodyShot");
      const double mul = doubled ? 2 : aoe && !firstAoe ? 0.5 : 1;
      if (aoe) firstAoe = false;
      gainExp(att, foe.level, dmg, mul, kill);
      ++enemiesStruck;
    }
    if (step.drainPct > 0) drained += actual;
    BattleEffect e{id, dmg, crit, false, false, false, false};
    if (foe.hp <= 0) {
      markDead(foe, rng);
      e.died = true;
    } else {
      if (step.echo) {
        BattleUnit::Echo echo = *step.echo;
        echo.mag = fighterAt(b, step.att, att.x, att.y).mag;
        foe.shock = echo;
      }
      if (step.kind == "bloodyShot" && (!foe.bleeding || foe.bleedRoundsLeft)) {
        const DiceFaces duration = bloodyShotBleed(att.level);
        foe.bleeding = true;
        foe.bleedRoundsLeft = rollDice(duration.dice, duration.faces, 0, rng);
        foe.bleedRoundMarker = b.round();
      }
      if (step.kind == "sweep") {
        const BattleHex before{foe.x, foe.y};
        knockBack(b, step.att, id);
        if (hasTalent("sweep", att.level)) knockBack(b, step.att, id);  // Varrer Longe
        if (foe.x != before.x || foe.y != before.y) e.pushed = true;
      }
      if (step.kind == "shoulderSmash") {
        const BattleHex before{foe.x, foe.y};
        for (int i = 0; i < kShoulderSmashKnockback; ++i) knockBack(b, step.att, id);
        if (foe.x != before.x || foe.y != before.y) e.pushed = true;
      }
    }
    // Vendaval Glacial: the struck are pushed away from the caster (their card follows: `pushed`).
    if (foe.alive && step.push > 0 && pushAway(b, id, {att.x, att.y}, step.push)) e.pushed = true;
    // The Lanceiro's throws, pulls and drags: the body lands where the cast planned (its card flies there: `arc`).
    if (foe.alive && step.throwTo && (oneHex(foe) || (step.kind == "hookPull" && pullable(foe)))) {
      BattleHex to = *step.throwTo;
      const BattleHex stood{foe.x, foe.y};
      // Firmar o Pé (Garam's, docs/SKILLS_MOONWARDEN.md): the first hostile pull (Gancho) or drag (Empalar e Arrastar) on him one hex
      // shorter; a pull of one hex, or a drag of one, does not move him at all (nor the caster after him)
      if ((step.kind == "hookPull" || step.kind == "impaleDrag") && foe.side != att.side && foe.cond.martial.bracePush) {
        foe.cond.martial.bracePush = false;
        const std::vector<BattleHex>& t = step.tiles;  // the hook: caster .. foe; the drag: the foe's hex .. where it ends
        const auto at = std::find(t.begin(), t.end(), to);
        if (step.kind == "hookPull") {
          const BattleHex back = at != t.end() && at + 1 != t.end() ? *(at + 1) : stood;
          to = back == stood || bodyFitsAt(b, foe, id, back) ? back : stood;
        } else {
          to = at != t.end() && at != t.begin() ? *(at - 1) : stood;
          dragTo = !(to == stood) && at - 1 != t.begin() ? std::optional<BattleHex>(*(at - 2)) : std::optional<BattleHex>(stood);
          if (to == stood) dragTo.reset();
        }
        out.push_back(statusEffect(id, pick("Firmar o Pé: 1 hex a menos", "Dig In: 1 hex shorter")));
      }
      if (!(to == stood)) {
        foe.x = to.x, foe.y = to.y;
        e.pushed = true, e.arc = step.arc;
        thrown = true;
      }
    }
    if (!bonded) out.push_back(e);
    if (!foe.alive) {
      afterDeath(b, id, out);
      continue;
    }
    // Vazio Devorador: what is left under the threshold dies; the rest loses Escuridão resistance for the fight.
    if (step.shredDarkness > 0) {
      bool found = false;
      for (auto& [el, v] : foe.combat.resistances)
        if (el == "darkness") v -= step.shredDarkness, found = true;
      if (!found) foe.combat.resistances.emplace_back("darkness", -static_cast<double>(step.shredDarkness));
    }
    if (step.execPct > 0 && foe.hp * 100 < step.execPct * foe.maxHp) {
      foe.hp = 0;
      markDead(foe, rng);
      BattleEffect x = statusEffect(id, "Executado");
      x.died = true;
      out.push_back(x);
      afterDeath(b, id, out);
      continue;
    }
    // The conditions ours leave
    const double mag = fighterAt(b, step.att, att.x, att.y).mag;
    if (step.fearPct > 0 && foe.side != att.side && rng() * 100 < step.fearPct) {  // Pesadelo: afraid for some turns
      foe.fearTurns = std::max(foe.fearTurns, step.fearTurns), foe.fearSourceId = att.id;
      out.push_back(statusEffect(id, pick("Com medo", "Afraid")));
    }
    if (step.markTurns > 0) {
      foe.cond.markPct = std::max(foe.cond.markPct, step.markPct), foe.cond.markTurns = std::max(foe.cond.markTurns, step.markTurns);
      out.push_back(statusEffect(id, std::format("Marcado +{}%", step.markPct)));
    }
    if (!step.poisonTier.empty()) {
      applyPoison(foe, step.poisonTier, mag, step.plagueSpread, step.plagueBurst);
      if (const PoisonTier* t = poisonTier(step.poisonTier)) out.push_back(statusEffect(id, pick(t->name, t->enName)));
    }
    if (step.bleedDice > 0) {
      const int turns = rollDice(step.bleedTurnsDice, step.bleedTurnsFaces, 0, rng);
      if (turns >= foe.cond.bleedTurns) foe.cond.bleedDice = step.bleedDice, foe.cond.bleedFaces = step.bleedFaces, foe.cond.bleedTurns = turns;
      out.push_back(statusEffect(id, "Sangrando"));
    }
    if (step.silenceTurns > 0) {
      foe.cond.silenceTurns = std::max(foe.cond.silenceTurns, step.silenceTurns);
      for (int t = 9; t >= 0; --t)
        if (foe.spells[t] > 0) {
          foe.spells[t] -= 1;
          break;
        }
      out.push_back(statusEffect(id, "Silenciado"));
    }
    if (step.kind == "acidArrow") {  // Milf's Acid Arrow: the acid stays on the body (one more turn per three caster levels)
      const int turns = acidArrowTurns(att.level);
      if (turns > 0) {
        foe.cond.acidTurns = std::max(foe.cond.acidTurns, turns);
        foe.cond.acidDice = kAcidArrowDice, foe.cond.acidFaces = kAcidArrowFaces, foe.cond.acidMag = std::max(foe.cond.acidMag, mag);
        out.push_back(statusEffect(id, pick("Corroído", "Corroded")));
      }
    }
    if (step.hobblePct > 0) {  // Tiro Paralisante: MOV down for some of its turns
      foe.cond.hobblePct = std::max(foe.cond.hobblePct, step.hobblePct), foe.cond.hobbleTurns = std::max(foe.cond.hobbleTurns, step.hobbleTurns);
      applyHobble(foe);
      const bool frozen = step.kind == "iceShackle" || step.kind == "iceAge";  // (held by ice, not by a lance of bone)
      out.push_back(statusEffect(id, foe.cond.hobblePct >= 100 ? std::string(frozen ? pick("Preso no gelo", "Held in ice") : pick("Empalado", "Impaled"))
                                                               : std::format("{} -{}% MOV", pick("Paralisado", "Crippled"), foe.cond.hobblePct)));
    }
    if (step.stagger) {  // Gancho: pulled off its feet, it cannot counter until its next turn (and staggerTurns more of them)
      foe.cond.staggered = true, foe.cond.staggerTurns = std::max(foe.cond.staggerTurns, step.staggerTurns);
      out.push_back(statusEffect(id, pick("Desequilibrado", "Off balance")));
    }
    if (step.collideWith && step.collideDice > 0 && *step.collideWith < b.units().size()) {
      // Arremesso: the thrown body lands against another: both take the collision dice (a body's weight: no resistance), once
      // the flight is over (`delay`).
      for (const size_t who : {id, *step.collideWith}) {
        BattleUnit& v = b.units()[who];
        if (!v.alive) continue;
        const int d = marked(v, std::max(1, rollDice(step.collideDice, step.collideFaces, 0, rng)));
        v.hp = std::max(0, v.hp - d);
        if (v.hp > 0 && step.kind == "spearToss" && hasTalent(step.kind, att.level)) v.stunned = true, v.stunTurns = std::max(v.stunTurns, 1);  // Colisão Atordoante
        b.noteDamage(step.att, who, d, false);
        if (v.side != att.side) gainExp(att, v.level, d, 0.5, v.hp <= 0);
        BattleEffect c{who, d, false, false, false, false, false};
        c.delay = 0.45f;
        if (v.hp <= 0) markDead(v, rng), c.died = true;
        out.push_back(c);
        if (!v.alive) afterDeath(b, who, out);
      }
    }
    if (step.decayTurns > 0) {
      foe.cond.decayTurns = std::max(foe.cond.decayTurns, step.decayTurns);
      foe.cond.decayCap = std::max(foe.cond.decayCap, step.decayCap), foe.cond.decayStep = step.decayStep;
      foe.cond.decayDice = step.decayDice, foe.cond.decayFaces = step.decayFaces, foe.cond.decayMul = step.decayMul, foe.cond.decayMag = mag;
      foe.cond.decayPct = std::min(foe.cond.decayCap, std::max(foe.cond.decayPct, step.decayStep));
      applyDecay(foe);
      out.push_back(statusEffect(id, std::format("Decadência -{}%", foe.cond.decayPct)));
    }
    struck.push_back(id);
  }
  // Empalar e Arrastar: the caster runs one hex behind the dragged body (its card dashes after it).
  if (dragTo && thrown && att.alive) {
    att.x = dragTo->x, att.y = dragTo->y;
    if (step.throwTo) faceToward(att, *step.throwTo);
    BattleEffect m;
    m.unit = step.att, m.moved = true, m.pushed = true, m.arc = 0.0f;
    out.push_back(m);
  }
  if (!ember) return;
  const Fighter A = fighterAt(b, step.att, att.x, att.y);
  // Tempestade Elétrica: the echoes, at once, on the neighbours of the struck.
  for (size_t id : step.echoIds) {
    BattleUnit& foe = b.units()[id];
    if (!foe.alive) continue;
    const int roll = rollDice(step.echoDice, step.echoFaces, step.echoBonus, rng);
    const int dmg = marked(foe, static_cast<int>(std::floor(elementalDamage(roll, foe.combat.resistance("lightning"), A.mag))));
    foe.hp = std::max(0, foe.hp - dmg);
    trainResistance(foe, "lightning", att.level, rng);
    b.noteDamage(step.att, id, dmg, true);
    if (foe.side != att.side) gainExp(att, foe.level, dmg, 0.5, foe.hp <= 0);
    BattleEffect e{id, dmg, false, false, false, false, false};
    if (foe.hp <= 0) markDead(foe, rng), e.died = true;
    out.push_back(e);
    if (!foe.alive) afterDeath(b, id, out);
  }
  // Dreno de Vida: the caster heals a share of what it took.
  if (step.drainPct > 0 && drained > 0 && att.alive) {
    const int heal = std::min(att.maxHp - att.hp, static_cast<int>(std::floor(drained * step.drainPct / 100.0)));
    if (heal > 0) {
      att.hp += heal;
      out.push_back({step.att, heal, false, false, true, false, false});
    }
  }
  // Colheita de Almas: every condition on the struck bites once more, now; the caster heals per enemy struck.
  if (step.harvest) {
    for (size_t id : struck)
      if (b.units()[id].alive) tickConditions(b, id, rng, out, false);
    if (att.alive && enemiesStruck > 0) {
      const int heal = std::min(att.maxHp - att.hp, static_cast<int>(std::floor(att.maxHp * step.harvestHealPct / 100.0)) * enemiesStruck);
      if (heal > 0) {
        att.hp += heal;
        out.push_back({step.att, heal, false, false, true, false, false});
      }
    }
  }
  // The zones ours leave (burning ground, the Mortalha, a Meteoro waiting to fall).
  if (leavesZone(step.kind)) layZone(b, step, A);
}

}  // namespace

static void startOfTurnEffectsImpl(Battle& b, size_t unit, Mulberry32& rng, std::vector<BattleEffect>& out);

void startOfTurnEffects(Battle& b, size_t unit, Mulberry32& rng, std::vector<BattleEffect>& out) {
  gNotes.clear();
  const size_t from = out.size();
  startOfTurnEffectsImpl(b, unit, rng, out);
  noteOaths(b, out);
  logEffects(b, out, from, -1, nullptr);
  flushNotes(b);
}

static void startOfTurnEffectsImpl(Battle& b, size_t unit, Mulberry32& rng, std::vector<BattleEffect>& out) {
  BattleUnit& u = b.units()[unit];
  if (!u.alive) return;
  techniqueTurnStart(b, unit);  // Kael's guards and stances end as his turn begins; the marks on a foe count its turns
  if (u.shock) {
    const BattleUnit::Echo echo = *u.shock;
    u.shock.reset();
    const int base = rollDice(echo.dice, echo.faces, echo.bonus, rng);
    const int dmg = static_cast<int>(std::floor(elementalDamage(base, u.combat.resistance("lightning"), echo.mag)));
    u.hp = std::max(0, u.hp - dmg);
    trainResistance(u, "lightning", std::nullopt, rng);
    BattleEffect e{unit, dmg, false, false, false, false, false};
    e.cause = pick("Eco de relâmpago em", "Lightning echo on");
    if (u.hp <= 0) markDead(u, rng), e.died = true;
    out.push_back(e);
    if (!u.alive) afterDeath(b, unit, out);
  }
  // Its poison (Ember: the tier's dice, its Poison Resistance less the tier's penalty and the poisoner's MAG / 2)
  if (u.alive) tickConditions(b, unit, rng, out, false, true);
  // Tempestade de Gelo: whoever starts its turn inside the field is hurt (once a round: not again if it walked in this round)
  if (u.alive) iceStormsStrike(b, unit, rng, out);
  if (u.alive) acidCloudsStrike(b, unit, rng, out);
  // The staff's regeneration (restoreStaffHp): HP back, capped to what is missing.
  if (u.alive && u.combat.staff && u.combat.staffRegen > 0) {
    const int heal = std::min(u.maxHp - u.hp, static_cast<int>(std::floor(u.combat.staffRegen)));
    if (heal > 0) {
      u.hp += heal;
      out.push_back({unit, heal, false, false, true, false, false});
    }
  }
  // Regeneration is the Carnivorous Plant's innate skill: 1D12 HP at the start of its turn, capped at max HP.
  if (u.alive && u.classId == "carnivorousPlant" && u.maxHp > 0 && u.hp < u.maxHp) {
    const int heal = std::min(u.maxHp - u.hp, rollDice(1, 12, 0, rng));
    u.hp += heal;
    out.push_back({unit, heal, false, false, true, false, false});
  }
  // Fôlego Renovado (the paladin's passive): the first time its turn opens badly wounded with a tier-3 use banked
  if (u.alive && u.classId == "paladin" && u.maxHp > 0 && static_cast<double>(u.hp) / u.maxHp <= 0.3 && tierRemaining(u, "secondWind") > 0) {
    spendTier(u, "secondWind");
    const double pct = u.level >= 13 ? 0.75 : u.level >= 10 ? 0.5 : 0.25;
    const int heal = std::min(u.maxHp - u.hp, static_cast<int>(std::floor(pct * u.dex)));
    if (heal > 0) {
      u.hp += heal;
      out.push_back({unit, heal, false, false, true, false, false});
    }
  }
  // A Globo de Invulnerabilidade counts its rounds at its caster's turns (gone at 0, before the zones act on it).
  std::erase_if(b.globesMutable(), [&](Battle::Globe& g) { return g.caster == unit && --g.rounds <= 0; });
  // applyTileHazard: flames and embers hurt whoever starts its turn on them.
  if (u.alive) tileHazard(b, unit, rng, out);
  // --- EmberEngine's own: the zones it stands in, its conditions, the Meteoro it called, the countdowns ---
  if (u.alive) zoneEffects(b, unit, rng, out);
  if (u.alive) tickConditions(b, unit, rng, out, true, false);
  if (u.alive) landMeteors(b, unit, rng, out);
  if (!u.alive) return;
  // Praga Rastejante: the poison jumps to neighbours of its own side not yet poisoned.
  if (u.poisoned && u.cond.plagueSpread > 0) {
    int left = u.cond.plagueSpread;
    const std::vector<BattleHex> body = Battle::footprint(u, u.x, u.y);
    for (size_t i = 0; i < b.units().size() && left > 0; ++i) {
      BattleUnit& t = b.units()[i];
      if (i == unit || !t.alive || t.side != u.side || t.poisoned) continue;
      const std::vector<BattleHex> theirs = Battle::footprint(t, t.x, t.y);
      const bool adjacent = std::any_of(body.begin(), body.end(), [&](const BattleHex& p) {
        return std::any_of(theirs.begin(), theirs.end(), [&](const BattleHex& q) { return hexDist(p, q) == 1; });
      });
      if (!adjacent) continue;
      applyPoison(t, u.poisonTier, u.cond.poisonMag, 0, false);
      if (const PoisonTier* pt = poisonTier(u.poisonTier)) out.push_back(statusEffect(i, pick(pt->name, pt->enName)));
      --left;
    }
  }
  if (u.cond.markTurns > 0 && --u.cond.markTurns <= 0) u.cond.markPct = 0;
  if (u.cond.silenceTurns > 0) --u.cond.silenceTurns;
  // The Guerreiro's: "N turnos" = N of the unit's own turns with the condition on; it lifts as the next one begins.
  if (u.cond.sunderPct > 0) {
    if (u.cond.sunderTurns > 0) --u.cond.sunderTurns;
    else u.cond.sunderPct = 0;
  }
  if (u.cond.rallyPct > 0) {
    if (u.cond.rallyTurns > 0) --u.cond.rallyTurns;
    else u.cond.rallyPct = 0;
  }
  if (u.cond.mantleDice > 0) {  // the Cruzado's Manto: counted like the Grito de Guerra
    if (u.cond.mantleTurns > 0) --u.cond.mantleTurns;
    else u.cond.mantleDice = u.cond.mantleFaces = 0;
  }
  if (u.cond.arcaneMarkDice > 0) {  // Selene's Marca Arcana: lifts unburst the same way
    if (u.cond.arcaneMarkTurns > 0) --u.cond.arcaneMarkTurns;
    else u.cond.arcaneMarkDice = u.cond.arcaneMarkFaces = 0, u.cond.arcaneMarkBy = -1;
  }
  if (u.cond.hobblePct > 0) {
    if (u.cond.hobbleTurns > 0) --u.cond.hobbleTurns;
    else liftHobble(u);
  }
  // The Lanceiro's: Desarmado and Desequilibrado lift the same way; the Vigília ends as its sentinel's next turn begins.
  if (u.cond.disarmPct > 0) {
    if (u.cond.disarmTurns > 0) --u.cond.disarmTurns;
    else liftDisarm(u);
  }
  if (u.cond.staggered) {
    if (u.cond.staggerTurns > 0) --u.cond.staggerTurns;
    else u.cond.staggered = false;
  }
  if (u.cond.vigilPct > 0) u.cond.vigilPct = 0, u.cond.vigilRadius = 0;
  // Reflexo Arcano: one of its turns spent; the ward lifts when none is left
  if (u.cond.reflectTurns > 0 && --u.cond.reflectTurns == 0) u.cond.reflectPct = 0, u.cond.reflectHealPct = 0;
}

void stepOnHex(Battle& b, size_t unit, Mulberry32& rng, std::vector<BattleEffect>& out) {
  tileHazard(b, unit, rng, out);
  if (b.units()[unit].alive) iceStormsStrike(b, unit, rng, out);  // walking into a Tempestade de Gelo
  if (b.units()[unit].alive) acidCloudsStrike(b, unit, rng, out);  // walking into Névoa Ácida
}

namespace {
// data.ts weightedLootPick: weapons (not owned) and gear by power, the rarer the dearer.
const LootTables::Entry* weightedLootPick(const LootTables& t, Mulberry32& rng, int maxLevel, const std::set<std::string>& owned) {
  auto build = [&](int level) {
    std::vector<std::pair<const LootTables::Entry*, double>> entries;
    for (const LootTables::Entry& e : t.entries)
      if (!e.starting && e.power <= level && !(e.weapon && owned.count(e.id))) entries.push_back({&e, 1 / std::sqrt(std::max(1.0, e.price))});
    return entries;
  };
  std::vector<std::pair<const LootTables::Entry*, double>> entries = build(maxLevel);
  if (entries.empty()) entries = build(t.maxLevel);
  if (entries.empty()) return nullptr;
  double total = 0;
  for (const auto& [e, w] : entries) total += w;
  double roll = rng() * total;
  for (const auto& [e, w] : entries) {
    roll -= w;
    if (roll <= 0) return e;
  }
  return entries.back().first;
}
}  // namespace

bool useLockpick(Battle& b, size_t unit, Mulberry32& rng, std::vector<BattleEffect>& out) {
  BattleUnit& u = b.units()[unit];
  if (u.side != "player" || !u.alive || u.lockpick <= 0) return false;
  const int li = b.adjacentLock(unit);
  if (li < 0) return false;
  // Action Points: Arrombar is an action of the reserve; its commit is here, before anything opens
  if (!apTrySpend(u, apCost(b, u, ApAction::lockpick()))) return false;
  Battle::Lock& lock = b.locks()[static_cast<size_t>(li)];
  const std::shared_ptr<const LootTables> tables = LootTables::shared();
  lock.open = true;
  for (const auto& [index, cell] : lock.after) {
    BattleCell opened = cell;
    opened.level = b.cell(index % b.cols(), index / b.cols()).level;  // the board's elevation stays (set by the stage)
    b.setCell(index, opened);
  }
  u.lockpick -= 1;
  if (lock.kind == "chest" && tables) {
    // CHEST_LOOT's three tiers: the same pool and range, climbing odds and gear headroom
    const std::string prefix = lock.tier == "best" ? "best" : lock.tier == "better" ? "better" : "";
    auto value = [&](const char* name) {
      std::string key = name;
      if (!prefix.empty()) key[0] = static_cast<char>(std::toupper(key[0])), key = prefix + key;
      return tables->chest.value(key, 0.0);
    };
    const int gain = static_cast<int>(value("emberBase") + std::floor(rng() * value("emberDice")));
    b.addLootEmber(gain);
    std::vector<Battle::ChestLoot::Item> found;
    // weightedPotionPick, then givePotion: the opener first, then the turn order (wrapping), then anyone left; a full party discards it
    std::string kind;
    {
      double total = 0;
      for (const LootTables::Potion& p : tables->potions) total += p.weight;
      double roll = rng() * total;
      for (const LootTables::Potion& p : tables->potions) {
        roll -= p.weight;
        if (roll <= 0) {
          kind = p.id;
          break;
        }
      }
      if (kind.empty() && !tables->potions.empty()) kind = tables->potions.back().id;
    }
    const LootTables::Potion* potion = nullptr;
    for (const LootTables::Potion& p : tables->potions)
      if (p.id == kind) potion = &p;
    const int slot = potionIndex(kind);
    if (potion && slot >= 0) {
      std::vector<size_t> order = b.turnOrder();
      if (order.empty())
        for (size_t i = 0; i < b.units().size(); ++i) order.push_back(i);
      size_t start = 0;
      for (size_t i = 0; i < order.size(); ++i)
        if (order[i] == unit) start = i;
      std::vector<size_t> sequence;
      std::set<size_t> seen;
      for (size_t i = 0; i < order.size(); ++i) {
        const size_t id = order[(start + i) % order.size()];
        if (seen.insert(id).second) sequence.push_back(id);
      }
      for (size_t i = 0; i < b.units().size(); ++i)
        if (!seen.count(i)) sequence.push_back(i);
      std::optional<size_t> taker;
      // Itens desconhecidos (ours, off in the Cooker's checks): a listed potion comes unknown and is held apart from the bag until identified
      const bool unknownPotion = progressionEnabled() && UnknownItemRules::shared().potionUnknown(potion->id);
      for (size_t t : sequence) {
        BattleUnit& v = b.units()[t];
        if (v.side != "player" || !v.alive || v.bag[slot] >= potion->carryMax) continue;
        if (unknownPotion) b.lootUnknownPotions().emplace_back(potion->id, v.name);
        else v.bag[slot] += 1;
        taker = t;
        break;
      }
      const PotionData* pd = potionData(potion->id);
      const std::string shown = unknownPotion ? std::string(pick("Poção desconhecida", "Unknown potion")) : std::string(pd ? pick(pd->name, pd->enName) : potion->name.c_str());
      found.push_back({taker ? shown + (*taker != unit ? " → " + b.units()[*taker].name : std::string())
                             : shown + pick(" (sem espaço — descartada)", " (no room — discarded)"),
                       "potion", unknownPotion ? std::string("unknown") : potion->id});
    }
    if (rng() < value("gearChance")) {
      int highest = 1;
      for (const BattleUnit& v : b.units())
        if (v.side == "enemy") highest = std::max(highest, v.level);
      const int gearLevel = std::max(1, std::min(tables->maxLevel, static_cast<int>(jsRound(highest * value("gearTierMul")))));
      if (const LootTables::Entry* drop = weightedLootPick(*tables, rng, gearLevel, b.ownedWeapons())) {
        if (drop->weapon) b.ownedWeapons().insert(drop->id), b.lootWeapons().push_back(drop->id);
        else b.lootEquipment().push_back(drop->id);
        // Itens desconhecidos (ours, off in the Cooker's checks): above the power line the piece comes unknown (its name hidden)
        const UnknownItemRules& ur = UnknownItemRules::shared();
        const bool unknown = progressionEnabled() && (drop->weapon ? ur.weaponUnknown(drop->power) : ur.gearUnknown(drop->power));
        if (unknown) b.lootUnknown().insert(drop->id);
        found.push_back({unknown ? pick(drop->weapon ? "Arma desconhecida" : "Equipamento desconhecido", drop->weapon ? "Unknown weapon" : "Unknown gear") : drop->name,
                         drop->weapon ? "weapon" : "gear", unknown ? std::string("unknown") : drop->id});
      }
    }
    if (rng() < 0.4) {
      const int qty = 1 + static_cast<int>(std::floor(rng() * 4));
      b.addLootRations(qty);
      found.push_back({pick("Rações ×", "Rations ×") + std::to_string(qty), "rations", ""});
    }
    std::string names;
    for (size_t i = 0; i < found.size(); ++i) names += (i ? ", " : "") + found[i].name;
    b.pushLog(std::format("{}{} · +{} Gold · {}{}.", u.name, pick(" arrombou o baú", " picked the chest's lock"), gain, pick("achou ", "found "), names));
    b.setChestLoot({u.name, gain, found});
  } else {
    b.pushLog(u.name + pick(" arrombou a porta.", " picked the door's lock."));
  }
  bleedOnAction(b, unit, false, rng, out);  // using an item is an action: a bleeding opener takes the 1D8 too
  gainAdjacentAffinity(b, unit);
  u.acted = true;
  return true;
}

std::optional<BattleStep> offHandStep(const Battle& b, size_t unit, size_t foe) {
  const BattleUnit& u = b.units()[unit];
  const bool isNeera = u.name == "Neera" || u.sprite == "neera";
  if (!u.combat.offHandWeapon && !u.combat.offHandShield && !isNeera) return std::nullopt;
  if (!canOffHandAct(b, unit, {u.x, u.y}, foe)) return std::nullopt;
  BattleStep s;
  s.type = BattleStep::Type::Combat;
  s.att = unit, s.def = foe;
  if (u.combat.offHandShield) {
    s.kind = "shieldBash", s.dmgMul = u.combat.offShieldMul, s.stunChance = 0.7;
  } else {
    s.customDice = true;
    s.customDiceCount = u.combat.offHandWeapon ? u.combat.offDice : 1;
    s.customFaces = u.combat.offHandWeapon ? u.combat.offFaces : 4;
    s.customBonus = u.combat.offHandWeapon ? u.combat.offBonus : 0;
  }
  return s;
}

void gainAdjacentAffinity(Battle& b, size_t unit) {
  const BattleUnit& u = b.units()[unit];
  // a friend this action hurt loses affinity and gains none back for standing beside the one who hurt it (taken out here, so
  // it never carries over into the unit's next action)
  std::set<size_t> hurt;
  if (const auto h = b.hurtAllies().find(unit); h != b.hurtAllies().end()) hurt = std::move(h->second), b.hurtAllies().erase(h);
  if (u.acted || !u.alive || u.side != "player" || u.summoned) return;
  const auto it = b.supportRecipients().find(unit);
  std::set<size_t> recipients = it == b.supportRecipients().end() ? std::set<size_t>() : it->second;
  recipients.insert(hurt.begin(), hurt.end());
  const std::vector<BattleHex> mine = Battle::footprint(u, u.x, u.y);
  for (size_t i = 0; i < b.units().size(); ++i) {
    const BattleUnit& v = b.units()[i];
    if (i == unit || !v.alive || v.side != "player" || v.summoned) continue;
    const std::vector<BattleHex> theirs = Battle::footprint(v, v.x, v.y);
    const bool adjacent = std::any_of(mine.begin(), mine.end(), [&](const BattleHex& p) {
      return std::any_of(theirs.begin(), theirs.end(), [&](const BattleHex& q) { return hexDist(p, q) == 1; });
    });
    if (adjacent && !recipients.count(i)) affinityDelta(b, unit, i, 0.1);
  }
  b.supportRecipients().erase(unit);
}

FinishOutcome confirmFinish(Battle& b, Mulberry32& rng) {
  FinishOutcome r;
  if (!b.winAvailable()) return r;
  size_t hero = 0;
  const Battle::Exit* exit = b.activeExit(&hero);
  r.hero = hero;
  if (exit && exit->kind == "escape") {
    if (rng() * 100 < b.fleeChance(hero)) {
      b.setFinished();
      r.ended = true;
    } else {
      BattleUnit& u = b.units()[hero];
      u.moved = true, u.acted = true;
      r.escapeFailed = true;
    }
    return r;
  }
  b.setFinished();
  r.ended = true;
  return r;
}

std::optional<BattleUnit> summonSkeleton(const std::string& id, const std::string& classId) {
  const SummonData& data = summonData();
  const auto it = data.classes.find(classId);
  if (it == data.classes.end()) return std::nullopt;
  const SummonClass& cls = it->second;
  BattleUnit f;
  f.id = id, f.classId = cls.id, f.className = cls.name, f.sprite = cls.sprite, f.side = "player", f.alive = true, f.summoned = true;
  f.combat.resistances = cls.resistances;
  f.initiativeBonus = cls.initiativeBonus;
  f.mov = cls.mov, f.minRange = cls.minRange, f.maxRange = cls.maxRange, f.size = cls.size;
  f.footprintOffsets = cls.offsets, f.footprintW = cls.footprintW, f.footprintH = cls.footprintH;
  f.faceDx = 1.0, f.faceDy = 0.0, f.facing = 1, f.fullness = 100;
  return f;
}

std::optional<BattleHex> warpCrossing(const Battle& b, size_t unitIdx) {
  const BattleUnit& u = b.units()[unitIdx];
  if (u.side != "player" && Battle::footprint(u, u.x, u.y).size() > 1) return std::nullopt;
  for (const Battle::WarpGate& g : b.warpGates()) {
    const bool atA = u.x == g.a.x && u.y == g.a.y, atB = u.x == g.b.x && u.y == g.b.y;
    if (!atA && !atB) continue;
    const BattleHex other = atA ? g.b : g.a;
    auto isGate = [&](BattleHex c) {
      return std::any_of(b.warpGates().begin(), b.warpGates().end(), [&](const Battle::WarpGate& h) { return c == h.a || c == h.b; });
    };
    std::vector<BattleHex> landing;
    for (const BattleHex& c : hexAreaTiles(b, other, 2)) {
      if (isGate(c) || !b.cell(c.x, c.y).passable) continue;
      bool taken = false;
      for (size_t i = 0; i < b.units().size(); ++i)
        if (i != unitIdx && b.units()[i].alive && occupies(b.units()[i], c.x, c.y)) taken = true;
      if (!taken) landing.push_back(c);
    }
    if (landing.empty()) return std::nullopt;
    std::stable_sort(landing.begin(), landing.end(), [&](const BattleHex& p, const BattleHex& q) {
      const int dp = hexDist(p, other), dq = hexDist(q, other);
      return dp != dq ? dp < dq : p.y != q.y ? p.y < q.y : p.x < q.x;
    });
    return landing.front();
  }
  return std::nullopt;
}

bool bleedOnAction(Battle& b, size_t unit, bool isMove, Mulberry32& rng, std::vector<BattleEffect>& out) {
  BattleUnit& u = b.units()[unit];
  if (!u.alive || !u.bleeding || (isMove && u.bleedMovedThisTurn)) return u.alive;
  if (isMove) u.bleedMovedThisTurn = true;
  const int dmg = rollDice(1, 8, 0, rng);
  u.hp = std::max(0, u.hp - dmg);
  BattleEffect e{unit, dmg, false, false, false, false, false};
  e.cause = pick("Sangramento fere", "Bleeding hurts");
  if (u.hp <= 0) markDead(u, rng), e.died = true;
  out.push_back(e);
  if (!u.alive) afterDeath(b, unit, out);
  return u.alive;
}

TurnStart beginUnitTurn(Battle& b, size_t unit, Mulberry32& rng, std::vector<BattleEffect>& out) {
  BattleUnit& u = b.units()[unit];
  if (u.classId == "hypostasis" && u.cond.twinResonancePercent > 0) {
    u.cond.twinResonancePercent = 0;
    u.cond.twinResonanceTargets.clear();
  }
  releaseFamiliarSpellEffects(b, u.id);  // both effects last through this caster's turn, never beyond its next start
  pruneFamiliarSpellEffects(b);
  TurnStart r;
  u.bleedMovedThisTurn = false;
  std::vector<int> hpBefore;
  hpBefore.reserve(b.units().size());
  for (const BattleUnit& member : b.units()) hpBefore.push_back(member.hp);
  const size_t effectsFrom = out.size();
  startOfTurnEffects(b, unit, rng, out);
  echoTwinResonanceEvents(b, b.units().size(), effectsFrom, hpBefore, "physical", rng, out);
  if (!u.alive) {
    r.kind = TurnStart::Kind::Lost;
    return r;
  }
  if (u.stunned) {
    u.stunTurns = std::max(0, u.stunTurns - 1);
    u.stunned = u.stunTurns > 0;
    u.moved = true, u.acted = true;
    r.kind = TurnStart::Kind::Lost;
    r.tip = pick(" está atordoado(a) — perde o turno.", " is stunned and loses the turn.");
    return r;
  }
  // Still standing in a web at the start of its own turn: another sleep roll, stacking 1D4 more sleep.
  if (b.isWebCell(u.x, u.y) && !b.shielded(u) && rng() < b.webCellSleepChance(u.x, u.y)) {
    const int extra = rollDice(kWebSleepDice, kWebSleepFaces, 0, rng);
    u.asleep = true;
    u.sleepTurns += extra;
  }
  if (u.asleep) {
    u.sleepTurns = std::max(0, u.sleepTurns - 1);
    u.asleep = u.sleepTurns > 0;
    u.moved = true, u.acted = true;
    r.kind = TurnStart::Kind::Lost;
    r.tip = pick(" está adormecido(a) — perde o turno.", " is asleep and loses the turn.");
    return r;
  }
  if (u.fearTurns > 0) {
    u.fearTurns = std::max(0, u.fearTurns - 1);
    std::vector<size_t> threats;
    int source = -1;
    for (size_t i = 0; i < b.units().size(); ++i)
      if (b.units()[i].id == u.fearSourceId) source = static_cast<int>(i);
    if (source >= 0) threats.push_back(static_cast<size_t>(source));
    else
      for (size_t i = 0; i < b.units().size(); ++i)
        if (b.units()[i].alive && b.units()[i].side != u.side && b.units()[i].side != "neutral") threats.push_back(i);
    b.setTurnRestrained(b.isWebCell(u.x, u.y) && !b.shielded(u));
    const std::vector<ReachCell> reach = b.reachable(unit, true);
    auto distance = [&](BattleHex c) {
      if (threats.empty()) return 0;
      int best = 1 << 30;
      for (size_t t : threats) best = std::min(best, hexDist(c, {b.units()[t].x, b.units()[t].y}));
      return best;
    };
    BattleHex destination{u.x, u.y};
    for (const ReachCell& c : reach)
      if (distance({c.x, c.y}) > distance(destination)) destination = {c.x, c.y};
    if (!(destination.x == u.x && destination.y == u.y)) {
      std::vector<BattleHex> path = b.findPath(unit, destination, true);
      if (path.size() > 1) r.fleePath = std::move(path);
    }
    u.moved = true, u.acted = true;
    r.kind = TurnStart::Kind::Fled;
    r.tip = pick(" foge de medo e não pode atacar.", " flees in fear and cannot attack.");
    return r;
  }
  b.setTurnRestrained(b.isWebCell(u.x, u.y) && !b.shielded(u));
  return r;
}

static std::optional<AiCast> planEnemyCastRaw(Battle& b, size_t unit);

std::optional<AiCast> planEnemyCast(Battle& b, size_t unit) {
  std::optional<AiCast> cast = planEnemyCastRaw(b, unit);
  // Action Points: the walk there and the cast must both be paid from its reserve; a plan it cannot pay for gives its uses back
  // and the enemy falls back to its weapon (planEnemy, which pays the same way). The AI never casts for free.
  if (cast && !b.roaming()) {
    const BattleUnit& caster = b.units()[unit];
    int walkAp = 0;
    if (cast->path.size() > 1)
      for (const ReachCell& c : b.reachable(unit, false))
        if (c.x == cast->path.back().x && c.y == cast->path.back().y) walkAp = c.ap;
    if (walkAp + apStepsCost(b, unit, cast->steps) > caster.ap) {
      for (const BattleStep& s : cast->steps) {
        BattleUnit& w = b.units()[unit];
        if (s.kind == "frost") w.frostCharges += 1;
        else if (s.kind == "shock") w.shockCharges += 1;
        else if (s.kind == "fantomForce") w.fantomForceCharges += 1;
        else if (s.kind == "spectralBolt") w.spectralCharges += 1;
        else if (s.kind == "acidArrow" && w.acidArrowCharges) *w.acidArrowCharges += 1;
        else if (s.kind == "ignite" && w.igniteCharges) *w.igniteCharges += 1;
        else if (s.kind == "blaze") { if (w.blazeCharges) *w.blazeCharges += 1; }
        else if (const int tier = unitTierOf(w, s.kind); tier > 0) w.spells[tier - 1] += 1;
      }
      return std::nullopt;
    }
  }
  // A Globo de Invulnerabilidade: the AI never spends a spell whose every target it shields (the use is spent by the plan: it is given
  // back, and the enemy swings its weapon instead).
  if (!cast || b.globes().empty()) return cast;
  const BattleUnit& u = b.units()[unit];
  BattleUnit at = u;  // where it casts from, after its walk
  if (!cast->path.empty()) at.x = cast->path.back().x, at.y = cast->path.back().y;
  bool anyTarget = false, anyLands = false;
  for (const BattleStep& s : cast->steps) {
    if (s.type != BattleStep::Type::Spell || weaponAbility(s.kind) || arrowKind(s.kind)) return cast;
    for (size_t id : s.ids) {
      anyTarget = true;
      if (!globeBlocksHit(b, at, s.kind, b.units()[id])) anyLands = true;
    }
  }
  if (!anyTarget || anyLands) return cast;
  for (const BattleStep& s : cast->steps) {
    BattleUnit& w = b.units()[unit];
    if (s.kind == "frost") w.frostCharges += 1;  // an enemy's Frost runs on its own charges (spendTier)
    else if (s.kind == "shock") w.shockCharges += 1;
    else if (s.kind == "fantomForce") w.fantomForceCharges += 1;
    else if (s.kind == "spectralBolt") w.spectralCharges += 1;
    else if (s.kind == "acidArrow" && w.acidArrowCharges) *w.acidArrowCharges += 1;
    else if (s.kind == "ignite" && w.igniteCharges) *w.igniteCharges += 1;
    else if (s.kind == "blaze") { if (w.blazeCharges) *w.blazeCharges += 1; }
    else if (const int tier = unitTierOf(w, s.kind); tier > 0) w.spells[tier - 1] += 1;
  }
  return std::nullopt;
}

static std::optional<AiCast> planEnemyCastRaw(Battle& b, size_t unit) {
  BattleUnit& u = b.units()[unit];
  if (!u.alive || u.side != "enemy") return std::nullopt;
  if (u.cond.silenceTurns > 0) return std::nullopt;  // Silêncio Profano: it swings its weapon instead
  // Action Points: it casts only from a hex it can still pay a cast from after the walk there (the cheapest cast the rules
  // price; the real cast's cost is checked once the plan is made, planEnemyCast)
  std::vector<ReachCell> reach = b.reachable(unit, true);
  if (!b.roaming()) {
    // the cheapest of its own casts (apCost: its attack cost and its tiers)
    int cheapest = u.spellList.empty() ? apCost(b, u, ApAction::cast(std::string())) : std::numeric_limits<int>::max();
    for (const std::string& kind : u.spellList) cheapest = std::min(cheapest, apCost(b, u, ApAction::cast(kind)));
    std::erase_if(reach, [&](const ReachCell& c) { return u.ap - c.ap < cheapest; });
  }
  // Every hero standing, the enmity target first; enmity weighs the choice (enmityBonus), it never hides a foe in range.
  const std::vector<size_t> heroes = b.aiTargets(unit);
  auto score = [&](size_t h) {
    const BattleUnit& f = b.units()[h];
    return static_cast<int>((f.maxHp - f.hp) * 3 + (f.hp <= 8 ? 20 : 0) + b.enmityBonus(unit, h));
  };
  struct Pick {
    size_t foe = 0;
    BattleHex from;
    int score = 0;
  };
  // The best foe from any reachable hex within `range` (and a clear bolt when asked), first best kept.
  auto best = [&](int range, bool bolt) {
    std::optional<Pick> p;
    for (const ReachCell& c : reach)
      for (size_t h : heroes) {
        const BattleUnit& f = b.units()[h];
        if (hexDist({c.x, c.y}, {f.x, f.y}) > range) continue;
        if (bolt && !clearShot(b, {c.x, c.y}, {f.x, f.y}, false)) continue;
        const int sc = score(h);
        if (!p || sc > p->score) p = Pick{h, {c.x, c.y}, sc};
      }
    return p;
  };
  auto walkTo = [&](BattleHex from) {
    std::vector<BattleHex> path;
    if (from.x != u.x || from.y != u.y) path = b.findPath(unit, from, true);
    return path;
  };
  auto single = [&](const Pick& p, const char* kind, int dice, int faces, int bonus, double mul, std::optional<BattleUnit::Echo> echo) {
    AiCast cast;
    cast.path = walkTo(p.from);
    BattleStep s;
    s.att = unit, s.kind = kind;
    const BattleUnit& f = b.units()[p.foe];
    s.tiles = {{f.x, f.y}}, s.ids = {p.foe};
    s.dice = dice, s.faces = faces, s.bonus = bonus, s.spellMul = mul, s.echo = echo;
    cast.steps.push_back(s);
    return cast;
  };
  // tryAiShock
  auto shock = [&]() -> std::optional<AiCast> {
    if (u.shockCharges <= 0) return std::nullopt;
    const std::optional<Pick> p = best(kShockRange, false);
    if (!p) return std::nullopt;
    u.shockCharges -= 1;
    return single(*p, "shock", kShockDice, kShockFaces, kShockBonus, kShockMul, kShockEcho);
  };
  const std::string& c = u.classId;
  // The Ox spends its three tier-1 charges on Investida Touro (runAiFor's first branch): the nearest body of a foe it can charge.
  if (c == "bigBlueCalf" && !u.acted && tierRemaining(u, "bullRush") > 0) {
    struct Target {
      size_t foe;
      BattleHex cell;
    };
    std::vector<Target> targets;
    for (size_t h : heroes)
      for (const BattleHex& cell : Battle::footprint(b.units()[h], b.units()[h].x, b.units()[h].y)) targets.push_back({h, cell});
    std::stable_sort(targets.begin(), targets.end(), [&](const Target& p, const Target& q) {
      const int dp = hexDist({u.x, u.y}, p.cell), dq = hexDist({u.x, u.y}, q.cell);
      return dp != dq ? dp < dq : b.units()[p.foe].hp < b.units()[q.foe].hp;
    });
    for (const Target& t : targets)
      if (bullRushCharge(b, unit, t.cell)) {
        AiCast cast;
        if (std::optional<std::vector<BattleStep>> steps = castE2(b, unit, "bullRush", {t.cell}, nullptr, false)) {
          cast.steps = std::move(*steps);
          return cast;
        }
        break;
      }
  }
  // The Black Cultist (the user, 2026-11-10) is the Cultista Ancestral's twin: its spells, its Frost, its choices.
  const bool ancestralCultist = c == "cultistV2" || c == "blackCultist";
  const bool cultist = c == "cultist" || ancestralCultist || c == "emberedWraith" || c == "swampBlueCalf";
  const bool acidLeft = u.acidArrowCharges && *u.acidArrowCharges > 0;
  // Ours: a level-15 cultist's one Tempestade de Gelo (Battle.cpp gives it the use). Laid where it covers the most heroes and
  // none of its own side (the field hurts whoever starts a turn in it), from a hex it can reach with a clear shot.
  if ((c == "cultist" || ancestralCultist) && u.spells[3] > 0 && u.level >= 8) {
    struct StormPick {
      BattleHex at, from;
      int score = 0;
    };
    std::optional<StormPick> p;
    std::vector<BattleHex> centres;
    for (size_t h : heroes)
      for (const BattleHex& t : hexAreaTiles(b, {b.units()[h].x, b.units()[h].y}, 1))
        if (std::none_of(centres.begin(), centres.end(), [&](const BattleHex& q) { return q == t; })) centres.push_back(t);
    for (const BattleHex& at : centres) {
      const std::vector<BattleHex> area = iceStormAreaTiles(b, at, u.level);
      auto inside = [&](const BattleUnit& v) { return std::any_of(area.begin(), area.end(), [&](const BattleHex& q) { return occupies(v, q.x, q.y); }); };
      int hits = 0, sc = 0;
      bool ownSide = false;
      for (size_t i = 0; i < b.units().size(); ++i) {
        const BattleUnit& v = b.units()[i];
        if (!v.alive || !inside(v)) continue;
        if (v.side == "player") ++hits, sc += 10 + (v.maxHp - v.hp);
        else if (v.side == u.side) ownSide = true;
      }
      if (hits == 0 || ownSide || (p && sc <= p->score)) continue;
      for (const ReachCell& cell : reach)
        if (hexDist({cell.x, cell.y}, at) <= grownReach("iceStorm", iceStormPower(u.level).range, u.level) && clearShot(b, {cell.x, cell.y}, at, false)) {
          p = StormPick{at, {cell.x, cell.y}, sc};
          break;
        }
    }
    if (p) {
      AiCast cast;
      cast.path = walkTo(p->from);
      if (std::optional<std::vector<BattleStep>> steps = castE2(b, unit, "iceStorm", {p->at}, nullptr, false)) {
        cast.steps = std::move(*steps);
        return cast;
      }
    }
  }
  if (cultist && (u.spells[0] > 0 || u.spells[1] > 0 || u.shockCharges > 0 || u.fantomForceCharges > 0 || acidLeft)) {
    if (u.spells[1] > 0)
      if (const std::optional<Pick> p = best(grownReach("lightning", kLightningRange, u.level), false)) {
        spendTier(u, "lightning");
        return single(*p, "lightning", lightningDice(u.level), kLightningFaces, kLightningBonus, lightningMul(u.level), kLightningEcho);
      }
    // the White Cultist's own Flechas Ácidas (Battle.cpp gives it the two): after the Relâmpago, before the rest
    if (acidLeft)
      if (const std::optional<Pick> p = best(grownReach("acidArrow", kAcidArrowRange, u.level), true)) {
        AiCast cast;
        cast.path = walkTo(p->from);
        const BattleUnit& f = b.units()[p->foe];
        if (std::optional<std::vector<BattleStep>> steps = castE2(b, unit, "acidArrow", {BattleHex{f.x, f.y}}, nullptr, false)) {
          cast.steps = std::move(*steps);
          return cast;
        }
      }
    if (u.fantomForceCharges > 0)
      if (const std::optional<Pick> p = best(grownReach("phantasmalForce", kFantomForceRange, u.level), true)) {
        u.fantomForceCharges = std::max(0, u.fantomForceCharges - 1);
        return single(*p, "fantomForce", u.fantomDice, u.fantomFaces, 0, 1, std::nullopt);
      }
    if (std::optional<AiCast> s = shock()) return s;
    if (u.spells[0] > 0)
      if (const std::optional<Pick> p = best(grownReach("magicMissile", kMissileRange, u.level), true)) {
        spendTier(u, "magicMissile");
        return single(*p, "magicMissile", kMissileDice, kMissileFaces, kMissileBonus, missileMul(u.level), std::nullopt);
      }
  }
  // Frost: the close-range fallback, from where it stands, along the line through each hero.
  if (ancestralCultist && u.frostCharges > 0) {
    std::optional<std::pair<BattleHex, int>> bestFrost;  // target, score
    for (size_t h : heroes) {
      const BattleUnit& f = b.units()[h];
      const std::vector<BattleHex> cells = frostTiles(b, {u.x, u.y}, {f.x, f.y}, u.level);
      auto on = [&](const BattleUnit& v) { return std::any_of(cells.begin(), cells.end(), [&](const BattleHex& p) { return occupies(v, p.x, p.y); }); };
      int hits = 0, allies = 0;
      for (size_t g : heroes) hits += on(b.units()[g]) ? 1 : 0;
      if (!hits) continue;
      for (size_t i = 0; i < b.units().size(); ++i) {
        const BattleUnit& v = b.units()[i];
        if (v.alive && v.side == u.side && i != unit && on(v)) ++allies;
      }
      const int sc = hits * 10 - allies * 12;
      if (!bestFrost || sc > bestFrost->second) bestFrost = std::pair{BattleHex{f.x, f.y}, sc};
    }
    if (bestFrost && bestFrost->second > 0) {
      const std::vector<BattleHex> cells = frostTiles(b, {u.x, u.y}, bestFrost->first, u.level);
      if (!cells.empty()) {
        AiCast cast;
        BattleStep s;
        s.att = unit, s.kind = "frost";
        for (size_t i = 0; i < b.units().size(); ++i) {
          const BattleUnit& t = b.units()[i];
          if (!t.alive || i == unit) continue;
          if (std::any_of(cells.begin(), cells.end(), [&](const BattleHex& p) { return occupies(t, p.x, p.y); })) s.ids.push_back(i);
        }
        const FrostPower fp = frostPower(u.level);
        spendTier(u, "frost");
        s.tiles = cells;
        s.dice = fp.dice, s.faces = fp.faces, s.bonus = 0, s.spellMul = fp.mul;
        cast.steps.push_back(s);
        return cast;
      }
    }
  }
  // tryAiMinorVenom (the Undead Ox, the plague cattle): Veneno Menor on the splash that reaches the most foes
  auto bestSplash = [&](const BoltData& d, const char* kind, bool bolt = true) {
    struct SplashPick {
      BattleHex at, from;
      int score = 0;
    };
    std::optional<SplashPick> p;
    for (const ReachCell& cell : reach)
      for (size_t h : heroes) {
        const BattleUnit& f = b.units()[h];
        if (hexDist({cell.x, cell.y}, {f.x, f.y}) > grownReach(kind, d.range, u.level)) continue;
        if (bolt && !clearShot(b, {cell.x, cell.y}, {f.x, f.y}, false)) continue;
        int hits = 0, sc = 0;
        for (const BattleHex& t : areaTiles(b, {f.x, f.y}, areaRadius(kind, d.size, u.level)))
          for (size_t g : heroes) {
            const BattleUnit& hit = b.units()[g];
            if (hit.x != t.x || hit.y != t.y) continue;
            ++hits;
            sc += (hit.maxHp - hit.hp) + (hit.hp <= 8 ? 15 : 0);
            break;
          }
        if (hits == 0) continue;
        sc += hits * 10;
        if (!p || sc > p->score) p = SplashPick{{f.x, f.y}, {cell.x, cell.y}, sc};
      }
    return p;
  };
  if ((c == "apparition" || c == "emberedWraith" || c == "undeadOx") && u.spectralCharges > 0)
    if (const auto p = bestSplash(BoltData{0, kSpectralRange, 0, 0, 0, 0, 0, 0, 1.0, 1.0}, "spectralBolt")) {
      AiCast cast;
      cast.path = walkTo(p->from);
      if (std::optional<std::vector<BattleStep>> steps = castE2(b, unit, "spectralBolt", {p->at}, nullptr, false)) {
        cast.steps = std::move(*steps);
        return cast;
      }
    }
  if (c == "sahagin" && tierRemaining(u, "waterJet") > 0)
    if (const auto p = bestSplash(BoltData{0, kWaterJetRange, 0, 0, 0, 0, 0, 0, 1.0, 1.0}, "waterJet")) {
      AiCast cast;
      cast.path = walkTo(p->from);
      if (std::optional<std::vector<BattleStep>> steps = castE2(b, unit, "waterJet", {p->at}, nullptr, false)) {
        cast.steps = std::move(*steps);
        return cast;
      }
    }
  if ((c == "undeadOx" || c == "plagueBearingCattle") && tierRemaining(u, "minorVenom") > 0)
    if (const auto p = bestSplash(kMinorVenom, "minorVenom")) {
      AiCast cast;
      cast.path = walkTo(p->from);
      if (std::optional<std::vector<BattleStep>> steps = castE2(b, unit, "minorVenom", {p->at}, nullptr, false)) {
        cast.steps = std::move(*steps);
        return cast;
      }
    }
  // Névoa Ácida: the centre (a hex of a foe's body) whose cloud catches the most foes, at least `minFoes`, weighted by their wounds,
  // from a hex of the caster's reach with a line of fire to it
  auto cloudCast = [&](int minFoes) -> std::optional<AiCast> {
    struct CloudPick { BattleHex at, from; int score = 0; };
    std::optional<CloudPick> bestCloud;
    std::vector<BattleHex> centres;
    for (size_t h : heroes)
      for (const BattleHex& cell : Battle::footprint(b.units()[h], b.units()[h].x, b.units()[h].y))
        if (std::find(centres.begin(), centres.end(), cell) == centres.end()) centres.push_back(cell);
    for (const BattleHex& at : centres) {
      const std::vector<BattleHex> area = iceStormAreaTiles(b, at, u.level);
      int cloudScore = 0, caught = 0;
      for (size_t h : heroes) {
        const BattleUnit& hero = b.units()[h];
        const std::vector<BattleHex> footprint = Battle::footprint(hero, hero.x, hero.y);
        if (std::any_of(area.begin(), area.end(), [&](const BattleHex& cell) {
              return std::find(footprint.begin(), footprint.end(), cell) != footprint.end();
            })) cloudScore += 10 + hero.maxHp - hero.hp, ++caught;
      }
      if (caught < minFoes || cloudScore == 0 || (bestCloud && cloudScore <= bestCloud->score)) continue;
      for (const ReachCell& from : reach)
        if (hexDist({from.x, from.y}, at) <= grownReach("acidCloud", iceStormPower(u.level).range, u.level) &&
            clearShot(b, {from.x, from.y}, at, false)) {
          bestCloud = CloudPick{at, {from.x, from.y}, cloudScore};
          break;
        }
    }
    if (!bestCloud) return std::nullopt;
    AiCast cast;
    cast.path = walkTo(bestCloud->from);
    std::optional<std::vector<BattleStep>> steps = castE2(b, unit, "acidCloud", {bestCloud->at}, nullptr, false);
    if (!steps) return std::nullopt;
    cast.steps = std::move(*steps);
    return cast;
  };
  // The Corrosive Slime (Small: two Flechas Ácidas and one Névoa Ácida a fight; Large: three and two; the user, 2026-10-22): the
  // cloud when it catches two foes or more, else an arrow at the best foe in reach, else the cloud on one; with nothing left it lashes.
  // Slime36 / Slime64 are the Small Slime cut to 36 / 64 frames an animation (a test of the art): the same creature.
  if (c == "corrosiveSlime" || c == "corrosiveSlimeLarge" || c == "corrosiveSlime36" || c == "corrosiveSlime64") {
    if (tierRemaining(u, "acidCloud") > 0)
      if (std::optional<AiCast> cc = cloudCast(2)) return cc;
    if (tierRemaining(u, "acidArrow") > 0)
      if (const auto p = bestSplash(BoltData{0, kAcidArrowRange, 0, 0, 0, 0, 0, 0, 1.0, 1.0}, "acidArrow")) {
        AiCast cast;
        cast.path = walkTo(p->from);
        if (std::optional<std::vector<BattleStep>> steps = castE2(b, unit, "acidArrow", {p->at}, nullptr, false)) {
          cast.steps = std::move(*steps);
          return cast;
        }
      }
    if (tierRemaining(u, "acidCloud") > 0)
      if (std::optional<AiCast> cc = cloudCast(1)) return cc;
  }
  // The swipe all round the body (the Carnivorous Plant's tendrils; the BirolhoLegs' hands, the user, 2026-11-19: "an AOE that hits everyone
  // directly on a hex near him"): the ring of hexes around the body (not the rows more than 2 above it), taken from the reach hex where it
  // strikes the most foes, two or more; one step, "tendrilSwipe", whose pose the sprite sheet picks (the plant's attack, the Birolho's attack2).
  auto ringSwipe = [&]() -> std::optional<AiCast> {
    struct Swipe {
      std::vector<BattleHex> tiles;
      std::vector<size_t> ids;
      BattleHex from;
      int score = 0;
    };
    std::optional<Swipe> swipe;
    for (const ReachCell& cell : reach) {
      const std::vector<BattleHex> body = Battle::footprint(u, cell.x, cell.y);
      Swipe s;
      s.from = {cell.x, cell.y};
      for (const BattleHex& bh : body)
        for (const BattleHex& p : Battle::neighbors(bh.x, bh.y)) {
          if (p.y < cell.y - 2 || !b.inBounds(p.x, p.y) || std::find(body.begin(), body.end(), p) != body.end()) continue;
          if (std::find(s.tiles.begin(), s.tiles.end(), p) == s.tiles.end()) s.tiles.push_back(p);
        }
      for (const BattleHex& t : s.tiles) {
        const int who = firstAt(b, t);
        if (who < 0) continue;
        const BattleUnit& v = b.units()[static_cast<size_t>(who)];
        if (static_cast<size_t>(who) == unit || v.side == u.side || std::find(s.ids.begin(), s.ids.end(), static_cast<size_t>(who)) != s.ids.end()) continue;
        s.ids.push_back(static_cast<size_t>(who));
        s.score += 10 + (v.maxHp - v.hp) * 3 + (v.hp <= 8 ? 20 : 0);
      }
      if (s.ids.size() < 2) continue;
      if (!swipe || s.score > swipe->score) swipe = std::move(s);
    }
    if (!swipe) return std::nullopt;
    AiCast cast;
    cast.path = walkTo(swipe->from);
    BattleStep s;
    s.att = unit, s.kind = "tendrilSwipe", s.tiles = swipe->tiles, s.ids = swipe->ids;
    cast.steps.push_back(s);
    return cast;
  };
  const bool birolho = c == "birolho" || c == "birolho2" || c == "birolho3" || c == "birolhoLegs" || c == "birolhoLegs2";
  // The BirolhoLegs opens with his hands whenever two foes or more stand round him (his ATT 2), before any spell.
  if (c == "birolhoLegs")
    if (std::optional<AiCast> sw = ringSwipe()) return sw;
  // Birolho: Relampago outranks Veneno Caustico outranks Choque outranks Missil Magico. (Ember tests its tier-4 uses and spends
  // the venom's own tier 5: kept as it is.)
  if (birolho && (u.spells[0] > 0 || u.spells[1] > 0 || u.spells[3] > 0 || u.shockCharges > 0 || tierRemaining(u, "acidCloud") > 0)) {
    if (u.spells[1] > 0)
      if (const std::optional<Pick> p = best(grownReach("lightning", kLightningRange, u.level), false)) {
        spendTier(u, "lightning");
        return single(*p, "lightning", lightningDice(u.level), kLightningFaces, kLightningBonus, lightningMul(u.level), kLightningEcho);
      }
    if (u.spells[3] > 0)
      if (const auto p = bestSplash(kCausticVenom, "causticVenom")) {
        AiCast cast;
        cast.path = walkTo(p->from);
        if (std::optional<std::vector<BattleStep>> steps = castE2(b, unit, "causticVenom", {p->at}, nullptr, false)) {
          cast.steps = std::move(*steps);
          return cast;
        }
      }
    if (tierRemaining(u, "acidCloud") > 0)
      if (std::optional<AiCast> cc = cloudCast(1)) return cc;
    if (std::optional<AiCast> s = shock()) return s;
    if (u.spells[0] > 0)
      if (const std::optional<Pick> p = best(grownReach("magicMissile", kMissileRange, u.level), true)) {
        spendTier(u, "magicMissile");
        return single(*p, "magicMissile", kMissileDice, kMissileFaces, kMissileBonus, missileMul(u.level), std::nullopt);
      }
  }
  // Mãos Flamejantes from the best hex of its reach: the cone that burns the most foes, never aimed where it would also burn one of
  // its own (Rocco The Bird's Burning Beak, the fire casters below).
  auto burningCone = [&]() -> std::optional<AiCast> {
    const ConeP power = burningHandsPower(u.level);
    struct ConePick {
      std::vector<BattleHex> tiles;
      std::vector<size_t> ids;
      BattleHex from;
      int score = 0;
    };
    std::optional<ConePick> cone;
    for (const ReachCell& cell : reach)
      for (const CubeI& dir : kCubeDirs) {
        const std::vector<BattleHex> tiles = coneSector(b, {cell.x, cell.y}, dir, power.radius);
        std::vector<size_t> ids;
        int sc = 0;
        bool burnsAlly = false;
        for (const BattleHex& t : tiles) {
          const int who = firstAt(b, t);
          if (who < 0 || static_cast<size_t>(who) == unit || std::find(ids.begin(), ids.end(), static_cast<size_t>(who)) != ids.end()) continue;
          const BattleUnit& v = b.units()[static_cast<size_t>(who)];
          if (v.side != "player") burnsAlly = true;
          ids.push_back(static_cast<size_t>(who));
          sc += 10 + (v.maxHp - v.hp) * 3 + (v.hp <= 8 ? 20 : 0);
        }
        if (burnsAlly || ids.empty()) continue;
        if (!cone || sc > cone->score) cone = ConePick{tiles, ids, {cell.x, cell.y}, sc};
      }
    if (!cone) return std::nullopt;
    AiCast cast;
    cast.path = walkTo(cone->from);
    spendTier(u, "burningHands");
    BattleStep s;
    s.att = unit, s.kind = "burningHands", s.tiles = cone->tiles, s.ids = cone->ids;
    s.dice = power.dice, s.faces = power.faces, s.bonus = 0, s.spellMul = power.mul;
    cast.steps.push_back(s);
    return cast;
  };
  // The best centre (a hex of a foe's body or one beside it) for a fire area of `radius` rings: the foes it catches weighted by their
  // wounds, at least `minFoes`, none of its own side when `burnsAll` (the Bola de Fogo burns everyone); from a hex of its reach within
  // `range` with a line of fire. Rocco's Ignites and the fire casters below.
  auto fireArea = [&](const std::string& kind, int range, int radius, bool burnsAll, int minFoes) -> std::optional<AiCast> {
    struct AreaPick {
      BattleHex at, from;
      int score = 0;
    };
    std::optional<AreaPick> pick;
    std::vector<BattleHex> centres;
    for (size_t h : heroes)
      for (const BattleHex& cell : Battle::footprint(b.units()[h], b.units()[h].x, b.units()[h].y)) {
        std::vector<BattleHex> around = Battle::neighbors(cell.x, cell.y);
        around.push_back(cell);
        for (const BattleHex& q : around)
          if (b.inBounds(q.x, q.y) && std::find(centres.begin(), centres.end(), q) == centres.end()) centres.push_back(q);
      }
    for (const BattleHex& at : centres) {
      const std::vector<BattleHex> tiles = areaTiles(b, at, radius);
      auto inside = [&](const BattleUnit& v) { return std::any_of(tiles.begin(), tiles.end(), [&](const BattleHex& q) { return occupies(v, q.x, q.y); }); };
      int caught = 0, sc = 0;
      bool own = false;
      for (size_t i = 0; i < b.units().size(); ++i) {
        const BattleUnit& v = b.units()[i];
        if (!v.alive || !inside(v)) continue;
        if (std::find(heroes.begin(), heroes.end(), i) != heroes.end()) ++caught, sc += 10 + (v.maxHp - v.hp) + (v.hp <= 8 ? 15 : 0);
        else if (v.side == u.side) own = true;
      }
      if (caught < minFoes || (burnsAll && own) || (pick && sc <= pick->score)) continue;
      for (const ReachCell& cell : reach)
        if (hexDist({cell.x, cell.y}, at) <= range && clearShot(b, {cell.x, cell.y}, at, false) &&
            (!burnsAll || std::none_of(tiles.begin(), tiles.end(), [&](const BattleHex& q) { return q.x == cell.x && q.y == cell.y; }))) {
          pick = AreaPick{at, {cell.x, cell.y}, sc};
          break;
        }
    }
    if (!pick) return std::nullopt;
    AiCast cast;
    cast.path = walkTo(pick->from);
    std::optional<std::vector<BattleStep>> steps =
        emberSpell(kind) ? castEmber(b, unit, kind, {pick->at}, nullptr) : castE2(b, unit, kind, {pick->at}, nullptr, false);  // (the enemies' Brasa: ours)
    if (!steps) return std::nullopt;
    cast.steps = std::move(*steps);
    return cast;
  };
  // Rocco The Bird: Burning Beak (Maos Flamejantes) outranks his two Ignites of his own (the user, 2026-11-17: "you can add 2X ignite to
  // Rocco too"; never his tier-2 uses) outranks Missil Magico outranks Choque.
  const bool roccoIgnite = c == "roccoTheBird" && u.igniteCharges && *u.igniteCharges > 0;
  if (c == "roccoTheBird" && (u.spells[0] > 0 || u.spells[1] > 0 || u.shockCharges > 0 || roccoIgnite)) {
    if (u.spells[1] > 0)
      if (std::optional<AiCast> cone = burningCone()) return cone;
    if (roccoIgnite)
      if (std::optional<AiCast> a = fireArea("ignite", grownReach("ignite", kIgniteRange, u.level), kIgniteRadius, false, 1)) return a;
    if (u.spells[0] > 0)
      if (const std::optional<Pick> p = best(grownReach("magicMissile", kMissileRange, u.level), true)) {
        spendTier(u, "magicMissile");
        return single(*p, "magicMissile", kMissileDice, kMissileFaces, kMissileBonus, missileMul(u.level), std::nullopt);
      }
    if (std::optional<AiCast> s = shock()) return s;
  }
  // The fire casters (the Ember Mushroom, the user 2026-11-17: "complete with fire magic"): any other enemy carrying Ignite, Bola de Fogo
  // or Mãos Flamejantes in its spell list. Bola de Fogo when its blast catches two foes or more and none of its own side, else Ignite
  // on two or more (radius 1, foes only), else the cone, else Ignite or Bola de Fogo on one; with none left it strikes with its blow.
  auto carries = [&](const char* k) { return std::find(u.spellList.begin(), u.spellList.end(), std::string(k)) != u.spellList.end(); };
  // Blaze (the monsters' tier-1 fire, 2026-11-28): one foe in reach and in sight, after the areas on two or more and the cone, before an
  // area on a lone foe (the DeepGround Beetle: one Ignite, two Blazes a fight).
  if (c != "roccoTheBird" && (carries("ignite") || carries("fireball") || carries("burningHands") || carries("blaze"))) {
    const bool fireball = carries("fireball") && tierRemaining(u, "fireball") > 0;
    const bool ignite = carries("ignite") && tierRemaining(u, "ignite") > 0;
    const bool blaze = carries("blaze") && tierRemaining(u, "blaze") > 0;
    const int fireballRange = grownReach("fireball", kFireballRange, u.level), fireballRadius = areaRadius("fireball", kFireballSize, u.level);
    const int igniteRange = grownReach("ignite", kIgniteRange, u.level);
    if (fireball)
      if (std::optional<AiCast> a = fireArea("fireball", fireballRange, fireballRadius, true, 2)) return a;
    if (ignite)
      if (std::optional<AiCast> a = fireArea("ignite", igniteRange, kIgniteRadius, false, 2)) return a;
    if (carries("burningHands") && tierRemaining(u, "burningHands") > 0)
      if (std::optional<AiCast> cone = burningCone()) return cone;
    if (blaze)
      if (const std::optional<Pick> p = best(kBlazeRange, true)) {
        spendTier(u, "blaze");
        return single(*p, "blaze", kBlazeDice, kBlazeFaces, kBlazeBonus, kBlazeMul, std::nullopt);
      }
    if (ignite)
      if (std::optional<AiCast> a = fireArea("ignite", igniteRange, kIgniteRadius, false, 1)) return a;
    if (fireball)
      if (std::optional<AiCast> a = fireArea("fireball", fireballRange, fireballRadius, true, 1)) return a;
  }
  // The ember casters (the user, 2026-11-27: the enemies' T3 / T6 / T9 of Brasa): any enemy carrying one in its spell list, from its uses
  // of that tier. The Cataclismo when it catches two foes or more, else the Estouro on two or more, else the Cataclismo or the Estouro
  // on one, else the Fagulha on the best foe in reach; with none left it strikes with its blow.
  // The water casters (the user, 2026-11-27: the enemies' own water spell): any enemy carrying the Gêiseres de Salmoura, from its tier-5
  // uses: on two foes or more, else on one.
  // ... and the ice casters: the Explosão Gélida, from its tier-4 uses, the same way.
  for (const char* own : {"brineGeysers", "frostNova"})
    if (carries(own) && tierRemaining(u, own) > 0) {
      const EmberNumbers n = emberNumbers(own, u.level);
      for (const int minFoes : {2, 1})
        if (std::optional<AiCast> a = fireArea(own, n.range, n.radius, false, minFoes)) return a;
    }
  if (carries("emberCataclysm") || carries("emberBurst") || carries("emberSpit")) {
    auto emberArea = [&](const char* kind, int minFoes) -> std::optional<AiCast> {
      if (!carries(kind) || tierRemaining(u, kind) <= 0) return std::nullopt;
      const EmberNumbers n = emberNumbers(kind, u.level);
      return fireArea(kind, n.range, n.radius, false, minFoes);
    };
    for (const int minFoes : {2, 1}) {
      if (std::optional<AiCast> a = emberArea("emberCataclysm", minFoes)) return a;
      if (std::optional<AiCast> a = emberArea("emberBurst", minFoes)) return a;
    }
    if (carries("emberSpit") && tierRemaining(u, "emberSpit") > 0)
      if (const std::optional<Pick> p = best(emberNumbers("emberSpit", u.level).range, true)) {
        AiCast cast;
        cast.path = walkTo(p->from);
        const BattleUnit& f = b.units()[p->foe];
        if (std::optional<std::vector<BattleStep>> steps = castEmber(b, unit, "emberSpit", {BattleHex{f.x, f.y}}, nullptr)) {
          cast.steps = std::move(*steps);
          return cast;
        }
      }
  }
  // The Carnivorous Plant (runAiFor): with more than one foe in reach of her tendril swipe she swipes them all; else Veneno Caustico (her
  // own tier 3), Sopro Venenoso (tier 1), Veneno Menor (tier 4). The Sapling has only its one Sopro Venenoso.
  if (c == "carnivorousPlant" || c == "sapling") {
    if (c == "carnivorousPlant") {
      if (std::optional<AiCast> sw = ringSwipe()) return sw;
      if (u.spells[2] > 0)
        if (const auto p = bestSplash(kCausticVenom, "causticVenom")) {
          std::array<int, 10> kept{};
          std::copy(std::begin(u.spells), std::end(u.spells), kept.begin());
          if (std::optional<std::vector<BattleStep>> steps = castE2(b, unit, "causticVenom", {p->at}, nullptr, false)) {
            std::copy(kept.begin(), kept.end(), std::begin(u.spells));  // she pays from her own tier 3 (Veneno Menor keeps the tier 4)
            u.spells[2] -= 1;
            AiCast cast;
            cast.path = walkTo(p->from);
            cast.steps = std::move(*steps);
            return cast;
          }
        }
    }
    if (u.spells[0] > 0) {
      // tryAiPlantPoisonBreath: the cone is never aimed where it would also hit one of her own
      const ConeP power = poisonBreathPower(u.level);
      struct ConePick {
        std::vector<BattleHex> tiles;
        std::vector<size_t> ids;
        BattleHex from;
        int score = 0;
      };
      std::optional<ConePick> cone;
      for (const ReachCell& cell : reach)
        for (const CubeI& dir : kCubeDirs) {
          const std::vector<BattleHex> tiles = coneSector(b, {cell.x, cell.y}, dir, power.radius);
          std::vector<size_t> ids;
          int sc = 0;
          bool hitsAlly = false;
          for (const BattleHex& t : tiles) {
            const int who = firstAt(b, t);
            if (who < 0 || static_cast<size_t>(who) == unit || std::find(ids.begin(), ids.end(), static_cast<size_t>(who)) != ids.end()) continue;
            const BattleUnit& v = b.units()[static_cast<size_t>(who)];
            if (v.side == u.side) hitsAlly = true;
            ids.push_back(static_cast<size_t>(who));
            sc += 10 + (v.maxHp - v.hp) * 3 + (v.hp <= 8 ? 20 : 0);
          }
          if (hitsAlly || ids.empty()) continue;
          if (!cone || sc > cone->score) cone = ConePick{tiles, ids, {cell.x, cell.y}, sc};
        }
      if (cone) {
        AiCast cast;
        cast.path = walkTo(cone->from);
        spendTier(u, "poisonBreath");
        BattleStep s;
        s.att = unit, s.kind = "poisonBreath", s.tiles = cone->tiles, s.ids = cone->ids;
        s.dice = power.dice, s.faces = power.faces, s.bonus = 0, s.spellMul = power.mul, s.poison = true;
        cast.steps.push_back(s);
        return cast;
      }
    }
    if (c == "carnivorousPlant" && tierRemaining(u, "minorVenom") > 0)
      if (const auto p = bestSplash(kMinorVenom, "minorVenom")) {
        AiCast cast;
        cast.path = walkTo(p->from);
        if (std::optional<std::vector<BattleStep>> steps = castE2(b, unit, "minorVenom", {p->at}, nullptr, false)) {
          cast.steps = std::move(*steps);
          return cast;
        }
      }
  }
  // Any other enemy mage still gets Choque.
  if (!cultist && !birolho && !ancestralCultist && u.shockCharges > 0)
    if (std::optional<AiCast> s = shock()) return s;
  // The Brigand Crossbowman: Tiro Multiplo (tier 3) from the spot that reaches the most foes, else Tiro Sangrento (tier 2).
  if (c == "brigandCrossbowman" && (u.spells[1] > 0 || u.spells[2] > 0)) {
    const bool multi = u.spells[2] > 0;
    const int range = grownReach(multi ? "multiShot" : "bloodyShot", multi ? kMultiShotRange : kBloodyShotRange, u.level);
    struct VolleyPick {
      BattleHex from;
      std::vector<size_t> foes;
      int score = 0;
    };
    std::optional<VolleyPick> pick;
    for (const ReachCell& cell : reach) {
      std::vector<std::pair<size_t, int>> ranked;
      for (size_t h : heroes) {
        const BattleUnit& f = b.units()[h];
        const int d = hexDist({cell.x, cell.y}, {f.x, f.y});
        if (d >= u.minRange && d <= range && clearShot(b, {cell.x, cell.y}, {f.x, f.y}, true)) ranked.emplace_back(h, score(h));
      }
      if (ranked.empty()) continue;
      std::stable_sort(ranked.begin(), ranked.end(), [](const auto& p, const auto& q) { return p.second > q.second; });
      int sc = 0;
      if (multi) for (const auto& r : ranked) sc += r.second + 10;
      else sc = ranked.front().second;
      if (!pick || sc > pick->score) {
        pick = VolleyPick{{cell.x, cell.y}, {}, sc};
        for (const auto& r : ranked) pick->foes.push_back(r.first);
      }
    }
    if (pick) {
      AiCast cast;
      cast.path = walkTo(pick->from);
      spendTier(u, multi ? "multiShot" : "bloodyShot");
      if (multi) {
        const DiceFaces power = multiShotPower(u.level);
        for (int i = 0; i < multiShotTargets(u.level); ++i) {
          const size_t foe = pick->foes[static_cast<size_t>(i) % pick->foes.size()];
          BattleStep s;
          s.att = unit, s.kind = "multiShot", s.tiles = {{b.units()[foe].x, b.units()[foe].y}}, s.ids = {foe};
          s.weaponBonusDice = power.dice, s.weaponBonusFaces = power.faces, s.weaponBonusBonus = 0;
          cast.steps.push_back(s);
        }
      } else {
        const size_t foe = pick->foes.front();
        BattleStep s;
        s.att = unit, s.kind = "bloodyShot", s.tiles = {{b.units()[foe].x, b.units()[foe].y}}, s.ids = {foe}, s.dmgMul = bloodyShotMul(u.level);
        cast.steps.push_back(s);
      }
      return cast;
    }
  }
  // Crossbowmen: Tiro Perfurante while banked, else Tiro Longo.
  if ((c == "brigand" || c == "baseCrossbowman") && (u.spells[0] > 0 || u.spells[1] > 0)) {
    const bool piercing = u.spells[1] > 0;
    std::optional<Pick> p;
    for (const ReachCell& cell : reach)
      for (size_t h : heroes) {
        const BattleUnit& f = b.units()[h];
        if (!piercing) {
          const int d = hexDist({cell.x, cell.y}, {f.x, f.y});
          if (d < u.minRange || d > grownReach("longShot", kLongShotRange, u.level)) continue;
          if (!clearShot(b, {cell.x, cell.y}, {f.x, f.y}, true)) continue;
        } else {
          const std::vector<BattleHex> line = piercingRay(b, {cell.x, cell.y}, {f.x, f.y});
          if (std::none_of(line.begin(), line.end(), [&](const BattleHex& q) { return q.x == f.x && q.y == f.y; })) continue;
        }
        const int sc = score(h);
        if (!p || sc > p->score) p = Pick{h, {cell.x, cell.y}, sc};
      }
    if (p) {
      AiCast cast;
      cast.path = walkTo(p->from);
      spendTier(u, piercing ? "piercing" : "longShot");
      BattleStep s;
      s.att = unit;
      const BattleUnit& f = b.units()[p->foe];
      if (!piercing) {
        const Dice power = longShotPower(u.level);
        s.kind = "longShot";
        s.tiles = {{f.x, f.y}}, s.ids = {p->foe};
        s.weaponBonusDice = power.dice, s.weaponBonusFaces = power.faces, s.weaponBonusBonus = spellGains("longShot", u.level).n('b');
      } else {
        // the line from where it will stand; the bodies on it as the board is now (it has not walked yet)
        const std::vector<BattleHex> line = piercingRay(b, p->from, {f.x, f.y});
        s.ids = unitsOnLine(b, unit, line);
        s.kind = "piercing";
        s.tiles = line;
        s.dmgMul = piercingMul(u.level);
      }
      cast.steps.push_back(s);
      return cast;
    }
  }
  return std::nullopt;
}

bool spellTargetsAlly(const std::string& kind) {
  if (kind == "swapPost" || kind == "placeSwap" || kind == "holyTouch" || kind == "bless" ||
      kind == "resurrection" || kind == "mirrorImage" || kind == "detonateSummon" ||
      kind == "cureDisease" || cureData(kind) != nullptr) {
    return true;
  }
  return false;
}

bool spellTargetsGroundOrFreeHex(const std::string& kind) {
  if (kind == "spearToss" || kind == "impaleDrag" || kind == "anchoredLight" ||
      kind == "webOfDreams" || archerVolley(kind) || kind == "fireball" ||
      kind == "iceStorm" || kind == "acidCloud" || kind == "eruption" ||
      summonSpec(kind) != nullptr) {
    return true;
  }
  return false;
}

SpellMovementPreview spellMovementPreview(const Battle& b, size_t caster, const std::string& kind, BattleHex cell) {
  SpellMovementPreview out;
  if (caster >= b.units().size()) return out;
  const BattleUnit& u = b.units()[caster];
  const BattleHex from{u.x, u.y};
  const int here = occAt(b, cell);

  if (kind == "poleVault") {
    if (const std::optional<BattleHex> landing = vaultLanding(b, caster, cell)) {
      out.valid = true;
      out.casterDestination = landing;
      out.targetDestination = cell;
      if (here >= 0) out.targetUnit = static_cast<size_t>(here);
      out.trajectory = {from, cell, *landing};
    }
  } else if (kind == "spearToss") {
    const EmberNumbers n = emberNumbers(kind, u.level);
    if (const std::optional<TossPlan> p = tossPlan(b, caster, cell, n)) {
      out.valid = true;
      out.targetUnit = p->foe;
      out.targetDestination = p->landing ? p->landing : (p->collide ? BattleHex{b.units()[*p->collide].x, b.units()[*p->collide].y} : cell);
      out.collidedUnit = p->collide;
      out.trajectory = p->tiles;
      out.casterDestination = from;
    }
  } else if (kind == "hookPull") {
    const EmberNumbers n = emberNumbers(kind, u.level);
    if (const std::optional<HookPlan> p = hookPlan(b, caster, cell, n)) {
      out.valid = true;
      out.targetUnit = p->foe;
      out.targetDestination = p->dest;
      out.trajectory = p->line;
      out.casterDestination = from;
    }
  } else if (kind == "swapPost" || kind == "placeSwap") {
    const EmberNumbers n = emberNumbers(kind, u.level);
    if (const int ally = swapAlly(b, caster, cell, n); ally >= 0) {
      out.valid = true;
      out.casterDestination = cell;
      out.targetDestination = from;
      out.targetUnit = static_cast<size_t>(ally);
      out.trajectory = {from, cell};
    }
  } else if (kind == "impaleDrag") {
    const EmberNumbers n = emberNumbers(kind, u.level);
    if (const std::optional<DragPlan> p = dragPlan(b, caster, cell, n)) {
      out.valid = true;
      out.casterDestination = p->casterTo;
      out.targetDestination = p->foeTo;
      out.targetUnit = p->foe;
      out.trajectory = p->tiles;
    }
  } else if (kind == "bullRush") {
    if (const std::optional<std::vector<RushLeg>> legs = bullRushCharge(b, caster, cell)) {
      if (!legs->empty()) {
        out.valid = true;
        const RushLeg& last = legs->back();
        out.casterDestination = last.path.empty() ? from : last.path.back();
        out.targetDestination = last.push.path.empty() ? cell : last.push.path.back();
        out.targetUnit = last.foe;
        for (const auto& leg : *legs) {
          out.trajectory.insert(out.trajectory.end(), leg.path.begin(), leg.path.end());
          out.trajectory.insert(out.trajectory.end(), leg.push.path.begin(), leg.push.path.end());
        }
      }
    }
  } else if (kind == "abyssalSwap") {
    if (here >= 0 && canAbyssalSwap(b, caster, static_cast<size_t>(here))) {
      out.valid = true;
      out.casterDestination = cell;
      out.targetDestination = from;
      out.targetUnit = static_cast<size_t>(here);
      out.trajectory = {from, cell};
    }
  } else if (kind == "leapingStrike") {
    if (here >= 0) {
      const EmberNumbers n = emberNumbers(kind, u.level);
      if (const std::optional<BattleHex> landing = leapLanding(b, caster, static_cast<size_t>(here), n.range)) {
        out.valid = true;
        out.casterDestination = landing;
        out.targetDestination = cell;
        out.targetUnit = static_cast<size_t>(here);
        out.trajectory = {from, *landing};
      }
    }
  } else if (kind == "drivingCut") {
    if (here >= 0 && targetable(b, here) && hexDist(from, cell) == 1) {
      const BattleHex past = hexBeyond(from, cell);
      out.valid = true;
      out.casterDestination = cell;
      out.targetDestination = past;
      out.targetUnit = static_cast<size_t>(here);
      out.trajectory = {from, cell, past};
    }
  } else if (kind == "rollingAdvance") {
    if (here >= 0 && targetable(b, here) && hexDist(from, cell) == 1) {
      const BattleHex f1 = hexBeyond(from, cell);
      const BattleHex f2 = hexBeyond(cell, f1);
      out.valid = true;
      out.casterDestination = cell;
      out.targetDestination = f2;
      out.targetUnit = static_cast<size_t>(here);
      out.trajectory = {from, cell, f1, f2};
    }
  } else if (kind == "shoulderSmash") {
    if (here >= 0 && targetable(b, here)) {
      if (const std::optional<BattleHex> m = shoulderMiddle(b, from, cell)) {
        const BattleHex past = hexBeyond(*m, cell);
        out.valid = true;
        out.casterDestination = *m;
        out.targetDestination = past;
        out.targetUnit = static_cast<size_t>(here);
        out.trajectory = {from, *m, cell, past};
      }
    }
  } else if (kind == "longStep" || kind == "partingCut" || kind == "passingStep") {
    if (hexDist(from, cell) == 1 && techniqueStandable(b, cell)) {
      out.valid = true;
      out.casterDestination = cell;
      out.trajectory = {from, cell};
    }
  } else if (kind == "lateralShift") {
    if (hexDist(from, cell) == 1 && techniqueStandable(b, cell)) {
      out.valid = true;
      out.targetDestination = cell;
      out.trajectory = {from, cell};
    }
  }
  return out;
}

std::string spellContextInstruction(const Battle& b, size_t caster, const std::string& kind, int stage, bool en) {
  if (stage < 0) {
    if (kind == "spearToss") return en ? "Confirm spear toss" : "Confirmar arremesso";
    if (kind == "hookPull") return en ? "Confirm hook pull" : "Confirmar puxão com gancho";
    if (kind == "poleVault") return en ? "Confirm pole vault (rear attack)" : "Confirmar salto de vara (golpe pelas costas)";
    if (kind == "swapPost" || kind == "placeSwap") return en ? "Confirm change of post" : "Confirmar troca de posto";
    if (kind == "impaleDrag") return en ? "Confirm impale and drag" : "Confirmar empalar e arrastar";
    if (kind == "sentinelVigil") return en ? "Confirm defensive stance" : "Confirmar postura defensiva";
    if (kind == "piercingThrust") return en ? "Confirm piercing thrust" : "Confirmar golpe perfurante";
    if (kind == "sweep") return en ? "Confirm sweeping attack around" : "Confirmar varredura ao redor";
    if (kind == "trip") return en ? "Confirm trip" : "Confirmar rasteira";
    if (kind == "disarm") return en ? "Confirm disarm" : "Confirmar desarmar";
    if (kind == "bullRush") return en ? "Confirm charge" : "Confirmar investida";
    if (kind == "leapingStrike") return en ? "Confirm leaping strike" : "Confirmar salto com golpe";
    if (kind == "twinResonance") return en ? "Confirm twin resonance" : "Confirmar ressonância gêmea";
    if (kind == "circleOfHealing") return en ? "Confirm circle of healing" : "Confirmar círculo de cura";
    if (kind == "resurrection") return en ? "Confirm resurrection" : "Confirmar ressurreição";
    if (spellTargetsAlly(kind)) return en ? "Confirm action on ally" : "Confirmar ação no aliado";
    if (spellAimsDirection(kind)) return en ? "Confirm directional attack" : "Confirmar ataque direcional";
    if (spellTargetsGroundOrFreeHex(kind)) return en ? "Confirm area cast" : "Confirmar conjuração na área";
    return en ? "Confirm action" : "Confirmar ação";
  }

  // Multi-stage abilities
  if (kind == "twinResonance") {
    if (stage == 1) return en ? "Select second linked enemy" : "Escolha o segundo inimigo ligado";
    return en ? "Select first enemy" : "Escolha o primeiro inimigo";
  }
  if (kind == "longstepSlash" || kind == "longStep" || kind == "flankStep") {
    if (stage == 1) return en ? "Select enemy to strike (or step hex)" : "Escolha o inimigo para golpear (ou o hex de avanço)";
    return en ? "Select adjacent free hex to step into (or click enemy directly)" : "Escolha o hex livre adjacente para avançar (ou clique direto no inimigo)";
  }
  if (kind == "partingCut") {
    if (stage == 1) return en ? "Select retreat hex" : "Escolha o hex de recuo";
    return en ? "Select adjacent enemy to strike" : "Escolha o inimigo adjacente para golpear";
  }
  if (kind == "passingStep") {
    if (stage == 1) return en ? "Select flanking hex" : "Escolha o hex de flanco";
    return en ? "Select adjacent enemy" : "Escolha o inimigo adjacente";
  }
  if (kind == "lateralShift") {
    if (stage == 1) return en ? "Select destination hex to shift enemy" : "Escolha o hex para onde deslocar o inimigo";
    return en ? "Select adjacent enemy" : "Escolha o inimigo adjacente";
  }
  if (caster < b.units().size()) {
    if (kind == "magicMissile" || kind == "magicMissileV2") {
      const int count = magicMissileCount(b.units()[caster].level);
      if (stage > 0) return en ? std::format("Select target for missile {} of {}", stage + 1, count) : std::format("Escolha o alvo do míssil {} de {}", stage + 1, count);
      return en ? std::format("Select target for missile 1 of {}", count) : std::format("Escolha o alvo do míssil 1 de {}", count);
    }
    if (kind == "wrathOfTheSkies") {
      const int count = emberNumbers(kind, b.units()[caster].level).count;
      if (stage > 0) return en ? std::format("Select target for bolt {} of {}", stage + 1, count) : std::format("Escolha o alvo do raio {} de {}", stage + 1, count);
      return en ? std::format("Select target for bolt 1 of {}", count) : std::format("Escolha o alvo do raio 1 de {}", count);
    }
    if (kind == "multiShot") {
      const int count = multiShotTargets(b.units()[caster].level);
      if (stage > 0) return en ? std::format("Select target for arrow {} of {}", stage + 1, count) : std::format("Escolha o alvo da flecha {} de {}", stage + 1, count);
      return en ? std::format("Select target for arrow 1 of {}", count) : std::format("Escolha o alvo da flecha 1 de {}", count);
    }
  }

  // Single-stage abilities
  if (kind == "spearToss") {
    return en ? "Select landing or collision hex" : "Escolha o hex de destino ou impacto";
  }
  if (kind == "hookPull") {
    return en ? "Select enemy to pull" : "Escolha o inimigo a puxar";
  }
  if (kind == "poleVault") {
    return en ? "Select adjacent enemy to vault over" : "Escolha o inimigo adjacente para saltar por cima";
  }
  if (kind == "swapPost" || kind == "placeSwap") {
    return en ? "Select ally to swap places" : "Escolha o aliado para trocar de lugar";
  }
  if (kind == "impaleDrag") {
    return en ? "Select enemy or straight line behind to drag" : "Escolha o inimigo ou a reta atrás dele para arrastar";
  }
  if (kind == "sentinelVigil") {
    return en ? "Confirm defensive stance" : "Confirmar postura defensiva";
  }
  if (kind == "piercingThrust") {
    return en ? "Select thrust direction in front" : "Escolha a reta na frente para o golpe perfurante";
  }
  if (kind == "sweep") {
    return en ? "Confirm sweeping attack around" : "Confirmar varredura ao redor";
  }
  if (kind == "trip" || kind == "disarm" || kind == "doubleStrike" || kind == "shieldBash" ||
      kind == "guardBreak" || kind == "holyStrike" || kind == "executionerStrike") {
    return en ? "Select enemy in weapon reach" : "Escolha o inimigo ao alcance da arma";
  }
  if (kind == "bullRush") {
    return en ? "Select enemy in line to charge" : "Escolha o inimigo em linha para a investida";
  }
  if (kind == "leapingStrike") {
    return en ? "Select enemy to leap strike" : "Escolha o inimigo para o salto de ataque";
  }
  if (cleaveLike(kind)) {
    return en ? "Choose attack direction for sweeping arc" : "Escolha a direção para o arco de ataque";
  }
  if (kind == "shoulderSmash") {
    return en ? "Select enemy 2 hexes away in straight line" : "Escolha o inimigo a 2 hexes em linha reta";
  }
  if (kind == "resurrection") {
    return en ? "Select adjacent fallen ally" : "Escolha o aliado caído adjacente";
  }
  if (kind == "circleOfHealing") {
    return en ? "Select center of healing circle" : "Escolha o centro do círculo de cura";
  }
  if (kind == "cureDisease") {
    return en ? "Select diseased or poisoned ally" : "Escolha o aliado doente ou envenenado";
  }
  if (cureData(kind) != nullptr || kind == "holyTouch") {
    return en ? "Select hurt ally to heal" : "Escolha o aliado ferido para curar";
  }
  if (spellTargetsAlly(kind)) {
    return en ? "Select target ally" : "Escolha o aliado alvo";
  }
  if (spellAimsDirection(kind)) {
    return en ? "Choose attack direction" : "Escolha a direção do ataque";
  }
  if (const SummonSpec* sp = summonSpec(kind)) {
    return en ? "Select free ground hex to summon" : "Escolha um hex livre no chão para invocar";
  }
  if (spellTargetsGroundOrFreeHex(kind)) {
    return en ? "Select target area" : "Escolha o ponto de impacto";
  }
  return en ? "Select target" : "Escolha o alvo";
}

bool spellHasValidTargets(const Battle& b, size_t caster, const std::string& kind) {
  if (caster >= b.units().size()) return false;
  const BattleUnit& u = b.units()[caster];
  if (!u.alive || spellPassive(kind)) return false;
  if (spellInstant(kind) || spellSelfArea(kind)) return true;

  if (kind == "spearToss") {
    const EmberNumbers n = emberNumbers(kind, u.level);
    for (const BattleHex& h : Battle::neighbors(u.x, u.y)) {
      const int foe = occAt(b, h);
      if (targetable(b, foe) && oneHex(b.units()[static_cast<size_t>(foe)])) {
        if (tossPlan(b, caster, h, n)) return true;
      }
    }
    return false;
  }
  if (kind == "impaleDrag") {
    const EmberNumbers n = emberNumbers(kind, u.level);
    for (const BattleHex& h : Battle::neighbors(u.x, u.y)) {
      const int foe = occAt(b, h);
      if (targetable(b, foe) && oneHex(b.units()[static_cast<size_t>(foe)])) {
        if (dragPlan(b, caster, h, n)) return true;
      }
    }
    return false;
  }
  if (kind == "poleVault") {
    for (const BattleHex& h : Battle::neighbors(u.x, u.y)) {
      if (vaultLanding(b, caster, h)) return true;
    }
    return false;
  }
  if (kind == "hookPull") {
    const EmberNumbers n = emberNumbers(kind, u.level);
    for (size_t i = 0; i < b.units().size(); ++i) {
      const BattleUnit& t = b.units()[i];
      if (!t.alive || t.side == u.side || t.hidden) continue;
      if (hookPlan(b, caster, {t.x, t.y}, n)) return true;
    }
    return false;
  }
  if (kind == "swapPost" || kind == "placeSwap") {
    const EmberNumbers n = emberNumbers(kind, u.level);
    for (size_t i = 0; i < b.units().size(); ++i) {
      const BattleUnit& a = b.units()[i];
      if (i == caster || !a.alive || a.side != u.side) continue;
      if (swapAlly(b, caster, {a.x, a.y}, n) >= 0) return true;
    }
    return false;
  }
  if (kind == "resurrection") {
    for (const BattleHex& h : Battle::neighbors(u.x, u.y)) {
      if (fallenAllyAt(b, caster, h) >= 0 && occAt(b, h) < 0) return true;
    }
    return false;
  }
  if (kind == "cureDisease") {
    const int reach = grownReach(kind, kCureDiseaseRange, u.level);
    for (size_t i = 0; i < b.units().size(); ++i) {
      const BattleUnit& a = b.units()[i];
      if (!a.alive || a.side != u.side) continue;
      if (hexDist({u.x, u.y}, {a.x, a.y}) <= reach && (a.diseased || a.poisoned)) return true;
    }
    return false;
  }
  if (const CureData* cure = cureData(kind)) {
    const int reach = grownReach(kind, cure->range, u.level);
    for (size_t i = 0; i < b.units().size(); ++i) {
      const BattleUnit& a = b.units()[i];
      if (!a.alive || a.side != u.side) continue;
      if (hexDist({u.x, u.y}, {a.x, a.y}) <= reach && (b.debugFreeCast() || a.hp < a.maxHp)) return true;
    }
    return false;
  }
  if (kind == "holyTouch") {
    for (size_t i = 0; i < b.units().size(); ++i) {
      const BattleUnit& a = b.units()[i];
      if (i == caster || !a.alive || a.side != u.side) continue;
      if (hexDist({u.x, u.y}, {a.x, a.y}) <= 1 && (b.debugFreeCast() || a.hp < a.maxHp)) return true;
    }
    return false;
  }
  if (kind == "detonateSummon") {
    return !summonsOf(b, caster).empty();
  }
  if (kind == "bullRush") {
    for (size_t i = 0; i < b.units().size(); ++i) {
      const BattleUnit& f = b.units()[i];
      if (!f.alive || f.side == u.side || f.hidden) continue;
      if (bullRushCharge(b, caster, {f.x, f.y})) return true;
    }
    return false;
  }
  if (kind == "leapingStrike") {
    const EmberNumbers n = emberNumbers(kind, u.level);
    for (size_t i = 0; i < b.units().size(); ++i) {
      const BattleUnit& f = b.units()[i];
      if (!f.alive || f.side == u.side || f.hidden) continue;
      if (leapLanding(b, caster, i, n.range)) return true;
    }
    return false;
  }
  if (const SummonSpec* sp = summonSpec(kind)) {
    const int reach = grownReach(kind, sp->range, u.level);
    for (int y = 0; y < b.rows(); ++y) {
      for (int x = 0; x < b.cols(); ++x) {
        if (hexDist({u.x, u.y}, {x, y}) <= reach && spellAimValid(b, caster, kind, {x, y})) return true;
      }
    }
    return false;
  }
  if (spellTargetsAlly(kind)) {
    for (size_t i = 0; i < b.units().size(); ++i) {
      const BattleUnit& a = b.units()[i];
      if (!a.alive || a.side != u.side) continue;
      if (spellAimValid(b, caster, kind, {a.x, a.y})) return true;
    }
    return false;
  }
  if (spellAimsDirection(kind) || spellTargetsGroundOrFreeHex(kind)) {
    return !spellZone(b, caster, kind).empty();
  }
  for (size_t i = 0; i < b.units().size(); ++i) {
    const BattleUnit& f = b.units()[i];
    if (!f.alive || f.side == u.side || f.hidden) continue;
    if (spellAimValid(b, caster, kind, {f.x, f.y})) return true;
  }
  return false;
}

}  // namespace ember
