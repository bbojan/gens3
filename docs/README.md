# Gens3 3D Engine — Documentation

Gens3 (v0.5.5 beta) is a small first-person 3D engine written in C++ by **Dimitar
Vangelovski** (2010–2011), released under the GNU GPL v2. The engine, the level and the
textures are all his work (see [CREDITS.md](../CREDITS.md)). It was originally hosted on
Google Code: [source](https://code.google.com/archive/p/gens3/source/default/source),
[downloads](https://code.google.com/archive/p/gens3/downloads). This repository started
from an SVN working copy of `gens3.googlecode.com/svn/trunk/gens3` at revision 9.

It loads a level exported from 3ds Max as an ASCII scene file (`.ase`), renders it with
fixed-function OpenGL, and lets you walk around it with sphere-vs-triangle collision,
gravity and jumping. Objects and lights can be animated (rotation / sine-wave
translation) through a naming convention in the level file.

| | |
|---|---|
| Language | C++ (pre-C++11 style), ~4,400 lines in `.cpp`, ~1,900 in `.h` |
| Platform layer | SDL 1.2 originally; SDL2 since the port (window, input, timing) |
| Rendering | OpenGL 1.x immediate mode (GLU originally, now removed); WebGL 1 through Emscripten's GL emulation in the browser |
| Level format | 3ds Max ASE (subset) |
| Textures | TGA (24/32-bit, 16-bit, RLE) |
| Build | `make native` / `make web` (SDL2 port). The original NetBeans/MSVC 2008 build files are in the first git commit |

## Contents

- [Architecture](architecture.md): modules, data model and the per-frame loop
- [Level format](level-format.md): which ASE tags are read, axis conventions, textures,
  lights, and the naming rules that make objects animate
- [Building and running](building.md): original build instructions and what a modern
  macOS/Linux build needs
- [Known issues](known-issues.md): bugs and limitations found while reading the code
- [Porting to the browser](porting-to-web.md): options for running Gens3 in a web page
- [Work log](worklog.md) and [prompts log](prompts-log.md): running history of work on
  this project

## Quick facts

**Runtime layout.** The executable expects these paths, relative to the working
directory:

```
maps/map00.ase        the level (hard-coded in App.cpp)
textures/nofile.tga   fallback texture, required: the engine exits if it is missing
textures/<name>.tga   one file per *BITMAP referenced by a material
gens3.log             written at startup
```

The original level and textures are in the repository (`maps/`, `textures/`).

**Controls**

| Input | Action |
|---|---|
| Mouse | Look (pitch clamped to about ±90°) |
| W / ↑, S / ↓ | Move forward / back |
| A / ←, D / → | Strafe |
| Space or right mouse button | Jump (pushes the player up while held) |
| F8 | Toggle no-clip (fly through walls, no gravity) |
| F5 | Toggle inverted mouse |
| F12 | Toggle fullscreen |
| Esc | Quit |

**Engine settings** are compile-time constants at the top of `src/App.cpp`
(resolution 640×480, FOV 67.5°, near/far 1/20000, windowed) and `src/Camera.cpp`
(player radius 2.5, walk speed 15 units/s, mouse sensitivity, gravity 9.81,
max climbable slope 60° in `src/3DMath.h`).
