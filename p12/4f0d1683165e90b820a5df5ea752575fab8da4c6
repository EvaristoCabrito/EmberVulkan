#include <filesystem>
#include <string>
#include <cstring>
#include <cctype>
#include <utility>
#include <fstream>
#include <iostream>
namespace Before {
inline const char* classicBriefArt(const std::string& id) {
  static const std::pair<const char*, const char*> kArt[] = {
      {"farmlands", "game/assets/brief-farmlands.jpg"}, {"vau", "game/assets/brief-vau.jpg"}, {"bosque", "game/assets/brief-bosque.jpg"},
      {"aldeia", "game/assets/brief-aldeia.jpg"}, {"muralha", "game/assets/brief-muralha.jpg"}, {"fortaleza", "game/assets/brief-fortaleza.jpg"},
      {"templo", "game/assets/brief-templo.jpg"}, {"cripta", "game/assets/brief-cripta.jpg"}, {"estalagem", "game/assets/brief-estalagem.jpg"},
      {"colina", "game/assets/brief-colina.jpg"}, {"passagem", "game/assets/brief-passagem.jpg"},
      {"watchtower-gate-floor", "game/assets/brief-watchtower.jpg"},
      {"watchtower-barracks", "game/assets/brief-watchtower.jpg"},
      {"watchtower-command", "game/assets/brief-watchtower.jpg"},
      {"watchtower-beacon", "game/assets/brief-watchtower.jpg"},
      {"watchtower-undercroft", "game/assets/brief-watchtower-subsolos-v01.jpg"},
      {"watchtower-prison", "game/assets/brief-watchtower-subsolos-v01.jpg"},
      {"watchtower", "game/assets/brief-watchtower.jpg"},
      {"vertente", "game/assets/brief-vertente.jpg"},
      {"portao", "game/assets/brief-portao.jpg"}, {"profundezas", "game/assets/profundezas-bg.jpg"}, {"thebridge", "game/assets/brief-thebridge.jpg"},
      {"wisp-forest", "game/assets/brief-wisp-forest.jpg"}, {"wisp-forest-2", "game/assets/brief-wisp-forest.jpg"},
      {"wisp-forest-crossing", "game/assets/brief-wisp-forest.jpg"}, {"wisp-forest-crossing-boss", "game/assets/brief-wisp-forest.jpg"},
      {"cemiterio-esquecidos", "game/assets/Xemitery Briefing.jpg"},
      {"cemetery-ground-part-ii", "game/assets/Xemitery Briefing.jpg"},
      {"cemiterio-esquecidos-cripta-2", "game/assets/2Cemitério dos Esquecidos — Câmara Profunda✕.jpg"},
      {"misty-cave-dungeon", "game/assets/As Profundezas EnevoadasBrief.jpg"},
      {"cemiterio-esquecidos-cripta", "game/assets/Andar 3Cemitério dos Esquecidos — Cripta✕.jpg"},
      {"cemiterio-esquecidos-mausoleu", "game/assets/Andar 4Cemitério dos Esquecidos — Mausoléu✕.jpg"},
      {"cemiterio-esquecidos-ruinas", "game/assets/Andar 5Cemitério dos Esquecidos — Ruínas Submersas.jpg"},
      {"frozen-tundra-crossing", "game/assets/brief-frozen-tundra.jpg"}};
  auto matchId = [&](const char* k) {
    if (id == k) return true;
    if (id.starts_with(k)) {
      const size_t kl = std::strlen(k);
      if (kl < id.size()) {
        for (size_t i = kl; i < id.size(); ++i)
          if (!std::isdigit(static_cast<unsigned char>(id[i]))) return false;
        return true;
      }
    }
    return false;
  };
  for (const auto& [k, v] : kArt)
    if (matchId(k)) return v;
  return "";
}

// The briefing art drawn for a mission id, from content/briefings (the project's one folder of briefings; the backgrounds are in
// content/backdrops): EmberEngine's own first, else the file the mission's table names (Ember's name, its copy here). Nothing is read from
// Ember's folders (the user, 2026-10-20: "JAMAIS em dois engines"); empty = none.
// Random encounters (ids "random-..."): their own art (the user's, 2026-10-28: Attachments/Briefings), the same art repeated on the
// encounters that look alike, the two merchants' old backgrounds, else the one shared random-encounter picture.
inline std::filesystem::path briefArtFile(const std::string& id, const std::filesystem::path& /*artRoot, unused: kept for the callers*/) {
  static const std::pair<const char*, const char*> kOwn[] = {
      {"mordavian-woods", "content/briefings/brief-mordavian-woods-v01.png"},
      {"mordavian-woods-floor-1", "content/briefings/brief-mordavian-woods-floor-1-v01.png"},
      {"mordavian-woods-floor-2", "content/briefings/brief-mordavian-woods-floor-2-v01.png"},
      {"mordavian-woods-floor-3", "content/briefings/brief-mordavian-woods-floor-3-v01.png"},
      {"mordavian-woods-floor-4", "content/briefings/brief-mordavian-woods-floor-4-v01.png"},
      {"mordavian-woods-floor-5", "content/briefings/brief-mordavian-woods-floor-5-v01.png"},
      {"misty-root-descent", "content/briefings/brief-misty-root-descent-v01.png"},
      {"farol", "content/briefings/brief-farol-v03.jpg"},  // the user's LighthouseV3 (Attachments, 2026-11-20: "a better fit"); v01, v02 kept
      {"farol-andar-2", "content/briefings/brief-farol-andar-2-v01.png"},
      {"farol-topo", "content/briefings/brief-farol-topo-v01.png"},
      {"farol-poroes", "content/briefings/brief-farol-poroes-v01.png"},
      {"farol-gruta", "content/briefings/brief-farol-gruta-v01.png"},
      {"watchtower-gate-floor", "content/briefings/brief-watchtower.jpg"},
      {"watchtower-barracks", "content/briefings/brief-watchtower.jpg"},
      {"watchtower-command", "content/briefings/brief-watchtower.jpg"},
      {"watchtower-beacon", "content/briefings/brief-watchtower.jpg"},
      {"watchtower-undercroft", "content/briefings/brief-watchtower-subsolos-v01.jpg"},
      {"watchtower-prison", "content/briefings/brief-watchtower-subsolos-v01.jpg"},
      {"watchtower", "content/briefings/brief-watchtower.jpg"},
      {"ashen-forest-crossing", "content/briefings/ashen-forest-brief-v02.jpg"},
      {"deep-ashen-forest", "content/briefings/ashen-forest-brief-v02.jpg"},
      {"deep-ashen-ravine", "content/briefings/ashen-forest-brief-v02.jpg"},
      {"deep-ashen-root-sanctuary", "content/briefings/ashen-forest-brief-v02.jpg"},
      {"mosteiro", "content/briefings/brief-mosteiro-v02.jpg"},
      {"mosteiro-andar-2", "content/briefings/brief-mosteiro-andar-2-v01.jpg"},
      {"mosteiro-andar-3", "content/briefings/brief-mosteiro-andar-2-v01.jpg"},
      {"mosteiro-masmorras", "content/briefings/brief-mosteiro-masmorras-v01.jpg"},
      {"mosteiro-laboratorio", "content/briefings/brief-mosteiro-laboratorio-v01.jpg"},
      {"farmlands", "content/briefings/brief-farmlands-v02.jpg"},
      {"farmlands-general-store", "content/briefings/brief-farmlands-general-store-v01.jpg"},
      {"random-encounter-11", "content/backdrops/merchant-road-background-001.jpg"},
      {"random-encounter-14", "content/backdrops/merchant-snow-market-background-001.jpg"},
      {"random-amanita-glade", "content/briefings/brief-random-amanita-glade-v01.jpg"},
      {"random-backward-hunt", "content/briefings/brief-random-backward-hunt-v01.jpg"},
      {"random-bell-beneath-ice", "content/briefings/brief-random-bell-beneath-ice-v01.jpg"},
      {"random-blightwood-verge", "content/briefings/brief-random-blightwood-verge-v01.jpg"},
      {"random-broken-antler-grove", "content/briefings/brief-random-broken-antler-grove-v01.jpg"},
      {"random-cairnkeepers-rise", "content/briefings/brief-random-cairnkeepers-rise-v01.jpg"},
      {"random-caravan-green-road", "content/briefings/brief-random-caravan-green-road-v01.jpg"},
      {"random-coldwind-saddle", "content/briefings/brief-random-coldwind-saddle-v01.jpg"},
      {"random-crystal-ossuary", "content/briefings/brief-random-crystal-ossuary-v01.jpg"},
      {"random-encounter-12", "content/briefings/brief-random-encounter-12-v01.jpg"},
      {"random-encounter-13", "content/briefings/brief-random-encounter-13-v01.jpg"},
      {"random-encounter-3", "content/briefings/brief-random-encounter-3-v01.jpg"},
      {"random-frostbound-sanctuary", "content/briefings/brief-random-frostbound-sanctuary-v01.jpg"},
      {"random-greycairn-plateau", "content/briefings/brief-random-greycairn-plateau-v01.jpg"},
      {"random-hollow-pine-basin", "content/briefings/brief-random-hollow-pine-basin-v01.jpg"},
      {"random-hollow-root-den", "content/briefings/brief-random-hollow-root-den-v01.jpg"},
      {"random-icelands-blue-antlers", "content/briefings/brief-random-icelands-blue-antlers-v01.jpg"},
      {"random-icelands-last-beacon", "content/briefings/brief-random-icelands-last-beacon-v01.jpg"},
      {"random-mora-hollow-stream", "content/briefings/brief-random-mora-hollow-stream-v01.jpg"},
      {"random-mora-rootwatch", "content/briefings/brief-random-mora-rootwatch-v01.jpg"},
      {"random-plains-broken-caravan", "content/briefings/brief-random-plains-broken-caravan-v01.jpg"},
      {"random-plains-hill-patrol", "content/briefings/brief-random-plains-hill-patrol-v01.jpg"},
      {"random-plains-old-stones", "content/briefings/brief-random-plains-old-stones-v01.jpg"},
      {"random-plains-silent-harvest", "content/briefings/brief-random-plains-silent-harvest-v01.jpg"},
      {"random-plains-sunken-ford", "content/briefings/brief-random-plains-sunken-ford-v01.jpg"},
      {"random-plains-windgrass", "content/briefings/brief-random-plains-windgrass-v01.jpg"},
      {"random-rimewater-shrine", "content/briefings/brief-random-rimewater-shrine-v01.jpg"},
      {"random-river-rope-ambush", "content/briefings/brief-random-river-rope-ambush-v01.jpg"},
      {"random-road-broken-milepost", "content/briefings/brief-random-road-broken-milepost-v01.jpg"},
      {"random-road-three-routes-market", "content/briefings/brief-random-road-three-routes-market-v01.jpg"},
      {"random-small-toll-collector", "content/briefings/brief-random-small-toll-collector-v01.jpg"},
      {"random-splintered-trunk-pass", "content/briefings/brief-random-splintered-trunk-pass-v01.jpg"},
      {"random-stoneshelf-pass", "content/briefings/brief-random-stoneshelf-pass-v01.jpg"},
      {"random-walking-campfire", "content/briefings/brief-random-walking-campfire-v01.jpg"},
      {"random-whispering-reeds", "content/briefings/brief-random-whispering-reeds-v01.jpg"},
      {"random-encounter-7", "content/briefings/brief-random-encounter-7-v02.jpg"},
      {"random-encounter-1", "content/briefings/brief-random-amanita-glade-v01.jpg"},
      {"random-encounter-10", "content/briefings/brief-random-amanita-glade-v01.jpg"},
      {"random-encounter-2", "content/briefings/brief-random-hollow-root-den-v01.jpg"},
      {"random-encounter-4", "content/briefings/brief-random-river-rope-ambush-v01.jpg"},
      {"random-encounter-5", "content/briefings/brief-random-road-three-routes-market-v01.jpg"},
      {"random-encounter-6", "content/briefings/brief-random-plains-sunken-ford-v01.jpg"},
      {"random-encounter-8", "content/briefings/brief-random-encounter-7-v01.jpg"},
      {"random-encounter-9", "content/briefings/brief-random-encounter-3-v01.jpg"},
      {"random-forest011-cedar-glade", "content/briefings/brief-random-encounter-13-v01.jpg"},
      {"random-forest011-hemlock-trail", "content/briefings/brief-random-encounter-3-v01.jpg"},
      {"random-forest011-hollow-grove", "content/briefings/brief-random-amanita-glade-v01.jpg"},
      {"random-forest011-needle-crossing", "content/briefings/brief-random-hollow-pine-basin-v01.jpg"},
      {"random-icelands-i1", "content/briefings/brief-random-coldwind-saddle-v01.jpg"},
      {"random-icelands-i2", "content/briefings/brief-random-coldwind-saddle-v01.jpg"},
      {"random-icelands-i3", "content/briefings/brief-random-bell-beneath-ice-v01.jpg"},
      {"random-icelands-i4", "content/briefings/brief-random-icelands-blue-antlers-v01.jpg"},
      {"random-icelands-i6", "content/briefings/brief-random-small-toll-collector-v01.jpg"},
      {"random-icelands-i7", "content/briefings/brief-random-plains-old-stones-grey-v01.jpg"},
      {"random-icelands-i8", "content/briefings/brief-random-bell-beneath-ice-v01.jpg"},
      {"random-icelands-i9", "content/briefings/brief-random-coldwind-saddle-v01.jpg"},
      {"random-icelands-i10", "content/briefings/brief-random-backward-hunt-v01.jpg"},
      {"random-icelands-i12", "content/briefings/brief-random-icelands-last-beacon-v01.jpg"},
      {"random-icelands-i13", "content/briefings/brief-random-small-toll-collector-v01.jpg"},
      {"random-icelands-i14", "content/briefings/brief-random-icelands-blue-antlers-v01.jpg"},
      {"random-photographic-grassland", "content/briefings/brief-random-plains-hill-patrol-v01.jpg"},
      {"random-photographic-meadow", "content/briefings/brief-random-plains-sunken-ford-v01.jpg"},
      {"random-photographic-prairie", "content/briefings/brief-random-plains-windgrass-v01.jpg"}};
  auto matchOwn = [&](const char* k) {
    if (id == k) return true;
    if (id.starts_with(k)) {
      const size_t kl = std::strlen(k);
      if (kl < id.size()) {
        for (size_t i = kl; i < id.size(); ++i)
          if (!std::isdigit(static_cast<unsigned char>(id[i]))) return false;
        return true;
      }
    }
    return false;
  };
  for (const auto& [k, v] : kOwn)
    if (matchOwn(k)) return std::filesystem::path(v);
  if (id.rfind("random-", 0) == 0) return std::filesystem::path("content/briefings/random-encounter-briefing.jpg");
  const char* art = classicBriefArt(id);
  if (!*art) return {};
  const std::filesystem::path name = std::filesystem::u8path(art).filename();
  std::error_code ec;
  for (const char* folder : {"content/briefings", "content/backdrops"})  // a briefing, or a background used as one (profundezas-bg)
    if (const std::filesystem::path here = std::filesystem::path(folder) / name; std::filesystem::exists(here, ec)) return here;
  return {};
}


}
namespace After {
inline const char* classicBriefArt(const std::string& id) {
  static const std::pair<const char*, const char*> kArt[] = {
      {"farmlands", "game/assets/brief-farmlands.jpg"}, {"vau", "game/assets/brief-vau.jpg"}, {"bosque", "game/assets/brief-bosque.jpg"},
      {"aldeia", "game/assets/brief-aldeia.jpg"}, {"muralha", "game/assets/brief-muralha.jpg"}, {"fortaleza", "game/assets/brief-fortaleza.jpg"},
      {"templo", "game/assets/brief-templo.jpg"}, {"cripta", "game/assets/brief-cripta.jpg"}, {"estalagem", "game/assets/brief-estalagem.jpg"},
      {"colina", "game/assets/brief-colina.jpg"}, {"passagem", "game/assets/brief-passagem.jpg"},
      {"watchtower-gate-floor", "game/assets/brief-watchtower.jpg"},
      {"watchtower-barracks", "game/assets/brief-watchtower.jpg"},
      {"watchtower-command", "game/assets/brief-watchtower.jpg"},
      {"watchtower-beacon", "game/assets/brief-watchtower.jpg"},
      {"watchtower-undercroft", "game/assets/brief-watchtower-subsolos-v01.jpg"},
      {"watchtower-prison", "game/assets/brief-watchtower-subsolos-v01.jpg"},
      {"watchtower", "game/assets/brief-watchtower.jpg"},
      {"vertente", "game/assets/brief-vertente.jpg"},
      {"portao", "game/assets/brief-portao.jpg"}, {"profundezas", "game/assets/profundezas-bg.jpg"}, {"thebridge", "game/assets/brief-thebridge.jpg"},
      {"wisp-forest", "game/assets/brief-wisp-forest.jpg"}, {"wisp-forest-2", "game/assets/brief-wisp-forest.jpg"},
      {"wisp-forest-crossing", "game/assets/brief-wisp-forest.jpg"}, {"wisp-forest-crossing-boss", "game/assets/brief-wisp-forest.jpg"},
      {"cemiterio-esquecidos", "game/assets/Xemitery Briefing.jpg"},
      {"cemetery-ground-part-ii", "game/assets/Xemitery Briefing.jpg"},
      {"cemiterio-esquecidos-cripta-2", "game/assets/2Cemitério dos Esquecidos — Câmara Profunda✕.jpg"},
      {"misty-cave-dungeon", "game/assets/As Profundezas EnevoadasBrief.jpg"},
      {"cemiterio-esquecidos-cripta", "game/assets/Andar 3Cemitério dos Esquecidos — Cripta✕.jpg"},
      {"cemiterio-esquecidos-mausoleu", "game/assets/Andar 4Cemitério dos Esquecidos — Mausoléu✕.jpg"},
      {"cemiterio-esquecidos-ruinas", "game/assets/Andar 5Cemitério dos Esquecidos — Ruínas Submersas.jpg"},
      {"frozen-tundra-crossing", "game/assets/brief-frozen-tundra.jpg"}};
  auto matchId = [&](const char* k) {
    if (id == k) return true;
    if (id.starts_with(k)) {
      const size_t kl = std::strlen(k);
      if (kl < id.size()) {
        for (size_t i = kl; i < id.size(); ++i)
          if (!std::isdigit(static_cast<unsigned char>(id[i]))) return false;
        return true;
      }
    }
    return false;
  };
  for (const auto& [k, v] : kArt)
    if (matchId(k)) return v;
  return "";
}

// The briefing art drawn for a mission id, from content/briefings (the project's one folder of briefings; the backgrounds are in
// content/backdrops): EmberEngine's own first, else the file the mission's table names (Ember's name, its copy here). Nothing is read from
// Ember's folders (the user, 2026-10-20: "JAMAIS em dois engines"); empty = none.
// Random encounters (ids "random-..."): their own art (the user's, 2026-10-28: Attachments/Briefings), the same art repeated on the
// encounters that look alike, the two merchants' old backgrounds, else the one shared random-encounter picture.
inline std::filesystem::path briefArtFile(const std::string& id, const std::filesystem::path& /*artRoot, unused: kept for the callers*/) {
  static const std::pair<const char*, const char*> kOwn[] = {
      // Wisp revisions keep the original briefing artwork, independently of panorama selection.
      {"wisp-forest", "content/briefings/brief-wisp-forest.jpg"},
      {"wisp-forest-2", "content/briefings/brief-wisp-forest.jpg"},
      {"wisp-forest-revisited", "content/briefings/brief-wisp-forest.jpg"},
      {"wisp-forest-revisited-v02", "content/briefings/brief-wisp-forest.jpg"},
      {"wisp-forest-revisited-v03", "content/briefings/brief-wisp-forest.jpg"},
      {"mordavian-woods", "content/briefings/brief-mordavian-woods-v01.png"},
      {"mordavian-woods-floor-1", "content/briefings/brief-mordavian-woods-floor-1-v01.png"},
      {"mordavian-woods-floor-2", "content/briefings/brief-mordavian-woods-floor-2-v01.png"},
      {"mordavian-woods-floor-3", "content/briefings/brief-mordavian-woods-floor-3-v01.png"},
      {"mordavian-woods-floor-4", "content/briefings/brief-mordavian-woods-floor-4-v01.png"},
      {"mordavian-woods-floor-5", "content/briefings/brief-mordavian-woods-floor-5-v01.png"},
      {"misty-root-descent", "content/briefings/brief-misty-root-descent-v01.png"},
      {"farol", "content/briefings/brief-farol-v03.jpg"},  // the user's LighthouseV3 (Attachments, 2026-11-20: "a better fit"); v01, v02 kept
      {"farol-andar-2", "content/briefings/brief-farol-andar-2-v01.png"},
      {"farol-topo", "content/briefings/brief-farol-topo-v01.png"},
      {"farol-poroes", "content/briefings/brief-farol-poroes-v01.png"},
      {"farol-gruta", "content/briefings/brief-farol-gruta-v01.png"},
      {"watchtower-gate-floor", "content/briefings/brief-watchtower.jpg"},
      {"watchtower-barracks", "content/briefings/brief-watchtower.jpg"},
      {"watchtower-command", "content/briefings/brief-watchtower.jpg"},
      {"watchtower-beacon", "content/briefings/brief-watchtower.jpg"},
      {"watchtower-undercroft", "content/briefings/brief-watchtower-subsolos-v01.jpg"},
      {"watchtower-prison", "content/briefings/brief-watchtower-subsolos-v01.jpg"},
      {"watchtower", "content/briefings/brief-watchtower.jpg"},
      {"ashen-forest-crossing", "content/briefings/ashen-forest-brief-v02.jpg"},
      {"deep-ashen-forest", "content/briefings/ashen-forest-brief-v02.jpg"},
      {"deep-ashen-ravine", "content/briefings/ashen-forest-brief-v02.jpg"},
      {"deep-ashen-root-sanctuary", "content/briefings/ashen-forest-brief-v02.jpg"},
      {"mosteiro", "content/briefings/brief-mosteiro-v02.jpg"},
      {"mosteiro-andar-2", "content/briefings/brief-mosteiro-andar-2-v01.jpg"},
      {"mosteiro-andar-3", "content/briefings/brief-mosteiro-andar-2-v01.jpg"},
      {"mosteiro-masmorras", "content/briefings/brief-mosteiro-masmorras-v01.jpg"},
      {"mosteiro-laboratorio", "content/briefings/brief-mosteiro-laboratorio-v01.jpg"},
      {"farmlands", "content/briefings/brief-farmlands-v02.jpg"},
      {"farmlands-general-store", "content/briefings/brief-farmlands-general-store-v01.jpg"},
      {"random-encounter-11", "content/backdrops/merchant-road-background-001.jpg"},
      {"random-encounter-14", "content/backdrops/merchant-snow-market-background-001.jpg"},
      {"random-amanita-glade", "content/briefings/brief-random-amanita-glade-v01.jpg"},
      {"random-backward-hunt", "content/briefings/brief-random-backward-hunt-v01.jpg"},
      {"random-bell-beneath-ice", "content/briefings/brief-random-bell-beneath-ice-v01.jpg"},
      {"random-blightwood-verge", "content/briefings/brief-random-blightwood-verge-v01.jpg"},
      {"random-broken-antler-grove", "content/briefings/brief-random-broken-antler-grove-v01.jpg"},
      {"random-cairnkeepers-rise", "content/briefings/brief-random-cairnkeepers-rise-v01.jpg"},
      {"random-caravan-green-road", "content/briefings/brief-random-caravan-green-road-v01.jpg"},
      {"random-coldwind-saddle", "content/briefings/brief-random-coldwind-saddle-v01.jpg"},
      {"random-crystal-ossuary", "content/briefings/brief-random-crystal-ossuary-v01.jpg"},
      {"random-encounter-12", "content/briefings/brief-random-encounter-12-v01.jpg"},
      {"random-encounter-13", "content/briefings/brief-random-encounter-13-v01.jpg"},
      {"random-encounter-3", "content/briefings/brief-random-encounter-3-v01.jpg"},
      {"random-frostbound-sanctuary", "content/briefings/brief-random-frostbound-sanctuary-v01.jpg"},
      {"random-greycairn-plateau", "content/briefings/brief-random-greycairn-plateau-v01.jpg"},
      {"random-hollow-pine-basin", "content/briefings/brief-random-hollow-pine-basin-v01.jpg"},
      {"random-hollow-root-den", "content/briefings/brief-random-hollow-root-den-v01.jpg"},
      {"random-icelands-blue-antlers", "content/briefings/brief-random-icelands-blue-antlers-v01.jpg"},
      {"random-icelands-last-beacon", "content/briefings/brief-random-icelands-last-beacon-v01.jpg"},
      {"random-mora-hollow-stream", "content/briefings/brief-random-mora-hollow-stream-v01.jpg"},
      {"random-mora-rootwatch", "content/briefings/brief-random-mora-rootwatch-v01.jpg"},
      {"random-plains-broken-caravan", "content/briefings/brief-random-plains-broken-caravan-v01.jpg"},
      {"random-plains-hill-patrol", "content/briefings/brief-random-plains-hill-patrol-v01.jpg"},
      {"random-plains-old-stones", "content/briefings/brief-random-plains-old-stones-v01.jpg"},
      {"random-plains-silent-harvest", "content/briefings/brief-random-plains-silent-harvest-v01.jpg"},
      {"random-plains-sunken-ford", "content/briefings/brief-random-plains-sunken-ford-v01.jpg"},
      {"random-plains-windgrass", "content/briefings/brief-random-plains-windgrass-v01.jpg"},
      {"random-rimewater-shrine", "content/briefings/brief-random-rimewater-shrine-v01.jpg"},
      {"random-river-rope-ambush", "content/briefings/brief-random-river-rope-ambush-v01.jpg"},
      {"random-road-broken-milepost", "content/briefings/brief-random-road-broken-milepost-v01.jpg"},
      {"random-road-three-routes-market", "content/briefings/brief-random-road-three-routes-market-v01.jpg"},
      {"random-small-toll-collector", "content/briefings/brief-random-small-toll-collector-v01.jpg"},
      {"random-splintered-trunk-pass", "content/briefings/brief-random-splintered-trunk-pass-v01.jpg"},
      {"random-stoneshelf-pass", "content/briefings/brief-random-stoneshelf-pass-v01.jpg"},
      {"random-walking-campfire", "content/briefings/brief-random-walking-campfire-v01.jpg"},
      {"random-whispering-reeds", "content/briefings/brief-random-whispering-reeds-v01.jpg"},
      {"random-encounter-7", "content/briefings/brief-random-encounter-7-v02.jpg"},
      {"random-encounter-1", "content/briefings/brief-random-amanita-glade-v01.jpg"},
      {"random-encounter-10", "content/briefings/brief-random-amanita-glade-v01.jpg"},
      {"random-encounter-2", "content/briefings/brief-random-hollow-root-den-v01.jpg"},
      {"random-encounter-4", "content/briefings/brief-random-river-rope-ambush-v01.jpg"},
      {"random-encounter-5", "content/briefings/brief-random-road-three-routes-market-v01.jpg"},
      {"random-encounter-6", "content/briefings/brief-random-plains-sunken-ford-v01.jpg"},
      {"random-encounter-8", "content/briefings/brief-random-encounter-7-v01.jpg"},
      {"random-encounter-9", "content/briefings/brief-random-encounter-3-v01.jpg"},
      {"random-forest011-cedar-glade", "content/briefings/brief-random-encounter-13-v01.jpg"},
      {"random-forest011-hemlock-trail", "content/briefings/brief-random-encounter-3-v01.jpg"},
      {"random-forest011-hollow-grove", "content/briefings/brief-random-amanita-glade-v01.jpg"},
      {"random-forest011-needle-crossing", "content/briefings/brief-random-hollow-pine-basin-v01.jpg"},
      {"random-icelands-i1", "content/briefings/brief-random-coldwind-saddle-v01.jpg"},
      {"random-icelands-i2", "content/briefings/brief-random-coldwind-saddle-v01.jpg"},
      {"random-icelands-i3", "content/briefings/brief-random-bell-beneath-ice-v01.jpg"},
      {"random-icelands-i4", "content/briefings/brief-random-icelands-blue-antlers-v01.jpg"},
      {"random-icelands-i6", "content/briefings/brief-random-small-toll-collector-v01.jpg"},
      {"random-icelands-i7", "content/briefings/brief-random-plains-old-stones-grey-v01.jpg"},
      {"random-icelands-i8", "content/briefings/brief-random-bell-beneath-ice-v01.jpg"},
      {"random-icelands-i9", "content/briefings/brief-random-coldwind-saddle-v01.jpg"},
      {"random-icelands-i10", "content/briefings/brief-random-backward-hunt-v01.jpg"},
      {"random-icelands-i12", "content/briefings/brief-random-icelands-last-beacon-v01.jpg"},
      {"random-icelands-i13", "content/briefings/brief-random-small-toll-collector-v01.jpg"},
      {"random-icelands-i14", "content/briefings/brief-random-icelands-blue-antlers-v01.jpg"},
      {"random-photographic-grassland", "content/briefings/brief-random-plains-hill-patrol-v01.jpg"},
      {"random-photographic-meadow", "content/briefings/brief-random-plains-sunken-ford-v01.jpg"},
      {"random-photographic-prairie", "content/briefings/brief-random-plains-windgrass-v01.jpg"}};
  auto matchOwn = [&](const char* k) {
    if (id == k) return true;
    if (id.starts_with(k)) {
      const size_t kl = std::strlen(k);
      if (kl < id.size()) {
        for (size_t i = kl; i < id.size(); ++i)
          if (!std::isdigit(static_cast<unsigned char>(id[i]))) return false;
        return true;
      }
    }
    return false;
  };
  for (const auto& [k, v] : kOwn)
    if (matchOwn(k)) return std::filesystem::path(v);
  if (id.rfind("random-", 0) == 0) return std::filesystem::path("content/briefings/random-encounter-briefing.jpg");
  const char* art = classicBriefArt(id);
  if (!*art) return {};
  const std::filesystem::path name = std::filesystem::u8path(art).filename();
  std::error_code ec;
  for (const char* folder : {"content/briefings", "content/backdrops"})  // a briefing, or a background used as one (profundezas-bg)
    if (const std::filesystem::path here = std::filesystem::path(folder) / name; std::filesystem::exists(here, ec)) return here;
  return {};
}


}
int main() {
 std::ifstream f("work/terrain-repair-20261203/briefing-ids.txt"); std::string id; int unchanged=0, restored=0;
 while(std::getline(f,id)) {
  auto a=Before::briefArtFile(id,{}), b=After::briefArtFile(id,{});
  bool revised = id=="wisp-forest-revisited" || id.starts_with("wisp-forest-revisited-v02") || id.starts_with("wisp-forest-revisited-v03");
  if(revised) {if(b!=std::filesystem::path("content/briefings/brief-wisp-forest.jpg"))return 2;++restored;}
  else {if(a!=b){std::cerr<<id;return 3;}++unchanged;}
 }
 for(auto id:{"wisp-forest","wisp-forest012","wisp-forest-2","wisp-forest-2007","wisp-forest-revisited-v03"})
  if(After::briefArtFile(id,{})!=std::filesystem::path("content/briefings/brief-wisp-forest.jpg"))return 4;
 std::cout<<"PASS: "<<unchanged<<" other IDs unchanged; "<<restored<<" revision IDs restored; both Wisp briefings resolve original art.\n";
}
