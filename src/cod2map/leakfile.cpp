/*
===========================================================================
cod2map (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/
#include "qbsp.h"
#include "../src/universal/assertive.h"

void GetOutputFileName( const char *extension, char *filename, int size );

static qboolean leakFileWritten;

/*
==============================================================================

LEAF FILE GENERATION

Save out name.line for qe3 to read
==============================================================================
*/

/*
=============
LeakFile

Finds the shortest possible chain of portals
that leads from the outside leaf to a specifically
occupied leaf
=============
*/
void LeakFile( tree_t *tree )
{
	vec3_t mid;
	FILE *linefile;
	char filename[1024];
	node_t *node;
	int count;

	if ( leakFileWritten )
		return;
	if ( !tree->outside_node.occupied )
		return;

	qprintf( "--- LeakFile ---\n" );
	leakFileWritten = qtrue;

	//
	// write the points to the file
	//
	GetOutputFileName( ".lin", filename, sizeof( filename ) );
	linefile = fopen( filename, "w" );
	if ( !linefile )
		Error( "Couldn't open %s\n", filename );

	count = 0;
	node = &tree->outside_node;
	while ( node->occupied > 1 )
	{
		int next;
		portal_t *p, *nextportal;
		node_t *nextnode;
		int s;

		// find the best portal exit
		nextportal = NULL;
		nextnode = NULL;
		next = node->occupied;
		for ( p = node->portals; p; p = p->next[!s] )
		{
			s = ( p->nodes[0] == node );
			if ( p->nodes[s]->occupied && p->nodes[s]->occupied < next )
			{
				nextportal = p;
				nextnode = p->nodes[s];
				next = nextnode->occupied;
			}
		}
		sanityCheck( nextportal );
		sanityCheck( nextnode );
		node = nextnode;
		WindingCenter( nextportal->winding, mid );
		fprintf( linefile, "%f %f %f\n", mid[0], mid[1], mid[2] );
		count++;
	}
	// add the occupant center
	GetVectorForKey( node->occupant, "origin", mid );

	fprintf( linefile, "%f %f %f\n", mid[0], mid[1], mid[2] );
	fclose( linefile );
	printf( "\n\n================================\n\nWROTE BSP LEAKFILE: %s\n\n================================\n\n", filename );
	qprintf( "%5i point linefile\n", count + 1 );
}

/*
=============
FloodLeakDistance_r

Marks the leafs one portal step further from the start leaf: every leaf at distance dist passes dist + 1 to its
open, non-tiny neighbours that were not reached yet. Returns qtrue when the target leaf is reached.
=============
*/
static qboolean FloodLeakDistance_r( node_t *node, node_t *target, int dist )
{
	portal_t *p;
	node_t *opposite;
	int s;

	if ( node->planenum != PLANENUM_LEAF )
	{
		if ( FloodLeakDistance_r( node->children[0], target, dist ) )
			return qtrue;
		return FloodLeakDistance_r( node->children[1], target, dist );
	}
	if ( node->occupied != dist )
		return qfalse;
	for ( p = node->portals; p; p = p->next[s] )
	{
		s = ( p->nodes[1] == node );
		if ( p->manualPortalFace )
			continue;
		opposite = p->nodes[!s];
		if ( opposite->opaque == 1 || opposite->occupied <= dist )
			continue;
		if ( WindingIsTiny( p->winding ) )
			continue;
		opposite->occupied = dist + 1;
		if ( opposite == target )
			return qtrue;
	}
	return qfalse;
}

/*
=============
PortalLeakFile

Writes the shortest portal path between the two leafs of a portal.
=============
*/
void PortalLeakFile( tree_t *tree, portal_t *portal )
{
	vec3_t pt;
	vec3_t mid;
	FILE *linefile;
	char filename[1024];
	node_t *node;
	node_t *startNode;
	node_t *endNode;
	int prevDist;
	int dist;
	int pointCount;
	float portalOffset;
	portal_t *p, *nextportal;
	node_t *nextnode;
	int s;

	if ( leakFileWritten )
		return;

	leakFileWritten = qtrue;
	startNode = portal->nodes[0];
	endNode = portal->nodes[1];
	startNode->occupied = 0;
	dist = 0;
	while ( !FloodLeakDistance_r( tree->headnode, endNode, dist ) )
		dist++;

	GetOutputFileName( ".lin", filename, sizeof( filename ) );
	linefile = fopen( filename, "w" );
	if ( !linefile )
		Error( "Couldn't open %s\n", filename );

	WindingCenter( portal->winding, pt );
	portalOffset = -8.0f;
	Vec3Mad( pt, portalOffset, portal->plane.normal, mid );
	fprintf( linefile, "%f %f %f\n", mid[0], mid[1], mid[2] );
	pointCount = 1;
	for ( node = endNode; node != startNode; )
	{
		prevDist = node->occupied - 1;
		nextnode = NULL;
		nextportal = NULL;
		for ( p = node->portals; p; p = p->next[!s] )
		{
			s = ( p->nodes[0] == node );
			if ( p->manualPortalFace )
				continue;
			if ( p->nodes[s]->occupied == prevDist )
			{
				nextportal = p;
				nextnode = p->nodes[s];
			}
		}
		sanityCheck( nextnode );
		sanityCheck( nextportal );
		node = nextnode;
		WindingIsTiny( nextportal->winding );
		WindingCenter( nextportal->winding, mid );
		fprintf( linefile, "%f %f %f\n", mid[0], mid[1], mid[2] );
		pointCount++;
	}
	Vec3Mad( pt, -portalOffset, portal->plane.normal, mid );
	fprintf( linefile, "%f %f %f\n", mid[0], mid[1], mid[2] );
	pointCount++;
	fclose( linefile );
	printf( "\n\n================================\n\nWROTE PORTAL LEAKFILE: %s\n\n================================\n\n", filename );
	qprintf( "%5i point linefile\n", pointCount );
}
