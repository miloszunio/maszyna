The base is `staging` now, and the points left open are in c3d11674.

- @maj00r @jerrrrycho **The base**: changed to `staging`. Against it the PR is 5 commits in 15 files and merges cleanly into today's `staging`.
- @maj00r @jerrrrycho **`usable_step()` drops what is beyond 1 s**: `locomotive.h` now says that a call takes a second at most (`longest_step`) and that the caller advances a longer time in parts, or the locomotive falls behind the vehicle. `docs/steam_detailed.md` says the same.
- @jerrrrycho @maj00r **The water**: the injectors feed what the tender still holds, taken over the step, as the firing does with the coal. While the boiler takes no feed (under 3 bar, `boiler::takes_feed()`) they feed nothing, the tender keeps its water and the exhaust steam injector takes no steam. `feed_flow` is what reached the boiler.
- @jerrrrycho @maj00r **The blower below atmospheric pressure**: its flow has a floor of 0, so it no longer adds steam to a boiler under the pressure of the air.
- @jerrrrycho @maj00r **The blowdown**: the flow asked for is the one at the working pressure; a lower pressure drives less of it, by the square root as through an orifice, none drives none, and it can't take more than the water left. Held open it took the mass of the boiler under nothing before (−2·10⁷ kg in the new test, run on the old code).
- @jerrrrycho **The range under 0.6 bar** (your point 5 of 27 Nov): written down as a limit in `docs/steam_detailed.md`. Lighting up from cold isn't modelled.
- @jerrrrycho @maj00r **The tests**: "mass and energy" checks the energy now. New cases: the feed and its heat, no feed under 3 bar, the last of the water in the tender, the safety valves shutting again under their blowdown, the fusible plug, the cylinder cocks, `set_ambient()`, the blower and the blowdown at low pressure. 22 cases; the new ones fail on the code before this commit where they should.
- @jerrrrycho @maj00r **The reference figures**: `docs/steam_detailed_reference.json` holds what the Python model gives in fifteen steady states, every output of it. The boiler test takes its state and its figures from the first record. The Python model itself isn't added: it is kept with the Pt31 project, and the document says so and how the engine figures were made.
- @jerrrrycho @maj00r **The timing**: one simulated minute at 60 steps a second takes 1.0 s standing, 2.2 s at 5 km/h, 2.7 s at 60 km/h and 2.9 s at 100 km/h (one core of a 2.3 GHz Xeon, GCC 13 `-O3`). The table is in the description and in the document.
- @maj00r **`steam_detailed_doc.md`** moved to `docs/steam_detailed.md`.
- @maj00r **The failed "Linux x64 / GCC / AVX2" job**: the push of this commit ran the checks again on the new base.
- @jerrrrycho **The description**: rewritten for the new paths (`physics/steam/`), the base, the cost and the tests; the note that CI hadn't run is gone.

Verified with GCC 13: the library and its tests built on their own with `-Wall -Wextra` (no warnings, 22/22); in the CI configuration today's `staging` (ddaef9a3) with this branch and the other open PRs of this fork merged in builds, unit tests 1375/1375. MSVC and Sonar are CI's to show on this head.
