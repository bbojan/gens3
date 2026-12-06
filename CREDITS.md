# Credits

## Original author

**Gens3 3D Engine** was created by **Dimitar Vangelovski** (2009–2011).

- The engine source code (`src/`)
- The level, `maps/map00.ase` ("Gens3 World", built in 3ds Max)
- The textures in `textures/`

Original project on the Google Code Archive:

- Source: <https://code.google.com/archive/p/gens3/source/default/source>
- Downloads: <https://code.google.com/archive/p/gens3/downloads>

The engine is free software under the **GNU General Public License, version 2**, as
stated in the header of every source file. The full license text is in
[LICENSE](LICENSE) (the original project shipped only the per-file notices). This port
keeps that license: the changes here are distributed under the same terms, and the
original copyright notices are kept unchanged.

## This port

Changes made in this repository (2026):

- SDL 1.2 → SDL2, GLU removed, fixed 30 ms simulation step
- WebAssembly / browser build with Emscripten
- Shader renderer (OpenGL 3.3 core / WebGL 2) that reproduces the original lighting
- Touch controls for phones, inverted Y for mouse and touch
- Enhanced lighting (smooth normals from the level, per-pixel)
- A double-barrelled shotgun firing glowing, bouncing balls that light the level
- Documentation in `docs/`

All changes are listed in [docs/worklog.md](docs/worklog.md).
