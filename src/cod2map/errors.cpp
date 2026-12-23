/*
===========================================================================
cod2map (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/
#include "qbsp.h"
#include "../src/universal/assertive.h"

void GetMapOrientation( int mapIndex, orientation_t *orient, float *scale );
void GetOutputFileName( const char *extension, char *name, int size );
void OrientationDirFromWorldDir( const orientation_t *orient, const vec3_t dir, vec3_t out );
void OrientationPosFromWorldPos( const orientation_t *orient, const vec3_t pos, vec3_t out );

static char errorLogName[1024];
static bool hasMapErrors = false;
static int mapErrorCount = 0;
static const vec3_t defaultErrorNormal = { 1.0f, 0.0f, 0.0f };

void PrintMapError( int type, const vec3_t pos, const vec3_t normal, int mapIndex, int entitynum, int brushnum, const char *fmt, ... ) {
	char message[4096];
	va_list argPtr;
	const char *basename;
	FILE *fp;
	orientation_t orient;
	float scale;
	vec3_t end, negNormal, localPos, outDir;

	if ( type == 1 ) hasMapErrors = true;
	va_start( argPtr, fmt );
	_vsnprintf( message, sizeof( message ), fmt, argPtr );
	va_end( argPtr );
	message[sizeof( message ) - 1] = 0;
	assertWithString( strchr( message, '\"' ) == 0, message );
	assertWithString( strchr( message, '\n' ) == 0, message );
	basename = GetMapName( mapIndex );
	if ( entitynum >= 0 && brushnum >= 0 ) {
		printf( "ERROR: %s\nIn map %s on entity %i brush %i at %.0f %.0f %.0f\n", message, basename, entitynum, brushnum, pos[0], pos[1], pos[2] );
	} else {
		printf( "ERROR: %s\nIn map %s at %.0f %.0f %.0f\n", message, basename, pos[0], pos[1], pos[2] );
	}
	fp = fopen( errorLogName, "at" );
	if ( !fp ) return;
	GetMapOrientation( mapIndex, &orient, &scale );
	if ( !normal ) normal = defaultErrorNormal;
	Vec3Mad( pos, 16.0f, normal, end );
	Vec3Negate( normal, negNormal );
	OrientationDirFromWorldDir( &orient, negNormal, outDir );
	OrientationPosFromWorldPos( &orient, end, localPos );
	if ( scale != 0 ) Vec3Scale( localPos, 1.0f / scale, localPos );
	Vec3Add( entities[entity_num].origin, localPos, localPos );
	fprintf( fp, "\"%s\" %i %i %g %g %g %g %g %g \"%s\"\n", basename, entitynum, brushnum, localPos[0], localPos[1], localPos[2], outDir[0], outDir[1], outDir[2], message );
	qprintf( "\"%s\" %i %i %g %g %g %g %g %g \"%s\"\n", basename, entitynum, brushnum, localPos[0], localPos[1], localPos[2], outDir[0], outDir[1], outDir[2], message );
	fclose( fp );
	mapErrorCount++;
}

void PrintWindingMapError( int type, winding_t *w, int mapIndex, int entitynum, int brushnum, const char *fmt, ... ) {
	char message[4096];
	va_list argptr;
	vec3_t center;
	vec4_t plane;
	va_start( argptr, fmt );
	_vsnprintf( message, sizeof( message ), fmt, argptr );
	va_end( argptr );
	message[sizeof( message ) - 1] = 0;
	assertWithString( strchr( message, '\"' ) == 0, message );
	assertWithString( strchr( message, '\n' ) == 0, message );
	WindingCenter( w, center );
	if ( !WindingPlaneFromPoints( w, plane ) ) Vec3Set( plane, 1.0f, 0.0f, 0.0f );
	PrintMapError( type, center, plane, mapIndex, entitynum, brushnum, "%s", message );
}

void InitErrorLog( void ) {
	GetOutputFileName( ".errlog", errorLogName, sizeof( errorLogName ) );
	remove( errorLogName );
}

bool MapHasErrors( void ) {
	return hasMapErrors;
}
