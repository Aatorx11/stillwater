#include "FishingSim.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <unordered_set>

namespace Fishing {
namespace {
constexpr double FixedStep=0.05;
bool validRig(const Rig& rig) {
    return rig.rod>=0 && rig.rod<=1 && rig.line>=0 && rig.line<=1 &&
        rig.bait>=0 && rig.bait<=2 && rig.hook>=0 && rig.hook<=1 &&
        std::isfinite(rig.depth) && rig.depth>=0.5 && rig.depth<=4.0;
}
bool inRange(double value,double lo,double hi) { return std::isfinite(value) && value>=lo && value<=hi; }
double lerp(double a,double b,double t) { return a+(b-a)*t; }
}

const std::vector<Species>& species() {
    static const std::vector<Species> values={
        {"Crucian Carp",0.6,2.0,0,0.42,0xCBAE77},
        {"Common Carp",2.0,4.0,1,2.1,0xC27B42},
        {"Perch",1.1,2.8,2,0.65,0x7CA87B}
    };
    return values;
}
const char* phaseName(Phase p) {
    switch(p) {
    case Phase::Idle:return "Ready";
    case Phase::Casting:return "Casting";
    case Phase::Waiting:return "Waiting for fish";
    case Phase::Approach:return "Fish approaching";
    case Phase::Bite:return "Fish biting";
    case Phase::Reeling:return "Reeling in";
    case Phase::Landed:return "Catch landed";
    default:return "Unknown";
    }
}
double Sim::random() {
    // Persisted xorshift32 state makes the simulation independent of render rate.
    state.rng^=state.rng<<13; state.rng^=state.rng>>17; state.rng^=state.rng<<5;
    return static_cast<double>(state.rng)/4294967296.0;
}
void Sim::step(double dt) {
    if(!state.running || !std::isfinite(dt) || dt<=0 || dt>86400) return;
    remainder+=dt;
    const uint64_t steps=static_cast<uint64_t>(std::floor((remainder+1e-9)/FixedStep));
    remainder-=static_cast<double>(steps)*FixedStep;
    if(remainder<0 && remainder>-1e-8) remainder=0;
    for(uint64_t i=0;i<steps && state.running;++i) tick(FixedStep);
}
void Sim::setRunning(bool running) {
    state.running=running;
    if(running && state.phase==Phase::Idle) transition(Phase::Casting);
}
void Sim::setRig(Rig rig) {
    // UI entries are bounded; reject invalid external calls instead of creating NaNs.
    if(validRig(rig)) state.selected=rig;
}
bool Sim::addToTank(uint64_t id) {
    for(auto& fish:state.fish) if(fish.id==id) {
        if(fish.inTank) return false;
        fish.inTank=true; return true;
    }
    return false;
}
size_t Sim::addAllToTank() {
    size_t added=0;
    for(auto& fish:state.fish) if(!fish.inTank) { fish.inTank=true; ++added; }
    return added;
}
size_t Sim::tankCount() const {
    return static_cast<size_t>(std::count_if(state.fish.begin(),state.fish.end(),[](const Fish& f){return f.inTank;}));
}
double Sim::suitability(int index,const Rig& rig) const {
    if(index<0 || index>=static_cast<int>(species().size()) || !validRig(rig)) return 0;
    static const double baitScore[3][3]={{1.0,0.42,0.12},{0.42,1.0,0.10},{0.50,0.12,1.0}};
    const auto& kind=species()[static_cast<size_t>(index)];
    const double distance=std::max({kind.minDepth-rig.depth,rig.depth-kind.maxDepth,0.0});
    const double depthScore=std::max(0.12,1.0-distance*0.65);
    const double hookScore=rig.hook==(index==1?1:0)?1.0:0.72;
    const double strengthScore=index==1?0.70+0.15*rig.rod+0.15*rig.line:1.0-0.04*rig.line;
    return std::clamp(baitScore[index][rig.bait]*depthScore*hookScore*strengthScore,0.0,1.0);
}
void Sim::transition(Phase phase) {
    state.phase=phase; state.phaseTime=0;
    switch(phase) {
    case Phase::Idle: state.phaseDuration=1; break;
    case Phase::Casting: {
        state.active=state.selected;
        double weights[3],total=0;
        for(int i=0;i<3;++i) { weights[i]=0.025+std::pow(suitability(i,state.active),1.35); total+=weights[i]; }
        double pick=random()*total;
        state.targetSpecies=2;
        for(int i=0;i<3;++i) { pick-=weights[i]; if(pick<=0) { state.targetSpecies=i; break; } }
        state.phaseDuration=1.5; state.hookDepth=0; state.fishX=0.90;
        const auto& kind=species()[static_cast<size_t>(state.targetSpecies)];
        state.fishDepth=(kind.minDepth+kind.maxDepth)*0.5;
        break;
    }
    case Phase::Waiting: state.phaseDuration=10.0+std::floor(random()*41)*0.05; state.hookDepth=state.active.depth; break;
    case Phase::Approach: state.phaseDuration=4.0; break;
    case Phase::Bite: state.phaseDuration=1.0; state.fishX=0.47; state.fishDepth=state.active.depth; break;
    case Phase::Reeling: state.phaseDuration=4.5; break;
    case Phase::Landed: state.phaseDuration=2.0; state.hookDepth=0; state.fishDepth=0; break;
    }
}
void Sim::tick(double dt) {
    state.elapsed+=dt; state.phaseTime+=dt;
    const double t=std::clamp(state.phaseTime/state.phaseDuration,0.0,1.0);
    switch(state.phase) {
    case Phase::Idle:transition(Phase::Casting);return;
    case Phase::Casting:state.hookDepth=state.active.depth*t;break;
    case Phase::Waiting:state.hookDepth=state.active.depth;break;
    case Phase::Approach: {
        const auto& kind=species()[static_cast<size_t>(state.targetSpecies)];
        const double eased=t*t*(3.0-2.0*t);
        state.fishX=lerp(0.90,0.47,eased);
        state.fishDepth=lerp((kind.minDepth+kind.maxDepth)*0.5,state.active.depth,eased);
        break;
    }
    case Phase::Bite:state.fishX=0.47;state.fishDepth=state.active.depth;break;
    case Phase::Reeling:state.hookDepth=state.active.depth*(1.0-t);state.fishDepth=state.hookDepth;state.fishX=lerp(0.47,0.35,t);break;
    case Phase::Landed:break;
    }
    if(state.phaseTime+1e-9<state.phaseDuration) return;
    switch(state.phase) {
    case Phase::Casting:transition(Phase::Waiting);break;
    case Phase::Waiting:transition(Phase::Approach);break;
    case Phase::Approach:transition(Phase::Bite);break;
    case Phase::Bite:transition(Phase::Reeling);break;
    case Phase::Reeling: {
        const double chance=0.55+0.42*suitability(state.targetSpecies,state.active);
        if(random()<chance) {
            if(state.nextId>=std::numeric_limits<uint64_t>::max()-1 || state.catches==std::numeric_limits<uint64_t>::max()) {
                state.running=false; state.phaseTime=state.phaseDuration; return;
            }
            const auto& kind=species()[static_cast<size_t>(state.targetSpecies)];
            const double weight=kind.baseWeight*(0.55+random()*1.05);
            const double length=12.0+22.0*std::cbrt(weight);
            const Fish fish{state.nextId,state.targetSpecies,weight,length,state.autoStore,state.elapsed};
            state.fish.push_back(fish); ++state.nextId; ++state.catches;
            transition(Phase::Landed);
        } else { ++state.escaped; transition(Phase::Casting); }
        break;
    }
    case Phase::Landed:transition(Phase::Casting);break;
    case Phase::Idle:break;
    }
}
bool Sim::restore(const State& snapshot,std::string& error) {
    const auto fail=[&](const char* message) { error=message; return false; };
    if(!validRig(snapshot.selected) || !validRig(snapshot.active)) return fail("Invalid tackle configuration");
    const int phase=static_cast<int>(snapshot.phase);
    if(phase<0 || phase>static_cast<int>(Phase::Landed)) return fail("Invalid fishing phase");
    if(snapshot.rng==0) return fail("Random state must be nonzero");
    if(snapshot.nextId==0 || snapshot.nextId==std::numeric_limits<uint64_t>::max()) return fail("Invalid next fish ID");
    if(!std::isfinite(snapshot.elapsed) || snapshot.elapsed<0 ||
       !inRange(snapshot.phaseDuration,0.001,86400) || !inRange(snapshot.phaseTime,0,snapshot.phaseDuration+1e-7))
        return fail("Invalid simulation clock");
    if(!inRange(snapshot.hookDepth,0,4) || !inRange(snapshot.fishDepth,0,4) || !inRange(snapshot.fishX,0,1))
        return fail("Invalid underwater position");
    if(snapshot.targetSpecies<0 || snapshot.targetSpecies>=static_cast<int>(species().size())) return fail("Invalid target species");
    if(snapshot.catches!=snapshot.fish.size()) return fail("Catch count does not match ledger");
    if(snapshot.escaped>=std::numeric_limits<uint64_t>::max()-snapshot.catches) return fail("Catch counters would overflow");
    std::unordered_set<uint64_t> ids;
    ids.reserve(snapshot.fish.size());
    for(const auto& fish:snapshot.fish) {
        if(fish.id==0 || fish.id>=snapshot.nextId || !ids.insert(fish.id).second) return fail("Invalid or duplicated fish ID");
        if(fish.species<0 || fish.species>=static_cast<int>(species().size())) return fail("Invalid fish species");
        if(!std::isfinite(fish.weight) || fish.weight<=0 || !std::isfinite(fish.length) || fish.length<=0)
            return fail("Invalid fish dimensions");
        if(!inRange(fish.caughtAt,0,snapshot.elapsed)) return fail("Fish timestamp is outside simulation history");
    }
    state=snapshot; remainder=0; error.clear(); return true;
}
}
