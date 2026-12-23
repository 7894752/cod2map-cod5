/*
===========================================================================
Copyright (C) 1999-2005 Id Software, Inc.

This file is part of Quake III Arena source code.

Quake III Arena source code is free software; you can redistribute it
and/or modify it under the terms of the GNU General Public License as
published by the Free Software Foundation; either version 2 of the License,
or (at your option) any later version.

Quake III Arena source code is distributed in the hope that it will be
useful, but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with Foobar; if not, write to the Free Software
Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA  02110-1301  USA
===========================================================================
*/

#include "../src/universal/com_math.h"
#include "qbsp.h"
#include "../libs/cmdlib/cmdlib.h"
#include "../src/universal/assertive.h"
#include "../common/targetplatform.h"
#include "lod.h"

typedef struct {
	const char	*name;
	const char	*description;
	int			( *handler )( int argc, const char **argv );
} bspOption_t;

qboolean noCurveBrushes;
char dest[1024];

qboolean fulldetail = qfalse;
qboolean nowater = qfalse;
qboolean verboseentities = qfalse;
qboolean onlyents = qfalse;
char com_errorMessage[4096] = {0};
qboolean nodetail = qfalse;
qboolean nofill = qfalse;
char tempsource[1024] = {0};
char name[1024] = {0};
int entity_num = 0;
char source[1024] = {0};
qboolean leaktest = qfalse;
qboolean byteSwapOnly = qfalse;
float blockSize = 0.0f;
int sweepSplit = 0;
qboolean staticModelCollMaps = qfalse;
qboolean displayCollMapWarnings = qfalse;
qboolean nosubdivide = qfalse;
int testExpand = 0;
float listSlowEntities = 0.0f;
int sourcePlatform = PLATFORM_VOID;

int			brushMethod = 2;
qboolean	reorderTris = qtrue;

extern qboolean	debugPortals;
extern float	sampleScale;
extern float	subdivisions;
extern float smoothAngle;
extern int warnLayerUses;
extern float warnLayerArea;
extern int reflectionDebug;
extern bool debugLightmaps;

#define SMOOTH_ANGLE_RADIANS_PER_DEGREE ( (float) ( Q_PI / 180.0 ) )
#define SMOOTH_ANGLE_COSINE_EPSILON 0.001f

static void PrintUsage( void );
void Swap_Init( void );

extern const char *g_mapSourceDir;	// map.cpp
extern char g_selfReferenceText[2048];
extern bool g_selfReference;

void	ProcessTerrainPatches( entity_t *entity );
void	OpenPolyFile( void );
void	ClosePolyFile( void );
void	BuildPortalsAndCells( bspbrush_t *brushes, tree_t *tree, qboolean leaked );
void	EmitDrawSurfaces( entity_t *entity, tree_t *tree );
void	FilterCollisionSurfsIntoTree( entity_t *entity, tree_t *tree );
void	AddBrushNeighborBevels( bspbrush_t *brushList );
void InitBrushSideTree( const entity_t *entity );
void ClipEntityBrushSides( const entity_t *entity );
void CreateBrushSideDrawSurfs( const entity_t *entity );
void ShutdownBrushSideTree( void );
void AssignCellReflectionProbes( tree_t *tree );
void AssignSurfaceReflectionProbes( tree_t *tree, int firstSurface );
void SortDrawSurfs( void );
void AssignPrimaryLights( void );
void BuildLightRegions( void );
void DrawLayeredMaterialReferences( void );
void	TestExpandBrushes( void );
void OpenGridFiles( void );
void CloseGridFiles( void );
void SaveOriginalReflectionProbes( void );
void FreeOriginalReflectionProbes( void );
void SavePrimaryLights( void );
void CheckPrimaryLightChanges( void );
void ParsePrimaryLights( void );
void SetPhysicsInertia( void );
void InitErrorLog( void );
void CheckSourceMapTimes( const char *filename );
void LoadBspFileReflectionProbes( const char *filename );
static void LoadSourceMap( char *filename );

int		VisMain( int argc, char **argv );
void	SetFileExtensionRoot( const char *root );
void	ConvertBSPFile( const char *srcName, const char *dstName );
extern "C" void FS_InitToolFilesystem( const char *basePath, const char *gameDir, const char *baseGame );
extern "C" char installDir[1024];

void Com_StripExtension( const char *in, char *out );

static void ClampBlockSize( void );
static int Option_PcToXenon( int argc, const char **argv );
static int Option_XenonToPc( int argc, const char **argv );
static int Option_Platform( int argc, const char **argv );

static void ProcessWorldModel( void ) {
	entity_t *e;
	bspface_t *faces;
	tree_t *tree;
	qboolean leaked;

	BeginBrushModel();
	e = &entities[0];
	e->firstDrawSurf = 0;
	OpenPolyFile();
	ProcessTerrainPatches( e );
	PatchMapDrawSurfs( e );
	InitBrushSideTree( &entities[0] );
	ClipEntityBrushSides( &entities[0] );
	faces = MakeVisibleBspFaceList( entities[0].brushes );
	tree = FaceBSP( faces );
	MakeTreePortals( tree );
	FilterStructuralBrushesIntoTree( e, tree );
	if ( FloodEntities( tree ) ) {
		FillOutside( tree->headnode );
		FilterVisibleBrushSides( entities[0].brushes, tree );
		faces = MakeVisibleBspFaceList( entities[0].brushes );
		FreeTree( tree );
		tree = FaceBSP( faces );
		MakeTreePortals( tree );
		FilterStructuralBrushesIntoTree( e, tree );
		leaked = qfalse;
	} else {
		_printf( "**********************\n" );
		_printf( "******* leaked *******\n" );
		_printf( "**********************\n" );
		LeakFile( tree );
		if ( leaktest ) {
			_printf( "--- MAP LEAKED, ABORTING LEAKTEST ---\n" );
			exit( -1 );
		}
		leaked = qtrue;
	}
	CreateBrushSideDrawSurfs( &entities[0] );
	ClosePolyFile();
	BuildPortalsAndCells( entities[0].brushes, tree, leaked );
	NumberClusters( tree );
	if ( !leaked ) {
		WritePortalFile( tree );
	}
	FloodAreas( tree );
	FilterDetailBrushesIntoTree( e, tree );
	if ( !nosubdivide ) {
		SubdivideDrawSurfs( e, tree );
	}
	AssignCellReflectionProbes( tree );
	AssignSurfaceReflectionProbes( tree, 0 );
	SortDrawSurfs();
	AssignPrimaryLights();
	BuildLightRegions();
	EmitDrawSurfaces( e, tree );
	FilterCollisionSurfsIntoTree( e, tree );
	AddBrushNeighborBevels( e->brushes );
	EndBrushModel( tree->headnode );
	ShutdownBrushSideTree();
	FreeTree( tree );
	if ( testExpand ) {
		TestExpandBrushes();
	}
}

static void ProcessSubModel( void ) {
	entity_t *e;
	node_t *node;
	bspbrush_t *brush, *newBrush;
	tree_t *tree;

	BeginBrushModel();
	e = &entities[entity_num];
	e->firstDrawSurf = numMapDrawSurfs;
	ProcessTerrainPatches( e );
	PatchMapDrawSurfs( e );
	SortDrawSurfs();
	node = AllocNode();
	node->planenum = PLANENUM_LEAF;
	for ( brush = e->brushes; brush; brush = brush->next ) {
		newBrush = CopyBrush( brush );
		newBrush->next = node->brushlist;
		node->brushlist = newBrush;
	}
	tree = AllocTree();
	tree->headnode = node;
	InitBrushSideTree( e );
	ClipEntityBrushSides( e );
	CreateBrushSideDrawSurfs( e );
	if ( !nosubdivide ) {
		SubdivideDrawSurfs( e, tree );
	}
	AssignSurfaceReflectionProbes( tree, e->firstDrawSurf );
	EmitDrawSurfaces( e, tree );
	FilterCollisionSurfsIntoTree( e, tree );
	AddBrushNeighborBevels( e->brushes );
	EndBrushModel( node );
	ShutdownBrushSideTree();
	FreeTree( tree );
}

static void ProcessPhysicsModel( void ) {
	entity_t *e;
	node_t *node;
	bspbrush_t *brush, *newBrush;

	BeginPhysicsModel();
	e = &entities[entity_num];
	e->firstDrawSurf = numMapDrawSurfs;
	node = AllocNode();
	node->planenum = PLANENUM_LEAF;
	for ( brush = e->physicsBrushes; brush; brush = brush->next ) {
		newBrush = CopyBrush( brush );
		newBrush->next = node->brushlist;
		node->brushlist = newBrush;
	}
	AddBrushNeighborBevels( e->physicsBrushes );
	EndPhysicsModel( node );
}

static void PrintSlowEntity( const entity_t *entity, double elapsed ) {
	const char *mapName;
	int entNum;

	if ( entity->brushes ) {
		mapName = GetMapName( entity->brushes->mapInfoIndex );
		entNum = entity->brushes->entitynum;
	} else if ( entity->physicsBrushes ) {
		mapName = GetMapName( entity->physicsBrushes->mapInfoIndex );
		entNum = entity->physicsBrushes->entitynum;
	} else {
		assert( entity->patches );
		mapName = GetMapName( entity->patches->mapName );
		entNum = entity->patches->entitynum;
	}
	_printf( "entity %i in map %s took %.1f seconds to process (entity %i of %i to process)\n", entNum, mapName, elapsed, entity_num, num_entities );
}

static void ProcessModels( void ) {
	qboolean priorVerbose;
	entity_t *entity;
	double lastPrintTime;
	double start;
	double finish;
	unsigned int modelIndex;

	priorVerbose = verbose;
	lastPrintTime = 0;
	for ( entity_num = 0; entity_num < num_entities; entity_num++ ) {
		entity = &entities[entity_num];
		if ( !entity->brushes && !entity->physicsBrushes && !entity->patches ) {
			continue;
		}
		qprintf( "############### model %i ###############\n", diskBrushModelCount );
		if ( entity_num == 0 ) {
			ProcessWorldModel();
			lastPrintTime = I_FloatTime();
			if ( !verbose ) {
				_printf( "Finished processing world entity\n\n" );
			}
		} else {
			start = I_FloatTime();
			if ( !verbose && start - lastPrintTime > 10.0 ) {
				_printf( "Processing entity %i of %i\n", entity_num + 1, num_entities );
				lastPrintTime = start;
			}
			ProcessSubModel();
			if ( entity->physicsBrushes ) {
				ProcessPhysicsModel();
			}
			if ( listSlowEntities > 0 ) {
				finish = I_FloatTime();
				if ( finish - start >= listSlowEntities ) {
					PrintSlowEntity( entity, finish - start );
					lastPrintTime = finish;
				}
			}
		}
		if ( !verboseentities ) {
			verbose = qfalse;
		}
	}
	DrawLayeredMaterialReferences();
	for ( modelIndex = 1; modelIndex < diskBrushModelCount; modelIndex++ ) {
		assert( diskBrushModels[modelIndex].numBrushes || diskBrushModels[modelIndex].numSurfaces || (diskBrushModels[modelIndex].triSoupCount[TRIS_TYPE_LAYERED] && diskBrushModels[modelIndex].triSoupCount[TRIS_TYPE_SIMPLE]) );
	}
	verbose = priorVerbose;
}

void Com_Error( errorParm_t code, const char *format, ... ) {
	va_list	argptr;
	char	msg[32768];

	va_start( argptr, format );
	vsprintf( msg, format, argptr );
	va_end( argptr );
	_printf( msg );
}

void MyAssertHandler( const char *filename, int line, int type, const char *fmt, ... )
{
	va_list	argptr;

	va_start( argptr, fmt );
	_vsnprintf( com_errorMessage, sizeof( com_errorMessage ), fmt, argptr );
	va_end( argptr );
	com_errorMessage[sizeof( com_errorMessage ) - 1] = 0;
	_printf( com_errorMessage );
	exit( 0 );
}

void InitQ3MapFileSystem( void ) {
	FS_InitToolFilesystem( installDir, "", "" );
}

void Bspinfo( int count, char **fileNames ) {
	int i;
	int fileSize;
	FILE *curFile;
	int found;
	unsigned int extensionIndex;
	const char *extensions[] = { "d3d" };

	if ( count < 1 ) {
		_printf( "No files to dump info for.\n" );
		return;
	}
	Swap_Init();
	for ( i = 0; i < count; i++ ) {
		_printf( "---------------------\n" );
		found = 0;
		StripExtension( fileNames[i] );
		for ( extensionIndex = 0; extensionIndex < sizeof( extensions ) / sizeof( extensions[0] ); extensionIndex++ ) {
			SetFileExtensionRoot( extensions[extensionIndex] );
			strcpy( source, fileNames[i] );
			DefaultExtension( source, GetBspExtension() );
			curFile = fopen( source, "rb" );
			if ( !curFile ) {
				continue;
			}
			found++;
			fileSize = Q_filelength( curFile );
			fclose( curFile );
			_printf( "%s: %i\n", source, fileSize );
			LoadBSPFile( source, 1 );
			PrintBSPFileSizes( fileSize );
			_printf( "---------------------\n" );
		}
		if ( !found ) {
			Error( "no bsp files with name '%s'\n", fileNames[i] );
		}
	}
}

void GetOutputFileName( const char *extension, char *filename, int size ) {
	int length;
	I_strncpyz( filename, tempsource[0] ? tempsource : name, size );
	Com_StripExtension( filename, filename );
	length = I_strlen( filename );
	I_strncpyz( filename + length, extension, size - length );
}

static void LoadSourceMap( char *filename ) {
	OpenGridFiles();
	if ( tempsource[0] ) LoadMapFile( tempsource );
	else LoadMapFile( filename );
	CloseGridFiles();
}

void OnlyEnts( void ) {
	char out[1024];
	int brushCount;
	int i;

	sprintf( out, "%s%s", source, GetBspExtension() );
	LoadBSPFile( out, 0 );
	num_entities = 0;
	SaveOriginalReflectionProbes();
	SavePrimaryLights();
	LoadSourceMap( name );
	FreeOriginalReflectionProbes();
	ParsePrimaryLights();
	CheckPrimaryLightChanges();
	SetModelNumbers();
	UnparseEntitiesWithOrigins();
	brushCount = 0;
	for ( i = 0; i < num_entities; i++ ) {
		brushCount += CountBrushList( entities[i].brushes );
		brushCount += CountBrushList( entities[i].physicsBrushes );
	}
	if ( brushCount != numbrushes ) {
		CheckSourceMapTimes( out );
		Error( "\nERROR: Brush count has changed from %d to %d.  You cannot use '-onlyents' when the brushes have changed.", numbrushes, brushCount );
	}
	assert( targetPlatform != PLATFORM_VOID );
	WriteBSPFile( out, false );
}

static void LoadExistingReflectionProbes( void ) {
	char path[1024];
	FILE *file;
	sprintf( path, "%s%s", source, GetBspExtension() );
	file = fopen( path, "rb" );
	if ( !file ) return;
	fclose( file );
	LoadBspFileReflectionProbes( path );
	SaveOriginalReflectionProbes();
}

void Q3MapFatalError(const char *format, va_list args)
{
	vprintf(format, args);
	_printf("\r\n");
	fflush(stdout);
	exit(-1);
}

void SetQ3MapErrorHandler(void) {
	SetErrorHandler(Q3MapFatalError);
}

float ParseSmoothAngle( const char *value, const char *name ) {
	float angle;

	angle = atof( value );
	if ( angle <= 0.0f ) {
		_printf( "%s = 0\n", name );
		return 1.0f;
	} else if ( angle >= 180.0f ) {
		_printf( "%s = 180\n", name );
		return 1.0f;
	} else {
		_printf( "%s = %g\n", name, angle );
		return I_fmax( 0.0f, cos( angle * SMOOTH_ANGLE_RADIANS_PER_DEGREE ) - SMOOTH_ANGLE_COSINE_EPSILON );
	}
}

static void SetPcFileExtensions( void ) {
	SetFileExtensionRoot( "d3d" );
}

void SetPlatformFileExtensions( void ) {
	assert( targetPlatform != PLATFORM_VOID );
	SetPcFileExtensions();
}

static int Option_LoadFrom( int argc, const char **argv ) {
	if ( argc < 2 ) {
		PrintUsage();
	}
	strcpy( tempsource, argv[1] );
	if ( strstr( tempsource, "map_source_wii" ) ) {
		g_mapSourceDir = "map_source_wii";
	}
	return 2;
}

static int ByteSwapBspFile( const char *path ) {
	SetFileExtensionRoot( "d3d" );
	SetQdirFromPath( path );
	InitQ3MapFileSystem();

	strcpy( source, ExpandArg( path ) );
	StripExtension( source );
	strcat( source, GetBspExtension() );
	strcpy( dest, source );
	ReplaceDirectoryInPath( dest, platformNames[sourcePlatform], platformNames[targetPlatform] );

	printf( "\nCopying bsp: \n" );
	printf( "\t %s -> \n", source );
	printf( "\t %s \n", dest );
	ConvertBSPFile( source, dest );
	return 0;
}

static int Option_OnlyEnts( int argc, const char **argv ) {
	_printf( "onlyents = true\n" );
	onlyents = qtrue;
	return 1;
}

static int Option_Verbose( int argc, const char **argv ) {
	verbose = qtrue;
	return 1;
}

static int Option_VerboseEntities( int argc, const char **argv ) {
	_printf( "verboseentities = true\n" );
	verboseentities = qtrue;
	return 1;
}

static int Option_BlockSize( int argc, const char **argv ) {
	if ( argc < 2 ) {
		PrintUsage();
	}
	blockSize = atof( argv[1] );
	ClampBlockSize();
	if ( blockSize != 0 ) {
		_printf( "blocksize is %g units\n", blockSize );
	} else {
		_printf( "blocksize is disabled\n", blockSize );
	}
	return 2;
}

static void ClampBlockSize( void ) {
	if ( blockSize > 0 && blockSize <= 64 ) {
		blockSize = 64;
	} else if ( blockSize <= 0 ) {
		blockSize = 0;
	}
}

static int Option_SampleScale( int argc, const char **argv ) {
	float	scale;

	if ( argc < 2 ) {
		PrintUsage();
	}
	scale = atof( argv[1] );
	if ( scale <= 0 ) {
		Error( "sampleScale must be > 0" );
	}
	sampleScale = 1.0f / scale;
	_printf( "each lightmap sample will be scaled by %g\n", scale );
	return 2;
}

static int Option_NoWater( int argc, const char **argv ) {
	_printf( "nowater = true\n" );
	nowater = qtrue;
	return 1;
}

static int Option_NoCurves( int argc, const char **argv ) {
	_printf( "nocurves = true\n" );
	noCurveBrushes = qtrue;
	return 1;
}

static int Option_NoDetail( int argc, const char **argv ) {
	_printf( "nodetail = true\n" );
	nodetail = qtrue;
	return 1;
}

static int Option_FullDetail( int argc, const char **argv ) {
	_printf( "fulldetail = true\n" );
	fulldetail = qtrue;
	return 1;
}

static int Option_NoSubdivide( int argc, const char **argv ) {
	_printf( "nosubdivide = true\n" );
	nosubdivide = qtrue;
	return 1;
}

static int Option_StaticModelCollMaps( int argc, const char **argv ) {
	_printf( "staticModelCollMaps = true\n" );
	staticModelCollMaps = qtrue;
	return 1;
}

static int Option_DisplayCollMapWarnings( int argc, const char **argv ) {
	_printf( "displayCollMapWarnings = true\n" );
	displayCollMapWarnings = qtrue;
	return 1;
}

static int Option_SmoothAngle( int argc, const char **argv ) {
	if ( argc < 2 ) {
		PrintUsage();
	}
	smoothAngle = ParseSmoothAngle( argv[1], "smoothAngle" );
	return 2;
}

static int Option_Subdivisions( int argc, const char **argv ) {
	if ( argc < 2 ) {
		PrintUsage();
	}
	subdivisions = atof( argv[1] );
	if ( subdivisions < 0 ) {
		subdivisions = 0;
	}
	if ( subdivisions != 0 ) {
		_printf( "automatically subdividing everything to %g x %g units\n", subdivisions, subdivisions );
	} else {
		_printf( "automatic subdivision disabled\n" );
	}
	return 2;
}

static int Option_LeakTest( int argc, const char **argv ) {
	_printf( "leaktest = true\n" );
	leaktest = qtrue;
	return 1;
}

static int Option_BrushMethod( int argc, const char **argv ) {
	struct {
		const char	*name;
		int			method;
	} methods[] = {
		{ "players", 2 },
		{ "bullets", 1 },
		{ "all", -1 },
		{ "none", 0 },
	};
	unsigned int	i;

	if ( argc < 2 ) {
		PrintUsage();
	}
	for ( i = 0 ; i < sizeof( methods ) / sizeof( methods[0] ) ; i++ ) {
		if ( !I_stricmp( argv[1], methods[i].name ) ) {
			brushMethod = methods[i].method;
			return 2;
		}
	}
	_printf( "Invalid brush method '%s'.  Valid methods are:\n", argv[1] );
	for ( i = 0 ; i < sizeof( methods ) / sizeof( methods[0] ) ; i++ ) {
		_printf( "  %s\n", methods[i].name );
	}
	exit( -1 );
}

static int Option_ExpandPlayer( int argc, const char **argv ) {
	_printf( "Writing expanded.map for player collision.\n" );
	testExpand = 1;
	return 1;
}

static int Option_ExpandBullet( int argc, const char **argv ) {
	_printf( "Writing expanded.map for bullet collision.\n" );
	testExpand = 2;
	return 1;
}

static int Option_DebugPortals( int argc, const char **argv ) {
	debugPortals = qtrue;
	return 1;
}

static int Option_DebugLightmaps( int argc, const char **argv ) {
	debugLightmaps = true;
	return 1;
}

static int Option_NoReorderTris( int argc, const char **argv ) {
	reorderTris = qfalse;
	return 1;
}

static int Option_ListSlowEntities( int argc, const char **argv ) {
	if ( argc < 2 ) {
		PrintUsage();
	}
	listSlowEntities = atof( argv[1] );
	return 2;
}

static int Option_WarnLayerUses( int argc, const char **argv ) {
	if ( argc < 2 ) {
		PrintUsage();
	}
	warnLayerUses = atoi( argv[1] ) + 1;
	return 2;
}

static int Option_WarnLayerArea( int argc, const char **argv ) {
	if ( argc < 2 ) {
		PrintUsage();
	}
	warnLayerArea = atof( argv[1] );
	return 2;
}

static int Option_ReflectionDebug( int argc, const char **argv ) {
	if ( argc < 2 ) {
		PrintUsage();
	}
	reflectionDebug = atoi( argv[1] );
	return 2;
}

static const bspOption_t options[] = {
	{ "-platform", "Required if not copying a bsp between platforms; specifies target platform", Option_Platform },
	{ "-pcToXenon", "Copies a PC bsp to a Xenon bsp", Option_PcToXenon },
	{ "-xenonToPc", "Copies a Xenon bsp to a PC bsp", Option_XenonToPc },
	{ "-v", "Verbose; enables extra compilation messages", Option_Verbose },
	{ "-verboseEntities", "Includes verbose messages for submodels if '-v' is given", Option_VerboseEntities },
	{ "-onlyEnts", "Compile doesn't touch triggers, geometry, or lighting", Option_OnlyEnts },
	{ "-sampleScale", "Scales all lightmaps; 2 doubles pixel size, 0.5 halves it", Option_SampleScale },
	{ "-blockSize", "Grid size for regular BSP splits; 0 uses largest possible", Option_BlockSize },
	{ "-subdivisions", "Divides all geometry on a grid; only works for small maps", Option_Subdivisions },
	{ "-noSubdivide", "Ignores the 'tessSize' setting in all materials", Option_NoSubdivide },
	{ "-staticModelCollMaps", "(Legacy support) Use collmaps for static models", Option_StaticModelCollMaps },
	{ "-displayCollMapWarnings", "Display missing collmap warnings", Option_DisplayCollMapWarnings },
	{ "-smoothAngle", "Smooth surfaces are only smoothed at angles less than this", Option_SmoothAngle },
	{ "-loadFrom", "Reads this map instead, but still writes to <mapfile>", Option_LoadFrom },
	{ "-noWater", "Ignores all water brushes", Option_NoWater },
	{ "-noCurves", "Ignores all patch and terrain geometry", Option_NoCurves },
	{ "-noDetail", "Ignores all detail brushes", Option_NoDetail },
	{ "-fullDetail", "Turns all detail brushes into structural brushes", Option_FullDetail },
	{ "-leakTest", "Quits immediately if the map leaked", Option_LeakTest },
	{ "-brushMethod", "Brush optimization method (players/bullets/all/none)", Option_BrushMethod },
	{ "-expandPlayer", "Writes a map for Radiant to see player-to-brush collision", Option_ExpandPlayer },
	{ "-expandBullet", "Writes a map for Radiant to see bullet-to-brush collision", Option_ExpandBullet },
	{ "-debugPortals", "Writes a _portals.map showing portal/structural geometry", Option_DebugPortals },
	{ "-debugLightmaps", "Fills lightmaps with random colors to show seams", Option_DebugLightmaps },
	{ "-noReorderTris", "Disables reordering of optimized triangles for T&L cache", Option_NoReorderTris },
	{ "-listSlowEntities", "Lists entities that process in more than this many seconds", Option_ListSlowEntities },
	{ "-warnLayerUses", "Generates warnings for layer combos used this many or fewer times", Option_WarnLayerUses },
	{ "-warnLayerArea", "Generates warnings for layer combos used less than this many square inches", Option_WarnLayerArea },
	{ "-reflectionDebug", "Reflection debug mode. 1 is rainbow colors.", Option_ReflectionDebug },
};

static int Option_Platform( int argc, const char **argv ) {
	if ( argc < 2 ) {
		PrintUsage();
	}
	PlatformSelect( argv[1] );
	return 2;
}

static int Option_PcToXenon( int argc, const char **argv ) {
	sourcePlatform = PLATFORM_PC;
	targetPlatform = PLATFORM_XENON;
	return 1;
}

static int Option_XenonToPc( int argc, const char **argv ) {
	sourcePlatform = PLATFORM_XENON;
	targetPlatform = PLATFORM_PC;
	return 1;
}

static void PrintUsage( void ) {
	unsigned int	i;

	_printf( "USAGE: cod2map [options] mapname, where options are 0 or more of the following.\n" );
	_printf( "Options ignore capitalization; it is only present in the list for clarity.\n" );
	for ( i = 0 ; i < sizeof( options ) / sizeof( options[0] ) ; i++ ) {
		_printf( "%-20s %s\n", options[i].name, options[i].description );
	}
	exit( -1 );
}

static int ParseOption( int argc, const char **argv ) {
	unsigned int	i;

	for ( i = 0 ; i < sizeof( options ) / sizeof( options[0] ) ; i++ ) {
		if ( !_stricmp( argv[0], options[i].name ) ) {
			return options[i].handler( argc, argv );
		}
	}
	_printf( "\n\nUnknown argument '%s'\n\n", argv[0] );
	PrintUsage();
	return 0;
}

static void ParseOptions( int argc, const char **argv ) {
	int		argsUsed;

	while ( argc > 0 ) {
		argsUsed = ParseOption( argc, argv );
		vsanityCheck( argsUsed > 0, "%s", va( "%i:%s", argsUsed, argv[0] ) );
		argc -= argsUsed;
		argv += argsUsed;
	}
}

int main( int argc, char **argv ) {
	double	start, end;
	char	path[1024];

	_printf( "CoD2Map v1.1 (c) 2002 Id Software Inc. / Infinity Ward\n" );
	SetQ3MapErrorHandler();
	lightGridHeader.rowAxis = 0;
	lightGridHeader.colAxis = 1;
	memset( lightGridHeader.rowDataStart, 255, sizeof( lightGridHeader.rowDataStart ) );

	if ( argc < 2 ) {
		PrintUsage();
	}

	if ( !strcmp( argv[1], "-info" ) ) {
		Bspinfo( argc - 2, argv + 2 );
		return 0;
	}

	if ( !strcmp( argv[1], "-vis" ) ) {
		VisMain( argc - 1, argv + 1 );
		return 0;
	}

	_printf( "---- cod2map ----\n" );

	tempsource[0] = 0;
	ParseOptions( argc - 2, (const char **)argv + 1 );

	start = I_FloatTime();

	ThreadSetDefault();

	if ( sourcePlatform != PLATFORM_VOID ) {
		return ByteSwapBspFile( argv[argc - 1] );
	}

	if ( !IsPlatformValid() ) {
		return 0;
	}

	SetPlatformFileExtensions();
	SetQdirFromPath( argv[argc - 1] );
	InitQ3MapFileSystem();

	strcpy( source, ExpandArg( argv[argc - 1] ) );
	StripExtension( source );

	// delete portal and line files
	sprintf( path, "%s%s", source, GetPrtExtension() );
	remove( path );
	sprintf( path, "%s.lin", source );
	remove( path );

	strcpy( name, ExpandArg( argv[argc - 1] ) );
	if ( strcmp( name + strlen( name ) - 4, ".reg" ) ) {
		// if we are doing a full map, delete the last saved region map
		sprintf( path, "%s.reg", source );
		remove( path );

		DefaultExtension( name, ".map" );	// might be .reg
	}

	InitErrorLog();
	g_selfReference = false;
	memset( g_selfReferenceText, 0, sizeof( g_selfReferenceText ) );

	// if onlyents, just grab the entites and resave
	if ( onlyents ) {
		OnlyEnts();
		return 0;
	}

	LoadExistingReflectionProbes();
	LoadSourceMap( name );
	FreeOriginalReflectionProbes();
	ParsePrimaryLights();
	SetModelNumbers();
	SetPhysicsInertia();
	InitWaterCells();

	BeginBSPFile();
	ProcessModels();
	EndBSPFile();

	end = I_FloatTime();
	_printf( "%5.0f seconds elapsed\n", end - start );

	if ( g_selfReference ) {
		_printf( "WARNING: Self-reference Prefab: %s ", g_selfReferenceText );
	}

	return 0;
}

void ReadMapBlockSize( entity_t *ent ) {
	const char *value;
	value = ValueForKey( ent, "blocksize" );
	assert( value );
	if ( blockSize == 0 && value[0] && value[0] != '0' ) {
		blockSize = atof( value );
		ClampBlockSize();
		_printf( "map blocksize is %g units\n", blockSize );
	}
}
