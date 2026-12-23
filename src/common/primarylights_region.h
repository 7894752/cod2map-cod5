/*
===========================================================================
cod2map (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/
#ifndef PRIMARYLIGHTS_REGION_H
#define PRIMARYLIGHTS_REGION_H

struct drawsurf_s;

struct LightRegionSource
{
	int type;
	vec3_t origin;
	vec3_t dir;
	float radius;
	float cosHalfFov;
};

struct LightRegionHull
{
	float kdopMidPoint[9];
	float kdopHalfSize[9];
	unsigned int axisCount;
	DiskLightRegionAxis axis[1];
};

struct LightRegionFace
{
	vec4_t plane;
	vec3_t dir;
	float cosHalfFov;
	int singleSided;
	winding_t *w;
	drawsurf_s *ds;
	LightRegionFace *next;
};

void FreeLightRegionFaces( LightRegionFace *faces );
void AddLightRegionWinding( LightRegionFace **faces, LightRegionSource *light, winding_t *w, int singleSided, drawsurf_s *ds );
void AddLightRegionBoundaryFaces( LightRegionFace **faces, LightRegionSource *light );
unsigned int BuildLightRegionHulls( LightRegionFace **faces, LightRegionSource *light, unsigned int maxHulls, LightRegionHull **hulls );
unsigned int GetLightRegionHullPlaneCount( const LightRegionHull *hull );
void GetLightRegionHullPlane( const LightRegionHull *hull, unsigned int planeIndex, vec4_t plane );
unsigned int GetLightRegionHullWindings( const LightRegionHull *hull, winding_t **windings );

#endif
