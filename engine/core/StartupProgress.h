#pragma once

// What the game is doing while the loading screen waits (the user, 2026-12-01, the game stuck on "PREPARANDO GRAFICOS..." for
// minutes: "eu preciso saber que processos estao travando, essa tela precisa ser informativa"). The pipeline builder
// (rhi/Pipeline.cpp) names each shader the GPU driver is compiling; the boot splash (apps/sandbox/main.cpp) shows it, its time,
// and the programs using the PC's processor right now.

#include <string>
#include <vector>

namespace ember::startup {

void beginStep(const std::string& name);
void endStep(double ms);

struct Snapshot {
  std::string step;     // empty between steps
  double stepMs = 0.0;  // how long the current step has run
  int done = 0;         // steps finished so far
  std::string slowName; // the slowest finished step
  double slowMs = 0.0;
};
Snapshot snapshot();

struct CpuUse {
  std::string name;  // program file name (several copies grouped)
  int count = 0;
  double percent = 0.0;  // share of the whole PC
};
struct CpuReport {
  double totalPercent = -1.0;  // -1 until two samples exist
  std::vector<CpuUse> top;     // busiest first
};
// Sampled at most every 2 s; call from one thread only (the splash).
CpuReport cpuReport();

}  // namespace ember::startup
