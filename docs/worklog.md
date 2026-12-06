# Work log

What has been done on this project, newest first. Prompts are recorded word for word
in [prompts-log.md](prompts-log.md).

## 2026-12-07

### Presentation
- `presentation/index.html`: one self-contained page with 64 slides, built from the
  docs, the work log and the prompts log. Eight parts: the 2011 engine, the level
  format, the browser plan, step 1 (SDL2 + Emscripten), step 2 (shader renderer),
  touch, Enhanced lighting, the shotgun, and the result. Diagrams are inline SVG.
- 17 images in `presentation/img/`: native screenshots taken with
  `GENS3_SCREENSHOT` / `GENS3_CAMERA` (new `GENS3_NOGUN=1` hides the gun for level
  shots) and browser-pane captures of the web build on desktop and touch.
- Navigation: ←/→, Space, PgUp/PgDn, Home/End, swipe on touch, T for the slide list,
  F for fullscreen; the slide number is kept in the URL (`#12`).
- The Pages workflow copies it to `_site/presentation/`, so it is served at
  <https://bbojan.github.io/gens3/presentation/>.
- **Verified** in the browser pane at desktop size, 375×812 and 812×375: no sideways
  overflow (wide grids and tables were fixed), all images load, no console errors.
- The repository description on GitHub now ends with the presentation link (the
  website field keeps the game link).

### Step 2: shader renderer (OpenGL 3.3 core / WebGL 2)
- Rewrote `src/DrawGL.cpp` and `src/Lighting.cpp` around vertex buffers and one
  shader pair. The shader computes the fixed-function lighting formula (emission +
  Σ attenuation × (ambient + diffuse + specular), local viewer, `GL_MODULATE`), per
  vertex by default like the original; **F6** switches to per-pixel.
- Opaque geometry: one VBO grouped by object and material (18,372 vertices, 82
  objects, 21 materials); animated objects re-upload their range each step.
- Transparent faces (1,841) are sorted every frame by the correct view-space depth,
  from the current vertices. This fixes the original transposed-matrix sort.
- Also fixed: more than 8 lights (now capped), material IDs out of range (wrapped like
  3ds Max), division by zero for degenerate triangles.
- Context: OpenGL 3.3 core, forward-compatible, natively (macOS gives 4.1); OpenGL ES
  3.0 / WebGL 2 in the browser. Removed `src/GLCompat.cpp` and the
  `LEGACY_GL_EMULATION` flags.
- **Verified:** a native screenshot matches the original fixed-function output (mean
  difference 0.00/255, max 1/255). In the browser pane the web build runs at 61 FPS
  with no console errors, and lighting now matches the native version.

### Touch controls and inverted Y
- `web/shell.html` detects touch automatically (`pointer: coarse`, or the first touch)
  and switches to a full-viewport layout: floating joystick on the left half, look
  drag on the right half, JUMP, INV Y and fullscreen (⛶, locks landscape) buttons, and
  a small "turn sideways" banner in portrait.
- The page drives the engine through exported functions (`gens3_touch_move`,
  `gens3_touch_look`, `gens3_touch_jump`, `gens3_set_invert_y`,
  `gens3_get_invert_y`). `CCamera` gained analog movement and a jump-held flag.
- Inverted Y is one setting for mouse (F5) and touch (INV Y). The browser stores it in
  `localStorage` and restores it on the next visit.
- Fixed `setPointerCapture` throwing for some pointers, which had broken look drags.
- **Verified** with mobile emulation (375×812 and 740×360): touch is detected, the
  joystick moves the player, dragging turns the view, INV Y works and is remembered
  after a reload.

### Documentation
- Updated every document for the new renderer, touch controls and inverted Y:
  `README.md` (rendering, controls, touch controls), `architecture.md` (startup,
  per-frame loop with fixed steps, rendering), `building.md` (WebGL 2, graphics API per
  platform), `known-issues.md` (fixed items struck through, port-specific issues),
  `porting-to-web.md` (status and how each option went), `level-format.md`, and
  `CREDITS.md`.

### GitHub and GitHub Pages
- The user created the public repository `bbojan/gens3` and pushed `main`.
- Added `.github/workflows/pages.yml`: on each push to `main` it installs Emscripten
  7.0.1 (emsdk, cached), runs `make web` and deploys the four web files to GitHub
  Pages at <https://bbojan.github.io/gens3/>. Set the repository's Pages source to
  GitHub Actions.
- Set the repository's website (About box) to <https://bbojan.github.io/gens3/>.

### Shotgun with glowing balls
- New `src/Shotgun.h/.cpp`: double-barrelled shotgun, 3 balls per barrel, random
  colours, gravity, bounces against a uniform grid of the level's static triangles,
  4 substeps per step. Each ball is a point light; a muzzle flash lights the area for
  70 ms. Up to 16 balls, 20 s life with a fade.
- Renderer: 24 light slots (level lights still capped at 8), `SetExtraLights`,
  `DrawBalls` (emissive spheres), `DrawGun` (model built in code, recoil, depth cleared
  so it never clips into walls, culling off because gun space is mirrored).
- Input: left mouse button (not the click that captures the pointer), F, and a FIRE
  touch button (`gens3_fire`). Hold to keep firing. Ctrl was left out on purpose:
  Ctrl+W would close the browser tab.
- Debug: `GENS3_FIRE=1`, `GENS3_SCREENSHOT_MS`.
- **Verified:** native screenshots at 0.4, 1.5 and 4 s show the balls flying, bouncing
  and resting, with coloured light on the walls, floor, platform and gun
  (`docs/images/shotgun-lights.jpg`). The first gun render was inside-out (mirrored
  basis); fixed. Web, 740×360 phone emulation: FIRE fires, balls and gun render, no
  console errors. No warnings in either build.
- The user asked whether touch works in Safari/WebKit and Chrome. Chrome: tested
  (emulation). Safari: not tested on a device; the iOS Simulator needs a full Xcode
  install, which this Mac doesn't have.

### Original / Enhanced lighting (F6)
- The user asked to make F6 more visible. Chose: an on-screen indicator, plus an
  **Enhanced** mode that uses the level's smooth normals with per-pixel lighting.
  **Original** (per-vertex, flat) stays the default.
- Found that the ASE exporter writes normals in object space while vertices are in
  world space: rotating normals by each object's `*NODE_TM` rows makes all 7,965 face
  normals match the geometry (without it, 6,496 didn't). The loader now reads
  `*TM_ROW0..2` and transforms the normals. 303 normals are NaN (`-1.#QNB`) in the
  file; they and 357 back-facing ones fall back to the flat normal.
- Smooth normals are a 4th vertex attribute; animated objects rotate them by their
  current animation angles (`CAnimObject::GetRotationAngles`).
- Indicator: the page shows "Lighting: Original / Enhanced" (and "No-clip: on/off")
  for 1.6 s, on desktop and touch; the native window title shows the mode.
- Debug aids for native screenshots: `GENS3_LIGHTING=enhanced`, `GENS3_CAMERA`.
- **Verified:** native screenshots of the rotating skull show facets in Original and
  smooth shading in Enhanced (`docs/images/lighting-original-vs-enhanced.jpg`), with no
  shading errors while it rotates. Web: LIGHT switches the mode, the message and title
  update, no console errors. Both builds have no warnings.
- Most of the level is flat boxes, so Enhanced mainly changes curved objects; the
  skull holds 2,280 of the level's smooth normals.

### LIGHT and FLY touch buttons
- Touch had no way to reach F6 (lighting) or F8 (no-clip). Added LIGHT and FLY buttons
  next to INV Y, and the exported functions `gens3_toggle_lighting`,
  `gens3_get_lighting`, `gens3_set_noclip`, `gens3_get_noclip` (`CCamera::SetNoClip` /
  `IsNoClip`, `CApp::TogglePerPixelLighting` / `IsPerPixelLighting`).
- The buttons highlight while their mode is on and follow F5/F6/F8 presses too (the
  page re-reads the state when the key is released).
- **Verified** in the browser pane with 740×360 phone emulation: both buttons switch
  the engine state and highlight; F8 and F6 on the keyboard update the buttons; no
  console errors.
- **Checked that F6 changes the image:** comparing frames, ignoring pixels that move
  because of animation, per-pixel lighting changes 2.4% of the pixels at the start
  position, by up to 24/255, and switching back restores the frame. The effect is
  small there because the start position is far from the 3 lights.
- Added `docs/history.md`, a description of every commit.

### License
- The original source has no license file, only a GPL v2 notice ("version 2", not
  "or later") in every source header. Added the official GPL v2 text from gnu.org as
  `LICENSE` in the root, and linked it from `CREDITS.md` and `docs/README.md`.

## 2026-12-06

### Cleanup of the old build system
- Removed the NetBeans project (`nbproject/`, its generated root `Makefile`) and
  `src/Makefile_old` with `git rm`; they remain in commit `328e265`. Deleted the SVN
  metadata (`.svn/` in the root, `src/`, `nbproject/`, `build/`, `dist/`) and the empty
  `dist/` folder. Those were untracked, and their contents equal commit `328e265`.
- `port.mk` → `Makefile`, with `native` as the default goal: `make`, `make web`,
  `make run-web`, `make clean`.
- `.gitignore` reduced to what this project produces: `build/`, `gens3.log`,
  `.claude/settings.local.json`, editor files, `.DS_Store`.
- Updated `docs/README.md` and `docs/building.md` (new commands; assets are in the
  repo; dropped the outdated SDL 1.2 build advice).
- Verified `make clean && make` and `make web`: both build with no errors or warnings.

### Web build running, git history
- Installed Emscripten 7.0.1 with `brew install --ignore-dependencies emscripten` (the
  user's choice; 1.1 GB). Homebrew's `node` and `openjdk` were skipped. Changed
  `NODE_JS` in `/opt/homebrew/Cellar/emscripten/7.0.1/libexec/.emscripten` to the
  existing vite-plus Node (`~/.local/share/vite-plus/bin/node`, v26.14.0). A
  `brew upgrade emscripten` will regenerate that file and the edit must be redone.
- Emscripten's GL emulation lacks `glMaterialf`, `glLightf` and `glLightModeli`, and
  aborts on `GL_EMISSION`. Added web-only stand-ins (`src/GLCompat.cpp`) and skipped
  emission on the web. **Web lighting is approximate**: the emulation has only
  directional lights, no attenuation and no self-illumination. The WebGL 2 renderer
  (step 2) is meant to restore the original look.
- First browser run crashed: "Stack overflow detected" in `LoadGLTextures`, caused by
  two 10,000-entry arrays (~250 KB) on a 64 KB WebAssembly stack. Moved them to the
  heap (`std::vector`).
- Removed `glHint` targets that don't exist in WebGL. Fixed the canvas staying square
  instead of 4:3.
- **Web build verified** in the browser pane: the level and textures render, a
  simulated `W` key moves the player, and there are no runtime errors. FPS couldn't be
  measured because the pane was hidden (throttled).
- Added `.claude/launch.json` (serves `build/web` on port 8080).
- **Git history:** the user pointed out that the original should have been committed
  before any changes. Rebuilt commit 1 from the SVN pristine copies (`.svn/text-base`),
  so it is byte-identical to SVN r9. Verified: 54 files matched the working tree and
  exactly the 9 edited files differed. Then committed the assets, the docs and the
  port separately.
- The original sources use **CRLF line endings**. The first port commit accidentally
  converted the edited files to LF, making the diff look like whole-file rewrites
  (2,819+/2,573−). Restored CRLF and amended: the real change is 577+/188−. Edited
  sources must stay CRLF.
- Recommended removing the unused NetBeans files (`nbproject/`, root `Makefile`,
  `src/Makefile_old`, empty `build/` and `dist/`, `.svn/`) now that they are in git
  history. **Waiting for the user's OK.**

### Assets, git, SDL2 port, credits
- The user added `maps/map00.ase` (3.7 MB, exported 2009-11-20 from "Gens3 World ver
  043.max") and `textures/` (20 TGAs, all 256×256 24-bit). All 19 textures the map
  references are present, with matching case. `scenes/` was removed.
- Checked the level against the loader's known risks: 20 materials, **no**
  sub-materials (so the shared-`CMapDiffuse` bug doesn't apply), 100 meshes, 7,965
  faces, 9 lights of which 3 are enabled, no out-of-range material IDs, 4 meshes
  without a material. 21 meshes animate, mostly through their `*NODE_PARENT` name.
- `git init` (branch `main`) with `.gitignore` (excludes `.svn/`, build output,
  `gens3.log`). **Nothing committed yet.**
- **Ported to SDL2 and removed GLU** (step 1 of the browser plan). Changed:
  `src/common.h`, `App.h`, `App.cpp` (rewritten around `OnFrame` / `OnSimulate`, fixed
  30 ms simulation step), `Camera.h/.cpp` (relative mouse, scancodes, `gluLookAt`
  replacement), `ImageGL.cpp` (own mipmap builder, mag filter fix), `3DMath.h`
  (`std::isnan`). Added `port.mk` (native + web targets) and `web/shell.html` (page
  template with controls and credits).
- **Native build verified:** `make -f port.mk native` compiles with no warnings
  (Apple clang, SDL2 2.32.74). The engine loads the level and all textures, and a
  headless screenshot shows textured, lit geometry, including the transparent blue
  glass.
- Found another original bug: the transparent-face depth sort uses a transposed
  matrix and ignores the camera translation (added to `known-issues.md`).
- Added `CREDITS.md` and credits in `docs/README.md` and the web page footer. All of
  them credit Dimitar Vangelovski for the engine, level and textures, and link the
  Google Code Archive source and downloads pages.
- **Waiting on:** approval to install Emscripten (Homebrew `emscripten` 7.0.1) to
  build and test the web version.

### Level source and browser plan
- **Decision:** browser port uses options 1 and 2 from
  [porting-to-web.md](porting-to-web.md): first Emscripten with legacy GL emulation,
  then a WebGL 2 / GLES 3 renderer. No TypeScript rewrite.
- The user added `scenes/Gens3 World ver 044.max` (3ds Max 2010, saved 2009-11-26:
  115 nodes, 4,866 vertices, 7,965 faces, 9 lights, 22 textures).
- Inspected it read-only (strings and class list). It is mostly procedural (extruded
  splines, Box primitives, Edit Mesh/Optimize/MeshSmooth modifiers), so it can't be
  turned into a level without 3ds Max. **Dropped this approach at the user's
  request.** The user is looking for the exported `.ase` instead.
- The 22 textures the level uses (originally in `C:\! OpenGL 3D Engine\Engine\textures\`)
  are still missing: BGLASS3, BlueGlass, BoxWoodF, BrickWallHoriz, BrickWallVerti,
  CEIL, DIME, DaskiF, FLOOR9, FloorConcreteLiteBlueTile, LightRed, PLATE9, WALL1, Wire,
  bombtexturemid, dime2, ghofloor1c, lfwall3a, metalwall, seawaterfull2, sflgrate2_d,
  sflpanel1d (`.tga`).
- Fixed `level-format.md`: the animation keyword is the **second** word of the name
  (`Fan1 Rotate 0 15 0 RotCenter15`, `Box16 Translate 0 0 1 6 5.5`). Rotation centres
  are Omni lights.

### Documentation and logs
- Created `docs/` with:
  - `README.md`: overview, runtime layout, controls, settings
  - `architecture.md`: modules, data model, startup and per-frame loop, rendering,
    collision, animation
  - `level-format.md`: supported ASE tags, axis remap, textures, lights, and the
    `Rotate` / `Translate` naming convention for animation
  - `building.md`: original build steps, plus what a modern macOS/Linux build needs
  - `known-issues.md`: bugs and limitations found by reading the code
  - `porting-to-web.md`: three options for running in a browser, with a
    recommendation
  - `worklog.md` (this file) and `prompts-log.md`
- Started this work log and the prompts log at the user's request.

### Findings
- Project: Gens3 v0.5.5 beta, by Dimitar Vangelovski, GPLv2, SVN working copy of
  `gens3.googlecode.com/svn/trunk/gens3` (revision 9, last commit 2011-08-28).
- `maps/map00.ase` and `textures/` are **not in the repo**, so the engine cannot run
  without them.
- This Mac has SDL2 and SDL3 (Homebrew) but not SDL 1.2. `sdl12-compat` would be needed
  to build the code as it is.
- Notable bug: every sub-material shares its parent material's single `CMapDiffuse`.
  Multi/sub-object materials all show the last texture parsed, and the object is
  double-freed on exit.

### Not done yet
- Nothing has been compiled or run.
- Source code is unchanged.
- No git repository has been created (still SVN metadata only).
