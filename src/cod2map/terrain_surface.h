/*
===========================================================================
cod2map (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/
#ifndef Q3MAP_TERRAIN_SURFACE_H
#define Q3MAP_TERRAIN_SURFACE_H

/* Intermediate terrain mesh, before conversion to a map draw surface. */
typedef struct terrainSurface_s {
	struct terrainSurface_s *next;
	MaterialRaw *shaderInfo;
	MaterialRaw *lightmapInfo;
	int contents;
	int toolFlags;
	int cullgroup;
	int lightmapPlaneNum;
	int numIndexes;
	unsigned short *indexes;
	int numVerts;
	drawVert_t *verts;
} terrainSurface_t;

#endif
