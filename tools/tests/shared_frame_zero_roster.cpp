#include "world/SceneData.h"
#include "world/SharedFrameZero.h"
#include <algorithm>
#include <cstdlib>
#include <iostream>

void require(bool ok, const char* why) {
  if (!ok) { std::cerr << "FAIL: " << why << '\n'; std::exit(1); }
}
int main() {
  const auto heroes = ember::loadHeroes("build/scenes/roster.json");
  require(heroes.has_value(), "game roster loads through the production loader");
  const auto v3 = std::find_if(heroes->begin(), heroes->end(), [](const auto& h) { return h.key == "isoldeV3"; });
  const auto v1 = std::find_if(heroes->begin(), heroes->end(), [](const auto& h) { return h.key == "isoldeV1"; });
  require(v3 != heroes->end() && v1 != heroes->end(), "both approved Isoldes exist");
  const auto* idle = v3->find("idle");
  const auto* original = v1->find("idle");
  const auto* hit = v3->find("hit");
  require(idle && original && hit, "idle and complete hit exist");
  require(idle->fromZero && idle->frameZeroIn && idle->frameZeroOut, "V3 idle enables the shared connection");
  require(!original->frameZeroIn && !original->frameZeroOut, "V1 playback was not changed");
  require(idle->set == original->set && idle->clip == original->clip && idle->pace == original->pace, "approved idle art and cadence are unchanged");
  require(hit->frameZeroIn && hit->frameZeroOut && hit->frames == 94 && hit->pace.size() == 940, "complete 0-93 hit reaches the game loader");
  require(ember::sharedZeroArrival(hit->pace, hit->frames, hit->frames) == 930, "native hit preserves all motion until its last F0");
  require(ember::sharedZeroRedundantLead(hit->pace, hit->frames) == 0, "no original leading movement is removed");
  require(!v3->find("cast")->frameZeroIn, "old casting is not falsely declared a verified new import");
  std::cout << "PASS: production roster loader, unchanged V1 idle, complete V3 hit, opt-in connection metadata\n";
}
