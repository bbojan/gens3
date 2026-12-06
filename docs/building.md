# Building and running

## Current build (SDL2 port)

The source now uses **SDL2** and no longer needs GLU. The `Makefile` builds it:

```bash
make native     # build/native/gens3; macOS needs: brew install sdl2
./build/native/gens3       # run from the project root (it loads maps/ and textures/)
```

```bash
make web        # build/web/index.html + .js + .wasm + .data; needs Emscripten (em++)
make run-web    # build, then serve at http://localhost:8080
```

The web build must be served over HTTP. Opening `index.html` directly from disk
doesn't work, because the browser blocks the `.wasm`/`.data` fetches. The web build
needs **WebGL 2** (`-sMIN_WEBGL_VERSION=2 -sMAX_WEBGL_VERSION=2`), which every current
desktop and mobile browser has. The page template is `web/shell.html`: it holds the
"click to play" overlay, the touch controls and the credits.

Graphics API per platform:

| Platform | Context | Headers |
|---|---|---|
| Browser | WebGL 2 / OpenGL ES 3.0, shaders `#version 300 es` | `<GLES3/gl3.h>` |
| macOS | OpenGL 3.3 core, forward-compatible (macOS gives 4.1), shaders `#version 330 core` | `<OpenGL/gl3.h>` |
| Linux | OpenGL 3.3 core | `<GL/gl.h>` + `<GL/glext.h>` with `GL_GLEXT_PROTOTYPES` (Mesa exports the functions) |
| Windows | Not set up | Would need a GL function loader such as glad, and an MSVC or MinGW build |

The renderer logs the GL version and the renderer name to `gens3.log` (and the browser
console).

Changes made for the port:

| Area | Change |
|---|---|
| Window / context | `SDL_SetVideoMode` → `SDL_CreateWindow` + `SDL_GL_CreateContext`. Resizable, HiDPI, vsync |
| Main loop | `CApp::OnFrame()`. Natively a `while` loop; in the browser `emscripten_set_main_loop` |
| Timing | The 30 ms busy-wait is replaced by a **fixed 30 ms simulation step** (movement, gravity, animation, collision). Mouse look and rendering run every frame. The game plays at the original speed on any display |
| Mouse | Cursor warping is replaced by SDL2 relative mouse mode (pointer lock in the browser; click to capture) |
| Keys | `SDL_GetKeyState` + `SDLK_*` → `SDL_GetKeyboardState` + `SDL_SCANCODE_*`. Esc quits natively and releases the mouse in the browser. F12 toggles desktop fullscreen |
| GLU | `gluPerspective` / `gluLookAt` → equivalent matrices (`App.cpp`, `CCamera::GetViewMatrix`). `gluBuild2DMipmaps` → own power-of-two rescale + box-filter mipmaps (`ImageGL.cpp`) |
| Renderer | Fixed-function immediate mode → vertex buffers and one shader pair that reproduces the original lighting (`DrawGL.cpp`, `Lighting.cpp`). `GLCompat.cpp`, the stand-ins for Emscripten's GL emulation, was removed |
| Touch | `web/shell.html` drives exported functions (`gens3_touch_move`, `gens3_touch_look`, `gens3_touch_jump`, `gens3_set_invert_y`, `gens3_get_invert_y`, `gens3_toggle_lighting`, `gens3_get_lighting`, `gens3_set_noclip`, `gens3_get_noclip`, `gens3_fire`) |
| Headers | `<SDL/SDL.h>` → `<SDL.h>`. GL headers as in the table above |
| Debug | `GENS3_SCREENSHOT=out.ppm ./build/native/gens3` renders for 2 s without grabbing the mouse, saves the frame and quits. With it, `GENS3_LIGHTING=enhanced` starts in Enhanced lighting and `GENS3_CAMERA="px py pz vx vy vz"` sets the camera position and look-at point (no-clip on). Example: `GENS3_CAMERA="-4 -2 -33 -9.1 -2.8 -42"` looks at the skull. `GENS3_FIRE=1` holds the trigger for the first 1.2 s and `GENS3_SCREENSHOT_MS` sets when the frame is saved (default 2000). `GENS3_NOGUN=1` hides the gun |

## GitHub Pages

The web build is published at <https://bbojan.github.io/gens3/>.
`.github/workflows/pages.yml` runs on every push to `main` (and by hand from the
Actions tab). It installs Emscripten 7.0.1 with emsdk, runs `make web`, and deploys
`index.html`, `.js`, `.wasm` and `.data` to Pages, plus `presentation/` (the slide
deck, one HTML file and its images) at <https://bbojan.github.io/gens3/presentation/>. The repository's Pages source must
be set to **GitHub Actions** (Settings → Pages). When the local Emscripten is
upgraded, change `EMSDK_VERSION` in the workflow to match.

## Original build (SDL 1.2)

The original NetBeans project (`nbproject/` and its generated `Makefile`), and
`src/Makefile_old`, were removed after the port. They are still in the first git
commit, `328e265`. `src/Readme` describes that build: `make` on Linux with SDL 1.2,
OpenGL and GLU, or Visual Studio 2008 on Windows.

## Running

Run the native build from the project root, because the engine loads `maps/map00.ase`
and `textures/*.tga` from the current directory. It writes `gens3.log` there, which is
the place to check if it exits silently. The web build bundles both folders into
`build/web/index.data`.
