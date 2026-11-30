## What

Standalone library for a detailed steam locomotive model (crank-angle resolution) in `physics/steam/`, namespace `steam::detailed`: IAPWS-IF97 steam tables, exact Heusinger (Walschaerts) valve gear, two-cylinder engine, boiler (grate, firebox, small tubes, large flues, superheater, draught) and a `locomotive` facade with auxiliaries and tender supplies. Port of the Pt31 reference model (Python), checked against it in unit tests.

## What this change does NOT do

- **The vehicle physics is untouched** (`physics/vehicle.h`, `physics/components/`): the integration is a change of its own. The library is built into `eu07_core` and tested, but the game does not call it, so nothing changes in the simulator, sceneries or vehicle files.
- No format changes (`.fiz`, `.scn`, `eu07.ini`), nothing to upload to SVN.

## Base

`staging`. Against it the change is 5 commits in 15 files, all of them the library, its tests and its document, plus the list of sources in `CMakeLists.txt`. It merges cleanly into today's `staging`.

## What the caller has to know

- `locomotive::step()` takes at most one second of the time it is given (`steam::detailed::longest_step`) and drops the rest: the code that calls it advances a longer time in parts of a second at most. A step that isn't a positive finite number changes nothing. This is said in `locomotive.h`.
- The coal and the water come out of the tender: with it empty the firing and the injectors give nothing. The injectors need some 3 bar in the boiler (`boiler::takes_feed()`); under it they feed nothing and take no water out of the tender, and `feed_flow` is what reached the boiler.
- The blowdown asked for is the flow at the working pressure: a lower pressure drives less of it, as through an orifice, and it ends with the water. The blower blows nothing without a pressure over the air outside.
- The boiler is a boiler in steam: its pressure is looked for from 0.6 bar absolute up, so lighting up from cold isn't modelled (`docs/steam_detailed.md`, Limits).

## Cost

One simulated minute of `locomotive::step()` at 60 steps a second, one core of a 2.3 GHz Xeon, GCC 13 `-O3`:

| Speed | Work for the minute | Share of one core |
| --- | --- | --- |
| standing, regulator shut | 1.0 s | 2% |
| 5 km/h, 80% cutoff | 2.2 s | 4% |
| 60 km/h, 30% cutoff | 2.7 s | 4% |
| 100 km/h, 25% cutoff | 2.9 s | 5% |

So a scenery can run it for a handful of locomotives at once, not for every one of them at a high time acceleration.

## Relation to #504

#504 (namespace `steam`) is a lumped model (single boiler volume, averaged cycle, Ty2 parameters). This PR is the other end of the scale: cycle integrated over crank angle, walls, grate, draught balance. Files and namespaces are disjoint (`physics/steam/` + `steam::detailed` here), so both can coexist; the lumped model can be tuned against the detailed one or use it as a reference. Which one the game runs, and which `.fiz` section it reads, is to be decided before either is wired in.

## Verification

- `tests/unit/test_steam_detailed.cpp` (22 cases): steam tables vs IAPWS, valve gear (cut-off, event order), engine vs reference model (≤1%), boiler vs steady state at 20 km/h / 50% (≤0.5%); the mass **and the energy** of the boiler, the feed, the safety valves shutting again, the fusible plug, the blower and the blowdown at low pressure, the cylinder cocks, the air of `set_ambient()`, the stores of the tender, bad time steps.
- The reference figures: the Python model is kept with the Pt31 project of the author, not in this repository. What it gives in fifteen steady states is in `docs/steam_detailed_reference.json`; the boiler test takes its state and figures from the first record. The engine figures come from runs of the engine of that model alone, with the inputs `run_engine()` of the test repeats.
- GCC 13 in the CI configuration: today's `staging` (ddaef9a3) with this branch and the other open PRs of this fork merged in builds, and its unit tests pass (1375/1375; `staging` alone has 1225). This branch merged with `staging` on its own compiles. The library and its tests also build on their own with `-Wall -Wextra` with no warnings.
- Documentation: `docs/steam_detailed.md`.
