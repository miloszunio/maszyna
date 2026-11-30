**What**

Roads > Profile (or P) opens a window with the road (grey) and the ground under it (brown) along the run of the whole road the
selected piece belongs to, on a grid in metres; the heights can be drawn stretched 1:1 to 1:50 or fitted to the window.

The nodes (the points where the pieces meet or end) are shown as dots: LMB selects one, Shift+LMB adds or takes out, a box
dragged over the graph selects a stretch, a node dragged up or down changes its height (Ctrl: finer). The selection is the
selection of the points in the view too, both ways. On the selected nodes, as one step of the history:
- level, at a height typed in or their average;
- one grade, from the first to the last, or a grade typed in from the first;
- a vertical curve of a given radius where the grade before the selection meets the one after it;
- over the ground by a given height (less than 0: a cutting);
- up or down by a given height;
- evened out between the first and the last.

The whole road can be evened out by the steepest grade and the smallest radii of the crests and the dips, set by hand or
by the class of the road (a field track to a motorway, about as the rules have them); its two ends stay, so it keeps
meeting the junctions. Where the ends are further apart in height than the grade set lets them be, the stretch is evened out
with the mean grade they need, and the status says so.

The heights are written into the ends of the pieces and the grades into their control vectors, which are kept as vectors
from the ends (a straight with none gets them made, so it can bend up and down).

**Why**

Roads are drawn in the top view over the heightmap, so their heights along the run could only be set point by point, without seeing the grades.

**How**

- `application/editormoderoadprofile.cpp`: the window and its operations, saved through the existing `road_points_apply` as one step of the history; nothing is written which the release can't read.
- `editor/editorRoadGrade.{hpp,cpp}`: the grade line worked out on its own, with nothing of the editor in it: the grade allowed between two ends, the evening out, the vertical curve. `tests/unit/test_road_grade.cpp` covers them, the road of the review among them (500 m climbing 50 m with 6% set).
- The fields of the window keep what is typed into them a finite number, and an operation refuses a value which isn't one.

**Tested**

- The base is `staging`; the branch merges cleanly into today's `staging`, and into `staging` with #375, #430 and #431 (its texts in `lang/editor_pl.po` are apart from theirs).
- GCC 13 in the CI configuration: today's `staging` (ddaef9a3) with this branch and the other open PRs of this fork merged in builds, and its unit tests pass (1375/1375; `staging` alone has 1225). This branch merged with `staging` on its own compiles.
- SonarQube Cloud: the quality gate passes. It isn't free of remarks: `render_road_profile_window()` is long (S3776), which doesn't fail the gate and is left as it is.
- **Not run in the editor yet.** It needs one pass by hand before the merge: drag, level, one grade, vertical curve, even out, undo and redo, a road which is a loop, and a road ending at a junction.
