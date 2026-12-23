/*
===========================================================================
cod2map (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/
#ifndef TRIS_LAYERED_H
#define TRIS_LAYERED_H

#include "../common/q_shared.h"
#include "materials.h"

struct LayeredMaterialRefPoint
{
	vec3_t xyz;
	vec3_t normal;
	LayeredMaterialRefPoint *next;
};

struct LayeredMaterialDesc
{
	char name[MAX_QPATH];
	short materialIndex;
	byte layerCount;
	byte normalMapCount;
	byte normalMapLayers[MTL_NORMAL_LAYER_LIMIT];
	const MaterialRaw *mtlRaw[MTL_LAYER_LIMIT];
	int useCount;
	float area;
	LayeredMaterialRefPoint *refPoints;
};

struct triVert_t
{
	vec3_t xyz;
	vec3_t snappedXyz;
	vec2_t st[MTL_LAYER_LIMIT];
	vec2_t lmap;
	vec3_t normal;
	byte color[4];
	vec3_t smoothedNormal;
	int smoothingGroup;
};

struct triRecord_t
{
	short visGroupIndex;
	unsigned short triGroupId;
	byte reflectionProbeIndex;
	byte lmapIndex;
	byte primaryLightIndex;
	byte castsSunShadow;
	bool hasPrimaryLightConflict;
	int layerIndex;
	LayeredMaterialDesc *lyrMtlDesc;
	int vertIndex[3];
	vec3_t texVecs[MTL_NORMAL_LAYER_LIMIT][2];
};

unsigned short LabelAdjacentTris( triRecord_t *const *triLists, const int *triCounts, int listCount, const int *indexMap );
void MergeLayeredTriRecords( triRecord_t *tris, int triCount, triVert_t *verts, const int *indexMap );

#endif
