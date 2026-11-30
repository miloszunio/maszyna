## What changes

- Light and dark palettes with rounded, padded elements. Their accent is the colour of the current work mode: Surroundings, Tracks, Roads, Terrain and Catenary (F2 to F6).
- In both palettes the windows float over the 3D view as islands, and the menus follow them.
- `ui::rest_description`: a longer description of a menu entry or a tool, shown when the cursor rests on it for 3 s.
- The capsule shows the work mode, and a tool's name and key at once. After 3 s a large tooltip says how the tool works, for every tool of the capsule and the rail. In a window too narrow for all the tools in one row (the tracks with More at 1366 px) they go on in a second row, and what is under the capsule moves down.
- Every entry of the main menu of the editor says how it works when the cursor rests on it.
- Quit stays in the General menu of the editor (there is no "Close the editor" in the File menu).
- Esc puts an open drawer of the rail away, and only that: the tool keeps what it has going (the tape, the route) for the next Esc.
- `lang/editor_pl.po`: the Polish translations of the texts this pull request adds, nothing else.

## The simulator

**Nothing changes in the simulator.** The General, Tools and Windows menus are shared with the driving mode: their entries get the 3 s descriptions only in the editor (`EditorModeFlag`), and the menu of the simulator is as it was. No file format and no asset changes.

## Checked

- The base is `staging`; the branch merges cleanly into today's `staging`, and into `staging` with #311, #375 and #431 (the lines of `tests/unit/CMakeLists.txt` are apart).
- The `ficzery2` version of this work is on `feat/editor-ui-refresh`. This branch is its `staging` counterpart, with the GeoTools mode and the warning caption left out because `staging` doesn't have them; their translations are left out of `editor_pl.po` too.
- Every text the code of this pull request adds has its Polish translation, `scene_description`, `layers_description` and `bank_description` among them (each stands in its `STR_C()` now); no entry of `editor_pl.po` is repeated and `msgfmt --check-format` passes.
- GCC 13 in the CI configuration: today's `staging` (ddaef9a3) with this branch and the other open PRs of this fork merged in builds, and its unit tests pass (1375/1375; `staging` alone has 1225). This branch merged with `staging` on its own compiles; `tests/unit/test_editor_islands.cpp` covers the layout of the islands, the capsule in two rows among them.
- **Not yet looked at in the editor** after the changes of 30 Nov: the Catenary plate of the capsule and its colour, the capsule in two rows at 1366 px, Esc with a drawer open while laying a track.
