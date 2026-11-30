## What it does

The brush of the node bank (Surroundings → Brush) put one model under the cursor each time the cursor went the spacing further. It's two ways now:

- **Single model**: LMB puts one model at the cross drawn on the ground under the cursor.
- **Many models**: while LMB is held, models land in a **circle** of the radius chosen, along the path of the cursor (a new dab each half radius, or the spacing if that's more). The circle fills:
  - **at random**: a density in models a 100 m², none closer than the spacing;
  - **uniformly**: a grid of triangles as wide as the spacing, fixed to the world. A point of the grid where a model stands already (within half the spacing, whoever put it) gets no second one, so a second stroke over the same ground adds nothing; after a Ctrl+Z of the first the ground is filled again;
  - **feathered**: at random, fewer and fewer towards the edge.

  A whole stroke is **one step of the history** (Ctrl+Z takes it back as a whole), the way an array or a paste is. The step is made when the stroke puts its first model: a press which puts nothing (on the sky, with no model chosen) leaves the history and the steps to redo as they were.
- **Along a line** (with Many models): each LMB adds a point of a line on the ground, Backspace takes the last one back, Esc drops the line, and Enter puts the models along it, the whole line one step of the history. The models fill a band of the width chosen on each side of the line:
  - **regular**: in rows a spacing apart along the line and across it, every other row shifted by half, optionally jittered;
  - **irregular**: at random, a density in models a 100 m², none closer than the spacing, optionally fewer towards the edges.

  The size of the models can change towards the edges of the band (Size at the edges, in percent). One line puts 20000 models at most, and the status says when it stops there. A point clicked twice (a double-click) counts once.

Each model is **turned** (fixed angles about x, y, z, or random up to ± degrees about each: x and z tilt it, y turns it round) and **scaled** (fixed percent along x, y, z, or random ± percent, one for all the axes or each its own). The cross under the cursor and the circle of the brush are drawn on the ground (laid on the terrain).

The brush has its own turn now, so the rotation settings of the insert mode aren't shown with it any more; the insert mode keeps them.

**The density of a stroke**: the ground a stroke has gone over gets no more when its dabs overlap or the cursor comes back over it. So the same Density setting puts about a third of the models it did in the first versions of this PR on the ground a stroke covers, where every dab added its own share.

## How

- `editor/editorScatter.{hpp,cpp}`: engine-free, where the models of a dab go and the turn and the scale of each. The settings are bounded before they're used: a number typed into a field which isn't finite ("nan", "1e39") gives no place and no transform which isn't. `tests/unit/test_scatter.cpp` checks the circle, the spacing, the grid adding nothing twice, a second stroke over the models of the first, the feathered fill thinning out, the limit of a dab, the rows and the band of a line, a line bent back on itself, a doubled end point, the limit of a line, the ranges of the turn and the scale, and settings which aren't numbers.
- `application/editormodebrush.cpp`: the press, the stroke (an `Array` step of the history, looked up by its serial for each model it takes, so a step another key pushes while the button is held doesn't get the models of the stroke), the cross and the circle (with `screen_projection`).
- `brush_object_list` in `editoruipanels`: the settings and their widgets, which clamp what is typed into them (`ImGuiSliderFlags_AlwaysClamp`); `editor_ui::getSpacing()` gave way to `editor_ui::brush()`.
- Polish translations of the new strings.

## Deployment

- Nothing changes in the format of the scenery files: the models the brush puts are ordinary model nodes.
- **A model put with a scale other than 100% is saved with `scale x y z`, which the release 26.05.2 doesn't read**: it shows such a model at its own size. With the default settings of the brush (the scale fixed at 100%) nothing is written which the release can't read.
- The settings of the brush live in the editor UI only (Surroundings → Brush).
- Also in this PR, needed for the brush's °, ± and ² to show: on Windows `/utf-8` never reached the compiler. `set_target_properties(... COMPILE_OPTIONS ...)` for the PDB replaced the options the targets had, `/utf-8` with them, so the string literals of the sources with a BOM came out in the code page of the build machine (CP1252): °, ±, ², Polish letters and box drawing became question marks, and their lookups in the translations failed. Now the options are added with `target_compile_options`, and `/utf-8` is on `eu07_settings` as well. **This changes texts outside the brush too**, on Windows builds: "°C", "m²", the driver's box tables and the Polish of the crash report window show as written instead of as question marks.
- `Bezogonkow`'s table is `staging`'s (#94); this PR only adds the check of its size.

## Checked

- The base is `staging`; the branch merges cleanly into today's `staging`, and into `staging` with #311, #430 and #431.
- GCC 13 in the CI configuration: today's `staging` (ddaef9a3) with this branch and the other open PRs of this fork merged in builds, and its unit tests pass (1375/1375; `staging` alone has 1225). This branch merged with `staging` on its own compiles.
- **Not yet looked at in the editor** after the changes of 30 Nov: a second uniform stroke over the first, Del pressed while the button is held, a press on the sky with steps to redo.
