/*
===========================================================================
cod2map (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/

#ifndef BRUSH_EDGES_H
#define BRUSH_EDGES_H

#include "q_shared.h"

struct adjacencyWinding_t
{
	int numsides;
	int sides[12];
};

struct SimplePlaneIntersection
{
	vec3_t xyz;
	int planeIndex[3];
};

void FreeAdjacencyWinding( adjacencyWinding_t *w );
adjacencyWinding_t *CopyAdjacencyWinding( const adjacencyWinding_t *w );
adjacencyWinding_t *BuildBrushdAdjacencyWindingForSide( const char *filename, const vec3_t sideNormal, int basePlaneIndex, const SimplePlaneIntersection *InPts, int InPtCount, adjacencyWinding_t *optionalOutWinding, int optionalOutWindingCount );

#endif
