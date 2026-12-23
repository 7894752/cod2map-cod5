#include <float.h>
#include <math.h>
#include "com_math.h"
#include "assertive.h"

#ifndef M_PI
#define M_PI 3.14159265358979323846f
#endif

#define NUMVERTEXNORMALS 162

vec3_t bytedirs[NUMVERTEXNORMALS] =
{
	{  -0.525731f,   0.000000f,   0.850651f }, {  -0.442863f,   0.238856f,   0.864188f },
	{  -0.295242f,   0.000000f,   0.955423f }, {  -0.309017f,   0.500000f,   0.809017f },
	{  -0.162460f,   0.262866f,   0.951056f }, {   0.000000f,   0.000000f,   1.000000f },
	{   0.000000f,   0.850651f,   0.525731f }, {  -0.147621f,   0.716567f,   0.681718f },
	{   0.147621f,   0.716567f,   0.681718f }, {   0.000000f,   0.525731f,   0.850651f },
	{   0.309017f,   0.500000f,   0.809017f }, {   0.525731f,   0.000000f,   0.850651f },
	{   0.295242f,   0.000000f,   0.955423f }, {   0.442863f,   0.238856f,   0.864188f },
	{   0.162460f,   0.262866f,   0.951056f }, {  -0.681718f,   0.147621f,   0.716567f },
	{  -0.809017f,   0.309017f,   0.500000f }, {  -0.587785f,   0.425325f,   0.688191f },
	{  -0.850651f,   0.525731f,   0.000000f }, {  -0.864188f,   0.442863f,   0.238856f },
	{  -0.716567f,   0.681718f,   0.147621f }, {  -0.688191f,   0.587785f,   0.425325f },
	{  -0.500000f,   0.809017f,   0.309017f }, {  -0.238856f,   0.864188f,   0.442863f },
	{  -0.425325f,   0.688191f,   0.587785f }, {  -0.716567f,   0.681718f,  -0.147621f },
	{  -0.500000f,   0.809017f,  -0.309017f }, {  -0.525731f,   0.850651f,   0.000000f },
	{   0.000000f,   0.850651f,  -0.525731f }, {  -0.238856f,   0.864188f,  -0.442863f },
	{   0.000000f,   0.955423f,  -0.295242f }, {  -0.262866f,   0.951056f,  -0.162460f },
	{   0.000000f,   1.000000f,   0.000000f }, {   0.000000f,   0.955423f,   0.295242f },
	{  -0.262866f,   0.951056f,   0.162460f }, {   0.238856f,   0.864188f,   0.442863f },
	{   0.262866f,   0.951056f,   0.162460f }, {   0.500000f,   0.809017f,   0.309017f },
	{   0.238856f,   0.864188f,  -0.442863f }, {   0.262866f,   0.951056f,  -0.162460f },
	{   0.500000f,   0.809017f,  -0.309017f }, {   0.850651f,   0.525731f,   0.000000f },
	{   0.716567f,   0.681718f,   0.147621f }, {   0.716567f,   0.681718f,  -0.147621f },
	{   0.525731f,   0.850651f,   0.000000f }, {   0.425325f,   0.688191f,   0.587785f },
	{   0.864188f,   0.442863f,   0.238856f }, {   0.688191f,   0.587785f,   0.425325f },
	{   0.809017f,   0.309017f,   0.500000f }, {   0.681718f,   0.147621f,   0.716567f },
	{   0.587785f,   0.425325f,   0.688191f }, {   0.955423f,   0.295242f,   0.000000f },
	{   1.000000f,   0.000000f,   0.000000f }, {   0.951056f,   0.162460f,   0.262866f },
	{   0.850651f,  -0.525731f,   0.000000f }, {   0.955423f,  -0.295242f,   0.000000f },
	{   0.864188f,  -0.442863f,   0.238856f }, {   0.951056f,  -0.162460f,   0.262866f },
	{   0.809017f,  -0.309017f,   0.500000f }, {   0.681718f,  -0.147621f,   0.716567f },
	{   0.850651f,   0.000000f,   0.525731f }, {   0.864188f,   0.442863f,  -0.238856f },
	{   0.809017f,   0.309017f,  -0.500000f }, {   0.951056f,   0.162460f,  -0.262866f },
	{   0.525731f,   0.000000f,  -0.850651f }, {   0.681718f,   0.147621f,  -0.716567f },
	{   0.681718f,  -0.147621f,  -0.716567f }, {   0.850651f,   0.000000f,  -0.525731f },
	{   0.809017f,  -0.309017f,  -0.500000f }, {   0.864188f,  -0.442863f,  -0.238856f },
	{   0.951056f,  -0.162460f,  -0.262866f }, {   0.147621f,   0.716567f,  -0.681718f },
	{   0.309017f,   0.500000f,  -0.809017f }, {   0.425325f,   0.688191f,  -0.587785f },
	{   0.442863f,   0.238856f,  -0.864188f }, {   0.587785f,   0.425325f,  -0.688191f },
	{   0.688191f,   0.587785f,  -0.425325f }, {  -0.147621f,   0.716567f,  -0.681718f },
	{  -0.309017f,   0.500000f,  -0.809017f }, {   0.000000f,   0.525731f,  -0.850651f },
	{  -0.525731f,   0.000000f,  -0.850651f }, {  -0.442863f,   0.238856f,  -0.864188f },
	{  -0.295242f,   0.000000f,  -0.955423f }, {  -0.162460f,   0.262866f,  -0.951056f },
	{   0.000000f,   0.000000f,  -1.000000f }, {   0.295242f,   0.000000f,  -0.955423f },
	{   0.162460f,   0.262866f,  -0.951056f }, {  -0.442863f,  -0.238856f,  -0.864188f },
	{  -0.309017f,  -0.500000f,  -0.809017f }, {  -0.162460f,  -0.262866f,  -0.951056f },
	{   0.000000f,  -0.850651f,  -0.525731f }, {  -0.147621f,  -0.716567f,  -0.681718f },
	{   0.147621f,  -0.716567f,  -0.681718f }, {   0.000000f,  -0.525731f,  -0.850651f },
	{   0.309017f,  -0.500000f,  -0.809017f }, {   0.442863f,  -0.238856f,  -0.864188f },
	{   0.162460f,  -0.262866f,  -0.951056f }, {   0.238856f,  -0.864188f,  -0.442863f },
	{   0.500000f,  -0.809017f,  -0.309017f }, {   0.425325f,  -0.688191f,  -0.587785f },
	{   0.716567f,  -0.681718f,  -0.147621f }, {   0.688191f,  -0.587785f,  -0.425325f },
	{   0.587785f,  -0.425325f,  -0.688191f }, {   0.000000f,  -0.955423f,  -0.295242f },
	{   0.000000f,  -1.000000f,   0.000000f }, {   0.262866f,  -0.951056f,  -0.162460f },
	{   0.000000f,  -0.850651f,   0.525731f }, {   0.000000f,  -0.955423f,   0.295242f },
	{   0.238856f,  -0.864188f,   0.442863f }, {   0.262866f,  -0.951056f,   0.162460f },
	{   0.500000f,  -0.809017f,   0.309017f }, {   0.716567f,  -0.681718f,   0.147621f },
	{   0.525731f,  -0.850651f,   0.000000f }, {  -0.238856f,  -0.864188f,  -0.442863f },
	{  -0.500000f,  -0.809017f,  -0.309017f }, {  -0.262866f,  -0.951056f,  -0.162460f },
	{  -0.850651f,  -0.525731f,   0.000000f }, {  -0.716567f,  -0.681718f,  -0.147621f },
	{  -0.716567f,  -0.681718f,   0.147621f }, {  -0.525731f,  -0.850651f,   0.000000f },
	{  -0.500000f,  -0.809017f,   0.309017f }, {  -0.238856f,  -0.864188f,   0.442863f },
	{  -0.262866f,  -0.951056f,   0.162460f }, {  -0.864188f,  -0.442863f,   0.238856f },
	{  -0.809017f,  -0.309017f,   0.500000f }, {  -0.688191f,  -0.587785f,   0.425325f },
	{  -0.681718f,  -0.147621f,   0.716567f }, {  -0.442863f,  -0.238856f,   0.864188f },
	{  -0.587785f,  -0.425325f,   0.688191f }, {  -0.309017f,  -0.500000f,   0.809017f },
	{  -0.147621f,  -0.716567f,   0.681718f }, {  -0.425325f,  -0.688191f,   0.587785f },
	{  -0.162460f,  -0.262866f,   0.951056f }, {   0.442863f,  -0.238856f,   0.864188f },
	{   0.162460f,  -0.262866f,   0.951056f }, {   0.309017f,  -0.500000f,   0.809017f },
	{   0.147621f,  -0.716567f,   0.681718f }, {   0.000000f,  -0.525731f,   0.850651f },
	{   0.425325f,  -0.688191f,   0.587785f }, {   0.587785f,  -0.425325f,   0.688191f },
	{   0.688191f,  -0.587785f,   0.425325f }, {  -0.955423f,   0.295242f,   0.000000f },
	{  -0.951056f,   0.162460f,   0.262866f }, {  -1.000000f,   0.000000f,   0.000000f },
	{  -0.850651f,   0.000000f,   0.525731f }, {  -0.955423f,  -0.295242f,   0.000000f },
	{  -0.951056f,  -0.162460f,   0.262866f }, {  -0.864188f,   0.442863f,  -0.238856f },
	{  -0.951056f,   0.162460f,  -0.262866f }, {  -0.809017f,   0.309017f,  -0.500000f },
	{  -0.864188f,  -0.442863f,  -0.238856f }, {  -0.951056f,  -0.162460f,  -0.262866f },
	{  -0.809017f,  -0.309017f,  -0.500000f }, {  -0.681718f,   0.147621f,  -0.716567f },
	{  -0.681718f,  -0.147621f,  -0.716567f }, {  -0.850651f,   0.000000f,  -0.525731f },
	{  -0.688191f,   0.587785f,  -0.425325f }, {  -0.587785f,   0.425325f,  -0.688191f },
	{  -0.425325f,   0.688191f,  -0.587785f }, {  -0.425325f,  -0.688191f,  -0.587785f },
	{  -0.587785f,  -0.425325f,  -0.688191f }, {  -0.688191f,  -0.587785f,  -0.425325f }
};

unsigned int holdrand = 0x89ABCDEF;

#include "../xanim/xanim_public.h"

float random( void )
{
	return (float)rand() / 32768.0f;
}

float crandom( void )
{
	return 2.0f * random() - 1.0f;
}

void GaussianRandom( float *f0, float *f1 )
{
	float x, y;
	float w;

	assert( f0 );
	assert( f1 );
	do
	{
		x = crandom();
		y = crandom();
		w = x * x + y * y;
	}
	while ( w > 1.0f );
	w = I_sqrt( -2.0f * log( w ) / w );
	*f0 = x * w;
	*f1 = y * w;
}

int RandWithSeed( int *seed )
{
	*seed = 1103515245 * *seed + 12345;
	return (unsigned int)(*seed / 65536) % 32768;
}

float randomhash( int state )
{
	return (float)RandWithSeed( &state ) * (1.0 / 32768.0);
}

void PointInCircleFromUniformDeviates( float radiusDeviate, float yawDeviate, vec2_t point )
{
	float r, rSq, yaw, sinYaw, cosYaw;

	rSq = radiusDeviate;
	r = I_sqrt( rSq );
	yaw = yawDeviate * (2.0f * M_PI);
	FastSinCos( yaw, &sinYaw, &cosYaw );
	point[0] = r * cosYaw;
	point[1] = r * sinYaw;
}

void PointOnSphereFromUniformDeviates( float azimuthDeviate, float yawDeviate, vec3_t unitVec )
{
	float z, r, yaw, sinYaw, cosYaw;

	z = azimuthDeviate * 2.0f - 1.0f;
	r = I_sqrt( 1.0f - z * z );
	yaw = yawDeviate * (2.0f * M_PI);
	FastSinCos( yaw, &sinYaw, &cosYaw );
	unitVec[0] = r * cosYaw;
	unitVec[1] = r * sinYaw;
	unitVec[2] = z;
}

void PointOnHemisphereFromUniformDeviates( float azimuthDeviate, float yawDeviate, vec3_t unitVec )
{
	float z, r, yaw, sinYaw, cosYaw;

	z = azimuthDeviate;
	r = I_sqrt( 1.0f - z * z );
	yaw = yawDeviate * (2.0f * M_PI);
	FastSinCos( yaw, &sinYaw, &cosYaw );
	unitVec[0] = r * cosYaw;
	unitVec[1] = r * sinYaw;
	unitVec[2] = z;
}

void UniformPointsInCircle( unsigned pointCount, void *points, unsigned stride )
{
	float deviate;
	float thisR2;
	float radius;
	float cosAngle, s, oldS;
	unsigned pointIndex;
	float sDelta, cDelta;

	assert( points );
	assert( stride >= sizeof( vec2_t ) );
	sDelta = -0.67549032f;
	cDelta = -0.73736888f;
	deviate = 1.0f / pointCount;
	thisR2 = deviate * 0.5f;
	s = 0.32556814f;
	cosAngle = 0.94551855f;
	for ( pointIndex = 0; pointIndex < pointCount; pointIndex++ )
	{
		radius = I_sqrt( thisR2 );
		((float *)points)[0] = radius * cosAngle;
		((float *)points)[1] = radius * s;
		thisR2 += deviate;
		oldS = s;
		s = s * cDelta + cosAngle * sDelta;
		cosAngle = cosAngle * cDelta - oldS * sDelta;
		points = (byte *)points + stride;
	}
}

void UniformPointsOnHemisphere( unsigned pointCount, void *points, unsigned stride )
{
	float delta;
	float zDeviate;
	float z;
	float r;
	float cosTheta, s, oldS;
	unsigned pointIndex;
	float sDelta, cDelta;

	assert( points );
	assert( stride >= sizeof( vec3_t ) );
	sDelta = -0.67549032f;
	cDelta = -0.73736888f;
	delta = 1.0f / pointCount;
	zDeviate = delta * 0.5f;
	s = 0.0f;
	cosTheta = 1.0f;
	for ( pointIndex = 0; pointIndex < pointCount; pointIndex++ )
	{
		z = zDeviate;
		r = I_sqrt( 1.0f - z * z );
		((float *)points)[0] = r * cosTheta;
		((float *)points)[1] = r * s;
		((float *)points)[2] = z;
		zDeviate += delta;
		oldS = s;
		s = s * cDelta + cosTheta * sDelta;
		cosTheta = cosTheta * cDelta - oldS * sDelta;
		points = (byte *)points + stride;
	}
}

void UniformPointsOnSphere( unsigned pointCount, void *points, unsigned stride )
{
	float delta;
	float zDeviate;
	float z;
	float r;
	float cosTheta, s, oldS;
	unsigned pointIndex;
	float sDelta, cDelta;

	assert( points );
	assert( stride >= sizeof( vec3_t ) );
	sDelta = -0.67549032f;
	cDelta = -0.73736888f;
	delta = 1.0f / pointCount;
	zDeviate = delta * 0.5f;
	s = 0.0f;
	cosTheta = 1.0f;
	for ( pointIndex = 0; pointIndex < pointCount; pointIndex++ )
	{
		z = zDeviate * 2.0f - 1.0f;
		r = I_sqrt( 1.0f - z * z );
		((float *)points)[0] = r * cosTheta;
		((float *)points)[1] = r * s;
		((float *)points)[2] = z;
		zDeviate += delta;
		oldS = s;
		s = s * cDelta + cosTheta * sDelta;
		cosTheta = cosTheta * cDelta - oldS * sDelta;
		points = (byte *)points + stride;
	}
}

float LinearTrack( float tgt, float cur, float rate, float deltaTime )
{
	float err;
	float step;

	err = tgt - cur;
	if ( err > 0 )
		step = rate * deltaTime;
	else
		step = -rate * deltaTime;
	if ( I_fabs( err ) > 0.001f )
	{
		if ( I_fabs( err ) < I_fabs( step ) )
			return tgt;
		else
			return cur + step;
	}
	return tgt;
}

float LinearTrackAngle( float tgt, float cur, float rate, float deltaTime )
{
	float angle;

	while ( tgt - cur > 180.0f )
		tgt -= 360.0f;
	while ( tgt - cur < -180.0f )
		tgt += 360.0f;
	angle = LinearTrack( tgt, cur, rate, deltaTime );
	return AngleNormalize180( angle );
}

float DiffTrack( float tgt, float cur, float rate, float deltaTime )
{
	float err;
	float step;

	err = tgt - cur;
	step = rate * err * deltaTime;
	if ( I_fabs( err ) > 0.001f )
	{
		if ( I_fabs( err ) < I_fabs( step ) )
			return tgt;
		else
			return cur + step;
	}
	return tgt;
}

float DiffTrackAngle( float tgt, float cur, float rate, float deltaTime )
{
	float angle;

	while ( tgt - cur > 180.0f )
		tgt -= 360.0f;
	while ( tgt - cur < -180.0f )
		tgt += 360.0f;
	angle = DiffTrack( tgt, cur, rate, deltaTime );
	return AngleNormalize180( angle );
}

float GraphGetValueFromFraction( const int knotCount, const vec2_t *knots, const float fraction )
{
	int knotIndex;
	float adjustedFrac;
	float result;

	result = -1.0f;
	assert( knots );
	assertWithInt( knotCount >= 2, knotCount );
	assertWithFloat( fraction >= 0.0f && fraction <= 1.0f, fraction );
	assertWithFloat( knots[knotCount - 1][0] == 1.0f, knots[knotCount - 1][0] );

	for ( knotIndex = 1; knotIndex < knotCount; ++knotIndex )
	{
		if ( fraction <= knots[knotIndex][0] )
		{
			adjustedFrac = (fraction - knots[knotIndex - 1][0]) / (knots[knotIndex][0] - knots[knotIndex - 1][0]);

			assertWithFloat( adjustedFrac >= 0.0f && adjustedFrac <= 1.0f, adjustedFrac );
			assertWithFloat( knots[knotIndex - 1][1] >= 0.0f && knots[knotIndex - 1][1] <= 1.0f, knots[knotIndex - 1][1] );
			assertWithFloat( knots[knotIndex][1] >= 0.0f && knots[knotIndex][1] <= 1.0f, knots[knotIndex][1] );

			result = knots[knotIndex - 1][1] + adjustedFrac * (knots[knotIndex][1] - knots[knotIndex - 1][1]);
			break;
		}
	}

	assertWithFloat( result >= 0.0f && result <= 1.0f, result );
	return result;
}

int Q_log2( int val ) {
	int answer;

	answer = 0;
	while ( ( val >>= 1 ) != 0 ) {
		answer++;
	}
	return answer;
}

float Q_acos( float c ) {
	float angle;

	angle = acos( c );
	if ( angle > M_PI ) {
		return M_PI;
	}
	if ( angle < -M_PI ) {
		return M_PI;
	}
	return angle;
}

signed char ClampChar( int i ) {
	if ( i < -128 ) {
		return -128;
	}
	if ( i > 127 ) {
		return 127;
	}
	return i;
}

signed short ClampShort( int i ) {
	if ( i < -32768 ) {
		return -32768;
	}
	if ( i > 32767 ) {
		return 32767;
	}
	return i;
}

byte DirToByte( const vec3_t dir ) {
	byte i, best;
	float d, bestd;

	if ( !dir ) {
		return 0;
	}

	bestd = 0;
	best = 0;
	for ( i = 0 ; i < NUMVERTEXNORMALS ; i++ ) {
		d = Vec3Dot( dir, bytedirs[i] );
		if ( d > bestd ) {
			bestd = d;
			best = i;
		}
	}

	return best;
}

void ByteToDir( int b, vec3_t dir ) {
	if ( b < 0 || b >= NUMVERTEXNORMALS ) {
		Vec3Copy( vec3_origin, dir );
		return;
	}
	Vec3Copy( bytedirs[b], dir );
}

int VecNCompareCustomEpsilon( const float *v0, const float *v1, float epsilon, int coordCount )
{
	int i;

	for ( i = 0; i < coordCount; i++ )
	{
		if ( (v0[i] - v1[i]) * (v0[i] - v1[i]) > epsilon * epsilon )
			return 0;
	}
	return 1;
}

float Vec3DistanceSqToSegment( const vec3_t point, const vec3_t start, const vec3_t dir, float length )
{
	vec3_t delta;
	vec3_t closest;
	float dot;
	float distSq;

	Vec3Sub( point, start, delta );
	dot = Vec3Dot( delta, dir );
	dot = I_fclamp( dot, 0.0f, length );
	Vec3Mad( start, dot, dir, closest );
	distSq = Vec3DistanceSq( point, closest );
	return distSq;
}

float Vec2Distance( const vec2_t p1, const vec2_t p2 ) {
	float delta[2];

	Vec2Sub( p2, p1, delta );
	return Vec2Length( delta );
}

float Vec2DistanceSq( const vec2_t p1, const vec2_t p2 ) {
	vec2_t v;

	Vec2Sub( p2, p1, v );
	return v[0] * v[0] + v[1] * v[1];
}

int Vec3MajorAxis( const vec3_t dir )
{
	vec3_t dirSq;
	int axis;

	assert( dir );
	Vec3Mul( dir, dir, dirSq );

	axis = dirSq[1] > dirSq[0];
	if ( dirSq[2] > dirSq[axis] )
		axis = 2;
	return axis;
}

void Vec3ProjectionCoords( const vec3_t dir, int *xCoord, int *yCoord )
{
	vec3_t sq;

	Vec3Mul( dir, dir, sq );

	if ( sq[2] >= sq[0] && sq[2] >= sq[1] )
	{
		if ( dir[2] > 0.0f )
		{
			*xCoord = 0;
			*yCoord = 1;
		}
		else
		{
			*xCoord = 1;
			*yCoord = 0;
		}
	}
	else if ( sq[1] >= sq[0] && sq[1] >= sq[2] )
	{
		if ( dir[1] > 0.0f )
		{
			*xCoord = 2;
			*yCoord = 0;
		}
		else
		{
			*xCoord = 0;
			*yCoord = 2;
		}
	}
	else
	{
		if ( dir[0] > 0.0f )
		{
			*xCoord = 1;
			*yCoord = 2;
		}
		else
		{
			*xCoord = 2;
			*yCoord = 1;
		}
	}
}

float Vec2Normalize( float v[2] )
{
	float length;
	float ilength;
	float safeLength;

	length = v[0] * v[0] + v[1] * v[1];
	length = I_sqrt( length );
	safeLength = I_fsel( -length, 1.0f, length );
	ilength = 1.0f / safeLength;
	v[0] *= ilength;
	v[1] *= ilength;
	return length;
}

float Vec3NormalizeTo( const vec3_t v, vec3_t out )
{
	float length;
	float ilength;
	float safeLength;

	length = v[0] * v[0] + v[1] * v[1] + v[2] * v[2];
	length = I_sqrt( length );
	safeLength = I_fsel( -length, 1.0f, length );
	ilength = 1.0f / safeLength;
	out[0] = v[0] * ilength;
	out[1] = v[1] * ilength;
	out[2] = v[2] * ilength;
	return length;
}

float Vec2NormalizeTo( const vec2_t v, vec2_t out )
{
	float length;
	float ilength;
	float safeLength;

	length = v[0] * v[0] + v[1] * v[1];
	length = I_sqrt( length );
	safeLength = I_fsel( -length, 1.0f, length );
	ilength = 1.0f / safeLength;
	out[0] = v[0] * ilength;
	out[1] = v[1] * ilength;
	return length;
}

float Vec3Max( const vec3_t v ) {
	float m;

	m = I_fsel( v[0] - v[1], v[0], v[1] );
	return I_fsel( m - v[2], m, v[2] );
}

void Vec3Rotate( const vec3_t in, const float matrix[3][3], vec3_t out )
{
	assert( in != out );
	out[0] = in[0] * matrix[0][0] + in[1] * matrix[0][1] + in[2] * matrix[0][2];
	out[1] = in[0] * matrix[1][0] + in[1] * matrix[1][1] + in[2] * matrix[1][2];
	out[2] = in[0] * matrix[2][0] + in[1] * matrix[2][1] + in[2] * matrix[2][2];
}

void Vec3RotateTranspose( const vec3_t in, const float matrix[3][3], vec3_t out )
{
	assert( in != out );
	out[0] = in[0] * matrix[0][0] + in[1] * matrix[1][0] + in[2] * matrix[2][0];
	out[1] = in[0] * matrix[0][1] + in[1] * matrix[1][1] + in[2] * matrix[2][1];
	out[2] = in[0] * matrix[0][2] + in[1] * matrix[1][2] + in[2] * matrix[2][2];
}

void RotatePointAroundVector( vec3_t dst, const vec3_t dir, const vec3_t point, float degrees )
{
	float m[3][3];
	float im[3][3];
	float zrot[3][3];
	float tmpmat[3][3];
	float rot[3][3];
	int i;
	vec3_t vr, vup, vf;
	float rad;

	assert( dir[0] || dir[1] || dir[2] );

	vf[0] = dir[0];
	vf[1] = dir[1];
	vf[2] = dir[2];

	PerpendicularVector( dir, vr );
	Vec3Cross( vr, vf, vup );

	m[0][0] = vr[0];
	m[1][0] = vr[1];
	m[2][0] = vr[2];

	m[0][1] = vup[0];
	m[1][1] = vup[1];
	m[2][1] = vup[2];

	m[0][2] = vf[0];
	m[1][2] = vf[1];
	m[2][2] = vf[2];

	memcpy( im, m, sizeof( im ) );

	im[0][1] = m[1][0];
	im[0][2] = m[2][0];
	im[1][0] = m[0][1];
	im[1][2] = m[2][1];
	im[2][0] = m[0][2];
	im[2][1] = m[1][2];

	memset( zrot, 0, sizeof( zrot ) );
	zrot[0][0] = zrot[1][1] = zrot[2][2] = 1.0f;

	rad = DEG2RAD( degrees );

	assert( !IS_NAN(rad) );
	FastSinCos( rad, &zrot[0][1], &zrot[0][0] );

	assert( !IS_NAN(zrot[0][1]) );
	assert( !IS_NAN(zrot[0][0]) );
	zrot[1][0] = -zrot[0][1];
	zrot[1][1] = zrot[0][0];

	MatrixMultiply( m, zrot, tmpmat );
	MatrixMultiply( tmpmat, im, rot );

	for ( i = 0; i < 3; i++ )
	{
		dst[i] = rot[i][0] * point[0] + rot[i][1] * point[1] + rot[i][2] * point[2];
	}
}

void RotateAroundDirection( vec3_t axis[3], float yaw ) {
	PerpendicularVector( axis[0], axis[1] );

	if ( yaw ) {
		vec3_t temp;

		Vec3Copy( axis[1], temp );
		RotatePointAroundVector( axis[1], axis[0], temp, yaw );
	}

	Vec3Cross( axis[0], axis[1], axis[2] );
}

void Vec3Basis_LeftHanded( const vec3_t forward, vec3_t right, vec3_t up )
{
	PerpendicularVector( forward, up );
	Vec3Cross( forward, up, right );
}

void Vec3Basis_RightHanded( const vec3_t forward, vec3_t left, vec3_t up )
{
	PerpendicularVector( forward, up );
	Vec3Cross( up, forward, left );
}

float vectoyaw( const vec3_t vec ) {
	float yaw;

	if ( vec[1] == 0.0f && vec[0] == 0.0f ) {
		yaw = 0.0f;
	} else {
		yaw = atan2( vec[1], vec[0] ) * 180.0f / M_PI;
		yaw += I_fsel( yaw, 0.0f, 360.0f );
	}
	return yaw;
}

float vectosignedyaw( const vec3_t vec )
{
	float yaw;

	if ( vec[1] == 0.0f && vec[0] == 0.0f )
		yaw = 0.0f;
	else
	{
		yaw = atan2( vec[1], vec[0] ) * 180.0f / M_PI;

		assert( yaw >= -180 );
		assert( yaw <= 180 );
	}
	return yaw;
}

float vectopitch( const vec3_t vec ) {
	float forward, pitch;

	if ( vec[1] == 0.0f && vec[0] == 0.0f ) {
		pitch = I_fsel( -vec[2], 90.0f, 270.0f );
	} else {
		forward = I_sqrt( vec[0] * vec[0] + vec[1] * vec[1] );
		pitch = atan2( vec[2], forward ) * -180.0f / M_PI;
		pitch += I_fsel( pitch, 0.0f, 360.0f );
	}
	return pitch;
}

void vectoangles( const vec3_t vec, vec3_t angles ) {
	float forward, yaw, pitch;

	if ( vec[1] == 0.0f && vec[0] == 0.0f ) {
		yaw = 0.0f;
		pitch = I_fsel( -vec[2], 90.0f, 270.0f );
	} else {
		yaw = atan2( vec[1], vec[0] ) * 180.0f / M_PI;
		yaw += I_fsel( yaw, 0.0f, 360.0f );
		forward = I_sqrt( vec[0] * vec[0] + vec[1] * vec[1] );
		pitch = atan2( vec[2], forward ) * -180.0f / M_PI;
		pitch += I_fsel( pitch, 0.0f, 360.0f );
	}
	angles[0] = pitch;
	angles[1] = yaw;
	angles[2] = 0.0f;
}

void UnitQuatToAngles( const vec4_t quat, vec3_t angles )
{
	vec3_t axis[3];

	UnitQuatToAxis( quat, axis );
	AxisToAngles( axis, angles );
}

void YawVectors( float yaw, vec3_t forward, vec3_t right ) {
	float angle, s, c;
	angle = yaw * ( M_PI * 2 / 360 );
	FastSinCos( angle, &s, &c );
	if ( forward ) {
		forward[0] = c;
		forward[1] = s;
		forward[2] = 0;
	}
	if ( right ) {
		right[0] = s;
		right[1] = -c;
		right[2] = 0;
	}
}

void YawVectors2D( const float yaw, vec2_t forward, vec2_t right )
{
	float angle;
	float sy;
	float cy;

	angle = yaw * ( M_PI * 2 / 360 );
	FastSinCos( angle, &sy, &cy );
	if ( forward )
	{
		forward[0] = cy;
		forward[1] = sy;
	}
	if ( right )
	{
		right[0] = sy;
		right[1] = -cy;
	}
}

void PerpendicularVector( const vec3_t src, vec3_t dst )
{
	vec3_t srcSq;
	int pos;
	float d;

	vassert( Vec3IsNormalized( src ), "%s", va( "(%g %g %g) len %g", src[0], src[1], src[2], Vec3Length( src ) ) );

	srcSq[0] = src[0] * src[0];
	srcSq[1] = src[1] * src[1];
	srcSq[2] = src[2] * src[2];

	pos = srcSq[1] < srcSq[0];
	if ( srcSq[2] < srcSq[pos] )
		pos = 2;

	d = -src[pos];
	Vec3Scale( src, d, dst );
	dst[pos] += 1.0f;
	Vec3Normalize( dst );
}

void GetPerpendicularViewVector( const vec3_t a, const vec3_t origin,
						 const vec3_t b, vec3_t normal ) {
	vec3_t v1, v2;

	Vec3Sub( a, origin, v1 );
	Vec3Normalize( v1 );
	Vec3Sub( a, b, v2 );
	Vec3Normalize( v2 );
	Vec3Cross( v1, v2, normal );
	Vec3Normalize( normal );
}

void ProjectPointOntoVector( const vec3_t point, const vec3_t start, const vec3_t end, vec3_t vProj )
{
	vec3_t ptToLine, seg;
	float ptToLineDot;
	float segDot;

	Vec3Sub( end, start, seg );
	Vec3Sub( point, start, ptToLine );
	ptToLineDot = Vec3Dot( ptToLine, seg );
	segDot = Vec3Dot( seg, seg );
	if ( segDot == 0.0f )
	{
		Vec3Copy( start, vProj );
	}
	else
	{
		Vec3Mad( start, ptToLineDot / segDot, seg, vProj );
	}
}

float PointToLineDistSq( const vec3_t point, const vec3_t start, const vec3_t end )
{
	vec3_t seg;
	vec3_t ptToLine;
	vec3_t perpendicularDelta;
	float segDot;
	float ptToLineDot;

	Vec3Sub( end, start, seg );
	Vec3Sub( point, start, ptToLine );
	ptToLineDot = Vec3Dot( ptToLine, seg );
	segDot = Vec3Dot( seg, seg );
	assert( segDot );
	Vec3Mad( ptToLine, -(ptToLineDot / segDot), seg, perpendicularDelta );
	return Vec3Dot( perpendicularDelta, perpendicularDelta );
}

float PointToBoxDistSq( const vec3_t point, const vec3_t mins, const vec3_t maxs )
{
	float distSq;
	float delta;
	int axis;

	distSq = 0.0f;
	for ( axis = 0; axis < 3; axis++ )
	{
		delta = mins[axis] - point[axis];
		if ( delta > 0.0f )
		{
			distSq += delta * delta;
		}
		else
		{
			delta = point[axis] - maxs[axis];
			if ( delta > 0.0f )
				distSq += delta * delta;
		}
	}
	return distSq;
}

float PointToLineDistSq2D( const vec2_t point, const vec2_t start, const vec2_t end )
{
	vec2_t seg;
	vec2_t ptToLine;
	vec2_t perpendicularDelta;
	float segDot;
	float ptToLineDot;

	Vec2Sub( end, start, seg );
	Vec2Sub( point, start, ptToLine );
	ptToLineDot = Vec2Dot( ptToLine, seg );
	segDot = Vec2Dot( seg, seg );
	assert( segDot );
	Vec2Mad( ptToLine, -(ptToLineDot / segDot), seg, perpendicularDelta );
	return Vec2Dot( perpendicularDelta, perpendicularDelta );
}

float PointToLineDistSqUsingDir( const vec3_t pt, const vec3_t start, const vec3_t dir )
{
	vec3_t diff;

	assert( Vec3IsNormalized( dir ) );
	Vec3Sub( pt, start, diff );
	Vec3Mad( diff, -Vec3Dot( diff, dir ), dir, diff );
	return Vec3LengthSq( diff );
}

void PointOnLineClosestToPoint( const vec3_t pt, const vec3_t start, const vec3_t dir, vec3_t result )
{
	vec3_t diff;

	assert( Vec3IsNormalized( dir ) );
	Vec3Sub( pt, start, diff );
	Vec3Mad( start, Vec3Dot( diff, dir ), dir, result );
}

void ClosestApproachOfTwoLines( const vec3_t p1, const vec3_t dir1, const vec3_t p2, const vec3_t dir2, float *s, float *t )
{
	vec3_t diff;
	float dir1LenSq;
	float dir2LenSq;
	float negDirDot;
	float dir1Dot;
	float diffSq;
	float det;
	float tolerance;
	float negDir2DiffDot;
	float invDet;

	Vec3Sub( p1, p2, diff );
	dir1LenSq = Vec3LengthSq( dir1 );
	dir2LenSq = Vec3LengthSq( dir2 );
	negDirDot = -Vec3Dot( dir1, dir2 );
	dir1Dot = Vec3Dot( dir1, diff );
	diffSq = Vec3Dot( diff, diff );
	det = dir1LenSq * dir2LenSq - negDirDot * negDirDot;
	tolerance = 0.0001f;
	if ( det * det > (float)(I_fabs( dir1LenSq * negDirDot ) * tolerance) )
	{
		negDir2DiffDot = -Vec3Dot( dir2, diff );
		invDet = 1.0f / det;
		*s = (negDirDot * negDir2DiffDot - dir2LenSq * dir1Dot) * invDet;
		*t = (negDirDot * dir1Dot - dir1LenSq * negDir2DiffDot) * invDet;
	}
	else
	{
		assert( dir1LenSq > 0.00001f );
		*s = -dir1Dot / dir1LenSq;
		*t = 0.0f;
	}
}

const orientation_t orIdentity =
{
	{ 0.0f, 0.0f, 0.0f },
	{ { 1.0f, 0.0f, 0.0f }, { 0.0f, 1.0f, 0.0f }, { 0.0f, 0.0f, 1.0f } }
};

const float identityMatrix44[4][4] =
{
	{ 1, 0, 0, 0 },
	{ 0, 1, 0, 0 },
	{ 0, 0, 1, 0 },
	{ 0, 0, 0, 1 }
};

void MatrixIdentity33( float out[3][3] )
{
	assert( out );
	memset( out, 0, sizeof( float[3][3] ) );
	out[0][0] = 1.0f;
	out[1][1] = 1.0f;
	out[2][2] = 1.0f;
}

void MatrixIdentity44( float out[4][4] )
{
	assert( out );
	memcpy( out, identityMatrix44, sizeof( identityMatrix44 ) );
}

void MatrixSet44( float out[4][4], const vec3_t origin, const vec3_t axis[3], float scale )
{
	out[0][0] = axis[0][0] * scale;
	out[0][1] = axis[0][1] * scale;
	out[0][2] = axis[0][2] * scale;
	out[0][3] = 0.0f;
	out[1][0] = axis[1][0] * scale;
	out[1][1] = axis[1][1] * scale;
	out[1][2] = axis[1][2] * scale;
	out[1][3] = 0.0f;
	out[2][0] = axis[2][0] * scale;
	out[2][1] = axis[2][1] * scale;
	out[2][2] = axis[2][2] * scale;
	out[2][3] = 0.0f;
	out[3][0] = origin[0];
	out[3][1] = origin[1];
	out[3][2] = origin[2];
	out[3][3] = 1.0f;
}

void MatrixMultiply( const float in1[3][3], const float in2[3][3], float out[3][3] ) {
	out[0][0] = in1[0][0] * in2[0][0] + in1[0][1] * in2[1][0] +
				in1[0][2] * in2[2][0];
	out[0][1] = in1[0][0] * in2[0][1] + in1[0][1] * in2[1][1] +
				in1[0][2] * in2[2][1];
	out[0][2] = in1[0][0] * in2[0][2] + in1[0][1] * in2[1][2] +
				in1[0][2] * in2[2][2];
	out[1][0] = in1[1][0] * in2[0][0] + in1[1][1] * in2[1][0] +
				in1[1][2] * in2[2][0];
	out[1][1] = in1[1][0] * in2[0][1] + in1[1][1] * in2[1][1] +
				in1[1][2] * in2[2][1];
	out[1][2] = in1[1][0] * in2[0][2] + in1[1][1] * in2[1][2] +
				in1[1][2] * in2[2][2];
	out[2][0] = in1[2][0] * in2[0][0] + in1[2][1] * in2[1][0] +
				in1[2][2] * in2[2][0];
	out[2][1] = in1[2][0] * in2[0][1] + in1[2][1] * in2[1][1] +
				in1[2][2] * in2[2][1];
	out[2][2] = in1[2][0] * in2[0][2] + in1[2][1] * in2[1][2] +
				in1[2][2] * in2[2][2];
}

void MatrixVecMultiply( const float mulMat[3][3], const vec3_t mulVec, vec3_t solution )
{
	solution[0] = mulMat[0][0] * mulVec[0] + mulMat[0][1] * mulVec[1] + mulMat[0][2] * mulVec[2];
	solution[1] = mulMat[1][0] * mulVec[0] + mulMat[1][1] * mulVec[1] + mulMat[1][2] * mulVec[2];
	solution[2] = mulMat[2][0] * mulVec[0] + mulMat[2][1] * mulVec[1] + mulMat[2][2] * mulVec[2];
}

void MatrixMultiplyEquals( const float left[3][3], float inout[3][3] ) {
	vec3_t rows[2];

	rows[0][0] = left[0][0] * inout[0][0] + left[0][1] * inout[1][0] +
		left[0][2] * inout[2][0];
	rows[0][1] = left[0][0] * inout[0][1] + left[0][1] * inout[1][1] +
		left[0][2] * inout[2][1];
	rows[0][2] = left[0][0] * inout[0][2] + left[0][1] * inout[1][2] +
		left[0][2] * inout[2][2];
	rows[1][0] = left[1][0] * inout[0][0] + left[1][1] * inout[1][0] +
		left[1][2] * inout[2][0];
	rows[1][1] = left[1][0] * inout[0][1] + left[1][1] * inout[1][1] +
		left[1][2] * inout[2][1];
	rows[1][2] = left[1][0] * inout[0][2] + left[1][1] * inout[1][2] +
		left[1][2] * inout[2][2];
	inout[2][0] = left[2][0] * inout[0][0] + left[2][1] * inout[1][0] +
		left[2][2] * inout[2][0];
	inout[2][1] = left[2][0] * inout[0][1] + left[2][1] * inout[1][1] +
		left[2][2] * inout[2][1];
	inout[2][2] = left[2][0] * inout[0][2] + left[2][1] * inout[1][2] +
		left[2][2] * inout[2][2];
	Vec3Copy( rows[0], inout[0] );
	Vec3Copy( rows[1], inout[1] );
}

void MatrixMultiply34( const float in1[3][4], const float in2[3][4], float out[3][4] )
{
	assert( in1 != out );
	assert( in2 != out );
	out[0][0] = in1[0][0] * in2[0][0] + in1[0][1] * in2[1][0] + in1[0][2] * in2[2][0];
	out[0][1] = in1[0][0] * in2[0][1] + in1[0][1] * in2[1][1] + in1[0][2] * in2[2][1];
	out[0][2] = in1[0][0] * in2[0][2] + in1[0][1] * in2[1][2] + in1[0][2] * in2[2][2];
	out[0][3] = in1[0][0] * in2[0][3] + in1[0][1] * in2[1][3] + in1[0][2] * in2[2][3] + in1[0][3];
	out[1][0] = in1[1][0] * in2[0][0] + in1[1][1] * in2[1][0] + in1[1][2] * in2[2][0];
	out[1][1] = in1[1][0] * in2[0][1] + in1[1][1] * in2[1][1] + in1[1][2] * in2[2][1];
	out[1][2] = in1[1][0] * in2[0][2] + in1[1][1] * in2[1][2] + in1[1][2] * in2[2][2];
	out[1][3] = in1[1][0] * in2[0][3] + in1[1][1] * in2[1][3] + in1[1][2] * in2[2][3] + in1[1][3];
	out[2][0] = in1[2][0] * in2[0][0] + in1[2][1] * in2[1][0] + in1[2][2] * in2[2][0];
	out[2][1] = in1[2][0] * in2[0][1] + in1[2][1] * in2[1][1] + in1[2][2] * in2[2][1];
	out[2][2] = in1[2][0] * in2[0][2] + in1[2][1] * in2[1][2] + in1[2][2] * in2[2][2];
	out[2][3] = in1[2][0] * in2[0][3] + in1[2][1] * in2[1][3] + in1[2][2] * in2[2][3] + in1[2][3];
}

void MatrixMultiply43( const float in1[4][3], const float in2[4][3], float out[4][3] )
{
	assert( in1 != out );
	assert( in2 != out );
	out[0][0] = in1[0][0] * in2[0][0] + in1[0][1] * in2[1][0] + in1[0][2] * in2[2][0];
	out[1][0] = in1[1][0] * in2[0][0] + in1[1][1] * in2[1][0] + in1[1][2] * in2[2][0];
	out[2][0] = in1[2][0] * in2[0][0] + in1[2][1] * in2[1][0] + in1[2][2] * in2[2][0];
	out[0][1] = in1[0][0] * in2[0][1] + in1[0][1] * in2[1][1] + in1[0][2] * in2[2][1];
	out[1][1] = in1[1][0] * in2[0][1] + in1[1][1] * in2[1][1] + in1[1][2] * in2[2][1];
	out[2][1] = in1[2][0] * in2[0][1] + in1[2][1] * in2[1][1] + in1[2][2] * in2[2][1];
	out[0][2] = in1[0][0] * in2[0][2] + in1[0][1] * in2[1][2] + in1[0][2] * in2[2][2];
	out[1][2] = in1[1][0] * in2[0][2] + in1[1][1] * in2[1][2] + in1[1][2] * in2[2][2];
	out[2][2] = in1[2][0] * in2[0][2] + in1[2][1] * in2[1][2] + in1[2][2] * in2[2][2];
	out[3][0] = in1[3][0] * in2[0][0] + in1[3][1] * in2[1][0] + in1[3][2] * in2[2][0] + in2[3][0];
	out[3][1] = in1[3][0] * in2[0][1] + in1[3][1] * in2[1][1] + in1[3][2] * in2[2][1] + in2[3][1];
	out[3][2] = in1[3][0] * in2[0][2] + in1[3][1] * in2[1][2] + in1[3][2] * in2[2][2] + in2[3][2];
}

void MatrixMultiply44( const float in1[4][4], const float in2[4][4], float out[4][4] )
{
	assert( in1 != out );
	assert( in2 != out );
	out[0][0] = in1[0][0] * in2[0][0] + in1[0][1] * in2[1][0] + in1[0][2] * in2[2][0] + in1[0][3] * in2[3][0];
	out[0][1] = in1[0][0] * in2[0][1] + in1[0][1] * in2[1][1] + in1[0][2] * in2[2][1] + in1[0][3] * in2[3][1];
	out[0][2] = in1[0][0] * in2[0][2] + in1[0][1] * in2[1][2] + in1[0][2] * in2[2][2] + in1[0][3] * in2[3][2];
	out[0][3] = in1[0][0] * in2[0][3] + in1[0][1] * in2[1][3] + in1[0][2] * in2[2][3] + in1[0][3] * in2[3][3];
	out[1][0] = in1[1][0] * in2[0][0] + in1[1][1] * in2[1][0] + in1[1][2] * in2[2][0] + in1[1][3] * in2[3][0];
	out[1][1] = in1[1][0] * in2[0][1] + in1[1][1] * in2[1][1] + in1[1][2] * in2[2][1] + in1[1][3] * in2[3][1];
	out[1][2] = in1[1][0] * in2[0][2] + in1[1][1] * in2[1][2] + in1[1][2] * in2[2][2] + in1[1][3] * in2[3][2];
	out[1][3] = in1[1][0] * in2[0][3] + in1[1][1] * in2[1][3] + in1[1][2] * in2[2][3] + in1[1][3] * in2[3][3];
	out[2][0] = in1[2][0] * in2[0][0] + in1[2][1] * in2[1][0] + in1[2][2] * in2[2][0] + in1[2][3] * in2[3][0];
	out[2][1] = in1[2][0] * in2[0][1] + in1[2][1] * in2[1][1] + in1[2][2] * in2[2][1] + in1[2][3] * in2[3][1];
	out[2][2] = in1[2][0] * in2[0][2] + in1[2][1] * in2[1][2] + in1[2][2] * in2[2][2] + in1[2][3] * in2[3][2];
	out[2][3] = in1[2][0] * in2[0][3] + in1[2][1] * in2[1][3] + in1[2][2] * in2[2][3] + in1[2][3] * in2[3][3];
	out[3][0] = in1[3][0] * in2[0][0] + in1[3][1] * in2[1][0] + in1[3][2] * in2[2][0] + in1[3][3] * in2[3][0];
	out[3][1] = in1[3][0] * in2[0][1] + in1[3][1] * in2[1][1] + in1[3][2] * in2[2][1] + in1[3][3] * in2[3][1];
	out[3][2] = in1[3][0] * in2[0][2] + in1[3][1] * in2[1][2] + in1[3][2] * in2[2][2] + in1[3][3] * in2[3][2];
	out[3][3] = in1[3][0] * in2[0][3] + in1[3][1] * in2[1][3] + in1[3][2] * in2[2][3] + in1[3][3] * in2[3][3];
}

void MatrixNegate( const float in[3][3], float out[3][3] )
{
	out[0][0] = -in[0][0];
	out[0][1] = -in[0][1];
	out[0][2] = -in[0][2];
	out[1][0] = -in[1][0];
	out[1][1] = -in[1][1];
	out[1][2] = -in[1][2];
	out[2][0] = -in[2][0];
	out[2][1] = -in[2][1];
	out[2][2] = -in[2][2];
}

void MatrixSolve( const float mat[3][3], const vec3_t vec, vec3_t solution )
{
	float product[3][3];
	float transpose[3][3];
	float inverse[3][3];

	MatrixTranspose( mat, transpose );
	MatrixMultiply( transpose, mat, product );
	MatrixInverse( product, inverse );
	MatrixMultiply( inverse, transpose, product );
	MatrixVecMultiply( product, vec, solution );
}

void MatrixSolveColumns( const float mat[3][3], const float in[3][3], float out[3][3] )
{
	vec3_t in0;
	vec3_t in1;
	vec3_t in2;
	vec3_t out0;
	vec3_t out1;
	vec3_t out2;

	in0[0] = in[0][0];
	in0[1] = in[1][0];
	in0[2] = in[2][0];
	in1[0] = in[0][1];
	in1[1] = in[1][1];
	in1[2] = in[2][1];
	in2[0] = in[0][2];
	in2[1] = in[1][2];
	in2[2] = in[2][2];
	MatrixSolve( mat, in0, out0 );
	MatrixSolve( mat, in1, out1 );
	MatrixSolve( mat, in2, out2 );
	out[0][0] = out0[0];
	out[1][0] = out0[1];
	out[2][0] = out0[2];
	out[0][1] = out1[0];
	out[1][1] = out1[1];
	out[2][1] = out1[2];
	out[0][2] = out2[0];
	out[1][2] = out2[1];
	out[2][2] = out2[2];
}

void MatrixSolveRows( const float mat[3][3], const float in[3][3], float out[3][3] )
{
	float transpose[3][3];
	vec3_t in0;
	vec3_t in1;
	vec3_t in2;
	vec3_t out0;
	vec3_t out1;
	vec3_t out2;

	MatrixTranspose( mat, transpose );
	Vec3Copy( in[0], in0 );
	Vec3Copy( in[1], in1 );
	Vec3Copy( in[2], in2 );
	MatrixSolve( transpose, in0, out0 );
	MatrixSolve( transpose, in1, out1 );
	MatrixSolve( transpose, in2, out2 );
	Vec3Copy( out0, out[0] );
	Vec3Copy( out1, out[1] );
	Vec3Copy( out2, out[2] );
}

void MatrixTranspose( const float in[3][3], float out[3][3] )
{
	assert( in != out );
	out[0][0] = in[0][0];
	out[0][1] = in[1][0];
	out[0][2] = in[2][0];
	out[1][0] = in[0][1];
	out[1][1] = in[1][1];
	out[1][2] = in[2][1];
	out[2][0] = in[0][2];
	out[2][1] = in[1][2];
	out[2][2] = in[2][2];
}

void MatrixTranspose44( const float in[4][4], float out[4][4] )
{
	assert( in != out );
	out[0][0] = in[0][0];
	out[0][1] = in[1][0];
	out[0][2] = in[2][0];
	out[0][3] = in[3][0];
	out[1][0] = in[0][1];
	out[1][1] = in[1][1];
	out[1][2] = in[2][1];
	out[1][3] = in[3][1];
	out[2][0] = in[0][2];
	out[2][1] = in[1][2];
	out[2][2] = in[2][2];
	out[2][3] = in[3][2];
	out[3][0] = in[0][3];
	out[3][1] = in[1][3];
	out[3][2] = in[2][3];
	out[3][3] = in[3][3];
}

void MatrixInverse( const float in[3][3], float out[3][3] )
{
	float det;

	assert( in != out );
	det = ((in[2][2] * in[1][1] - in[2][1] * in[1][2]) * in[0][0] - (in[2][2] * in[0][1] - in[2][1] * in[0][2]) * in[1][0]) + (in[1][2] * in[0][1] - in[1][1] * in[0][2]) * in[2][0];
	assert( det );
	det = 1.0f / det;
	out[0][0] = (in[2][2] * in[1][1] - in[2][1] * in[1][2]) * det;
	out[0][1] = -(in[2][2] * in[0][1] - in[2][1] * in[0][2]) * det;
	out[0][2] = (in[1][2] * in[0][1] - in[1][1] * in[0][2]) * det;
	out[1][0] = -(in[2][2] * in[1][0] - in[2][0] * in[1][2]) * det;
	out[1][1] = (in[2][2] * in[0][0] - in[2][0] * in[0][2]) * det;
	out[1][2] = -(in[1][2] * in[0][0] - in[1][0] * in[0][2]) * det;
	out[2][0] = (in[2][1] * in[1][0] - in[2][0] * in[1][1]) * det;
	out[2][1] = -(in[2][1] * in[0][0] - in[2][0] * in[0][1]) * det;
	out[2][2] = (in[1][1] * in[0][0] - in[1][0] * in[0][1]) * det;
}

void MatrixInverseOrthogonal43( const float in[4][3], float out[4][3] )
{
	vec3_t origin;

	MatrixTranspose( in, out );
	Vec3Sub( vec3_origin, in[3], origin );
	MatrixTransformVector( origin, out, out[3] );
}

void MatrixInverse44( const float *mat, float *dst )
{
	float tmp[12];
	float src[16];
	float det;
	int i;

	assert( mat != dst );

	// transpose matrix
	for ( i = 0; i < 4; i++ )
	{
		src[i] = mat[i * 4];
		src[i + 4] = mat[i * 4 + 1];
		src[i + 8] = mat[i * 4 + 2];
		src[i + 12] = mat[i * 4 + 3];
	}
	// calculate pairs for first 8 elements (cofactors)
	tmp[0] = src[10] * src[15];
	tmp[1] = src[11] * src[14];
	tmp[2] = src[9] * src[15];
	tmp[3] = src[11] * src[13];
	tmp[4] = src[9] * src[14];
	tmp[5] = src[10] * src[13];
	tmp[6] = src[8] * src[15];
	tmp[7] = src[11] * src[12];
	tmp[8] = src[8] * src[14];
	tmp[9] = src[10] * src[12];
	tmp[10] = src[8] * src[13];
	tmp[11] = src[9] * src[12];
	// calculate first 8 elements (cofactors)
	dst[0] = tmp[0] * src[5] + tmp[3] * src[6] + tmp[4] * src[7];
	dst[0] -= tmp[1] * src[5] + tmp[2] * src[6] + tmp[5] * src[7];
	dst[1] = tmp[1] * src[4] + tmp[6] * src[6] + tmp[9] * src[7];
	dst[1] -= tmp[0] * src[4] + tmp[7] * src[6] + tmp[8] * src[7];
	dst[2] = tmp[2] * src[4] + tmp[7] * src[5] + tmp[10] * src[7];
	dst[2] -= tmp[3] * src[4] + tmp[6] * src[5] + tmp[11] * src[7];
	dst[3] = tmp[5] * src[4] + tmp[8] * src[5] + tmp[11] * src[6];
	dst[3] -= tmp[4] * src[4] + tmp[9] * src[5] + tmp[10] * src[6];
	dst[4] = tmp[1] * src[1] + tmp[2] * src[2] + tmp[5] * src[3];
	dst[4] -= tmp[0] * src[1] + tmp[3] * src[2] + tmp[4] * src[3];
	dst[5] = tmp[0] * src[0] + tmp[7] * src[2] + tmp[8] * src[3];
	dst[5] -= tmp[1] * src[0] + tmp[6] * src[2] + tmp[9] * src[3];
	dst[6] = tmp[3] * src[0] + tmp[6] * src[1] + tmp[11] * src[3];
	dst[6] -= tmp[2] * src[0] + tmp[7] * src[1] + tmp[10] * src[3];
	dst[7] = tmp[4] * src[0] + tmp[9] * src[1] + tmp[10] * src[2];
	dst[7] -= tmp[5] * src[0] + tmp[8] * src[1] + tmp[11] * src[2];
	// calculate pairs for second 8 elements (cofactors)
	tmp[0] = src[2] * src[7];
	tmp[1] = src[3] * src[6];
	tmp[2] = src[1] * src[7];
	tmp[3] = src[3] * src[5];
	tmp[4] = src[1] * src[6];
	tmp[5] = src[2] * src[5];
	tmp[6] = src[0] * src[7];
	tmp[7] = src[3] * src[4];
	tmp[8] = src[0] * src[6];
	tmp[9] = src[2] * src[4];
	tmp[10] = src[0] * src[5];
	tmp[11] = src[1] * src[4];
	// calculate second 8 elements (cofactors)
	dst[8] = tmp[0] * src[13] + tmp[3] * src[14] + tmp[4] * src[15];
	dst[8] -= tmp[1] * src[13] + tmp[2] * src[14] + tmp[5] * src[15];
	dst[9] = tmp[1] * src[12] + tmp[6] * src[14] + tmp[9] * src[15];
	dst[9] -= tmp[0] * src[12] + tmp[7] * src[14] + tmp[8] * src[15];
	dst[10] = tmp[2] * src[12] + tmp[7] * src[13] + tmp[10] * src[15];
	dst[10] -= tmp[3] * src[12] + tmp[6] * src[13] + tmp[11] * src[15];
	dst[11] = tmp[5] * src[12] + tmp[8] * src[13] + tmp[11] * src[14];
	dst[11] -= tmp[4] * src[12] + tmp[9] * src[13] + tmp[10] * src[14];
	dst[12] = tmp[2] * src[10] + tmp[5] * src[11] + tmp[1] * src[9];
	dst[12] -= tmp[4] * src[11] + tmp[0] * src[9] + tmp[3] * src[10];
	dst[13] = tmp[8] * src[11] + tmp[0] * src[8] + tmp[7] * src[10];
	dst[13] -= tmp[6] * src[10] + tmp[9] * src[11] + tmp[1] * src[8];
	dst[14] = tmp[6] * src[9] + tmp[11] * src[11] + tmp[3] * src[8];
	dst[14] -= tmp[10] * src[11] + tmp[2] * src[8] + tmp[7] * src[9];
	dst[15] = tmp[10] * src[10] + tmp[4] * src[8] + tmp[9] * src[9];
	dst[15] -= tmp[8] * src[9] + tmp[11] * src[10] + tmp[5] * src[8];

	// calculate determinant
	det = src[0] * dst[0] + src[1] * dst[1] + src[2] * dst[2] + src[3] * dst[3];
	assert( det );

	// calculate matrix inverse
	det = 1.0f / det;
	for ( i = 0; i < 16; i++ )
		dst[i] *= det;
}

void MatrixTransformVector44( const vec4_t vec, const float mat[4][4], vec4_t out )
{
	assert( vec != out );
	out[0] = vec[0] * mat[0][0] + vec[1] * mat[1][0] + vec[2] * mat[2][0] + vec[3] * mat[3][0];
	out[1] = vec[0] * mat[0][1] + vec[1] * mat[1][1] + vec[2] * mat[2][1] + vec[3] * mat[3][1];
	out[2] = vec[0] * mat[0][2] + vec[1] * mat[1][2] + vec[2] * mat[2][2] + vec[3] * mat[3][2];
	out[3] = vec[0] * mat[0][3] + vec[1] * mat[1][3] + vec[2] * mat[2][3] + vec[3] * mat[3][3];
}

void MatrixTransposeTransformVector( const vec3_t in1, const float in2[3][3], vec3_t out )
{
	assert( in1 != out );
	out[0] = in1[0] * in2[0][0] + in1[1] * in2[0][1] + in1[2] * in2[0][2];
	out[1] = in1[0] * in2[1][0] + in1[1] * in2[1][1] + in1[2] * in2[1][2];
	out[2] = in1[0] * in2[2][0] + in1[1] * in2[2][1] + in1[2] * in2[2][2];
}

void MatrixTransformVector43( const vec3_t in1, const float in2[4][3], vec3_t out )
{
	assert( in1 != out );
	out[0] = in1[0] * in2[0][0] + in1[1] * in2[1][0] + in1[2] * in2[2][0] + in2[3][0];
	out[1] = in1[0] * in2[0][1] + in1[1] * in2[1][1] + in1[2] * in2[2][1] + in2[3][1];
	out[2] = in1[0] * in2[0][2] + in1[1] * in2[1][2] + in1[2] * in2[2][2] + in2[3][2];
}

void MatrixTransposeTransformVector43( const vec3_t in1, const float in2[4][3], vec3_t out )
{
	vec3_t temp;

	assert( in1 != out );
	Vec3Sub( in1, in2[3], temp );
	out[0] = in2[0][0] * temp[0] + in2[0][1] * temp[1] + in2[0][2] * temp[2];
	out[1] = in2[1][0] * temp[0] + in2[1][1] * temp[1] + in2[1][2] * temp[2];
	out[2] = in2[2][0] * temp[0] + in2[2][1] * temp[1] + in2[2][2] * temp[2];
}

void MatrixTransformVector43Equals( vec3_t v, const float matrix[4][3] ) {
	vec2_t transformed;

	transformed[0] = v[0] * matrix[0][0] + v[1] * matrix[1][0] +
		v[2] * matrix[2][0] + matrix[3][0];
	transformed[1] = v[0] * matrix[0][1] + v[1] * matrix[1][1] +
		v[2] * matrix[2][1] + matrix[3][1];
	v[2] = v[0] * matrix[0][2] + v[1] * matrix[1][2] +
		v[2] * matrix[2][2] + matrix[3][2];
	v[0] = transformed[0];
	v[1] = transformed[1];
}

void VectorAngleMultiply( vec3_t vec, float angle )
{
	float x;
	float y;
	float temp;

	FastSinCos( angle * (M_PI / 180.0f), &y, &x );
	temp = vec[0] * x - vec[1] * y;
	vec[1] = vec[1] * x + vec[0] * y;
	vec[0] = temp;
}

void QuatInverse( const vec4_t in, vec4_t out ) {
	out[0] = -in[0];
	out[1] = -in[1];
	out[2] = -in[2];
	out[3] = in[3];
}

void UnitQuatToAxis( const vec4_t quat, vec3_t axis[3] )
{
	float xx, xy, xz, xw;
	float yy, yz, yw;
	float zz, zw;
	float scaledX, scaledY, scaledZ;

	vassert( Vec4IsNormalized( quat ), "%s", va( "%g %g %g %g", quat[0], quat[1], quat[2], quat[3] ) );
	scaledX = quat[0] + quat[0];
	xx = scaledX * quat[0];
	xy = scaledX * quat[1];
	xz = scaledX * quat[2];
	xw = scaledX * quat[3];
	scaledY = quat[1] + quat[1];
	yy = scaledY * quat[1];
	yz = scaledY * quat[2];
	yw = scaledY * quat[3];
	scaledZ = quat[2] + quat[2];
	zw = scaledZ * quat[3];
	zz = scaledZ * quat[2];

	axis[0][0] = 1.0f - (yy + zz);
	axis[0][1] = xy + zw;
	axis[0][2] = xz - yw;
	axis[1][0] = xy - zw;
	axis[1][1] = 1.0f - (xx + zz);
	axis[1][2] = yz + xw;
	axis[2][0] = xz + yw;
	axis[2][1] = yz - xw;
	axis[2][2] = 1.0f - (xx + yy);
}

void UnitQuatToForward( const vec4_t quat, vec3_t forward )
{
	vassert( Vec4IsNormalized( quat ), "%s", va( "%g %g %g %g", quat[0], quat[1], quat[2], quat[3] ) );
	forward[0] = 1.0f - 2.0f * (quat[1] * quat[1] + quat[2] * quat[2]);
	forward[1] = 2.0f * (quat[0] * quat[1] + quat[2] * quat[3]);
	forward[2] = 2.0f * (quat[0] * quat[2] - quat[1] * quat[3]);
}

void QuatSlerp( const vec4_t from, const vec4_t to, float frac, vec4_t result )
{
	static const float MYLERPDOTLIMIT = 0.95f;
	float dot;
	bool dotWasNeg;
	float scaleFrom;
	float scaleTo;

	dot = Vec4Dot( from, to );
	if ( dot < 0.0f )
	{
		dotWasNeg = true;
		dot *= -1.0f;
	}
	else
	{
		dotWasNeg = false;
	}
	if ( dot > MYLERPDOTLIMIT )
	{
		scaleFrom = 1.0f - frac;
		scaleTo = frac;
	}
	else
	{
		float sinTheta;
		float theta;

		theta = acosf( dot );
		sinTheta = sinf( theta );
		scaleFrom = sinf( 1.0f - frac * theta ) / sinTheta;
		scaleTo = sinf( frac * theta ) / sinTheta;
	}
	if ( dotWasNeg )
	{
		result[0] = scaleFrom * from[0] + (scaleTo * to[0] * -1.0f);
		result[1] = scaleFrom * from[1] + (scaleTo * to[1] * -1.0f);
		result[2] = scaleFrom * from[2] + (scaleTo * to[2] * -1.0f);
		result[3] = scaleFrom * from[3] + (scaleTo * to[3] * -1.0f);
	}
	else
	{
		result[0] = scaleFrom * from[0] + scaleTo * to[0];
		result[1] = scaleFrom * from[1] + scaleTo * to[1];
		result[2] = scaleFrom * from[2] + scaleTo * to[2];
		result[3] = scaleFrom * from[3] + scaleTo * to[3];
	}
}

float QuatEigenTrace( vec4_t quat ) {
	float xx, yy, zz, magSq;

	xx = quat[0] * quat[0];
	yy = quat[1] * quat[1];
	zz = quat[2] * quat[2];
	magSq = xx + yy + zz + quat[3] * quat[3];
	if ( magSq != 0.0f ) {
		magSq = 1.0f / magSq;
		xx *= magSq;
		yy *= magSq;
		zz *= magSq;
		return xx + yy + zz;
	}
	return 0.0f;
}

float AngleEigenTrace( float degrees ) {
	double s = sin( degrees * ( M_PI / 180.0f ) );

	return (float)( s * s );
}

float QuatRatioEigenTrace( const vec4_t a, const vec4_t b ) {
	vec4_t conj, delta;

	QuatInverse( b, conj );
	QuatMultiply( a, conj, delta );
	return QuatEigenTrace( delta );
}

float RotationToYaw( const vec2_t rot )
{
	float zz;
	float r;
	float yaw;

	zz = rot[0] * rot[0];
	r = rot[1] * rot[1] + zz;
	assert( r );
	r = 2.0f / r;
	yaw = atan2( rot[0] * rot[1] * r, 1.0f - zz * r ) * (180.0f / M_PI);
	return yaw;
}

void AngleAxisToQuat( float angle, const vec3_t axis, vec4_t quat )
{
	float s;

	angle = angle * (M_PI / 360.0f);
	FastSinCos( angle, &s, &quat[3] );
	Vec3Scale( axis, s, quat );
}

void MatrixRotationX( float mat[3][3], float angle )
{
	float c, s;

	FastSinCos( DEG2RAD( angle ), &s, &c );
	mat[0][0] = 1.0f;
	mat[0][1] = 0.0f;
	mat[0][2] = 0.0f;
	mat[1][0] = 0.0f;
	mat[1][1] = c;
	mat[1][2] = -s;
	mat[2][0] = 0.0f;
	mat[2][1] = s;
	mat[2][2] = c;
}

void MatrixRotationY( float mat[3][3], float angle )
{
	float c, s;

	FastSinCos( angle * (M_PI / 180.0f), &s, &c );
	mat[0][0] = c;
	mat[0][1] = 0.0f;
	mat[0][2] = s;
	mat[1][0] = 0.0f;
	mat[1][1] = 1.0f;
	mat[1][2] = 0.0f;
	mat[2][0] = -s;
	mat[2][1] = 0.0f;
	mat[2][2] = c;
}

void MatrixRotationZ( float mat[3][3], float angle )
{
	float c, s;

	FastSinCos( angle * (M_PI / 180.0f), &s, &c );
	mat[0][0] = c;
	mat[0][1] = -s;
	mat[0][2] = 0.0f;
	mat[1][0] = s;
	mat[1][1] = c;
	mat[1][2] = 0.0f;
	mat[2][0] = 0.0f;
	mat[2][1] = 0.0f;
	mat[2][2] = 1.0f;
}

void FinitePerspectiveMatrix( float mtx[4][4], float tanHalfFovX, float tanHalfFovY, float zNear, float zFar )
{
	assert( mtx );
	assertMsg( zNear > 0.0f, "%g, %g", zNear, 0.0f );
	assertMsg( zFar > zNear, "%g, %g", zFar, zNear );
	memset( mtx, 0, sizeof( float[4][4] ) );
	mtx[0][0] = 1.0f / tanHalfFovX;
	mtx[1][1] = 1.0f / tanHalfFovY;
	mtx[2][2] = -zFar / (zNear - zFar);
	mtx[2][3] = 1.0f;
	mtx[3][2] = (zNear * zFar) / (zNear - zFar);
}

void InfinitePerspectiveMatrix( float mtx[4][4], float tanHalfFovX, float tanHalfFovY, float zNear )
{
	float invLedgeScale;

	assert( mtx );
	assert( zNear > 0 );
	memset( mtx, 0, sizeof( float[4][4] ) );
	invLedgeScale = 0.99951171875f;
	mtx[0][0] = invLedgeScale / tanHalfFovX;
	mtx[1][1] = invLedgeScale / tanHalfFovY;
	mtx[2][2] = invLedgeScale;
	mtx[2][3] = 1.0f;
	mtx[3][2] = -zNear * invLedgeScale;
}

void OrthographicMatrix( float mtx[4][4], float width, float height, float depth )
{
	assert( mtx );
	assert( width != 0 );
	assert( height != 0 );
	assert( depth != 0 );
	memset( mtx, 0, sizeof( float[4][4] ) );
	mtx[0][0] = 2.0f / width;
	mtx[1][1] = 2.0f / height;
	mtx[2][2] = 0.5f / depth;
	mtx[3][2] = 0.5f;
	mtx[3][3] = 1.0f;
}

void MatrixForViewer( float mtx[4][4], const vec3_t origin, const vec3_t axis[3] )
{
	assert( mtx );
	assert( origin );
	assert( axis );
	mtx[0][0] = -axis[1][0];
	mtx[1][0] = -axis[1][1];
	mtx[2][0] = -axis[1][2];
	mtx[3][0] = -(origin[0] * mtx[0][0] + origin[1] * mtx[1][0] + origin[2] * mtx[2][0]);
	mtx[0][1] = axis[2][0];
	mtx[1][1] = axis[2][1];
	mtx[2][1] = axis[2][2];
	mtx[3][1] = -(origin[0] * mtx[0][1] + origin[1] * mtx[1][1] + origin[2] * mtx[2][1]);
	mtx[0][2] = axis[0][0];
	mtx[1][2] = axis[0][1];
	mtx[2][2] = axis[0][2];
	mtx[3][2] = -(origin[0] * mtx[0][2] + origin[1] * mtx[1][2] + origin[2] * mtx[2][2]);
	mtx[0][3] = 0.0f;
	mtx[1][3] = 0.0f;
	mtx[2][3] = 0.0f;
	mtx[3][3] = 1.0f;
}

float LerpAngle( float from, float to, float frac )
{
	return AngleNormalize180( to - from ) * frac + from;
}

void AnglesSubtract( const vec3_t v1, const vec3_t v2, vec3_t v3 ) {
	v3[0] = AngleSubtract( v1[0], v2[0] );
	v3[1] = AngleSubtract( v1[1], v2[1] );
	v3[2] = AngleSubtract( v1[2], v2[2] );
}

float AngleNormalize360( const float angle )
{
	float scaledAngle;
	float result;
	float result2;

	scaledAngle = angle * (1.0f / 360.0f);
	result = (scaledAngle - floor( scaledAngle )) * 360.0f;
	result2 = result - 360.0f;
	return I_fsel( result2, result2, result );
}

float AngleDelta( float angle1, float angle2 ) {
	return AngleNormalize180( angle1 - angle2 );
}

float RadiusFromBounds( const vec3_t mins, const vec3_t maxs )
{
	return I_sqrt( RadiusFromBoundsSq( mins, maxs ) );
}

float RadiusFromBounds2D( const vec2_t mins, const vec2_t maxs )
{
	return I_sqrt( RadiusFromBounds2DSq( mins, maxs ) );
}

float RadiusFromBoundsSq( const vec3_t mins, const vec3_t maxs ) {
	int i;
	vec3_t corner;
	float a, b;

	for ( i = 0; i < 3; i++ ) {
		a = I_fabs( mins[i] );
		b = I_fabs( maxs[i] );
		corner[i] = a > b ? a : b;
	}
	return Vec3LengthSq( corner );
}

float RadiusFromBounds2DSq( const vec2_t mins, const vec2_t maxs )
{
	int i;
	vec2_t corner;
	float a, b;

	for ( i = 0; i < 2; i++ )
	{
		a = I_fabs( mins[i] );
		b = I_fabs( maxs[i] );
		corner[i] = a > b ? a : b;
	}
	return Vec2LengthSq( corner );
}

void ExtendBounds( vec3_t mins, vec3_t maxs, const vec3_t offset )
{
	if ( offset[0] > 0.0f )
		maxs[0] += offset[0];
	else
		mins[0] += offset[0];
	if ( offset[1] > 0.0f )
		maxs[1] += offset[1];
	else
		mins[1] += offset[1];
	if ( offset[2] > 0.0f )
		maxs[2] += offset[2];
	else
		mins[2] += offset[2];
}

void ExpandBoundsToWidth( vec3_t mins, vec3_t maxs )
{
	vec3_t size;
	float width;
	float diff;

	assert( maxs[0] >= mins[0] );
	assert( maxs[1] >= mins[1] );
	assert( maxs[2] >= mins[2] );
	Vec3Sub( maxs, mins, size );
	width = I_fmax( size[0], size[1] );
	if ( width > size[2] )
	{
		diff = (width - size[2]) * 0.5f;
		mins[2] -= diff;
		maxs[2] += diff;
	}
}

void ShrinkBoundsToHeight( vec3_t mins, vec3_t maxs )
{
	vec3_t size;
	float diff;

	assertMsg( maxs[0] >= mins[0], "%g, %g", maxs[0], mins[0] );
	assertMsg( maxs[1] >= mins[1], "%g, %g", maxs[1], mins[1] );
	assertMsg( maxs[2] >= mins[2], "%g, %g", maxs[2], mins[2] );
	Vec3Sub( maxs, mins, size );
	if ( size[0] > size[2] )
	{
		diff = (size[0] - size[2]) * 0.5f;
		mins[0] += diff;
		maxs[0] -= diff;
	}
	if ( size[1] > size[2] )
	{
		diff = (size[1] - size[2]) * 0.5f;
		mins[1] += diff;
		maxs[1] -= diff;
	}
}

void ClearBounds( vec3_t mins, vec3_t maxs )
{
	Vec3Set( mins, 131072.0f, 131072.0f, 131072.0f );
	Vec3Set( maxs, -131072.0f, -131072.0f, -131072.0f );
}

bool IsClearedBounds( const vec3_t mins, const vec3_t maxs )
{
	if ( mins[0] != 131072.0f || mins[1] != 131072.0f || mins[2] != 131072.0f )
		return false;
	if ( maxs[0] != -131072.0f || maxs[1] != -131072.0f || maxs[2] != -131072.0f )
		return false;
	return true;
}

void ClearBounds2D( vec2_t mins, vec2_t maxs )
{
	Vec2Set( mins, 131072.0f, 131072.0f );
	Vec2Set( maxs, -131072.0f, -131072.0f );
}

void AddPointToBounds( const vec3_t v, vec3_t mins, vec3_t maxs ) {
	if ( v[0] < mins[0] ) {
		mins[0] = v[0];
	}
	if ( v[0] > maxs[0] ) {
		maxs[0] = v[0];
	}
	if ( v[1] < mins[1] ) {
		mins[1] = v[1];
	}
	if ( v[1] > maxs[1] ) {
		maxs[1] = v[1];
	}
	if ( v[2] < mins[2] ) {
		mins[2] = v[2];
	}
	if ( v[2] > maxs[2] ) {
		maxs[2] = v[2];
	}
}

void AddPointToBounds2D( const vec2_t v, vec2_t mins, vec2_t maxs )
{
	if ( v[0] < mins[0] )
		mins[0] = v[0];
	if ( v[0] > maxs[0] )
		maxs[0] = v[0];
	if ( v[1] < mins[1] )
		mins[1] = v[1];
	if ( v[1] > maxs[1] )
		maxs[1] = v[1];
}

int PointInBounds( const vec3_t v, const vec3_t mins, const vec3_t maxs )
{
	assert( v );
	assert( mins );
	assert( maxs );
	if ( v[0] < mins[0] || v[0] > maxs[0] )
		return 0;
	if ( v[1] < mins[1] || v[1] > maxs[1] )
		return 0;
	if ( v[2] < mins[2] || v[2] > maxs[2] )
		return 0;
	return 1;
}

int PointInBounds2D( const vec2_t v, const vec2_t mins, const vec2_t maxs )
{
	assert( v );
	assert( mins );
	assert( maxs );
	if ( v[0] < mins[0] || v[0] > maxs[0] )
		return 0;
	if ( v[1] < mins[1] || v[1] > maxs[1] )
		return 0;
	return 1;
}

int BoundsOverlap( const vec3_t mins0, const vec3_t maxs0, const vec3_t mins1, const vec3_t maxs1 )
{
	if ( mins0[0] > maxs1[0] || mins1[0] > maxs0[0] )
		return 0;
	if ( mins0[1] > maxs1[1] || mins1[1] > maxs0[1] )
		return 0;
	if ( mins0[2] > maxs1[2] || mins1[2] > maxs0[2] )
		return 0;
	return 1;
}

int BoundsOverlap2D( const vec2_t mins0, const vec2_t maxs0, const vec2_t mins1, const vec2_t maxs1 )
{
	if ( mins0[0] > maxs1[0] || mins1[0] > maxs0[0] )
		return 0;
	if ( mins0[1] > maxs1[1] || mins1[1] > maxs0[1] )
		return 0;
	return 1;
}

int BoundsOverlapEpsilon( const vec3_t mins0, const vec3_t maxs0, const vec3_t mins1, const vec3_t maxs1, float epsilon )
{
	if ( mins0[0] > maxs1[0] + epsilon || mins1[0] > maxs0[0] + epsilon )
		return 0;
	if ( mins0[1] > maxs1[1] + epsilon || mins1[1] > maxs0[1] + epsilon )
		return 0;
	if ( mins0[2] > maxs1[2] + epsilon || mins1[2] > maxs0[2] + epsilon )
		return 0;
	return 1;
}

int BoundsOverlapEpsilon2D( const vec2_t mins0, const vec2_t maxs0, const vec2_t mins1, const vec2_t maxs1, float epsilon )
{
	if ( mins0[0] > maxs1[0] + epsilon || mins1[0] > maxs0[0] + epsilon )
		return 0;
	if ( mins0[1] > maxs1[1] + epsilon || mins1[1] > maxs0[1] + epsilon )
		return 0;
	return 1;
}

void ExpandBounds( const vec3_t addedmins, const vec3_t addedmaxs, vec3_t mins, vec3_t maxs )
{
	if ( mins[0] > addedmins[0] )
		mins[0] = addedmins[0];
	if ( maxs[0] < addedmaxs[0] )
		maxs[0] = addedmaxs[0];
	if ( mins[1] > addedmins[1] )
		mins[1] = addedmins[1];
	if ( maxs[1] < addedmaxs[1] )
		maxs[1] = addedmaxs[1];
	if ( mins[2] > addedmins[2] )
		mins[2] = addedmins[2];
	if ( maxs[2] < addedmaxs[2] )
		maxs[2] = addedmaxs[2];
}

void ExpandBounds2D( const vec2_t mins, const vec2_t maxs, vec2_t outMins, vec2_t outMaxs )
{
	if ( outMins[0] > mins[0] )
		outMins[0] = mins[0];
	if ( outMaxs[0] < maxs[0] )
		outMaxs[0] = maxs[0];
	if ( outMins[1] > mins[1] )
		outMins[1] = mins[1];
	if ( outMaxs[1] < maxs[1] )
		outMaxs[1] = maxs[1];
}

float BoundsVolume( const vec3_t mins, const vec3_t maxs )
{
	return (maxs[0] - mins[0]) * (maxs[1] - mins[1]) * (maxs[2] - mins[2]);
}

void GetRotatedBounds( const vec3_t baseBounds[2], const vec3_t origin, const vec3_t axis[3], vec3_t rotatedBounds[2] )
{
	int axisIndex;
	int offset;

	for ( axisIndex = 0; axisIndex < 3; axisIndex++ )
	{
		rotatedBounds[0][axisIndex] = origin[axisIndex];
		rotatedBounds[1][axisIndex] = origin[axisIndex];
		offset = FloatAsInt( &axis[0][axisIndex] ) < 0 ? sizeof( vec3_t ) : 0;
		rotatedBounds[0][axisIndex] += ( (const float *)( (const char *)baseBounds + offset ) )[0] * axis[0][axisIndex];
		rotatedBounds[1][axisIndex] += *(const float *)( (const char *)&baseBounds[1][0] - offset ) * axis[0][axisIndex];
		offset = FloatAsInt( &axis[1][axisIndex] ) < 0 ? sizeof( vec3_t ) : 0;
		rotatedBounds[0][axisIndex] += ( (const float *)( (const char *)baseBounds + offset ) )[1] * axis[1][axisIndex];
		rotatedBounds[1][axisIndex] += *(const float *)( (const char *)&baseBounds[1][1] - offset ) * axis[1][axisIndex];
		offset = FloatAsInt( &axis[2][axisIndex] ) < 0 ? sizeof( vec3_t ) : 0;
		rotatedBounds[0][axisIndex] += ( (const float *)( (const char *)baseBounds + offset ) )[2] * axis[2][axisIndex];
		rotatedBounds[1][axisIndex] += *(const float *)( (const char *)&baseBounds[1][2] - offset ) * axis[2][axisIndex];
	}
}

void AxisClear( vec3_t axis[3] ) {
	axis[0][0] = 1;
	axis[0][1] = 0;
	axis[0][2] = 0;
	axis[1][0] = 0;
	axis[1][1] = 1;
	axis[1][2] = 0;
	axis[2][0] = 0;
	axis[2][1] = 0;
	axis[2][2] = 1;
}

void AxisCopy( vec3_t in[3], vec3_t out[3] ) {
	Vec3Copy( in[0], out[0] );
	Vec3Copy( in[1], out[1] );
	Vec3Copy( in[2], out[2] );
}

void AxisTranspose( const vec3_t in[3], vec3_t out[3] )
{
	assert( in != out );
	out[0][0] = in[0][0];
	out[0][1] = in[1][0];
	out[0][2] = in[2][0];
	out[1][0] = in[0][1];
	out[1][1] = in[1][1];
	out[1][2] = in[2][1];
	out[2][0] = in[0][2];
	out[2][1] = in[1][2];
	out[2][2] = in[2][2];
}

void AxisTransformVector( const vec3_t axis[3], float x, float y, float z, vec3_t out )
{
	out[0] = x * axis[0][0] + y * axis[1][0] + z * axis[2][0];
	out[1] = x * axis[0][1] + y * axis[1][1] + z * axis[2][1];
	out[2] = x * axis[0][2] + y * axis[1][2] + z * axis[2][2];
}

void AxisTransformVec3( const vec3_t axes[3], const vec3_t vec, vec3_t out )
{
	out[0] = vec[0] * axes[0][0] + vec[1] * axes[1][0] + vec[2] * axes[2][0];
	out[1] = vec[0] * axes[0][1] + vec[1] * axes[1][1] + vec[2] * axes[2][1];
	out[2] = vec[0] * axes[0][2] + vec[1] * axes[1][2] + vec[2] * axes[2][2];
}

void YawToAxis( float yaw, vec3_t axis[3] ) {
	vec3_t right;

	YawVectors( yaw, axis[0], right );
	axis[2][0] = 0;
	axis[2][1] = 0;
	axis[2][2] = 1;
	Vec3Sub( vec3_origin, right, axis[1] );
}

void AxisToAngles( const vec3_t axis[3], vec3_t angles )
{
	vec3_t right;
	float rad;
	float fSin;
	float fCos;
	float temp;
	float pitch;

	vectoangles( axis[0], angles );
	Vec3Copy( axis[1], right );
	rad = DEG2RAD( -angles[1] );
	FastSinCos( rad, &fSin, &fCos );
	temp = fCos * right[0] - fSin * right[1];
	right[1] = fSin * right[0] + fCos * right[1];
	rad = DEG2RAD( -angles[0] );
	FastSinCos( rad, &fSin, &fCos );
	right[0] = fSin * right[2] + fCos * temp;
	right[2] = fCos * right[2] - fSin * temp;
	pitch = vectosignedpitch( right );
	if ( right[1] < 0.0f )
		angles[2] = pitch + (pitch < 0.0f ? 180.0f : -180.0f);
	else
		angles[2] = -pitch;
}

void Axis4ToAngles( const float axis[4][4], vec3_t angles )
{
	vec4_t right;
	float rad;
	float fSin;
	float fCos;
	float temp;
	float pitch;

	vectoangles( axis[0], angles );
	Vec4Copy( axis[1], right );
	rad = DEG2RAD( -angles[1] );
	FastSinCos( rad, &fSin, &fCos );
	temp = fCos * right[0] - fSin * right[1];
	right[1] = fSin * right[0] + fCos * right[1];
	rad = DEG2RAD( -angles[0] );
	FastSinCos( rad, &fSin, &fCos );
	right[0] = fSin * right[2] + fCos * temp;
	right[2] = fCos * right[2] - fSin * temp;
	pitch = vectosignedpitch( right );
	if ( right[1] < 0.0f )
		angles[2] = pitch + (pitch < 0.0f ? 180.0f : -180.0f);
	else
		angles[2] = -pitch;
}

int IntersectPlanes( const float *plane[3], vec3_t xyz )
{
	double determinantTerm[3];
	double determinant;
	double invDeterminant;

	determinantTerm[0] = plane[0][0] * (plane[1][1] * plane[2][2] - plane[2][1] * plane[1][2]);
	determinantTerm[1] = plane[1][0] * (plane[2][1] * plane[0][2] - plane[0][1] * plane[2][2]);
	determinantTerm[2] = plane[2][0] * (plane[0][1] * plane[1][2] - plane[1][1] * plane[0][2]);
	determinant = determinantTerm[0] + determinantTerm[1] + determinantTerm[2];
	if ( fabs( determinant ) < 0.001f )
		return 0;
	invDeterminant = 1.0 / determinant;
	determinantTerm[0] = plane[0][3] * (plane[1][1] * plane[2][2] - plane[2][1] * plane[1][2]);
	determinantTerm[1] = plane[1][3] * (plane[2][1] * plane[0][2] - plane[0][1] * plane[2][2]);
	determinantTerm[2] = plane[2][3] * (plane[0][1] * plane[1][2] - plane[1][1] * plane[0][2]);
	xyz[0] = (determinantTerm[0] + determinantTerm[1] + determinantTerm[2]) * invDeterminant;
	determinantTerm[0] = plane[0][3] * (plane[1][2] * plane[2][0] - plane[2][2] * plane[1][0]);
	determinantTerm[1] = plane[1][3] * (plane[2][2] * plane[0][0] - plane[0][2] * plane[2][0]);
	determinantTerm[2] = plane[2][3] * (plane[0][2] * plane[1][0] - plane[1][2] * plane[0][0]);
	xyz[1] = (determinantTerm[0] + determinantTerm[1] + determinantTerm[2]) * invDeterminant;
	determinantTerm[0] = plane[0][3] * (plane[1][0] * plane[2][1] - plane[2][0] * plane[1][1]);
	determinantTerm[1] = plane[1][3] * (plane[2][0] * plane[0][1] - plane[0][0] * plane[2][1]);
	determinantTerm[2] = plane[2][3] * (plane[0][0] * plane[1][1] - plane[1][0] * plane[0][1]);
	xyz[2] = (determinantTerm[0] + determinantTerm[1] + determinantTerm[2]) * invDeterminant;
	return 1;
}

void SnapPointToIntersectingPlanes( const float *planes[3], vec3_t xyz, float snapGrid, float snapEpsilon )
{
	int axis;
	int planeIndex;
	vec3_t snapped;
	float baseError;
	float snapError;
	float maxBaseError;
	float maxSnapError;
	float rounded;

	for ( axis = 0; axis < 3; axis++ )
	{
		rounded = FastRound( xyz[axis] / snapGrid ) * snapGrid;
		if ( I_fabs( rounded - xyz[axis] ) < snapEpsilon )
			snapped[axis] = rounded;
		else
			snapped[axis] = xyz[axis];
	}

	if ( Vec3Compare( snapped, xyz ) )
		return;

	maxSnapError = 0.0f;
	maxBaseError = snapEpsilon;
	for ( planeIndex = 0; planeIndex < 3; planeIndex++ )
	{
		snapError = I_fabs( Vec3Dot( planes[planeIndex], snapped ) - planes[planeIndex][3] );
		if ( maxSnapError < snapError )
			maxSnapError = snapError;
		baseError = I_fabs( Vec3Dot( planes[planeIndex], xyz ) - planes[planeIndex][3] );
		if ( maxBaseError < baseError )
			maxBaseError = baseError;
	}

	if ( maxSnapError < maxBaseError )
		Vec3Copy( snapped, xyz );
}

void SnapPointToPlanes( const float (*planes)[4], int planeCount, vec3_t xyz, float snapGrid, float snapEpsilon )
{
	int axis;
	int planeIndex;
	vec3_t snapped;
	float dist;
	float baseError;
	float snapError;
	float maxBaseError;
	float maxSnapError;
	float rounded;

	for ( planeIndex = 0; planeIndex < planeCount; planeIndex++ )
	{
		dist = Vec3Dot( xyz, planes[planeIndex] ) - planes[planeIndex][3];
		if ( dist <= snapEpsilon && -snapEpsilon <= dist )
			Vec3Mad( xyz, -dist, planes[planeIndex], xyz );
	}

	for ( axis = 0; axis < 3; axis++ )
	{
		rounded = FastRound( xyz[axis] / snapGrid ) * snapGrid;
		if ( I_fabs( rounded - xyz[axis] ) < snapEpsilon )
			snapped[axis] = rounded;
		else
			snapped[axis] = xyz[axis];
	}

	if ( Vec3Compare( snapped, xyz ) )
		return;

	maxSnapError = 0.0f;
	maxBaseError = snapEpsilon;
	for ( planeIndex = 0; planeIndex < planeCount; planeIndex++ )
	{
		snapError = I_fabs( Vec3Dot( planes[planeIndex], snapped ) - planes[planeIndex][3] );
		if ( maxSnapError < snapError )
			maxSnapError = snapError;
		baseError = I_fabs( Vec3Dot( planes[planeIndex], snapped ) - planes[planeIndex][3] );
		if ( maxBaseError < baseError )
			maxBaseError = baseError;
	}

	if ( maxSnapError < maxBaseError )
		Vec3Copy( snapped, xyz );
}

int ProjectedWindingContainsCoplanarPoint( const vec3_t verts[], int vertCount, int x, int y, const vec3_t point )
{
	int vertIndex;
	int vertIndexPrev;
	vec2_t edgeNormal;
	vec2_t pointDelta;
	float projectionDist;

	vertIndexPrev = vertCount - 1;
	for ( vertIndex = 0; vertIndex < vertCount; vertIndexPrev = vertIndex++ )
	{
		edgeNormal[0] = verts[vertIndex][y] - verts[vertIndexPrev][y];
		edgeNormal[1] = verts[vertIndexPrev][x] - verts[vertIndex][x];
		pointDelta[0] = point[x] - verts[vertIndexPrev][x];
		pointDelta[1] = point[y] - verts[vertIndexPrev][y];
		projectionDist = Vec2Dot( pointDelta, edgeNormal );
		if ( projectionDist < 0.0f )
			return 0;
	}
	return 1;
}

int ProjectedWindingContainsCoplanarPointEpsilon( const vec3_t verts[], int vertCount, int x, int y, const vec3_t point, float epsilon )
{
	int vertIndex;
	int vertIndexPrev;
	vec2_t edgeNormal;
	vec2_t pointDelta;
	float projectionDist;

	vertIndexPrev = vertCount - 1;
	for ( vertIndex = 0; vertIndex < vertCount; vertIndexPrev = vertIndex++ )
	{
		edgeNormal[0] = verts[vertIndex][y] - verts[vertIndexPrev][y];
		edgeNormal[1] = verts[vertIndexPrev][x] - verts[vertIndex][x];
		pointDelta[0] = point[x] - verts[vertIndexPrev][x];
		pointDelta[1] = point[y] - verts[vertIndexPrev][y];
		projectionDist = Vec2Dot( pointDelta, edgeNormal );
		if ( projectionDist < 0.0f && projectionDist * projectionDist > Vec2LengthSq( edgeNormal ) * epsilon )
			return 0;
	}
	return 1;
}

int ProjectedWindingSegmentFractionToEdge( const vec3_t verts[], int vertCount, int x, int y, const vec3_t point, const vec3_t centroid, float *fracToEdge )
{
	int vertIndex;
	int vertIndexPrev;
	vec2_t edgeNormal;
	vec2_t pointDelta;
	vec2_t centroidDelta;
	float projectionDist;
	float centroidDist;
	float fraction;
	float minFrac;
	int outside;

	minFrac = FLT_MAX;
	outside = 0;
	vertIndexPrev = vertCount - 1;
	for ( vertIndex = 0; vertIndex < vertCount; vertIndexPrev = vertIndex++ )
	{
		edgeNormal[0] = verts[vertIndex][y] - verts[vertIndexPrev][y];
		edgeNormal[1] = verts[vertIndexPrev][x] - verts[vertIndex][x];
		pointDelta[0] = point[x] - verts[vertIndexPrev][x];
		pointDelta[1] = point[y] - verts[vertIndexPrev][y];
		projectionDist = Vec2Dot( pointDelta, edgeNormal );
		if ( projectionDist < 0.0f )
		{
			centroidDelta[0] = centroid[x] - verts[vertIndexPrev][x];
			centroidDelta[1] = centroid[y] - verts[vertIndexPrev][y];
			centroidDist = Vec2Dot( centroidDelta, edgeNormal );
			if ( centroidDist < 0.0f )
				continue;
			fraction = centroidDist / (centroidDist - projectionDist);
			minFrac = I_fmin( fraction, minFrac );
			outside = 1;
		}
	}
	*fracToEdge = minFrac;
	return outside;
}

int PlaneFromPoints( vec4_t plane, const vec3_t v0, const vec3_t v1, const vec3_t v2 )
{
	vec3_t v1_v0, v2_v0;
	float lengthSquared;
	float length;

	Vec3Sub( v1, v0, v1_v0 );
	Vec3Sub( v2, v0, v2_v0 );
	Vec3Cross( v2_v0, v1_v0, plane );
	lengthSquared = Vec3LengthSq( plane );
	if ( lengthSquared < 2.0f )
	{
		if ( lengthSquared == 0.0f )
			return 0;
		if ( lengthSquared <= Vec3LengthSq( v1_v0 ) * Vec3LengthSq( v2_v0 ) * (0.001f * 0.001f) )
		{
			Vec3Sub( v2, v1, v1_v0 );
			Vec3Sub( v0, v1, v2_v0 );
			Vec3Cross( v2_v0, v1_v0, plane );
			if ( lengthSquared <= Vec3LengthSq( v1_v0 ) * Vec3LengthSq( v2_v0 ) * (0.001f * 0.001f) )
				return 0;
		}
	}
	length = I_sqrt( lengthSquared );
	plane[0] /= length;
	plane[1] /= length;
	plane[2] /= length;
	plane[3] = Vec3Dot( v0, plane );
	return 1;
}

void ProjectPointOnPlane( const vec3_t p, const vec3_t normal, vec3_t dst )
{
	float d;

	vassert( Vec3IsNormalized( normal ), "%s", va( "(%g %g %g) len %g", normal[0], normal[1], normal[2], Vec3Length( normal ) ) );
	d = -Vec3Dot( normal, p );
	Vec3Mad( p, d, normal, dst );
}

#pragma warning( disable: 4035 )

__declspec( naked ) int BoxOnPlaneSide( const vec3_t emins, const vec3_t emaxs, const struct cplane_s *p )
{
	static int bops_initialized;
	static int Ljmptab[8];

	__asm {

		push ebx

		cmp bops_initialized, 1
		je  initialized
		mov bops_initialized, 1

		mov Ljmptab[0*4], offset Lcase0
		mov Ljmptab[1*4], offset Lcase1
		mov Ljmptab[2*4], offset Lcase2
		mov Ljmptab[3*4], offset Lcase3
		mov Ljmptab[4*4], offset Lcase4
		mov Ljmptab[5*4], offset Lcase5
		mov Ljmptab[6*4], offset Lcase6
		mov Ljmptab[7*4], offset Lcase7

initialized:

		mov edx,dword ptr[4+12+esp]
		mov ecx,dword ptr[4+4+esp]
		xor eax,eax
		mov ebx,dword ptr[4+8+esp]
		mov al,byte ptr[17+edx]
		cmp al,8
		jae Lerror
		fld dword ptr[0+edx]
		fld st(0)
		jmp dword ptr[Ljmptab+eax*4]
Lcase0:
		fmul dword ptr[ebx]
		fld dword ptr[0+4+edx]
		fxch st(2)
		fmul dword ptr[ecx]
		fxch st(2)
		fld st(0)
		fmul dword ptr[4+ebx]
		fld dword ptr[0+8+edx]
		fxch st(2)
		fmul dword ptr[4+ecx]
		fxch st(2)
		fld st(0)
		fmul dword ptr[8+ebx]
		fxch st(5)
		faddp st(3),st(0)
		fmul dword ptr[8+ecx]
		fxch st(1)
		faddp st(3),st(0)
		fxch st(3)
		faddp st(2),st(0)
		jmp LSetSides
Lcase1:
		fmul dword ptr[ecx]
		fld dword ptr[0+4+edx]
		fxch st(2)
		fmul dword ptr[ebx]
		fxch st(2)
		fld st(0)
		fmul dword ptr[4+ebx]
		fld dword ptr[0+8+edx]
		fxch st(2)
		fmul dword ptr[4+ecx]
		fxch st(2)
		fld st(0)
		fmul dword ptr[8+ebx]
		fxch st(5)
		faddp st(3),st(0)
		fmul dword ptr[8+ecx]
		fxch st(1)
		faddp st(3),st(0)
		fxch st(3)
		faddp st(2),st(0)
		jmp LSetSides
Lcase2:
		fmul dword ptr[ebx]
		fld dword ptr[0+4+edx]
		fxch st(2)
		fmul dword ptr[ecx]
		fxch st(2)
		fld st(0)
		fmul dword ptr[4+ecx]
		fld dword ptr[0+8+edx]
		fxch st(2)
		fmul dword ptr[4+ebx]
		fxch st(2)
		fld st(0)
		fmul dword ptr[8+ebx]
		fxch st(5)
		faddp st(3),st(0)
		fmul dword ptr[8+ecx]
		fxch st(1)
		faddp st(3),st(0)
		fxch st(3)
		faddp st(2),st(0)
		jmp LSetSides
Lcase3:
		fmul dword ptr[ecx]
		fld dword ptr[0+4+edx]
		fxch st(2)
		fmul dword ptr[ebx]
		fxch st(2)
		fld st(0)
		fmul dword ptr[4+ecx]
		fld dword ptr[0+8+edx]
		fxch st(2)
		fmul dword ptr[4+ebx]
		fxch st(2)
		fld st(0)
		fmul dword ptr[8+ebx]
		fxch st(5)
		faddp st(3),st(0)
		fmul dword ptr[8+ecx]
		fxch st(1)
		faddp st(3),st(0)
		fxch st(3)
		faddp st(2),st(0)
		jmp LSetSides
Lcase4:
		fmul dword ptr[ebx]
		fld dword ptr[0+4+edx]
		fxch st(2)
		fmul dword ptr[ecx]
		fxch st(2)
		fld st(0)
		fmul dword ptr[4+ebx]
		fld dword ptr[0+8+edx]
		fxch st(2)
		fmul dword ptr[4+ecx]
		fxch st(2)
		fld st(0)
		fmul dword ptr[8+ecx]
		fxch st(5)
		faddp st(3),st(0)
		fmul dword ptr[8+ebx]
		fxch st(1)
		faddp st(3),st(0)
		fxch st(3)
		faddp st(2),st(0)
		jmp LSetSides
Lcase5:
		fmul dword ptr[ecx]
		fld dword ptr[0+4+edx]
		fxch st(2)
		fmul dword ptr[ebx]
		fxch st(2)
		fld st(0)
		fmul dword ptr[4+ebx]
		fld dword ptr[0+8+edx]
		fxch st(2)
		fmul dword ptr[4+ecx]
		fxch st(2)
		fld st(0)
		fmul dword ptr[8+ecx]
		fxch st(5)
		faddp st(3),st(0)
		fmul dword ptr[8+ebx]
		fxch st(1)
		faddp st(3),st(0)
		fxch st(3)
		faddp st(2),st(0)
		jmp LSetSides
Lcase6:
		fmul dword ptr[ebx]
		fld dword ptr[0+4+edx]
		fxch st(2)
		fmul dword ptr[ecx]
		fxch st(2)
		fld st(0)
		fmul dword ptr[4+ecx]
		fld dword ptr[0+8+edx]
		fxch st(2)
		fmul dword ptr[4+ebx]
		fxch st(2)
		fld st(0)
		fmul dword ptr[8+ecx]
		fxch st(5)
		faddp st(3),st(0)
		fmul dword ptr[8+ebx]
		fxch st(1)
		faddp st(3),st(0)
		fxch st(3)
		faddp st(2),st(0)
		jmp LSetSides
Lcase7:
		fmul dword ptr[ecx]
		fld dword ptr[0+4+edx]
		fxch st(2)
		fmul dword ptr[ebx]
		fxch st(2)
		fld st(0)
		fmul dword ptr[4+ecx]
		fld dword ptr[0+8+edx]
		fxch st(2)
		fmul dword ptr[4+ebx]
		fxch st(2)
		fld st(0)
		fmul dword ptr[8+ecx]
		fxch st(5)
		faddp st(3),st(0)
		fmul dword ptr[8+ebx]
		fxch st(1)
		faddp st(3),st(0)
		fxch st(3)
		faddp st(2),st(0)
LSetSides:
		faddp st(2),st(0)
		fcomp dword ptr[12+edx]
		xor ecx,ecx
		fnstsw ax
		fcomp dword ptr[12+edx]
		and ah,1
		xor ah,1
		add cl,ah
		fnstsw ax
		and ah,1
		add ah,ah
		add cl,ah
		pop ebx
		mov eax,ecx
		ret
Lerror:
		int 3
	}
	sanityCheckFail( "BoxOnPlaneSide: invalid signbits for plane" );
	__asm int 3
}
#pragma warning( default: 4035 )

int IsPosInsideArc( const vec3_t pos, float posRadius, const vec3_t arcOrigin, float arcRadius, float arcAngle0, float arcAngle1, float arcHalfHeight )
{
	vec3_t originDelta;
	float distDelta;
	float adjustedDistDelta;
	float posYaw;

	assert( pos );
	assert( arcOrigin );
	Vec3Sub( pos, arcOrigin, originDelta );
	distDelta = Vec2Normalize( originDelta );
	adjustedDistDelta = distDelta - posRadius;
	if ( adjustedDistDelta * adjustedDistDelta > arcRadius * arcRadius )
		return 0;
	if ( pos[2] < arcOrigin[2] - arcHalfHeight || pos[2] > arcOrigin[2] + arcHalfHeight )
		return 0;
	posYaw = vectoyaw( originDelta );
	posYaw = AngleNormalize360( posYaw );
	if ( arcAngle0 < arcAngle1 )
	{
		if ( posYaw < arcAngle1 && posYaw > arcAngle0 )
			return 1;
	}
	else
	{
		if ( posYaw < arcAngle1 || posYaw > arcAngle0 )
			return 1;
	}
	return 0;
}

int BoxDistSqrdExceeds( const vec3_t absmin, const vec3_t absmax, const vec3_t org, const float fogOpaqueDistSqrd )
{
	int i;
	vec3_t mins;
	vec3_t maxs;
	float total;
	float minsSqrd;
	float maxsSqrd;

	Vec3Sub( absmin, org, mins );
	Vec3Sub( absmax, org, maxs );
	total = 0.0f;
	for ( i = 0; i < 3; i++ )
	{
		if ( mins[i] * maxs[i] <= 0.0f )
			continue;
		minsSqrd = mins[i] * mins[i];
		maxsSqrd = maxs[i] * maxs[i];
		total += maxsSqrd < minsSqrd ? maxsSqrd : minsSqrd;
	}
	return total > fogOpaqueDistSqrd;
}

vec_t Q_rint (vec_t in)
{
	return floor (in + 0.5f);
}

vec_t ColorNormalize( const vec3_t in, vec3_t out ) {
	float	max, scale;

	max = in[0];
	if (in[1] > max)
		max = in[1];
	if (in[2] > max)
		max = in[2];

	if (max == 0) {
		out[0] = out[1] = out[2] = 1.0;
		return 0;
	}

	scale = 1.0f / max;

	Vec3Scale(in, scale, out);

	return max;
}

void VectorRotateAngles( const vec3_t vIn, const vec3_t vRotation, vec3_t out ) {
	vec3_t va, vWork;
	int nIndex[3][2];
	int i;

	Vec3Copy( vIn, va );
	Vec3Copy( va, vWork );
	nIndex[0][0] = 1; nIndex[0][1] = 2;
	nIndex[1][0] = 2; nIndex[1][1] = 0;
	nIndex[2][0] = 0; nIndex[2][1] = 1;

	for ( i = 0 ; i < 3 ; i++ ) {
		double s, c;
		if ( vRotation[i] != 0.0f ) {
			double radians = vRotation[i] * M_PI / 180.0;
			FastSinCosDouble( radians, &s, &c );

			vWork[nIndex[i][0]] = va[nIndex[i][0]] * c - va[nIndex[i][1]] * s;
			vWork[nIndex[i][1]] = va[nIndex[i][0]] * s + va[nIndex[i][1]] * c;
		}
		Vec3Copy( vWork, va );
	}

	Vec3Copy( vWork, out );
}

void VectorRotateAnglesAroundPoint( const vec3_t vIn, const vec3_t vRotation,
							   const vec3_t vOrigin, vec3_t out ) {
	vec3_t vRotatedDelta;
	vec3_t vDelta;

	Vec3Sub( vIn, vOrigin, vDelta );
	VectorRotateAngles( vDelta, vRotation, vRotatedDelta );
	Vec3Add( vRotatedDelta, vOrigin, out );
}

void VectorPolar( vec3_t v, const float radius, const float theta, const float phi ) {
	float s1, c1, s2, c2;
	FastSinCos( theta, &s1, &c1 );
	FastSinCos( theta, &s2, &c2 );
	v[0] = radius * c1 * c2;
	v[1] = radius * s1 * c2;
	v[2] = radius * s2;
}

float PitchForYawOnNormal( const float fYaw, const vec3_t normal )
{
	vec3_t forward;

	assert( normal[0] || normal[1] || normal[2] );
	YawVectors( fYaw, forward, NULL );
	if ( normal[2] == 0.0f )
		return 270.0f;
	forward[2] = (normal[0] * forward[0] + normal[1] * forward[1]) / normal[2];
	return atan( forward[2] ) * 180.0f / M_PI;
}

void NearestPitchAndYawOnPlane( const vec3_t angles, const vec3_t normal, vec3_t result )
{
	vec3_t forward;
	vec3_t projected;

	assert( normal[0] || normal[1] || normal[2] );
	AngleVectors( angles, forward, 0, 0 );
	ProjectPointOnPlane( forward, normal, projected );
	vectoangles( projected, result );
}

void Rand_Init( int seed ) {
	holdrand = seed;
}

float flrand( float lo, float hi ) {
	float value;

	holdrand = 214013 * holdrand + 2531011;
	value = holdrand >> 17;
	value = ( hi - lo ) * value / 32768.0f + lo;
	return value;
}

int irand( int lo, int hi ) {
	__int64 value;

	holdrand = 214013 * holdrand + 2531011;
	value = holdrand >> 17;
	value *= hi - lo;
	value >>= 15;
	value += lo;
	return value;
}

void MatrixTransformVectorQuatTrans( const vec3_t in, const DObjAnimMat *mat, vec3_t out )
{
	LocalMatrixTransformVectorQuatTrans( in, mat, out );
}

void AxisToQuat( const vec3_t mat[3], vec4_t out )
{
	float test[4][4];
	int best;
	float testSizeSq;
	float invLength;

	test[0][0] = mat[1][2] - mat[2][1];
	test[0][1] = mat[2][0] - mat[0][2];
	test[0][2] = mat[0][1] - mat[1][0];
	test[0][3] = mat[0][0] + mat[1][1] + mat[2][2] + 1.0f;
	testSizeSq = Vec4LengthSq( test[0] );
	if ( testSizeSq >= 1.0f )
	{
		best = 0;
		goto done;
	}
	test[1][0] = mat[2][0] + mat[0][2];
	test[1][1] = mat[2][1] + mat[1][2];
	test[1][2] = mat[2][2] - mat[1][1] - mat[0][0] + 1.0f;
	test[1][3] = test[0][2];
	testSizeSq = Vec4LengthSq( test[1] );
	if ( testSizeSq >= 1.0f )
	{
		best = 1;
		goto done;
	}
	test[2][0] = mat[0][0] - mat[1][1] - mat[2][2] + 1.0f;
	test[2][1] = mat[1][0] + mat[0][1];
	test[2][2] = test[1][0];
	test[2][3] = test[0][0];
	testSizeSq = Vec4LengthSq( test[2] );
	if ( testSizeSq >= 1.0f )
	{
		best = 2;
		goto done;
	}
	test[3][0] = test[2][1];
	test[3][1] = mat[1][1] - mat[0][0] - mat[2][2] + 1.0f;
	test[3][2] = test[1][1];
	test[3][3] = test[0][1];
	testSizeSq = Vec4LengthSq( test[3] );
	assertWithFloat( testSizeSq >= 1.0f, testSizeSq );
	best = 3;
done:
	assert( testSizeSq );
	invLength = 1.0f / sqrtf( testSizeSq );
	Vec4Scale( test[best], invLength, out );
}

void QuatLerp( const vec4_t qa, const vec4_t qb, float frac, vec4_t out )
{
	float dot;

	dot = Vec4Dot( qa, qb );
	if ( dot >= 0.0f )
	{
		Vec4Lerp( qa, qb, frac, out );
	}
	else
	{
		Vec4Negate( qb, out );
		Vec4Lerp( qa, out, frac, out );
	}
}

void SinCosDeg( float angle, float *s, float *c )
{
	assert( s );
	assert( c );
	if ( angle < 0.0f )
		angle += 360.0f;
	if ( angle == 0.0f )
	{
		*c = 1.0f;
		*s = 0.0f;
	}
	else if ( angle == 90.0f )
	{
		*c = 0.0f;
		*s = 1.0f;
	}
	else if ( angle == 180.0f )
	{
		*c = -1.0f;
		*s = 0.0f;
	}
	else if ( angle == 270.0f )
	{
		*c = 0.0f;
		*s = -1.0f;
	}
	else
	{
		FastSinCos( angle * (M_PI / 180.0f), s, c );
	}
}

float FudgeFloat( float f, int lsbError, int lsbCount )
{
	int unit;
	int mask;
	int low;
	union
	{
		float f;
		int i;
	} u;

	unit = 1 << lsbCount;
	mask = unit - 1;
	u.f = f;
	low = u.i & mask;
	if ( low <= lsbError )
		u.i -= low;
	else if ( unit - low <= lsbError )
		u.i += unit - low;
	return u.f;
}

float SnapFloat( float f, float granularity, float epsilon )
{
	float snapped;
	float error;

	assertWithFloat( granularity > 0, granularity );
	assertWithFloat( epsilon > 0, epsilon );
	vassert( epsilon < 0.5f / granularity, "%s", va( "%g, %g", epsilon, granularity ) );
	f = FudgeFloat( f, 4, 12 );
	snapped = FastRound( f * granularity ) / granularity;
	error = I_fabs( snapped - f );
	if ( error <= epsilon )
		return snapped;
	else
		return f;
}

bool CullBoxFromCone( const vec3_t coneOrg, const vec3_t coneDir, float cosHalfFov, const vec3_t boxCenter, const vec3_t boxHalfSize )
{
	vec3_t deltaMid;
	vec3_t farCorner;
	vec3_t perpendicular;
	vec3_t scaledSepAxis;
	float dist;
	float perpLenSq;
	float cosHalfFovSq;
	float sinHalfFovSq;
	float scale;
	float scaledSepDist;

	assert( cosHalfFov >= 0.0f );
	Vec3Sub( boxCenter, coneOrg, deltaMid );
	farCorner[0] = deltaMid[0] - I_fsign( coneDir[0] ) * boxHalfSize[0];
	farCorner[1] = deltaMid[1] - I_fsign( coneDir[1] ) * boxHalfSize[1];
	farCorner[2] = deltaMid[2] - I_fsign( coneDir[2] ) * boxHalfSize[2];
	dist = Vec3Dot( farCorner, coneDir );
	if ( dist >= 0.0f )
		return true;
	Vec3Mad( farCorner, -dist, coneDir, perpendicular );
	perpLenSq = Vec3LengthSq( perpendicular );
	cosHalfFovSq = cosHalfFov * cosHalfFov;
	sinHalfFovSq = 1.0f - cosHalfFovSq;
	if ( perpLenSq * cosHalfFovSq <= dist * dist * sinHalfFovSq )
		return false;
	scale = cosHalfFov / I_sqrt( sinHalfFovSq * perpLenSq );
	Vec3Mad( coneDir, scale, perpendicular, scaledSepAxis );
	scaledSepDist = Vec3Dot( scaledSepAxis, deltaMid );
	scaledSepDist -= I_fabs( boxHalfSize[0] * scaledSepAxis[0] );
	scaledSepDist -= I_fabs( boxHalfSize[1] * scaledSepAxis[1] );
	scaledSepDist -= I_fabs( boxHalfSize[2] * scaledSepAxis[2] );
	if ( scaledSepDist >= 0.0f )
		return true;
	return false;
}

bool CullBoxFromSphere( const vec3_t sphereOrg, float radius, const vec3_t boxCenter, const vec3_t boxHalfSize )
{
	vec3_t distance;

	distance[0] = I_fmax( I_fabs( sphereOrg[0] - boxCenter[0] ) - boxHalfSize[0], 0.0f );
	distance[1] = I_fmax( I_fabs( sphereOrg[1] - boxCenter[1] ) - boxHalfSize[1], 0.0f );
	distance[2] = I_fmax( I_fabs( sphereOrg[2] - boxCenter[2] ) - boxHalfSize[2], 0.0f );
	if ( Vec3LengthSq( distance ) > radius * radius )
		return true;
	return false;
}

bool CullBoxFromConicSectionOfSphere( const vec3_t coneOrg, const vec3_t coneDir, float cosHalfFov, float radius, const vec3_t boxCenter, const vec3_t boxHalfSize )
{
	vec3_t deltaMid;
	vec3_t farCorner;
	vec3_t perpendicular;
	vec3_t scaledSepAxis;
	float dist;
	float perpLenSq;
	float cosHalfFovSq;
	float sinHalfFovSq;
	float scale;
	float scaledSepDist;
	vec3_t distFromBoxToMid;

	assert( cosHalfFov >= 0.0f );
	Vec3Sub( boxCenter, coneOrg, deltaMid );
	distFromBoxToMid[0] = I_fmax( I_fabs( deltaMid[0] ) - boxHalfSize[0], 0.0f );
	distFromBoxToMid[1] = I_fmax( I_fabs( deltaMid[1] ) - boxHalfSize[1], 0.0f );
	distFromBoxToMid[2] = I_fmax( I_fabs( deltaMid[2] ) - boxHalfSize[2], 0.0f );
	if ( Vec3LengthSq( distFromBoxToMid ) > radius * radius )
		return true;
	farCorner[0] = deltaMid[0] - I_fsign( coneDir[0] ) * boxHalfSize[0];
	farCorner[1] = deltaMid[1] - I_fsign( coneDir[1] ) * boxHalfSize[1];
	farCorner[2] = deltaMid[2] - I_fsign( coneDir[2] ) * boxHalfSize[2];
	dist = Vec3Dot( farCorner, coneDir );
	if ( dist >= 0.0f )
		return true;
	Vec3Mad( farCorner, -dist, coneDir, perpendicular );
	perpLenSq = Vec3LengthSq( perpendicular );
	cosHalfFovSq = cosHalfFov * cosHalfFov;
	sinHalfFovSq = 1.0f - cosHalfFovSq;
	if ( perpLenSq * cosHalfFovSq <= dist * dist * sinHalfFovSq )
		return false;
	scale = cosHalfFov / I_sqrt( sinHalfFovSq * perpLenSq );
	Vec3Mad( coneDir, scale, perpendicular, scaledSepAxis );
	scaledSepDist = Vec3Dot( scaledSepAxis, deltaMid );
	scaledSepDist -= I_fabs( boxHalfSize[0] * scaledSepAxis[0] );
	scaledSepDist -= I_fabs( boxHalfSize[1] * scaledSepAxis[1] );
	scaledSepDist -= I_fabs( boxHalfSize[2] * scaledSepAxis[2] );
	if ( scaledSepDist >= 0.0f )
		return true;
	return false;
}

bool CullSphereFromCone( const vec3_t coneOrg, const vec3_t coneDir, float cosHalfFov, const vec3_t sphereCenter, float radius )
{
	vec3_t delta;
	vec3_t perpendicular;
	float dist;
	float perpLenSq;
	float cosHalfFovSq;
	float sinHalfFovSq;
	float discriminant;

	assert( cosHalfFov >= 0.0f );
	Vec3Sub( sphereCenter, coneOrg, delta );
	dist = Vec3Dot( delta, coneDir );
	if ( dist >= radius )
		return true;
	Vec3Mad( delta, -dist, coneDir, perpendicular );
	perpLenSq = Vec3LengthSq( perpendicular );
	cosHalfFovSq = cosHalfFov * cosHalfFov;
	sinHalfFovSq = 1.0f - cosHalfFovSq;
	discriminant = dist * I_sqrt( sinHalfFovSq ) - radius;
	if ( perpLenSq * cosHalfFovSq >= discriminant * discriminant )
		return true;
	return false;
}

float DistanceFromConeToPoint(const vec3_t coneOrg, const vec3_t coneDir, float cosHalfFov, const vec3_t point)
{
	assert(cosHalfFov >= 0.0f);
	vec3_t delta;
	Vec3Sub(point, coneOrg, delta);
	float axisDist = Vec3Dot(delta, coneDir);
	vec3_t thisPerpVec;
	Vec3Mad(delta, -axisDist, coneDir, thisPerpVec);
	float perpDist = Vec3Length(thisPerpVec);
	float sinHalfFov = I_sqrt(1.0f - cosHalfFov * cosHalfFov);
	if (axisDist > 0.0f && perpDist * sinHalfFov < axisDist * cosHalfFov)
		return Vec3Length(delta);
	float sideDistance = axisDist * sinHalfFov + perpDist * cosHalfFov;
	return I_fmax(0.0f, sideDistance);
}

float DistanceFromConicSectionOfSphereToPoint( const vec3_t coneOrg, const vec3_t coneDir, float cosHalfFov, float radius, const vec3_t point )
{
	vec3_t delta;
	vec3_t res;
	float lenSq;
	float axisPos;
	float perpDist;
	float sinHalfFov;
	float sideDistanceValue;
	float distToEdge;
	float factor;
	float deltaScale;
	float axisScale;

	assert( cosHalfFov >= 0.0f );
	Vec3Sub( point, coneOrg, delta );
	lenSq = Vec3LengthSq( delta );
	axisPos = Vec3Dot( delta, coneDir );
	perpDist = I_sqrt( lenSq - axisPos * axisPos );
	sinHalfFov = I_sqrt( 1.0f - cosHalfFov * cosHalfFov );
	sideDistanceValue = axisPos * sinHalfFov + perpDist * cosHalfFov;
	if ( axisPos <= 0.0f && sideDistanceValue <= 0.0f )
	{
		if ( lenSq < radius * radius )
			return 0.0f;
		return I_sqrt( lenSq ) - radius;
	}
	distToEdge = perpDist * sinHalfFov - axisPos * cosHalfFov;
	if ( distToEdge <= 0.0f )
		return I_sqrt( lenSq );
	distToEdge = I_fmin( distToEdge, radius );
	factor = distToEdge * sinHalfFov / perpDist;
	deltaScale = 1.0f - factor;
	axisScale = distToEdge * cosHalfFov + axisPos * factor;
	Vec3ScaleMad( deltaScale, delta, axisScale, coneDir, res );
	return Vec3Length( res );
}

void ClosestPointOnConicSectionOfSphereToPoint( const vec3_t coneOrg, const vec3_t coneDir, float cosHalfFov, float radius, const vec3_t point, vec3_t closestPoint )
{
	vec3_t delta;
	vec3_t res;
	float lenSq;
	float axisPos;
	float perpDist;
	float sinHalfFov;
	float sideDistanceValue;
	float distToEdge;
	float factor;
	float deltaScale;
	float axisScale;

	assert( cosHalfFov >= 0.0f );
	Vec3Sub( point, coneOrg, delta );
	lenSq = Vec3LengthSq( delta );
	axisPos = Vec3Dot( delta, coneDir );
	perpDist = I_sqrt( lenSq - axisPos * axisPos );
	sinHalfFov = I_sqrt( 1.0f - cosHalfFov * cosHalfFov );
	sideDistanceValue = axisPos * sinHalfFov + perpDist * cosHalfFov;
	if ( axisPos <= 0.0f && sideDistanceValue <= 0.0f )
	{
		if ( lenSq < radius * radius )
			Vec3Copy( point, closestPoint );
		else
			Vec3Mad( coneOrg, radius / I_sqrt( lenSq ), delta, closestPoint );
		return;
	}
	distToEdge = perpDist * sinHalfFov - axisPos * cosHalfFov;
	if ( distToEdge <= 0.0f )
	{
		Vec3Copy( coneOrg, closestPoint );
		return;
	}
	distToEdge = I_fmin( distToEdge, radius );
	factor = distToEdge * sinHalfFov / perpDist;
	deltaScale = 1.0f - factor;
	axisScale = distToEdge * cosHalfFov + axisPos * factor;
	Vec3MadMad( coneOrg, deltaScale, delta, axisScale, coneDir, res );
}

int marker_com_math;

