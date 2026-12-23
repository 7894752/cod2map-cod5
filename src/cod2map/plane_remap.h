/*
===========================================================================
cod2map (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/
#ifndef Q3MAP_PLANE_REMAP_H
#define Q3MAP_PLANE_REMAP_H

/* Output plane indices after used-plane compaction. */
void RemapNodePlanes( const int *planeMap );
void RemapBrushPlanes( const int *planeMap );
void RemapPortalPlanes( const int *planeMap );
void RemapOccluderPlanes( const int *planeMap );

#endif
