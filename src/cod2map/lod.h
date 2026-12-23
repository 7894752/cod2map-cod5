#ifndef LOD_H
#define LOD_H

#include <string>
#include <vector>
#include <map>
#include "layers.h"

namespace math
{
	struct __declspec(align(16)) Float4
	{
		float	x;
		float	y;
		float	z;
		float	w;
	};

	class Position3
	{
	public:
		struct Packed
		{
			float	x;
			float	y;
			float	z;

			Packed() {}
			Packed( float x, float y, float z ) { this->x = x; this->y = y; this->z = z; }
			Packed( const Position3 &position ) { x = position.GetX(); y = position.GetY(); z = position.GetZ(); }
		};

		Position3() {}
		Position3( float x, float y, float z ) { v.x = x; v.y = y; v.z = z; v.w = 0; }
		float GetX() const { return v.x; }
		float GetY() const { return v.y; }
		float GetZ() const { return v.z; }
		operator Float4 &() { return v; }
		void Set( const Packed &p ) { Float4 &out = *this; out.x = p.x; out.y = p.y; out.z = p.z; }
		Position3 &operator=( const Packed &p ) { Set( p ); return *this; }
		explicit Position3( const Packed &p ) { v.x = p.x; v.y = p.y; v.z = p.z; v.w = 0; }
		friend float LengthSq( const Position3 &a )
		{
			return a.v.x * a.v.x + a.v.y * a.v.y + a.v.z * a.v.z;
		}
		friend Position3 operator-( const Position3 &a, const Position3 &b )
		{
			Position3 result;
			result.v.x = a.v.x - b.v.x;
			result.v.y = a.v.y - b.v.y;
			result.v.z = a.v.z - b.v.z;
			result.v.w = a.v.w - b.v.w;
			return result;
		}
		Position3 &operator+=( const Position3 &other ) { v.x += other.v.x; v.y += other.v.y; v.z += other.v.z; v.w += other.v.w; return *this; }
		Position3 &operator*=( float scale ) { v.x *= scale; v.y *= scale; v.z *= scale; v.w *= scale; return *this; }
		static Position3 Zero() { Position3 result; result.v.x = 0; result.v.y = 0; result.v.z = 0; result.v.w = 0; return result; }

		Float4	v;
	};
}

struct LodInfo
{
	float			nearDist;
	float			farDist;
	float			mergeDist;
	LayerKey		target;
	LayerKey		targetName;
	LodInfo			*targetLod;
	LodInfo			*targetedBy;
	math::Position3::Packed		origin;
	short			layerIndex;
	bool			noShadow;
	std::string		prefabName;
	std::string		layerName;

	LodInfo();
};

struct LodLevel
{
	int							index;
	bool						isFirst;
	std::vector<LodInfo *>		infos;
	std::vector<unsigned int>			surfaces;
};

struct LodGroup
{
	std::vector<math::Position3::Packed>		origins;
	std::vector<LodLevel>		levels;
	float						mergeDist;

	math::Position3 GetCenter() const;
};

unsigned short AddAutoLod( const vec3_t origin, float nearDist, float farDist, const char *name, int number, int prefab );
bool ParseLodInfo( entity_t *ent, const LayerKey &layer, const char *prefabName );
int LodLevelIndex( int layerIndex );
bool IsFirstLodLevel( unsigned short layerIndex );
void FinishLods( void );
void EmitLods( void );

#endif
