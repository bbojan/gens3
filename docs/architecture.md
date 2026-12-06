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
    App --> Draw[CDrawGL<br/>shader renderer]
    App --> Cam[CCamera<br/>input, movement, collision]
    Draw --> Light[Lighting.cpp<br/>material + light parameters]
    Draw --> Anim[CAnimObject]
    Cam --> Math[3DMath<br/>vectors, collision helpers]
    Anim --> Math
    Image --> Scene
    Draw --> Scene
    Cam --> Scene
```

| File(s) | Role |
|---|---|
| `App.h/.cpp` | Entry point, SDL init, window and GL context, main loop, fixed-step timing, projection matrix, log file, F6/F12 keys, touch entry points for the web page |
| `LoaderASE.h/.cpp` | Line-by-line ASE parser that builds a `CScene` |
| `Scene.h/.cpp` | Owns the lists of materials, geometry objects, lights and animation objects |
| `Material`, `SubMaterial`, `MapDiffuse` | Material colours, shininess, transparency, self-illumination; one diffuse texture each; multi/sub-object materials |
| `GeomObject`, `Mesh`, `MeshFace`, `MeshFaceNormal`, `MeshVertexNormal`, `MeshTVertList`, `MeshTFaceList`, `MeshTface`, `TextureUVW`, `Vertex` | Mesh data: vertices, triangle indices, texture vertices/faces, normals |
| `LightObject`, `ColorRGB` | Omni light position, colour, intensity |
| `AnimObject` | Rotation/translation animation for one mesh or light |
| `ImageGL.h/.cpp` | TGA loader and OpenGL texture creation (own mipmap builder) |
| `DrawGL.h/.cpp` | Shader renderer: builds the vertex buffers, draws opaque and sorted transparent triangles, applies animations |
| `Lighting.h/.cpp` | Turns ASE materials and lights into shader parameters, face normal calculation |
| `Shotgun.h/.cpp` | Port addition: the shotgun, its balls (physics, collision against a grid of the level's static triangles) and their lights |
| `Camera.h/.cpp` | Mouse and touch look, WASD and joystick movement, jump, no-clip, inverted Y, collision and gravity, view matrix |
| `3DMath.h/.cpp` | `CVector`, dot/cross/normalize, sphere-plane classification, point-in-triangle, edge collision, 4×4 matrices |
| `Triangle.h/.cpp` | Unused helper type |
| `common.h` | Shared system/GL/SDL includes per platform; MSVC `#pragma comment(lib, …)` |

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
2. `SDL_Init(SDL_INIT_VIDEO | SDL_INIT_TIMER)`.
3. `CreateWindowGL`: request RGB 8-8-8, a depth buffer and double buffering, and an
   OpenGL 3.3 core context (OpenGL ES 3.0 in the browser). Create the window and
   context, log the GL version, and build the projection matrix (equal to
   `gluPerspective`). The original requested RGB 5-5-5 and 16-bit depth through
   `SDL_SetVideoMode`.
4. `CLoaderASE` parses `maps/map00.ase` into a `CScene`.
5. `CImageGL::LoadGLTextures` loads `textures/nofile.tga` as texture 0. It then loads
   every distinct `*BITMAP` from `textures/` and marks a material transparent if its
   TGA has an alpha channel or its `*MATERIAL_TRANSPARENCY` is greater than 0.01.
6. `CDrawGL::InitializeGL` compiles the shaders, sets GL state (depth test, back-face
   culling), builds one vertex buffer for all opaque triangles grouped by object and
   material, and collects every transparent triangle into a list.
7. Place the camera at (10, 0, 10). Natively the mouse is captured at once; in the
   browser it is captured when the player clicks.

## Per frame (`CApp::OnFrame`)

The original ran everything once per frame and busy-waited until 30 ms had passed. The
port separates simulation from rendering. Natively `OnFrame` runs in a `while` loop; in
the browser `emscripten_set_main_loop` calls it once per display frame.

```
OnEvent                     SDL events: keys (Esc, F6, F12), mouse motion, clicks, resize
mouse look                  every frame, from the summed relative mouse and touch motion
OnSimulate × n              fixed 30 ms steps (catches up at most 0.25 s after a stall):
    CCamera::Update             keyboard and joystick movement, jump, no-clip
    CDrawGL::AnimateObjects     rewrite vertex lists of animated meshes / light positions
    CCamera::CheckCameraCollision   sphere against every triangle in the scene, then gravity
    CShotgun::Fire / Update     fire if the trigger is held; move and bounce the balls
OnRender
    CCamera::GetViewMatrix      equal to gluLookAt
    CDrawGL::SetView            projection, view, camera position
    SetExtraLights              ball lights and muzzle flash, after the level's lights
    DrawNonTransparentSurfaces
    DrawBalls                   emissive spheres
    DrawTransparentSurfaces     view-space depth sort, blended, depth writes off
    DrawGun                     depth cleared first, so the gun never sinks into walls
SDL_GL_SwapWindow
```

The original `OnExecute` loop is described in the first git commit.

### Rendering

The original renderer used fixed-function OpenGL in immediate mode: one
`glBegin(GL_TRIANGLES)` block, reopened whenever the texture changed, with
`glMaterial*` and `glLight*` for lighting. The port replaces it with vertex buffers and
one shader pair that computes the same result. A native screenshot from the new
renderer differs from the old one by 0.00/255 on average (at most 1/255).

- **Vertex data:** position, flat normal, UV and smooth normal (11 floats per vertex). All opaque
  triangles go into one vertex buffer, grouped by object and material, and each group
  is one `glDrawArrays` call. Animated objects re-upload their range with
  `glBufferSubData` after each simulation step.
- **Flat normals** are calculated from each triangle's own vertices, as in the
  original. Degenerate triangles get a zero normal instead of a division by zero.
- **Smooth normals** come from the level's `*MESH_NORMALS` (3ds Max smoothing groups),
  which the original ignored. The loader rotates them into world space with the
  object's `*NODE_TM`. Animated objects rotate them by the object's current angles
  each step. Where a level normal is missing (NaN in the file) or points away from its
  face, the flat normal is used.
- **Lighting** is the fixed-function formula: emission + Σ attenuation × (ambient +
  diffuse + specular) over the lights, with a local viewer, clamped, then multiplied by
  the texture (`GL_MODULATE`). Two modes, switched with F6 (or the LIGHT button):
  - **Original** (default): per-vertex (Gouraud) with flat normals, matching the 2011
    renderer.
  - **Enhanced**: per-pixel with smooth normals. Curved objects (the skull, some
    pipes) shade smoothly instead of showing facets; flat walls gain smoother light
    falloff near lights.

  ![Original (left) and Enhanced (right) lighting on the rotating skull](images/lighting-original-vs-enhanced.jpg)
- Material and light values are converted as before: Ambient, diffuse and specular come from the
  ASE colours. Specular is multiplied by `SHINESTRENGTH × 100` (×1 for transparent
  materials), shininess is `SHINE × 128`, and `SELFILLUM` becomes emission. A material
  with transparency uses `1 − TRANSPARENCY` as its diffuse alpha.
- Objects with no material (`MATERIAL_REF` −1) use texture 0 and a fixed grey material.
- **Transparent triangles** are sorted every frame, back to front, by the view-space
  depth of their centre, computed from the current (animated) vertices. They are then
  rebuilt into a buffer in that order and drawn in runs per material, with two-sided
  lighting, culling off, blending on and depth writes off. The original sorted with a
  transposed matrix, ignored the camera position and used load-time positions (see
  [known issues](known-issues.md)).
- Face material IDs wrap modulo the number of sub-materials, as in 3ds Max.
- Lights: every light with `LIGHT_USELIGHT 1` becomes a point light in the shader (to a
  maximum of 8; extra lights are ignored). Ambient is 10% of the light colour, diffuse and specular equal the
  colour, attenuation is constant 1 + quadratic `1 / LIGHT_INTENS`. Global ambient is
  black.

### Shotgun (`CShotgun`, port addition)

- **Firing:** the trigger (left mouse button, F, or the FIRE touch button) fires the
  right barrel, then the left one 0.15 s later if still held, then reloads for 0.9 s.
  A short click between two simulation steps is latched, so it still fires. Each
  barrel fires 3 balls from inside the player's collision sphere (so never from inside
  a wall) at 40 units/s with about ±3.5° spread.
- **Balls:** radius 0.35, random hue (HSV with saturation 0.8), gravity 30 units/s²,
  4 substeps per 30 ms step so they can't pass through walls. At most 16; the oldest is
  removed first. They live 20 s and fade over the last 3 s.
- **Collision:** at startup the static (non-animated) triangles go into a uniform grid
  (4-unit cells). Each substep a ball tests the triangles in the cells it overlaps:
  closest point on the triangle, push out, reflect the normal velocity × 0.6 and keep
  97% of the tangential velocity. Balls pass through animated objects.
- **Lights:** each ball is a point light with its colour × 2, quadratic attenuation
  0.01 (half brightness at 10 units), no ambient. A warm muzzle flash light lasts
  70 ms. The shader has room for 24 lights: the level's (at most 8, as in the original)
  plus these.
- **Drawing:** balls are spheres drawn with their colour as emission. The gun (two
  barrels, rib, receiver, wooden forend) is built in code and placed in front of the
  camera each frame, with a recoil kick; it is lit by the same lights, so it picks up
  the balls' colours.

### Collision and movement (`CCamera`)

- The player is a sphere of radius 2.5 at the camera position.
- **Brute force:** every simulation step, every triangle in the scene is tested. The sphere is
  classified against the triangle's plane. If it intersects, the engine checks whether
  the projected centre lies inside the triangle (angle-sum test) and pushes the sphere
  out along the normal. Otherwise it tests the edges (`EdgeSphereCollision`) and pushes
  out from the closest edge point.
- A surface whose normal is within 60° of vertical counts as ground. On ground, gravity
  is a small constant (0 on animated objects, so platforms can carry the player). In
  the air, a timer grows each frame and the fall speed is `9.81 × timer`.
- Forward movement uses `up × strafe`, so the player walks horizontally wherever they
  look. In no-clip mode the player moves along the view direction instead.
- Jumping adds 0.33 units of height per step while the key is held, so there is no
  impulse or jump limit.
- On touch screens the joystick gives analog forward and strafe values
  (`SetAnalogMove`) that are added to the keyboard movement, and the JUMP button acts
  like Space (`SetJumpHeld`). Look drags add to the same relative motion as the mouse.
- Inverted Y (F5 or the INV Y button) is one setting, `CCamera::SetInvertMouse`, so it
  applies to both mouse and touch. No-clip (F8 or the FLY button) is likewise one
  setting, `CCamera::SetNoClip`, and the LIGHT button calls the same toggle as F6.

### Animation (`CAnimObject::Animate`)

Each animated object keeps a copy of its **original** vertices. Every simulation step:

1. The accumulated angles `cax, cay, caz` grow by `ax, ay, az` degrees.
2. Each original vertex is rotated around the rotation centre (`Rx · Ry · Rz`).
3. A translation offset `(tx, ty, tz) × range × sin(phase)` is added, and the phase
   grows by `speed` degrees.

The result replaces the mesh's vertex list (or, for a light, its position). The
original applied the step once per frame and relied on its 30 ms frame cap. The port
applies it once per fixed 30 ms simulation step, so the speed matches the original at
any display refresh rate.
