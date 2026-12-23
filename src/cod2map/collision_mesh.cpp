#include "collision_mesh.h"
#include "../src/universal/assertive.h"

Vec3 g_nonManifoldEdgeCenter;
std::vector<Vec3> g_nonManifoldPoints;

MeshEdge::MeshEdge( Vec3 *v0, Vec3 *v1, MeshTriangle *t0, MeshTriangle *t1 )
{
	m_vert[0] = v0 < v1 ? v0 : v1;
	m_vert[1] = v0 < v1 ? v1 : v0;
	m_tri[0] = t0 < t1 ? t0 : t1;
	m_tri[1] = t0 < t1 ? t1 : t0;
	m_convex = true;
	m_length = Length( *v0 - *v1 );
}

bool MeshEdge::operator<( const MeshEdge &other ) const
{
	if ( m_vert[0] < other.m_vert[0] )
	{
		return true;
	}
	if ( m_vert[0] == other.m_vert[0] )
	{
		return m_vert[1] < other.m_vert[1];
	}
	return false;
}

bool MeshEdge::AddTriangle( MeshTriangle *tri )
{
	if ( m_tri[0] )
	{
		g_nonManifoldEdgeCenter = 0.5f * ( *m_vert[0] + *m_vert[1] );
		return false;
	}
	if ( m_tri[1] )
	{
		if ( m_tri[1] > tri )
		{
			m_tri[0] = tri;
		}
		else
		{
			m_tri[0] = m_tri[1];
			m_tri[1] = tri;
		}
	}
	else
	{
		m_tri[1] = tri;
	}
	return true;
}

void MeshEdge::RemoveTriangle( MeshTriangle *tri )
{
	if ( m_tri[0] == tri )
	{
		m_tri[0] = 0;
	}
	else if ( m_tri[1] == tri )
	{
		m_tri[1] = m_tri[0];
		m_tri[0] = 0;
	}
}

int MeshEdge::IsBoundary() const
{
	return !m_tri[0] || !m_tri[1];
}

void MeshEdge::UpdateConvex()
{
	m_convex = false;
	MeshTriangle *tri0 = m_tri[0];
	if ( tri0 == NULL )
	{
		return;
	}
	MeshTriangle *tri1 = m_tri[1];
	if ( tri1 == NULL )
	{
		return;
	}
	Vec3 *opposite0 = tri0->OppositeVertex( this );
	Vec3 *opposite1 = tri1->OppositeVertex( this );
	Vec3 delta;
	delta = *opposite1 - *opposite0;
	const float &length = Length( delta );
	float epsilon = length * 0.05f;
	if ( Dot( tri0->m_normal, delta ) > epsilon )
	{
		m_convex = true;
	}
	delta = -delta;
	if ( Dot( tri1->m_normal, delta ) > epsilon )
	{
		m_convex = true;
	}
}

MeshTriangle::MeshTriangle( Vec3 *v0, Vec3 *v1, Vec3 *v2, MeshEdge *e0, MeshEdge *e1, MeshEdge *e2, int index )
{
	m_flipped = false;
	m_normal = Cross( *v2 - *v0, *v1 - *v0 );
	float length = Length( m_normal );
	m_area = length * 0.5;
	m_normal /= length;
	m_center = *v0 + *v1 + *v2;
	m_center *= 1.0f / 3.0f;
	m_cluster = index;
	m_vert[0] = v0;
	m_vert[1] = v1;
	m_vert[2] = v2;
	m_edge[0] = e0;
	m_edge[1] = e1;
	m_edge[2] = e2;
	std::sort( m_vert, m_vert + 3 );
	std::sort( m_edge, m_edge + 3 );
	m_mins = VectorMin( *v0, VectorMin( *v1, *v2 ) );
	m_maxs = VectorMax( *v0, VectorMax( *v1, *v2 ) );

	Vec3 normal = Cross( *m_vert[2] - *m_vert[0], *m_vert[1] - *m_vert[0] );
	float inv = 1.0f / Length( normal );
	normal *= inv;
	if ( Dot( m_normal, normal ) < 0.0f )
	{
		m_flipped = true;
	}
}

bool MeshTriangle::operator<( const MeshTriangle &other ) const
{
	if ( m_vert[0] < other.m_vert[0] )
	{
		return true;
	}
	if ( m_vert[0] == other.m_vert[0] )
	{
		if ( m_vert[1] < other.m_vert[1] )
		{
			return true;
		}
		if ( m_vert[1] == other.m_vert[1] )
		{
			return m_vert[2] < other.m_vert[2];
		}
	}
	return false;
}

// Reconstruction (not original source).
void MeshTriangle::Validate() const
{
	assert( m_edge[0] && m_edge[1] && m_edge[2] );
}

Vec3 *MeshTriangle::OppositeVertex( const MeshEdge *edge ) const
{
	if ( m_vert[0] < edge->m_vert[0] )
	{
		return m_vert[0];
	}
	if ( m_vert[2] > edge->m_vert[1] )
	{
		return m_vert[2];
	}
	return m_vert[1];
}

MeshEdge *MeshTriangle::OppositeEdge( const Vec3 *vert ) const
{
	for ( int i = 0; i < 3; i++ )
	{
		MeshEdge *edge = m_edge[i];
		if ( edge->m_vert[0] != vert && edge->m_vert[1] != vert )
		{
			return edge;
		}
	}
	return 0;
}

int MeshTriangle::VertexIndex( const Vec3 *vert ) const
{
	if ( m_vert[0] == vert )
	{
		return 0;
	}
	if ( m_vert[1] == vert )
	{
		return 1;
	}
	return m_vert[2] == vert ? 2 : -1;
}

bool MeshTriangle::SetEdge( MeshEdge *edge )
{
	if ( m_edge[0] )
	{
		g_nonManifoldEdgeCenter = ( *m_vert[0] + *m_vert[1] + *m_vert[2] ) * 0.3333333f;
		return false;
	}
	m_edge[0] = edge;
	std::sort( m_edge, m_edge + 3 );
	return true;
}

bool MeshTriangle::HasSharedEdge( const MeshTriangle *other ) const
{
	for ( int i = 0; i < 3; i++ )
	{
		if ( m_edge[0] == other->m_edge[i] || m_edge[1] == other->m_edge[i] || m_edge[2] == other->m_edge[i] )
		{
			return true;
		}
	}
	return false;
}

int MeshTriangle::HasOpenEdge() const
{
	return m_edge[0]->IsBoundary() || m_edge[1]->IsBoundary() || m_edge[2]->IsBoundary();
}

bool CompareMinsX( const void *a, const void *b )
{
	return ( (const MeshTriangle *)a )->m_mins.x < ( (const MeshTriangle *)b )->m_mins.x;
}

bool CompareMinsY( const void *a, const void *b )
{
	return ( (const MeshTriangle *)a )->m_mins.y < ( (const MeshTriangle *)b )->m_mins.y;
}

bool CompareMaxsX( const void *a, const void *b )
{
	return ( (const MeshTriangle *)a )->m_maxs.x > ( (const MeshTriangle *)b )->m_maxs.x;
}

bool CompareMaxsY( const void *a, const void *b )
{
	return ( (const MeshTriangle *)a )->m_maxs.y > ( (const MeshTriangle *)b )->m_maxs.y;
}

float g_weldEpsilon = 1e-4f * 1e-4f;
static float g_scaleSize = 10.0f;

void CollisionMesh::WeldVertices( const std::vector<Vec3> &verts, const std::vector<unsigned int> &indices, std::set<Vec3, VectorLess> &unique, std::vector<unsigned int> &remap )
{
	unique.clear();
	remap.clear();
	for ( unsigned int i = 0; i < indices.size(); ++i )
	{
		unique.insert( verts[indices[i]] );
	}
	for ( unsigned int i = 0; i < indices.size(); ++i )
	{
		std::set<Vec3, VectorLess>::iterator it = unique.find( verts[indices[i]] );
		remap.push_back( std::distance( unique.begin(), it ) );
	}
}

void CollisionMesh::WeldVertices( const CollisionMesh *mesh, std::vector<Vec3> &verts, std::vector<unsigned int> &indices )
{
	verts.clear();
	indices.clear();

	std::vector<unsigned int> remap;
	int numVerts = mesh->m_verts.size();
	int numWelded = 0;
	std::map<int, int> vertMap;
	for ( int i = 0; i < numVerts; ++i )
	{
		Vec3 v = mesh->m_verts[i];
		int j;
		for ( j = 0; j < numWelded; ++j )
		{
			Vec3 other = verts[j];
			if ( LengthSq( v - other ) < g_weldEpsilon )
			{
				remap.push_back( j );
				break;
			}
		}
		if ( j == numWelded )
		{
			remap.push_back( numWelded++ );
			verts.push_back( v );
		}
	}

	indices.resize( remap.size() );
	std::copy( remap.begin(), remap.end(), indices.begin() );
}

void AddNonManifoldPoint( void )
{
	g_nonManifoldPoints.push_back( g_nonManifoldEdgeCenter );
}

void CollisionMesh::SortTriangles( std::vector<MeshTriangle *>::iterator first, std::vector<MeshTriangle *>::iterator last, int depth )
{
	while ( last - first >= 1 )
	{
		std::vector<MeshTriangle *>::iterator mid = first + ( ( last - first ) >> 1 );
		switch ( depth & 3 )
		{
		case 0:
			std::nth_element( first, mid, last, CompareMinsX );
			break;
		case 1:
			std::nth_element( first, mid, last, CompareMinsY );
			break;
		case 2:
			std::nth_element( first, mid, last, CompareMaxsX );
			break;
		case 3:
			std::nth_element( first, mid, last, CompareMaxsY );
			break;
		}
		SortTriangles( first, mid, depth + 1 );
		first = mid + 1;
		depth++;
	}
}

void CollisionMesh::ComputeBounds()
{
	m_mins = Vec3( FLT_MAX );
	m_maxs = Vec3( -FLT_MAX );

	for ( std::vector<Vec3>::iterator it = m_verts.begin(); it != m_verts.end(); ++it )
	{
		if ( it->x > m_maxs.x )
		{
			m_maxs.x = it->x;
		}
		if ( it->y > m_maxs.y )
		{
			m_maxs.y = it->y;
		}
		if ( it->z > m_maxs.z )
		{
			m_maxs.z = it->z;
		}
		if ( it->x < m_mins.x )
		{
			m_mins.x = it->x;
		}
		if ( it->y < m_mins.y )
		{
			m_mins.y = it->y;
		}
		if ( it->z < m_mins.z )
		{
			m_mins.z = it->z;
		}
	}
}

void CollisionMesh::ScaleToBounds( const Vec3 &mins, const Vec3 &maxs )
{
	if ( m_scaled )
	{
		return;
	}
	m_scaled = true;
	m_scaleMins = mins;
	m_scaleMaxs = maxs;

	Vec3 size = m_maxs - m_mins;
	for ( int i = 0; i < 3; ++i )
	{
		m_scale[i] = fabs( size[i] ) > 0.1 ? ( m_scaleMaxs[i] - m_scaleMins[i] ) / size[i] : 1.0f;
	}

	for ( std::vector<Vec3>::iterator it = m_verts.begin(); it != m_verts.end(); ++it )
	{
		it->x = ( it->x - m_mins.x ) * m_scale.x + m_scaleMins.x;
		it->y = ( it->y - m_mins.y ) * m_scale.y + m_scaleMins.y;
		it->z = ( it->z - m_mins.z ) * m_scale.z + m_scaleMins.z;
	}
}

void CollisionMesh::Unscale()
{
	if ( !m_scaled )
	{
		return;
	}
	m_scaled = false;

	for ( std::vector<Vec3>::iterator it = m_verts.begin(); it != m_verts.end(); ++it )
	{
		it->x = ( it->x - m_scaleMins.x ) / m_scale.x + m_mins.x;
		it->y = ( it->y - m_scaleMins.y ) / m_scale.y + m_mins.y;
		it->z = ( it->z - m_scaleMins.z ) / m_scale.z + m_mins.z;
	}
}

void CollisionMesh::Build( bool scale, const std::vector<unsigned int> *indices )
{
	ComputeBounds();
	if ( scale )
	{
		m_scaleSize = g_scaleSize;
		ScaleToBounds( Vec3( -m_scaleSize ), Vec3( m_scaleSize ) );
	}

	const std::vector<unsigned int> *indexSource = indices;
	std::vector<unsigned int> weldedIndices;
	if ( indexSource == NULL )
	{
		std::vector<Vec3> weldedVerts;
		g_welderTimer.Start();
		WeldVertices( this, weldedVerts, weldedIndices );
		indexSource = &weldedIndices;
		g_welderTimer.Stop();
		m_verts.resize( weldedVerts.size() );
		std::copy( weldedVerts.begin(), weldedVerts.end(), m_verts.begin() );
	}

	const std::vector<unsigned int> &triangleIndices = *indexSource;
	m_edges.clear();
	m_tris.clear();
	m_nonManifold = false;

	unsigned int numTriangles = triangleIndices.size() / 3;
	m_tris.resize( numTriangles );
	for ( unsigned int i = 0; i < numTriangles; ++i )
	{
		Vec3 *v0 = &m_verts[triangleIndices[3 * i]];
		Vec3 *v1 = &m_verts[triangleIndices[3 * i + 1]];
		Vec3 *v2 = &m_verts[triangleIndices[3 * i + 2]];
		MeshTriangle triangle( v0, v1, v2, NULL, NULL, NULL, -1 );
		m_tris[i] = triangle;
		MeshTriangle *tri = &m_tris[i];

		std::pair<std::set<MeshEdge>::iterator, bool> result[3];
		result[0] = m_edges.insert( MeshEdge( tri->m_vert[0], tri->m_vert[1], NULL, NULL ) );
		MeshEdge &edge0 = const_cast<MeshEdge &>( *result[0].first );
		if ( !( edge0.AddTriangle( tri ) && tri->SetEdge( &edge0 ) ) )
		{
			m_nonManifold = true;
			continue;
		}
		result[1] = m_edges.insert( MeshEdge( tri->m_vert[1], tri->m_vert[2], NULL, NULL ) );
		MeshEdge &edge1 = const_cast<MeshEdge &>( *result[1].first );
		if ( !( edge1.AddTriangle( tri ) && tri->SetEdge( &edge1 ) ) )
		{
			m_nonManifold = true;
			continue;
		}
		result[2] = m_edges.insert( MeshEdge( tri->m_vert[0], tri->m_vert[2], NULL, NULL ) );
		MeshEdge &edge2 = const_cast<MeshEdge &>( *result[2].first );
		if ( !( edge2.AddTriangle( tri ) && tri->SetEdge( &edge2 ) ) )
		{
			m_nonManifold = true;
		}
	}

	for ( std::set<MeshEdge>::iterator it = m_edges.begin(); it != m_edges.end(); ++it )
	{
		const_cast<MeshEdge &>( *it ).UpdateConvex();
	}

	m_sorted.resize( numTriangles );
	int index = 0;
	for ( std::vector<MeshTriangle>::iterator tri = m_tris.begin(); tri != m_tris.end(); ++tri, ++index )
	{
		m_sorted[index] = &*tri;
	}
	SortTriangles( m_sorted.begin(), m_sorted.end(), 0 );
}

