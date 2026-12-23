// aabbtree.h -- generic AABB tree builder (aabbtree.cpp)
// Tree nodes describe item ranges and child ranges.
// Builder options supply item bounds, storage, and leaf-size limits.

#ifndef __AABBTREE_H__
#define __AABBTREE_H__

struct GenericAabbTree
{
	int		firstItem;
	int		itemCount;
	int		firstChild;
	int		childCount;
};

struct GenericAabbTreeOptions
{
	void	*items;
	int		itemCount;
	int		itemSize;
	int		reorderBounds;
	float	( *mins )[3];
	float	( *maxs )[3];
	GenericAabbTree	*nodes;
	int		maxNodes;
	int		minItemsPerLeaf;
	int		maxLeafItems;
};

int BuildAabbTree( const GenericAabbTreeOptions *options );

#endif
