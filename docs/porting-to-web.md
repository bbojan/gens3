# Porting Gens3 to the browser

> **Status (2026-12-07):** Options A and B are done, Option C was not taken (the
> user's decision). The engine runs in the browser through Emscripten with its own
> WebGL 2 renderer, and natively with OpenGL 3.3 core from the same code. See
> [building.md](building.md) for the commands and [worklog.md](worklog.md) for the
> history. The rest of this page is the plan as written before the work, with notes on
> how it turned out.

Gens3 is a good candidate for a browser port. It is small (about 6k lines), has a single
level file, uses no threads, sockets or OS-specific code, and its rendering is simple.
Three things stand in the way:

1. **Fixed-function OpenGL 1.x.** Browsers only have WebGL (OpenGL ES 2/3), which has no
   `glBegin/glEnd`, no `glMaterial`/`glLight`, and no matrix stack.
2. **SDL 1.2 and a blocking main loop.** A browser page cannot spin in `while
   (running)` or busy-wait. It must return to the browser every frame.
3. **Files and the mouse.** `fopen("maps/map00.ase")` needs a virtual file system, and
   mouse look needs the Pointer Lock API instead of `SDL_WarpMouse`.

## Option A — Emscripten, keep the C++ (recommended)

Compile the existing code to WebAssembly with Emscripten. Emscripten provides SDL
(ports of SDL2 and SDL 1.2-style APIs), a virtual file system that can bundle `maps/`
and `textures/`, and **legacy GL emulation** (`-sLEGACY_GL_EMULATION`), which
translates immediate-mode fixed-function calls to WebGL.

Steps:

1. **Main loop.** Split `CApp::OnExecute` into `OnInit()` plus a `Frame()` function.
   Register it with `emscripten_set_main_loop(Frame, 0, 1)` and delete the 30 ms
   busy-wait (the browser paces frames with `requestAnimationFrame`).
2. **Make movement and animation time-based.** At display refresh rate (60–144 Hz)
   the per-frame jump, gravity and animation steps would run 2–4× too fast. Scale
   them by `m_fFrameInterval`.
3. **Input.** Replace `SDL_WarpMouse` re-centring with relative mouse motion
   (`SDL_SetRelativeMouseMode` in SDL2, or Emscripten's pointer-lock callbacks).
   Request pointer lock on click. Drop F12 fullscreen or map it to
   `emscripten_request_fullscreen`.
4. **Assets.** Build with `--preload-file maps --preload-file textures`, so `fopen`
   works unchanged. Send `gens3.log` to the console.
5. **GL.** First try `-sLEGACY_GL_EMULATION -sGL_FFP_ONLY`. GLU isn't available, so
   replace `gluPerspective`/`gluLookAt` with small matrix functions (`3DMath` already
   has most of what's needed) and `gluBuild2DMipmaps` with
   `glTexImage2D` + `glGenerateMipmap`.
6. **Fix the crash bugs first** (see [known issues](known-issues.md)). Out-of-bounds
   reads that pass unnoticed on desktop often trap in WebAssembly.

Rough build command:

```bash
emcc src/*.cpp -O2 -sUSE_SDL=2 -sLEGACY_GL_EMULATION -sGL_FFP_ONLY \
     --preload-file maps --preload-file textures -o web/index.html
```

**Effort:** small to medium. The first working build could take a day or two, mostly
spent on the main loop, input and GLU. The catch is that legacy GL emulation is slow
with immediate mode and covers only part of the API. It is good for getting something
running, but not a final solution.

**How it went:** done in one session. Instead of scaling by the frame interval (step 2),
the simulation runs in fixed 30 ms steps, which keeps the original feel exactly. The
GL emulation lacked `glMaterialf`, `glLightf` and `glLightModeli` and had no point
lights or attenuation, so the lighting was only approximate until Option B. The one
crash was a stack overflow in `LoadGLTextures`.

## Option B — Emscripten + a real WebGL renderer (best long-term)

The same as Option A, but rewrite `DrawGL.cpp` and `Lighting.cpp` (about 800 lines)
for OpenGL ES 3 / WebGL 2:

- At load time, build one vertex buffer per mesh (position, normal, UV) and group
  triangles by material/texture. Animated meshes update their buffer with
  `glBufferSubData`, or better, use a model matrix in the shader instead of rewriting
  vertices.
- A single shader replaces `glMaterial`/`glLight`: per-pixel Blinn-Phong with up to 8
  point lights using the same attenuation formula. It can use the ASE vertex normals
  that the engine currently ignores, giving smooth shading.
- Keep the transparent sort, but sort per object or per batch.
- Port the same code to desktop with SDL2 + GL 3.3 core, so one renderer serves both
  targets (and fixes the macOS deprecation).

**Effort:** medium. It gives much better performance and appearance, and moves the
codebase to modern GL everywhere.

**How it went:** done. The shader reproduces the fixed-function lighting exactly
(per-vertex by default, per-pixel on F6) instead of switching to Blinn-Phong with
smooth normals, so the level looks as it did in 2011. Animated objects re-upload their
vertices; transparent faces are sorted per face with the corrected depth. Touch
controls were added to the page for phones.

## Option C — Rewrite in TypeScript + three.js / Babylon.js

Port the *design* rather than the code: write an ASE loader (or convert the level to
glTF once with a script), use the engine's lighting and materials, and port the
camera and collision code (`Camera.cpp` + `3DMath`, about 650 lines) to TypeScript.

**Effort:** medium to large, and the result is no longer Gens3's C++. In exchange you
get the easiest web tooling, and it fits naturally into a web page or an artifact.

**Not taken.**

## Recommendation

Start with **Option A** to get it running in a browser quickly. Then, if the project
continues, move the renderer to **Option B**, which also fixes the modern-desktop
build. Any route needs a level to test with. ~~`maps/map00.ase` and `textures/` are
missing~~ (the user has since added them).
