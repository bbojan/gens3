# Level format (3ds Max ASE subset)

Gens3 reads one 3ds Max **ASCII Scene Export** (`.ase`) file, `maps/map00.ase`. The
parser in `src/LoaderASE.cpp` is line-based. For each line it searches for the first
matching tag from `g_strGeneralASETags` (in `LoaderASE.h`), removes the tag and parses
the rest with `sscanf` / `strtok`. Braces are tracked on a `std::stack<char>` so the
parser knows when a material, geometry object or light is complete.

Because matching is "first tag found anywhere in the line", the **order of the tag
table matters**. Tags that share a prefix (`*MATERIAL ` vs `*MATERIAL_NAME `) only work
because of the trailing space or `{` in each table entry.

## Coordinate system

3ds Max is Z-up, OpenGL is Y-up. The loader remaps every position and normal:

```
engine.x = ase.y
engine.y = ase.z
engine.z = ase.x
```

The same remap applies to `*MESH_VERTEX`, `*TM_POS` (lights), normals and the axis
values in animation names. One unit in Max is one unit in the engine. The player sphere
has a radius of 2.5 units.

## Tags read

### Scene and materials

| Tag | Used for |
|---|---|
| `*SCENE_FILENAME` | Creates the `CScene`, so it **must come first** |
| `*MATERIAL_COUNT` | Number of materials |
| `*MATERIAL n {` | Starts material `n` |
| `*MATERIAL_NAME` | Name (material or sub-material) |
| `*MATERIAL_AMBIENT / _DIFFUSE / _SPECULAR` | RGB 0–1 |
| `*MATERIAL_SHINE` | × 128 → shininess (specular exponent, 0–128) |
| `*MATERIAL_SHINESTRENGTH` | Scales specular colour |
| `*MATERIAL_TRANSPARENCY` | > 0.01 makes the material transparent; alpha = 1 − value |
| `*MATERIAL_SELFILLUM` | Grey emission |
| `*MAP_DIFFUSE {`, `*MAP_NAME`, `*BITMAP` | Diffuse texture. Only the filename is kept: the path is split on `\`, so `C:\maps\wall.tga` → `wall.tga` |
| `*UVW_U_OFFSET / _V_OFFSET / _U_TILING / _V_TILING` | Stored but **not applied** when rendering |
| `*NUMSUBMTLS`, `*SUBMATERIAL n {` | Multi/sub-object materials, selected per face by `*MESH_MTLID` |

### Geometry (`*GEOMOBJECT {`)

| Tag | Used for |
|---|---|
| `*NODE_NAME` | Object name; also checked for animation keywords (see below) |
| `*NODE_PARENT` | Checked for animation keywords, so objects can inherit animation from a parent's name |
| `*MESH_NUMVERTEX`, `*MESH_NUMFACES` | Counts. The following lists are read with exactly this many lines |
| `*MESH_VERTEX_LIST {` | Positions |
| `*MESH_FACE_LIST {` | `A: B: C:` indices, `AB/BC/CA` edge flags, `*MESH_SMOOTHING`, `*MESH_MTLID`. Parsed by fixed token position, so the line layout must match Max's exporter exactly |
| `*MESH_NUMTVERTEX`, `*MESH_TVERTLIST {` | UVW coordinates |
| `*MESH_NUMTVFACES`, `*MESH_TFACELIST {` | Texture indices per face |
| `*NODE_TM` → `*TM_ROW0..2` | Rotation rows of a mesh's node, used to bring its normals into world space (the exporter writes normals in object space, but vertices in world space) |
| `*MESH_NORMALS {` | One `*MESH_FACENORMAL` + three `*MESH_VERTEXNORMAL` lines per face. The original stored but never used them; the port uses the vertex normals for Enhanced lighting. Values written as NaN (`-1.#QNB`) fall back to the flat normal |
| `*PROP_CASTSHADOW`, `*PROP_RECVSHADOW` | Stored, unused |
| `*MATERIAL_REF` | Index into the material list. A missing tag means no material (default grey) |

Every face must be a triangle (Max always exports triangles). A mesh without texture
vertices still renders, using UV (0, 0).

### Lights (`*LIGHTOBJECT {`)

| Tag | Used for |
|---|---|
| `*NODE_NAME` | Name. Also used as an animation **rotation centre** (see below) |
| `*TM_POS` | Position |
| `*LIGHT_USELIGHT` | 0 disables the light |
| `*LIGHT_COLOR` | RGB |
| `*LIGHT_INTENS` | Quadratic attenuation = 1 / intensity |
| `*LIGHT_ATTNEND` | Stored, unused |
| `*LIGHT_SHADOWS Off/Mapped/Raytraced` | Stored, unused |

Only the first 8 enabled lights are used; the renderer ignores the rest. (The original
ran past the end of its `GL_Light[]` array, see [known issues](known-issues.md).)

Tags not in the table (cameras, helpers, `*NODE_TM` blocks, animation tracks, …) are
skipped. Their braces are still counted while inside a known object.

## Textures

- Only `.tga` is supported: uncompressed 24/32-bit, 16-bit (5-5-5), or RLE-compressed
  24/32-bit.
- Files are loaded from `textures/<filename>`. A missing file falls back to
  `textures/nofile.tga`. If that is also missing the engine exits.
- A 32-bit TGA (with an alpha channel) makes every face using it **transparent**: those
  faces are drawn in the sorted, blended pass.
- Textures are mipmapped (originally with `gluBuild2DMipmaps`, now with the engine's
  own builder in `ImageGL.cpp`), and both rescale to power-of-two sizes first, so
  textures don't need power-of-two dimensions.

## Animation by naming convention

The ASE exporter's own animation tracks are ignored. Instead, an object animates when
its `*NODE_NAME` or `*NODE_PARENT` contains the word `Rotate` or `Translate`. The name
is split on spaces, tabs and quotes, and parameters are read **by token position**.
Axis values use Max order (X Y Z) and are remapped as described above.

### Rotation

```
*NODE_NAME "<ObjectName> Rotate <X> <Y> <Z> <CenterName>"
```

- `X Y Z`: degrees added **per frame** around each axis (Max axes).
- `CenterName`: the `*NODE_NAME` of a **light object** whose position is the pivot.
  Rotation centres are looked up among lights only. A centre that matches nothing
  rotates around the world origin.
- Example from the original level: `"Fan1 Rotate 0 15 0 RotCenter15"` spins 15° per
  frame around Max's Y axis, about the light `RotCenter15`.

### Translation (oscillation)

```
*NODE_NAME "<ObjectName> Translate <X> <Y> <Z> <speed> <range>"
```

- The object moves along `(X, Y, Z) × range × sin(phase)`. `phase` starts at 0 and
  grows by `speed` degrees per frame.
- Example from the original level: `"Box16 Translate 0 0 1 6 5.5"` moves up and down
  by ±5.5 units on Max's Z axis. One full cycle takes 60 frames (about 2 s at the
  33 FPS cap).

### Notes

- The first word (the object's own name) is not read for animation. The keyword is
  found anywhere in the name, but parameters always come from token positions 2–6,
  so the keyword must be the second word.
- Rotation centres in the original level (`RotCenter1`, `RotCenter4`, `RotCenter15`)
  are Omni lights.
- The original level also has names like `"Box29 RotObject RotCenter4 0 0 3"`.
  `RotObject` doesn't contain `Rotate`, so these objects only animate if their
  `*NODE_PARENT` does (e.g. a parent named `"DimeRot Rotate 0 0 3 RotCenter4"`).
- Animated **lights** also work: their position is animated the same way. A light
  whose name contains `RotCenter` and is shorter than 16 characters is not treated as
  an animated light.
- The player can stand on animated meshes. Ground gravity is 0 on them, so the moving
  object carries the player.
- An object has either rotation or translation, not both, because only the first
  keyword found is used.
- A light that is used as a rotation centre is still a real light in the scene. Set
  `LIGHT_USELIGHT 0` on it if it should not light anything.
