## Summary

Adds a flashlight the player can switch on and off with **Ctrl+Shift+F**. It lights a cone of neutral white light where the camera looks: in the cab, outside the vehicle and in the free camera, at night and by day. It is meant for walking along the train, checking the vehicle and finding one's way on dark platforms and in depots.

## Shortcut

| Key | Command | Action |
|---|---|---|
| **Ctrl+Shift+F** | `flashlighttoggle` | Switches the flashlight on or off |

The binding is a default in the code (`driverkeyboardinput.cpp`). Ctrl+Shift+F is free in the code defaults and in the `eu07_input-keyboard.ini` the game ships with (Ctrl+Shift+L there is `motorconnectorsclose`).

**A player's own binding of that key wins.** A player's `eu07_input-keyboard.ini` doesn't list the new command, so the default applies. Where that file gives Ctrl+Shift+F to another command, `yield_default()` leaves the flashlight without a key, so the command of the file goes on working, and the log says so. To bind the flashlight to another key, add a line such as `flashlighttoggle ctrl shift k` to `eu07_input-keyboard.ini`.

## Implementation

- **Command**: `user_command::flashlighttoggle`, appended at the end of the enum and of the description table, so the numbers of the existing commands don't change. It is an **entity** command, taken by the camera of the player (`TCamera::OnCommand()`, through `toggle_flashlight()`), so it stays on the machine it was given on and isn't sent to the other players of a network game. It toggles `Global.flashlight` on key release.
- **Light**: `gfx::local_lights` adds one more light to the clustered lighting while the flashlight is on. It is a spot light along the line of sight, shining from where the right hand would hold it (35 cm below and 25 cm to the right of the eye), so the shadows it casts can be seen beside the objects. The cone is 16° from its axis, at full brightness within 8°. The colour is neutral white, and the range is about 20 m.
- **Shadows**: the flashlight has a shadow slot of its own after those of the scenery lamps (`local_shadows`). It is kept out of the picking of the lamps and its redraws are outside their per-frame budget, so the lamps of the scenery get their maps as before. The map is redrawn as the flashlight moves.
- The flashlight works through `gfx::local_lights`, which both the OpenGL 4.6 and the Vulkan 1.4 renderers take their local lights from. It needs `gfx.lights.clustered`, as every local light does: turned on with `gfx.lights.clustered` off it lights nothing, and a line in the log says so.

## Behaviour and compatibility

- Off at the start, not kept between runs. Nothing changes until the player presses the key.
- No change to any data format or setting, and no change to the SVN data.
- With the flashlight on, its shadow map is redrawn on every frame the camera moves, outside any budget. That costs some frame time in dense scenery, and only while the flashlight is on. A single projected map for the 16° cone would be cheaper; that is left for a follow-up.

## Base

`staging`. Against it the change is 7 commits in 12 files. It merges cleanly into today's `staging`, and into `staging` with #431: the flashlight is added in `local_lights::gather()` apart from the place #431 adds the arcs of the pantographs in.

## Testing

- GCC 13 in the CI configuration: today's `staging` (ddaef9a3) with this branch and the other open PRs of this fork merged in builds, and its unit tests pass (1375/1375; `staging` alone has 1225). This branch merged with `staging` on its own compiles. `tests/unit/test_camera.cpp` has a case for the toggle (the key going up switches it, a press and the repeats don't, with `gfx.lights.clustered` off too).
- Checked in game (OpenGL 4.6, L053 night scenario) before the rework of the shadows: the key switches the light on and off, and the cone follows the view.
- **Not yet checked in the game**: the light from the cab through its windows, the shadows of the flashlight with their own slot, and the Vulkan renderer.
