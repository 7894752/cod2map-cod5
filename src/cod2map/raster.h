#pragma once

#define MAX_RASTER_ROWS		8192
#define MAX_RASTER_BUFFERS	16
#define RASTER_ATTRIB_COUNT	4

struct RasterVertex
{
	float xy[2];
	vec4_t attrib[RASTER_ATTRIB_COUNT];
};

typedef void (*RasterCallback)( void *context, int x, int y, const RasterVertex *pixel );

void RasterizeWinding( void *context, int attribCount, int vertCount, const RasterVertex *verts,
	int minX, int minY, int maxX, int maxY, RasterCallback callback );
