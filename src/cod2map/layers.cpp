#include <stdio.h>
#include <map>
#include "layers.h"

static std::map<LayerKey, unsigned short> s_layerIndices;
unsigned short g_nextLayerIndex = 1;

LayerKey::LayerKey( const char *layerName, int prefab ) : prefabIndex( prefab ), name( layerName )
{
}

bool LayerKey::operator<( const LayerKey &other ) const
{
	if ( prefabIndex != other.prefabIndex )
		return prefabIndex < other.prefabIndex;
	return name < other.name;
}

bool LayerKey::operator==( const LayerKey &other ) const
{
	return prefabIndex == other.prefabIndex && name == other.name;
}

LayerKey GetLayerKey( unsigned short layerIndex )
{
	for ( std::map<LayerKey, unsigned short>::iterator it = s_layerIndices.begin(); it != s_layerIndices.end(); ++it )
	{
		if ( it->second == layerIndex )
			return it->first;
	}
	return LayerKey();
}

LayerKey MakeLayerKey( const char *layerName, int number, int prefab )
{
	char buffer[1024];

	sprintf( buffer, "%s:%d", layerName, number );
	return LayerKey( buffer, prefab );
}

unsigned short GetLayerIndex( const LayerKey &key )
{
	if ( key.IsEmpty() )
		return 0;

	std::map<LayerKey, unsigned short>::iterator it = s_layerIndices.find( key );
	if ( it == s_layerIndices.end() )
	{
		s_layerIndices[key] = g_nextLayerIndex;
		return g_nextLayerIndex++;
	}
	return it->second;
}
