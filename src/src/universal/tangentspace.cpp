/*
===========================================================================
cod2map (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/

#include "com_math.h"
#include "../../common/mathlib.h"
#include "assertive.h"
#include "tangentspace.h"

#include <math.h>

static float *TangentSpace_Vertex( float *base, int stride, int index );
void TangentSpace_TriangleTangents( const float *xyz0, const float *xyz1, const float *xyz2, const float *st0, const float *st1, const float *st2, vec3_t tangent, vec3_t binormal );
static void TangentSpace_CalcTriangleTangents( const TangentSpaceSources *sources, int i0, int i1, int i2, vec3_t tangent, vec3_t binormal );
static void TangentSpace_AddWeighted( float weight, const vec3_t dir, float *base, int stride, int index );
static float TangentSpace_AngleBetween( const vec3_t a, const vec3_t b );
static void TangentSpace_CornerAngles( const TangentSpaceSources *sources, int i0, int i1, int i2, vec3_t angles );
void CalculateTangentSpace( const TangentSpaceSources *sources, int vertCount, const unsigned short *indices, int indexCount );

static float *TangentSpace_Vertex( float *base, int stride, int index )
{
	return (float *)( (char *)base + index * stride );
}

static void TangentSpace_AddWeighted( float weight, const vec3_t dir, float *base, int stride, int index )
{
	float *v;

	v = TangentSpace_Vertex( base, stride, index );
	Vec3Mad( v, weight, dir, v );
}

void TangentSpace_TriangleTangents( const float *xyz0, const float *xyz1, const float *xyz2, const float *st0,
	const float *st1, const float *st2, vec3_t tangent, vec3_t binormal )
{
	float ds1, dt1, ds2, dt2;
	float dx1, dx2, dy1, dy2, dz1, dz2;

	ds1 = st1[0] - st0[0];
	ds2 = st2[0] - st0[0];
	dt1 = st1[1] - st0[1];
	dt2 = st2[1] - st0[1];
	if ( ds1 * dt2 < ds2 * dt1 )
	{
		dx1 = xyz1[0] - xyz0[0];
		dx2 = xyz2[0] - xyz0[0];
		tangent[0] = dx2 * dt1 - dx1 * dt2;
		binormal[0] = dx1 * ds2 - dx2 * ds1;
		dy1 = xyz1[1] - xyz0[1];
		dy2 = xyz2[1] - xyz0[1];
		tangent[1] = dy2 * dt1 - dy1 * dt2;
		binormal[1] = dy1 * ds2 - dy2 * ds1;
		dz1 = xyz1[2] - xyz0[2];
		dz2 = xyz2[2] - xyz0[2];
		tangent[2] = dt1 * dz2 - dt2 * dz1;
		binormal[2] = ds2 * dz1 - ds1 * dz2;
	}
	else
	{
		dx1 = xyz1[0] - xyz0[0];
		dx2 = xyz2[0] - xyz0[0];
		tangent[0] = dx1 * dt2 - dx2 * dt1;
		binormal[0] = dx2 * ds1 - dx1 * ds2;
		dy1 = xyz1[1] - xyz0[1];
		dy2 = xyz2[1] - xyz0[1];
		tangent[1] = dy1 * dt2 - dy2 * dt1;
		binormal[1] = dy2 * ds1 - dy1 * ds2;
		dz1 = xyz1[2] - xyz0[2];
		dz2 = xyz2[2] - xyz0[2];
		tangent[2] = dt2 * dz1 - dt1 * dz2;
		binormal[2] = ds1 * dz2 - ds2 * dz1;
	}
	Vec3Normalize( tangent );
	Vec3Normalize( binormal );
}

static void TangentSpace_CalcTriangleTangents( const TangentSpaceSources *sources, int i0, int i1, int i2, vec3_t tangent,
	vec3_t binormal )
{
	const float *st0;
	const float *st1;
	const float *st2;
	const float *xyz0;
	const float *xyz1;
	const float *xyz2;

	st0 = TangentSpace_Vertex( sources->st, sources->stStride, i0 );
	st1 = TangentSpace_Vertex( sources->st, sources->stStride, i1 );
	st2 = TangentSpace_Vertex( sources->st, sources->stStride, i2 );
	xyz0 = TangentSpace_Vertex( sources->xyz, sources->xyzStride, i0 );
	xyz1 = TangentSpace_Vertex( sources->xyz, sources->xyzStride, i1 );
	xyz2 = TangentSpace_Vertex( sources->xyz, sources->xyzStride, i2 );
	TangentSpace_TriangleTangents( xyz0, xyz1, xyz2, st0, st1, st2, tangent, binormal );
}

static float TangentSpace_AngleBetween( const vec3_t a, const vec3_t b )
{
	float cosine;

	cosine = Vec3Dot( a, b );
	if ( cosine <= -1.0f )
		return -M_PI;
	if ( cosine >= 1.0f )
		return M_PI;
	return acos( cosine );
}

static void TangentSpace_CornerAngles( const TangentSpaceSources *sources, int i0, int i1, int i2, vec3_t angles )
{
	vec3_t edge12, edge20, edge01;
	const float *xyz0;
	const float *xyz1;
	const float *xyz2;

	xyz0 = TangentSpace_Vertex( sources->xyz, sources->xyzStride, i0 );
	xyz1 = TangentSpace_Vertex( sources->xyz, sources->xyzStride, i1 );
	xyz2 = TangentSpace_Vertex( sources->xyz, sources->xyzStride, i2 );
	Vec3Sub( xyz0, xyz1, edge01 );
	Vec3Sub( xyz1, xyz2, edge12 );
	Vec3Sub( xyz2, xyz0, edge20 );
	Vec3Normalize( edge01 );
	Vec3Normalize( edge12 );
	Vec3Normalize( edge20 );
	angles[0] = TangentSpace_AngleBetween( edge20, edge01 );
	angles[1] = TangentSpace_AngleBetween( edge01, edge12 );
	angles[2] = TangentSpace_AngleBetween( edge12, edge20 );
}

void CalculateTangentSpace( const TangentSpaceSources *sources, int vertCount, const unsigned short *indices,
	int indexCount )
{
	int vertIndex;
	int index;
	vec3_t triTangent;
	vec3_t triBinormal;
	vec3_t faceAngles;
	float span[MAX_TANGENT_SPACE_VERTS];
	float *tangent;
	float *binormal;
	const float *normal;

	assert( sources );
	assert( indices );
	assert( vertCount <= MAX_TANGENT_SPACE_VERTS );

	for ( vertIndex = 0; vertIndex < vertCount; vertIndex++ )
	{
		Vec3Clear( TangentSpace_Vertex( sources->tangent, sources->tangentStride, vertIndex ) );
		Vec3Clear( TangentSpace_Vertex( sources->binormal, sources->binormalStride, vertIndex ) );
	}
	memset( span, 0, vertCount * sizeof( span[0] ) );

	for ( index = 0; index < indexCount; index += 3 )
	{
		int i0 = indices[index + 0];
		int i1 = indices[index + 1];
		int i2 = indices[index + 2];
		assert( i0 >= 0 && i0 < vertCount );
		assert( i1 >= 0 && i1 < vertCount );
		assert( i2 >= 0 && i2 < vertCount );
		TangentSpace_CalcTriangleTangents( sources, i0, i1, i2, triTangent, triBinormal );
		TangentSpace_CornerAngles( sources, i0, i1, i2, faceAngles );
		TangentSpace_AddWeighted( faceAngles[0], triTangent, sources->tangent, sources->tangentStride, i0 );
		TangentSpace_AddWeighted( faceAngles[1], triTangent, sources->tangent, sources->tangentStride, i1 );
		TangentSpace_AddWeighted( faceAngles[2], triTangent, sources->tangent, sources->tangentStride, i2 );
		TangentSpace_AddWeighted( faceAngles[0], triBinormal, sources->binormal, sources->binormalStride, i0 );
		TangentSpace_AddWeighted( faceAngles[1], triBinormal, sources->binormal, sources->binormalStride, i1 );
		TangentSpace_AddWeighted( faceAngles[2], triBinormal, sources->binormal, sources->binormalStride, i2 );
	}

	tangent = sources->tangent;
	binormal = sources->binormal;
	normal = sources->normal;
	for ( vertIndex = 0; vertIndex < vertCount; vertIndex++ )
	{
		Vec3Mad( tangent, -Vec3Dot( tangent, normal ), normal, tangent );
		if ( Vec3Normalize( tangent ) < 0.001f )
		{
			Vec3Cross( binormal, normal, tangent );
			if ( Vec3Normalize( tangent ) < 0.001f )
				PerpendicularVector( normal, tangent );
		}
		Vec3Cross( normal, tangent, triBinormal );
		if ( Vec3Dot( triBinormal, binormal ) < 0 )
			Vec3Negate( triBinormal, binormal );
		else
			Vec3Copy( triBinormal, binormal );
		tangent = (float *)( (char *)tangent + sources->tangentStride );
		binormal = (float *)( (char *)binormal + sources->binormalStride );
		normal = (const float *)( (const char *)normal + sources->normalStride );
	}
}
