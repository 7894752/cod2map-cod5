# cod2map — Call of Duty: World at War Map Compiler (Byte-Identical Source)

Compiles with Visual C++ 2005 (8.0) to the exact bytes of the original `cod2map.exe`, with the metadata stamp described below.

A source reconstruction of `cod2map.exe`, the map compiler (brush and patch processing, BSP tree, portals and visibility, triangle
surfaces and their tessellation, merging and collision data, convex decomposition of collision meshes, water and burnable grass data,
light-grid input, lightmap layout and the output files) that shipped with version 1.2 of the Call of Duty: World at War mod tools
(linked 2009-03-13). The source is written so that Microsoft Visual C++ 2005 reproduces the original machine code and layout.

This project is not affiliated with or endorsed by Activision, Treyarch, Infinity Ward, id Software, ZeniMax or Microsoft.
"Call of Duty" and "Quake" are trademarks of their respective owners and are used here only to describe what the code is.
No game data, no original binary and no Microsoft software is part of this repository.

## Status

- **98 of 98** translation units compile and link into the image; every function of the image is identical to the original in code,
  relocations and data.
- The program links normally. `--identical` writes a separate copy with the recorded link-time stamp fields (PE time stamp, debug
  directory time stamp, CodeView GUID and age, and the PE checksum computed from the result). That copy is **byte-identical** to the
  original: 1,208,320 bytes, SHA-256 `4e7bafb4750232974396d38644c2ef2c4eefdf3d4a41cf20de64e7a21c682a9d`. Code, data, imports, layout
  and the Rich header come from compilation and linking; the stamp changes only the metadata fields.
- Byte identity proves the compiled image, not the source text: where several spellings compile to the same bytes, the choice among
  them is not evidence about the original.

Details: [docs/KNOWN_DIFFERENCES.md](docs/KNOWN_DIFFERENCES.md). The C/C++ runtime, zlib, minizip and Qhull are third-party code.

## Requirements

- Windows and Python 3.9 or later (standard library only).
- Visual C++ 2005 SP1: `cl.exe` 14.00.50727.762 and `link.exe` 8.00.50727.762, with its static runtime.
- Visual C++ 2005 RTM: `cl.exe` 14.00.50727.42, for the twelve Qhull units, as the original Rich header records.
- Windows Server 2003 R2 Platform SDK (March 2006): headers, import libraries and `mt.exe`.
- DirectX SDK (August 2007): headers. DirectX SDK (March 2008): `d3dx9.lib`.
- Every tool and library file the build uses is SHA-256 pinned in `build/cod2map.json`; other versions are refused.

## Build

```bat
python -I build\build.py --out <empty folder> --vc <VC folder> --vc-rtm <VC RTM folder> --sdk <Platform SDK folder> --dxsdk <DirectX SDK folder> --dxsdk-lib <folder of d3dx9.lib> --identical
```

The folders can also be given as the environment variables `COD2MAP_VC`, `COD2MAP_VC_RTM`, `COD2MAP_SDK`, `COD2MAP_DXSDK` and
`COD2MAP_DXSDK_LIB`. The build runs from any working directory and any location of the repository. It compiles the 98 units listed in
`build/cod2map.json` (well under a minute), links them and embeds the manifest. With `--identical` it also writes
`cod2map_identical.exe`; the last line is `IDENTICAL to the original image` when that file equals the original. It never runs the
resulting program. The output folder also receives the compiler and linker logs, the link map and the PDB.

## Binaries

This repository contains no executables. The program it rebuilds is the original `cod2map.exe` from the World at War mod tools;
if you just need the tool, use the official mod tools.

## How the match is established

Each function is compiled with the original compiler and measured flags. Its instruction bytes, relocation targets, jump tables and
C++ exception-handling contributions must agree with the original. The complete linked image is then compared byte for byte,
including headers, data, imports and padding. The per-function checks used private tooling; the standalone build needs only the
source in `src/` and the manifest in `build/cod2map.json`. Where several spellings give identical bytes, the choice among them is not
evidence about the original source.

## Repository layout

```
src/        the reconstruction (cod2map/ the map compiler, common/ shared tool code, libs/ command line and file helpers,
            src/ engine code: universal, qcommon, bgame, physics, win32 and xanim, third_party/ Qhull 2002.1, zlib 1.1.4 and
            minizip 0.15)
build/      build.py, cod2map.json (units, flags, link line, pinned tool chain, recorded stamp values)
docs/       known differences, evidence, inferred names
COPYING     GPLv3 with id Software's additional terms
THIRD_PARTY_NOTICES.md
```

## License

GPL-3.0-or-later with the additional terms id Software applied to its Wolfenstein source releases: see [COPYING](COPYING). Files that
carry id Software's original Quake III Arena header keep it (GPL version 2 or, at your option, any later version), which is used
here under version 3. Third-party code (Qhull, zlib, minizip) is under its own terms: see [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

## Credits

- Reconstruction by Jane.
- Published by Rose.

Evidence and sources (details in [EVIDENCE.md](docs/EVIDENCE.md) and [INFERRED_NAMES.md](docs/INFERRED_NAMES.md)):

- id Software: Quake III Arena and the Return to Castle Wolfenstein and Wolfenstein: Enemy Territory source releases, the base of
  the engine family.
- The Geometry Center, University of Minnesota (Qhull 2002.1), Jean-loup Gailly and Mark Adler (zlib 1.1.4), Gilles Vollant
  (minizip).
- Function and variable names come from strings in the binary, the published sources above and the symbol tables, link maps and
  debug information of other builds of the same game family, wherever the compiled image agrees; the rest are descriptive.

## Ports

This repository is the byte-identical reference build and stays that way. Ports to x64, to modern compilers or to other
platforms are welcome as forks; the hope is that someone takes this on.
