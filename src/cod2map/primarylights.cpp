/*
===========================================================================
cod2map (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/
#include "qbsp.h"
#include "tris.h"
#include "../src/universal/aabbtree.h"
#include "../common/primarylights_region.h"
#include "../common/poly2d.h"
#include <new>
#include <float.h>

enum { PRIMARY_LIGHT_NONE = 0, PRIMARY_LIGHT_UNASSIGNED = 256 };
enum { HULL_WINDING_LIMIT = 34 };

struct PrimaryLightSurfaceTree
{
	vec3_t midPoint;
	vec3_t halfSize;
	mapDrawSurface_t *surfaces;
	int surfaceCount;
	PrimaryLightSurfaceTree *children;
	int childCount;
};

struct PrimaryLightTrace
{
	vec3_t midPoint;
	vec3_t halfDelta;
	vec3_t absHalfDelta;
};

struct PrimaryLightSampleWork
{
	triSurf_t *surf;
	vec3_t origin;
	vec3_t sAxis;
	vec3_t tAxis;
	bool enabled[MAX_MAP_PRIMARY_LIGHTS];
	mapDrawSurface_t *lastHit[MAX_MAP_PRIMARY_LIGHTS];
};

struct PrimaryLightRegion
{
	unsigned int hullCount;
	LightRegionHull *hulls[MAX_HULLS_PER_LIGHT];
};

extern entity_t *g_sunEntity;	// map.cpp

static int savedPrimaryLightCount;
static PrimaryLightSurfaceTree *primaryLightSurfaceTree;
static PrimaryLightRegion s_lightRegion[MAX_MAP_PRIMARY_LIGHTS];
static DiskPrimaryLight savedPrimaryLights[MAX_MAP_PRIMARY_LIGHTS];

int IntForKey( const entity_t *ent, const char *key );
void DeleteKey( entity_t *ent, const char *key );
const entity_t *FindEntityByKeyValue( const entity_t *ents, int entCount, const char *key, const char *value );
void PrintMapError( int type, const vec3_t pos, const vec3_t normal, int mapIndex, int entitynum, int brushnum, const char *fmt, ... );

static bool TraceIntersectsDrawSurface( const PrimaryLightTrace *trace, mapDrawSurface_t *ds );
static bool TraceIntersectsTriangleSoup( const PrimaryLightTrace *trace, mapDrawSurface_t *ds );
static bool TraceIntersectsTriangle( const PrimaryLightTrace *trace, const vec3_t p0, const vec3_t p1, const vec3_t p2 );
static bool TraceIntersectsPatch( const PrimaryLightTrace *trace, mapDrawSurface_t *ds );
static bool TraceIntersectsBrushSurface( const PrimaryLightTrace *trace, mapDrawSurface_t *ds );
static mapDrawSurface_t *TracePrimaryLight_r( PrimaryLightSurfaceTree *node, PrimaryLightTrace *trace );
static bool TraceIntersectsBox( PrimaryLightTrace *trace, vec3_t midPoint, vec3_t halfSize );
static void SamplePrimaryLights( float area, const vec2_t st, const vec2_t coords[], int vertCount, void *context, int areaIndex );
static bool AssignSurfacePrimaryLight( triSurf_t *surf, int lightIndex, const vec3_t point );
static mapDrawSurface_t *TraceToPrimaryLight( const DiskPrimaryLight *light, const vec3_t point, mapDrawSurface_t *lastHit );
static bool PrimaryLightAffectsPoint( const DiskPrimaryLight *light, const vec3_t point );
static bool PrimaryLightAffectsSurface( int lightIndex, const triSurf_t *surf );
static bool CullWindingFromLightRegion( winding_t *w, const vec3_t midPoint, const vec3_t halfSize, const vec3_t origin, const PrimaryLightRegion *region );
static bool CullWindingFromLightRegionHull( winding_t *w, const vec3_t midPoint, const vec3_t halfSize, const vec3_t origin, const LightRegionHull *hull );
static bool CullWindingOnAxis( winding_t *w, float x, float y, float z, float origin, float midPoint, float halfSize );
static float GetPrimaryLightCosHalfFov( const DiskPrimaryLight *light );
static void AddPrimaryLightPatchFaces( LightRegionSource *light, mapDrawSurface_t *ds, int singleSided, LightRegionFace **faces );
static void AddPrimaryLightTriangleSoupFaces( LightRegionSource *light, mapDrawSurface_t *ds, int singleSided, LightRegionFace **faces );
static void AddPrimaryLightBrushFace( LightRegionSource *light, mapDrawSurface_t *ds, int singleSided, LightRegionFace **faces );
static unsigned int CollectPrimaryLightSurface( LightRegionSource *light, int surfaceIndex, const vec3_t midPoint, const vec3_t halfSize, unsigned int count, mapDrawSurface_t **surfaces );
static void PrimaryLightSurfaceBounds( int surfaceIndex, vec3_t midPoint, vec3_t halfSize );

bool Material_AllowsShadowCasting( const MaterialRaw *material );

bool PointIsOnWindingPlane( const vec3_t point, const winding_t *w, const vec4_t plane );

static bool PrimaryLightLess( const DiskPrimaryLight *a, const DiskPrimaryLight *b )
{
	int cmpNum, axis;
	if ( a->type != b->type )
		return a->type < b->type;
	cmpNum = I_strcmp( a->defName, b->defName );
	if ( cmpNum )
		return cmpNum < 0;
	if ( a->type != GFX_LIGHT_TYPE_DIR )
	{
		for ( axis = 0; axis < 3; axis++ )
			if ( a->origin[axis] != b->origin[axis] )
				return a->origin[axis] < b->origin[axis];
		if ( a->radius != b->radius ) return a->radius < b->radius;
		if ( a->cosHalfFovOuter != b->cosHalfFovOuter ) return a->cosHalfFovOuter < b->cosHalfFovOuter;
		if ( a->cosHalfFovInner != b->cosHalfFovInner ) return a->cosHalfFovInner < b->cosHalfFovInner;
		if ( a->type == GFX_LIGHT_TYPE_SPOT && a->exponent != b->exponent ) return a->exponent < b->exponent;
	}
	for ( axis = 0; axis < 3; axis++ )
		if ( a->dir[axis] != b->dir[axis] )
			return a->dir[axis] < b->dir[axis];
	return false;
}

static float PrimaryLightGammaToLinear( float value )
{
	return pow( value, 2.2f );
}

static float PrimaryLightLinearToGamma( float value )
{
	return pow( value, 1.0f / 2.2f );
}

static void ParseSunPrimaryLight()
{
	entity_t *sunEntity;
	const char *value;
	int enabled, i;
	float sunLum, ambientPct, diffuseFraction, diffuseWeight, directFrac;
	float ambientLevel, diffuseLevel, directIntensity;
	vec3_t sunRGB, diffuseColor, ambientColor, sunAngles;
	DiskPrimaryLight *light;

	sunEntity = g_sunEntity ? g_sunEntity : &entities[0];
	value = ValueForKey( sunEntity, "sunIsPrimaryLight" );
	if ( sscanf( value, "%i", &enabled ) == 1 && !enabled )
		return;
	sunLum = FloatForKey( sunEntity, "sunlight" );
	GetVectorForKey( sunEntity, "suncolor", sunRGB );
	if ( ColorNormalize( sunRGB, sunRGB ) == 0 ) Vec3Clear( sunRGB );
	diffuseFraction = FloatForKey( sunEntity, "diffusefraction" );
	GetVectorForKey( sunEntity, "sundiffusecolor", diffuseColor );
	if ( ColorNormalize( diffuseColor, diffuseColor ) == 0 ) Vec3Clear( diffuseColor );
	ambientPct = FloatForKey( &entities[0], "ambient" );
	GetVectorForKey( sunEntity, "_color", ambientColor );
	if ( ColorNormalize( ambientColor, ambientColor ) == 0 ) Vec3Clear( ambientColor );
	if ( ambientPct > sunLum )
	{
		printf( "WARNING: ambient %g > sunlight %g, increasing sunlight to match ambient\n", ambientPct, sunLum );
		sunLum = ambientPct;
	}
	if ( diffuseFraction < 0 || diffuseFraction > 1 )
	{
		printf( "WARNING: clamping diffuseFraction %g to the range [0, 1]\n", diffuseFraction );
		diffuseFraction = I_fclamp( diffuseFraction, 0.0f, 1.0f );
	}
	diffuseWeight = (sunLum - ambientPct) * diffuseFraction;
	directFrac = sunLum - ambientPct - diffuseWeight;
	for ( i = 0; i < 3; i++ )
	{
		ambientLevel = ambientColor[i] * ambientPct;
		diffuseLevel = diffuseColor[i] * diffuseWeight;
		directIntensity = sunRGB[i] * directFrac;
		ambientColor[i] = PrimaryLightGammaToLinear( ambientLevel );
		if ( directIntensity + diffuseLevel == 0 )
		{
			diffuseColor[i] = 0;
			sunRGB[i] = 0;
		}
		else
		{
			diffuseColor[i] = (PrimaryLightGammaToLinear( directIntensity + diffuseLevel + ambientLevel ) - ambientColor[i]) * diffuseLevel / (directIntensity + diffuseLevel);
			sunRGB[i] = (PrimaryLightGammaToLinear( directIntensity + diffuseLevel + ambientLevel ) - ambientColor[i]) * directIntensity / (directIntensity + diffuseLevel);
		}
	}
	light = &primaryLights[primaryLightCount];
	primaryLightCount++;
	memset( light, 0, sizeof( *light ) );
	light->type = GFX_LIGHT_TYPE_DIR;
	light->color[0] = PrimaryLightLinearToGamma( sunRGB[0] );
	light->color[1] = PrimaryLightLinearToGamma( sunRGB[1] );
	light->color[2] = PrimaryLightLinearToGamma( sunRGB[2] );
	GetVectorForKey( sunEntity, "sundirection", sunAngles );
	AngleVectors( sunAngles, light->dir, NULL, NULL );
	if ( g_sunEntity )
	{
		char keyValue[256];
		vec3_t keyColor;

		sprintf( keyValue, "%g %g %g", sunAngles[0], sunAngles[1], sunAngles[2] );
		SetKeyValue( &entities[0], "sundirection", keyValue );
		GetVectorForKey( sunEntity, "suncolor", keyColor );
		sprintf( keyValue, "%g %g %g", keyColor[0], keyColor[1], keyColor[2] );
		SetKeyValue( &entities[0], "suncolor", keyValue );
		GetVectorForKey( sunEntity, "sunDiffuseColor", keyColor );
		sprintf( keyValue, "%g %g %g", keyColor[0], keyColor[1], keyColor[2] );
		SetKeyValue( &entities[0], "sunDiffuseColor", keyValue );
		GetVectorForKey( sunEntity, "_color", keyColor );
		sprintf( keyValue, "%g %g %g", keyColor[0], keyColor[1], keyColor[2] );
		SetKeyValue( &entities[0], "_color", keyValue );
		sprintf( keyValue, "%g", FloatForKey( sunEntity, "ambient" ) );
		SetKeyValue( &entities[0], "ambient", keyValue );
		sprintf( keyValue, "%g", FloatForKey( sunEntity, "diffusefraction" ) );
		SetKeyValue( &entities[0], "diffusefraction", keyValue );
		sprintf( keyValue, "%g", FloatForKey( sunEntity, "sunlight" ) );
		SetKeyValue( &entities[0], "sunlight", keyValue );
		sprintf( keyValue, "%d", IntForKey( sunEntity, "radiosityScale" ) );
		SetKeyValue( &entities[0], "radiosityScale", keyValue );
		sprintf( keyValue, "%g", FloatForKey( sunEntity, "contrastGain" ) );
		SetKeyValue( &entities[0], "contrastGain", keyValue );
		sprintf( keyValue, "%d", IntForKey( sunEntity, "sunIsPrimaryLight" ) );
		SetKeyValue( &entities[0], "sunIsPrimaryLight", keyValue );
		sprintf( keyValue, "%f", IntForKey( sunEntity, "sunRadiosity" ) );
		SetKeyValue( &entities[0], "sunRadiosity", keyValue );
	}
}

static void RejectPrimaryLight( entity_t *entity, const vec3_t dir, const char *reason )
{
	PrintMapError( 0, entity->origin, dir, entity->mapFileIndex, entity->entitynum, 0, "%s", reason );
	SetKeyValue( entity, "intensity", "0" );
}

void ParsePrimaryLights()
{
	DiskPrimaryLight newLight;
	entity_t *entity;
	const entity_t *targetEntity;
	const char *classname, *target, *defName;
	int lightEntIndex[MAX_MAP_PRIMARY_LIGHTS];
	int entityIndex, spawnflags, lightIndex, lightType, priority;
	vec3_t color;
	float lengthSq, fovOuter, intensity, fovInner, maxTurn, cullDist;
	char strBuf[16];

	primaryLightCount = 0;
	memset( &primaryLights[0], 0, sizeof( primaryLights[0] ) );
	primaryLightCount++;
	ParseSunPrimaryLight();
	for ( entityIndex = 1; entityIndex < num_entities; entityIndex++ )
	{
		entity = &entities[entityIndex];
		classname = ValueForKey( entity, "classname" );
		if ( strcmp( classname, "light" ) )
			continue;
		DeleteKey( entity, "pl#" );
		spawnflags = IntForKey( entity, "spawnflags" );
		if ( !(spawnflags & 3) )
			continue;
		target = ValueForKey( entity, "target" );
		if ( !target[0] )
		{
			RejectPrimaryLight( entity, NULL, "ignoring primary light without a 'target' key" );
			continue;
		}
		targetEntity = FindEntityByKeyValue( entities, num_entities, "targetname", target );
		if ( !targetEntity )
		{
			RejectPrimaryLight( entity, NULL, va( "ignoring primary light because target '%s' is missing", target ) );
			continue;
		}
		if ( primaryLightCount >= MAX_MAP_PRIMARY_LIGHTS )
		{
			RejectPrimaryLight( entity, NULL, va( "ignoring primary light because max primary lights (%i) exceeded", MAX_MAP_PRIMARY_LIGHTS ) );
			continue;
		}
		defName = ValueForKey( entity, "def" );
		if ( !defName[0] )
			defName = "light_point_linear";
		if ( strlen( defName ) >= sizeof( newLight.defName ) )
		{
			RejectPrimaryLight( entity, NULL, va( "ignoring primary light because def name %s is longer than %i characters", defName, sizeof( newLight.defName ) - 1 ) );
			continue;
		}
		strcpy( newLight.defName, defName );
		Vec3Copy( entity->origin, newLight.origin );
		Vec3Sub( entity->origin, targetEntity->origin, newLight.dir );
		lengthSq = DotProduct( newLight.dir, newLight.dir );
		Vec3Normalize( newLight.dir );
		priority = IntForKey( entity, "lightPriority" );
		if ( newLight.priority < -128 || newLight.priority > 127 )
		{
			RejectPrimaryLight( entity, newLight.dir, va( "ignoring primary light with invalid priority %i", priority ) );
			continue;
		}
		newLight.priority = priority;
		if ( EPairList_HasKey( entity->epairs, "cullDist" ) )
		{
			cullDist = FloatForKey( entity, "cullDist" );
			if ( cullDist < 0 || cullDist > 32767 )
			{
				RejectPrimaryLight( entity, newLight.dir, va( "ignoring primary light with cull distance %f", cullDist ) );
				continue;
			}
			newLight.cullDist = cullDist;
		}
		else
		{
			newLight.cullDist = 1000;
		}
		newLight.radius = FloatForKey( entity, "radius" );
		if ( newLight.radius <= 0 )
		{
			RejectPrimaryLight( entity, newLight.dir, va( "ignoring primary light with invalid radius %g", newLight.radius ) );
			continue;
		}
		fovOuter = FloatForKey( entity, "fov_outer" );
		if ( fovOuter == 0 )
		{
			newLight.cosHalfFovOuter = I_sqrt( lengthSq / (lengthSq + 4096.0f) );
		}
		else
		{
			newLight.cosHalfFovOuter = cos( (float)(fovOuter * (M_PI / 180.0f) * 0.5f) );
			if ( newLight.cosHalfFovOuter <= 0 )
			{
				RejectPrimaryLight( entity, newLight.dir, "ignoring primary light with fov_outer >= 180 degrees" );
				continue;
			}
		}
		GetVectorForKey( entity, "_color", color );
		ColorNormalize( color, color );
		intensity = FloatForKey( entity, "intensity" );
		Vec3Scale( color, intensity, newLight.color );
		if ( spawnflags & 2 )
		{
			newLight.type = GFX_LIGHT_TYPE_SPOT;
			fovInner = FloatForKey( entity, "fov_inner" );
			newLight.cosHalfFovInner = cos( (float)(fovInner * (M_PI / 180.0f) * 0.5f) );
			if ( newLight.cosHalfFovInner < newLight.cosHalfFovOuter )
			{
				RejectPrimaryLight( entity, newLight.dir, "ignoring primary spotlight because fov_inner > fov_outer" );
				continue;
			}
			newLight.exponent = IntForKey( entity, "exponent" );
		}
		else
		{
			newLight.type = GFX_LIGHT_TYPE_OMNI;
			fovInner = FloatForKey( entity, "fov_inner" );
			newLight.cosHalfFovInner = cos( (float)(fovInner * (M_PI / 180.0f) * 0.5f) );
			if ( newLight.cosHalfFovInner < newLight.cosHalfFovOuter )
				newLight.cosHalfFovInner = newLight.cosHalfFovOuter * 0.75f + 0.25f;
			newLight.exponent = 0;
		}
		if ( spawnflags & 4 )
		{
			newLight.translationLimit = FloatForKey( entity, "maxmove" );
			maxTurn = I_fclamp( FloatForKey( entity, "maxturn" ), 0.0f, 180.0f );
			newLight.rotationLimit = cos( (float)(maxTurn * (M_PI / 180.0f)) );
		}
		else
		{
			newLight.translationLimit = 0;
			newLight.rotationLimit = 1;
		}
		newLight.canUseShadowMap = false;
		if ( !(spawnflags & 8) )
		{
			if ( newLight.cosHalfFovOuter > 0.499f )
				newLight.canUseShadowMap = true;
			else
			{
				RejectPrimaryLight( entity, newLight.dir, "ignoring primary light because PRIMARY_NOSHADOWMAP is not checked and fov_outer > 120" );
				continue;
			}
		}
		for ( lightIndex = primaryLightCount; lightIndex - 1 > 0 && PrimaryLightLess( &newLight, &primaryLights[lightIndex - 1] ); lightIndex-- )
		{
			primaryLights[lightIndex] = primaryLights[lightIndex - 1];
			lightEntIndex[lightIndex] = lightEntIndex[lightIndex - 1];
		}
		primaryLights[lightIndex] = newLight;
		lightEntIndex[lightIndex] = entityIndex;
		primaryLightCount++;
	}
	for ( lightIndex = 0; lightIndex < primaryLightCount; lightIndex++ )
	{
		lightType = primaryLights[lightIndex].type;
		if ( lightType == GFX_LIGHT_TYPE_NONE || lightType == GFX_LIGHT_TYPE_DIR )
			continue;
		entity = &entities[lightEntIndex[lightIndex]];
		spawnflags = IntForKey( entity, "spawnflags" );
		if ( !(spawnflags & 4) )
			continue;
		_itoa( lightIndex, strBuf, 10 );
		SetKeyValue( entity, "pl#", strBuf );
	}
}

bool HasSunPrimaryLight()
{
	assert( primaryLightCount > 0 );
	return primaryLightCount > 1 && primaryLights[1].type == GFX_LIGHT_TYPE_DIR;
}

void AssignPrimaryLights()
{
	GenericAabbTreeOptions options;
	int surfEnd, surfIndex, vertIndex, nodeCount, firstSurface, itemIndex;
	int nodeIndex;
	vec3_t mins, maxs;
	assert( entity_num == 0 );
	assert( entities[0].firstDrawSurf == 0 );
	for ( surfEnd = 0; surfEnd < numMapDrawSurfs; surfEnd++ )
	{
		if ( (mapDrawSurfs[surfEnd].mtlTex->info.toolFlags & 0x70) != 0x10 ) break;
		if ( mapDrawSurfs[surfEnd].mtlTex->info.surfaceFlags & ( SURF_SKY | SURF_NOCASTSHADOW ) ) break;
	}
	if ( !surfEnd ) Error( "ERROR: Map must have at least one visible non-sky surface\n" );
	options.items = mapDrawSurfs;
	options.itemSize = sizeof( mapDrawSurfs[0] );
	options.itemCount = surfEnd;
	options.reorderBounds = true;
	options.mins = new (std::nothrow) vec3_t[surfEnd];
	options.maxs = new (std::nothrow) vec3_t[surfEnd];
	if ( !options.mins || !options.maxs ) Error( "ERROR: out of memory" );
	for ( surfIndex = 0; surfIndex < surfEnd; surfIndex++ )
	{
		ClearBounds( options.mins[surfIndex], options.maxs[surfIndex] );
		for ( vertIndex = 0; vertIndex < mapDrawSurfs[surfIndex].vertCount; vertIndex++ )
			AddPointToBounds( mapDrawSurfs[surfIndex].verts[vertIndex].xyz, options.mins[surfIndex], options.maxs[surfIndex] );
	}
	options.maxNodes = surfEnd;
	options.nodes = new (std::nothrow) GenericAabbTree[options.maxNodes];
	if ( !options.nodes ) Error( "ERROR: out of memory" );
	options.minItemsPerLeaf = 2;
	options.maxLeafItems = 4;
	nodeCount = BuildAabbTree( &options );
	primaryLightSurfaceTree = new (std::nothrow) PrimaryLightSurfaceTree[nodeCount];
	if ( !primaryLightSurfaceTree ) Error( "ERROR: out of memory" );
	for ( nodeIndex = 0; nodeIndex < nodeCount; nodeIndex++ )
	{
		firstSurface = options.nodes[nodeIndex].firstItem;
		Vec3Copy( options.mins[firstSurface], mins );
		Vec3Copy( options.maxs[firstSurface], maxs );
		for ( itemIndex = 0; itemIndex < options.nodes[nodeIndex].itemCount; itemIndex++ )
			ExpandBounds( options.mins[firstSurface + itemIndex], options.maxs[firstSurface + itemIndex], mins, maxs );
		Vec3Avg( mins, maxs, primaryLightSurfaceTree[nodeIndex].midPoint );
		Vec3Sub( maxs, primaryLightSurfaceTree[nodeIndex].midPoint, primaryLightSurfaceTree[nodeIndex].halfSize );
		primaryLightSurfaceTree[nodeIndex].surfaces = &mapDrawSurfs[options.nodes[nodeIndex].firstItem];
		primaryLightSurfaceTree[nodeIndex].surfaceCount = options.nodes[nodeIndex].itemCount;
		primaryLightSurfaceTree[nodeIndex].children = &primaryLightSurfaceTree[options.nodes[nodeIndex].firstChild];
		primaryLightSurfaceTree[nodeIndex].childCount = options.nodes[nodeIndex].childCount;
	}
	delete[] options.nodes;
	delete[] options.maxs;
	delete[] options.mins;
}

static bool TraceIntersectsTriangle( const PrimaryLightTrace *trace, const vec3_t p0, const vec3_t p1, const vec3_t p2 )
{
	vec3_t start, edge1, edge2, normal, toVert, cross;
	float s, sign, u, d;
	Vec3Sub( trace->midPoint, trace->halfDelta, start );
	Vec3Sub( p0, p1, edge1 );
	Vec3Sub( p0, p2, edge2 );
	Vec3Cross( edge2, edge1, normal );
	s = Vec3Dot( trace->halfDelta, normal );
	sign = 1;
	if ( s >= 0 )
	{
		s = -s;
		sign = -1;
	}
	Vec3Sub( p0, trace->midPoint, toVert );
	float t = Vec3Dot( toVert, normal );
	if ( I_fabs( t ) >= -s ) return false;
	Vec3Cross( trace->halfDelta, toVert, cross );
	u = Vec3Dot( cross, edge1 );
	u *= sign;
	if ( u > 0 || u < s ) return false;
	d = Vec3Dot( cross, edge2 );
	d *= sign;
	if ( d < 0 || u - d < s ) return false;
	return true;
}

static bool TraceIntersectsTriangleSoup( const PrimaryLightTrace *trace, mapDrawSurface_t *ds )
{
	int index;
	const float *p0, *p1, *p2;
	for ( index = 0; index < ds->u.triSoup.indexCount; index += 3 )
	{
		p0 = ds->verts[ds->u.triSoup.indexes[index]].xyz;
		p1 = ds->verts[ds->u.triSoup.indexes[index + 1]].xyz;
		p2 = ds->verts[ds->u.triSoup.indexes[index + 2]].xyz;
		if ( TraceIntersectsTriangle( trace, p0, p1, p2 ) ) return true;
	}
	return false;
}

static bool TraceIntersectsPatch( const PrimaryLightTrace *trace, mapDrawSurface_t *ds )
{
	mesh_t input, *subdivided, *mesh;
	int x, y, i0, i1, i2;
	input.width = ds->u.patch.width;
	input.height = ds->u.patch.height;
	input.verts = ds->verts;
	subdivided = SubdivideMesh( input, ds->u.patch.subdivisions, 999.0f, NULL, NULL );
	PutMeshOnCurve( *subdivided );
	mesh = RemoveLinearMeshColumnsRows( subdivided, NULL, NULL );
	FreeMesh( subdivided );
	for ( x = 0; x < mesh->width - 1; x++ )
	{
		for ( y = 0; y < mesh->height - 1; y++ )
		{
			i0 = (y + 1) * mesh->width + x;
			i1 = (y + 1) * mesh->width + x + 1;
			i2 = y * mesh->width + x + 1;
			if ( TraceIntersectsTriangle( trace, mesh->verts[i0].xyz, mesh->verts[i1].xyz, mesh->verts[i2].xyz ) )
			{
				FreeMesh( mesh );
				return true;
			}
			i0 = y * mesh->width + x + 1;
			i1 = y * mesh->width + x;
			i2 = (y + 1) * mesh->width + x;
			if ( TraceIntersectsTriangle( trace, mesh->verts[i0].xyz, mesh->verts[i1].xyz, mesh->verts[i2].xyz ) )
			{
				FreeMesh( mesh );
				return true;
			}
		}
	}
	FreeMesh( mesh );
	return false;
}

static bool TraceIntersectsBrushSurface( const PrimaryLightTrace *trace, mapDrawSurface_t *ds )
{
	int vertIndex;
	for ( vertIndex = 2; vertIndex < ds->vertCount; vertIndex++ )
		if ( TraceIntersectsTriangle( trace, ds->verts[0].xyz, ds->verts[vertIndex - 1].xyz, ds->verts[vertIndex].xyz ) ) return true;
	return false;
}

static bool TraceIntersectsDrawSurface( const PrimaryLightTrace *trace, mapDrawSurface_t *ds )
{
	if ( ds->triangleSoup ) return TraceIntersectsTriangleSoup( trace, ds );
	if ( ds->patch ) return TraceIntersectsPatch( trace, ds );
	return TraceIntersectsBrushSurface( trace, ds );
}

static bool TraceIntersectsBox( PrimaryLightTrace *trace, vec3_t midPoint, vec3_t halfSize )
{
	vec3_t delta;
	delta[0] = trace->midPoint[0] - midPoint[0];
	if ( I_fabs( delta[0] ) > trace->absHalfDelta[0] + halfSize[0] ) return false;
	delta[1] = trace->midPoint[1] - midPoint[1];
	if ( I_fabs( delta[1] ) > trace->absHalfDelta[1] + halfSize[1] ) return false;
	delta[2] = trace->midPoint[2] - midPoint[2];
	if ( I_fabs( delta[2] ) > trace->absHalfDelta[2] + halfSize[2] ) return false;
	if ( I_fabs( trace->halfDelta[1] * delta[2] - trace->halfDelta[2] * delta[1] ) > halfSize[1] * trace->absHalfDelta[2] + halfSize[2] * trace->absHalfDelta[1] ) return false;
	if ( I_fabs( trace->halfDelta[2] * delta[0] - trace->halfDelta[0] * delta[2] ) > halfSize[2] * trace->absHalfDelta[0] + halfSize[0] * trace->absHalfDelta[2] ) return false;
	if ( I_fabs( trace->halfDelta[0] * delta[1] - trace->halfDelta[1] * delta[0] ) > halfSize[0] * trace->absHalfDelta[1] + halfSize[1] * trace->absHalfDelta[0] ) return false;
	return true;
}

static mapDrawSurface_t *TracePrimaryLight_r( PrimaryLightSurfaceTree *node, PrimaryLightTrace *trace )
{
	mapDrawSurface_t *surface;
	int surfaceIndex;
	if ( !node->childCount )
	{
		for ( surfaceIndex = 0; surfaceIndex < node->surfaceCount; surfaceIndex++ )
		{
			surface = &node->surfaces[surfaceIndex];
			if ( TraceIntersectsDrawSurface( trace, surface ) ) return surface;
		}
		return NULL;
	}
	for ( int childIndex = 0; childIndex < node->childCount; childIndex++ )
	{
		if ( !TraceIntersectsBox( trace, node->midPoint, node->halfSize ) ) continue;
		surface = TracePrimaryLight_r( &node->children[childIndex], trace );
		if ( surface ) return surface;
	}
	return NULL;
}

mapDrawSurface_t *TracePrimaryLight( const vec3_t start, const vec3_t end, mapDrawSurface_t *lastHit )
{
	PrimaryLightTrace trace;
	Vec3Avg( start, end, trace.midPoint );
	Vec3Sub( trace.midPoint, start, trace.halfDelta );
	trace.absHalfDelta[0] = I_fabs( trace.halfDelta[0] );
	trace.absHalfDelta[1] = I_fabs( trace.halfDelta[1] );
	trace.absHalfDelta[2] = I_fabs( trace.halfDelta[2] );
	if ( lastHit && TraceIntersectsDrawSurface( &trace, lastHit ) ) return lastHit;
	return TracePrimaryLight_r( primaryLightSurfaceTree, &trace );
}

static float PrimaryLightDistanceSq( const DiskPrimaryLight *light, const vec3_t point )
{
	vec3_t delta;

	if ( light->type == GFX_LIGHT_TYPE_DIR )
		return FLT_MAX;
	Vec3Sub( point, light->origin, delta );
	return Vec3LengthSq( delta );
}

void AddSurfacePrimaryLight( mapDrawSurface_t *ds, int lightIndex )
{
	surfaceLight_t *light;

	if ( primaryLights[lightIndex].type == GFX_LIGHT_TYPE_DIR )
		return;
	for ( light = ds->surfaceLights; light; light = light->next )
	{
		if ( light->lightIndex == lightIndex )
			return;
	}
	light = new surfaceLight_t;
	light->lightIndex = lightIndex;
	light->next = ds->surfaceLights;
	ds->surfaceLights = light;
}

static bool AssignSurfacePrimaryLight( triSurf_t *surf, int lightIndex, const vec3_t point )
{
	mapDrawSurface_t *ds;
	const DiskPrimaryLight *prev, *next;
	int prevLight;

	ds = surf->props->ds;
	prevLight = ds->primaryLightIndex;
	if ( prevLight == PRIMARY_LIGHT_UNASSIGNED )
	{
		ds->primaryLightIndex = lightIndex;
		return true;
	}
	if ( prevLight == lightIndex )
		return true;
	AddSurfacePrimaryLight( ds, prevLight );
	AddSurfacePrimaryLight( ds, lightIndex );
	prev = &primaryLights[prevLight];
	next = &primaryLights[lightIndex];
	bool keepPrev = prev->priority > next->priority
		|| ( prev->priority >= next->priority && prev->type != GFX_LIGHT_TYPE_DIR
			&& ( next->type == GFX_LIGHT_TYPE_DIR || PrimaryLightDistanceSq( prev, point ) < PrimaryLightDistanceSq( next, point ) ) );
	if ( keepPrev )
	{
		ds->primaryLightIndex = prevLight;
		return true;
	}
	ds->primaryLightIndex = lightIndex;
	return true;
}

static mapDrawSurface_t *TraceToPrimaryLight( const DiskPrimaryLight *light, const vec3_t point, mapDrawSurface_t *lastHit )
{
	vec3_t end;
	if ( light->type == GFX_LIGHT_TYPE_DIR )
	{
		Vec3Mad( point, 262144.0f, light->dir, end );
		return TracePrimaryLight( point, end, lastHit );
	}
	else
		return TracePrimaryLight( point, light->origin, lastHit );
}

static bool PrimaryLightAffectsPoint( const DiskPrimaryLight *light, const vec3_t point )
{
	vec3_t delta;
	float distanceSq, radius, dot, fovCos;
	if ( light->type == GFX_LIGHT_TYPE_DIR ) return true;
	Vec3Sub( light->origin, point, delta );
	distanceSq = Vec3LengthSq( delta );
	radius = light->radius + light->translationLimit;
	if ( distanceSq > radius * radius ) return false;
	if ( light->type == GFX_LIGHT_TYPE_OMNI ) return true;
	if ( light->rotationLimit == 1 )
	{
		dot = Vec3Dot( delta, light->dir );
		if ( dot < 0 ) return false;
		if ( dot * dot < light->cosHalfFovOuter * light->cosHalfFovOuter * distanceSq ) return false;
		return true;
	}
	if ( light->rotationLimit <= -light->cosHalfFovOuter ) return true;
	fovCos = CosOfSumOfArcCos( light->cosHalfFovOuter, light->rotationLimit );
	dot = Vec3Dot( delta, light->dir );
	float dist = I_sqrt( distanceSq );
	if ( dot < fovCos * dist ) return false;
	return true;
}

static void SamplePrimaryLights( float area, const vec2_t st, const vec2_t coords[], int vertCount, void *context, int areaIndex )
{
	PrimaryLightSampleWork *work;
	mapDrawSurface_t *ds;
	vec3_t worldPoint;
	int lightIndex;
	work = (PrimaryLightSampleWork *)context;
	ds = work->surf->props->ds;
	if ( !ds->primaryLightIndex ) return;
	Vec3MadMad( work->origin, st[0], work->sAxis, st[1], work->tAxis, worldPoint );
	Vec3Mad( worldPoint, 0.1f, work->surf->props->plane, worldPoint );
	for ( lightIndex = 0; lightIndex < primaryLightCount; lightIndex++ )
	{
		if ( !work->enabled[lightIndex] ) continue;
		if ( !PrimaryLightAffectsPoint( &primaryLights[lightIndex], worldPoint ) ) continue;
		work->lastHit[lightIndex] = TraceToPrimaryLight( &primaryLights[lightIndex], worldPoint, work->lastHit[lightIndex] );
		if ( !work->lastHit[lightIndex] )
		{
			work->enabled[lightIndex] = false;
			if ( !AssignSurfacePrimaryLight( work->surf, lightIndex, worldPoint ) ) break;
		}
	}
}

static bool CullWindingOnAxis( winding_t *w, float x, float y, float z, float origin, float midPoint, float halfSize )
{
	vec3_t dir;
	float minDist, maxDist, midPos, windingSize;
	Vec3Set( dir, x, y, z );
	WindingDistanceBounds( w, dir, origin, &minDist, &maxDist );
	midPos = (maxDist + minDist) * 0.5f;
	windingSize = (maxDist - minDist) * 0.5f;
	if ( I_fabs( midPoint - midPos ) >= (float)(halfSize + windingSize) ) return true;
	return false;
}

static bool CullWindingFromLightRegionHull( winding_t *w, const vec3_t midPoint, const vec3_t halfSize, const vec3_t origin, const LightRegionHull *hull )
{
	float projectedPt, projectedLen, minDist, maxDist, delta;
	unsigned int axisIndex;
	if ( I_fabs( hull->kdopMidPoint[0] - midPoint[0] ) >= hull->kdopHalfSize[0] + halfSize[0] + (double)ON_EPSILON ) return true;
	if ( I_fabs( hull->kdopMidPoint[1] - midPoint[1] ) >= hull->kdopHalfSize[1] + halfSize[1] + (double)ON_EPSILON ) return true;
	if ( I_fabs( hull->kdopMidPoint[2] - midPoint[2] ) >= hull->kdopHalfSize[2] + halfSize[2] + (double)ON_EPSILON ) return true;
	projectedLen = halfSize[0] + halfSize[1];
	projectedPt = midPoint[0] + midPoint[1];
	if ( I_fabs( hull->kdopMidPoint[3] - projectedPt ) >= hull->kdopHalfSize[3] + projectedLen + (double)ON_EPSILON ) return true;
	projectedPt = midPoint[0] - midPoint[1];
	if ( I_fabs( hull->kdopMidPoint[4] - projectedPt ) >= hull->kdopHalfSize[4] + projectedLen + (double)ON_EPSILON ) return true;
	projectedLen = halfSize[0] + halfSize[2];
	projectedPt = midPoint[0] + midPoint[2];
	if ( I_fabs( hull->kdopMidPoint[5] - projectedPt ) >= hull->kdopHalfSize[5] + projectedLen + (double)ON_EPSILON ) return true;
	projectedPt = midPoint[0] - midPoint[2];
	if ( I_fabs( hull->kdopMidPoint[6] - projectedPt ) >= hull->kdopHalfSize[6] + projectedLen + (double)ON_EPSILON ) return true;
	projectedLen = halfSize[1] + halfSize[2];
	projectedPt = midPoint[1] + midPoint[2];
	if ( I_fabs( hull->kdopMidPoint[7] - projectedPt ) >= hull->kdopHalfSize[7] + projectedLen + (double)ON_EPSILON ) return true;
	projectedPt = midPoint[1] - midPoint[2];
	if ( I_fabs( hull->kdopMidPoint[8] - projectedPt ) >= hull->kdopHalfSize[8] + projectedLen + (double)ON_EPSILON ) return true;
	for ( axisIndex = 0; axisIndex < hull->axisCount; axisIndex++ )
	{
		delta = Vec3Dot( hull->axis[axisIndex].dir, origin );
		WindingDistanceBounds( w, hull->axis[axisIndex].dir, delta, &minDist, &maxDist );
		projectedPt = (maxDist + minDist) * 0.5f;
		projectedLen = (maxDist - minDist) * 0.5f;
		if ( I_fabs( hull->axis[axisIndex].midPoint - projectedPt ) >= hull->axis[axisIndex].halfSize + projectedLen + (double)ON_EPSILON ) return true;
	}
	if ( CullWindingOnAxis( w, 1, 1, 0, origin[0] + origin[1], hull->kdopMidPoint[3], hull->kdopHalfSize[3] + ON_EPSILON ) ) return true;
	if ( CullWindingOnAxis( w, 1, -1, 0, origin[0] - origin[1], hull->kdopMidPoint[4], hull->kdopHalfSize[4] + ON_EPSILON ) ) return true;
	if ( CullWindingOnAxis( w, 1, 0, 1, origin[0] + origin[2], hull->kdopMidPoint[5], hull->kdopHalfSize[5] + ON_EPSILON ) ) return true;
	if ( CullWindingOnAxis( w, 1, 0, -1, origin[0] - origin[2], hull->kdopMidPoint[6], hull->kdopHalfSize[6] + ON_EPSILON ) ) return true;
	if ( CullWindingOnAxis( w, 0, 1, 1, origin[1] + origin[2], hull->kdopMidPoint[7], hull->kdopHalfSize[7] + ON_EPSILON ) ) return true;
	if ( CullWindingOnAxis( w, 0, 1, -1, origin[1] - origin[2], hull->kdopMidPoint[8], hull->kdopHalfSize[8] + ON_EPSILON ) ) return true;
	return false;
}

static bool CullWindingFromLightRegion( winding_t *w, const vec3_t midPoint, const vec3_t halfSize, const vec3_t origin, const PrimaryLightRegion *region )
{
	unsigned int hullIndex;
	for ( hullIndex = 0; hullIndex < region->hullCount; hullIndex++ )
		if ( !CullWindingFromLightRegionHull( w, midPoint, halfSize, origin, region->hulls[hullIndex] ) ) return false;
	return true;
}

static float GetPrimaryLightCosHalfFov( const DiskPrimaryLight *light )
{
	if ( light->rotationLimit == 1 ) return light->cosHalfFovOuter;
	if ( light->rotationLimit <= -light->cosHalfFovOuter ) return -1;
	return CosOfSumOfArcCos( light->cosHalfFovOuter, light->cosHalfFovInner );
}

static bool PrimaryLightAffectsSurface( int lightIndex, const triSurf_t *surf )
{
	DiskPrimaryLight *light;
	vec3_t localOrigin, midPos, halfLength;
	float distance, cosHalfAngle, planeLen;
	light = &primaryLights[lightIndex];
	if ( light->type == GFX_LIGHT_TYPE_DIR ) return Vec3Dot( light->dir, surf->props->plane ) > 0;
	Vec3Sub( light->origin, entities[entity_num].origin, localOrigin );
	distance = Vec3Dot( localOrigin, surf->props->plane ) - surf->props->plane[3];
	if ( distance < 0 || distance > light->radius ) return false;
	if ( light->type == GFX_LIGHT_TYPE_OMNI )
	{
		if ( PointToBoxDistSq( localOrigin, surf->mins, surf->maxs ) > (float)(light->radius * light->radius) ) return false;
		Vec3Avg( surf->mins, surf->maxs, midPos );
		Vec3Sub( midPos, surf->mins, halfLength );
	}
	else
	{
		sanityCheckMsg( light->type == GFX_LIGHT_TYPE_SPOT, "%i, %i", light->type, GFX_LIGHT_TYPE_SPOT );
		cosHalfAngle = GetPrimaryLightCosHalfFov( light );
		if ( cosHalfAngle > 0 )
		{
			Vec3Avg( surf->mins, surf->maxs, midPos );
			Vec3Sub( midPos, surf->mins, halfLength );
			if ( CullBoxFromConicSectionOfSphere( localOrigin, light->dir, cosHalfAngle, light->radius, midPos, halfLength ) ) return false;
		}
		else
		{
			if ( PointToBoxDistSq( localOrigin, surf->mins, surf->maxs ) > (float)(light->radius * light->radius) ) return false;
			planeLen = Vec3Dot( light->origin, light->dir ) - cosHalfAngle * light->radius;
			if ( !WindingOnPlaneSide( surf->w, light->dir, planeLen ) ) return false;
			Vec3Avg( surf->mins, surf->maxs, midPos );
			Vec3Sub( midPos, surf->mins, halfLength );
		}
	}
	Vec3Sub( midPos, localOrigin, midPos );
	if ( CullWindingFromLightRegion( surf->w, midPos, halfLength, localOrigin, &s_lightRegion[lightIndex] ) ) return false;
	return true;
}

void AssignTriSurfPrimaryLights( triSurf_t *surf )
{
	vec2_t pointList[4][MAX_VERTS_PER_POLY + 4];
	vec2_t bounds[2];
	PrimaryLightSampleWork work;
	unsigned int pointIndex;
	int lightIndex, width, height;
	float lmapDensity, step, minS, minT;
	if ( !(surf->props->ds->mtlTex->info.gameFlags & 2) ) return;
	if ( !surf->props->ds->primaryLightIndex ) return;
	ProjectWindingTextureCoords( surf->w, surf->props->lmapVecs, pointList[0] );
	ClearBounds2D( bounds[0], bounds[1] );
	for ( pointIndex = 0; pointIndex < surf->w->ptCount; pointIndex++ )
		AddPointToBounds2D( pointList[0][pointIndex], bounds[0], bounds[1] );
	lmapDensity = 1.0f;
	step = 1.0f / lmapDensity;
	minS = floorf( bounds[0][0] * lmapDensity );
	minT = floorf( bounds[0][1] * lmapDensity );
	width = ceilf( bounds[1][0] * lmapDensity ) - minS;
	height = ceilf( bounds[1][1] * lmapDensity ) - minT;
	if ( width < 0 || height < 0 || width > 1000 || height > 1000 )
	{
		const mapDrawSurface_t *ds = surf->props->ds;
		PrintMapError( 0, surf->w->pts[0], ds->verts[0].normal, ds->mapName, 0, ds->brushnum, "ignoring surface with funny lightmap co-ordinates." );
		return;
	}
	memset( &work, 0, sizeof( work ) );
	work.surf = surf;
	if ( InvertTextureProjection( surf->props->plane, surf->props->lmapVecs, work.sAxis, work.tAxis, work.origin ) )
	{
		Vec3Add( work.origin, entities[entity_num].origin, work.origin );
		for ( lightIndex = 1; lightIndex < primaryLightCount; lightIndex++ )
		{
			if ( surf->props->ds->primaryLightIndex != lightIndex && PrimaryLightAffectsSurface( lightIndex, surf ) )
				work.enabled[lightIndex] = true;
		}
		ForEach2dArea( pointList, surf->w->ptCount, width, height, minS * step, minT * step, step, step, SamplePrimaryLights, &work );
	}
}

void SavePrimaryLights()
{
	savedPrimaryLightCount = primaryLightCount;
	memcpy( savedPrimaryLights, primaryLights, primaryLightCount * sizeof( primaryLights[0] ) );
}

void CheckPrimaryLightChanges()
{
	const DiskPrimaryLight *oldLight, *newLight;
	int errorCount;
	if ( savedPrimaryLightCount != primaryLightCount ) Error( "ERROR: Primary light count changed from %i to %i.  You cannot use '-onlyents' if you add or remove primary lights.\n", savedPrimaryLightCount, primaryLightCount );
	errorCount = 0;
	for ( int lightIndex = 0; lightIndex < primaryLightCount; lightIndex++ )
	{
		oldLight = &savedPrimaryLights[lightIndex];
		newLight = &primaryLights[lightIndex];
		if ( oldLight->type != newLight->type )
		{
			_printf( "ERROR: Primary light %i changed types\n", lightIndex );
			errorCount++;
		}
		else if ( newLight->type == GFX_LIGHT_TYPE_DIR || newLight->type == GFX_LIGHT_TYPE_OMNI )
		{
			if ( !Vec3Compare( oldLight->origin, newLight->origin ) )
			{
				_printf( "ERROR: Primary light %i moved from (%g %g %g) to (%g %g %g)\n", lightIndex, oldLight->origin[0], oldLight->origin[1], oldLight->origin[2], newLight->origin[0], newLight->origin[1], newLight->origin[2] );
				errorCount++;
			}
			if ( oldLight->radius < newLight->radius )
			{
				_printf( "ERROR: Primary light %i radius increased from %g to %g\n", lightIndex, oldLight->radius, newLight->radius );
				errorCount++;
			}
			if ( oldLight->cosHalfFovOuter > newLight->cosHalfFovOuter )
			{
				_printf( "ERROR: Primary light %i fov_outer increased from %g to %g\n", lightIndex, 2.0 * acos( oldLight->cosHalfFovOuter ) * (180.0f / M_PI), 2.0 * acos( newLight->cosHalfFovOuter ) * (180.0f / M_PI) );
				errorCount++;
			}
			if ( newLight->type == GFX_LIGHT_TYPE_DIR && oldLight->rotationLimit < newLight->rotationLimit )
			{
				_printf( "ERROR: Primary light %i maxturn increased from %g to %g\n", lightIndex, oldLight->rotationLimit, newLight->rotationLimit );
				errorCount++;
			}
		}
		if ( !Vec3Compare( oldLight->dir, newLight->dir ) )
		{
			_printf( "ERROR: Primary light %i changed direction from (%g %g %g) to (%g %g %g)\n", lightIndex, oldLight->dir[0], oldLight->dir[1], oldLight->dir[2], newLight->dir[0], newLight->dir[1], newLight->dir[2] );
			errorCount++;
		}
	}
	if ( errorCount ) Error( "Canceling -onlyents compile due to %i primary light errors\n", errorCount );
}

static void AddPrimaryLightPatchFaces( LightRegionSource *light, mapDrawSurface_t *ds, int singleSided, LightRegionFace **faces )
{
	mesh_t input, *subdivided, *mesh;
	winding_t *w0, *w1;
	vec4_t plane[2];
	int x, y, i0, i1, i2;
	int valid[2];
	input.width = ds->u.patch.width;
	input.height = ds->u.patch.height;
	input.verts = ds->verts;
	subdivided = SubdivideMesh( input, ds->u.patch.subdivisions, 999.0f, NULL, NULL );
	PutMeshOnCurve( *subdivided );
	mesh = RemoveLinearMeshColumnsRows( subdivided, NULL, NULL );
	FreeMesh( subdivided );
	w0 = AllocWinding( 4 );
	w1 = AllocWinding( 3 );
	for ( x = 0; x < mesh->width - 1; x++ )
	{
		for ( y = 0; y < mesh->height - 1; y++ )
		{
			i0 = (y + 1) * mesh->width + x;
			i1 = (y + 1) * mesh->width + x + 1;
			i2 = y * mesh->width + x + 1;
			valid[0] = PlaneFromPoints( plane[0], mesh->verts[i0].xyz, mesh->verts[i1].xyz, mesh->verts[i2].xyz );
			if ( valid[0] )
			{
				w0->ptCount = 3;
				Vec3Copy( mesh->verts[i0].xyz, w0->pts[0] );
				Vec3Copy( mesh->verts[i1].xyz, w0->pts[1] );
				Vec3Copy( mesh->verts[i2].xyz, w0->pts[2] );
			}
			i0 = y * mesh->width + x + 1;
			i1 = y * mesh->width + x;
			i2 = (y + 1) * mesh->width + x;
			valid[1] = PlaneFromPoints( plane[1], mesh->verts[i0].xyz, mesh->verts[i1].xyz, mesh->verts[i2].xyz );
			if ( valid[1] )
			{
				w1->ptCount = 3;
				Vec3Copy( mesh->verts[i0].xyz, w1->pts[0] );
				Vec3Copy( mesh->verts[i1].xyz, w1->pts[1] );
				Vec3Copy( mesh->verts[i2].xyz, w1->pts[2] );
			}
			if ( valid[0] && valid[1] && WindingsSharePlane( w0, plane[0], plane[0][3], w1, plane[1], plane[1][3] ) )
			{
				Vec3Copy( w1->pts[1], w0->pts[3] );
				w0->ptCount = 4;
				valid[1] = false;
			}
			if ( valid[0] ) AddLightRegionWinding( faces, light, w0, singleSided, ds );
			if ( valid[1] ) AddLightRegionWinding( faces, light, w1, singleSided, ds );
		}
	}
	FreeWinding( w0 );
	FreeWinding( w1 );
	FreeMesh( mesh );
}

static void AddPrimaryLightTriangleSoupFaces( LightRegionSource *light, mapDrawSurface_t *ds, int singleSided, LightRegionFace **faces )
{
	winding_t *w;
	int index, vertexIndex;
	vec4_t plane;
	w = AllocWinding( 4 );
	for ( index = 0; index < ds->u.triSoup.indexCount; index += 3 )
	{
		w->ptCount = 3;
		for ( int corner = 0; corner < 3; corner++ )
		{
			vertexIndex = ds->u.triSoup.indexes[index + corner];
			Vec3Copy( ds->verts[vertexIndex].xyz, w->pts[corner] );
		}
		if ( !PlaneFromPoints( plane, w->pts[0], w->pts[1], w->pts[2] ) ) continue;
		if ( index + 3 < ds->u.triSoup.indexCount && ds->u.triSoup.indexes[index] == ds->u.triSoup.indexes[index + 4] && ds->u.triSoup.indexes[index + 1] == ds->u.triSoup.indexes[index + 3] )
		{
			vertexIndex = ds->u.triSoup.indexes[index + 5];
			if ( PointIsOnWindingPlane( ds->verts[vertexIndex].xyz, w, plane ) )
			{
				Vec3Copy( w->pts[2], w->pts[3] );
				Vec3Copy( w->pts[1], w->pts[2] );
				Vec3Copy( ds->verts[vertexIndex].xyz, w->pts[1] );
				w->ptCount = 4;
				index += 3;
			}
		}
		AddLightRegionWinding( faces, light, w, singleSided, ds );
	}
	FreeWinding( w );
}

static void AddPrimaryLightBrushFace( LightRegionSource *light, mapDrawSurface_t *ds, int singleSided, LightRegionFace **faces )
{
	assert( ds->u.brush.side );
	assert( ds->u.brush.side->winding );
	AddLightRegionWinding( faces, light, ds->u.brush.side->winding, singleSided, ds );
}

static LightRegionFace *BuildPrimaryLightFaces( LightRegionSource *light, mapDrawSurface_t **surfaces, unsigned int count )
{
	LightRegionFace *faces;
	unsigned int surfaceIndex;
	int singleSided;
	faces = NULL;
	for ( surfaceIndex = 0; surfaceIndex < count; surfaceIndex++ )
	{
		singleSided = !(surfaces[surfaceIndex]->mtlTex->info.toolFlags & TOOL_LIGHTPORTAL);
		if ( surfaces[surfaceIndex]->patch ) AddPrimaryLightPatchFaces( light, surfaces[surfaceIndex], singleSided, &faces );
		else if ( surfaces[surfaceIndex]->triangleSoup ) AddPrimaryLightTriangleSoupFaces( light, surfaces[surfaceIndex], singleSided, &faces );
		else AddPrimaryLightBrushFace( light, surfaces[surfaceIndex], singleSided, &faces );
	}
	return faces;
}

static unsigned int CollectPrimaryLightSurface( LightRegionSource *light, int surfaceIndex, const vec3_t midPoint, const vec3_t halfSize, unsigned int count, mapDrawSurface_t **surfaces )
{
	if ( light->type == GFX_LIGHT_TYPE_OMNI || light->cosHalfFov < 0 )
	{
		if ( CullBoxFromSphere( light->origin, light->radius, midPoint, halfSize ) ) return count;
	}
	else
	{
		if ( CullBoxFromConicSectionOfSphere( light->origin, light->dir, light->cosHalfFov, light->radius, midPoint, halfSize ) ) return count;
	}
	surfaces[count] = &mapDrawSurfs[surfaceIndex];
	return count + 1;
}

static unsigned int CollectPrimaryLightSurfaces( LightRegionSource *light, int surfaceCount, int extraCount, const int *extraSurfaces, const vec3_t *midPoints, const vec3_t *halfSizes, mapDrawSurface_t **surfaces )
{
	unsigned int count;
	int surfIdx, extrasIndex;
	count = 0;
	for ( surfIdx = 0; surfIdx < surfaceCount; surfIdx++ )
		count = CollectPrimaryLightSurface( light, surfIdx, midPoints[surfIdx], halfSizes[surfIdx], count, surfaces );
	for ( extrasIndex = 0; extrasIndex < extraCount; extrasIndex++ )
		count = CollectPrimaryLightSurface( light, extraSurfaces[extrasIndex], midPoints[surfaceCount + extrasIndex], halfSizes[surfaceCount + extrasIndex], count, surfaces );
	return count;
}

static void PrimaryLightSurfaceBounds( int surfaceIndex, vec3_t midPoint, vec3_t halfSize )
{
	vec3_t mins, maxs;
	int vertIndex;
	ClearBounds( mins, maxs );
	for ( vertIndex = 0; vertIndex < mapDrawSurfs[surfaceIndex].vertCount; vertIndex++ )
		AddPointToBounds( mapDrawSurfs[surfaceIndex].verts[vertIndex].xyz, mins, maxs );
	Vec3Avg( mins, maxs, midPoint );
	Vec3Sub( midPoint, mins, halfSize );
}

unsigned int GetPrimaryLightRegionPlanes( unsigned int lightIndex, vec4_t *planes )
{
	unsigned int planeCount = 0;
	const DiskPrimaryLight *light = &primaryLights[lightIndex];
	for ( unsigned int hullIndex = 0; hullIndex < s_lightRegion[lightIndex].hullCount; hullIndex++ )
	{
		const LightRegionHull *hull = s_lightRegion[lightIndex].hulls[hullIndex];
		unsigned int hullPlaneCount = GetLightRegionHullPlaneCount( hull );
		if ( !planes )
		{
			planeCount += hullPlaneCount;
		}
		else
		{
			for ( unsigned int planeIndex = 0; planeIndex < hullPlaneCount; planeIndex++ )
			{
				vec4_t plane;
				GetLightRegionHullPlane( hull, planeIndex, plane );
				float dist = Vec3Dot( light->origin, plane ) + plane[3];
				plane[3] = dist - 1.0;
				Vec4Copy( plane, planes[planeCount++] );
			}
		}
	}
	return planeCount;
}

int ChooseLightRegionPlane( winding_t *w, int planeCount, vec4_t *planes, unsigned int lightIndex )
{
	const DiskPrimaryLight *light = &primaryLights[lightIndex];
	if ( (light->type != GFX_LIGHT_TYPE_OMNI && light->type != GFX_LIGHT_TYPE_SPOT) || !w->ptCount )
		return -1;
	vec3_t center = { 0, 0, 0 };
	for ( unsigned int ptIndex = 0; ptIndex < w->ptCount; ptIndex++ )
		Vec3Add( center, w->pts[ptIndex], center );
	Vec3Scale( center, 1.0f / w->ptCount, center );
	vec3_t dir;
	Vec3Sub( light->origin, center, dir );
	Vec3Normalize( dir );
	float bestDot = 0.0f;
	int bestPlane = -1;
	for ( unsigned int hullIndex = 0; hullIndex < s_lightRegion[lightIndex].hullCount; hullIndex++ )
	{
		const LightRegionHull *hull = s_lightRegion[lightIndex].hulls[hullIndex];
		for ( int planeIndex = 0; planeIndex < planeCount; planeIndex++ )
		{
			float *plane = planes[planeIndex];
			if ( WindingOnPlaneSide( w, plane, plane[3] ) != SIDE_CROSS )
				continue;
			winding_t *windings[HULL_WINDING_LIMIT];
			unsigned int windingCount = GetLightRegionHullWindings( hull, windings );
			bool behind = true;
			for ( unsigned int windingIndex = 0; windingIndex < windingCount; windingIndex++ )
			{
				if ( WindingOnPlaneSide( windings[windingIndex], plane, plane[3] ) != SIDE_BACK )
				{
					behind = false;
					break;
				}
			}
			if ( !behind )
				continue;
			float dot = fabsf( Vec3Dot( plane, dir ) );
			if ( dot > bestDot )
			{
				bestDot = dot;
				bestPlane = planeIndex;
			}
			break;
		}
	}
	return bestPlane;
}

void AssignClosestPrimaryLight( triSurfProps_t *props, surfaceLight_t *lights )
{
	if ( !lights )
		return;
	mapDrawSurface_t *ds = props->ds;
	if ( ds->vertCount <= 0 || (ds->primaryLightIndex != PRIMARY_LIGHT_NONE && ds->primaryLightIndex != PRIMARY_LIGHT_UNASSIGNED) )
		return;
	vec3_t center;
	Vec3Clear( center );
	for ( int vertIndex = 0; vertIndex < ds->vertCount; vertIndex++ )
		Vec3Add( center, ds->verts[vertIndex].xyz, center );
	Vec3Scale( center, 1.0f / ds->vertCount, center );
	float bestDistSq = FLT_MAX;
	int bestLightIndex = -1;
	do
	{
		float distSq = PrimaryLightDistanceSq( &primaryLights[lights->lightIndex], center );
		if ( distSq <= bestDistSq )
		{
			bestDistSq = distSq;
			bestLightIndex = lights->lightIndex;
		}
		lights = lights->next;
	} while ( lights );
	ds->primaryLightIndex = bestLightIndex;
}

bool PrimaryLightCanMove( int lightIndex )
{
	const DiskPrimaryLight *light = &primaryLights[lightIndex];
	if ( light->rotationLimit < 1.0f || light->translationLimit != 0.0f )
		return true;
	return false;
}

static void EmitLightRegions()
{
	int lightIndex;
	const DiskPrimaryLight *light;
	LightRegionHull *hull;
	for ( lightIndex = 0; lightIndex < primaryLightCount; lightIndex++ )
	{
		sanityCheckMsg( lightRegionCount == lightIndex, "%i, %i", lightRegionCount, lightIndex );
		light = &primaryLights[lightIndex];
		if ( light->type == GFX_LIGHT_TYPE_NONE || light->type == GFX_LIGHT_TYPE_DIR )
		{
			lightRegions[lightRegionCount++] = 0;
			continue;
		}
		lightRegions[lightRegionCount++] = truncate_cast<byte>( s_lightRegion[lightIndex].hullCount );
		assertMsg( s_lightRegion[lightIndex].hullCount <= MAX_HULLS_PER_LIGHT, "%i, %i", s_lightRegion[lightIndex].hullCount, MAX_HULLS_PER_LIGHT );
		for ( unsigned int hullIndex = 0; hullIndex < s_lightRegion[lightIndex].hullCount; hullIndex++ )
		{
			hull = s_lightRegion[lightIndex].hulls[hullIndex];
			memcpy( lightRegionHulls[lightRegionHullCount].kdopMidPoint, hull->kdopMidPoint, sizeof( hull->kdopMidPoint ) );
			memcpy( lightRegionHulls[lightRegionHullCount].kdopHalfSize, hull->kdopHalfSize, sizeof( hull->kdopHalfSize ) );
			lightRegionHulls[lightRegionHullCount].axisCount = hull->axisCount;
			lightRegionHullCount++;
			memcpy( &lightRegionAxes[lightRegionAxisCount], hull->axis, sizeof( hull->axis[0] ) * hull->axisCount );
			lightRegionAxisCount += hull->axisCount;
		}
	}
}

void BuildLightRegions()
{
	int nonSkyCount, surfIndex, extraCount, extraIndex;
	int *extraSurfaces;
	mapDrawSurface_t **surfaces;
	vec3_t *midPoints, *halfSizes;
	int firstLight, lightIndex;
	unsigned int affectingCount;
	LightRegionSource light;
	LightRegionFace *faces;
	assert( entity_num == 0 );
	assert( entities[0].firstDrawSurf == 0 );
	for ( nonSkyCount = 0; nonSkyCount < numMapDrawSurfs; nonSkyCount++ )
	{
		if ( (mapDrawSurfs[nonSkyCount].mtlTex->info.toolFlags & 0x70) != 0x10 ) break;
		if ( mapDrawSurfs[nonSkyCount].mtlTex->info.surfaceFlags & ( SURF_SKY | SURF_NOCASTSHADOW ) ) break;
	}
	if ( !nonSkyCount ) Error( "ERROR: Map must have at least one visible non-sky surface\n" );
	extraCount = 0;
	for ( surfIndex = nonSkyCount; surfIndex < numMapDrawSurfs; surfIndex++ )
		if ( Material_AllowsShadowCasting( mapDrawSurfs[surfIndex].mtlTex ) ) extraCount++;
	if ( !extraCount ) extraSurfaces = NULL;
	else
	{
		extraSurfaces = new (std::nothrow) int[extraCount];
		if ( !extraSurfaces ) Error( "ERROR: out of memory" );
		extraCount = 0;
		for ( surfIndex = nonSkyCount; surfIndex < numMapDrawSurfs; surfIndex++ )
			if ( Material_AllowsShadowCasting( mapDrawSurfs[surfIndex].mtlTex ) ) extraSurfaces[extraCount++] = surfIndex;
	}
	surfaces = new (std::nothrow) mapDrawSurface_t *[nonSkyCount + extraCount];
	midPoints = new (std::nothrow) vec3_t[nonSkyCount + extraCount];
	halfSizes = new (std::nothrow) vec3_t[nonSkyCount + extraCount];
	if ( !surfaces || !midPoints || !halfSizes ) Error( "ERROR: out of memory" );
	for ( surfIndex = 0; surfIndex < nonSkyCount; surfIndex++ )
		PrimaryLightSurfaceBounds( surfIndex, midPoints[surfIndex], halfSizes[surfIndex] );
	for ( extraIndex = 0; extraIndex < extraCount; extraIndex++ )
		PrimaryLightSurfaceBounds( extraSurfaces[extraIndex], midPoints[nonSkyCount + extraIndex], halfSizes[nonSkyCount + extraIndex] );
	firstLight = (HasSunPrimaryLight() != 0) + 1;
	for ( lightIndex = firstLight; lightIndex < primaryLightCount; lightIndex++ )
	{
		Vec3Copy( primaryLights[lightIndex].origin, light.origin );
		Vec3Copy( primaryLights[lightIndex].dir, light.dir );
		light.cosHalfFov = GetPrimaryLightCosHalfFov( &primaryLights[lightIndex] );
		light.radius = primaryLights[lightIndex].radius;
		light.type = primaryLights[lightIndex].type;
		affectingCount = CollectPrimaryLightSurfaces( &light, nonSkyCount, extraCount, extraSurfaces, midPoints, halfSizes, surfaces );
		faces = BuildPrimaryLightFaces( &light, surfaces, affectingCount );
		AddLightRegionBoundaryFaces( &faces, &light );
		s_lightRegion[lightIndex].hullCount = BuildLightRegionHulls( &faces, &light, MAX_HULLS_PER_LIGHT, s_lightRegion[lightIndex].hulls );
		assertMsg( s_lightRegion[lightIndex].hullCount <= MAX_HULLS_PER_LIGHT, "%i, %i", s_lightRegion[lightIndex].hullCount, MAX_HULLS_PER_LIGHT );
		FreeLightRegionFaces( faces );
	}
	delete[] surfaces;
	delete[] midPoints;
	delete[] halfSizes;
	if ( extraSurfaces ) delete[] extraSurfaces;
	EmitLightRegions();
}
