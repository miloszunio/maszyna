The points of 30 Nov are in a87a94d3.

- @maj00r @jerrrrycho **A second "uniform" stroke puts every model again**: fixed in the code. The uniform fill is told of the models which stand near the dab (`scatter::dab()`, `Standing`), and leaves a point of its grid alone where one stands within half the spacing. A second stroke over the same ground adds nothing; after a Ctrl+Z of the first the ground is filled again. `editorScatter.hpp` and the description say what the code does. There's a test for it.
- @maj00r **Dabs after a history step pushed mid-stroke**: the step of a stroke is looked up by its serial for each model (`editor_mode::brush_step()`), never taken for `m_history.back()`. With Del while LMB is held, the later models stay in the step of the stroke.
- @maj00r **An infinite value can reach the transform**: the settings are bounded where they're used (`sane()` in `editorScatter.cpp`), so a value which isn't a finite number gives no place and no transform which isn't; `grid_points()` gets a finite radius. All thirteen fields of the panel have `ImGuiSliderFlags_AlwaysClamp`. Tested with NaN, ±inf and 1e39 for every fill, the line and the look.
- @maj00r **The step and `g_redo.clear()` at the press**: the step is made when the stroke puts its first model, so a click on the sky or with no model chosen leaves the steps to redo.
- @maj00r @jerrrrycho **The description**: it says that the same Density puts about a third of the models it did, that `scale x y z` isn't read by 26.05.2, and that `/utf-8` changes texts outside the brush on Windows builds. The sentence on `Bezogonkow` is corrected: the table is `staging`'s, this PR adds the size check.
- @jerrrrycho **`emplace_back(Centre, radius)`** stays, as @maj00r notes for S6003.
- The lines this PR adds to `tests/unit/CMakeLists.txt` and to `redo_last()` are apart from those of #311, #430 and #431, so the four merge into `staging` without a conflict, in any order.

Not done: @maj00r the cost of undoing a step of 20000 models isn't measured.

Verified with GCC 13 in the CI configuration: today's `staging` (ddaef9a3) with this branch and the other open PRs of this fork merged in builds, unit tests 1375/1375; this branch merged with `staging` on its own compiles. MSVC and Sonar are CI's to show on this head. **Not looked at in the editor after this commit.**
