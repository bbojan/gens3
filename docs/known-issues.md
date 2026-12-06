# Known issues

Found by reading the original code. Items that ~~are struck through~~ are fixed in
this port; the rest are still present. The level itself was checked against the
loader's risks: it has no sub-materials, no out-of-range material IDs and only 3
enabled lights, so the original code runs it without hitting the crash bugs below.

## Crashes / undefined behaviour

- **Sub-materials share one diffuse map, which is freed several times.** The loader
  creates a single `CMapDiffuse` per `*MATERIAL` (`src/LoaderASE.cpp`, `eMaterial`).
  When each `*SUBMATERIAL` closes it is given that same pointer. Every `*BITMAP` inside
  the material therefore overwrites one shared object, so **all sub-materials of a
  multi/sub-object material end up with the last texture parsed**. On shutdown,
  `~CMaterial` and each `~CSubMaterial` then `delete` the same pointer (double free).
  The fix is to `new` a `CMapDiffuse` when a `*SUBMATERIAL` (or `*MAP_DIFFUSE`) begins.

- ~~**More than 8 enabled lights.** `SetupLights` / `UpdateLights` index
  `GL_Light[clight]`, which has 8 entries, without a bounds check.~~ Fixed by the
  shader renderer: lights after the 8th are ignored (`GetLightParams`).
- ~~**Sub-material ID out of range.** Faces call `GetSubMaterial(meshFace.GetMeshMtlID())`
  directly. 3ds Max wraps material IDs modulo the sub-material count, Gens3 doesn't, so
  a face with `MTLID ≥ NUMSUBMTLS` reads past the vector.~~ Fixed: the renderer wraps
  the ID like 3ds Max.
- ~~**Degenerate triangles.** `CalculateNormal` divides by the normal's length, which
  is 0 for a triangle with zero area.~~ Fixed: such triangles get a zero normal.
- **Missing `*SCENE_FILENAME`.** `m_pScene` is only created by that tag. Any material
  or object before it dereferences NULL.
- **Malformed lines.** The parser indexes `strTokens[n]` by fixed position without
  checking the size. A face line in an unexpected layout, or an animation name with too
  few words, reads out of bounds.
- **`setvbuf(..., sizeof(m_theBuffer))`** passes the size of a pointer (8), not 1024.
  The allocated buffer is also never freed (`src/LoaderASE.cpp`).
- **Texture limit.** ~~`LoadGLTextures` puts two `std::string[10000]` arrays on the
  stack~~ (moved to the heap: they overflowed the 64 KB WebAssembly stack).
  `MAX_TEXTURES` is still defined separately in two files.
- ~~**Fullscreen with no modes.** `SDL_ListModes` can return `NULL` or `(SDL_Rect**)-1`.
  Both are dereferenced without a check.~~ Gone with SDL2, which uses desktop
  fullscreen.

## Incorrect behaviour

- ~~**Transparent faces are sorted with the wrong depth.** `TrTransform` multiplies by
  the modelview matrix using `VectorMatrixMult`, which reads OpenGL's column-major
  matrix as row-major. The "view z" it computes is therefore
  `m[8]x + m[9]y + m[10]z`: transposed rotation, and the camera translation is ignored.
  The sort is also descending, which puts the nearest faces first.~~ Fixed in the
  shader renderer: view z is `m[2]x + m[6]y + m[10]z + m[14]`, sorted ascending (most
  negative = farthest = drawn first).
- ~~`GL_TEXTURE_MAG_FILTER` is set to `GL_LINEAR_MIPMAP_LINEAR`, which is invalid for
  magnification.~~ Fixed in the SDL2 port (now `GL_LINEAR`).
- UV offset and tiling from the ASE file are parsed but never applied.
- ASE normals and smoothing groups are ignored. All lighting is flat per face. The
  port keeps this in Original lighting, and uses them in Enhanced lighting (F6).
- The level has 303 vertex normals written as NaN (`-1.#QNB`) by the 2009 exporter, in
  8 objects, and 357 that point away from their face. Enhanced lighting uses the flat
  normal for those.
- ~~Animation steps are per frame, not per second. Speed depends on the frame
  rate.~~ Fixed: animation, movement and gravity run in fixed 30 ms steps.
- Jump has no impulse: holding Space pushes the player up 0.33 units per step until
  the growing free-fall gravity catches up, so jump height depends on how long the
  key is held. (Since the fixed step, it no longer also depends on the frame rate.)
- ~~Transparent-face sort keys are computed once from load-time vertices, so they are
  wrong for animated transparent objects.~~ Fixed: sorted from the current vertices.
- ~~The keyboard state pointer is only refreshed on `SDL_KEYDOWN`. This works because
  SDL 1.2 returns a pointer to a live array, but it is fragile.~~ The port reads
  `SDL_GetKeyboardState` once at startup; SDL2 documents that pointer as valid for the
  whole run.

## Performance

- Collision tests **every triangle in the scene, every frame**, with no spatial
  partitioning.
- Getters return `std::vector` by value. For example, `pScene->GetAnimObjects()[j]`
  inside a loop copies the whole vector each iteration, and `pMesh->SetVertexList` /
  `Animate` allocate a new vertex vector per animated object per frame.
- ~~Immediate-mode rendering re-sends every vertex and recomputes every normal each
  frame.~~ Fixed: static geometry stays in a vertex buffer. Animated objects and the
  sorted transparent faces (about 1,800) are still re-uploaded.
- ~~The frame cap is a busy-wait (`while (SDL_GetTicks() - t < 30) {}`), so one CPU core
  stays at 100%.~~ Fixed: vsync natively, `requestAnimationFrame` in the browser.

## Port-specific

- On iOS, Safari only allows fullscreen for video, so the ⛶ button does nothing on an
  iPhone. Adding the page to the home screen gives a full-screen view.
- The web page needs WebGL 2. There is no WebGL 1 fallback.
- No Windows build is set up (it would need a GL function loader).
- Shotgun balls pass through animated objects (fans, platforms, the skull): only the
  static geometry is in their collision grid. They don't collide with each other or the
  player.
- With 16 balls the shader evaluates up to 20 lights per vertex or pixel. Fine on
  desktops; older phones may slow down with Enhanced lighting.
- Touch input has only been tested with Chromium's phone emulation, not on a real
  iPhone or in Safari's WebKit. The page uses Pointer Events and `touch-action: none`,
  which Safari supports since iOS 13.

## Code health

- Ownership is manual: `CScene` deletes its materials, objects, lights and animations,
  which delete their meshes and maps. It is correct apart from the shared
  `CMapDiffuse` above. `CScene`, `CMaterial` and `CMesh` have hand-written copy
  constructors that copy raw pointers, so copying one would also double-free.
- Engine settings are compile-time constants (the code has `FIXME: this should be put
  in a config file!`).
- `Triangle.h/.cpp` is unused. Several functions in `3DMath` (`InsidePolygon`,
  `RotatePointAroundPoint`) are alternatives that are no longer called.
