/*
===========================================================================
cod2map (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/
// tris.h: triangle surface records shared by tris.cpp and the tris_*.cpp files.

#ifndef __TRIS_H__
#define __TRIS_H__

#include "fixedpoint.h"

#define	MAX_POINTS_ON_CONCAVE_WINDING	16384

enum
{
	TRIS_TRANSIENT_NONE,
	TRIS_TRANSIENT_WORIG,
	TRIS_TRANSIENT_MERGE_CHECK_COUNT,
	TRIS_TRANSIENT_COALESCE,
	TRIS_TRANSIENT_LMAP = 4
};

struct triVerts_t
{
	winding_t			*w;
	void				*auxData;
};

struct triSurfProps_t;

struct triPropsLink_t
{
	triSurfProps_t		*props;
	triPropsLink_t		*next;
};

struct triSurfProps_t
{
	mapDrawSurface_t	*ds;
	int					lyrMtlDescIndex;
	int					lmapIndex;
	float				texVecs[2][4];
	float				lmapVecs[2][4];
	float				colorVecs[4][4];
	float				gridSize;
	byte				noDraw;
	byte				twoSided;
	vec4_t				plane;
	triPropsLink_t		*coalesceChain;
	triSurfProps_t		*next;
};

struct intWinding_t
{
	int					ptCount;
	int					pts[4];			// variable sized
};

struct triSurfLmap_t;

struct triSurf_t
{
	winding_t			*w;
	FixedWinding		*fw;
	triSurfProps_t		*props;
	union
	{
		struct
		{
			vec3_t mins;
			vec3_t maxs;
		};
		FixedBounds fixedBounds;
	};
	union
	{
		winding_t		*wOrig;
		triSurfLmap_t	*lmap;
		int				checkCount;
		struct
		{
			unsigned short checkCount;
			bool alreadyVisited;
		} coalesce;
	} transient;
	triSurf_t			*visGroupPrev;
	triSurf_t			*visGroupNext;
	triSurf_t			*gridTreePrev;
	triSurf_t			*gridTreeNext;
	int					holeCount;
	winding_t			**holes;
};

void LinkTriSurfIntoGridTree( triSurf_t *surf );
void UnlinkTriSurfFromGridTree( triSurf_t *surf );
void ForEachTriSurfInBounds( const vec3_t mins, const vec3_t maxs, void (*callback)( triSurf_t *surf ) );
int CountTriSurfsInBounds( const vec3_t mins, const vec3_t maxs, int maxCount );
void BuildGridTree( const vec3_t mins, const vec3_t maxs );

void LinkDrawTriSurfListIntoGridTree( triSurf_t *list );
void SetTJuncEpsilon( float epsilon );
void SetTJuncUseGrid( bool useGrid );
void SetTJuncAuxElemSize( int auxElemSize );
void FixTJunctionsInBounds( const vec3_t mins, const vec3_t maxs );

void FreeTriVerts( triVerts_t *verts );
triSurf_t *AllocTriSurf( winding_t *w, triSurfProps_t *props );
triSurf_t *CopyTriSurf( const triSurf_t *surf );
void UnlinkTriSurf( triSurf_t *surf, triSurf_t **listHead );
void FreeTriSurf( triSurf_t *surf );
bool TriSurfPropsMatch( const triSurfProps_t *props0, const triSurfProps_t *props1, const winding_t *w );
bool TriSurfPropsMatch( const triSurfProps_t *props0, const triSurfProps_t *props1, const FixedWinding *fw );
triSurf_t *InsertTriSurfAfter( FixedWinding *fw, triSurfProps_t *props, triSurf_t *prev );
void ClipTriVertsEpsilon( const triVerts_t *in, int auxElemSize, const vec3_t normal, float dist, float epsilon, triVerts_t *front, triVerts_t *back );
extern void (*lerpAuxDataCallback)( const void *auxData0, const void *auxData1, double lerp, void *auxDataOut );

void CoalesceTriSurfs( triSurf_t **listHead );

int ChooseSplitAxes( const vec3_t mins, const vec3_t maxs, int axes[3] );

int FindSharedIntWindingRun( const intWinding_t *w0, const intWinding_t *w1, int *start0, int *start1 );
void RemoveIntWindingRun( intWinding_t *w0, int start, int dupCount );
intWinding_t *MergeIntWindings( intWinding_t *w0, intWinding_t *w1, int surfIndex0, int surfIndex1, int start0, int start1, int dupCount );
void FreeIntWinding( intWinding_t *w );

inline bool AuxDataOverlaps( int auxElemSize, const void *from, int fromIndex, const void *to, int toIndex, int copyCount );

inline void CopyAuxData( int auxElemSize, const void *from, int fromIndex, int copyCount, void *to, int toIndex )
{
	assert( !AuxDataOverlaps( auxElemSize, from, fromIndex, to, toIndex, copyCount ) );
	memcpy( (byte *)to + toIndex * auxElemSize, (const byte *)from + fromIndex * auxElemSize, copyCount * auxElemSize );
}

bool TesselateTriSurf( triSurf_t *surf, int visGroupIndex, void (*emitTri)( const winding_t *w, const winding_t *wOrig, const triSurfProps_t *props, int i0, int i1, int i2, int visGroupIndex ) );
void TesselationError( const triSurf_t *surf );
int *MergeCloseVerts( const float *baseVert, int coordCount, unsigned int vertStride, int vertCount, float epsilon );
void FreeMergedVerts( int *vertRemap );

struct ConcaveTriSurfPolicy
{
	static int KeepFragments( triSurf_t **, intWinding_t **, int surfCount, triSurf_t *, intWinding_t * )
	{
		return surfCount;
	}
	static bool SurfsMergeable( const triSurf_t *surf0, const triSurf_t *surf1 );
	static bool CanMergeWindings( const triSurf_t *surf0, const triSurf_t *surf1, const intWinding_t *w0, const intWinding_t *w1, int, int, int );
};

#endif
