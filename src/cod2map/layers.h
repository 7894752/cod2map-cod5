#ifndef LAYERS_H
#define LAYERS_H

#include <string>

struct LayerKey
{
	int			prefabIndex;
	std::string	name;

	LayerKey() {}
	bool IsEmpty() const { return name.size() == 0; }
	LayerKey( const char *layerName, int prefab );
	bool operator<( const LayerKey &other ) const;
	bool operator==( const LayerKey &other ) const;
};

unsigned short GetLayerIndex( const LayerKey &key );
LayerKey GetLayerKey( unsigned short layerIndex );
LayerKey MakeLayerKey( const char *layerName, int number, int prefab );

#endif
