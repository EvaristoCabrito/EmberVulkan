#pragma once

// Asset names of the cooked ground textures (Cooker ground), shared by the cooker and the runtime.
//   ground/proto/<surface>.tex         Ember's 9 procedural surfaces (BC7 sRGB, 256 px)
//   ground/plains049/<role>.tex        the plains049 surface's photo maps (color, normal, rough)
//   ground/layer/<key>/<role>.tex      each baked ground layer present in the set (color, normal, rough)
//   sky/moon/<phase>.tex               the moon's phase art (Ember's icons, BC7 sRGB with alpha, 256 px)
//   sky/andromeda/<file>.tex           star look 005's images (content/sky/andromeda: the galaxy's 4 tiles, the Milky Way, M33)
//   backdrop/<file>.tex                every painted map backdrop (public/game/map-backgrounds, BC7 sRGB)
// Roles: color = BC7 sRGB, normal = BC5 (X, Y of the stored normal), rough = BC7 linear (R used).

#include <string>
#include <string_view>

namespace ember {

inline std::string groundProtoAsset(std::string_view surface) { return "ground/proto/" + std::string(surface) + ".tex"; }
inline std::string groundPlains049Asset(std::string_view role) { return "ground/plains049/" + std::string(role) + ".tex"; }
inline std::string groundLayerAsset(std::string_view key, std::string_view role) {
  return "ground/layer/" + std::string(key) + "/" + std::string(role) + ".tex";
}

inline std::string backdropAsset(std::string_view file) { return "backdrop/" + std::string(file) + ".tex"; }
inline constexpr std::string_view kGroundElevationFamilies[] = {"plains", "woods", "cemetery-snow"};
inline std::string groundElevationAsset(std::string_view family) {
  return "ground/elevation/" + std::string(family) + "-v01.tex";
}
// EmberEngine's own painted backdrops (content/backdrops, the user's art; cooked beside Ember's): the file for a map's
// draft id, used in place of the scene's own; "" = none.
inline std::string emberBackdrop(std::string_view draftId) {
  static const std::pair<std::string_view, std::string_view> kOwn[] = {
      {"ashen-forest-crossing", "ashen-forest-bg-v03.jpg"}, {"estalagem", "inn-panorama-v01.jpg"},
      {"farol", "farol-panorama-v02-alpha.png"}};
  for (const auto& [id, file] : kOwn)
    if (draftId == id) return std::string(file);
  return {};
}
// EmberEngine's own ground tiles (content/ground, made from the user's art by tools/scripts/ground/make_tile.py): a map's
// grass and forest hexes wear its tile in place of the procedural surfaces, that map only (BoardData::load appends
// each as a ground layer, Board lays it). `tile` = world units per repeat.
// `map` = the set: a map id, or the name a draft picks with its "emberTiles" field (MapDraft::emberTiles). `terrain` = the
// terrain id whose hexes wear it; empty = the set's grass and forest surfaces.
// Never put a set on a map that already has its own ground (the user, 2026-10-20: O Vau's grass tile replaced the map's own
// grass and was removed; a new ground is only ever a new map version that picks it).
// The cemetery's set (cemiterio-v01): the user's six photos (Attachments/texturas/cemi01-06.jpg, 2026-10-20) cut by
// make_tile.py; each photo shows about 4 m of ground across its 1168 px, so its 784 px tile repeats every ~3.5-5 units.
struct EmberGroundTile {
  std::string_view map, terrain, key, file;
  float tile;
  bool overBaked = false;  // also over the terrain's baked art (by default a tile takes only the hexes the procedural surfaces had)
};
struct EmberGroundVariant {
  std::string_view terrain, key, file;
  int variant;
  float tile;
};
inline constexpr EmberGroundVariant kEmberGroundVariants[] = {
    // Map Editor's Planície 008/009: approved per-cell tile versions; the base green tile remains unchanged.
    {"plains", "ember-plains-grass-v1", "content/ground/plains-grass-ground-v01.png", 70, 4.0f},
    {"plains", "ember-plains-grass-v2-seamless", "content/ground/plains-grass-ground-v02-seamless.png", 71, 4.0f},
    {"plains", "ember-plains-grass-v3", "content/ground/plains-grass-ground-v03.png", 72, 4.0f},
    {"plains", "ember-plains-grass-v1-seamless", "content/ground/plains-grass-ground-v01-seamless.png", 73, 4.0f},
    {"plains", "ember-plains-grass-v3-seamless", "content/ground/plains-grass-ground-v03-seamless.png", 74, 4.0f},
    // A plank floor on stone cells (the Watchtower's barracks wing; the user, 2026-11-13: "if there is no tile you just need to build
    // it"): the Inn's worn planks. Still "nave" underneath, so the cell plays exactly like the stone around it.
    {"nave", "ember-torre-madeira-v01", "content/ground/inn-planks-037a-v01.png", 91, 4.0f},
};
inline constexpr EmberGroundTile kEmberGroundTiles[] = {
    {"ashen-straight-road-v01", "plains", "ember-ashen-straight-road-v01-plains", "content/backdrops/bosque-ground-v01.jpg", 16.0f, true},
    {"ashen-straight-road-v01", "woods", "ember-ashen-straight-road-v01-woods", "content/backdrops/bosque-ground-v01.jpg", 16.0f, true},
    {"ashen-straight-road-v01", "hill", "ember-ashen-straight-road-v01-hill", "content/backdrops/bosque-ground-v01.jpg", 16.0f, true},
    {"ashen-straight-road-v01", "ruins", "ember-ashen-straight-road-v01-road", "content/ground/ashen-crossing-cart-road-tile-v02.png", 4.0f, true},
    {"ashen-neutral-photo-v01", "plains", "ember-ashen-neutral-photo-v01-plains", "content/ground/ashen-photographic-white-ash-v01.png", 1.7f, true},
    {"ashen-neutral-photo-v01", "woods", "ember-ashen-neutral-photo-v01-woods", "content/ground/ashen-photographic-white-ash-v01.png", 1.7f, true},
    {"ashen-neutral-photo-v01", "hill", "ember-ashen-neutral-photo-v01-hill", "content/ground/ashen-photographic-white-ash-v01.png", 1.7f, true},
    {"ashen-white-v03", "plains", "ember-ashen-white-v03-plains", "content/ground/ashen-crossing-white-ash-world-v03.png", 176.0f, true},
    {"ashen-white-v03", "woods", "ember-ashen-white-v03-woods", "content/ground/ashen-crossing-white-ash-world-v03.png", 176.0f, true},
    {"ashen-white-v03", "hill", "ember-ashen-white-v03-hill", "content/ground/ashen-crossing-white-ash-world-v03.png", 176.0f, true},
    {"ashen-white-v03", "ruins", "ember-ashen-white-v03-ruins", "content/ground/ashen-crossing-white-ash-world-v03.png", 176.0f, true},
    // Ashen Crossing 004: new map-specific material; previous versions keep their existing ground.
    {"ashen-crossing004-pale-v02", "plains", "ember-ashen-crossing004-plains", "content/ground/ashen-crossing004-world-ground-v02.png", 176.0f, true},
    {"ashen-crossing004-pale-v02", "woods", "ember-ashen-crossing004-woods", "content/ground/ashen-crossing004-world-ground-v02.png", 176.0f, true},
    {"ashen-crossing004-pale-v02", "hill", "ember-ashen-crossing004-hill", "content/ground/ashen-crossing004-world-ground-v02.png", 176.0f, true},
    {"ashen-crossing004-pale-v02", "ruins", "ember-ashen-crossing004-ruins", "content/ground/ashen-crossing004-world-ground-v02.png", 176.0f, true},
    {"cemiterio-v01", "plains", "ember-cemiterio-relva-neve-v01", "content/ground/cemiterio-relva-neve-v01.png", 4.5f},  // cemi01: snow over dead grass
    {"cemiterio-v01", "snow", "ember-cemiterio-trilha-v01", "content/ground/cemiterio-trilha-v01.png", 5.0f},        // cemi02: trodden slush, the paths
    {"cemiterio-v01", "nave", "ember-cemiterio-lajes-v01", "content/ground/cemiterio-lajes-v01.png", 3.6f},          // cemi03: setts, frost in the joints
    {"cemiterio-v01", "ruins", "ember-cemiterio-entulho-v01", "content/ground/cemiterio-entulho-v01.png", 4.0f},     // cemi04: rubble
    {"cemiterio-v01", "woods", "ember-cemiterio-bosque-v01", "content/ground/cemiterio-bosque-v01.png", 4.5f},       // cemi05: leaf litter, snow
    {"cemiterio-v01", "hill", "ember-cemiterio-encosta-v01", "content/ground/cemiterio-encosta-v01.png", 4.5f},      // cemi06: stones, frosted grass
    // Cemetery overhaul 014: new winter ground materials, while earlier map versions keep cemiterio-v01.
    {"cemiterio-makeover-v01", "plains", "ember-cemiterio-relva-neve-v02", "content/ground/cemiterio-relva-neve-v02.png", 4.5f},
    {"cemiterio-makeover-v01", "snow", "ember-cemiterio-trilha-v01-overhaul", "content/ground/cemiterio-trilha-v01.png", 5.0f},
    {"cemiterio-makeover-v01", "nave", "ember-cemiterio-lajes-neve-v03", "content/ground/cemiterio-lajes-neve-v03.png", 3.6f},
    {"cemiterio-makeover-v01", "ruins", "ember-cemiterio-ruinas-alagadas-v01-outdoor", "content/ground/cemiterio-ruinas-alagadas-v01.png", 4.0f},
    {"cemiterio-makeover-v01", "woods", "ember-cemiterio-bosque-v01-overhaul", "content/ground/cemiterio-bosque-v01.png", 4.5f},
    {"cemiterio-makeover-v01", "hill", "ember-cemiterio-relva-neve-v02-hill", "content/ground/cemiterio-relva-neve-v02.png", 4.5f},
    // The ossuary, crypt galleries, and whispered crypts share a worn limestone floor.
    {"cemiterio-crypt-makeover-v01", "nave", "ember-cemiterio-ossuario-nave-v01", "content/ground/cemiterio-ossuario-piso-v01.png", 4.2f},
    {"cemiterio-crypt-makeover-v01", "ruins", "ember-cemiterio-ossuario-ruins-v01", "content/ground/cemiterio-ossuario-piso-v01.png", 4.2f},
    {"cemiterio-crypt-expanded-v01", "nave", "ember-forgotten-crypt-nave-v01", "content/backdrops/cemiterio-cripta-expanded-ground-v01.png", 4.6f, true},
    {"cemiterio-crypt-expanded-v01", "ruins", "ember-forgotten-crypt-ruins-v01", "content/ground/cemiterio-cripta-expanded-rubble-v01.png", 3.5f, true},
    {"cemiterio-crypt-expanded-v01", "column", "ember-forgotten-crypt-column-v01", "content/ground/cemiterio-cripta-expanded-rubble-v01.png", 3.5f, true},
    {"cemiterio-deep-vestibule-v01", "nave", "ember-deep-vestibule-floor-v01", "content/backdrops/cemiterio-deep-vestibule-floor-v01.png", 4.2f, true},
    {"cemiterio-deep-vestibule-v01", "ruins", "ember-deep-vestibule-slabs-v01", "content/ground/cemiterio-deep-vestibule-slabs-v01.png", 3.8f, true},
    {"cemiterio-deep-vestibule-v02", "nave", "ember-deep-vestibule-floor-v02", "content/backdrops/cemiterio-deep-vestibule-floor-v02.png", 4.2f, true},
    {"cemiterio-deep-vestibule-v02", "ruins", "ember-deep-vestibule-slabs-v02", "content/ground/cemiterio-deep-vestibule-slabs-v02.png", 3.8f, true},
    // Family mausoleums receive pale worn marble; the flooded chapel and reservoir receive cold wet stone.
    {"cemiterio-mausoleum-makeover-v01", "nave", "ember-cemiterio-mausoleum-nave-v01", "content/ground/cemiterio-mausoleu-marmore-v01.png", 4.2f},
    {"cemiterio-mausoleum-makeover-v01", "ruins", "ember-cemiterio-mausoleum-ruins-v01", "content/ground/cemiterio-mausoleu-marmore-v01.png", 4.2f},
    {"cemiterio-mausoleum-expanded-v01", "nave", "ember-mausoleum-expanded-nave-v01", "content/backdrops/cemiterio-mausoleu-expanded-ground-v01.png", 4.8f, true},
    {"cemiterio-mausoleum-expanded-v01", "ruins", "ember-mausoleum-expanded-ruins-v01", "content/backdrops/cemiterio-mausoleu-expanded-ground-v01.png", 4.8f, true},
    {"cemiterio-mausoleum-expanded-v02", "nave", "ember-mausoleum-nave-flags-v01", "content/backdrops/cemiterio-mausoleu-nave-flags-v01.png", 5.0f, true},
    {"cemiterio-mausoleum-expanded-v02", "ruins", "ember-mausoleum-ruins-flags-v01", "content/ground/cemiterio-mausoleu-ruins-flags-v01.png", 4.0f, true},
    {"cemiterio-mausoleum-expanded-v03", "nave", "ember-mausoleum-irregular-nave-v01", "content/backdrops/cemiterio-mausoleu-irregular-floor-v01.png", 4.2f, true},
    {"cemiterio-mausoleum-expanded-v03", "ruins", "ember-mausoleum-irregular-ruins-v01", "content/backdrops/cemiterio-mausoleu-irregular-floor-v01.png", 4.2f, true},
    {"cemiterio-ruins-makeover-v01", "nave", "ember-cemiterio-flooded-nave-v01", "content/ground/cemiterio-ruinas-alagadas-v01.png", 4.2f},
    {"cemiterio-ruins-makeover-v01", "ruins", "ember-cemiterio-flooded-ruins-v01", "content/ground/cemiterio-ruinas-alagadas-v01.png", 4.2f},
    {"cemiterio-ruins-makeover-v01", "water", "ember-cemiterio-flooded-water-v01", "content/ground/cemiterio-ruinas-alagadas-v01.png", 4.2f},
    {"cemiterio-flooded-ruins-expanded-v01", "nave", "ember-flooded-ruins-nave-v01", "content/backdrops/cemiterio-ruinas-expanded-floor-v01.png", 4.2f, true},
    {"cemiterio-flooded-ruins-expanded-v01", "ruins", "ember-flooded-ruins-paving-v01", "content/backdrops/cemiterio-ruinas-expanded-floor-v01.png", 4.2f, true},
    {"cemiterio-flooded-ruins-expanded-v01", "column", "ember-flooded-ruins-column-v01", "content/backdrops/cemiterio-ruinas-expanded-floor-v01.png", 3.5f, true},
    {"cemiterio-flooded-ruins-expanded-v01", "water", "ember-flooded-ruins-silt-v01", "content/ground/cemiterio-ruinas-expanded-silt-v01.png", 4.0f, true},
    // A Ponte de Pedra 023's deck (ponte-v01): the user's BridgeTiles photo (Attachments/BridgeTiles.jpg, 2026-10-21; ~9 setts across).
    {"ponte-v01", "ruins", "ember-ponte-calcamento-v01", "content/ground/ponte-calcamento-v01.png", 3.2f, true},
    // The watchtower's floors (the user's photos in Attachments/watchtower, 2026-10-21; about 16 setts across each): torre-v01 the
    // tower's own floors, prisao-v01 the prison under it (its photo's vignette evened out by make_tile.py --flatten).
    {"torre-v01", "nave", "ember-torre-piso-v01", "content/ground/torre-piso-v01.png", 5.6f},
    {"prisao-v01", "nave", "ember-prisao-piso-v01", "content/ground/prisao-piso-v01.png", 5.2f},
    {"watchtower-foundations-v01", "nave", "ember-watchtower-foundations-v01", "content/ground/watchtower-foundations-v01.png", 5.4f},
    {"watchtower-prison-v01", "nave", "ember-watchtower-prison-v01", "content/ground/watchtower-prison-v01.png", 5.2f},
    {"watchtower-foundations-matched-v02", "nave", "ember-watchtower-foundations-matched-v02", "content/ground/watchtower-foundations-matched-v02.png", 5.4f},
    {"watchtower-prison-matched-v02", "nave", "ember-watchtower-prison-matched-v02", "content/ground/watchtower-prison-matched-v02.png", 5.2f},
    // Deep Ashen Forest: charred forest litter, loose pale ash on clearings, and ash-darkened ridges.
    {"deep-ashen-v01", "woods", "ember-deep-ashen-charred-v01", "content/ground/deep-ashen-forest-ash-tile-v01.png", 4.5f},
    {"deep-ashen-v01", "hill", "ember-deep-ashen-slope-v01", "content/ground/deep-ashen-forest-ash-tile-v01.png", 4.5f},
    {"deep-ashen-v01", "plains", "ember-deep-ashen-loose-ash-v01", "content/ground/deep-ashen-forest-loose-ash-tile-v01.png", 4.0f},
    {"deep-ashen-ravine", "elevation", "ember-deep-ashen-ravine-pale-elevation-v01", "content/ground/deep-ashen-ravine-pale-elevation-v01.png", 2.0f},
    {"deep-ashen-trail-v01", "woods", "ember-deep-ashen-trail-woods-v01", "content/backdrops/deep-ashen-trail-ground-v01.png", 5.0f, true},
    {"deep-ashen-trail-v01", "hill", "ember-deep-ashen-trail-hill-v01", "content/backdrops/deep-ashen-trail-ground-v01.png", 5.0f, true},
    {"deep-ashen-trail-v01", "plains", "ember-deep-ashen-trail-plains-v01", "content/backdrops/deep-ashen-trail-ground-v01.png", 5.0f, true},
    // Ashen Forest Crossing 007 (2026-11-05, the user: "o chão dessa floresta é cinza! Usa o cinza!", "não existe um único tile
    // cor-de-rosa nesse jogo ... não importa a luz"): the dark charred ground on every hex (woods, slopes, clearings); every
    // lighter ash tile went pink under the evening light. The road is the board's own "ruins" stone art (no override).
    {"ashen-road-v01", "woods", "ember-ashen-road-v01-charred", "content/ground/deep-ashen-forest-ash-tile-v01.png", 4.5f},
    {"ashen-road-v01", "hill", "ember-ashen-road-v01-slope", "content/ground/deep-ashen-forest-ash-tile-v01.png", 4.5f},
    {"ashen-road-v01", "plains", "ember-ashen-road-v01-loose-ash", "content/ground/deep-ashen-forest-ash-tile-v01.png", 4.5f},
    // Ashen Forest Crossing 008 (2026-11-05, the user: "É branco. É branco igual o ground. Exatamente igual o ground"): the board's
    // hexes wear the very image that lies around the board (bosque-ground-v01.jpg, the fit's ground at 16 units), same scale.
    {"ashen-ground-v01", "woods", "ember-ashen-ground-v01-woods", "content/backdrops/bosque-ground-v01.jpg", 16.0f, true},
    {"ashen-ground-v01", "hill", "ember-ashen-ground-v01-hill", "content/backdrops/bosque-ground-v01.jpg", 16.0f, true},
    {"ashen-ground-v01", "plains", "ember-ashen-ground-v01-plains", "content/backdrops/bosque-ground-v01.jpg", 16.0f, true},
    {"ashen-ground-v01", "elevation", "ember-ashen-forest-elevation-v01", "content/ground/ashen-forest-elevation-v01.png", 2.0f},
    // Bosque Morto: damp moss for woods, leaf litter for clearings, exposed roots for raised ground.
    {"bosque-morto-v01", "woods", "ember-bosque-morto-moss-v01", "content/ground/bosque-morto-moss-v01.png", 4.5f},
    {"bosque-morto-v01", "plains", "ember-bosque-morto-litter-v01", "content/ground/bosque-morto-litter-v01.png", 4.0f},
    {"bosque-morto-v01", "hill", "ember-bosque-morto-roots-v01", "content/ground/bosque-morto-roots-v01.png", 4.5f},
    // Bosque Morto v08: pale ground-level earth at the forest edge, leaf litter through the clearings, moss on raised ground.
    {"bosque-morto-v02", "woods", "ember-bosque-morto-earth-leaves-v02", "content/ground/bosque-morto-earth-leaves-v02.png", 4.0f},
    {"bosque-morto-v02", "plains", "ember-bosque-morto-leaf-moss-v02", "content/ground/bosque-morto-leaf-moss-v02.png", 4.0f},
    {"bosque-morto-v02", "hill", "ember-bosque-morto-moss-center-v02", "content/ground/bosque-morto-moss-center-v02.png", 4.0f},
    // Bosque Morto v09: varied forest and clearing ground; props remain independent decorations.
    {"bosque-morto-v03", "woods", "ember-bosque-morto-earth-leaves-v03", "content/ground/bosque-morto-earth-leaves-v02.png", 4.0f},
    {"bosque-morto-v03", "plains", "ember-bosque-morto-leaf-moss-v03", "content/ground/bosque-morto-leaf-moss-v02.png", 4.0f},
    {"bosque-morto-v03", "hill", "ember-bosque-morto-moss-center-v03", "content/ground/bosque-morto-moss-center-v02.png", 4.0f},
    // Bosque Morto v11: one map-wide gradual transition; every terrain samples the same field to avoid hex-shaped patches.
    {"bosque-morto-v04", "woods", "ember-bosque-morto-ground-mask-v02-woods", "content/ground/bosque-morto-ground-mask-v02.png", 36.0f},
    {"bosque-morto-v04", "plains", "ember-bosque-morto-ground-mask-v02-plains", "content/ground/bosque-morto-ground-mask-v02.png", 36.0f},
    {"bosque-morto-v04", "hill", "ember-bosque-morto-ground-mask-v02-hill", "content/ground/bosque-morto-ground-mask-v02.png", 36.0f},
    {"bosque-morto-v04", "barricade", "ember-bosque-morto-ground-mask-v02-barricade", "content/ground/bosque-morto-ground-mask-v02.png", 36.0f},
    // The Misty Cave (cave-v01, the user's photos in Attachments/MistyCave, 2026-10-23; docs/MISTY_CAVE_PROMPTS.md T1-T5, W1; each ~4 m
    // of ground across its 784 px): bedrock floor, the old worked passage, rockfall, calcite ledges, the wet margin by the water; every
    // one over its terrain's baked art too. "side" is laid on no hex: BoardGround puts it on the board's sides and cliffs (the rock wall).
    {"cave-v01", "plains", "ember-cave-chao-v01", "content/ground/cave-chao-v01.png", 4.5f, true},
    {"cave-v01", "nave", "ember-cave-piso-antigo-v01", "content/ground/cave-piso-antigo-v01.png", 4.0f, true},
    {"cave-v01", "ruins", "ember-cave-desmoronamento-v01", "content/ground/cave-desmoronamento-v01.png", 4.0f, true},
    {"cave-v01", "hill", "ember-cave-calcita-v01", "content/ground/cave-calcita-v01.png", 4.0f, true},
    {"cave-v01", "snow", "ember-cave-margem-v01", "content/ground/cave-margem-v01.png", 4.5f, true},
    {"cave-v01", "side", "ember-cave-parede-v01", "content/ground/cave-parede-v01.png", 3.0f},
    // The Misty Cave's level 2, A Garganta das Raízes (cave2-v01, Attachments/MistyCave/2nd Floor, 2026-10-23; docs/MISTY_DEPTH2_PROMPTS.md):
    // the root mat on plains, the carved slate ledges on nave, slate scree and snapped roots on ruins, the colossal roots' backs on hill,
    // the sap seeps on snow; the gorge wall (slate threaded with roots) on the sides.
    {"cave2-v01", "plains", "ember-cave2-raizes-v01", "content/ground/cave2-raizes-v01.png", 4.5f, true},
    {"cave2-v01", "nave", "ember-cave2-ardosia-v01", "content/ground/cave2-ardosia-v01.png", 4.0f, true},
    {"cave2-v01", "ruins", "ember-cave2-lascas-v01", "content/ground/cave2-lascas-v01.png", 4.0f, true},
    {"cave2-v01", "hill", "ember-cave2-dorso-v01", "content/ground/cave2-dorso-v01.png", 4.0f, true},
    {"cave2-v01", "snow", "ember-cave2-seiva-v01", "content/ground/cave2-seiva-v01.png", 4.0f, true},
    {"cave2-v01", "side", "ember-cave2-parede-v01", "content/ground/cave2-parede-v01.png", 3.0f},
    // The Misty Cave's level 3, A Bacia dos Esporos (cave3-v01, Attachments/MistyCave/3rdfloor, 2026-10-23; docs/MISTY_DEPTH3_PROMPTS.md):
    // the mycelium loam on plains, the mushroom-cap walkway on nave, the fallen giant mushrooms on ruins, the shelf-fungus tops on hill,
    // the spore mire on snow; the mycelium wall W1 (Attachments/Underworld, delivered later the same day) on the sides.
    {"cave3-v01", "plains", "ember-cave3-micelio-v01", "content/ground/cave3-micelio-v01.png", 4.5f, true},
    {"cave3-v01", "nave", "ember-cave3-calcada-v01", "content/ground/cave3-calcada-v01.png", 4.0f, true},
    {"cave3-v01", "ruins", "ember-cave3-queda-v01", "content/ground/cave3-queda-v01.png", 4.0f, true},
    {"cave3-v01", "hill", "ember-cave3-orelha-v01", "content/ground/cave3-orelha-v01.png", 4.5f, true},
    {"cave3-v01", "snow", "ember-cave3-lodacal-v01", "content/ground/cave3-lodacal-v01.png", 4.0f, true},
    {"cave3-v01", "side", "ember-cave3-parede-v01", "content/ground/cave3-parede-v01.png", 3.0f},
    // Esporabrigo, the fungus-folk's village in the Bacia (sporehaven-v01, Attachments/Underworld, 2026-10-23;
    // docs/MISTY_MISSING_GROUNDS.md): the tilled beds on plains, the felted mycelium lanes on nave, the harvest refuse on ruins, the
    // stalk-round terraces on hill, the spore-washing pool's edge on snow; the village's palisade of stalk rounds on the sides.
    {"sporehaven-v01", "plains", "ember-sporehaven-canteiros-v01", "content/ground/sporehaven-canteiros-v01.png", 4.5f, true},
    {"sporehaven-v01", "nave", "ember-sporehaven-feltro-v01", "content/ground/sporehaven-feltro-v01.png", 4.0f, true},
    {"sporehaven-v01", "ruins", "ember-sporehaven-colheita-v01", "content/ground/sporehaven-colheita-v01.png", 4.0f, true},
    {"sporehaven-v01", "hill", "ember-sporehaven-talos-v01", "content/ground/sporehaven-talos-v01.png", 4.0f, true},
    {"sporehaven-v01", "snow", "ember-sporehaven-lavagem-v01", "content/ground/sporehaven-lavagem-v01.png", 4.0f, true},
    {"sporehaven-v01", "side", "ember-sporehaven-palicada-v01", "content/ground/sporehaven-palicada-v01.png", 3.0f},
    // O Micélio Profundo, the fungus-folk's colony by the black river (deep-mycelium-v01, Attachments/Underworld, 2026-10-23;
    // docs/MISTY_MISSING_GROUNDS.md): the lilac mycelium lace over shale on plains, the corded shale causeways on nave, the river refuse on
    // ruins, the coral-fungus mounds on hill, the sown river silt on snow; the shale wall wrapped in mycelium on the sides.
    {"deep-mycelium-v01", "plains", "ember-micelio-renda-v01", "content/ground/micelio-renda-v01.png", 4.5f, true},
    {"deep-mycelium-v01", "nave", "ember-micelio-calcada-v01", "content/ground/micelio-calcada-v01.png", 4.0f, true},
    {"deep-mycelium-v01", "ruins", "ember-micelio-refugo-v01", "content/ground/micelio-refugo-v01.png", 4.0f, true},
    {"deep-mycelium-v01", "hill", "ember-micelio-coral-v01", "content/ground/micelio-coral-v01.png", 4.0f, true},
    {"deep-mycelium-v01", "snow", "ember-micelio-lodo-v01", "content/ground/micelio-lodo-v01.png", 4.0f, true},
    {"deep-mycelium-v01", "side", "ember-micelio-parede-v01", "content/ground/micelio-parede-v01.png", 3.0f},
    // The Misty Cave's depth 1, As Margens do Rio Negro (river-v01, Attachments/Underworld, 2026-10-23; docs/MISTY_RIVER_PROMPTS.md):
    // the black shale terraces with gypsum flowers on plains, the river-wardens' grooved path on nave, the river's debris on ruins, the
    // water-carved backs of the natural rock bridges on hill, the rippled black silt of the banks on snow; the shale wall on the sides.
    {"river-v01", "plains", "ember-river-xisto-v01", "content/ground/river-xisto-v01.png", 4.5f, true},
    {"river-v01", "nave", "ember-river-travessia-v01", "content/ground/river-travessia-v01.png", 4.0f, true},
    {"river-v01", "ruins", "ember-river-detritos-v01", "content/ground/river-detritos-v01.png", 4.0f, true},
    {"river-v01", "hill", "ember-river-ponte-v01", "content/ground/river-ponte-v01.png", 4.0f, true},
    {"river-v01", "snow", "ember-river-lodo-v01", "content/ground/river-lodo-v01.png", 4.5f, true},
    {"river-v01", "side", "ember-river-parede-v01", "content/ground/river-parede-v01.png", 3.0f},
    // The Misty Cave's map 4, O Underdark de Mordávia (cave4-v01, Attachments/MistyCave/4rdFloor, 2026-10-23; docs/MISTY_DEPTH4_PROMPTS.md):
    // the Root-Crown's silver bark on plains, the Enclave's plank decks on nave, broken branches and crystal shards on ruins, the crown's
    // knotted burls on hill, the Glasswater Sea's shore on snow; the boughs' flanks on the sides.
    {"cave4-v01", "plains", "ember-cave4-casca-v01", "content/ground/cave4-casca-v01.png", 4.5f, true},
    {"cave4-v01", "nave", "ember-cave4-plataforma-v01", "content/ground/cave4-plataforma-v01.png", 4.0f, true},
    {"cave4-v01", "ruins", "ember-cave4-galhos-v01", "content/ground/cave4-galhos-v01.png", 4.0f, true},
    {"cave4-v01", "hill", "ember-cave4-no-v01", "content/ground/cave4-no-v01.png", 4.5f, true},
    {"cave4-v01", "snow", "ember-cave4-margem-v01", "content/ground/cave4-margem-v01.png", 4.0f, true},
    {"cave4-v01", "side", "ember-cave4-flanco-v01", "content/ground/cave4-flanco-v01.png", 3.0f},
    // O Mosteiro das Cinzas (mosteiro-v01, the user's photos in Attachments/Monastery, 2026-10-29; prompts of that day): the courtyard's
    // trodden earth on plains, the church's flagstones on nave (cut on the slab joints, 2 x 2 slabs), rubble on ruins, the graveyard's leaf
    // litter on woods; every one over its terrain's baked art too, so no stock tile shows through.
    {"mosteiro-v01", "plains", "ember-mosteiro-patio-v01", "content/ground/mosteiro-patio-v01.png", 4.0f, true},
    {"mosteiro-v01", "nave", "ember-mosteiro-piso-v01", "content/ground/mosteiro-piso-v01.png", 3.2f, true},
    {"mosteiro-v01", "ruins", "ember-mosteiro-ruinas-v01", "content/ground/mosteiro-ruinas-v01.png", 4.0f, true},
    {"mosteiro-v01", "woods", "ember-mosteiro-bosque-v01", "content/ground/mosteiro-bosque-v01.png", 4.5f, true},
    // O Farol: the user's new photograph textures for the headland, round tower, cellars and sea cave.
    {"farol-v01", "nave", "ember-farol-piso-v01", "content/ground/farol-piso-v01.png", 3.6f, true},
    {"farol-v01", "plains", "ember-farol-relva-v01", "content/ground/farol-relva-v01.png", 4.5f, true},
    {"farol-v01", "ruins", "ember-farol-costa-v01", "content/ground/farol-costa-v01.png", 4.5f, true},
    {"farol-v01", "hill", "ember-farol-caminho-v01", "content/ground/farol-caminho-v01.png", 4.0f, true},
    {"farol-porao-v01", "nave", "ember-farol-porao-v01", "content/ground/farol-porao-v01.png", 4.2f, true},
    {"farol-gruta-v01", "plains", "ember-farol-gruta-chao-v01", "content/ground/farol-gruta-chao-v01.png", 4.5f, true},
    {"farol-gruta-v01", "snow", "ember-farol-gruta-margem-v01", "content/ground/farol-gruta-margem-v01.png", 4.0f, true},
    {"farol-gruta-v01", "side", "ember-farol-gruta-parede-v01", "content/ground/farol-gruta-parede-v01.png", 3.0f},
    // O Farol 004 (ground floor, Andar 2, Topo; the user, 2026-11-20: "all upper floors of the lighthouse with the same ground image"):
    // one ground on every land hex, the user's LighHouseGroundFloor photo (its sea-foam edge cut off) made seamless by make_tile.py
    // --flatten. The older versions keep farol-v01.
    {"farol-v02", "plains", "ember-farol-chao-v02-plains", "content/ground/farol-chao-v02.png", 4.5f, true},
    {"farol-v02", "ruins", "ember-farol-chao-v02-ruins", "content/ground/farol-chao-v02.png", 4.5f, true},
    {"farol-v02", "hill", "ember-farol-chao-v02-hill", "content/ground/farol-chao-v02.png", 4.5f, true},
    {"farol-v02", "nave", "ember-farol-chao-v02-nave", "content/ground/farol-chao-v02.png", 4.5f, true},
    // A Estalagem's plank floor, a test (the user, 2026-10-30, with the Inn's word): ambientCG Planks037A (CC0, already seamless, its
    // 2K colour map; ~16 boards, ~2.2 m across) on the salão's plains and the Andar II's nave, over their baked art.
    {"inn-planks-v01", "plains", "ember-inn-planks-plains-v01", "content/ground/inn-planks-037a-v01.png", 3.4f, true},
    {"inn-planks-v01", "nave", "ember-inn-planks-nave-v01", "content/ground/inn-planks-037a-v01.png", 3.4f, true},
    // Mordavian Woods: each dungeon floor has its own seamless, photographic limestone ground on ruins cells.
    {"mordavian-woods-floor-1-v01", "ruins", "ember-mordavian-woods-floor-1-v01-ruins", "content/ground/mordavian-woods-floor-1-v01.png", 4.0f, true},
    {"mordavian-woods-floor-2-v01", "ruins", "ember-mordavian-woods-floor-2-v01-ruins", "content/ground/mordavian-woods-floor-2-v01.png", 4.0f, true},
    {"mordavian-woods-floor-3-v01", "ruins", "ember-mordavian-woods-floor-3-v01-ruins", "content/ground/mordavian-woods-floor-3-v01.png", 4.0f, true},
    {"mordavian-woods-floor-4-v01", "ruins", "ember-mordavian-woods-floor-4-v01-ruins", "content/ground/mordavian-woods-floor-4-v01.png", 4.0f, true},
    {"mordavian-woods-floor-5-v01", "ruins", "ember-mordavian-woods-floor-5-v01-ruins", "content/ground/mordavian-woods-floor-5-v01.png", 4.0f, true},
};

inline std::string skyMoonAsset(std::string_view phase) { return "sky/moon/" + std::string(phase) + ".tex"; }
// Céu de Andrômeda (star look 005): the user's painting of the sky, horizontally repeatable (Attachments/andromeda_ceu_repetivel.jpg,
// 5544 x 2048), content/sky/andromeda/<file>, BC7 sRGB.
inline constexpr const char* kAndromedaSkyPainting = "andromeda-sky-360-v01.png";  // andromeda_sky_360_8192x4096 (the user, 2026-11-05: "o céu padrão"); was skylayer-b-panorama-q92-v01.jpg  // the user's 8192 x 4096 sky (2026-11-03): the sky
inline std::string skyAndromedaAsset(std::string_view file) { return "sky/andromeda/" + std::string(file) + ".tex"; }

}  // namespace ember
