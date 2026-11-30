Everything left from the reviews of 30 Nov is in 1e3c9b9c, and the base is `staging` now.

- @jerrrrycho @maj00r **The base**: changed to `staging`. Against it the PR is 7 commits in 12 files, and it merges cleanly into today's `staging`.
- @jerrrrycho @maj00r **The description**: rewritten. It says Ctrl+Shift+F (the title too), that a player's own binding of that key wins (`yield_default()`), that the command is an entity one, and that the flashlight has a shadow slot of its own. The line about `staging` having no local lights is gone.
- @maj00r **S3776 in `TCamera::OnCommand`**: the toggle is in `toggle_flashlight()`, so the handler has the complexity it had before the flashlight.
- @maj00r **`gfx.lights.clustered 0`**: turned on with the clustered lights off, the flashlight writes one line to the log saying it lights nothing while that setting is off. It still toggles, so it works as soon as the setting is back.
- @maj00r **`add_flashlight()`** is private.
- @jerrrrycho **The conflict with #431 in `gather()`** (your note of 24 Nov): the flashlight is now added right after the lights of the cab, apart from the place #431 adds the arcs in. The lights are sorted after they're gathered, so the order they're added in changes nothing. A test merge of this branch and #431 into today's `staging` has no conflict.
- A test of the toggle is in `tests/unit/test_camera.cpp`: the key going up switches it, a press and the repeats don't, with the clustered lights off too.

Not done here:
- @jerrrrycho @maj00r **The light through the cab windows and the Vulkan path** are still not checked in the game; I'll report them here once they are.
- @jerrrrycho **A single projected map for the cone** stays a follow-up; the description says what the map costs now.

Verified with GCC 13 in the CI configuration: today's `staging` (ddaef9a3) with this branch and the other open PRs of this fork merged in builds, unit tests 1375/1375; this branch merged with `staging` on its own compiles. MSVC and Sonar are CI's to show on this head. Not run in the game after this commit.
