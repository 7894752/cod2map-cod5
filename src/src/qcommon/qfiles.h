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

#ifndef __QFILES_H__
#define __QFILES_H__

#ifdef __cplusplus
extern "C" {
#endif

//
// qfiles.h: quake file formats
// This file must be identical in the quake and utils directories
//

// surface geometry should not exceed these limits
#define	SHADER_MAX_VERTEXES	1000
#define	SHADER_MAX_INDEXES	(6*SHADER_MAX_VERTEXES)

// the maximum size of game relative pathnames
#define	MAX_QPATH		64

/*
========================================================================

QVM files

========================================================================
*/

#define	VM_MAGIC	0x12721444
typedef struct {
	int		vmMagic;

	int		instructionCount;

	int		codeOffset;
	int		codeLength;

	int		dataOffset;
	int		dataLength;
	int		litLength;			// ( dataLength - litLength ) should be byteswapped on load
	int		bssLength;			// zero filled memory appended to datalength
} vmHeader_t;

/*
========================================================================

PCX files are used for 8 bit images

========================================================================
*/

typedef struct {
	char	manufacturer;
	char	version;
	char	encoding;
	char	bits_per_pixel;
	unsigned short	xmin,ymin,xmax,ymax;
	unsigned short	hres,vres;
	unsigned char	palette[48];
	char	reserved;
	char	color_planes;
	unsigned short	bytes_per_line;
	unsigned short	palette_type;
	char	filler[58];
	unsigned char	data;			// unbounded
} pcx_t;

/*
========================================================================

TGA files are used for 24/32 bit images

========================================================================
*/

typedef struct _TargaHeader {
	unsigned char 	id_length, colormap_type, image_type;
	unsigned short	colormap_index, colormap_length;
	unsigned char	colormap_size;
	unsigned short	x_origin, y_origin, width, height;
	unsigned char	pixel_size, attributes;
} TargaHeader;

/*
========================================================================

.MD3 triangle model file format

========================================================================
*/

#define MD3_IDENT			(('3'<<24)+('P'<<16)+('D'<<8)+'I')
#define MD3_VERSION			15

// limits
#define MD3_MAX_LODS		3
#define	MD3_MAX_TRIANGLES	8192	// per surface
#define MD3_MAX_VERTS		4096	// per surface
#define MD3_MAX_SHADERS		256		// per surface
#define MD3_MAX_FRAMES		1024	// per model
#define	MD3_MAX_SURFACES	32		// per model
#define MD3_MAX_TAGS		16		// per frame

// vertex scales
#define	MD3_XYZ_SCALE		(1.0/64)

typedef struct md3Frame_s {
	vec3_t		bounds[2];
	vec3_t		localOrigin;
	float		radius;
	char		name[16];
} md3Frame_t;

typedef struct md3Tag_s {
	char		name[MAX_QPATH];	// tag name
	vec3_t		origin;
	vec3_t		axis[3];
} md3Tag_t;

/*
** md3Surface_t
**
** CHUNK			SIZE
** header			sizeof( md3Surface_t )
** shaders			sizeof( md3Shader_t ) * numShaders
** triangles[0]		sizeof( md3Triangle_t ) * numTriangles
** st				sizeof( md3St_t ) * numVerts
** XyzNormals		sizeof( md3XyzNormal_t ) * numVerts * numFrames
*/
typedef struct {
	int		ident;				//

	char	name[MAX_QPATH];	// polyset name

	int		flags;
	int		numFrames;			// all surfaces in a model should have the same

	int		numShaders;			// all surfaces in a model should have the same
	int		numVerts;

	int		numTriangles;
	int		ofsTriangles;

	int		ofsShaders;			// offset from start of md3Surface_t
	int		ofsSt;				// texture coords are common for all frames
	int		ofsXyzNormals;		// numVerts * numFrames

	int		ofsEnd;				// next surface follows
} md3Surface_t;

typedef struct {
	char			name[MAX_QPATH];
	int				shaderIndex;	// for in-game use
} md3Shader_t;

typedef struct {
	int			indexes[3];
} md3Triangle_t;

typedef struct {
	float		st[2];
} md3St_t;

typedef struct {
	short		xyz[3];
	short		normal;
} md3XyzNormal_t;

typedef struct {
	int			ident;
	int			version;

	char		name[MAX_QPATH];	// model name

	int			flags;

	int			numFrames;
	int			numTags;
	int			numSurfaces;

	int			numSkins;

	int			ofsFrames;			// offset for first frame
	int			ofsTags;			// numFrames * numTags
	int			ofsSurfaces;		// first surface, others follow

	int			ofsEnd;				// end of file
} md3Header_t;

/*
==============================================================================

MD4 file format

==============================================================================
*/

#define MD4_IDENT			(('4'<<24)+('P'<<16)+('D'<<8)+'I')
#define MD4_VERSION			1
#define	MD4_MAX_BONES		128

typedef struct {
	int			boneIndex;		// these are indexes into the boneReferences,
	float		   boneWeight;		// not the global per-frame bone list
	vec3_t		offset;
} md4Weight_t;

typedef struct {
	vec3_t		normal;
	vec2_t		texCoords;
	int			numWeights;
	md4Weight_t	weights[1];		// variable sized
} md4Vertex_t;

typedef struct {
	int			indexes[3];
} md4Triangle_t;

typedef struct {
	int			ident;

	char		name[MAX_QPATH];	// polyset name
	char		shader[MAX_QPATH];
	int			shaderIndex;		// for in-game use

	int			ofsHeader;			// this will be a negative number

	int			numVerts;
	int			ofsVerts;

	int			numTriangles;
	int			ofsTriangles;

	// Bone references are a set of ints representing all the bones
	// present in any vertex weights for this surface.  This is
	// needed because a model may have surfaces that need to be
	// drawn at different sort times, and we don't want to have
	// to re-interpolate all the bones for each surface.
	int			numBoneReferences;
	int			ofsBoneReferences;

	int			ofsEnd;				// next surface follows
} md4Surface_t;

typedef struct {
	float		matrix[3][4];
} md4Bone_t;

typedef struct {
	vec3_t		bounds[2];			// bounds of all surfaces of all LOD's for this frame
	vec3_t		localOrigin;		// midpoint of bounds, used for sphere cull
	float		radius;				// dist from localOrigin to corner
	md4Bone_t	bones[1];			// [numBones]
} md4Frame_t;

typedef struct {
	int			numSurfaces;
	int			ofsSurfaces;		// first surface, others follow
	int			ofsEnd;				// next lod follows
} md4LOD_t;

typedef struct {
	int			ident;
	int			version;

	char		name[MAX_QPATH];	// model name

	// frames and bones are shared by all levels of detail
	int			numFrames;
	int			numBones;
	int			ofsBoneNames;		// char	name[ MAX_QPATH ]
	int			ofsFrames;			// md4Frame_t[numFrames]

	// each level of detail has completely separate sets of surfaces
	int			numLODs;
	int			ofsLODs;

	int			ofsEnd;				// end of file
} md4Header_t;

/*
==============================================================================

  .BSP file format

==============================================================================
*/

#define BSP_IDENT	(('P'<<24)+('S'<<16)+('B'<<8)+'I')
		// little-endian "IBSP"

#define BSP_VERSION			31

// limits of the bsp lumps
#define	MAX_MAP_MODELS		16383
#define	MAX_MAP_BRUSHES		0x8000
#define	MAX_MAP_ENTITIES	0x10000
#define	MAX_MAP_ENTSTRING	0x1000000
#define	MAX_MAP_MATERIALS	1224

#define	MAX_MAP_AREAS		0x100	// MAX_MAP_AREA_BYTES in q_shared must match!
#define	MAX_MAP_FOGS		0x100
#define	MAX_MAP_PLANES		65536
#define	MAX_MAP_NODES		0x8000
#define	MAX_MAP_BRUSHSIDES	0xa0000
#define	MAX_MAP_LEAFS		0x8000
#define	MAX_MAP_LEAFFACES	0x20000
#define	MAX_MAP_LEAFBRUSHES 0x40000
#define	MAX_MAP_PORTALS		0x20000
#define	MAX_MAP_LIGHTBYTES	97517568
#define	MAX_MAP_LIGHTGRID_ENTRIES	1048576
#define	MAX_MAP_LIGHTGRID_COLORS	0xffff
#define	MAX_MAP_VISIBILITY	0x200000
#define	MAX_MAP_PATHBYTES	0x200000

#define	MAX_MAP_DRAW_SURFS	0x60000
#define	MAX_MAP_DRAW_VERTS	589824
#define	MAX_MAP_DRAW_INDICES	1179648
#define	MAX_MAP_TRIANGLE_SURFS	(32 * 1024)

#define MAX_MAP_CULLGROUPS           0x800
#define MAX_MAP_CULLGROUP_INDEXES    0x1000
#define MAX_MAP_SHADOW_VERTS         0x80000
#define MAX_MAP_SHADOW_INDICES       0x300000
#define MAX_MAP_SHADOW_CLUSTERS      0x100
#define MAX_MAP_SHADOW_AABBS         0x20000
#define MAX_MAP_SHADOW_SOURCES       0x100
#define MAX_MAP_PORTAL_VERTS         0x4000
#define MAX_MAP_OCCLUDERS            0x1000
#define MAX_MAP_OCCLUDER_PLANES      0x8000
#define MAX_MAP_OCCLUDER_EDGES       0x10000
#define MAX_MAP_OCCLUDER_INDEXES     0xc000
#define MAX_MAP_AABB_TREES           32768
#define MAX_MAP_CELLS                0x400
#define MAX_MAP_BSP_PORTALS          0x800
#define MAX_MAP_COLLISIONVERTS       65536
#define MAX_MAP_COLLISIONEDGES       0x80000
#define MAX_MAP_COLLISIONTRIS        131072
#define MAX_MAP_COLLISIONBORDERS     32768
#define MAX_MAP_COLLISIONPARTITIONS  0x20000
#define MAX_MAP_COLLISIONINDS        0x30000
#define MAX_MAP_COLLISIONAABBS       0x40000
#define MAX_MAP_LIGHTS               0x800

// Parallel native-cell and cull-group lists.
#define MAX_MAP_CELL_LISTS           ( MAX_MAP_CELLS + MAX_MAP_CULLGROUPS )

// key / value pair sizes in the entities lump
#define	MAX_KEY				32
#define	MAX_VALUE			1024

// the editor uses these predefined yaw angles to orient entities up or down
#define	ANGLE_UP			-1
#define	ANGLE_DOWN			-2

#define MAX_WORLD_COORD		( 128*1024 )
#define MIN_WORLD_COORD		( -128*1024 )
#define WORLD_SIZE			( MAX_WORLD_COORD - MIN_WORLD_COORD )

//=============================================================================

typedef struct {
	int		filelen, fileofs;
} lump_t;

// BSP chunk identifiers.
typedef enum LumpType {
	LUMP_MATERIALS = 0, LUMP_LIGHTBYTES = 1,
	LUMP_LIGHTGRIDENTRIES = 2, LUMP_LIGHTGRIDCOLORS = 3,
	LUMP_PLANES = 4, LUMP_BRUSHSIDES = 5, LUMP_BRUSHSIDEEDGECOUNTS = 6,
	LUMP_BRUSHEDGES = 7, LUMP_BRUSHES = 8, LUMP_TRIANGLES = 9,
	LUMP_DRAWVERTS = 10, LUMP_DRAWINDICES = 11, LUMP_CULLGROUPS = 12,
	LUMP_CULLGROUPINDICES = 13, LUMP_OBSOLETE_1 = 14, LUMP_OBSOLETE_2 = 15,
	LUMP_OBSOLETE_3 = 16, LUMP_OBSOLETE_4 = 17, LUMP_OBSOLETE_5 = 18,
	LUMP_PORTALVERTS = 19, LUMP_OBSOLETE_6 = 20, LUMP_UINDS = 21,
	LUMP_BRUSHVERTSCOUNTS = 22, LUMP_BRUSHVERTS = 23,
	LUMP_AABBTREES = 24, LUMP_CELLS = 25, LUMP_PORTALS = 26,
	LUMP_NODES = 27, LUMP_LEAFS = 28, LUMP_LEAFBRUSHES = 29,
	LUMP_LEAFSURFACES = 30, LUMP_COLLISIONVERTS = 31, LUMP_COLLISIONTRIS = 32,
	LUMP_COLLISIONEDGEWALKABLE = 33, LUMP_COLLISIONBORDERS = 34,
	LUMP_COLLISIONPARTITIONS = 35, LUMP_COLLISIONAABBS = 36,
	LUMP_MODELS = 37, LUMP_VISIBILITY = 38, LUMP_ENTITIES = 39,
	LUMP_PATHCONNECTIONS = 40, LUMP_REFLECTION_PROBES = 41,
	LUMP_VERTEX_LAYER_DATA = 42, LUMP_PRIMARY_LIGHTS = 43,
	LUMP_LIGHTGRIDHEADER = 44, LUMP_LIGHTGRIDROWS = 45, LUMP_OBSOLETE_10 = 46,
	LUMP_UNLAYERED_TRIANGLES = 47, LUMP_UNLAYERED_DRAWVERTS = 48,
	LUMP_UNLAYERED_DRAWINDICES = 49, LUMP_UNLAYERED_CULLGROUPS = 50,
	LUMP_UNLAYERED_AABBTREES = 51, LUMP_WATERHEADER = 52,
	LUMP_WATERCELLS = 53, LUMP_WATERCELLDATA = 54,
	LUMP_BURNABLEHEADER = 55, LUMP_BURNABLECELLS = 56,
	LUMP_BURNABLECELLDATA = 57, LUMP_SIMPLELIGHTMAPBYTES = 58,
	LUMP_LODCHAINS = 59, LUMP_LODINFOS = 60, LUMP_LODSURFACES = 61,
	LUMP_LIGHTREGIONS = 62, LUMP_LIGHTREGION_HULLS = 63,
	LUMP_LIGHTREGION_AXES = 64, LUMP_WIILIGHTGRID = 65,
	LUMP_LIGHTGRID2D_LIGHTS = 66, LUMP_LIGHTGRID2D_INDICES = 67,
	LUMP_LIGHTGRID2D_POINTS = 68, LUMP_LIGHTGRID2D_CELLS = 69,
	LUMP_LIGHT_CORONAS = 70,
	HEADER_LUMPS = 47
} lumpType_t;

typedef struct {
	int			ident;
	int			version;

	lump_t		lumps[HEADER_LUMPS];
} dheader_t;

#define BSP_CHUNK_LIMIT 100

struct BspLump {
	LumpType type;
	unsigned int length;
};

struct BspHeader {
	unsigned int ident;
	unsigned int version;
	unsigned int chunkCount;
	BspLump chunks[BSP_CHUNK_LIMIT];
};

#define MAX_MAP_LAYERED_DRAW_VERTS (512 * 1024)
#define MAX_MAP_LAYERED_DRAW_INDICES (1024 * 1024)

#define MAX_MAP_LIGHTGRID_ROWDATA 262144
#define MAX_MAP_BRUSHEDGES 2097152
#define MAX_MAP_VERTEX_LAYER_DATA 2097152
#define MAX_MAP_PRIMARY_LIGHTS 255
#define MAX_MAP_LIGHTREGIONS 255
#define MAX_HULLS_PER_LIGHT 8
#define MAX_MAP_LIGHTREGION_AXES 16320
#define MAX_MAP_BRUSHVERTS 0x40000
#define MAX_MAP_SIMPLELIGHTMAPBYTES 0x1800000
#define MAX_MAP_BURNABLECELLS 1024
#define MAX_MAP_LIGHTGRID2D_LIGHTS 255
#define MAX_MAP_LIGHTGRID2D_INDICES 0x100000
#define MAX_MAP_LIGHTGRID2D_POINTS 0x100000
#define MAX_MAP_LIGHTGRID2D_CELLS 1024
#define MAX_MAP_LIGHT_CORONAS 1000

struct DiskModel {
	float mins[3], maxs[3];
	unsigned short firstTriSoup[2], triSoupCount[2];
	unsigned int firstSurface, numSurfaces, firstBrush, numBrushes;
};

struct DiskTriangleSoup8 {
	unsigned short materialIndex;
	byte lightmapIndex, reflectionProbeIndex;
	unsigned int firstVertex;
	unsigned short vertexCount, indexCount;
	int firstIndex;
};

struct DiskTriangleSoup12 {
	unsigned short materialIndex;
	byte lightmapIndex, reflectionProbeIndex;
	unsigned int firstVertexLayerData, firstVertex;
	unsigned short vertexCount, indexCount;
	int firstIndex;
};

struct DiskGfxCell14 {
	vec3_t mins, maxs;
	int aabbTreeIndex, firstPortal, portalCount, firstCullGroup, cullGroupCount;
	int firstOccluder, occluderCount;
};

struct DiskGfxCell21 {
	vec3_t mins, maxs;
	unsigned short aabbTreeIndex[2];
	int firstPortal, portalCount, firstCullGroup, cullGroupCount;
};

struct DiskTriangleSoup {
	unsigned short materialIndex;
	byte lightmapIndex, reflectionProbeIndex, primaryLightIndex;
	bool hasPrimaryLightConflict, castsSunShadow;
	short castsShadow;
	unsigned int firstVertexLayerData, firstVertex;
	unsigned short vertexCount, indexCount;
	int firstIndex;
};

struct DiskLeaf {
	unsigned int cluster, firstCollAabbIndex, collAabbCount;
	unsigned int firstLeafBrush, leafBrushCount, cellIndex;
};

struct DiskWaterHeader {
	int minx, miny, maxx, maxy;
	unsigned short materialIndex;
};

struct DiskWaterCell {
	short waterheight;
	char flooroffset;
	byte shoreDist;
	byte color[4];
};

struct DiskBurnableHeader {
	int minx, miny, maxx, maxy;
};

struct DiskBurnableSample {
	byte state;

	DiskBurnableSample() : state( 0 ) {
	}
};

struct DiskBurnableCell {
	int x, y;
	DiskBurnableSample data;
	int dataIndex;
};

struct DiskBurnableBlock {
	DiskBurnableSample data[32];
};

struct DiskLodChain {
	float origin[3];
	float lastDist;
	unsigned int firstLodInfo;
	unsigned short lodInfoCount;
};

struct DiskLodInfo {
	float dist;
	unsigned int firstSurf;
	unsigned short surfCount;
};

struct DiskGfxLightCorona {
	float origin[3];
	float radius;
	float color[3];
	float intensity;
};

struct GfxLightGridEntry {
	unsigned short colorsIndex;
	byte primaryLightIndex, needsTrace;
};

struct GfxLightGridColors {
	byte rgb[56][3];
};

struct LightGridHeader {
	unsigned short mins[3], maxs[3];
	unsigned int rowAxis, colAxis;
	unsigned short rowDataStart[8192];
};

enum GfxLightType {
	GFX_LIGHT_TYPE_NONE = 0,
	GFX_LIGHT_TYPE_DIR = 1,
	GFX_LIGHT_TYPE_SPOT = 2,
	GFX_LIGHT_TYPE_OMNI = 3
};

struct DiskPrimaryLight_Version16 {
	unsigned short falloffStart;
	byte falloffSizeLessOne, type;
	float color[3], dir[3], origin[3];
	float radius, cosHalfFovOuter, cosHalfFovInner;
	int exponent;
	char defName[40];
};

struct DiskPrimaryLight {
	byte type, canUseShadowMap;
	short cullDist;
	signed char priority;
	byte unused1[3];
	float color[3], dir[3], origin[3];
	float radius, cosHalfFovOuter, cosHalfFovInner;
	int exponent;
	float rotationLimit, translationLimit;
	char defName[MAX_QPATH];
};

struct DiskLightRegionHull {
	float kdopMidPoint[9], kdopHalfSize[9];
	unsigned int axisCount;
};

struct DiskLightRegionAxis {
	float dir[3], midPoint, halfSize;
};

#define MAX_MAP_REFLECTION_PROBES 255

struct DiskReflectionProbe {
	float origin[3];
	char name[MAX_QPATH];
	byte pixels[131064];
};

struct DiskReflectionProbe11 {
	float origin[3];
	byte pixels[131064];
};

typedef struct {
	float		mins[3], maxs[3];
	int			firstSurface, numSurfaces;
	int			firstCollAabbIndex, collAabbCount;
	int			firstBrush, numBrushes;
} dmodel_t;

typedef struct {
	char		material[MAX_QPATH];
	int			surfaceFlags;
	int			contentFlags;
} dmaterial_t;

typedef struct {
	int				xyz;
	unsigned char	primaryLightIndex;
	unsigned char	needsTrace;
	unsigned short	colorsIndex;
} dlightGridEntry_t;

typedef struct {
	unsigned char	rgb[8][3];
} dlightGridColors_t;

typedef struct {
	int			type;
	float		color[3];
	float		origin[3];
	float		dir[3];
	int			reserved[8];
} dlight_t;

// planes x^1 is allways the opposite of plane x

typedef struct {
	float		normal[3];
	float		dist;
} dplane_t;

typedef struct {
	int			planeNum;
	int			children[2];	// negative numbers are -(leafs+1), not nodes
	int			mins[3];		// for frustom culling
	int			maxs[3];
} dnode_t;

typedef struct {
	int			cluster;
	int			area;
	int			firstCollAabbIndex;
	int			collAabbCount;
	int			firstLeafBrush;
	int			numLeafBrushes;
	int			cellIndex;
	int			firstLightIndex;
	int			numLightIndexes;
} dleaf_t;

typedef union {
	int			planeNum;
	float		planeDist;
} dbrushsidePlane_t;

typedef struct {
	dbrushsidePlane_t u;		// axial sides store distance; others store plane index
	int			shaderNum;
} dbrushside_t;

typedef struct {
	short		numSides;
	short		materialNum;		// the shader that determines the contents flags
} dbrush_t;

typedef struct {
	unsigned short	materialIndex;
	unsigned short	lightmapIndex;
	int				firstVertex;
	unsigned short	vertexCount;
	unsigned short	indexCount;
	int				firstIndex;
} dtriangleSoup_t;

typedef struct {
	vec3_t			xyz;
	vec3_t			normal;
	unsigned char	color[4];
	float			st[2];
	float			lightmap[2];
	vec3_t			binormal;
	vec3_t			tangent;
} dvertex_t;

typedef struct {
	vec3_t			xyz;
	vec3_t			normal;
	unsigned char	color[4];
	vec2_t			texCoord;
	vec2_t			lmapCoord;
	vec3_t			tangent;
	vec3_t			binormal;
} DiskGfxVertex;

typedef struct {
	vec3_t		mins;
	vec3_t		maxs;
	int			firstSurface;
	int			surfaceCount;
} DiskGfxCullGroup;

typedef struct {
	int			firstVert;
	int			vertCount;
} dshadowCluster_t;

typedef struct {
	int				firstChildIndex;
	unsigned short	childCount;
	unsigned char	isLeaf;
	unsigned char	materialIndex;
	union {
		int			triSoupIndex;
		struct {
			int		shadowIndex;
			int		shadowIndexCount;
		} shared;
	} u;
	float			mins[3];
	float			maxs[3];
} dshadowAabbTree_t;

typedef struct {
	int			firstAabbIndex;
	int			aabbCount;
} dshadowSource_t;

typedef float dportalVert_t[3];

typedef struct {
	int				firstPlane;
	unsigned short	planeCount;
	unsigned short	edgeCount;
	int				firstEdge;
	int				firstPortalVertex;
	unsigned short	portalVertexCount;
} DiskGfxOccluder;

typedef struct {
	unsigned char	planeIndex[2];
	unsigned char	vertex[2];
} cod_bsp_occluder_edge_t;

typedef struct {
	int			firstSurface;
	unsigned int surfaceCount;
	int			childCount;
} DiskGfxAabbTree;

typedef struct {
	vec3_t		mins;
	vec3_t		maxs;
	unsigned short aabbTreeIndex[2];
	int			firstPortal;
	int			portalCount;
	int			firstCullGroup;
	int			cullGroupCount;
	byte		reflectionProbeCount;
	byte		reflectionProbes[64];
} DiskGfxCell;

typedef struct {
	int			planeIndex;
	int			cellIndex;
	int			firstPortalVertex;
	int			portalVertexCount;
} DiskGfxPortal;

typedef struct {
	int			checkStamp;
	float		xyz[3];
} dcollisionVert_t;

typedef struct {
	int			checkStamp;
	float		origin[3];
	float		axis[3][3];
	float		length;
} dcollisionEdge_t;

typedef struct {
	float		plane[4];
	float		svec[4];
	float		tvec[4];
	int			verts[3];
	int			edges[3];
} dcollisionTri_t;

// collision border (CollisionBorder)
typedef struct {
	float		distEq[3];
	float		zBase;
	float		zSlope;
	float		start;
	float		length;
} dcollisionBorder_t;

typedef struct {
	unsigned short	checkStamp;
	unsigned char	triCount;
	unsigned char	borderCount;
	int				firstTri;
	int				firstBorder;
	int				nuinds;
	int				fuind;
} dcollisionPartition_t;

// collision AABB tree node (CollisionAabbTree)
typedef union {
	int			firstChildIndex;
	int			partitionIndex;
} CollisionAabbTreeIndex;

typedef struct {
	float		origin[3];
	float		halfSize[3];
	unsigned short	materialIndex;
	unsigned short	childCount;
	CollisionAabbTreeIndex	u;
} CollisionAabbTree;

typedef struct {
	vec3_t		xyz;
	float		st[2];
	float		lightmap[2];
	vec3_t		normal;
	byte		color[4];
} drawVert_t;

#ifdef __cplusplus
}
#endif

#endif
