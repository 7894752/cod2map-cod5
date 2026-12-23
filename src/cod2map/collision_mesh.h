#ifndef COLLISION_MESH_H
#define COLLISION_MESH_H

#include <windows.h>
#include <mmsystem.h>
#include <math.h>
#include <float.h>
#include <stdlib.h>
#include <vector>
#include <set>
#include <map>
#include <deque>
#include <algorithm>

#include "timer.h"

extern Timer g_validationTimer;
extern Timer g_hullTimer;
extern Timer g_intersectTriTimer;
extern Timer g_hullNormalTimer;
extern Timer g_welderTimer;

class Vec3
{
public:
	float x;
	float y;
	float z;

	Vec3()
	{
	}
	Vec3( float nx, float ny, float nz );
	Vec3( float s );
	Vec3( const float *v );

	Vec3 &operator=( const Vec3 &other )
	{
		x = other.x;
		y = other.y;
		z = other.z;
		return *this;
	}

	Vec3 &operator+=( const Vec3 &v );
	Vec3 &operator*=( float s );
	Vec3 &operator/=( float s );
	Vec3 operator-() const;
	float &operator[]( int i );
	const float &operator[]( int i ) const;
};

inline Vec3::Vec3( float nx, float ny, float nz )
{
	x = nx;
	y = ny;
	z = nz;
}

inline Vec3::Vec3( float s )
{
	x = y = z = s;
}

inline Vec3::Vec3( const float *v )
{
	x = v[0];
	y = v[1];
	z = v[2];
}

inline Vec3 &Vec3::operator+=( const Vec3 &v )
{
	x += v.x;
	y += v.y;
	z += v.z;
	return *this;
}

inline Vec3 &Vec3::operator*=( float s )
{
	x *= s;
	y *= s;
	z *= s;
	return *this;
}

inline Vec3 &Vec3::operator/=( float s )
{
	float inv = 1.0f / s;
	x *= inv;
	y *= inv;
	z *= inv;
	return *this;
}

inline Vec3 Vec3::operator-() const
{
	return Vec3( -x, -y, -z );
}

inline float &Vec3::operator[]( int i )
{
	return ( &x )[i];
}

inline const float &Vec3::operator[]( int i ) const
{
	return ( &x )[i];
}

inline Vec3 operator+( const Vec3 &a, const Vec3 &b )
{
	return Vec3( a.x + b.x, a.y + b.y, a.z + b.z );
}

__forceinline Vec3 operator-( const Vec3 &a, const Vec3 &b )
{
	return Vec3( a.x - b.x, a.y - b.y, a.z - b.z );
}

__forceinline Vec3 operator*( const Vec3 &v, float s )
{
	float x = v.x * s;
	float y = v.y * s;
	float z = v.z * s;
	Vec3 result;
	result.x = x;
	result.y = y;
	result.z = z;
	return result;
}

inline Vec3 operator*( float s, const Vec3 &v )
{
	float x = s * v.x;
	float y = s * v.y;
	float z = s * v.z;
	Vec3 result;
	result.x = x;
	result.y = y;
	result.z = z;
	return result;
}

__forceinline float Dot( const Vec3 &a, const Vec3 &b )
{
	return a.x * b.x + a.y * b.y + a.z * b.z;
}

__forceinline Vec3 Cross( const Vec3 &a, const Vec3 &b )
{
	float x = a[1] * b[2] - a[2] * b[1];
	float y = a[2] * b[0] - a[0] * b[2];
	float z = a[0] * b[1] - a[1] * b[0];
	return Vec3( x, y, z );
}

__forceinline float LengthSq( const Vec3 &v )
{
	return v.x * v.x + v.y * v.y + v.z * v.z;
}

__forceinline float Length( const Vec3 &v )
{
	return sqrtf( LengthSq( v ) );
}

__forceinline Vec3 VectorMin( const Vec3 &a, const Vec3 &b )
{
	Vec3 result( a.x < b.x ? a.x : b.x, a.y < b.y ? a.y : b.y, a.z < b.z ? a.z : b.z );
	return result;
}

__forceinline Vec3 VectorMax( const Vec3 &a, const Vec3 &b )
{
	Vec3 result( a.x > b.x ? a.x : b.x, a.y > b.y ? a.y : b.y, a.z > b.z ? a.z : b.z );
	return result;
}

struct VectorLess
{
	bool operator()( const Vec3 &a, const Vec3 &b ) const;
};

inline bool VectorLess::operator()( const Vec3 &a, const Vec3 &b ) const
{
	if ( a.x < b.x )
	{
		return true;
	}
	if ( a.x == b.x )
	{
		if ( a.y < b.y )
		{
			return true;
		}
		if ( a.y == b.y )
		{
			return a.z < b.z;
		}
	}
	return false;
}

class MeshTriangle;

extern Vec3 g_nonManifoldEdgeCenter;

class MeshEdge
{
public:
	Vec3 *m_vert[2];
	MeshTriangle *m_tri[2];
	bool m_convex;
	float m_length;
	int m_index;

	MeshEdge( Vec3 *v0, Vec3 *v1, MeshTriangle *t0, MeshTriangle *t1 );
	bool operator<( const MeshEdge &other ) const;
	bool AddTriangle( MeshTriangle *tri );
	void RemoveTriangle( MeshTriangle *tri );
	int IsBoundary() const;
	void UpdateConvex();
};

class MeshTriangle
{
public:
	MeshEdge *m_edge[3];
	Vec3 *m_vert[3];
	Vec3 m_center;
	Vec3 m_normal;
	int m_cluster;
	float m_area;
	bool m_flipped;
	float m_dist;
	Vec3 m_mins;
	Vec3 m_maxs;

	MeshTriangle()
	{
	}
	MeshTriangle( Vec3 *v0, Vec3 *v1, Vec3 *v2, MeshEdge *e0, MeshEdge *e1, MeshEdge *e2, int index );

	bool operator<( const MeshTriangle &other ) const;
	Vec3 *OppositeVertex( const MeshEdge *edge ) const;
	MeshEdge *OppositeEdge( const Vec3 *vert ) const;
	int VertexIndex( const Vec3 *vert ) const;
	bool HasSharedEdge( const MeshTriangle *other ) const;
	bool SetEdge( MeshEdge *edge );
	int HasOpenEdge() const;
	void Validate() const;
};

struct MeshKey
{
	int contents;
	int surfaceFlags;

	MeshKey()
		: contents( -1 ), surfaceFlags( -1 )
	{
	}
};

class CollisionMesh
{
public:
	CollisionMesh()
	{
		m_scaled = false;
	}
	void ComputeBounds();
	void ScaleToBounds( const Vec3 &mins, const Vec3 &maxs );
	void Unscale();
	void WeldVertices( const CollisionMesh *mesh, std::vector<Vec3> &verts, std::vector<unsigned int> &indices );
	void WeldVertices( const std::vector<Vec3> &verts, const std::vector<unsigned int> &indices, std::set<Vec3, VectorLess> &unique, std::vector<unsigned int> &remap );
	void SortTriangles( std::vector<MeshTriangle *>::iterator first, std::vector<MeshTriangle *>::iterator last, int depth );
	template<int AXIS>
	int IsBelowMins( const Vec3 &mins, const Vec3 &maxs, const MeshTriangle *tri );
	template<int AXIS>
	int IsAboveMaxs( const Vec3 &mins, const Vec3 &maxs, const MeshTriangle *tri );
	bool TriangleOverlaps( const Vec3 &mins, const Vec3 &maxs, const MeshTriangle *tri );
	template<class Iterator>
	void QueryMinsX( std::vector<unsigned int> &indices, const Vec3 &mins, const Vec3 &maxs, Iterator first, Iterator last );
	template<class Iterator>
	void QueryMinsY( std::vector<unsigned int> &indices, const Vec3 &mins, const Vec3 &maxs, Iterator first, Iterator last );
	template<class Iterator>
	void QueryMaxsX( std::vector<unsigned int> &indices, const Vec3 &mins, const Vec3 &maxs, Iterator first, Iterator last );
	template<class Iterator>
	void QueryMaxsY( std::vector<unsigned int> &indices, const Vec3 &mins, const Vec3 &maxs, Iterator first, Iterator last );
	void QueryTriangles( std::vector<unsigned int> &indices, const Vec3 &mins, const Vec3 &maxs );
	void Build( bool scale, const std::vector<unsigned int> *indices );

	std::vector<Vec3> m_verts;
	std::set<MeshEdge> m_edges;
	std::vector<MeshTriangle> m_tris;
	std::vector<MeshTriangle *> m_sorted;
	MeshKey m_key;
	bool m_scaled;
	float m_scaleSize;
	Vec3 m_scaleMins;
	Vec3 m_scaleMaxs;
	Vec3 m_mins;
	Vec3 m_maxs;
	Vec3 m_scale;
	bool m_hasCenter;
	Vec3 m_center;
	bool m_nonManifold;
};

template<int AXIS>
inline int CollisionMesh::IsBelowMins( const Vec3 &mins, const Vec3 &maxs, const MeshTriangle *tri )
{
	return tri->m_mins[AXIS] > maxs[AXIS];
}

template<int AXIS>
inline int CollisionMesh::IsAboveMaxs( const Vec3 &mins, const Vec3 &maxs, const MeshTriangle *tri )
{
	return tri->m_maxs[AXIS] < mins[AXIS];
}

template<class Iterator>
inline void CollisionMesh::QueryMinsX( std::vector<unsigned int> &indices, const Vec3 &mins, const Vec3 &maxs, Iterator first, Iterator last )
{
	if ( first < last )
	{
		Iterator mid = first + ( ( last - first ) >> 1 );
		if ( !IsBelowMins<0>( mins, maxs, *mid ) )
		{
			MeshTriangle *tri = *mid;
			if ( TriangleOverlaps( mins, maxs, tri ) )
			{
				indices.push_back( mid - m_sorted.begin() );
			}
			QueryMinsY( indices, mins, maxs, mid + 1, last );
		}
		QueryMinsY( indices, mins, maxs, first, mid );
	}
}

template<class Iterator>
inline void CollisionMesh::QueryMinsY( std::vector<unsigned int> &indices, const Vec3 &mins, const Vec3 &maxs, Iterator first, Iterator last )
{
	if ( first < last )
	{
		Iterator mid = first + ( ( last - first ) >> 1 );
		if ( !IsBelowMins<1>( mins, maxs, *mid ) )
		{
			MeshTriangle *tri = *mid;
			if ( TriangleOverlaps( mins, maxs, tri ) )
			{
				indices.push_back( mid - m_sorted.begin() );
			}
			QueryMaxsX( indices, mins, maxs, mid + 1, last );
		}
		QueryMaxsX( indices, mins, maxs, first, mid );
	}
}

template<class Iterator>
inline void CollisionMesh::QueryMaxsX( std::vector<unsigned int> &indices, const Vec3 &mins, const Vec3 &maxs, Iterator first, Iterator last )
{
	if ( first < last )
	{
		Iterator mid = first + ( ( last - first ) >> 1 );
		if ( !IsAboveMaxs<0>( mins, maxs, *mid ) )
		{
			MeshTriangle *tri = *mid;
			if ( TriangleOverlaps( mins, maxs, tri ) )
			{
				indices.push_back( mid - m_sorted.begin() );
			}
			QueryMaxsY( indices, mins, maxs, mid + 1, last );
		}
		QueryMaxsY( indices, mins, maxs, first, mid );
	}
}

template<class Iterator>
inline void CollisionMesh::QueryMaxsY( std::vector<unsigned int> &indices, const Vec3 &mins, const Vec3 &maxs, Iterator first, Iterator last )
{
	if ( first < last )
	{
		Iterator mid = first + ( ( last - first ) >> 1 );
		if ( !IsAboveMaxs<1>( mins, maxs, *mid ) )
		{
			MeshTriangle *tri = *mid;
			if ( TriangleOverlaps( mins, maxs, tri ) )
			{
				indices.push_back( mid - m_sorted.begin() );
			}
			QueryMinsX( indices, mins, maxs, mid + 1, last );
		}
		QueryMinsX( indices, mins, maxs, first, mid );
	}
}

inline void CollisionMesh::QueryTriangles( std::vector<unsigned int> &indices, const Vec3 &mins, const Vec3 &maxs )
{
	const std::vector<MeshTriangle *> &sorted = m_sorted;
	QueryMinsX( indices, mins, maxs, sorted.begin(), sorted.end() );
}

bool TrianglesIntersect( const Vec3 &a0, const Vec3 &a1, const Vec3 &a2, const Vec3 &normalA, const Vec3 &b0, const Vec3 &b1, const Vec3 &b2, const Vec3 &normalB );

#endif
