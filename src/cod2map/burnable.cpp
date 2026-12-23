#include "qbsp.h"
#include "tris.h"
#include "raster.h"
#include "materials.h"
#include "../src/universal/com_vector.h"
#include "../src/universal/surfaceflags.h"
#include <float.h>
#include <math.h>
#include <list>

extern const vec4_t colorLuminance = { 0.299f, 0.587f, 0.114f, 0.0f };

#define BURNABLE_SAMPLE_SIZE	24.0f
#define BURNABLE_CELL_SIZE		384.0f
#define BURNABLE_CELL_SAMPLES	16

typedef std::list<DiskBurnableCell *> BurnableCellList;

void ForEachTriSurf( void (*callback)( triSurf_t *surf, bool selected ), triSurf_t *selectedSurf );
void EvaluateTriVertexColor( const vec4_t colorVecs[4], const vec3_t xyz, byte color[4] );

extern bool g_noBurnableCells;	// map.cpp

void AddSurfToBurnableCell( const triSurf_t *surf, DiskBurnableCell *cell, RasterCallback callback )
{
	const winding_t *w;
	RasterVertex *verts;
	unsigned int ptIndex;

	if ( surf->props->plane[2] <= 0.0f )
		return;

	w = surf->w;
	verts = (RasterVertex *)_alloca( w->ptCount * sizeof( RasterVertex ) );
	for ( ptIndex = 0; ptIndex < w->ptCount; ptIndex++ )
	{
		byte color[4];

		verts[ptIndex].xy[0] = ceil( w->pts[ptIndex][0] / BURNABLE_SAMPLE_SIZE - cell->x * BURNABLE_CELL_SAMPLES );
		verts[ptIndex].xy[1] = ceil( w->pts[ptIndex][1] / BURNABLE_SAMPLE_SIZE - cell->y * BURNABLE_CELL_SAMPLES );
		Vec4SetFromVec3( verts[ptIndex].attrib[0], w->pts[ptIndex], 1.0f );
		EvaluateTriVertexColor( surf->props->colorVecs, w->pts[ptIndex], color );
		verts[ptIndex].attrib[1][2] = color[2];
		verts[ptIndex].attrib[1][1] = color[1];
		verts[ptIndex].attrib[1][0] = color[0];
		verts[ptIndex].attrib[1][3] = color[3];
	}
	RasterizeWinding( cell, 2, w->ptCount, verts, 0, 0, BURNABLE_CELL_SAMPLES, BURNABLE_CELL_SAMPLES, callback );
}

DiskBurnableCell *GetBurnableCell( int x, int y, bool create )
{
	DiskBurnableCell *cell;
	int cellIndex;
	int dataIndex;

	if ( g_noBurnableCells )
		return NULL;

	for ( cellIndex = 0; cellIndex < numBurnableCells; cellIndex++ )
	{
		cell = &burnableCells[0][cellIndex];
		if ( cell->x == x && cell->y == y )
			return cell;
	}

	if ( !create )
		return NULL;

	if ( numBurnableCells >= MAX_MAP_BURNABLECELLS * MAX_MAP_BURNABLECELLS )
		Error( "Too many burnable cells (MAX_MAP_BURNABLE_CELLS exceeded)\n" );

	cell = &burnableCells[0][numBurnableCells];
	numBurnableCells++;
	cell->x = x;
	cell->y = y;

	burnableCellDataCount++;
	burnableCellData = (DiskBurnableBlock *)realloc( burnableCellData, burnableCellDataCount * sizeof( DiskBurnableBlock ) );
	dataIndex = burnableCellDataCount - 1;
	memset( &burnableCellData[dataIndex], 0, sizeof( DiskBurnableBlock ) );
	cell->dataIndex = dataIndex;

	if ( cell->x < burnableHeader.minx )
		burnableHeader.minx = cell->x;
	if ( cell->y < burnableHeader.miny )
		burnableHeader.miny = cell->y;
	if ( cell->x > burnableHeader.maxx )
		burnableHeader.maxx = cell->x;
	if ( cell->y > burnableHeader.maxy )
		burnableHeader.maxy = cell->y;

	return cell;
}

void BurnableRasterCallback( void *context, int x, int y, const RasterVertex *pixel )
{
	DiskBurnableCell *cell = (DiskBurnableCell *)context;
	DiskBurnableBlock *block = &burnableCellData[cell->dataIndex];

	block->data[y * 2 + (x >> 3)].state |= 1 << (7 - x % 8);
}

static bool IsBurnableSurf( const triSurf_t *surf )
{
	const triSurfProps_t *props = surf->props;
	const triPropsLink_t *link;

	if ( (props->ds->mtlTex->info.surfaceFlags & SURF_TYPE_MASK) == SURF_TYPE_GRASS << SURF_TYPE_SHIFT )
		return true;

	for ( link = props->coalesceChain; link; link = link->next )
	{
		if ( (link->props->ds->mtlTex->info.surfaceFlags & SURF_TYPE_MASK) == SURF_TYPE_GRASS << SURF_TYPE_SHIFT )
			return true;
	}

	return false;
}

void CollectBurnableCells( const triSurf_t *surf, BurnableCellList &cells, bool create )
{
	const winding_t *w = surf->w;
	vec3_t mins, maxs;
	unsigned int ptIndex;
	int x, y, x0, x1, y1;
	DiskBurnableCell *cell;

	mins[0] = FLT_MAX;
	mins[1] = FLT_MAX;
	maxs[0] = -FLT_MAX;
	maxs[1] = -FLT_MAX;
	for ( ptIndex = 0; ptIndex < w->ptCount; ptIndex++ )
	{
		if ( mins[0] > w->pts[ptIndex][0] )
			mins[0] = w->pts[ptIndex][0];
		if ( maxs[0] < w->pts[ptIndex][0] )
			maxs[0] = w->pts[ptIndex][0];
		if ( mins[1] > w->pts[ptIndex][1] )
			mins[1] = w->pts[ptIndex][1];
		if ( maxs[1] < w->pts[ptIndex][1] )
			maxs[1] = w->pts[ptIndex][1];
	}

	x0 = (int)floor( mins[0] / BURNABLE_CELL_SIZE );
	x1 = (int)ceil( maxs[0] / BURNABLE_CELL_SIZE );
	y1 = (int)ceil( maxs[1] / BURNABLE_CELL_SIZE );
	for ( y = (int)floor( mins[1] / BURNABLE_CELL_SIZE ); y < y1; y++ )
	{
		for ( x = x0; x < x1; x++ )
		{
			cell = GetBurnableCell( x, y, create );
			if ( cell )
				cells.push_back( cell );
		}
	}
}

void AddSurfToBurnableCells( const triSurf_t *surf, const BurnableCellList &cells, RasterCallback callback )
{
	for ( BurnableCellList::const_iterator it = cells.begin(); it != cells.end(); it++ )
		AddSurfToBurnableCell( surf, *it, callback );
}

static void AddBurnableTriSurf( triSurf_t *surf, bool selected )
{
	if ( IsBurnableSurf( surf ) )
	{
		BurnableCellList cells;

		CollectBurnableCells( surf, cells, true );
		AddSurfToBurnableCells( surf, cells, BurnableRasterCallback );
	}
}

void ProcessGrassTriSurfs()
{
	ForEachTriSurf( AddBurnableTriSurf, NULL );
}

DiskBurnableCell *FindBurnableCellForData( int dataIndex )
{
	DiskBurnableCell *cell;
	int cellIndex;

	for ( cellIndex = 0; cellIndex < numBurnableCells; cellIndex++ )
	{
		cell = &burnableCells[0][cellIndex];
		if ( cell->dataIndex == dataIndex )
			return cell;
	}
	return NULL;
}

bool IsBurnableBlockEmpty( const DiskBurnableBlock *block )
{
	int sampleIndex;

	for ( sampleIndex = 0; sampleIndex < (int)ARRAY_COUNT( block->data ); sampleIndex++ )
	{
		if ( block->data[sampleIndex].state )
			return false;
	}
	return true;
}

void RemoveEmptyBurnableBlock( DiskBurnableCell *cell )
{
	DiskBurnableCell *lastCell;
	int dataIndex, dataCount, lastIndex;

	dataIndex = cell->dataIndex;
	if ( !IsBurnableBlockEmpty( &burnableCellData[dataIndex] ) )
		return;

	dataCount = burnableCellDataCount;
	if ( dataCount > 1 )
	{
		lastIndex = dataCount - 1;
		lastCell = FindBurnableCellForData( lastIndex );
		std::swap( cell->dataIndex, lastCell->dataIndex );
		std::swap( burnableCellData[dataIndex], burnableCellData[lastIndex] );
	}
	cell->dataIndex = -1;
	burnableCellDataCount--;
}

void CompactBurnableCells()
{
	int cellIndex;

	for ( cellIndex = 0; cellIndex < numBurnableCells; cellIndex++ )
		RemoveEmptyBurnableBlock( &burnableCells[0][cellIndex] );

	for ( cellIndex = 0; cellIndex < numBurnableCells; cellIndex++ )
	{
		if ( burnableCells[0][cellIndex].dataIndex == -1 )
		{
			burnableCells[0][cellIndex] = burnableCells[0][numBurnableCells - 1];
			numBurnableCells--;
			cellIndex--;
		}
	}
}
