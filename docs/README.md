# Gens3 3D Engine — Documentation

Gens3 (v0.5.5 beta) is a small first-person 3D engine written in C++ by **Dimitar
Vangelovski** (2010–2011), released under the GNU GPL v2 ([LICENSE](../LICENSE)). The engine, the level and the
textures are all his work (see [CREDITS.md](../CREDITS.md)). It was originally hosted on
Google Code: [source](https://code.google.com/archive/p/gens3/source/default/source),
[downloads](https://code.google.com/archive/p/gens3/downloads). This repository started
from an SVN working copy of `gens3.googlecode.com/svn/trunk/gens3` at revision 9.

**Play it in the browser:** <https://bbojan.github.io/gens3/> (source:
<https://github.com/bbojan/gens3>). **Presentation** (64 slides, desktop and phone):
<https://bbojan.github.io/gens3/presentation/>.

It loads a level exported from 3ds Max as an ASCII scene file (`.ase`), renders it, and
lets you walk around it with sphere-vs-triangle collision,
gravity and jumping. Objects and lights can be animated (rotation / sine-wave
translation) through a naming convention in the level file.

| | |
|---|---|
| Language | C++ (pre-C++11 style), ~4,400 lines in `.cpp`, ~1,900 in `.h` |
| Platform layer | SDL 1.2 originally; SDL2 since the port (window, input, timing) |
| Rendering | Originally fixed-function OpenGL 1.x in immediate mode, with GLU. Now a shader renderer with vertex buffers: OpenGL 3.3 core on the desktop, WebGL 2 (OpenGL ES 3.0) in the browser. It reproduces the original lighting |
| Browser | WebAssembly through Emscripten. Keyboard and mouse on desktops; touch controls on phones and tablets, detected automatically |
| Level format | 3ds Max ASE (subset) |
| Textures | TGA (24/32-bit, 16-bit, RLE) |
| Build | `make native` / `make web` (SDL2 port). The original NetBeans/MSVC 2008 build files are in the first git commit |

## Contents

- [Architecture](architecture.md): modules, data model and the per-frame loop
- [Level format](level-format.md): which ASE tags are read, axis conventions, textures,
  lights, and the naming rules that make objects animate
- [Building and running](building.md): the native and web builds, what changed in the
  port, and the original build
- [Known issues](known-issues.md): bugs and limitations found while reading the code
- [Porting to the browser](porting-to-web.md): options for running Gens3 in a web page
- [Commit history](history.md): what each git commit contains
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
| Left mouse button or F | Fire the shotgun (hold to keep firing) |
| F8 | Toggle no-clip (fly through walls, no gravity) |
| F5 | Toggle inverted Y for looking (mouse and touch share the setting) |
| F6 | Toggle lighting: **Original** (per-vertex, flat, the 2011 look, default) or **Enhanced** (per-pixel with the level's smooth normals). A message shows the mode; natively the window title does. Most visible on curved objects such as the skull |
| F12 | Toggle fullscreen |
| Esc | Quit (native); release the mouse (browser) |

In the browser, click the game to capture the mouse. The browser remembers the
inverted-Y setting between visits.

**Touch controls** (phones and tablets; turned on automatically when the device has a
touch screen or the page is touched):

| Input | Action |
|---|---|
| Drag on the left half | Floating joystick: move and strafe |
| Drag on the right half | Look |
| FIRE | Fire the shotgun (hold to keep firing) |
| JUMP | Jump while held |
| INV Y | Toggle inverted Y (same setting as F5) |
| LIGHT | Toggle Original / Enhanced lighting (same as F6) |
| FLY | Toggle no-clip (same as F8); the joystick then moves where you look, up and down included |

The LIGHT, FLY and INV Y buttons light up while their mode is on, including when it was
switched with the keyboard.
| ⛶ | Fullscreen, locked to landscape where the browser allows it |

**Shotgun** (added in the port). A double-barrelled shotgun fires 3 glowing balls per
barrel, one barrel after the other, then reloads for 0.9 s. Each ball has a random
colour and is a point light: it falls, bounces off the level and lights the walls,
floor and gun around it. It fades out after 20 s; at most 16 balls exist at once. The
colours show best with Enhanced lighting (F6).

![Shotgun balls lighting the room: Original (left) and Enhanced (right)](images/shotgun-lights.jpg)

**Engine settings** are compile-time constants at the top of `src/App.cpp`
(resolution 640×480, FOV 67.5°, near/far 1/20000, windowed) and `src/Camera.cpp`
(player radius 2.5, walk speed 15 units/s, mouse sensitivity, gravity 9.81,
max climbable slope 60° in `src/3DMath.h`).
