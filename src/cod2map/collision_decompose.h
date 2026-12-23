/*
===========================================================================
cod2map (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/

#ifndef COLLISION_DECOMPOSE_H
#define COLLISION_DECOMPOSE_H

#include <queue>
#include "collision_mesh.h"

class ConvexCluster
{
public:
	CollisionMesh &m_mesh;
	int m_index;
	std::vector<const MeshTriangle *> m_tris;
	std::queue<const MeshTriangle *> m_queue;
	std::vector<Vec3> m_hullVerts;
	std::vector<unsigned int> m_vertexRemap;
	std::vector<unsigned int> m_hullIndices;
	std::vector<unsigned int> m_facePoints;
	Vec3 m_mins;
	Vec3 m_maxs;
	Vec3 m_maxSize;

	ConvexCluster( CollisionMesh &mesh, int index );
	ConvexCluster( const ConvexCluster &other )
		: m_mesh( other.m_mesh )
	{
		*this = other;
	}
	void operator=( const ConvexCluster &other )
	{
		m_mesh = other.m_mesh;
		m_index = other.m_index;
		m_mins = other.m_mins;
		m_maxs = other.m_maxs;
		m_maxSize = other.m_maxSize;
	}
	bool IsFlat() const;
	bool HasConvexNeighbor( const MeshTriangle *tri ) const;
	bool IsConcave( const MeshTriangle *tri ) const;
	void UnscaleHull();
	int BuildHull();
	bool IsHullInvalid() const;
	void Grow();
	void Finish();
};

int Decompose( std::vector<CollisionMesh> &meshes, int mode, std::vector<ConvexCluster> &clusters, const char *options, unsigned int maxTriangles );

#endif
