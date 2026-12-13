#include "FishingSim.h"
#include <algorithm>
#include <cmath>
#include <functional>
#include <iostream>
#include <limits>
#include <set>
#include <stdexcept>

using namespace Fishing;
#define REQUIRE(x) do { if (!(x)) throw std::runtime_error(#x); } while (false)
static bool near(double a, double b) { return std::abs(a-b)<1e-7; }
static void same(const State& a, const State& b) {
    REQUIRE(a.rng==b.rng); REQUIRE(a.nextId==b.nextId); REQUIRE(a.phase==b.phase);
    REQUIRE(near(a.elapsed,b.elapsed)); REQUIRE(near(a.phaseTime,b.phaseTime));
    REQUIRE(near(a.hookDepth,b.hookDepth)); REQUIRE(near(a.fishX,b.fishX));
    REQUIRE(near(a.fishDepth,b.fishDepth)); REQUIRE(a.targetSpecies==b.targetSpecies);
    REQUIRE(a.catches==b.catches); REQUIRE(a.escaped==b.escaped);
    REQUIRE(a.fish.size()==b.fish.size());
    for (size_t i=0;i<a.fish.size();++i) {
        REQUIRE(a.fish[i].id==b.fish[i].id); REQUIRE(a.fish[i].species==b.fish[i].species);
        REQUIRE(near(a.fish[i].weight,b.fish[i].weight)); REQUIRE(a.fish[i].inTank==b.fish[i].inTank);
        REQUIRE(near(a.fish[i].caughtAt,b.fish[i].caughtAt));
    }
}
static State fullTank(size_t count) {
    State s; s.elapsed=30; s.nextId=count+1; s.catches=count;
    for(size_t i=0;i<count;++i) s.fish.push_back({i+1, static_cast<int>(i%3), 0.6, 24, false, 10});
    return s;
}
int main() {
    int passed=0, failed=0;
    const auto test=[&](const char* name, const std::function<void()>& body) {
        try { body(); ++passed; std::cout<<"PASS "<<name<<'\n'; }
        catch(const std::exception& e) { ++failed; std::cout<<"FAIL "<<name<<": "<<e.what()<<'\n'; }
    };
    test("autonomous captures receive unique IDs and enter aquarium", [] {
        Sim s; s.setRunning(true); s.step(120);
        REQUIRE(s.state.fish.size()>=2); REQUIRE(s.state.catches==s.state.fish.size());
        REQUIRE(s.tankCount()==s.state.fish.size());
        std::set<uint64_t> ids;
        for(const auto& f:s.state.fish) {
            REQUIRE(ids.insert(f.id).second); REQUIRE(f.id>0); REQUIRE(f.id<s.state.nextId);
            REQUIRE(f.weight>0); REQUIRE(f.length>0); REQUIRE(f.caughtAt<=s.state.elapsed);
        }
    });
    test("pause freezes simulation and resumes the same cast", [] {
        Sim s; s.setRunning(true); s.step(8.75); s.setRunning(false);
        const State before=s.state; s.step(100); same(before,s.state);
        s.setRunning(true); s.step(0.05); REQUIRE(s.state.elapsed>before.elapsed);
    });
    test("fixed step result does not depend on frame segmentation", [] {
        Sim one, frames, mixed; one.setRunning(true); frames.setRunning(true); mixed.setRunning(true);
        one.step(300);
        for(int i=0;i<18000;++i) frames.step(1.0/60.0);
        for(int i=0;i<1000;++i) { mixed.step(0.07); mixed.step(0.23); }
        same(one.state,frames.state); same(one.state,mixed.state);
    });
    test("invalid deltas do not corrupt progress", [] {
        Sim s; s.setRunning(true); s.step(3); const State before=s.state;
        s.step(-2); s.step(std::numeric_limits<double>::infinity()); s.step(std::numeric_limits<double>::quiet_NaN());
        same(before,s.state);
    });
    test("tackle changes apply at the next cast", [] {
        Sim s; s.setRunning(true); s.step(5);
        Rig updated{1,1,1,1,3.2}; s.setRig(updated);
        REQUIRE(s.state.selected.bait==1); REQUIRE(s.state.active.bait==0);
        REQUIRE(near(s.state.active.depth,1.5));
        for(int i=0;i<700 && s.state.active.bait!=1;++i) s.step(0.05);
        REQUIRE(s.state.active.bait==1); REQUIRE(near(s.state.active.depth,3.2));
        s.setRig({-1,8,9,2,std::numeric_limits<double>::quiet_NaN()});
        REQUIRE(s.state.selected.bait==1); REQUIRE(near(s.state.selected.depth,3.2));
    });
    test("bait and depth preferences affect suitability and catches", [] {
        Sim helper; Rig worm{0,0,0,0,1.5}, corn{1,1,1,1,3.2}, minnow{0,0,2,0,2.0};
        REQUIRE(helper.suitability(0,worm)>helper.suitability(0,corn));
        REQUIRE(helper.suitability(1,corn)>helper.suitability(1,worm));
        REQUIRE(helper.suitability(2,minnow)>helper.suitability(2,worm));
        Rig shallowCorn=corn; shallowCorn.depth=0.5;
        REQUIRE(helper.suitability(1,corn)>helper.suitability(1,shallowCorn));
        Rig weakCorn=corn; weakCorn.rod=0; weakCorn.line=0; weakCorn.hook=0;
        REQUIRE(helper.suitability(1,corn)>helper.suitability(1,weakCorn));
        Sim a,b; a.setRig(worm); b.setRig(minnow); a.setRunning(true); b.setRunning(true); a.step(1800); b.step(1800);
        const auto perch=[](const State& s) { return std::count_if(s.fish.begin(),s.fish.end(),[](const Fish& f){return f.species==2;}); };
        REQUIRE(perch(b.state)>perch(a.state));
    });
    test("underwater target approaches the active hook", [] {
        Sim s; s.setRunning(true);
        for(int i=0;i<500 && s.state.phase!=Phase::Approach;++i) s.step(0.05);
        REQUIRE(s.state.phase==Phase::Approach); REQUIRE(near(s.state.hookDepth,s.state.active.depth));
        const double x=s.state.fishX, depth=s.state.fishDepth;
        s.step(2);
        REQUIRE(s.state.fishX<x); REQUIRE(std::abs(s.state.fishDepth-s.state.hookDepth)<=std::abs(depth-s.state.hookDepth)+1e-7);
    });
    test("manual and bulk tank transfer are idempotent", [] {
        Sim s; s.state.autoStore=false; s.setRunning(true); s.step(120); s.setRunning(false);
        REQUIRE(s.state.fish.size()>=2); REQUIRE(s.tankCount()==0);
        REQUIRE(s.addToTank(s.state.fish.front().id)); REQUIRE(!s.addToTank(s.state.fish.front().id));
        REQUIRE(!s.addToTank(0)); REQUIRE(!s.addToTank(99999));
        REQUIRE(s.addAllToTank()==s.state.fish.size()-1); REQUIRE(s.addAllToTank()==0);
        REQUIRE(s.tankCount()==s.state.fish.size());
    });
    test("aquarium holds over ten thousand fish with no capacity cap", [] {
        Sim s; std::string error; REQUIRE(s.restore(fullTank(10500),error));
        REQUIRE(s.addAllToTank()==10500); REQUIRE(s.tankCount()==10500);
        s.setRunning(true); s.step(120); REQUIRE(s.tankCount()>10500);
        REQUIRE(s.state.fish.size()==s.state.catches);
    });
    test("restore rejects corrupted snapshots without partial mutation", [] {
        Sim s; std::string error; REQUIRE(s.restore(fullTank(2),error)); const State before=s.state;
        const auto reject=[&](State bad) { REQUIRE(!s.restore(bad,error)); REQUIRE(!error.empty()); same(before,s.state); };
        State bad=before; bad.fish[1].id=bad.fish[0].id; reject(bad);
        bad=before; bad.nextId=2; reject(bad);
        bad=before; bad.catches=5; reject(bad);
        bad=before; bad.fish[0].weight=std::numeric_limits<double>::quiet_NaN(); reject(bad);
        bad=before; bad.fish[0].caughtAt=31; reject(bad);
        bad=before; bad.fish[0].species=4; reject(bad);
        bad=before; bad.selected.depth=0; reject(bad);
        bad=before; bad.phase=static_cast<Phase>(50); reject(bad);
        bad=before; bad.phaseTime=bad.phaseDuration+1; reject(bad);
        bad=before; bad.fishX=-0.1; reject(bad);
        bad=before; bad.rng=0; reject(bad);
        bad=before; bad.nextId=std::numeric_limits<uint64_t>::max(); reject(bad);
        bad=before; bad.escaped=std::numeric_limits<uint64_t>::max(); reject(bad);
    });
    test("restored cast resumes deterministic simulation", [] {
        Sim source; source.setRunning(true); source.step(17.5);
        Sim restored; std::string error; REQUIRE(restored.restore(source.state,error)); REQUIRE(error.empty());
        source.step(120); restored.step(120); same(source.state,restored.state);
    });
    test("landing generates one ledger record per catch", [] {
        Sim s; s.setRunning(true);
        for(int i=0;i<4000 && s.state.phase!=Phase::Landed;++i) s.step(0.05);
        REQUIRE(s.state.phase==Phase::Landed); const auto count=s.state.catches;
        REQUIRE(count==s.state.fish.size()); s.step(0.5);
        REQUIRE(s.state.catches==count); REQUIRE(s.state.fish.size()==count);
    });
    test("every reachable phase can be restored", [] {
        Sim live; live.setRunning(true); std::set<Phase> seen; std::string error;
        for(int i=0;i<3000;++i) {
            live.step(0.05); seen.insert(live.state.phase);
            Sim restored; REQUIRE(restored.restore(live.state,error)); same(live.state,restored.state);
        }
        REQUIRE(seen.size()==6);
    });
    std::cout<<"RESULT "<<passed<<" passed, "<<failed<<" failed\n";
    return failed?1:0;
}
