# Evidence

The reconstruction is checked against one binary, the original `cod2map.exe` (Call of Duty: World at War mod tools 1.2, linked
2009-03-13, 1,208,320 bytes). Everything else below informed names, types, file organisation and code shape; none of it replaced the
comparison with the image.

## The original program

- Machine code, relocations, data, imports and the Rich header: the compiler (Visual C++ 2005 SP1, 14.00.50727.762, and the RTM compiler
  for Qhull), the linker version, the flags (`/O2`, `/MT`, `/GS`, `/EHsc`, `/Zi`) and the import libraries.
- Strings in the binary: console and error messages, option names, key names and format strings.
- The debug directory: the PDB path `D:\cod5\cod\cod5modtools\bin\cod2map.pdb`.
- The program was linked without discarding unused functions, so the image shows the complete function set of its source files.

## Published source

- id Software: Quake III Arena (`q3map`, `common`, `qcommon`) and the Return to Castle Wolfenstein and Wolfenstein: Enemy Territory
  source releases. The tool library, the BSP, portal and visibility code and the shared engine code descend from them; where the
  binary agrees, their text is kept as published.
- Qhull 2002.1, zlib 1.1.4 and minizip (unzip 0.15).

## Other builds of the same code family

- The link map of the 64-bit `cod2rad` of the World at War mod tools, which names the shared files and functions of the same build tree.
- World at War console builds, whose link maps and debug information name shared engine code, types and members.
- The Call of Duty 4 Xbox 360 debug builds (2007) and the Black Ops dedicated server symbol files, which name earlier and later versions
  of the same shared files.
- The Call of Duty 4 version of this tool, the predecessor of this program, whose binary contains assertion texts with expressions, file
  names and line numbers.
