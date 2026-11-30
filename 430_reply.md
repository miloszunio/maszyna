The points of 30 Nov are in 041aae0a.

- @maj00r @jerrrrycho **The simulator's own menu**: the descriptions of Debug mode, Quit, Logging, Screenshot, Log, ImGui Demo and Headlight config show only in the editor (`editor_description()` in `uilayer.cpp`, by `EditorModeFlag`). In driving mode the menu is as it was. The description of the PR says so.
- @maj00r @jerrrrycho **The Logging text**: it names the log file as it is with `MultipleLogs` too ("log.txt in the game folder, or a file for each run in the logs folder"), and the text of the Log window says "its log file".
- @maj00r @jerrrrycho **The Catenary work mode in the capsule**: `work_area_colour()` has its colour, the plate and the list of the modes have a fifth entry with F6, and the text says "F2 to F6". The description no longer says four modes or that the catenary is left out.
- @maj00r @jerrrrycho **The three descriptions without Polish**: `scene_description`, `layers_description` and `bank_description` are functions returning their `STR_C("...")`, and `lang/editor_pl.po` has the three entries. `msgfmt --check-format` passes and no msgid is repeated.
- @maj00r @jerrrrycho **`place_island()`**: an island with no room left is a pixel large instead of 0.
- @maj00r @jerrrrycho **Esc with a drawer open**: `editor_mode::on_key` leaves the Esc to the drawer (`editor_ui::drawer_takes_escape()`), so the tape or the route isn't dropped by the same press.
- @maj00r **The capsule doesn't wrap**: its tools go on in a second row where the window is too narrow, each row keeping the room of undo and redo. The layout of the islands takes the capsule as high as it was drawn (`editor_islands::input::capsule_height`), with a test.
- @maj00r **"Layers" and "Model sets"** in the green and the amber palettes are in the order of `staging` again.
- The line of `tests/unit/CMakeLists.txt` is apart from those #375 and #431 add, so the three merge into `staging` without a conflict, in any order.

Verified with GCC 13 in the CI configuration: today's `staging` (ddaef9a3) with this branch and the other open PRs of this fork merged in builds, unit tests 1375/1375; this branch merged with `staging` on its own compiles. MSVC and Sonar are CI's to show on this head. **Not looked at in the editor after this commit**: the Catenary plate, the capsule in two rows at 1366 px and the Esc with a drawer open are to be seen there, and the description lists them.
