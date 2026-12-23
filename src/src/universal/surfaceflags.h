/*
===========================================================================
cod2map (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/

#ifndef SURFACEFLAGS_H
#define SURFACEFLAGS_H

#define CONTENTS_NONE 0
#define CONTENTS_SOLID			1
#define SURF_SKY 0x4
#define SURF_NODRAW				0x80
#define SURF_NOCASTSHADOW		0x40000

#define SURF_PORTAL				( 1 << 31 )

#define SURF_TYPE_SHIFT 20
#define SURF_TYPE_MASK 0x01F00000
#define SURF_TYPE_DEFAULT         0
#define SURF_TYPE_BARK            1
#define SURF_TYPE_BRICK           2
#define SURF_TYPE_CARPET          3
#define SURF_TYPE_CLOTH           4
#define SURF_TYPE_CONCRETE        5
#define SURF_TYPE_DIRT            6
#define SURF_TYPE_FLESH           7
#define SURF_TYPE_FOLIAGE         8
#define SURF_TYPE_GLASS           9
#define SURF_TYPE_GRASS           10
#define SURF_TYPE_GRAVEL          11
#define SURF_TYPE_ICE             12
#define SURF_TYPE_METAL           13
#define SURF_TYPE_MUD             14
#define SURF_TYPE_PAPER           15
#define SURF_TYPE_PLASTER         16
#define SURF_TYPE_ROCK            17
#define SURF_TYPE_SAND            18
#define SURF_TYPE_SNOW            19
#define SURF_TYPE_WATER           20
#define SURF_TYPE_WOOD            21
#define SURF_TYPE_ASPHALT         22
#define SURF_TYPE_CERAMIC         23
#define SURF_TYPE_PLASTIC         24
#define SURF_TYPE_RUBBER          25
#define SURF_TYPE_CUSHION         26
#define SURF_TYPE_FRUIT           27
#define SURF_TYPE_PAINTED_METAL   28
#define SURF_TYPE_PLAYER          29
#define SURF_TYPE_TALL_GRASS      30
#define SURF_TYPECOUNT 31
#define SURF_TYPEINDEX( x ) ( (byte)( ( (x) & SURF_TYPE_MASK ) >> SURF_TYPE_SHIFT ) )

#define CONTENTS_NONCOLLIDING	0x0004
#define CONTENTS_MISSILECLIP		0x0080
#define CONTENTS_CLIPSHOT			0x2000
#define CONTENTS_WATER 0x20
#define CONTENTS_VEHICLECLIP 0x200
#define CONTENTS_AI_NOSIGHT 0x1000
#define CONTENTS_PLAYERCLIP 0x10000
#define CONTENTS_MONSTERCLIP 0x20000
#define CONTENTS_ORIGIN 0x1000000
#define CONTENTS_STRUCTURAL 0x10000000
#define CONTENTS_TRANSLUCENT 0x20000000
#define TOOL_ORIGIN 4
#define TOOL_SPLITGEO 0x100
#define TOOL_PHYSICSGEOM 0x400
#define TOOL_LIGHTPORTAL 0x2000
#define TOOL_DONTSPLITLIGHTS 0x8000
#define SURF_NODAMAGE 1
#define SURF_NOIMPACT 0x10
#define SURF_NOMARKS 0x20
#define SURF_NOLIGHTMAP 0x400
#define SURF_NOSTEPS 0x2000
#define SURF_NONSOLID 0x4000
#define CONTENTS_DETAIL			0x8000000

struct infoParm_t
{
	char *name;
	int clearSolid;
	int surfaceFlags;
	int contents;
	int toolFlags;
};

extern "C" infoParm_t infoParms[];

int Com_SurfaceTypeFromName( const char *name );
const char *Com_SurfaceTypeToName( int iTypeIndex );
bool Com_SurfaceBurns( int surfaceType );
bool Com_SurfaceFloats( int surfaceType );
float Com_SurfaceDensity( int surfaceType );
float Com_SurfaceFrictionScale( int surfaceType );
float Com_SurfaceBounceScale( int surfaceType );

#endif
