### What was wrong

The occupied cab is drawn after the depth that the reflection rays are traced through. A ray from a cab glass, or from a shiny part of the desk, went through the cab to the scenery outside and took the colour of the last frame there. That colour could be the inside of the cab, the view out or the glass itself, and it jumped from one to another as the camera moved. Seen from the side, the glass blinked.

### The change

`shade_surface()` in `light_common.glsl` (OpenGL 4.6 and Vulkan 1.4) skips the traced scene reflection on the parts of the occupied cab, where `cab_interior` is 1. The cab probe gives what those parts reflect. This holds in both paths:

- the plain one;
- the varnished one (`PBR_COAT`), where the condition goes into `tracing`, so neither the coat nor the base layer traces inside the cab.

In Vulkan the same condition also covers the ray-traced reflections, which go through it.

Everything outside the occupied cab reflects as before. This includes other vehicles, the outside of the own vehicle and the low-poly interiors.

### Compatibility

There is no new key and no asset change. Cab glasses and shiny desks stop showing the jumping reflection of the scenery and show the probe of the cab instead. That is the intended change of look, and it is a bug fix.

**With the cab probe off** (`gfx.cabprobe no`, or `gfx.cabprobe.reflections 0`), or before the probe is ready, the cab glass and the shiny parts of the desk now reflect only the environment map, where they had the flickering reflection of the scene before. That is a visible change for the players who turned the probe off.

### Tests

**A draft until it has been looked at in the game.** The shader validation of CI passes on both shader sets; C++ is unchanged. Still to check in the game:

- the cab glass of an EU07 / ET22 seen from the side with SSR on;
- a varnished (`PBR_COAT`) material in the cab;
- the same with the cab probe off.

The change was first seen working on the night test build of 28-29.11 on L053 (OpenGL 4.6). That build had no `PBR_COAT` path, so here the condition was merged into both paths by hand.

### gl46 / master

This is shader-only work on the new renderers, so it has no counterpart on `master`.
