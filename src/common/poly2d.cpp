/*
===========================================================================
cod2map (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/
#include <string.h>
#include "cmdlib.h"
#include "poly2d.h"
#include "../src/universal/assertive.h"
#include "../src/universal/com_math.h"

/*
=============
SwapInt
=============
*/
static void SwapInt(int *a, int *b)
{
	int swap = *a;
	*a = *b;
	*b = swap;
}

/*
=============
AreaX2AndCentroidFor2dPoly
=============
*/
float AreaX2AndCentroidFor2dPoly(const vec2_t points[], int count, vec2_t centroid)
{
	int i = count - 1;
	double area = (double)points[0][0] * (points[i][1] - points[1][1]) + (double)points[i][0] * (points[i - 1][1] - points[0][1]);
	double moment[2];
	moment[0] = (double)points[0][1] * (points[1][0] - points[i][0]) * (points[1][0] + points[0][0] + points[i][0]) + (double)points[i][1] * (points[0][0] - points[i - 1][0]) * (points[0][0] + points[i][0] + points[i - 1][0]);
	moment[1] = (double)points[0][0] * (points[i][1] - points[1][1]) * (points[1][1] + points[0][1] + points[i][1]) + (double)points[i][0] * (points[i - 1][1] - points[0][1]) * (points[0][1] + points[i][1] + points[i - 1][1]);
	for (i = 1; i < count - 1; i++)
	{
		area += (double)points[i][0] * (points[i - 1][1] - points[i + 1][1]);
		moment[0] += (double)points[i][1] * (points[i + 1][0] - points[i - 1][0]) * (points[i + 1][0] + points[i][0] + points[i - 1][0]);
		moment[1] += (double)points[i][0] * (points[i - 1][1] - points[i + 1][1]) * (points[i + 1][1] + points[i][1] + points[i - 1][1]);
	}
	centroid[0] = moment[0] / (area * 3.0);
	centroid[1] = moment[1] / (area * 3.0);
	return (float)area;
}

/*
=============
Split2dPolyAlongAxis
=============
*/
void Split2dPolyAlongAxis(const vec2_t coords[], int vertCount, int axis, float split,
		vec2_t coordsFront[], int *frontCountOut, vec2_t coordsBack[], int *backCountOut)
{
	int i;
	int classes[MAX_VERTS_PER_POLY];
	int frontCount, backCount;
	float splitFrontLine, splitBackBound;
	vec2_t intersection;
	float fraction;

	assert(coords);
	assert(vertCount >= 3 && vertCount <= MAX_VERTS_PER_POLY);
	assert(axis == 0 || axis == 1);
	assert(coordsFront);
	assert(frontCountOut);
	assert(coordsBack);
	assert(backCountOut);
	assert(coords != coordsFront);
	assert(coords != coordsBack);
	assert(coordsFront != coordsBack);
	*frontCountOut = 0;
	*backCountOut = 0;
	frontCount = 0;
	backCount = 0;
	splitFrontLine = split + EQUAL_EPSILON;
	splitBackBound = split - EQUAL_EPSILON;
	for (i = 0; i < vertCount; i++)
	{
		classes[i] = SIDE_ON;
		if (coords[i][axis] > splitFrontLine)
		{
			classes[i] = SIDE_FRONT;
			frontCount++;
		}
		else if (coords[i][axis] < splitBackBound)
		{
			classes[i] = SIDE_BACK;
			backCount++;
		}
	}
	if (!backCount)
	{
		memcpy(coordsFront, coords, vertCount * sizeof(vec2_t));
		*frontCountOut = vertCount;
		return;
	}
	if (!frontCount)
	{
		memcpy(coordsBack, coords, vertCount * sizeof(vec2_t));
		*backCountOut = vertCount;
		return;
	}
	i = vertCount - 1;
	for (int j = 0; j < vertCount; i = j, j++)
	{
		if (classes[i] == SIDE_ON)
		{
			Vec2Copy(coords[i], coordsFront[*frontCountOut]);
			(*frontCountOut)++;
			Vec2Copy(coords[i], coordsBack[*backCountOut]);
			(*backCountOut)++;
			continue;
		}
		if (classes[i] == SIDE_FRONT)
		{
			Vec2Copy(coords[i], coordsFront[*frontCountOut]);
			(*frontCountOut)++;
		}
		else if (classes[i] == SIDE_BACK)
		{
			Vec2Copy(coords[i], coordsBack[*backCountOut]);
			(*backCountOut)++;
		}
		if (classes[j] == SIDE_ON || classes[j] == classes[i])
			continue;
		fraction = (coords[i][axis] - split) / (coords[i][axis] - coords[j][axis]);
		intersection[1 - axis] = coords[i][1 - axis] + fraction * (coords[j][1 - axis] - coords[i][1 - axis]);
		intersection[axis] = split;
		Vec2Copy(intersection, coordsFront[*frontCountOut]);
		(*frontCountOut)++;
		Vec2Copy(intersection, coordsBack[*backCountOut]);
		(*backCountOut)++;
	}
	if (*frontCountOut > MAX_VERTS_PER_POLY || *backCountOut > MAX_VERTS_PER_POLY)
		Error("MAX_VERTS_PER_POLY exceeded on 2d poly\n");
}

/*
=============
ForEach2dArea
=============
*/
void ForEach2dArea(vec2_t buffers[][MAX_VERTS_PER_POLY + 4], int count, int columns, int rows,
		float startX, float startY, float stepX, float stepY, AreaCallback callback, void *user)
{
	float minimumArea = 2.0f * EQUAL_EPSILON * EQUAL_EPSILON * stepX * stepY;
	float thinLimit = 0.5f * stepX * stepY;
	int remainBuf = 0, remainCount = count, stripBuf = 1, cellBuf = 2, spareBuf = 3;
	int ordinal = 0;
	float yCoord = startY;
	int row, stripCount, nextCount, cellX, cellCount, cornerIndex;
	float xLine, cellAreaX2;
	vec2_t cellCenter;
	for (row = 0; row < rows && remainCount; ++row)
	{
		if (row == rows - 1)
		{
			stripBuf = remainBuf;
			stripCount = remainCount;
		}
		else
		{
			yCoord += stepY;
			Split2dPolyAlongAxis(buffers[remainBuf], remainCount, 1, yCoord,
				buffers[spareBuf], &nextCount, buffers[stripBuf], &stripCount);
			SwapInt(&remainBuf, &spareBuf);
			remainCount = nextCount;
		}
		xLine = startX;
		for (cellX = 0; cellX < columns && stripCount; ++cellX)
		{
			if (cellX == columns - 1)
			{
				SwapInt(&stripBuf, &cellBuf);
				cellCount = stripCount;
			}
			else
			{
				xLine += stepX;
				Split2dPolyAlongAxis(buffers[stripBuf], stripCount, 0, xLine,
					buffers[spareBuf], &nextCount, buffers[cellBuf], &cellCount);
				SwapInt(&stripBuf, &spareBuf);
				stripCount = nextCount;
			}
			if (cellCount >= 3)
			{
				cellAreaX2 = fabs(AreaX2AndCentroidFor2dPoly(buffers[cellBuf], cellCount, cellCenter));
				if (cellAreaX2 < minimumArea)
					continue;
				if (cellAreaX2 < thinLimit)
				{
					Vec2Clear(cellCenter);
					for (cornerIndex = 0; cornerIndex < cellCount; ++cornerIndex)
						Vec2Add(cellCenter, buffers[cellBuf][cornerIndex], cellCenter);
					Vec2Scale(cellCenter, 1.0f / cellCount, cellCenter);
				}
				callback(cellAreaX2, cellCenter, buffers[cellBuf], cellCount, user, ordinal);
				++ordinal;
			}
		}
	}
}
