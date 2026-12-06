# Work log

What has been done on this project, newest first. Prompts are recorded word for word
in [prompts-log.md](prompts-log.md).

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
