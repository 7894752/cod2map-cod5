#include "../src/universal/com_vector.h"
#include "raster.h"
#include <limits.h>
#include <math.h>
#include <algorithm>

static vec4_t s_rowMinValues[MAX_RASTER_BUFFERS][MAX_RASTER_ROWS];
static vec4_t s_rowMaxValues[MAX_RASTER_BUFFERS][MAX_RASTER_ROWS];

struct RasterInterpolant
{
	vec4_t *rowMin;
	vec4_t *rowMax;
	vec4_t value;
	vec4_t step;
	vec4_t edgeValue;
	vec4_t edgeStep;

	void Init( int index )
	{
		rowMin = s_rowMinValues[index];
		rowMax = s_rowMaxValues[index];
	}

	void StoreRowMin( int row )
	{
		Vec4Copy( edgeValue, rowMin[row] );
	}

	void StoreRowMax( int row )
	{
		Vec4Copy( edgeValue, rowMax[row] );
	}

	void StepSpan()
	{
		Vec4Add( value, step, value );
	}

	void StepEdge()
	{
		Vec4Add( edgeValue, edgeStep, edgeValue );
	}

	void SetupEdge( const vec4_t from, const vec4_t to, int count )
	{
		Vec4Copy( from, edgeValue );
		Vec4Sub( to, from, edgeStep );
		Vec4Scale( edgeStep, 1.0f / count, edgeStep );
	}

	void SetupSpan( int row, int count )
	{
		Vec4Copy( rowMin[row], value );
		Vec4Sub( rowMax[row], rowMin[row], step );
		Vec4Scale( step, 1.0f / count, step );
	}
};

/*
================
RasterizeWinding

Scan converts a convex winding over the integer grid, interpolating the vertex
attributes, and calls the callback for every covered cell inside the bounds.
================
*/
void RasterizeWinding( void *context, int attribCount, int vertCount, const RasterVertex *verts,
	int minX, int minY, int maxX, int maxY, RasterCallback callback )
{
	RasterInterpolant interp[RASTER_ATTRIB_COUNT];
	RasterVertex pixel;
	int rowMaxX[MAX_RASTER_ROWS];
	int rowMinX[MAX_RASTER_ROWS];
	int origin[2];
	int firstRow, lastRow;
	int rowCount, row;
	int attribIndex;

	firstRow = MAX_RASTER_ROWS;
	lastRow = 0;
	for ( attribIndex = 0; attribIndex < attribCount; attribIndex++ )
		interp[attribIndex].Init( attribIndex );

	origin[0] = INT_MAX;
	origin[1] = INT_MAX;
	for ( int vertIndex = 0; vertIndex < vertCount; vertIndex++ )
	{
		origin[0] = std::min( origin[0], (int)floorf( verts[vertIndex].xy[0] ) );
		origin[1] = std::min( origin[1], (int)floorf( verts[vertIndex].xy[1] ) );
	}

	rowCount = maxY - minY;
	if ( rowCount > 0 )
	{
		for ( row = 0; row < rowCount; row++ )
		{
			rowMinX[row] = INT_MAX;
			rowMaxX[row] = INT_MIN;
		}
	}

	for ( int vertIndex = 0; vertIndex < vertCount; vertIndex++ )
	{
		int v0 = vertIndex;
		int v1 = (vertIndex + 1) % vertCount;
		int count = (int)(verts[v1].xy[1] - verts[v0].xy[1]);
		if ( !count )
			continue;
		if ( count < 0 )
		{
			v0 = v1;
			count = -count;
			v1 = vertIndex;
		}
		float x = verts[v0].xy[0] - origin[0];
		int edgeRow = (int)verts[v0].xy[1] - origin[1];
		float dxdy = (verts[v1].xy[0] - verts[v0].xy[0]) / count;
		firstRow = std::min( firstRow, edgeRow );
		lastRow = std::max( lastRow, edgeRow );
		for ( attribIndex = 0; attribIndex < attribCount; attribIndex++ )
			interp[attribIndex].SetupEdge( verts[v0].attrib[attribIndex], verts[v1].attrib[attribIndex], count );
		while ( count-- )
		{
			if ( edgeRow + origin[1] >= minY && edgeRow + origin[1] < maxY )
			{
				int ix = (int)ceilf( x );
				if ( ix < rowMinX[edgeRow] )
				{
					rowMinX[edgeRow] = ix;
					for ( attribIndex = 0; attribIndex < attribCount; attribIndex++ )
						interp[attribIndex].StoreRowMin( edgeRow );
				}
				if ( ix > rowMaxX[edgeRow] )
				{
					rowMaxX[edgeRow] = ix;
					for ( attribIndex = 0; attribIndex < attribCount; attribIndex++ )
						interp[attribIndex].StoreRowMax( edgeRow );
				}
			}
			x += dxdy;
			edgeRow++;
			for ( attribIndex = 0; attribIndex < attribCount; attribIndex++ )
				interp[attribIndex].StepEdge();
		}
		firstRow = std::min( firstRow, edgeRow );
		lastRow = std::max( lastRow, edgeRow );
	}

	firstRow = std::max( firstRow, 0 );
	lastRow = std::min( lastRow, rowCount );
	for ( int spanRow = firstRow; spanRow < lastRow; spanRow++ )
	{
		int count = rowMaxX[spanRow] - rowMinX[spanRow];
		if ( count <= 0 )
			continue;
		for ( attribIndex = 0; attribIndex < attribCount; attribIndex++ )
			interp[attribIndex].SetupSpan( spanRow, count );
		for ( int column = rowMinX[spanRow]; column < rowMaxX[spanRow]; )
		{
			int y = spanRow + origin[1];
			int x = column + origin[0];
			pixel.xy[0] = (float)x;
			pixel.xy[1] = (float)y;
			for ( attribIndex = 0; attribIndex < attribCount; attribIndex++ )
				Vec4Copy( interp[attribIndex].value, pixel.attrib[attribIndex] );
			if ( x >= minX && x < maxX )
				callback( context, x, y, &pixel );
			column++;
			for ( attribIndex = 0; attribIndex < attribCount; attribIndex++ )
				interp[attribIndex].StepSpan();
		}
	}
}
