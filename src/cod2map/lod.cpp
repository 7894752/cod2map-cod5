#include "qbsp.h"
#include "lod.h"
#include <float.h>
#include <algorithm>
#include <iterator>

// Vector math constants.
extern const math::Float4 Float4_Zero = { 0.0f, 0.0f, 0.0f, 0.0f };
extern const math::Float4 Float4_One = { 1.0f, 1.0f, 1.0f, 1.0f };
extern const math::Float4 Float4_Two = { 2.0f, 2.0f, 2.0f, 2.0f };
extern const math::Float4 Float4_Half = { 0.5f, 0.5f, 0.5f, 0.5f };
extern const math::Float4 Float4_XAxis = { 1.0f, 0.0f, 0.0f, 0.0f };
extern const math::Float4 Float4_YAxis = { 0.0f, 1.0f, 0.0f, 0.0f };
extern const math::Float4 Float4_ZAxis = { 0.0f, 0.0f, 1.0f, 0.0f };
extern const math::Float4 Float4_WAxis = { 0.0f, 0.0f, 0.0f, 1.0f };
extern const math::Float4 Float4_NegXAxis = { -1.0f, 0.0f, 0.0f, 0.0f };
extern const math::Float4 Float4_NegYAxis = { 0.0f, -1.0f, 0.0f, 0.0f };
extern const math::Float4 Float4_NegZAxis = { 0.0f, 0.0f, -1.0f, 0.0f };
extern const math::Float4 Float4_NegWAxis = { 0.0f, 0.0f, 0.0f, -1.0f };
extern const math::Float4 Float4_FltMax = { FLT_MAX, FLT_MAX, FLT_MAX, FLT_MAX };
extern const math::Float4 Float4_NegFltMax = { -FLT_MAX, -FLT_MAX, -FLT_MAX, -FLT_MAX };
extern const math::Float4 Float4_FltMin = { FLT_MIN, FLT_MIN, FLT_MIN, FLT_MIN };
extern const math::Float4 Float4_NegFltMin = { -FLT_MIN, -FLT_MIN, -FLT_MIN, -FLT_MIN };
extern const float MATH_PI = 3.1415927f;
extern const math::Float4 Cos_Inv2PI = { 0.15915494f, 0.15915494f, 0.15915494f, 0.15915494f };
extern const math::Float4 Cos_Half = { 0.5f, 0.5f, 0.5f, 0.5f };
extern const math::Float4 Cos_Quarter = { 0.25f, 0.25f, 0.25f, 0.25f };
extern const math::Float4 Cos_k1 = { 6.283185f, 6.283185f, 6.283185f, 6.283185f };
extern const math::Float4 Cos_k3 = { -41.341675f, -41.341675f, -41.341675f, -41.341675f };
extern const math::Float4 Cos_k5 = { 81.60223f, 81.60223f, 81.60223f, 81.60223f };
extern const math::Float4 Cos_k7 = { -76.57496f, -76.57496f, -76.57496f, -76.57496f };
extern const math::Float4 Cos_k9 = { 39.71066f, 39.71066f, 39.71066f, 39.71066f };
extern const math::Float4 _Quaternion_nnnp = { -1.0f, -1.0f, -1.0f, 1.0f };
extern const math::Float4 _Float4_SinCoefs = { -0.1666667f, 0.008333334f, -0.0001917616f, 0.0f };

std::vector<LodInfo>		s_lodInfos;
std::vector<LodGroup>	s_lodGroups;
std::map<short, LodLevel *>	s_layerMap;

static float s_lodDefaultMergeDist = 512.0f;
static float s_lodMaxMergeDist = 2048.0f;
math::Float4 Sin_3PiOver2 = { 4.712389f, 4.712389f, 4.712389f, 4.712389f };

bool IsLodOriginNear( const math::Position3 &origin, const std::vector<LodInfo *> &infos );
bool CanMergeLodGroups( const LodGroup &a, const LodGroup &b );
static void LinkLods( void );
static void BuildLodGroups( void );
static void MergeLodGroups( void );
static void AssignLodLevels( void );

math::Position3 LodGroup::GetCenter() const
{
	math::Position3 center = math::Position3::Zero();
	for ( unsigned int i = 0; i < origins.size(); i++ )
		center += math::Position3( origins[i] );
	float scale = 1.0f / origins.size();
	center *= scale;
	return center;
}

LodInfo::LodInfo() : nearDist( 0 ), farDist( 0 ), mergeDist( s_lodDefaultMergeDist ), targetLod( 0 ), targetedBy( 0 )
{
}

unsigned short AddAutoLod( const vec3_t origin, float nearDist, float farDist, const char *name, int number, int prefab )
{
	LayerKey key = MakeLayerKey( name, number, prefab );
	LayerKey nextKey = MakeLayerKey( name, number + 1, prefab );
	unsigned short layerIndex = GetLayerIndex( key );
	math::Position3 pos( origin[0], origin[1], origin[2] );

	LodInfo info;
	info.origin.x = pos.GetX();
	info.origin.y = pos.GetY();
	info.origin.z = pos.GetZ();
	info.layerIndex = layerIndex;
	info.prefabName = name;
	info.layerName = key.name;
	info.nearDist = nearDist;
	info.farDist = farDist;
	info.target = nextKey;
	info.targetName = key;
	info.noShadow = false;
	s_lodInfos.push_back( info );
	return layerIndex;
}

static void LinkLods( void )
{
	for ( std::vector<LodInfo>::iterator i = s_lodInfos.begin(), iEnd = s_lodInfos.end(); i != iEnd; ++i )
	{
		for ( std::vector<LodInfo>::iterator j = s_lodInfos.begin(), jEnd = s_lodInfos.end(); j != jEnd; ++j )
		{
			if ( !i->target.IsEmpty() && i->target == j->targetName )
			{
				i->targetLod = &*j;
				j->targetedBy = &*i;
			}
		}
	}
}

bool CanMergeLodGroups( const LodGroup &a, const LodGroup &b )
{
	if ( a.levels.size() != b.levels.size() )
		return false;
	LodInfo *infoA = a.levels[0].infos[0];
	LodInfo *infoB = b.levels[0].infos[0];
	if ( infoA->prefabName != infoB->prefabName )
		return false;
	for ( unsigned int k = 0; k < a.levels.size(); k++ )
	{
		const LodLevel &levelA = a.levels[k];
		const LodLevel &levelB = b.levels[k];
		const LodInfo *levelInfoA = levelA.infos[0];
		const LodInfo *levelInfoB = levelB.infos[0];
		if ( levelInfoA->nearDist != levelInfoB->nearDist || levelInfoA->farDist != levelInfoB->farDist )
			return false;
	}
	for ( std::vector<LodInfo *>::const_iterator it = a.levels[0].infos.begin(), itEnd = a.levels[0].infos.end(); it != itEnd; ++it )
	{
		math::Position3 origin( (*it)->origin );
		if ( !IsLodOriginNear( origin, b.levels[0].infos ) )
			return false;
	}
	return true;
}

static void BuildLodGroups( void )
{
	for ( std::vector<LodInfo>::iterator i = s_lodInfos.begin(), iEnd = s_lodInfos.end(); i != iEnd; ++i )
	{
		if ( i->targetedBy )
			continue;

		LodGroup group;
		group.origins.push_back( i->origin );
		group.mergeDist = i->mergeDist;
		LodInfo *info = &*i;
		while ( info )
		{
			LodLevel level;
			level.isFirst = info == &*i;
			unsigned int levelIndex = group.levels.size();
			group.levels.push_back( level );
			group.levels[levelIndex].infos.push_back( info );
			info = info->targetLod;
		}
		s_lodGroups.push_back( group );
	}
}

static void MergeLodGroups( void )
{
	bool merged;
	do
	{
		merged = false;
		if ( s_lodGroups.size() >= 2 )
		{
			std::vector<LodGroup>::iterator i = s_lodGroups.begin();
			std::vector<LodGroup>::iterator last = s_lodGroups.end();
			for ( --last; i != last; ++i )
			{
				std::vector<LodGroup>::iterator j = i;
				for ( ++j; j != s_lodGroups.end(); j++ )
				{
					if ( CanMergeLodGroups( *i, *j ) )
					{
						for ( unsigned int k = 0; k < i->levels.size(); k++ )
						{
							LodLevel &from = j->levels[k];
							std::copy( from.infos.begin(), from.infos.end(), std::back_inserter( i->levels[k].infos ) );
						}
						std::copy( j->origins.begin(), j->origins.end(), std::back_inserter( i->origins ) );
						s_lodGroups.erase( j );
						merged = true;
						break;
					}
				}
				if ( merged )
					break;
			}
		}
	}
	while ( merged );
}

static void AssignLodLevels( void )
{
	int levelIndex = 0;
	for ( std::vector<LodGroup>::iterator group = s_lodGroups.begin(), groupEnd = s_lodGroups.end(); group != groupEnd; ++group )
	{
		for ( std::vector<LodLevel>::iterator level = group->levels.begin(), levelEnd = group->levels.end(); level != levelEnd; ++level )
		{
			level->index = levelIndex;
			for ( std::vector<LodInfo *>::iterator info = level->infos.begin(), infoEnd = level->infos.end(); info != infoEnd; ++info )
			{
				short layerIndex = (*info)->layerIndex;
				if ( s_layerMap.find( layerIndex ) != s_layerMap.end() )
					Error( "Error: two lod_info nodes appeared in the same layer (%s), prefab/model %s", (*info)->layerName.c_str(), (*info)->prefabName.c_str() );
				s_layerMap[layerIndex] = &*level;
			}
			++levelIndex;
		}
	}
}

int LodLevelIndex( int layerIndex )
{
	std::map<short, LodLevel *>::iterator it = s_layerMap.find( layerIndex );
	if ( it == s_layerMap.end() )
		return -1;
	return it->second->index;
}

bool IsFirstLodLevel( unsigned short layerIndex )
{
	std::map<short, LodLevel *>::iterator it = s_layerMap.find( layerIndex );
	if ( it == s_layerMap.end() )
		return true;
	return it->second->isFirst;
}

template <typename T>
void ReallocLodLump( T *&lump, unsigned int count )
{
	lump = (T *)realloc( lump, count * sizeof( T ) );
}

void EmitLods( void )
{
	for ( unsigned int i = 0; i < s_lodInfos.size(); i++ )
	{
		const LodInfo &info = s_lodInfos[i];
		if ( !info.targetedBy )
			continue;
		for ( bspbrush_t *brush = entities[0].brushes; brush; brush = brush->next )
		{
			if ( !brush->detail && info.layerIndex == brush->layerIndex )
			{
				if ( info.prefabName.size() )
					Error( "Error: There is a structural brush in a lower lod in prefab/model %s, layer %s", info.prefabName.c_str(), info.layerName.c_str() );
				else
					Error( "Error: There is a structural brush in a lower lod in layer %s", info.layerName.c_str() );
			}
		}
	}

	for ( std::vector<LodInfo>::iterator i = s_lodInfos.begin(); i != s_lodInfos.end(); ++i )
	{
		LodInfo *next = i->targetLod;
		if ( next )
		{
			if ( next == &*i )
				Error( "Error: lod_info node with targetname %s has itself as a target", i->targetName.name.c_str() );
			do
			{
				if ( next == &*i )
					Error( "Error: circular lod_info node chain including lod_info with targetname %s", i->targetName.name.c_str() );
				next = next->targetLod;
			}
			while ( next );
		}
	}

	for ( unsigned int i = 0; i < diskTriSoupCount[0]; i++ )
	{
		DiskTriangleSoup *soup = &diskTriSoups[0][i];
		short layerIndex = soup->castsShadow;
		if ( layerIndex > 0 )
		{
			std::map<short, LodLevel *>::iterator it = s_layerMap.find( layerIndex );
			if ( it != s_layerMap.end() )
			{
				LodLevel *level = it->second;
				bool noShadow = false;
				for ( std::vector<LodInfo *>::iterator info = level->infos.begin(), infoEnd = level->infos.end(); info != infoEnd; ++info )
				{
					if ( (*info)->noShadow )
					{
						noShadow = true;
						break;
					}
				}
				if ( level->isFirst && !noShadow )
					soup->castsShadow = 1;
				else
					soup->castsShadow = 0;
				level->surfaces.push_back( i );
			}
		}
	}

	numLodChains = s_lodGroups.size();
	numLodInfos = 0;
	numLodSurfaces = 0;
	for ( std::vector<LodGroup>::iterator group = s_lodGroups.begin(), groupEnd = s_lodGroups.end(); group != groupEnd; ++group )
	{
		numLodInfos += group->levels.size();
		for ( std::vector<LodLevel>::iterator level = group->levels.begin(), levelEnd = group->levels.end(); level != levelEnd; ++level )
			numLodSurfaces += level->surfaces.size();
	}

	ReallocLodLump( diskLodChains, numLodChains );
	ReallocLodLump( diskLodInfos, numLodInfos );
	ReallocLodLump( diskLodSurfaces, numLodSurfaces );

	int levelCount = 0;
	int surfaceCount = 0;
	int chainCount = 0;
	for ( std::vector<LodGroup>::iterator group = s_lodGroups.begin(), groupEnd = s_lodGroups.end(); group != groupEnd; ++group )
	{
		DiskLodChain *chain = &diskLodChains[chainCount++];

		chain->lodInfoCount = 0;
		math::Position3 center = group->GetCenter();
		chain->origin[0] = center.GetX();
		chain->origin[1] = center.GetY();
		chain->origin[2] = center.GetZ();
		chain->firstLodInfo = levelCount;

		float farDist = 0;
		for ( std::vector<LodLevel>::iterator level = group->levels.begin(), levelEnd = group->levels.end(); level != levelEnd; ++level )
		{
			DiskLodInfo *diskLevel = &diskLodInfos[levelCount++];
			const LodInfo *info = level->infos[0];

			diskLevel->dist = info->nearDist;
			farDist = info->farDist;
			unsigned int surfCount = level->surfaces.size();
			if ( surfCount )
			{
				unsigned int *out = &diskLodSurfaces[surfaceCount];
				memcpy( out, &level->surfaces[0], surfCount * sizeof( int ) );
				diskLevel->firstSurf = surfaceCount;
				diskLevel->surfCount = surfCount;
				surfaceCount += surfCount;
			}
			else
				Error( "Error: lod_info with layer name %s has no lod surfaces.  (You can have lod_infos in prefabs but not prefabs in lod layers)", info->layerName.c_str() );
			++chain->lodInfoCount;
		}
		chain->lastDist = farDist;
	}
}

bool IsLodOriginNear( const math::Position3 &origin, const std::vector<LodInfo *> &infos )
{
	if ( infos.size() == 0 )
		return true;

	bool isNear = false;
	float nearDistSq = infos[0]->mergeDist * infos[0]->mergeDist;
	float maxDistSq = s_lodMaxMergeDist * s_lodMaxMergeDist;
	for ( std::vector<LodInfo *>::const_iterator it = infos.begin(), itEnd = infos.end(); it != itEnd; ++it )
	{
		math::Position3 infoOrigin;
		infoOrigin = (*it)->origin;
		float distSq = LengthSq( origin - infoOrigin );
		if ( distSq < nearDistSq )
			isNear = true;
		if ( distSq > maxDistSq )
			return false;
	}
	return isNear;
}

bool ParseLodInfo( entity_t *ent, const LayerKey &layer, const char *prefabName )
{
	const char *classname = ValueForKey( ent, "classname" );
	if ( !classname || strcmp( classname, "lod_info" ) )
		return false;

	unsigned short layerIndex = GetLayerIndex( layer );
	LodInfo info;
	math::Position3 pos( ent->origin[0], ent->origin[1], ent->origin[2] );
	info.origin.x = pos.GetX();
	info.origin.y = pos.GetY();
	info.origin.z = pos.GetZ();
	info.layerIndex = layerIndex;
	if ( prefabName )
		info.prefabName = prefabName;
	info.layerName = layer.name;

	const char *nearValue = ValueForKey( ent, "near" );
	const char *farValue = ValueForKey( ent, "far" );
	const char *target = ValueForKey( ent, "target" );
	const char *targetName = ValueForKey( ent, "targetname" );
	const char *mergeDist = ValueForKey( ent, "merge_dist" );
	const char *noShadow = ValueForKey( ent, "no_shadow" );

	if ( nearValue && *nearValue )
		info.nearDist = atof( nearValue );
	else
		info.nearDist = 0;
	if ( farValue && *farValue )
		info.farDist = atof( farValue );
	else
		info.farDist = FLT_MAX;
	if ( target )
	{
		info.target.name = target;
		info.target.prefabIndex = layer.prefabIndex;
	}
	if ( targetName )
	{
		info.targetName.name = targetName;
		info.targetName.prefabIndex = layer.prefabIndex;
	}
	info.noShadow = noShadow && *noShadow && atoi( noShadow );
	if ( mergeDist && *mergeDist )
		info.mergeDist = atof( mergeDist );
	s_lodInfos.push_back( info );
	return true;
}

void FinishLods( void )
{
	LinkLods();
	BuildLodGroups();
	MergeLodGroups();
	AssignLodLevels();
}
