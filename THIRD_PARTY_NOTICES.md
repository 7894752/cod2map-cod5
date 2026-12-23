# Third-party notices

The components below are included under their own terms. Original per-file copyright and licence notices are retained in the files.

## id Software (Quake III Arena, Return to Castle Wolfenstein, Wolfenstein: Enemy Territory)

Much of the tool library, the BSP, portal and visibility code and the shared engine code descends from code published by id Software
(for example `src/common/bspfile.cpp`, `polylib.cpp`, `src/cod2map/bsp.cpp`, `tree.c`, `vis.cpp`, `visflow.cpp`, `prtfile.c`,
`src/src/universal/com_files.cpp`, `com_math.cpp`, `com_memory.cpp`, `q_parse.cpp`, `q_shared.cpp` and `src/libs/cmdlib`). Files that
carry id Software's header ("Copyright (C) 1999-2005 Id Software, Inc.", GNU GPL version 2 or, at your option, any later version)
keep it; those headers must not be removed. The files are adapted, not an original id Software or Treyarch source release.

## zlib 1.1.4 (`src/third_party/zlib-1.1.4`)

Copyright (C) 1995-2002 Jean-loup Gailly and Mark Adler. The licence is in `LICENSE` and in `zlib.h`:

> This software is provided 'as-is', without any express or implied warranty. In no event will the authors be held
> liable for any damages arising from the use of this software.
>
> Permission is granted to anyone to use this software for any purpose, including commercial applications, and to alter
> it and redistribute it freely, subject to the following restrictions:
>
> 1. The origin of this software must not be misrepresented; you must not claim that you wrote the original software.
>    If you use this software in a product, an acknowledgment in the product documentation would be appreciated but is not
>    required.
> 2. Altered source versions must be plainly marked as such, and must not be misrepresented as being the original software.
> 3. This notice may not be removed or altered from any source distribution.

This copy is altered from zlib 1.1.4 as the original program's build was, and the sources are compiled as C++. The changes against
upstream are recorded in `STUDIO_DIFF.patch`. The entry points carry the prefix `z_1_1_4_` (`zlib_prefix.h`), as in the original.

## minizip / unzip 0.15 (`src/third_party/minizip-0.15`)

"unzip 0.15 Copyright 1998 Gilles Vollant". The code was published by id Software inside the Quake III Arena source release together
with the notice kept in `unzip.cpp` and `LICENSE.minizip`. Several archive routines were rewritten in the engine's style, and the file
access goes through the engine's file wrapper.

## Qhull 2002.1 (`src/third_party/qhull-2002.1`)

Copyright (C) 1993-2002 The National Science and Technology Research Center for Computation and Visualization of Geometric Structures
(The Geometry Center), University of Minnesota. The licence is in `COPYING.txt`. The files are unchanged; the parts of the package that
the program does not use (command line programs, documentation) are not included.

## Not included

No Microsoft software (compiler, linker, libraries, Platform SDK, DirectX SDK) and no part of the original `cod2map.exe` is
distributed here. `build/cod2map.json` stores recorded constants of the original executable (its SHA-256, link time stamps, PDB GUID
and age); they are data, not code. The tool chain and SDK files must be supplied under their own licences.
