# Known differences and limits

The stamped image has **zero differing, added or missing bytes** compared with the original `cod2map.exe` from version 1.2 of the Call of
Duty: World at War mod tools: **1,208,320 bytes**, SHA-256 `4e7bafb4750232974396d38644c2ef2c4eefdf3d4a41cf20de64e7a21c682a9d`. All 98 of 98
translation units, and with them every function, agree with the original in instruction bytes, relocations and data.

## Metadata that changes with each link

A fresh link writes a new time stamp and CodeView identity. `build/build.py --identical` sets these fields to the values of the original
image, which are recorded in `build/cod2map.json`, and recomputes the PE checksum over the result:

| Field | Original value |
| --- | --- |
| COFF time stamp and debug directory time stamp | `0x49BAEE2F` (2009-03-13 23:37:19 UTC) |
| CodeView (RSDS) GUID | `6bb113a5-90b5-438e-af15-84b8c2bc7ed1` |
| PDB age | 20 |
| PE checksum | `0x00134C0D`, computed over the stamped image |

The original PDB path, `D:\cod5\cod\cod5modtools\bin\cod2map.pdb`, is given to the linker (`/PDBALTPATH`). Headers, sections,
instructions, constants, initialised data, imports, padding and the Rich header otherwise come from ordinary compilation and linking;
the build never patches code or data.

## Reconstructed parts

The original was linked without removing unused functions, so the image shows them too. A few places leave too little in the image to
know what stood there. They carry the comment `Reconstruction (not original source)`:

- `src/universal/com_vector4_const.cpp`, `cod2map/stdafx.cpp`: the Rich header counts two C++ objects that leave no code or data in the
  image. These two files stand for them; which files they were is not known.
- `src/universal/com_memory.cpp`, `HunkDebugScope`: an unused member function with four 4-byte arguments and an empty body. Its class
  and name are not known.
- `src/qcommon/mem_track.cpp`: a unit of which only one marker variable remains.
- `cod2map/collision.cpp`, `CollisionTriIter`: the original uses the `collisionTri_t` vector before the mesh and cluster vectors. What
  used it there is not known; a type definition gives the same order.
- `cod2map/collision_decompose.cpp`, `s_traceOverlaps`: a disabled debug print whose statements are not known.
- `cod2map/collision_mesh.cpp`, `MeshTriangle::Validate`: a debug check that compiles to nothing in this build.
- `FindWindingCell_r` (`cod2map/tris.cpp`), `CopyLightmapWindingPoints` (`cod2map/tris_lightmap.cpp`), `ForEachTJuncPointOnEdge` and
  `LinkTriSurfListIntoGridTree` (`cod2map/tris_tjunc.cpp`): unused helper functions, written as plausible code.

## What is a choice

- Assertions are compiled out of the original. Their texts in the source follow the Call of Duty 4 version of the program, whose binary
  contains them; the image of this program cannot confirm them.
- `cod2map/collision_mesh.h` marks eight small vector helpers `__forceinline`. The original expands every one of their calls in place,
  also in functions where the compiler refuses to do so for a plain `inline`; each of the eight was tested by removing it.
- Inline assembler appears only in a few blocks: `Com_Memset` and `Com_Prefetch`, `BoxOnPlaneSide`, the sine/cosine, rounding and
  leading-zero helpers of `com_math.h`. The first three are Quake III Arena's published code; the others are instruction sequences that
  Visual C++ 2005 does not produce from C.
- Names without a witness are descriptive. They are listed in [INFERRED_NAMES.md](INFERRED_NAMES.md).
- Where several spellings compile to identical bytes, the spelling in the source is one of them; it is not a claim about the original
  text.

## Repeating the comparison

```text
python -I build\build.py --out <empty folder> --vc <VC folder> --vc-rtm <VC RTM folder> --sdk <Platform SDK folder> --dxsdk <DirectX SDK folder> --dxsdk-lib <folder of d3dx9.lib> --identical
```

The build compares the stamped image with the SHA-256 above. To see which bytes a link changes, compare `cod2map.exe` with
`cod2map_identical.exe` in the output folder: only the fields in the table differ.
