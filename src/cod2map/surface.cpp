/*
===========================================================================
cod2map (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/
#include "qbsp.h"
#include "terrain_surface.h"

extern void CheckWindingPlane( winding_t *w, vec3_t normal, vec_t dist );
extern float subdivisions;

mapDrawSurface_t mapDrawSurfs[MAX_MAP_DRAW_SURFS];
int numMapDrawSurfs;
FILE *debugPolyFile;

static int CompareDrawSurfs( const void *a, const void *b );
static void SubdivideDrawSurf( mapDrawSurface_t *ds, float subdivisions );

/*
=============
CompareDrawSurfs
=============
*/
static int CompareDrawSurfs( const void *a, const void *b )
{
	const mapDrawSurface_t *ds[2];
	bool isOpaque[2];
	bool castsShadow[2];
	bool isSky[2];
	vec3_t mins[2], maxs[2];
	int surfIndex, vertIndex, axis;
	ds[0] = (const mapDrawSurface_t *)a;
	ds[1] = (const mapDrawSurface_t *)b;
	isOpaque[0] = ( ds[0]->mtlTex->info.toolFlags & 0x70 ) == 0x10;
	isOpaque[1] = ( ds[1]->mtlTex->info.toolFlags & 0x70 ) == 0x10;
	if ( isOpaque[0] != isOpaque[1] )
		return isOpaque[0] ? -1 : 1;
	castsShadow[0] = !( ds[0]->mtlTex->info.surfaceFlags & SURF_NOCASTSHADOW );
	castsShadow[1] = !( ds[1]->mtlTex->info.surfaceFlags & SURF_NOCASTSHADOW );
	if ( castsShadow[0] != castsShadow[1] )
		return castsShadow[0] ? -1 : 1;
	isSky[0] = ( ds[0]->mtlTex->info.surfaceFlags & SURF_SKY ) != 0;
	isSky[1] = ( ds[1]->mtlTex->info.surfaceFlags & SURF_SKY ) != 0;
	if ( isSky[0] != isSky[1] )
		return isSky[0] ? 1 : -1;
	if ( ds[0]->patch != ds[1]->patch )
		return ds[0]->patch ? 1 : -1;
	if ( ds[0]->triangleSoup != ds[1]->triangleSoup )
		return ds[0]->triangleSoup ? 1 : -1;
	if ( ds[0]->layerIndex != ds[1]->layerIndex )
		return ds[0]->layerIndex - ds[1]->layerIndex;
	if ( ds[0]->vertCount != ds[1]->vertCount )
		return ds[0]->vertCount - ds[1]->vertCount;
	for ( surfIndex = 0; surfIndex < 2; surfIndex++ )
	{
		ClearBounds( mins[surfIndex], maxs[surfIndex] );
		for ( vertIndex = 0; vertIndex < ds[surfIndex]->vertCount; vertIndex++ )
			AddPointToBounds( ds[surfIndex]->verts[vertIndex].xyz, mins[surfIndex], maxs[surfIndex] );
	}
	for ( axis = 0; axis < 3; axis++ )
	{
		if ( mins[0][axis] < mins[1][axis] ) return -1;
		if ( mins[0][axis] > mins[1][axis] ) return 1;
		if ( maxs[0][axis] < maxs[1][axis] ) return -1;
		if ( maxs[0][axis] > maxs[1][axis] ) return 1;
	}
	if ( ds[0]->mtlTex != ds[1]->mtlTex )
		return MaterialHasHigherPriority( ds[0]->mtlTex, ds[1]->mtlTex ) ? -1 : 1;
	if ( ds[0]->entitynum != ds[1]->entitynum )
		return ds[0]->entitynum != ds[1]->entitynum;
	return ds[0]->brushnum - ds[1]->brushnum;
}

/*
=============
SortDrawSurfs
=============
*/
void SortDrawSurfs( void )
{
	entity_t *e = &entities[entity_num];
	if ( e->firstDrawSurf == numMapDrawSurfs )
		return;
	qsort( mapDrawSurfs + e->firstDrawSurf, numMapDrawSurfs - e->firstDrawSurf, sizeof( mapDrawSurfs[0] ), CompareDrawSurfs );
}

/*
=============
AllocDrawSurf
=============
*/
mapDrawSurface_t *AllocDrawSurf( void )
{
	mapDrawSurface_t *ds;
	if ( numMapDrawSurfs >= MAX_MAP_DRAW_SURFS )
		Error( "MAX_MAP_DRAW_SURFS" );
	ds = &mapDrawSurfs[numMapDrawSurfs];
	numMapDrawSurfs++;
	ds->surfaceLights = 0;
	ds->reflectionProbeIndex = REFLECTION_PROBE_INVALID;
	ds->primaryLightIndex = 256;
	return ds;
}

/*
=============
CopyDrawSurf
=============
*/
static mapDrawSurface_t *CopyDrawSurf( const mapDrawSurface_t *ds )
{
	mapDrawSurface_t *copy;

	if ( numMapDrawSurfs >= MAX_MAP_DRAW_SURFS )
		Error( "MAX_MAP_DRAW_SURFS" );
	copy = &mapDrawSurfs[numMapDrawSurfs];
	numMapDrawSurfs++;
	*copy = *ds;
	return copy;
}
/*
=============
DrawSurfaceForSide
=============
*/
mapDrawSurface_t *DrawSurfaceForSide( side_t *s, winding_t *w, int mapName, int entitynum, int brushnum, int lightmapPlaneNum, short layerIndex ) {
	mapDrawSurface_t	*ds;
	drawVert_t		*dv;
	int					ptIndex;
	vec2_t				mins, maxs;

	if ( w->ptCount > 64 ) {
		Error( "DrawSurfaceForSide: w->ptCount = %i", w->ptCount );
	}

	ds = AllocDrawSurf();

	ds->entitynum = entitynum;
	ds->brushnum = brushnum;
	ds->mapName = mapName;
	ds->layerIndex = layerIndex;
	ds->patch = false;
	ds->triangleSoup = false;
	ds->mtlTex = s->shaderInfo;
	ds->lightmapInfo = s->lightmapInfo;
	ds->contents = s->contents;
	ds->toolFlags = s->toolFlags;
	ds->cullgroup = s->cullgroup;
	ds->u.brush.side = s;
	ds->lightmapPlaneNum = lightmapPlaneNum;
	ds->vertCount = w->ptCount;
	ds->verts = (drawVert_t *)malloc( ds->vertCount * sizeof( *ds->verts ) );
	memset( ds->verts, 0, ds->vertCount * sizeof( *ds->verts ) );

	mins[0] = mins[1] = 99999;
	maxs[0] = maxs[1] = -99999;

	for ( ptIndex = 0 ; ptIndex < w->ptCount ; ptIndex++ ) {
		dv = ds->verts + ptIndex;

		Vec3Copy( w->pts[ptIndex], dv->xyz );
		Vec3Copy( mapplanes[s->planenum].normal, dv->normal );

		dv->st[0] = s->vecs[0][3] + Vec3Dot( s->vecs[0], dv->xyz );
		dv->st[1] = s->vecs[1][3] + Vec3Dot( s->vecs[1], dv->xyz );
		AddPointToBounds2D( dv->st, mins, maxs );

		dv->lightmap[0] = s->lightmapVecs[0][3] + Vec3Dot( s->lightmapVecs[0], dv->xyz );
		dv->lightmap[1] = s->lightmapVecs[1][3] + Vec3Dot( s->lightmapVecs[1], dv->xyz );
	}

	if ( ds->mtlTex->info.toolFlags & 0x80 ) {
		mins[0] = FastFloor( ( mins[0] + maxs[0] ) * 0.5f );
		mins[1] = FastFloor( ( mins[1] + maxs[1] ) * 0.5f );
		for ( ptIndex = 0 ; ptIndex < w->ptCount ; ptIndex++ ) {
			dv = ds->verts + ptIndex;
			dv->st[0] -= mins[0];
			dv->st[1] -= mins[1];
		}
	}

	return ds;
}

/*
=============
OpenPolyFile
=============
*/
void OpenPolyFile( void ) {
	char	filename[256];

	sprintf( filename, "%s%s", source, GetPolyExtension() );
	debugPolyFile = fopen( filename, "wt" );
}

/*
=============
ClosePolyFile
=============
*/
void ClosePolyFile( void ) {
	if ( debugPolyFile ) {
		fclose( debugPolyFile );
		debugPolyFile = NULL;
	}
}

/*
=============
WriteSideToPolyFile
=============
*/
void WriteSideToPolyFile( side_t *side, winding_t *w ) {
	MaterialRaw	*si;
	int		pointIdx;
	float	s, t;

	if ( debugPolyFile ) {
		si = side->shaderInfo;

		fprintf( debugPolyFile, "%s\n", Material_GetName( si ) );
		fprintf( debugPolyFile, "%i\n", w->ptCount );
		for ( pointIdx = 0 ; pointIdx < w->ptCount ; pointIdx++ ) {
			s = Vec3Dot( w->pts[pointIdx], side->vecs[0] ) + side->vecs[0][3];
			t = Vec3Dot( w->pts[pointIdx], side->vecs[1] ) + side->vecs[1][3];
			fprintf( debugPolyFile, "( %g %g %g %g %g )\n", w->pts[pointIdx][0], w->pts[pointIdx][1], w->pts[pointIdx][2], s, t );
		}
	}
}

/*
=============
WriteTerrainSurfaceToPolyFile
=============
*/
void WriteTerrainSurfaceToPolyFile( terrainSurface_t *terrain ) {
	int			i;

	if ( debugPolyFile ) {
		const char *shader = Material_GetName( terrain->shaderInfo );
		for ( i = 0 ; i < terrain->numIndexes ; i++ ) {
			if ( i % 3 == 0 ) {
				fprintf( debugPolyFile, "%s\n", shader );
				fprintf( debugPolyFile, "3\n" );
			}

			int vertexIndex = terrain->indexes[i];
			fprintf( debugPolyFile, "( %g %g %g %g %g )\n",
				terrain->verts[vertexIndex].xyz[0], terrain->verts[vertexIndex].xyz[1],
				terrain->verts[vertexIndex].xyz[2], terrain->verts[vertexIndex].st[0],
				terrain->verts[vertexIndex].st[1] );
		}
	}
}

/*
=============
WindingFromDrawSurf
=============
*/
winding_t *WindingFromDrawSurf( mapDrawSurface_t *ds ) {
	winding_t	*w;
	int			i;

	w = AllocWinding( ds->vertCount );
	w->ptCount = ds->vertCount;
	for ( i = 0 ; i < ds->vertCount ; i++ ) {
		Vec3Copy( ds->verts[i].xyz, w->pts[i] );
	}
	return w;
}

/*
=============
AddTriSoupFan
=============
*/
static void AddTriSoupFan( mapDrawSurface_t *ds, const int *vertIndexes, int vertCount )
{
	int triCount = vertCount - 2;

	if ( triCount <= 0 )
		return;
	ds->u.triSoup.indexes = (int *)realloc( ds->u.triSoup.indexes, (ds->u.triSoup.indexCount + 3 * triCount) * sizeof( int ) );
	int *indexes = ds->u.triSoup.indexes;
	int indexCount = ds->u.triSoup.indexCount;
	for ( int triIndex = 0; triIndex < triCount; triIndex++ )
	{
		indexes[indexCount++] = vertIndexes[0];
		indexes[indexCount++] = vertIndexes[triIndex + 1];
		indexes[indexCount++] = vertIndexes[triIndex + 2];
	}
	ds->u.triSoup.indexCount = indexCount;
}

/*
=============
AddTriSoupVert
=============
*/
void AddTriSoupVert( mapDrawSurface_t *ds, int vertIndex, const drawVert_t *vert, int *indexCount, int *indexes, int *remap )
{
	int newIndex;

	if ( vertIndex != -1 && remap[vertIndex] != -1 )
	{
		newIndex = remap[vertIndex];
	}
	else
	{
		newIndex = ds->vertCount++;
		ds->verts = (drawVert_t *)realloc( ds->verts, ds->vertCount * sizeof( drawVert_t ) );
		ds->verts[newIndex] = *vert;
		if ( vertIndex != -1 )
			remap[vertIndex] = newIndex;
	}
	indexes[(*indexCount)++] = newIndex;
}

/*
=============
SplitTriSoupTri
=============
*/
SideClassification SplitTriSoupTri( const mapDrawSurface_t *ds, int firstIndex, const vec3_t normal, float dist, float epsilon,
	mapDrawSurface_t *front, mapDrawSurface_t *back, int *frontRemap, int *backRemap )
{
	int frontIndexes[16];
	int backIndexes[16];
	int frontCount, backCount;
	drawVert_t mid;
	int axial;
	int snapAxis;
	float snapValue;
	unsigned int axis;
	int i;

	axial = 1;
	snapAxis = -1;
	snapValue = 0.0f;
	for ( axis = 0; axis < 3; axis++ )
	{
		if ( normal[axis] == 1.0f )
		{
			snapAxis = axis;
			snapValue = dist;
		}
		else if ( normal[axis] == -1.0f )
		{
			snapAxis = axis;
			snapValue = -dist;
		}
		else if ( normal[axis] != 0.0f )
		{
			axial = 0;
			break;
		}
	}

	frontCount = 0;
	backCount = 0;
	for ( i = 0; i < 3; i++ )
	{
		int vertIndex0 = ds->u.triSoup.indexes[firstIndex + i];
		int vertIndex1 = ds->u.triSoup.indexes[firstIndex + (i + 1) % 3];
		const float *xyz0 = ds->verts[vertIndex0].xyz;
		const float *xyz1 = ds->verts[vertIndex1].xyz;
		const drawVert_t *v0 = &ds->verts[vertIndex0];
		const drawVert_t *v1 = &ds->verts[vertIndex1];
		double d0 = Vec3Dot( xyz0, normal ) - dist;
		double d1 = Vec3Dot( xyz1, normal ) - dist;
		int isFront0 = d0 > epsilon;
		int isFront1 = d1 > epsilon;

		if ( isFront0 )
			AddTriSoupVert( front, vertIndex0, v0, &frontCount, frontIndexes, frontRemap );
		else
			AddTriSoupVert( back, vertIndex0, v0, &backCount, backIndexes, backRemap );

		if ( isFront0 != isFront1 )
		{
			double frac1 = d0 / (d0 - d1);
			double frac0 = d1 / (d0 - d1);
			mid.xyz[0] = v1->xyz[0] * frac1 - v0->xyz[0] * frac0;
			mid.xyz[1] = v1->xyz[1] * frac1 - v0->xyz[1] * frac0;
			mid.xyz[2] = v1->xyz[2] * frac1 - v0->xyz[2] * frac0;
			mid.st[0] = v1->st[0] * frac1 - v0->st[0] * frac0;
			mid.st[1] = v1->st[1] * frac1 - v0->st[1] * frac0;
			mid.lightmap[0] = v1->lightmap[0] * frac1 - v0->lightmap[0] * frac0;
			mid.lightmap[1] = v1->lightmap[1] * frac1 - v0->lightmap[1] * frac0;
			mid.normal[0] = v1->normal[0] * frac1 - v0->normal[0] * frac0;
			mid.normal[1] = v1->normal[1] * frac1 - v0->normal[1] * frac0;
			mid.normal[2] = v1->normal[2] * frac1 - v0->normal[2] * frac0;
			for ( int channel = 0; channel < 4; channel++ )
				mid.color[channel] = (byte)(v1->color[channel] * frac1 - v0->color[channel] * frac0);
			if ( axial )
				mid.xyz[snapAxis] = snapValue;
			AddTriSoupVert( front, -1, &mid, &frontCount, frontIndexes, frontRemap );
			AddTriSoupVert( back, -1, &mid, &backCount, backIndexes, backRemap );
		}
	}

	AddTriSoupFan( front, frontIndexes, frontCount );
	AddTriSoupFan( back, backIndexes, backCount );

	if ( !frontCount )
		return SIDE_BACK;
	return backCount ? SIDE_CROSS : SIDE_FRONT;
}

/*
=============
SplitTriSoup
=============
*/
SideClassification SplitTriSoup( const mapDrawSurface_t *ds, const vec3_t normal, float dist, float epsilon,
	mapDrawSurface_t **front, mapDrawSurface_t **back )
{
	mapDrawSurface_t *frontDs, *backDs;
	int *frontRemap, *backRemap;
	int indexIndex;
	SideClassification side;

	frontDs = CopyDrawSurf( ds );
	backDs = CopyDrawSurf( ds );
	frontDs->vertCount = 0;
	backDs->vertCount = 0;
	frontDs->verts = NULL;
	backDs->verts = NULL;
	frontDs->u.triSoup.indexCount = 0;
	backDs->u.triSoup.indexCount = 0;
	frontDs->u.triSoup.indexes = NULL;
	backDs->u.triSoup.indexes = NULL;

	frontRemap = new int[ds->u.triSoup.indexCount];
	backRemap = new int[ds->u.triSoup.indexCount];
	for ( indexIndex = 0; indexIndex < ds->u.triSoup.indexCount; indexIndex++ )
		frontRemap[indexIndex] = backRemap[indexIndex] = -1;

	side = SIDE_COUNT;
	for ( indexIndex = 0; indexIndex < ds->u.triSoup.indexCount; indexIndex += 3 )
	{
		SideClassification triSide = SplitTriSoupTri( ds, indexIndex, normal, dist, epsilon, frontDs, backDs, frontRemap, backRemap );
		if ( indexIndex == 0 )
			side = triSide;
		else if ( side != triSide )
			side = SIDE_CROSS;
	}
	delete[] frontRemap;
	delete[] backRemap;

	*front = frontDs;
	*back = backDs;
	return side;
}

/*
=============
SubdivideDrawSurf
=============
*/
static void SubdivideDrawSurf( mapDrawSurface_t *ds, float subdivisions ) {
	unsigned int	axis;
	vec3_t			bounds[2];
	const float		epsilon = 0.1f;
	int				subFloor, subCeil;
	winding_t		*w;
	mapDrawSurface_t	*frontDs, *backDs;

	if ( !ds ) {
		return;
	}
	if ( ds->vertCount < 3 ) {
		Error( "SubdivideDrawSurf: Bad ds->vertCount" );
	}

	w = WindingFromDrawSurf( ds );
	WindingBounds( w, bounds[0], bounds[1] );
	for ( axis = 0 ; axis < 3 ; axis++ ) {
		vec3_t planePoint = { 0, 0, 0 };
		vec3_t planeNormal = { 0, 0, 0 };
		float d;

		subFloor = floor( bounds[0][axis] / subdivisions ) * subdivisions;
		subCeil = ceil( bounds[1][axis] / subdivisions ) * subdivisions;

		planePoint[axis] = subFloor + subdivisions;
		planeNormal[axis] = -1;

		d = Vec3Dot( planePoint, planeNormal );

		// subdivide if necessary
		if ( subCeil - subFloor > subdivisions ) {
			frontDs = NULL;
			backDs = NULL;
			if ( ds->triangleSoup ) {
				SplitTriSoup( ds, planeNormal, d, epsilon, &frontDs, &backDs );
			} else {
				winding_t *frontWinding, *backWinding;
				ClipWindingEpsilon( w, planeNormal, d, epsilon, &frontWinding, &backWinding, qfalse );
				if ( frontWinding ) {
					CheckWindingPlane( frontWinding, mapplanes[ds->u.brush.side->planenum].normal, mapplanes[ds->u.brush.side->planenum].dist );
					frontDs = DrawSurfaceForSide( ds->u.brush.side, frontWinding, ds->mapName, ds->entitynum, ds->brushnum, ds->lightmapPlaneNum, ds->layerIndex );
					FreeWinding( frontWinding );
				}
				if ( backWinding ) {
					CheckWindingPlane( backWinding, mapplanes[ds->u.brush.side->planenum].normal, mapplanes[ds->u.brush.side->planenum].dist );
					// the back half is stored in frontDs as well, so only one of the two halves is subdivided further
					frontDs = DrawSurfaceForSide( ds->u.brush.side, backWinding, ds->mapName, ds->entitynum, ds->brushnum, ds->lightmapPlaneNum, ds->layerIndex );
					FreeWinding( backWinding );
				}
			}
			ds->vertCount = 0;
			SubdivideDrawSurf( frontDs, subdivisions );
			SubdivideDrawSurf( backDs, subdivisions );
			break;
		}
	}
	FreeWinding( w );
}

/*
=============
SubdivideDrawSurfs
=============
*/
void SubdivideDrawSurfs( entity_t *e, tree_t *tree ) {
	int					i;
	mapDrawSurface_t	*ds;
	int					numBaseDrawSurfs;
	float				subdivision;
	MaterialRaw		*si;

	qprintf( "----- SubdivideDrawSurfs -----\n");
	numBaseDrawSurfs = numMapDrawSurfs;
	for ( i = e->firstDrawSurf ; i < numBaseDrawSurfs ; i++ ) {
		ds = &mapDrawSurfs[i];

		// only subdivide brush sides, not patches
		if ( ds->patch ) {
			continue;
		}

		// check subdivision for shader
		si = ds->mtlTex;
		if ( !si ) {
			continue;
		}

		subdivision = si->info.tessSize;
		if ( !subdivision ) {
			if ( !subdivisions )
				continue;
			subdivision = subdivisions;
		}

		SubdivideDrawSurf( ds, subdivision );
	}
}
