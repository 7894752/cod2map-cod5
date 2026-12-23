#include "qbsp.h"
#include "tris.h"
#include "raster.h"
#include "materials.h"
#include "../src/universal/com_math.h"
#include "../src/universal/com_vector.h"
#include "../src/universal/surfaceflags.h"
#include <float.h>
#include <limits.h>
#include <math.h>
#include <string.h>
#include <algorithm>
#include <map>

#define WATER_SAMPLE_SIZE	25.0f
#define WATER_CELL_SIZE		400.0f
#define WATER_TILE_SIZE		16

void ForEachTriSurf( void (*callback)( triSurf_t *surf, bool selected ), triSurf_t *selectedSurf );
void EvaluateTriVertexColor( const vec4_t colorVecs[4], const vec3_t xyz, byte color[4] );

class WaterTileMap
{
public:
	DiskWaterCell *GetTile( int tileX, int tileY )
	{
		unsigned __int64 key = ( (unsigned __int64)tileY << 32 ) | ( (unsigned __int64)tileX & 0xFFFFFFFF );

		if ( m_tiles.find( key ) == m_tiles.end() )
		{
			DiskWaterCell *tile = new DiskWaterCell[WATER_TILE_SIZE * WATER_TILE_SIZE];
			m_tiles[key] = tile;

			for ( int y = 0; y < WATER_TILE_SIZE; y++ )
			{
				for ( int x = 0; x < WATER_TILE_SIZE; x++ )
				{
					tile[y * WATER_TILE_SIZE + x].waterheight = SHRT_MIN;
					tile[y * WATER_TILE_SIZE + x].flooroffset = CHAR_MIN;
					tile[y * WATER_TILE_SIZE + x].shoreDist = 0;
					tile[y * WATER_TILE_SIZE + x].color[0] = 255;
					tile[y * WATER_TILE_SIZE + x].color[1] = 255;
					tile[y * WATER_TILE_SIZE + x].color[2] = 255;
					tile[y * WATER_TILE_SIZE + x].color[3] = 255;
				}
			}
		}

		return m_tiles[key];
	}

	DiskWaterCell *GetSample( int x, int y );

private:
	std::map<unsigned __int64, DiskWaterCell *>	m_tiles;
};

struct ShoreCell
{
	int		dx, dy;
	int		distSq;
	float	depth;
	bool	visited;

	ShoreCell();

	void Compare( int x, int y, int offsetX, int offsetY );
};

int g_shoreHeight = 0;
int g_shoreWidth = 0;
ShoreCell *g_shoreCells = NULL;
static WaterTileMap s_waterTiles;

inline DiskWaterCell *WaterTileMap::GetSample( int x, int y )
{
	int localX = x & ( WATER_TILE_SIZE - 1 );
	int localY = y & ( WATER_TILE_SIZE - 1 );

	DiskWaterCell *tile = GetTile( ( x - localX ) >> 4, ( y - localY ) >> 4 );

	return &tile[localY * WATER_TILE_SIZE + localX];
}

static void RasterizeWaterSurf( const triSurf_t *surf, RasterCallback callback )
{
	const winding_t *w;
	RasterVertex *verts;
	unsigned int ptIndex;

	if ( numWaterCells <= 0 || surf->props->plane[2] <= 0.0f )
		return;

	w = surf->w;
	verts = (RasterVertex *)_alloca( w->ptCount * sizeof( RasterVertex ) );
	for ( ptIndex = 0; ptIndex < w->ptCount; ptIndex++ )
	{
		byte color[4];

		verts[ptIndex].xy[0] = ceil( w->pts[ptIndex][0] / WATER_SAMPLE_SIZE );
		verts[ptIndex].xy[1] = ceil( w->pts[ptIndex][1] / WATER_SAMPLE_SIZE );
		Vec4SetFromVec3( verts[ptIndex].attrib[0], w->pts[ptIndex], 1.0f );
		EvaluateTriVertexColor( surf->props->colorVecs, w->pts[ptIndex], color );
		verts[ptIndex].attrib[1][2] = color[2];
		verts[ptIndex].attrib[1][1] = color[1];
		verts[ptIndex].attrib[1][0] = color[0];
		verts[ptIndex].attrib[1][3] = color[3];
	}
	RasterizeWinding( NULL, 2, w->ptCount, verts, waterHeader.minx * WATER_TILE_SIZE, waterHeader.miny * WATER_TILE_SIZE,
		waterHeader.maxx * WATER_TILE_SIZE, waterHeader.maxy * WATER_TILE_SIZE, callback );
}

bool IsOceanTriSurf( const triSurf_t *surf )
{
	return !strcmp( Material_GetTechniqueSetName( surf->props->ds->mtlTex ), "water_dynamic" );
}

void SetOceanMaterial( const MaterialRaw *material )
{
	const char *name = Material_GetName( material );
	unsigned short materialIndex = EmitShader( name, material->info.surfaceFlags, CONTENTS_WATER );

	if ( waterHeader.materialIndex == 0xFFFF )
		waterHeader.materialIndex = materialIndex;
	else if ( materialIndex != waterHeader.materialIndex )
		Error( "ERROR: Only one ocean material allowed per level (%s vs. %s)\n", dshaders[waterHeader.materialIndex].material, name );
}

DiskWaterCell *GetWaterCell( int x, int y )
{
	if ( numWaterCells <= 0 )
		return NULL;

	return &waterCells[y * ( waterHeader.maxx - waterHeader.minx ) + x];
}

static int IsWaterCell( const DiskWaterCell *cell )
{
	return cell->flooroffset <= 0 && cell->waterheight != SHRT_MIN;
}

char IsWaterCellAt( int x, int y )
{
	DiskWaterCell *cell = GetWaterCell( x, y );

	if ( !cell )
		return false;

	return IsWaterCell( cell );
}

ShoreCell::ShoreCell()
{
	dx = dy = 0;
	distSq = 0x100000;
	depth = 0.0f;
	visited = false;
}

static ShoreCell *GetShoreCell( int x, int y )
{
	int col = x + 1;
	int row = y + 1;

	return &g_shoreCells[row * ( g_shoreWidth + 2 ) + col];
}

static void SetShoreCell( int x, int y, const ShoreCell &cell )
{
	int col = x + 1;
	int row = y + 1;

	g_shoreCells[row * ( g_shoreWidth + 2 ) + col] = cell;
}

void ShoreCell::Compare( int x, int y, int offsetX, int offsetY )
{
	const ShoreCell *other = GetShoreCell( x + offsetX, y + offsetY );
	int otherDistSq = other->distSq + 2 * ( other->dx * offsetX + other->dy * offsetY ) + offsetX * offsetX + offsetY * offsetY;

	if ( otherDistSq < distSq )
	{
		dx = other->dx + offsetX;
		dy = other->dy + offsetY;
		distSq = otherDistSq;
	}
}

static void SweepShoreDistances()
{
	for ( int y = 0; y < g_shoreHeight; y++ )
	{
		for ( int x = 0; x < g_shoreWidth; x++ )
		{
			ShoreCell cell = *GetShoreCell( x, y );
			cell.Compare( x, y, -1, 0 );
			cell.Compare( x, y, 0, -1 );
			cell.Compare( x, y, -1, -1 );
			cell.Compare( x, y, 1, -1 );
			SetShoreCell( x, y, cell );
		}

		for ( int x = g_shoreWidth - 1; x >= 0; x-- )
		{
			ShoreCell cell = *GetShoreCell( x, y );
			cell.Compare( x, y, 1, 0 );
			SetShoreCell( x, y, cell );
		}
	}

	for ( int y = g_shoreHeight - 1; y >= 0; y-- )
	{
		for ( int x = g_shoreWidth - 1; x >= 0; x-- )
		{
			ShoreCell cell = *GetShoreCell( x, y );
			cell.Compare( x, y, 1, 0 );
			cell.Compare( x, y, 0, 1 );
			cell.Compare( x, y, -1, 1 );
			cell.Compare( x, y, 1, 1 );
			SetShoreCell( x, y, cell );
		}

		for ( int x = 0; x < g_shoreWidth; x++ )
		{
			ShoreCell cell = *GetShoreCell( x, y );
			cell.Compare( x, y, -1, 0 );
			SetShoreCell( x, y, cell );
		}
	}

	for ( int y = 0; y < g_shoreHeight; y++ )
	{
		for ( int x = 0; x < g_shoreWidth; x++ )
		{
			DiskWaterCell *waterCell = GetWaterCell( x, y );
			ShoreCell cell = *GetShoreCell( x, y );

			waterCell->shoreDist = (byte)I_fclamp( sqrtf( (float)cell.distSq ), 0.0f, 255.0f );
		}
	}
}

void UpdateWaterBounds( const triSurf_t *surf )
{
	const winding_t *w = surf->w;
	vec3_t mins, maxs;
	unsigned int ptIndex;
	int x0, y0, x1, y1;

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

	x0 = (int)floor( mins[0] / WATER_CELL_SIZE );
	y0 = (int)floor( mins[1] / WATER_CELL_SIZE );
	x1 = (int)ceil( maxs[0] / WATER_CELL_SIZE );
	y1 = (int)ceil( maxs[1] / WATER_CELL_SIZE );

	waterHeader.minx = std::min( x0, waterHeader.minx );
	waterHeader.miny = std::min( y0, waterHeader.miny );
	waterHeader.maxx = std::max( x1, waterHeader.maxx );
	waterHeader.maxy = std::max( y1, waterHeader.maxy );

	numWaterCells = ( waterHeader.maxx - waterHeader.minx ) * ( waterHeader.maxy - waterHeader.miny );
}

static void ComputeShoreDistances()
{
	int x, y;

	if ( numWaterCells <= 0 )
		return;

	g_shoreWidth = waterHeader.maxx - waterHeader.minx;
	g_shoreHeight = waterHeader.maxy - waterHeader.miny;
	if ( g_shoreWidth <= 0 || g_shoreHeight <= 0 )
		return;

	g_shoreCells = new ShoreCell[( g_shoreHeight + 2 ) * ( g_shoreWidth + 2 )];

	for ( y = 0; y < g_shoreHeight; y++ )
	{
		for ( x = 0; x < g_shoreWidth; x++ )
		{
			ShoreCell cell = *GetShoreCell( x, y );
			if ( !IsWaterCellAt( x, y ) )
				cell.distSq = 0;
			SetShoreCell( x, y, cell );
		}
	}

	SweepShoreDistances();

	delete[] g_shoreCells;
	g_shoreCells = NULL;
}

static void WaterSurfaceCallback( void *context, int x, int y, const RasterVertex *pixel )
{
	DiskWaterCell *cell = s_waterTiles.GetSample( x, y );
	float height = pixel->attrib[0][2];

	if ( height < -32768.0f || height > 32767.0 )
		Error( "ERROR: Water is too high/low" );

	cell->waterheight = std::max( cell->waterheight, (short)height );
	cell->color[2] = (byte)pixel->attrib[1][2];
	cell->color[1] = (byte)pixel->attrib[1][1];
	cell->color[0] = (byte)pixel->attrib[1][0];
	cell->color[3] = (byte)pixel->attrib[1][3];
}

static void WaterFloorCallback( void *context, int x, int y, const RasterVertex *pixel )
{
	DiskWaterCell *cell = s_waterTiles.GetSample( x, y );
	float offset = I_fclamp( pixel->attrib[0][2] - cell->waterheight, -128.0f, 127.0f );

	cell->flooroffset = std::max( cell->flooroffset, (char)offset );
}

static void AddOceanTriSurf( triSurf_t *surf, bool selected )
{
	if ( IsOceanTriSurf( surf ) )
	{
		SetOceanMaterial( surf->props->ds->mtlTex );
		UpdateWaterBounds( surf );
		RasterizeWaterSurf( surf, WaterSurfaceCallback );
	}
}

static void AddWaterFloorTriSurf( triSurf_t *surf, bool selected )
{
	const mapDrawSurface_t *ds = surf->props->ds;
	int surfaceFlags = 0;

	if ( !ds->patch && !ds->triangleSoup )
		surfaceFlags = ds->u.brush.side->surfaceFlags;

	if ( strcmp( Material_GetTechniqueSetName( ds->mtlTex ), "water_dynamic" ) && ( ds->contents & CONTENTS_SOLID )
		&& ( surfaceFlags & SURF_TYPE_MASK ) != SURF_TYPE_WOOD << SURF_TYPE_SHIFT )
	{
		RasterizeWaterSurf( surf, WaterFloorCallback );
	}
}

void ProcessWaterTriSurfs()
{
	ForEachTriSurf( AddOceanTriSurf, NULL );
	ForEachTriSurf( AddWaterFloorTriSurf, NULL );
}

static void BuildWaterCells()
{
	int width = waterHeader.maxx - waterHeader.minx;
	int height = waterHeader.maxy - waterHeader.miny;
	int x, y, dx, dy, k;

	waterCells = (DiskWaterCell *)realloc( waterCells, height * width * sizeof( DiskWaterCell ) );

	for ( y = 0; y < height; y++ )
	{
		for ( x = 0; x < width; x++ )
		{
			int count = 0;
			float maxHeight = -FLT_MAX;
			float floorSum = 0.0f;
			float minShoreDist = FLT_MAX;
			vec4_t colorSum = { 0.0f, 0.0f, 0.0f, 0.0f };

			for ( dy = -WATER_TILE_SIZE / 2; dy < WATER_TILE_SIZE / 2; dy++ )
			{
				for ( dx = -WATER_TILE_SIZE / 2; dx < WATER_TILE_SIZE / 2; dx++ )
				{
					int sampleX = ( waterHeader.minx + x ) * WATER_TILE_SIZE + dx;
					int sampleY = ( waterHeader.miny + y ) * WATER_TILE_SIZE + dy;
					const DiskWaterCell *sample = s_waterTiles.GetSample( sampleX, sampleY );

					maxHeight = std::max( maxHeight, (float)sample->waterheight );
					minShoreDist = std::min( minShoreDist, (float)sample->shoreDist );
					floorSum += sample->flooroffset;

					if ( IsWaterCell( sample ) )
					{
						count++;
						colorSum[0] += sample->color[0];
						colorSum[1] += sample->color[1];
						colorSum[2] += sample->color[2];
						colorSum[3] += sample->color[3];
					}
				}
			}

			if ( count > 0 )
			{
				float scale = (float)count;

				colorSum[0] /= scale;
				colorSum[1] /= scale;
				colorSum[2] /= scale;
				colorSum[3] /= scale;
			}

			floorSum /= 256.0;

			for ( k = 0; k < 4; k++ )
				assert( colorSum[k] >= 0.0f && colorSum[k] <= 255.0f );

			DiskWaterCell *cell = &waterCells[y * width + x];

			cell->waterheight = (short)maxHeight;
			cell->flooroffset = (char)floorSum;
			cell->shoreDist = (byte)minShoreDist;
			for ( k = 0; k < 4; k++ )
				cell->color[k] = (byte)colorSum[k];
		}
	}
}

void FinishWaterCells()
{
	BuildWaterCells();
	ComputeShoreDistances();
}
