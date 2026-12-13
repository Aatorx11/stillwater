# Stillwater

A player changes bait while a fish is approaching. Should the change affect the fish already on screen? Stillwater keeps the current cast intact and applies the new rig on the next cast. The same simulation drives the underwater view and decides whether a fish lands or escapes.

This is the standalone C++ simulation and test suite from my desktop fishing prototype, developed with AI assistance. I focused on how equipment choices affect a cast, how the player can see those effects, and how the collection survives a restart. The three source files are unchanged from the project and use only the C++ standard library.

## Follow a cast

1. [FishingSim.h](FishingSim.h) separates the player's `selected` rig from the `active` one. A snapshot also carries the random state, current phase, fish positions and catch records.
2. In [FishingSim.cpp](FishingSim.cpp), `Sim::step` advances in 50 ms ticks. When casting begins, `transition` copies the selected rig and samples a species. Bait, depth and tackle influence the odds. Each tick updates the positions that the interface reads.
3. Landing a fish adds one record with a unique ID. Moving it into the aquarium updates the same record. `restore` checks the complete snapshot before replacing the live state, so a duplicate ID cannot leave half a collection loaded.

## Run the tests

From this directory in a Visual Studio Developer Command Prompt with C++20 support, run

```bat
cl /nologo /std:c++20 /EHsc /W4 /WX /utf-8 FishingSim.cpp FishingSimTests.cpp /Fe:FishingSimTests.exe
FishingSimTests.exe
```

All 13 tests passed with MSVC 14.44. [FishingSimTests.cpp](FishingSimTests.cpp) runs the same five minutes as one update, 18,000 frames and an irregular sequence of updates. It compares the random state, phases and catches. Other tests restore 10,500 synthetic fish and reject corrupt snapshots without changing the current collection.

The sample excludes the Unreal Engine application, graphics, sound and disk storage. The large collection test checks simulation logic only. Restoring a snapshot discards any fractional tick below 50 ms.

## Interface design tool

I used a separate [browser sketchpad](ui-sketch/README.md) to plan the fishing interface. Its standalone JavaScript module handles zoom, coordinate transforms and selection across overlapping shapes. The editor and simulation run independently.
