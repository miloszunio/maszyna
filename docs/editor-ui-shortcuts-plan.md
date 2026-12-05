# Editor keyboard shortcuts: Alt+Shift template — handoff / implementation plan

Branch: `editor-ui-ergonomics` (`staging` + upstream PR #678, `feat/editor-track-domain-staging`, plus commit `bf61c05`
which already separated the Level/Fields icons from Profile/Grass).

This doc exists because the work was scoped from a cloud session with no GPU/display (can read and edit code, cannot
build, run the editor, or click through it). It hands the implementation + the only real check — a local build and a
run of the editor — to a session that has CLion/MSVC and can actually see the result.

## Decision already made (confirm before starting if anything below looks wrong)

- `Ctrl+C`, `Ctrl+V`, `Ctrl+Z`, `Ctrl+Y`, `Ctrl+S`, `Esc` keep doing exactly what they do today. They are *reserved*,
  not banned: no *new* function may be bound to them, and nothing here is meant to touch their current behaviour.
- New template for every shortcut that is not a "field of work" (see below): **`Alt+Shift+<Letter>`**. Not
  `Ctrl+Alt+<Letter>` — on a Polish keyboard `Ctrl+Alt` is what AltGr sends, so that template would collide with typing
  `ą ć ę ł ń ó ś ź ż` in every text field (track/station names, search boxes, ...). Confirmed with the user.
- "Functions główne / top-level" = the 5 fields of work, which already sit on `F2`-`F6` (see inventory below) — this
  part of the rule is already satisfied, nothing to do there. Everything inside a field of work (every tool/tab) is
  "podrzędne" and gets the `Alt+Shift+<Letter>` treatment.

## Where the actual key handling lives (two layers — both need editing, not just one)

1. **Display/tooltip layer**: the `key` string shown in the tool card, the toolbar tooltip and the "Keyboard
   shortcuts" window. This is just a label.
2. **Dispatch layer**: what GLFW key + modifier actually triggers the action. For Tracks this is
   `editor_mode::track_shortcut(int Key)` in `application/editormodetrack.cpp:581` — it derives the GLFW key straight
   from `mode.key[0]` (`key != GLFW_KEY_A + (mode.key[0] - 'A')`), so changing only the display string does **not**
   change what fires; the matching logic itself needs to check the modifier.
   It's called from the big keyboard switch in `application/editormode.cpp`, inside
   `void editor_mode::on_key(int Key, int Scancode, int Action, int Mods)` (starts at `editormode.cpp:8386`). The
   call site at `editormode.cpp:8444` is gated by `!anyModifier` (defined at `editormode.cpp:8393` as
   `Mods & (GLFW_MOD_SHIFT | GLFW_MOD_CONTROL | GLFW_MOD_ALT)`) — i.e. today every one of these shortcuts fires only
   with **no** modifier held. Moving Tracks to `Alt+Shift+<Letter>` means: pull the `track_shortcut(Key)` call out from
   under `!anyModifier` into a new branch gated on `Mods == (GLFW_MOD_ALT | GLFW_MOD_SHIFT)`, and drop the stray
   `(Mods & (GLFW_MOD_CONTROL | GLFW_MOD_ALT)) == 0` guard at `editormode.cpp:8431` that currently also blocks modified
   presses from reaching track code via `typed_key`.
   Terrain, Roads, Surroundings and Catenary tool-switching have **no** dispatch today (toolbar clicks only, except
   Surroundings' `1`-`5` digit keys handled directly in the same switch, `editormode.cpp:8464`-`8468`, also gated by
   `!anyModifier`) — for these there is nothing to "move", just a new handler to add.

## Already-reserved keys found while reading the dispatcher (do not reassign these either)

Found in the same `on_key` switch / nearby code, not in the user's original blacklist but load-bearing in the same way:
`Q` `W` `E` `R` (gizmo translate/rotate/scale/local-space toggle, `editormode.cpp:8451`-`8454`), `O` (ortho toggle),
`M` (tape measure tool / `Ctrl+M` minimap), `H` (throw the selected switch, `track_shortcut`), `Y` (ride the track under
the cursor), `B` (bend tool outside Tracks — inside Tracks, `B` is already "Posts", see inventory). `F1`-`F6`, `F9`,
`F10`, `F11` are fields-of-work/app chrome (see inventory). None of these should become `Alt+Shift+<same letter>` for
a *different* function, to avoid a shortcut that's one modifier away from doing something else entirely.

## Current-state inventory

### Fields of work (already top-level, on F-keys — leave as is)

| Field | Key | Source |
|---|---|---|
| Surroundings | F2 | `editormode.cpp:8458` |
| Tracks | F3 | `editormode.cpp:8459` |
| Roads | F4 | `editormode.cpp:8460` |
| Terrain | F5 | `editormode.cpp:8461` |
| Catenary | F6 | `editormode.cpp:8462` |

App chrome, also leave as is: `F1` shortcuts list, `F9` log, `F10` quit, `F11` leave editor (all `editormode.cpp`
~8456-8474 and `render_shortcuts_window`, `editormode.cpp:7447`). `F7`, `F8`, `F12` are free, unused anywhere.

### Tracks — `editor_mode::track_modes()`, `application/editormodetrack.cpp:486` (17 entries)

| Tool | Current key | Proposed | Note |
|---|---|---|---|
| Select | Esc | Esc (unchanged) | reserved, standard cancel-to-select |
| Lay track | L | Alt+Shift+L | |
| Plan | G | Alt+Shift+G | `track_shortcut` also aliases `C` to `G` (`editormodetrack.cpp:596`) — carry that alias over, or drop it; decide while testing |
| Switch | T | Alt+Shift+T | |
| Parallel | N | Alt+Shift+N | |
| Turntable | U | Alt+Shift+U | |
| Signals | I | Alt+Shift+I | |
| Station | — | Alt+Shift+S | no shortcut today |
| Station signals | — | Alt+Shift+Y | no shortcut today — pick a free letter, not fixed on this one |
| Line block | — | Alt+Shift+K | no shortcut today |
| Kilometrage | X | Alt+Shift+X | |
| Catenary (tab, same destination as the F6 field) | F6 | F6 (unchanged) | this is the top-level field jump reused inside the list, not a submenu shortcut — leave it |
| Posts | B | Alt+Shift+B | |
| Profile | P | Alt+Shift+P | |
| Speed | V | Alt+Shift+V | |
| Joints | J | Alt+Shift+J | |
| Norms | — | Alt+Shift+R | no shortcut today — pick a free letter |

### Terrain — `editor_mode::terrain_tool_entry()`, `application/editormodeviewport.cpp:367` (13 entries, none has a key today)

Select, Chunks, Sculpt, Smooth, Level, Paint, Point spacing, Water, Restore terrain, Area fill, Holes, Grass, Fields —
pick 13 distinct free letters, e.g. first letter of the label where free, a different one where it collides with
Tracks' or another field's own set (letters only need to be unique **within** a field of work, since the field itself
is already chosen by F2-F6 before any of these fire).

### Roads — `editor_mode::road_tool_entry()`, `application/editormodeviewport.cpp:341` (3 entries, none has a key today)

Select (default), Build (`Tool==1`), Place (`Tool==2`).

### Surroundings — `editor_mode::surroundings_tool()`, `application/editormodeviewport.cpp:317` (5 entries, currently digit keys `1`-`5`)

Select=1, Insert=2, Brush=3, Area fill=4, Copy to bank=5 — also bound directly in the `on_key` switch
(`editormode.cpp:8464`-`8468`), guarded `ui()->mode() != nodebank_panel::TRACK`. Same move as Tracks: out from under
`!anyModifier`, onto `Alt+Shift+<Letter>`.

### Catenary pages — `application/editormodeviewport.cpp:223` (3 entries, none has a key today)

Poles, Gantries, Wires.

## Other things that must be kept in sync once the letters are decided

- The "Keyboard shortcuts" window, `editor_mode::render_shortcuts_window()`, `application/editormode.cpp:7447`.
- The tutorial / first-steps lesson buttons that print the key in the label, e.g. `"Lay track (L)"`,
  `"The switch tool (T)"`, `"The plan tool (G)"`, `"The profile tool (P)"`, `"The signals tool (I)"` —
  `application/editormode.cpp:7355`-`7402`.
- `lang/editor_pl.po` — every tooltip/label string that names a key changes its English source string, so it needs a
  fresh Polish translation (not just a reflow of the old one).

## Two missing icons, not just duplicates (found during the icon audit, not yet fixed)

`icon::count` is used as a deliberate "no icon yet" placeholder for two real terrain tools: **Point spacing** and
**Water** (`application/editormodeviewport.cpp:272` and `:288` in `terrain_tool_entry`, and `:389` region in
`work_area_tools`). These need actual icons drawn in `editor/icons/editor_icons.py` (see `level`/`field` added in
`bf61c05` for the pattern: a short function using `line`/`poly`/`circle`/`dashed`, a one-line comment on the visual
idea, appended to `ICONS`, then regenerate `editor_icons.png` with `python3 editor_icons.py` from
`editor/icons/`) and a new enum value appended to `editor/editorIcons.hpp`, same way.

## Build & check, locally (not possible from the cloud session that wrote this plan)

- `git fetch && git checkout editor-ui-ergonomics && git pull`, then fill submodules (`git submodule update --init
  --recursive` — a fresh checkout has them empty and won't build without this).
- Configure/build per the project's normal CMake flow (MSVC in CLion, or GCC 13 if checking the Linux side locally);
  confirm `Unit tests: N/N passed` at the end of the build.
- Run the editor, open the "Keyboard shortcuts" window (`F1`) and visually confirm no two rows show the same chord.
- Press through the new `Alt+Shift+<Letter>` bindings in each field of work and confirm each opens the right tool and
  that typing those same letters into a text field (track name, search box) still works normally, since `Alt+Shift` on
  a Polish layout isn't used for diacritics — worth double-checking on an actual Polish keyboard, which this plan
  wasn't able to do.
- `EU07_EDITOR_SELFTEST` scripts call tools by name (`lay`, `select`, ...), not by simulating key presses, so they
  should be unaffected by this change — but worth a run to be sure nothing secretly relied on a key constant.
