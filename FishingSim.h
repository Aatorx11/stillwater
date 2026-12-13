#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace Fishing {
enum class Phase { Idle, Casting, Waiting, Approach, Bite, Reeling, Landed };
struct Rig { int rod=0; int line=0; int bait=0; int hook=0; double depth=1.5; };
struct Fish { uint64_t id=0; int species=0; double weight=0; double length=0; bool inTank=false; double caughtAt=0; };
struct Species { const char* name; double minDepth; double maxDepth; int preferredBait; double baseWeight; uint32_t color; };
const std::vector<Species>& species();
const char* phaseName(Phase p);
struct State {
  uint32_t rng=20261009; uint64_t nextId=1; double elapsed=0;
  Rig selected, active; Phase phase=Phase::Idle;
  double phaseTime=0, phaseDuration=1, hookDepth=0, fishX=0.9, fishDepth=2;
  int targetSpecies=0; bool running=false, autoStore=true;
  uint64_t catches=0, escaped=0; std::vector<Fish> fish;
};
class Sim {
public:
  State state;
  void step(double dt);
  void setRunning(bool running);
  void setRig(Rig rig);
  bool addToTank(uint64_t id);
  size_t addAllToTank();
  size_t tankCount() const;
  double suitability(int speciesIndex, const Rig& rig) const;
  // Restore validates a complete snapshot before replacing state; rejects corrupt records.
  bool restore(const State& snapshot, std::string& error);
private:
  double remainder=0;
  double random();
  void tick(double dt);
  void transition(Phase phase);
};
}
