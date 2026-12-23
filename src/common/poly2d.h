/*
===========================================================================
cod2map (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/
#ifndef POLY2D_H
#define POLY2D_H

#include "mathlib.h"

#define MAX_VERTS_PER_POLY 16384

typedef void (*AreaCallback)(float area, const vec2_t centroid, const vec2_t coords[], int vertCount, void *user, int areaIndex);

float AreaX2AndCentroidFor2dPoly(const vec2_t points[], int count, vec2_t centroid);
void Split2dPolyAlongAxis(const vec2_t coords[], int vertCount, int axis, float split,
		vec2_t coordsFront[], int *frontCountOut, vec2_t coordsBack[], int *backCountOut);
void ForEach2dArea(vec2_t buffers[][MAX_VERTS_PER_POLY + 4], int count, int columns, int rows,
		float startX, float startY, float stepX, float stepY, AreaCallback callback, void *user);

#endif
