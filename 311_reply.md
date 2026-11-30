The points of 24–30 Nov are in 10bbd22b. Sorry they sat without an answer.

- @maj00r **"Even out" puts the excess climb into the first sample**: the stretch is evened out with the grade set, or with the mean grade its ends need where they're further apart in height than that (`road_grade::allow()`). The ends stay. The status says when the grade was raised, with both figures. For the 500 m road climbing 50 m with 6% set, the old code leaves over 10 m of rise in the first 2 m, and the new one a line of 10%: both are in the test.
- @maj00r **The math in a header with unit tests**: `editor/editorRoadGrade.{hpp,cpp}` holds the grade allowed, the evening out and the vertical curve, with nothing of the editor in it; `tests/unit/test_road_grade.cpp` covers them. Where the grade set is enough, the operations give the same heights as before.
- @maj00r **The `InputFloat` fields**: height, grade, offset and shift keep what is typed a finite number in a range (`typed()`), and `road_profile_operation()` refuses a value which isn't finite.
- @maj00r **"One grade"** between two nodes less than 0.1 m apart along the road is refused with a message.
- @maj00r **The loop** is told by `kJoin` (0.5 m), the constant `ordered_chain` joins with.
- @maj00r **`m_road_profile` after a reload**: the window knows its road by its id as well as its address, so another road made at that address isn't taken for it.
- @maj00r **The `const_cast`** is gone (`parts()` has a const overload); **"The road forks"** is said only of a change which was made; **the Polish** is "Wyrównaj" in all the texts of evening out; **P** is in the list of the gestures of the roads.
- @maj00r **The description**: it no longer says "no issues"; it says the gate passes and that `render_road_profile_window()` is long.
- @jerrrrycho the texts of this PR in `lang/editor_pl.po` moved away from the place #375 adds its own at, so the two no longer conflict there, nor in `redo_last()`. Test merges of this branch with #375, #430 and #431 into today's `staging` have no conflict.
- @maj00r **The pass by hand in the editor** is still to do: drag, level, one grade, vertical curve, even out, undo and redo, a loop, a road ending at a junction. It is in the description as needed before the merge, and I'll report it here.

Verified with GCC 13 in the CI configuration: today's `staging` (ddaef9a3) with this branch and the other open PRs of this fork merged in builds, unit tests 1375/1375; this branch merged with `staging` on its own compiles. MSVC and Sonar are CI's to show on this head. **Not run in the editor.**
