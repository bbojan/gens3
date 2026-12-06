# Architecture

All source lives flat in `src/`. Classes use the `C` prefix and Hungarian-style member
names (`m_pScene`, `m_fRadius`, …).

## Module map

```mermaid
flowchart TD
    main["main() — App.cpp"] --> App[CApp]
    App -->|startup| Loader[CLoaderASE]
    Loader -->|builds| Scene[CScene]
    App -->|startup| Image[CImageGL<br/>TGA → GL textures]
    App --> Draw[CDrawGL<br/>renderer]
    App --> Cam[CCamera<br/>input, movement, collision]
    Draw --> Light[Lighting.cpp<br/>materials + GL lights]
    Draw --> Anim[CAnimObject]
    Cam --> Math[3DMath<br/>vectors, collision helpers]
    Anim --> Math
    Image --> Scene
    Draw --> Scene
    Cam --> Scene
```

| File(s) | Role |
|---|---|
| `App.h/.cpp` | Entry point, SDL init, window creation, main loop, frame timing, log file, F12 fullscreen |
| `LoaderASE.h/.cpp` | Line-by-line ASE parser that builds a `CScene` |
| `Scene.h/.cpp` | Owns the lists of materials, geometry objects, lights and animation objects |
| `Material`, `SubMaterial`, `MapDiffuse` | Material colours, shininess, transparency, self-illumination; one diffuse texture each; multi/sub-object materials |
| `GeomObject`, `Mesh`, `MeshFace`, `MeshFaceNormal`, `MeshVertexNormal`, `MeshTVertList`, `MeshTFaceList`, `MeshTface`, `TextureUVW`, `Vertex` | Mesh data: vertices, triangle indices, texture vertices/faces, normals |
| `LightObject`, `ColorRGB` | Omni light position, colour, intensity |
| `AnimObject` | Rotation/translation animation for one mesh or light |
| `ImageGL.h/.cpp` | TGA loader and OpenGL texture creation (mipmapped through GLU) |
| `DrawGL.h/.cpp` | Rendering of opaque and transparent triangles, applying animations |
| `Lighting.h/.cpp` | `glMaterial*` setup per material, `glLight*` setup and per-frame positioning, face normal calculation |
| `Camera.h/.cpp` | Mouse look, WASD movement, jump, no-clip, collision and gravity |
| `3DMath.h/.cpp` | `CVector`, dot/cross/normalize, sphere-plane classification, point-in-triangle, edge collision, 4×4 matrices |
| `Triangle.h/.cpp` | Unused helper type |
| `common.h` | Shared system/GL/SDL includes; MSVC `#pragma comment(lib, …)` |

## Data model

```
CScene
├── vector<CMaterial*>       indexed by *MATERIAL_REF
│   ├── CMapDiffuse*         texture filename, GL texture index, transparent flag, UV offset/tiling
│   └── vector<CSubMaterial*>   indexed by a face's *MESH_MTLID
│       └── CMapDiffuse*
├── vector<CGeomObject*>
│   └── CMesh*
│       ├── vector<CVertex>          positions
│       ├── vector<CMeshFace>        3 vertex indices + material ID + smoothing group
│       ├── vector<CMeshFaceNormal>  parsed from the file but not used for rendering
│       ├── CMeshTVertList*          UVW texture coordinates
│       └── CMeshTFaceList*          3 texture-vertex indices per face
├── vector<CLightObject*>    position, colour, intensity, enabled flag
└── vector<CAnimObject*>     original vertices + animation parameters + index of the target object
```

Everything is allocated with `new` and held through raw pointers. Ownership flows
downward: `CScene`'s destructor deletes its children. Note that a material and all of
its sub-materials currently share **one** `CMapDiffuse` (see
[known issues](known-issues.md)). Most getters return
`std::vector` **by value**, which copies the vector on every call, including inside
per-triangle loops.

## Startup (`CApp::OnInit`)

1. Open `gens3.log`.
2. `SDL_Init(SDL_INIT_EVERYTHING)`. Query fullscreen modes. If the largest mode is
   smaller than 640×480, use it instead.
3. `CreateWindowGL`: request RGB 5-5-5, 16-bit depth, double buffering. Call
   `SDL_SetVideoMode(..., SDL_HWSURFACE | SDL_OPENGLBLIT)`, then set up the viewport
   and projection with `gluPerspective`.
4. `CLoaderASE` parses `maps/map00.ase` into a `CScene`.
5. `CImageGL::LoadGLTextures` loads `textures/nofile.tga` as texture 0. It then loads
   every distinct `*BITMAP` from `textures/` and marks a material transparent if its
   TGA has an alpha channel or its `*MATERIAL_TRANSPARENCY` is greater than 0.01.
6. `CDrawGL::InitializeGL` sets GL state (depth test, back-face culling, texturing),
   collects every transparent triangle into `m_TrData`, creates up to eight GL lights
   and enables lighting.
7. Place the camera at (10, 0, 10), hide the cursor.

## Per frame (`CApp::OnExecute` → `OnRender`)

```
poll SDL events  (Esc / F12 / window resize)
CalculateFrameRate()        frame interval, FPS in the window title
glClear, glLoadIdentity
CCamera::Update             strafe vector, mouse look (warp to centre), keyboard movement
CDrawGL::AnimateObjects     rewrite vertex lists of animated meshes / light positions
CCamera::CheckCameraCollision   sphere against every triangle in the scene, then gravity
CCamera::Look               gluLookAt
UpdateLights                glLightfv(GL_POSITION) for each enabled light
DrawNonTransparentSurfaces
DrawTransparentSurfaces     view-space depth sort (quicksort), blended, depth writes off
SDL_GL_SwapBuffers
busy-wait until 30 ms have passed since the frame started (about 33 FPS cap)
```

### Rendering

- Rendering is immediate mode: one `glBegin(GL_TRIANGLES)` block, which is closed and
  reopened whenever the bound texture changes. It sends `glNormal3f` /
  `glTexCoord2f` / `glVertex3f` for each vertex.
- Normals are **recalculated every frame** from the triangle's own vertices, so all
  shading is flat per face. The normals and smoothing groups in the ASE file are
  ignored.
- Materials map to fixed-function lighting. Ambient, diffuse and specular come from the
  ASE colours. Specular is multiplied by `SHINESTRENGTH × 100` (×1 for transparent
  materials), shininess is `SHINE × 128`, and `SELFILLUM` becomes emission. A material
  with transparency uses `1 − TRANSPARENCY` as its diffuse alpha.
- Objects with no material (`MATERIAL_REF` −1) use texture 0 and a fixed grey material.
- Transparent triangles get a representative point when the level loads. Every frame
  that point is transformed by the current modelview matrix and the triangles are
  sorted back to front. They are drawn with two-sided lighting, culling off and depth
  writes off. The point is computed from the vertices at load time, so animated
  transparent objects sort by their original position.
- Lights: every light with `LIGHT_USELIGHT 1` becomes a positional GL light (to a
  maximum of 8). Ambient is 10% of the light colour, diffuse and specular equal the
  colour, attenuation is constant 1 + quadratic `1 / LIGHT_INTENS`. Global ambient is
  black.

### Collision and movement (`CCamera`)

- The player is a sphere of radius 2.5 at the camera position.
- **Brute force:** every frame, every triangle in the scene is tested. The sphere is
  classified against the triangle's plane. If it intersects, the engine checks whether
  the projected centre lies inside the triangle (angle-sum test) and pushes the sphere
  out along the normal. Otherwise it tests the edges (`EdgeSphereCollision`) and pushes
  out from the closest edge point.
- A surface whose normal is within 60° of vertical counts as ground. On ground, gravity
  is a small constant (0 on animated objects, so platforms can carry the player). In
  the air, a timer grows each frame and the fall speed is `9.81 × timer`.
- Forward movement uses `up × strafe`, so the player walks horizontally wherever they
  look. In no-clip mode the player moves along the view direction instead.
- Jumping adds 0.33 units of height per frame while the key is held, so there is no
  impulse or jump limit.

### Animation (`CAnimObject::Animate`)

Each animated object keeps a copy of its **original** vertices. Every frame:

1. The accumulated angles `cax, cay, caz` grow by `ax, ay, az` degrees.
2. Each original vertex is rotated around the rotation centre (`Rx · Ry · Rz`).
3. A translation offset `(tx, ty, tz) × range × sin(phase)` is added, and the phase
   grows by `speed` degrees.

The result replaces the mesh's vertex list (or, for a light, its position). The step
is applied once per frame rather than scaled by time, so animation speed depends on
the frame rate. The 30 ms frame cap keeps it roughly steady.
