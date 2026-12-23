/*
===========================================================================
cod2map (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/

#include "qbsp.h"
#include "layers.h"
#include "../common/q_shared.h"
#include "../src/universal/q_parse.h"
#include "../src/universal/assertive.h"
#include "terrain_surface.h"

extern int map_entity_num;

void WriteTerrainSurfaceToPolyFile( terrainSurface_t *terrain );
int LightmapPixelExtent( float mins, float maxs );

#define	MAX_TERRAIN_GROUP_INDEXES	0x4000
#define	MAX_TERRAIN_GROUP_VERTS		4096
#define	MAX_TERRAIN_PATCHES			1024
#define	MAX_TERRAIN_SPLITS			32
#define	PATCH_ST_EPSILON			( 0.01f * 0.001f )

void ParseLayer( const char **data_p, char *value );
int ParsePatchSmoothingGroup( const char **data_p );

void PrintCtrl( vec3_t ctrl[9] ) {
	int		i, j;

	for ( i = 0 ; i < 3 ; i++ ) {
		for ( j = 0 ; j < 3 ; j++ ) {
			_printf("(%5.2f %5.2f %5.2f) ", ctrl[i*3+j][0], ctrl[i*3+j][1], ctrl[i*3+j][2] );
		}
		_printf("\n");
	}
}

static void *AllocStackOrHeap( int count, void *buffer, int capacity, int elementSize ) {
	if ( count <= capacity ) {
		return buffer;
	}
	else {
		return malloc( count * elementSize );
	}
}

static void FreeStackOrHeap( void *buffer, void *stackBuffer ) {
	if ( buffer != stackBuffer ) {
		free( buffer );
	}
}

static void RecenterPatchTexCoords( mapDrawSurface_t *ds ) {
	float	mins[2], maxs[2];
	int		i;

	if ( ds && ds->mtlTex && ( ds->mtlTex->info.toolFlags & 0x80 ) ) {

		mins[0] = ds->verts[0].st[0];
		mins[1] = ds->verts[0].st[1];
		maxs[0] = ds->verts[0].st[0];
		maxs[1] = ds->verts[0].st[1];
		for ( i = 1 ; i < ds->vertCount ; i++ ) {
			if ( mins[0] > ds->verts[i].st[0] ) {
				mins[0] = ds->verts[i].st[0];
			} else if ( maxs[0] < ds->verts[i].st[0] ) {
				maxs[0] = ds->verts[i].st[0];
			}
			if ( mins[1] > ds->verts[i].st[1] ) {
				mins[1] = ds->verts[i].st[1];
			} else if ( maxs[1] < ds->verts[i].st[1] ) {
				maxs[1] = ds->verts[i].st[1];
			}
		}

		mins[0] = FastFloor( ( mins[0] + maxs[0] ) * 0.5f );
		mins[1] = FastFloor( ( mins[1] + maxs[1] ) * 0.5f );
		for ( i = 0 ; i < ds->vertCount ; i++ ) {
			ds->verts[i].st[0] -= mins[0];
			ds->verts[i].st[1] -= mins[1];
		}
	}
}

static mapDrawSurface_t *DrawSurfaceForMesh( parseMesh_t *pm ) {
	mapDrawSurface_t	*ds;
	int				i, j;
	mesh_t			*m;
	mesh_t			*copy;
	vec4_t			plane;

	m = &pm->mesh;

	// to make valid normals for patches with degenerate edges,
	// we need to make a copy of the mesh and put the aproximating
	// points onto the curve
	copy = CopyMesh( m );
	PutMeshOnCurve( *copy );
	MakeMeshNormals( copy );
	for ( j = 0 ; j < m->width ; j++ ) {
		for ( i = 0 ; i < m->height ; i++ ) {
			Vec3Copy( copy->verts[i*m->width+j].normal, m->verts[i*m->width+j].normal );
		}
	}
	GuessMeshPlane( copy, plane );
	FreeMesh( copy );

	ds = AllocDrawSurf();
	ds->entitynum = pm->entitynum;
	ds->brushnum = pm->brushnum;
	ds->mapName = pm->mapName;
	ds->layerIndex = pm->layerIndex;
	ds->contents = pm->contents;
	ds->toolFlags = pm->toolFlags;

	ds->cullgroup = pm->cullgroup;
	ds->patch = true;
	ds->triangleSoup = false;
	ds->u.patch.subdivisions = m->patchSubdivisions;
	ds->u.patch.width = m->width;
	ds->u.patch.height = m->height;
	ds->vertCount = ds->u.patch.width * ds->u.patch.height;
	ds->verts = (drawVert_t *)malloc( ds->vertCount * sizeof( *ds->verts ) );
	memcpy( ds->verts, m->verts, ds->vertCount * sizeof( *ds->verts ) );

	ds->lightmapPlaneNum = pm->lightmapPlaneNum;

	return ds;
}

static int ParsePatchVert( const char **data_p, const orientation_t *orient, float scale, drawVert_t *patchVert ) {
	vec3_t	xyz;
	int		flags;
	const char	*token;

	assert( patchVert );

	Com_MatchToken( data_p, "v", qfalse );
	xyz[0] = Com_ParseFloatOnLine( data_p );
	xyz[1] = Com_ParseFloatOnLine( data_p );
	xyz[2] = Com_ParseFloatOnLine( data_p );
	ScaledOrientationPosToWorldPos( orient, scale, xyz, patchVert->xyz );

	token = Com_Parse( data_p );
	if ( !strcmp( token, "c" ) ) {
		patchVert->color[2] = Com_ParseIntOnLine( data_p );
		patchVert->color[1] = Com_ParseIntOnLine( data_p );
		patchVert->color[0] = Com_ParseIntOnLine( data_p );
		patchVert->color[3] = Com_ParseIntOnLine( data_p );
	} else {
		Com_UngetToken();
		Byte4SetNativeColor( patchVert->color, 255, 255, 255, 255 );
	}

	Com_MatchToken( data_p, "t", qfalse );
	patchVert->st[0] = Com_ParseFloatOnLine( data_p ) * ( 1.0f / 1024 );
	patchVert->st[1] = Com_ParseFloatOnLine( data_p ) * ( 1.0f / 1024 );
	patchVert->lightmap[0] = Com_ParseFloatOnLine( data_p ) * ( 1.0f / 1024 ) * sampleScale;
	patchVert->lightmap[1] = Com_ParseFloatOnLine( data_p ) * ( 1.0f / 1024 ) * sampleScale;

	token = Com_Parse( data_p );
	if ( !strcmp( token, "f" ) ) {
		flags = Com_ParseIntOnLine( data_p );
	} else {
		flags = 0;
		Com_UngetToken();
	}
	return flags;
}

void ConvertPatchColorToAlpha( parseMesh_t *patch ) {
	int i, count;
	if ( ( patch->toolFlags & 0x70 ) != 0x60 ) return;
	count = patch->mesh.width * patch->mesh.height;
	for ( i = 0; i < count; i++ ) {
		if ( patch->mesh.verts[i].color[3] != 255 ) return;
	}
	for ( i = 0; i < count; i++ ) {
		patch->mesh.verts[i].color[3] = ( patch->mesh.verts[i].color[0] + patch->mesh.verts[i].color[1] + patch->mesh.verts[i].color[2] ) / 3;
		patch->mesh.verts[i].color[0] = 255;
		patch->mesh.verts[i].color[1] = 255;
		patch->mesh.verts[i].color[2] = 255;
	}
}

static void AveragePatchVertexPositions( drawVert_t *verts, unsigned int vertCount ) {
	unsigned int vertIter, scanIter, root;
	unsigned int vertMap[MAX_PATCH_SIZE * MAX_PATCH_SIZE];
	unsigned int vertSizes[MAX_PATCH_SIZE * MAX_PATCH_SIZE];
	vec3_t positions[MAX_PATCH_SIZE * MAX_PATCH_SIZE];
	for ( vertIter = 0; vertIter < vertCount; vertIter++ ) {
		vertMap[vertIter] = vertIter;
		vertSizes[vertIter] = 1;
		Vec3Copy( verts[vertIter].xyz, positions[vertIter] );
		for ( scanIter = 0; scanIter < vertIter; scanIter++ ) {
			root = vertMap[scanIter];
			if ( Vec3CompareCustomEpsilon( verts[root].xyz, verts[vertIter].xyz, 0.01f ) ) {
				vertMap[vertIter] = root;
				vertSizes[root]++;
				Vec3Add( positions[vertIter], positions[root], positions[root] );
			}
		}
	}
	for ( vertIter = 0; vertIter < vertCount; vertIter++ ) {
		assertMsg( vertMap[vertIter] <= vertIter, "%i, %i", vertMap[vertIter], vertIter );
		if ( vertMap[vertIter] == vertIter ) {
			if ( vertSizes[vertIter] == 1 ) continue;
			positions[vertIter][0] /= vertSizes[vertIter];
			positions[vertIter][1] /= vertSizes[vertIter];
			positions[vertIter][2] /= vertSizes[vertIter];
		}
		Vec3Copy( positions[vertMap[vertIter]], verts[vertIter].xyz );
	}
}

bool IsLayerIgnored( const char *layerName );

bool ParsePatch( const char **data_p, bool isTerrain, const orientation_t *orient, float scale, int mapName, int prefabFlags, int prefabIndex ) {
	int			i, j;
	int vert;
	int			contentMask, toolFlags;
	int cullGroup;
	const char *token;
	char layerStr[1024];
	parseMesh_t	*pm;
	char		curMatName[MAX_QPATH];
	char		lmapName[MAX_QPATH];
	mesh_t		m;

	Com_MatchToken( data_p, "{", qfalse );
	ParseLayer( data_p, layerStr );
	if ( IsLayerIgnored( layerStr ) ) {
		int depth = 2;
		for ( ;; ) {
			token = Com_Parse( data_p );
			if ( !token[0] ) {
				Error( "ParsePatch: EOF without closing brace" );
			}
			if ( !I_stricmp( token, "{" ) ) {
				depth++;
			} else if ( !I_stricmp( token, "}" ) ) {
				if ( !--depth ) break;
			}
		}
		return false;
	}
	contentMask = ParseContentsFlags( data_p );
	toolFlags = ParseToolFlags( data_p );

	Com_SetSpaceDelimited( qtrue );
	token = Com_Parse( data_p );
	strcpy( curMatName, token );
	token = Com_Parse( data_p );
	strcpy( lmapName, token );
	Com_SetSpaceDelimited( qfalse );

	cullGroup = ParsePatchSmoothingGroup( data_p );
	m.width = Com_ParseInt( data_p );
	m.height = Com_ParseInt( data_p );
	Com_ParseInt( data_p );
	m.patchSubdivisions = Com_ParseInt( data_p );
	if ( m.width < 0 || m.width > MAX_PATCH_SIZE || m.height < 0 || m.height > MAX_PATCH_SIZE ) {
		Error( "ParsePatch: bad size %i x %i", m.width, m.height );
	}

	m.verts = (drawVert_t *)malloc( m.width * m.height * sizeof( *m.verts ) );
	m.terrainFlags = (int *)malloc( m.width * m.height * sizeof( *m.terrainFlags ) );
	for ( i = 0 ; i < m.width ; i++ ) {
		Com_MatchToken( data_p, "(", qfalse );
		for ( j = 0 ; j < m.height ; j++ ) {
			vert = j * m.width + i;
			m.terrainFlags[vert] = ParsePatchVert( data_p, orient, scale, &m.verts[vert] );
		}
		Com_MatchToken( data_p, ")", qfalse );
	}

	Com_MatchToken( data_p, "}", qfalse );
	Com_MatchToken( data_p, "}", qfalse );

	if ( noCurveBrushes ) {
		return true;
	}

	AveragePatchVertexPositions( m.verts, m.width * m.height );
	pm = (parseMesh_t *)malloc( sizeof( *pm ) );
	memset( pm, 0, sizeof( *pm ) );
	pm->lightmapPlaneNum = -1;
	pm->shaderInfo = LoadMaterial( curMatName, 4 )->material;
	pm->lightmapInfo = LoadMaterial( lmapName, 4 )->material;
	pm->cullgroup = cullGroup;
	pm->mesh = m;
	pm->isTerrain = isTerrain;
	pm->entitynum = map_entity_num - 1;
	pm->brushnum = entitySourceBrushes;
	pm->mapName = mapName;
	pm->layerIndex = GetLayerIndex( LayerKey( layerStr, prefabIndex ) );

	pm->contents = pm->shaderInfo->info.contents;
	if ( contentMask & ( CONTENTS_CLIPSHOT | CONTENTS_MISSILECLIP ) ) {
		pm->contents &= ~( CONTENTS_DETAIL | CONTENTS_SOLID );
	}
	if ( contentMask & CONTENTS_CLIPSHOT ) {
		pm->contents |= CONTENTS_CLIPSHOT;
	}
	if ( contentMask & CONTENTS_MISSILECLIP ) {
		pm->contents |= CONTENTS_MISSILECLIP;
	}
	if ( contentMask & CONTENTS_NONCOLLIDING ) {
		pm->contents |= CONTENTS_NONCOLLIDING;
	}
	pm->toolFlags = toolFlags | pm->shaderInfo->info.toolFlags;

	ConvertPatchColorToAlpha( pm );
	pm->next = mapent->patches;
	mapent->patches = pm;
	return true;
}

static int FindPatchDrawVert( const drawVert_t *vertex, drawVert_t *verts, int *vertCount ) {
	int		i;

	for ( i = 0 ; i < *vertCount ; i++ ) {
		if ( !Vec3CompareEpsilon( verts[i].xyz, vertex->xyz ) ) {
			continue;
		}
		if ( fabs( verts[i].st[0] - vertex->st[0] ) > PATCH_ST_EPSILON ) {
			continue;
		}
		if ( fabs( verts[i].st[1] - vertex->st[1] ) > PATCH_ST_EPSILON ) {
			continue;
		}
		return i;
	}

	assert( i == *vertCount );
	( *vertCount )++;
	verts[i] = *vertex;
	Vec3Clear( verts[i].normal );
	return i;
}

static void AddPatchTriangle( unsigned short *indexes, int *triCount, drawVert_t *verts,
							 unsigned short a, unsigned short b, unsigned short c ) {
	vec4_t	plane;
	int		triBase;

	if ( a == b || b == c || c == a ) {
		return;
	}
	if ( !PlaneFromPoints( plane, verts[a].xyz, verts[b].xyz, verts[c].xyz ) ) {
		return;
	}

	Vec3Add( verts[a].normal, plane, verts[a].normal );
	Vec3Add( verts[b].normal, plane, verts[b].normal );
	Vec3Add( verts[c].normal, plane, verts[c].normal );

	triBase = *triCount * 3;
	indexes[triBase + 0] = a;
	indexes[triBase + 1] = b;
	indexes[triBase + 2] = c;
	( *triCount )++;
}

static void TriangulatePatch( parseMesh_t *patch, int *triCount, int *vertCount, drawVert_t *verts, unsigned short *indexes ) {
	unsigned short	vertexMap[MAX_EXPANDED_AXIS * MAX_EXPANDED_AXIS];
	int				y, x, base, numVerts, nextRow;
	int nextCol, nextDiag;
	int i;

	*triCount = 0;
	*vertCount = 0;
	numVerts = patch->mesh.width * patch->mesh.height;
	for ( i = 0 ; i < numVerts ; i++ ) {
		vertexMap[i] = FindPatchDrawVert( &patch->mesh.verts[i], verts, vertCount );
	}

	for ( y = 0 ; y < patch->mesh.height - 1 ; y++ ) {
		for ( x = 0 ; x < patch->mesh.width - 1 ; x++ ) {
			base = y * patch->mesh.width + x;
			nextRow = base + patch->mesh.width;
			nextCol = base + 1;
			nextDiag = nextRow + 1;
			if ( patch->mesh.terrainFlags[base] & 1 ) {
				AddPatchTriangle( indexes, triCount, verts, vertexMap[base], vertexMap[nextDiag], vertexMap[nextCol] );
				AddPatchTriangle( indexes, triCount, verts, vertexMap[nextDiag], vertexMap[base], vertexMap[nextRow] );
			} else {
				AddPatchTriangle( indexes, triCount, verts, vertexMap[nextRow], vertexMap[nextCol], vertexMap[base] );
				AddPatchTriangle( indexes, triCount, verts, vertexMap[nextCol], vertexMap[nextRow], vertexMap[nextDiag] );
			}
		}
	}

	for ( i = 0 ; i < *vertCount ; i++ ) {
		Vec3Normalize( verts[i].normal );
	}
}

static mapDrawSurface_t *DrawSurfaceForTerrain( terrainSurface_t *terrain, parseMesh_t *patch ) {
	mapDrawSurface_t	*ds;
	int					i;

	ds = AllocDrawSurf();
	ds->entitynum = patch->entitynum;
	ds->brushnum = patch->brushnum;
	ds->mapName = patch->mapName;
	ds->layerIndex = patch->layerIndex;
	ds->mtlTex = terrain->shaderInfo;
	ds->lightmapInfo = terrain->lightmapInfo;
	ds->contents = terrain->contents;
	ds->toolFlags = terrain->toolFlags;
	ds->cullgroup = terrain->cullgroup;
	ds->patch = false;
	ds->triangleSoup = true;

	ds->u.triSoup.indexCount = terrain->numIndexes;
	ds->u.triSoup.indexes = (int *)malloc( ds->u.triSoup.indexCount * sizeof( *ds->u.triSoup.indexes ) );
	for ( i = 0 ; i < ds->u.triSoup.indexCount ; i++ ) {
		ds->u.triSoup.indexes[i] = terrain->indexes[i];
	}

	ds->vertCount = terrain->numVerts;
	ds->verts = (drawVert_t *)malloc( ds->vertCount * sizeof( *ds->verts ) );
	memcpy( ds->verts, terrain->verts, ds->vertCount * sizeof( *ds->verts ) );

	RecenterPatchTexCoords( ds );

	ds->lightmapPlaneNum = terrain->lightmapPlaneNum;

	return ds;
}

static void ExpandBoundsByEpsilon( float epsilon, vec3_t mins, vec3_t maxs ) {
	mins[0] -= epsilon;
	mins[1] -= epsilon;
	mins[2] -= epsilon;
	maxs[0] += epsilon;
	maxs[1] += epsilon;
	maxs[2] += epsilon;
}

static void SubdivideTerrain( entity_t *entity, drawVert_t *verts, int vertCount, unsigned short *indexes, int triCount, parseMesh_t *patch ) {
	vec3_t				mins, maxs, size;
	vec2_t				lmapMins, lmapMaxs;
	int					i;
	int					lmapWidth, lmapHeight;
	int					axisIndex, splitCount;
	int					nonEmptyCount;
	unsigned short		*vertRemap[MAX_TERRAIN_SPLITS];
	unsigned short		*splitIndexes[MAX_TERRAIN_SPLITS];
	drawVert_t			*splitVertices[MAX_TERRAIN_SPLITS];
	unsigned short		splitTriCount[MAX_TERRAIN_SPLITS];
	unsigned short		splitVertCount[MAX_TERRAIN_SPLITS];
	terrainSurface_t	*terrain;

	ClearBounds( mins, maxs );
	ClearBounds2D( lmapMins, lmapMaxs );
	for ( i = 0 ; i < vertCount ; i++ ) {
		AddPointToBounds( verts[i].xyz, mins, maxs );
		AddPointToBounds2D( verts[i].lightmap, lmapMins, lmapMaxs );
	}
	ExpandBoundsByEpsilon( 0.1f, mins, maxs );
	Vec3Sub( maxs, mins, size );

	lmapWidth = LightmapPixelExtent( lmapMins[0], lmapMaxs[0] );
	lmapHeight = LightmapPixelExtent( lmapMins[1], lmapMaxs[1] );
	splitCount = 0;
	axisIndex = 0;
	if ( patch->shaderInfo->info.gameFlags & 2 ) {
		if ( lmapWidth > LIGHTMAP_SIZE || lmapHeight > LIGHTMAP_SIZE ) {
			axisIndex = Vec3MajorAxis( size );
			splitCount = ceil( I_max( lmapWidth, lmapHeight ) * ( 1.0f / ( LIGHTMAP_SIZE - 40 ) ) );
		}
	}
	if ( splitCount ) {
	float splitStep, centroid;
	assert( splitCount >= 2 );
	splitStep = splitCount / size[axisIndex];
	assert( splitStep > 0 );

	if ( (unsigned)splitCount > MAX_TERRAIN_SPLITS ) {
		Error( "Terrain mesh using material %s exceeded maximum lightmap splits (%i > %i)\nThis probably means the terrain has lightmap density set way too high.\nLook around (%g %g %g)\n", Material_GetName( patch->shaderInfo ), splitCount, MAX_TERRAIN_SPLITS, verts[vertCount / 2].xyz[0], verts[vertCount / 2].xyz[1], verts[vertCount / 2].xyz[2] );
	}

	for ( i = 0 ; i < splitCount ; i++ ) {
		splitIndexes[i] = (unsigned short *)malloc( triCount * 3 * sizeof( *indexes ) );
		splitVertices[i] = (drawVert_t *)malloc( vertCount * sizeof( *verts ) );
		vertRemap[i] = (unsigned short *)malloc( vertCount * sizeof( *vertRemap[i] ) );
		memset( vertRemap[i], -1, vertCount * sizeof( *vertRemap[i] ) );
		splitVertCount[i] = 0;
		splitTriCount[i] = 0;
	}

	nonEmptyCount = 0;

	for ( i = 0 ; i < triCount ; i++ ) {
		int grid;
		unsigned short i0, i1, i2;
		i0 = indexes[i * 3 + 0];
		i1 = indexes[i * 3 + 1];
		i2 = indexes[i * 3 + 2];

		centroid = ( verts[i0].xyz[axisIndex] + verts[i1].xyz[axisIndex] + verts[i2].xyz[axisIndex] ) / 3.0f;
		grid = floor( ( centroid - mins[axisIndex] ) * splitStep );

		vassert( grid >= 0 && grid < splitCount, "%s", va( "%g %g %g -> %i", centroid, mins[axisIndex], splitStep, grid ) );

		assert( i0 < vertCount );
		assert( i1 < vertCount );
		assert( i2 < vertCount );

		if ( vertRemap[grid][i0] == 0xffff ) {
			vertRemap[grid][i0] = splitVertCount[grid];
			splitVertices[grid][vertRemap[grid][i0]] = verts[i0];
			splitVertCount[grid]++;
		}

		if ( vertRemap[grid][i1] == 0xffff ) {
			vertRemap[grid][i1] = splitVertCount[grid];
			splitVertices[grid][vertRemap[grid][i1]] = verts[i1];
			splitVertCount[grid]++;
		}

		if ( vertRemap[grid][i2] == 0xffff ) {
			vertRemap[grid][i2] = splitVertCount[grid];
			splitVertices[grid][vertRemap[grid][i2]] = verts[i2];
			splitVertCount[grid]++;
		}

		assert( splitVertCount[grid] <= vertCount );

		splitIndexes[grid][3 * splitTriCount[grid] + 0] = vertRemap[grid][i0];
		splitIndexes[grid][3 * splitTriCount[grid] + 1] = vertRemap[grid][i1];
		splitIndexes[grid][3 * splitTriCount[grid] + 2] = vertRemap[grid][i2];
		if ( !splitTriCount[grid] ) {
			nonEmptyCount++;
		}
		splitTriCount[grid]++;
	}

	for ( i = 0 ; i < splitCount ; i++ ) {
		if ( nonEmptyCount > 1 && splitVertCount[i] > 0 ) {
			SubdivideTerrain( entity, splitVertices[i], splitVertCount[i], splitIndexes[i], splitTriCount[i], patch );
		}
		free( splitIndexes[i] );
		free( splitVertices[i] );
		free( vertRemap[i] );
	}
	if ( nonEmptyCount > 1 ) {
		return;
	}
	}

	terrain = (terrainSurface_t *)malloc( sizeof( *terrain ) );
	terrain->next = entity->terrainSurfaces;
	entity->terrainSurfaces = terrain;
	terrain->shaderInfo = patch->shaderInfo;
	terrain->lightmapInfo = patch->lightmapInfo;
	terrain->contents = patch->contents;
	terrain->toolFlags = patch->toolFlags;
	terrain->cullgroup = patch->cullgroup;
	terrain->lightmapPlaneNum = patch->lightmapPlaneNum;
	terrain->numVerts = vertCount;
	terrain->verts = (drawVert_t *)malloc( terrain->numVerts * sizeof( *terrain->verts ) );
	memcpy( terrain->verts, verts, terrain->numVerts * sizeof( *terrain->verts ) );
	terrain->numIndexes = 3 * triCount;
	terrain->indexes = (unsigned short *)malloc( terrain->numIndexes * sizeof( *terrain->indexes ) );
	memcpy( terrain->indexes, indexes, terrain->numIndexes * sizeof( *terrain->indexes ) );

	if ( ( terrain->shaderInfo->info.surfaceFlags & SURF_NODRAW ) && !( terrain->shaderInfo->info.surfaceFlags & SURF_NOCASTSHADOW ) ) {
		WriteTerrainSurfaceToPolyFile( terrain );
	}
	DrawSurfaceForTerrain( terrain, patch );
}

static void EmitTerrainPatchGroup( entity_t *entity, parseMesh_t **patches, int patchCount ) {
	unsigned short	indexBuf[MAX_TERRAIN_GROUP_INDEXES];
	drawVert_t		vertBuf[MAX_TERRAIN_GROUP_VERTS];
	unsigned short	*indexes;
	drawVert_t		*verts;
	unsigned short triBuf[MAX_TERRAIN_GROUP_INDEXES];
	unsigned short *triangles;
	int				triCount, vertCount, i;

	triCount = 0;
	vertCount = 0;
	for ( i = 0 ; i < patchCount ; i++ ) {
		triCount += ( patches[i]->mesh.width - 1 ) * ( patches[i]->mesh.height - 1 ) * 2;
		vertCount += patches[i]->mesh.width * patches[i]->mesh.height;
	}

	triangles = (unsigned short *)AllocStackOrHeap( triCount, triBuf, MAX_TERRAIN_GROUP_INDEXES, sizeof( triBuf[0] ) );
	indexes = (unsigned short *)AllocStackOrHeap( 3 * triCount, indexBuf, MAX_TERRAIN_GROUP_INDEXES, sizeof( indexBuf[0] ) );
	verts = (drawVert_t *)AllocStackOrHeap( vertCount, vertBuf, MAX_TERRAIN_GROUP_VERTS, sizeof( vertBuf[0] ) );
	for ( i = 0 ; i < patchCount ; i++ ) {
		TriangulatePatch( patches[i], &triCount, &vertCount, verts, indexes );
		SubdivideTerrain( entity, verts, vertCount, indexes, triCount, patches[i] );
	}
	FreeStackOrHeap( indexes, indexBuf );
	FreeStackOrHeap( verts, vertBuf );
}

static int PatchGroupCompare( const void *a, const void *b ) {
	const parseMesh_t	*pm1, *pm2;

	pm1 = *(const parseMesh_t **)a;
	pm2 = *(const parseMesh_t **)b;
	if ( pm1->contents != pm2->contents ) {
		return pm1->contents - pm2->contents;
	}
	if ( pm1->toolFlags != pm2->toolFlags ) {
		return pm1->toolFlags - pm2->toolFlags;
	}
	if ( pm1->shaderInfo != pm2->shaderInfo ) {
		return pm1->shaderInfo - pm2->shaderInfo;
	}
	if ( pm1->lightmapInfo != pm2->lightmapInfo ) {
		return pm1->lightmapInfo - pm2->lightmapInfo;
	}
	if ( pm1->lightmapPlaneNum != pm2->lightmapPlaneNum ) {
		return pm1->lightmapPlaneNum - pm2->lightmapPlaneNum;
	}
	return pm1->layerIndex - pm2->layerIndex;
}

void ProcessTerrainPatches( entity_t *entity ) {
	parseMesh_t	*patchBuf[MAX_TERRAIN_PATCHES];
	parseMesh_t	**patches;
	parseMesh_t	*pm;
	int			terrainCount, i, groupStart, num;

	terrainCount = 0;
	for ( pm = entity->patches ; pm ; pm = pm->next ) {
		if ( !pm->isTerrain ) continue;
		terrainCount++;
	}
	assert( terrainCount >= 0 );
	if ( !terrainCount ) {
		return;
	}

	patches = (parseMesh_t **)AllocStackOrHeap( terrainCount, patchBuf, MAX_TERRAIN_PATCHES, sizeof( patchBuf[0] ) );
	terrainCount = 0;
	for ( pm = entity->patches ; pm ; pm = pm->next ) {
		if ( !pm->isTerrain ) continue;
		patches[terrainCount] = pm;
		terrainCount++;
	}
	qsort( patches, terrainCount, sizeof( patches[0] ), PatchGroupCompare );

	groupStart = 0;
	num = 1;
	for ( i = 1 ; i < terrainCount ; i++ ) {
		if ( PatchGroupCompare( &patches[i - 1], &patches[i] ) ) {
			EmitTerrainPatchGroup( entity, &patches[groupStart], num );
			groupStart = i;
			num = 1;
		} else {
			num++;
		}
	}
	EmitTerrainPatchGroup( entity, &patches[groupStart], num );
	FreeStackOrHeap( patches, patchBuf );
}

void PatchMapDrawSurfs( entity_t *e ) {
	parseMesh_t *pm;
	mapDrawSurface_t *ds;
	int patchCount;
	qprintf( "----- PatchMapDrawSurfs -----\n" );
	patchCount = 0;
	for ( pm = e->patches; pm; pm = pm->next ) {
		if ( pm->isTerrain ) continue;
		ds = DrawSurfaceForMesh( pm );
		ds->mtlTex = pm->shaderInfo;
		ds->lightmapInfo = pm->lightmapInfo;
		ds->contents = pm->contents;
		ds->toolFlags = pm->toolFlags;
		RecenterPatchTexCoords( ds );
		patchCount++;
	}
	qprintf( "%5i patches\n", patchCount );
}
