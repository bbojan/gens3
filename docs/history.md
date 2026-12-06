# Commit history

Every commit on `main`, oldest first, with what it contains. The detailed reasons are
in the [work log](worklog.md).

| Commit | Date | What it contains |
|---|---|---|
| `328e265` | 2026-12-06 | **Original source, unchanged.** Gens3 v0.5.5 beta by Dimitar Vangelovski as of SVN revision 9, rebuilt byte-for-byte from the SVN pristine copies. Includes the NetBeans project, `src/Makefile_old` and `src/Readme`. 63 files |
| `9976e60` | 2026-12-06 | The original level `maps/map00.ase` and the 20 TGA textures |
| `07ef12b` | 2026-12-06 | Documentation in `docs/`, `CREDITS.md`, work log and prompts log |
| `63e7c17` | 2026-12-06 | **Step 1 of the browser port.** SDL 1.2 → SDL2, GLU removed, fixed 30 ms simulation step, relative mouse, own mipmap builder; Emscripten web build using legacy GL emulation; `port.mk` and `web/shell.html` |
| `dbf3ce5` | 2026-12-06 | Work log note: the sources use CRLF line endings |
| `e83ef6f` | 2026-12-06 | Removed the NetBeans project, `src/Makefile_old` and SVN metadata; `port.mk` became `Makefile`; `.gitignore` trimmed |
| `ee67c93` | 2026-12-06 | Prompts log entry |
| `2e6c4a2` | 2026-12-07 | **Step 2.** Shader renderer for OpenGL 3.3 core and WebGL 2 that reproduces the original lighting (F6 per-pixel option), fixed transparent sort, light cap, material-ID wrap; `GLCompat.cpp` removed. Touch controls with autodetect, inverted Y for mouse and touch. GPL v2 `LICENSE`. All docs updated |
| `ffc1bc1` | 2026-12-07 | GitHub Actions workflow that builds the web version and deploys it to GitHub Pages |
| `4b18fcd` | 2026-12-07 | Log entries for the repository website link |
| `7fda62a` | 2026-12-07 | LIGHT and FLY touch buttons (F6 / F8 on touch), keyboard and button states kept in step, this history page |
| `51b5db1` | 2026-12-07 | Original / Enhanced lighting: the loader reads `*NODE_TM` and rotates the level's smooth normals into world space; Enhanced = per-pixel with smooth normals; mode message and window title; comparison image |
| `0427a1f` | 2026-12-07 | Shotgun: glowing balls with physics that are point lights, gun model with recoil, FIRE touch button, 24 shader lights |
| (this commit) | 2026-12-07 | `presentation/`: a 64-slide HTML deck about the engine and the port (diagrams, screenshots), deployed to `/gens3/presentation/`; `GENS3_NOGUN` debug switch |

To see the original code: `git show 328e265:src/DrawGL.cpp`, or compare it with the
port: `git diff 328e265 -- src/`.
