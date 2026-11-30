## What

The glare of a light was drawn all or nothing, only where an occlusion query of an earlier frame saw the point of the light. In falling snow or rain, a flake passing the point of a light a few pixels across hides it for a frame or two. The glare of a signal then blinked on and off, which looks like a signal out of order.

Now, on the per-instance queries of #374:

- the query only says whether the point was seen;
- the glare follows that answer over time (`gfx::glare_fade()`, `rendering/common/glarefade.h`): it comes up in 0.12 s once the light is seen and goes down in 0.6 s once it isn't;
- the state is kept with the records the renderers keep for each point of light and model instance, so signals sharing a model fade separately: OpenGL 4.6 steps `glare_visibility::shown` once a frame per point, Vulkan 1.4 keeps `glare_state` per point and steps it where the results of the queries are read (`read_glare_results()`).

A light hidden behind a building still loses its glare, just not instantly. A light first seen while hidden starts with no glare, so it doesn't flash.

## Setting

`gfx.lights.glare.fade` in `eu07.ini`, **on by default**: it is a fix of the blinking. With `no` both renderers draw the glare as `staging` does, all or nothing by the last query.

## Behaviour with the fade on

- The glare of a light that has just become hidden fades out over 0.6 s instead of vanishing at once, and comes back in 0.12 s.
- Vulkan: a point with no result of a query for a few frames (first seen, or back in view) draws no glare until a query has seen it; then it comes up in 0.12 s.
- Vulkan: a point past the 1024 occlusion queries of a frame gets none, and its glare is drawn whole.
- The records of the points nothing was heard of for 600 frames are dropped, on both renderers, and all of them on a scenery load.

With the fade off Vulkan settles and drops nothing: a point left without a query keeps its last answer, and the answers are kept for as long as the scenery is there, as on `staging`.

No data changes.

## Checked

- GCC 13 in the CI configuration: today's `staging` (ddaef9a3) with this branch and the other open PRs of this fork merged in builds, and its unit tests pass (1375/1375; `staging` alone has 1225). This branch merged with `staging` on its own compiles, `tests/unit/test_glare_fade.cpp` among them (the fade is clamped and safe against NaN).
- Sonar: the key is read by `ConfigParse_gfx_lamps()`, a parser under the complexity limit, so `ConfigParse_gfx_sky()` isn't touched; S2209 and S6004 in `vulkan14scene.cpp` fixed.
- **Not yet looked at in the game.** The blinking was seen at night in a snowstorm on L053, and that test ran before this change. It needs a look in the same conditions before the merge.
