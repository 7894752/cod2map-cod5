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

#include "../common/cmdlib.h"
#include "../common/mathlib.h"
#include "../common/scriplib.h"
#include "../common/polylib.h"
#include "../common/imagelib.h"
#include "../common/threads.h"
#include "../common/bspfile.h"
#include "../src/universal/com_math.h"
#include "shaders.h"
#include "materials.h"
#include "mesh.h"

const char *GetMapName( int mapName );

int I_stricmp( const char *s0, const char *s1 );	// universal/q_shared.cpp

#define	MAX_PATCH_SIZE	32

#define	LIGHTMAP_SIZE		512		// lightmap page width and height in luxels
#define	LIGHTMAP_NONE		31		// lightmapNum of a surface without a lightmap
#define REFLECTION_PROBE_INVALID 255

#define	CLIP_EPSILON		0.1
#define	PLANENUM_LEAF		-1

#define	HINT_PRIORITY		1000

typedef struct parseMesh_s {
	struct parseMesh_s	*next;
	mesh_t			mesh;
	MaterialRaw		*shaderInfo;
	MaterialRaw		*lightmapInfo;
	bool	isTerrain;
	int			contents;
	int			toolFlags;
	int			cullgroup;
	int			brushnum;
	int			entitynum;
	int	mapName;
	short	layerIndex;

	int	lightmapPlaneNum;
	struct parseMesh_s *groupChain;
} parseMesh_t;

typedef struct bspface_s {
	struct bspface_s	*next;
	int					planenum;
	qboolean			checked;
	winding_t			*w;
} bspface_t;

typedef struct plane_s {
	vec3_t	normal;
	vec_t	dist;
	int		type;
	qboolean	used;
	struct plane_s	*hash_chain;
} plane_t;

typedef struct side_s {
	int			planenum;

	float		vecs[2][4];		// texture coordinate mapping
	float		lightmapVecs[2][4];	// lightmap coordinate mapping

	winding_t	*winding;
	union {
		winding_t *visibleHull;	// convex hull of all visible fragments
		struct HullWindingNode *visibleFragments;
	};
	struct adjacencyWinding_t *adjacencyWinding;

	MaterialRaw			*shaderInfo;
	MaterialRaw			*lightmapInfo;	// lightmap material of the side

	int			contents;		// from shaderInfo
	int			surfaceFlags;	// from shaderInfo
	int			toolFlags;		// from shaderInfo | map side flags

	int			cullgroup;
	bool		bevel;			// don't ever use for bsp splitting, and don't bother
								// making windings for it

	bool		portalIgnored;		// unmatched or same-cell portal side
	int			cellOnPortalSide[2];	// assigned cell on each side of the portal
	struct bspbrush_s *portalBrush;	// owning brush for diagnostics
} side_t;

#define	MAX_BRUSH_SIDES		256

typedef struct bspbrush_s {
	struct bspbrush_s	*next;

	int			entitynum;			// editor numbering
	int			brushnum;			// editor numbering
	int	mapInfoIndex;		// map (or prefab) file the brush came from

	MaterialRaw			*contentShader;

	int			contents;
	bool		detail;
	bool		portal;				// a side has SURF_PORTAL
	bool		isOpaque;
	bool		noBspOutput;		// excluded from the BSP brush lump
	int			cullgroup;
	int			outputNumber;		// set when the brush is written to the file list
	short		layerIndex;			// Radiant layer of the brush

	int			portalareas[2];

	struct bspbrush_s	*original;	// chopped up brushes will reference the originals

	unsigned int	collisionSideCount;
	side_t		*collisionSides;

	vec3_t		mins, maxs;
	unsigned int	sideCount;
	side_t		sides[6];			// variably sized
} bspbrush_t;

struct surfaceLight_t
{
	int lightIndex;
	surfaceLight_t *next;
};

typedef struct drawsurf_s {
	MaterialRaw *mtlTex;
	MaterialRaw *lightmapInfo;
	int reflectionProbeIndex;
	int primaryLightIndex;
	int contents;
	int toolFlags;
	int cullgroup;
	int entitynum;
	int brushnum;
	int mapName;
	short layerIndex;
	int vertCount;
	drawVert_t *verts;
	int lightmapPlaneNum;
	unsigned char shadowFlags;
	bool isCoalesced;
	bool patch;
	bool triangleSoup;
	surfaceLight_t *surfaceLights;	// every non-sun primary light that reaches the surface
	union {
		struct {
			side_t *side;
		} brush;
		struct {
			int width, height;
			int subdivisions;
		} patch;
		struct {
			int indexCount;
			int *indexes;
		} triSoup;
	} u;
} mapDrawSurface_t;

typedef struct lightmapGroup_s {
	vec3_t		mins, maxs;
	mapDrawSurface_t	*firstSurf;
	struct lightmapGroup_s	*nextGroup;
	struct lightmapGroup_s	*prevGroup;
} lightmapGroup_t;

typedef struct drawSurfRef_s {
	struct drawSurfRef_s	*nextRef;
	int						outputNumber;
} drawSurfRef_t;

// Collision triangles and partitions
typedef struct collisionTri_s {
	int				partitionId;
	vec3_t			mins, maxs;
	mapDrawSurface_t	*ds;
	vec4_t			plane;
	vec4_t			svec;
	vec4_t			tvec;
	int				edgeIndices[3];
	unsigned int	hash;
	unsigned short	vertIndices[3];
	unsigned char	alpha;
} collisionTri_t;

typedef struct collisionPartition_s {
	vec3_t			mins, maxs;
	int				triCount;
	collisionTri_t	*tris;
	int				index;
} collisionPartition_t;

typedef struct collideBox_s {
	vec3_t			mins, maxs;
	collisionPartition_t	*partition;
	struct collideBox_s	*firstChild;
	struct collideBox_s	*nextSibling;
} collideBox_t;

typedef struct node_s {
	// both leafs and nodes
	int				planenum;	// -1 = leaf node
	struct node_s	*parent;
	vec3_t			mins, maxs;	// valid after portalization
	bspbrush_t		*volume;	// one for each leaf/node
	int				opaque;

	// nodes only
	side_t			*side;		// the side that created the node
	struct node_s	*children[2];
	int				tinyportals;
	vec3_t			referencepoint;
	int				pad;

	// leafs only
	int				cluster;	// for portalfile writing
	int				area;		// for areaportals
	bspbrush_t		*brushlist;	// fragments of all brushes in this leaf
	drawSurfRef_t	*collisionSurfReferences;	// emitted collision surface references
	collideBox_t	*collideBoxList;

	int				occupied;	// 1 or greater can reach entity
	entity_t		*occupant;	// for leak file testing
	int				cellnum;		// CELLNUM_UNKNOWN (-2) = unassigned, -1 = opaque; InitNodeCells_r

	struct portal_s	*portals;	// also on nodes during construction
} node_t;

#define	CELLNUM_SOLID		-1
#define	CELLNUM_UNKNOWN		-2

typedef struct portal_s {
	plane_t		plane;
	node_t		*onnode;		// NULL = outside box
	node_t		*nodes[2];		// [0] = front side of plane
	struct portal_s	*next[2];
	winding_t	*winding;

	side_t		*manualPortalFace;	// portal brush side assigned to this portal
	bspbrush_t	*manualPortalBrush;	// brush owning manualPortalFace
} portal_t;

typedef struct {
	node_t		*headnode;
	node_t		outside_node;
	vec3_t		mins, maxs;
} tree_t;

extern	int			entity_num;

extern	qboolean	noprune;
extern	qboolean	nodetail;
extern	qboolean	fulldetail;
extern	qboolean	nowater;
extern	qboolean	noCurveBrushes;
extern	qboolean	fakemap;
extern	qboolean	coplanar;
extern	qboolean	nofog;
extern	int	testExpand;
void SetCoronaCutoffs( void );
extern	qboolean	showseams;

extern	vec_t		microvolume;

extern	char		outbase[32];
extern	char		source[1024];

extern int		samplesize;			//sample size in units
extern int		novertexlighting;
extern int		nogridlighting;

//=============================================================================

// brush.c

int	CountBrushList (bspbrush_t *brushes);
bspbrush_t *AllocBrush (int numsides);
void FreeBrush (bspbrush_t *brushes);
void FreeBrushList (bspbrush_t *brushes);
bspbrush_t *CopyBrush (bspbrush_t *brush);
void DrawBrushList (bspbrush_t *brush);
void WriteBrushList (char *name, bspbrush_t *brush, qboolean onlyvis);
void PrintBrush (bspbrush_t *brush);
qboolean BoundBrush (bspbrush_t *brush);
qboolean CreateBrushWindings (bspbrush_t *brush);
bspbrush_t	*BrushFromBounds (vec3_t mins, vec3_t maxs);
vec_t BrushVolume (bspbrush_t *brush);
void WriteBspBrushMap (char *name, bspbrush_t *list);

void FilterDetailBrushesIntoTree( entity_t *e, tree_t *tree );
void FilterStructuralBrushesIntoTree( entity_t *e, tree_t *tree );

//=============================================================================

// map.c

extern	int			entitySourceBrushes;

// mapplanes[ num^1 ] will always be the mirror or mapplanes[ num ]
// nummapplanes will always be even
#define MAX_MAP_PLANES_COMPILE 0x50000
extern	plane_t		mapplanes[MAX_MAP_PLANES_COMPILE];
extern	int			nummapplanes;

extern	vec3_t		map_mins, map_maxs;

extern	char		mapIndexedShaders[MAX_MAP_BRUSHSIDES][MAX_QPATH];
extern	int			numMapIndexedShaders;

extern	entity_t	*mapent;

#define		MAX_BUILD_SIDES		300
extern	bspbrush_t	*buildBrush;

void 		LoadMapFile (char *filename);
int			FindFloatPlane (vec3_t normal, vec_t dist);
int			PlaneTypeForNormal (vec3_t normal);
bspbrush_t	*FinishBrush( void );
mapDrawSurface_t	*AllocDrawSurf( void );
mapDrawSurface_t *DrawSurfaceForSide( side_t *s, winding_t *w, int mapName, int entitynum, int brushnum, int lightmapPlaneNum, short layerIndex );

//=============================================================================

//=============================================================================

// draw.c

extern	vec3_t		draw_mins, draw_maxs;
extern	qboolean	drawflag;

void Draw_ClearWindow (void);
void DrawWinding (winding_t *w);

void GLS_BeginScene (void);
void GLS_Winding (winding_t *w, int code);
void GLS_EndScene (void);

//=============================================================================

// csg

bspbrush_t *MakeBspBrushList ( bspbrush_t *brushes,	vec3_t clipmins, vec3_t clipmaxs);

//=============================================================================

// brushbsp

#define	PSIDE_FRONT			1
#define	PSIDE_BACK			2
#define	PSIDE_BOTH			(PSIDE_FRONT|PSIDE_BACK)
#define	PSIDE_FACING		4

qboolean WindingIsTiny (winding_t *w);

void SplitBrush (bspbrush_t *brush, int planenum,
	bspbrush_t **front, bspbrush_t **back);

tree_t *AllocTree (void);
node_t *AllocNode (void);

tree_t *BrushBSP (bspbrush_t *brushlist, vec3_t mins, vec3_t maxs);

//=============================================================================

// portals.c

void MakeHeadnodePortals (tree_t *tree);
void MakeNodePortal (node_t *node);
void SplitNodePortals (node_t *node);

qboolean	Portal_Passable(portal_t *p);

qboolean FloodEntities (tree_t *tree);
void FillOutside (node_t *headnode);
void FloodAreas (tree_t *tree);
bspface_t *VisibleFaces(entity_t *e, tree_t *tree);
void FreePortal (portal_t *p);

void MakeTreePortals (tree_t *tree);

//=============================================================================

// glfile.c

void OutputWinding( winding_t *w, FILE *glview );
void WriteGLView( tree_t *tree, char *source );

//=============================================================================

// leakfile.c

void LeakFile( tree_t *tree );

//=============================================================================

// prtfile.c

void NumberClusters( tree_t *tree );
void WritePortalFile( tree_t *tree );

//=============================================================================

// writebsp.c

void SetModelNumbers (void);
void SetLightStyles (void);

int EmitShader( const char *shader, int surfaceFlags, int contents );
int EmitShader( const MaterialRaw *material, int contents );
void EmitPlanes( void );
int EmitDrawNode_r( node_t *node );

void BeginBSPFile (void);
void EndBSPFile (void);
void OptimizeTriangleSurfaces( void );

void FilterVisibleBrushSides( bspbrush_t *list, tree_t *tree );
void BeginBrushModel( void );
void EndBrushModel( node_t *headnode );
void BeginPhysicsModel( void );
void EndPhysicsModel( node_t *headnode );

//=============================================================================

// tree.c

void FreeTree (tree_t *tree);
void FreeTree_r (node_t *node);
void PrintTree_r (node_t *node, int depth);
void FreeTreePortals_r (node_t *node);

//=============================================================================

// patch.c

extern	int			numMapPatches;

qboolean	GuessMeshPlane( mesh_t *in, vec4_t plane );
int			ParseContentsFlags( const char **data_p );
int			ParseToolFlags( const char **data_p );
void		BeginMapParse( const char *filename );
void		EndMapParse( void );
extern	float		sampleScale;
mesh_t *SubdivideMesh( mesh_t in, float maxError, float minLength, int *originalWidths, int *originalHeights );
void PatchMapDrawSurfs( entity_t *e );

//=============================================================================

// lightmap.c

void AllocateLightmaps( entity_t *e );

//=============================================================================

// tjunction.c

void FixTJunctions( entity_t *e );

//=============================================================================

// fog.c

void FogDrawSurfs( void );

//=============================================================================

// facebsp.c

bspface_t	*BspFaceForPortal( portal_t *p );
bspface_t	*MakeStructuralBspFaceList( bspbrush_t *list );
bspface_t	*MakeVisibleBspFaceList( bspbrush_t *list );
tree_t *FaceBSP( bspface_t *list );

//=============================================================================

// misc_model.c

extern	int		c_triangleModels;
extern	int		c_triangleSurfaces;
extern	int		c_triangleVertexes;
extern	int		c_triangleIndexes;

void AddTriangleModels( tree_t *tree );

//=============================================================================

// surface.c

extern	mapDrawSurface_t	mapDrawSurfs[MAX_MAP_DRAW_SURFS];
extern	int			numMapDrawSurfs;

mapDrawSurface_t	*AllocDrawSurf( void );
void	MergeSides( entity_t *e, tree_t *tree );
void	SubdivideDrawSurfs( entity_t *e, tree_t *tree );
void	MakeDrawSurfaces( bspbrush_t *b );
void	ClipSidesIntoTree( entity_t *e, tree_t *tree );
void FilterDrawsurfsIntoTree( entity_t *e, tree_t *tree );

//==============================================================================

// brush_primit.c

#define BPRIMIT_UNDEFINED 0
#define BPRIMIT_OLDBRUSHES 1
#define BPRIMIT_NEWBRUSHES 2
extern	int	g_bBrushPrimit;

void ComputeAxisBase( vec3_t normal, vec3_t texX, vec3_t texY);

qboolean BrushContainsPoint( bspbrush_t *brush, const vec3_t point );

enum { TRIS_TYPE_LAYERED = 0, TRIS_TYPE_SIMPLE = 1 };
