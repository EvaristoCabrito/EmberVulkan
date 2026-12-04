#include "world/SceneData.h"
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>

static void require(bool condition, const char* message) {
  if (!condition) { std::cerr << "FAIL: " << message << '\n'; std::exit(1); }
}

int main() {
  const auto fixture = std::filesystem::path("build/video-cut/salazar-new-20261203/miss-reaction-fixture.json");
  {
    std::ofstream out(fixture);
    out << R"({"heroes":[
      {"key":"unconfigured","name":"Salazar","poses":[{"pose":"block","frames":3,"pace":[0,1,2]}]},
      {"key":"configured","name":"Any name","poses":[{"pose":"block","frames":3,"pace":[0,1,2],"onMiss":true}]},
      {"key":"uncut","poses":[{"pose":"block","onMiss":true}]},
      {"key":"disabled","poses":[{"pose":"block","frames":3,"pace":[0,1,2],"onMiss":false}]}
    ]})";
  }
  const auto heroes = ember::loadHeroes(fixture);
  require(heroes && heroes->size() == 4, "production loader reads the reaction metadata");
  require(!heroes->at(0).missReaction(), "a name or a block clip alone never activates a new reaction");
  const auto* reaction = heroes->at(1).missReaction();
  require(reaction && reaction->pose == "block" && reaction->onMiss, "explicit pose data selects the defense independently of the name");
  require(reaction->pace == std::vector<int>({0,1,2}), "the reaction keeps its complete source cadence");
  require(!heroes->at(2).missReaction(), "an uncut pose is never played");
  require(!heroes->at(3).missReaction(), "false keeps the existing behavior");
  std::cout << "PASS: production loader and opt-in miss reaction selection; unconfigured units unchanged\n";
}
