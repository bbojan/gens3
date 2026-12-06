# Building and running

## Current build (SDL2 port)

The source now uses **SDL2** and no longer needs GLU. `port.mk` builds it:

```bash
make -f port.mk native     # build/native/gens3; macOS needs: brew install sdl2
./build/native/gens3       # run from the project root (it loads maps/ and textures/)
```

```bash
make -f port.mk web        # build/web/index.html + .js + .wasm + .data; needs Emscripten (em++)
make -f port.mk run-web    # build, then serve at http://localhost:8080
```

The web build must be served over HTTP. Opening `index.html` directly from disk
doesn't work, because the browser blocks the `.wasm`/`.data` fetches. The web build
uses Emscripten's `LEGACY_GL_EMULATION`, which turns the fixed-function OpenGL calls into
WebGL 1. The page template is `web/shell.html`.

Changes made for the port:

| Area | Change |
|---|---|
| Window / context | `SDL_SetVideoMode` → `SDL_CreateWindow` + `SDL_GL_CreateContext`. Resizable, HiDPI, vsync |
| Main loop | `CApp::OnFrame()`. Natively a `while` loop; in the browser `emscripten_set_main_loop` |
| Timing | The 30 ms busy-wait is replaced by a **fixed 30 ms simulation step** (movement, gravity, animation, collision). Mouse look and rendering run every frame. The game plays at the original speed on any display |
| Mouse | Cursor warping is replaced by SDL2 relative mouse mode (pointer lock in the browser; click to capture) |
| Keys | `SDL_GetKeyState` + `SDLK_*` → `SDL_GetKeyboardState` + `SDL_SCANCODE_*`. Esc quits natively and releases the mouse in the browser. F12 toggles desktop fullscreen |
| GLU | `gluPerspective` / `gluLookAt` → equivalent matrices (`glLoadMatrixf` / `glMultMatrixf`). `gluBuild2DMipmaps` → own power-of-two rescale + box-filter mipmaps (`ImageGL.cpp`) |
| Headers | `<SDL/SDL.h>` → `<SDL.h>`. `<OpenGL/gl.h>` on macOS |
| Debug | `GENS3_SCREENSHOT=out.ppm ./build/native/gens3` renders for 2 s without grabbing the mouse, saves the frame and quits |

## Original instructions (from `src/Readme`)

- **Linux:** run `make` in the project root (NetBeans Makefiles), or use
  `src/Makefile_old`. Needs SDL 1.2, OpenGL and GLU development packages.
- **Windows:** Visual Studio 2008, following SDL 1.2's `VisualC.html`. `common.h`
  links `OpenGL32`, `GLu32`, `SDL` and `SDLmain` with `#pragma comment(lib, …)`.

### NetBeans build

```bash
make CONF=Debug      # or CONF=Release
```

This compiles each `src/*.cpp` and links with `-lSDL -lGL -lGLU` into
`dist/<CONF>/<platform>/gens3`. `build/` and `dist/` are currently empty.

### `src/Makefile_old`

Note that it compiles with `gcc` rather than `g++` and does not link the C++ standard
library, so you will probably need `CC=g++`:

```bash
cd src && make -f Makefile_old CC=g++
```

## Running

Run from a directory containing `maps/map00.ase` and `textures/` (at least
`textures/nofile.tga`). Neither folder is in this repository. Check `gens3.log`
in the working directory if the engine exits silently.

## Building on a modern system

The code is pre-C++11 and uses SDL 1.2, which is no longer maintained. To build it
today:

| Problem | Fix |
|---|---|
| SDL 1.2 is gone | Install **sdl12-compat** (SDL 1.2 API on top of SDL2): `brew install sdl12-compat`, or `apt install libsdl1.2-compat-dev` |
| macOS GL headers | `<GL/gl.h>` / `<GL/glu.h>` → `<OpenGL/gl.h>` / `<OpenGL/glu.h>` on `__APPLE__`; link `-framework OpenGL` instead of `-lGL -lGLU` |
| macOS deprecation warnings | Add `-DGL_SILENCE_DEPRECATION` |
| `SDL_main` | SDL 1.2 renames `main`. Link `SDLmain` (from `sdl-config --libs`) |
| `isnan` | `3DMath.h` uses bare `isnan`. Modern libstdc++ may need `std::isnan` or `<cmath>` |
| `strTokens[n]` / `std::string::find` returning `size_t` into `int` | Warnings only; behaviour is unchanged |

A minimal macOS command after installing `sdl12-compat` (not yet tested on this
codebase):

```bash
cd src
c++ -std=c++98 -DGL_SILENCE_DEPRECATION $(sdl-config --cflags) *.cpp \
    $(sdl-config --libs) -framework OpenGL -o ../gens3
```

It still needs the header change in `common.h`. Apple's legacy OpenGL 2.1 context
supports everything this engine uses, including immediate mode and GLU.
