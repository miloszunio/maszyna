The points of 30 Nov are in 574271e8.

- @maj00r @jerrrrycho **The Sonar gate (S3776)**: `gfx.lights.glare.fade` is read by `ConfigParse_gfx_lamps()`, a parser under the complexity limit, so this PR no longer touches `ConfigParse_gfx_sky()`. The same key, read the same way.
- @maj00r **S2209 and S6004**: `glare_result_frames` and `glare_keep_frames` are named by `vk14::scene_state`, and `fresh` is declared in the `if` that uses it.
- @maj00r **Vulkan with the fade off**: `settle_glares()` does nothing then. A point left without a query keeps its last answer and no answer is dropped, as on `staging`.
- @maj00r @jerrrrycho **The description**: rewritten. It names `gfx.lights.glare.fade` (on by default, a fix of the blinking), that with the fade on a Vulkan point with no recent result draws no glare until it's seen, that a point past the 1024 queries is drawn whole, and the dropping of the records after 600 frames.
- @maj00r @jerrrrycho **The test in the game in a snowstorm** is still to do; it is in the description as needed before the merge, and I'll report it here.

Verified with GCC 13 in the CI configuration: today's `staging` (ddaef9a3) with this branch and the other open PRs of this fork merged in builds, unit tests 1375/1375; this branch merged with `staging` on its own compiles. MSVC and Sonar are CI's to show on this head. Not run in the game.
