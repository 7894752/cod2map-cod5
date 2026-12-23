#ifndef WINDING_LIST_H
#define WINDING_LIST_H

struct HullWindingNode
{
	winding_t *winding;
	HullWindingNode *next;
};

HullWindingNode *AllocWindingListNode( void );
void FreeWindingListNode( HullWindingNode *node );
winding_t *BuildWindingListHull( const vec3_t normal, const HullWindingNode *list );

#endif
