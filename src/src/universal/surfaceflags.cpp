/*
===========================================================================
cod2map (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/

#include "q_shared.h"
#include "assertive.h"
#include "surfaceflags.h"

int marker_surfaceflags;

infoParm_t infoParms[] =
{
	{ "bark", 0, 0x100000, 0x0, 0x0 },
	{ "brick", 0, 0x200000, 0x0, 0x0 },
	{ "carpet", 0, 0x300000, 0x0, 0x0 },
	{ "cloth", 0, 0x400000, 0x0, 0x0 },
	{ "concrete", 0, 0x500000, 0x0, 0x0 },
	{ "dirt", 0, 0x600000, 0x0, 0x0 },
	{ "flesh", 0, 0x700000, 0x0, 0x0 },
	{ "foliage", 1, 0x800000, 0x2, 0x0 },
	{ "glass", 1, 0x900000, 0x10, 0x0 },
	{ "grass", 0, 0xa00000, 0x0, 0x0 },
	{ "gravel", 0, 0xb00000, 0x0, 0x0 },
	{ "ice", 0, 0xc00000, 0x0, 0x0 },
	{ "metal", 0, 0xd00000, 0x0, 0x0 },
	{ "mud", 0, 0xe00000, 0x0, 0x0 },
	{ "paper", 0, 0xf00000, 0x0, 0x0 },
	{ "plaster", 0, 0x1000000, 0x0, 0x0 },
	{ "rock", 0, 0x1100000, 0x0, 0x0 },
	{ "sand", 0, 0x1200000, 0x0, 0x0 },
	{ "snow", 0, 0x1300000, 0x0, 0x0 },
	{ "water", 1, 0x1400000, 0x20, 0x0 },
	{ "wood", 0, 0x1500000, 0x0, 0x0 },
	{ "asphalt", 0, 0x1600000, 0x0, 0x0 },
	{ "ceramic", 0, 0x1700000, 0x0, 0x0 },
	{ "plastic", 0, 0x1800000, 0x0, 0x0 },
	{ "rubber", 0, 0x1900000, 0x0, 0x0 },
	{ "cushion", 0, 0x1a00000, 0x0, 0x0 },
	{ "fruit", 0, 0x1b00000, 0x0, 0x0 },
	{ "paintedmetal", 0, 0x1c00000, 0x0, 0x0 },
	{ "player", 0, 0x1d00000, 0x0, 0x0 },
	{ "tallgrass", 0, 0x1e00000, 0x0, 0x0 },
	{ "opaqueglass", 0, 0x900000, 0x0, 0x0 },
	{ "clipmissile", 1, 0x0, 0x80, 0x0 },
	{ "ai_nosight", 1, 0x0, 0x1000, 0x0 },
	{ "clipshot", 1, 0x0, 0x2000, 0x0 },
	{ "playerclip", 1, 0x0, 0x10000, 0x0 },
	{ "monsterclip", 1, 0x0, 0x20000, 0x0 },
	{ "vehicleclip", 1, 0x0, 0x200, 0x0 },
	{ "itemclip", 1, 0x0, 0x400, 0x0 },
	{ "nodrop", 1, 0x0, 0x80000000, 0x0 },
	{ "nonsolid", 1, 0x4000, 0x0, 0x0 },
	{ "trans", 0, 0x0, 0x20000000, 0x0 },
	{ "noncolliding", 1, 0x0, 0x4, 0x0 },
	{ "detail", 0, 0x0, 0x8000000, 0x0 },
	{ "structural", 0, 0x0, 0x10000000, 0x0 },
	{ "portal", 1, 0x80000000, 0x0, 0x0 },
	{ "canshootclip", 0, 0x0, 0x40, 0x0 },
	{ "origin", 1, 0x0, 0x0, 0x4 },
	{ "sky", 0, 0x4, 0x800, 0x0 },
	{ "nocastshadow", 0, 0x40000, 0x0, 0x0 },
	{ "onlycastshadow", 0, 0x80000, 0x0, 0x0 },
	{ "physicsGeom", 0, 0x0, 0x0, 0x400 },
	{ "lightPortal", 0, 0x0, 0x0, 0x2000 },
	{ "slick", 0, 0x2, 0x0, 0x0 },
	{ "noimpact", 0, 0x10, 0x0, 0x0 },
	{ "nomarks", 0, 0x20, 0x0, 0x0 },
	{ "nopenetrate", 0, 0x100, 0x0, 0x0 },
	{ "ladder", 0, 0x8, 0x0, 0x0 },
	{ "nodamage", 0, 0x1, 0x0, 0x0 },
	{ "mantleOn", 0, 0x2000000, 0x1000000, 0x0 },
	{ "mantleOver", 0, 0x4000000, 0x1000000, 0x0 },
	{ "mount", 0, 0x8000000, 0x1000000, 0x0 },
	{ "nosteps", 0, 0x2000, 0x0, 0x0 },
	{ "nodraw", 0, 0x80, 0x0, 0x0 },
	{ "nolightmap", 0, 0x400, 0x0, 0x0 },
	{ "nodlight", 0, 0x20000, 0x0, 0x0 },
	{ 0, 0, 0, 0, 0 }
};

/*
=============
Com_SurfaceTypeFromName
=============
*/
int Com_SurfaceTypeFromName( const char *name )
{
	int i;

	if ( !I_stricmp( name, "default" ) )
		return 0;

	for ( i = 0; i < SURF_TYPECOUNT - 1; i++ )
	{
		if ( !I_stricmp( name, infoParms[i].name ) )
			return SURF_TYPEINDEX( infoParms[i].surfaceFlags );
	}

	return -1;
}

/*
=============
Com_SurfaceTypeToName
=============
*/
const char *Com_SurfaceTypeToName( int iTypeIndex )
{
	if ( iTypeIndex > 0 && iTypeIndex < SURF_TYPECOUNT )
	{
		assert( SURF_TYPEINDEX( infoParms[iTypeIndex - 1].surfaceFlags ) == iTypeIndex );
		return infoParms[iTypeIndex - 1].name;
	}

	return "default";
}

/*
=============
Com_SurfaceBurns
=============
*/
bool Com_SurfaceBurns( int surfaceType )
{
	bool burns;

	switch ( surfaceType )
	{
	case SURF_TYPE_BARK:
	case SURF_TYPE_CARPET:
	case SURF_TYPE_CLOTH:
	case SURF_TYPE_FLESH:
	case SURF_TYPE_FOLIAGE:
	case SURF_TYPE_GRASS:
	case SURF_TYPE_PAPER:
	case SURF_TYPE_WOOD:
	case SURF_TYPE_CERAMIC:
	case SURF_TYPE_PLASTIC:
	case SURF_TYPE_RUBBER:
		burns = true;
		break;
	default:
		burns = false;
		break;
	}

	return burns;
}

/*
=============
Com_SurfaceFloats
=============
*/
bool Com_SurfaceFloats( int surfaceType )
{
	bool floats;

	switch ( surfaceType )
	{
	case SURF_TYPE_WOOD:
	case SURF_TYPE_PLASTIC:
	case SURF_TYPE_RUBBER:
	case SURF_TYPE_CUSHION:
	case SURF_TYPE_FRUIT:
		floats = true;
		break;
	default:
		floats = false;
		break;
	}

	return floats;
}

/*
=============
Com_SurfaceDensity
=============
*/
float Com_SurfaceDensity( int surfaceType )
{
	float density;

	switch ( surfaceType )
	{
	case SURF_TYPE_FRUIT:
		density = 0.15f;
		break;
	case SURF_TYPE_CUSHION:
		density = 0.2f;
		break;
	case SURF_TYPE_PLASTIC:
		density = 0.25f;
		break;
	case SURF_TYPE_PLASTER:
		density = 0.3f;
		break;
	case SURF_TYPE_WOOD:
		density = 0.5f;
		break;
	case SURF_TYPE_RUBBER:
		density = 0.6f;
		break;
	default:
		density = 1.0f;
		break;
	}

	return density;
}

/*
=============
Com_SurfaceFrictionScale
=============
*/
float Com_SurfaceFrictionScale( int surfaceType )
{
	float friction;

	switch ( surfaceType )
	{
	case SURF_TYPE_ICE:
		friction = 0.4f;
		break;
	case SURF_TYPE_SNOW:
		friction = 0.5f;
		break;
	case SURF_TYPE_MUD:
		friction = 0.7f;
		break;
	case SURF_TYPE_DIRT:
	case SURF_TYPE_GRASS:
	case SURF_TYPE_GRAVEL:
		friction = 1.0f;
		break;
	default:
		friction = 1.0f;
		break;
	}

	return friction;
}

/*
=============
Com_SurfaceBounceScale
=============
*/
float Com_SurfaceBounceScale( int surfaceType )
{
	float bounce;

	switch ( surfaceType )
	{
	case SURF_TYPE_SNOW:
		bounce = 0.2f;
		break;
	case SURF_TYPE_MUD:
		bounce = 0.1f;
		break;
	case SURF_TYPE_DIRT:
	case SURF_TYPE_GRASS:
	case SURF_TYPE_GRAVEL:
		bounce = 1.0f;
		break;
	default:
		bounce = 1.0f;
		break;
	}

	return bounce;
}
