/*
===========================================================================
cod2map (Call of Duty: World at War) - physics constraint asset types.
===========================================================================
*/

#ifndef __PHYSCONSTRAINTS_DB_H__
#define __PHYSCONSTRAINTS_DB_H__

struct Material;

enum ConstraintType
{
	CONSTRAINT_NONE = 0,
	CONSTRAINT_POINT = 1,
	CONSTRAINT_DISTANCE = 2,
	CONSTRAINT_HINGE = 3,
	CONSTRAINT_JOINT = 4,
	CONSTRAINT_ACTUATOR = 5,
	CONSTRAINT_FAKE_SHAKE = 6,
	CONSTRAINT_LAUNCH = 7,
	CONSTRAINT_ROPE = 8,
	NUM_CONSTRAINT_TYPES = 9
};

enum AttachPointType
{
	ATTACH_POINT_WORLD = 0,
	ATTACH_POINT_DYNENT = 1,
	ATTACH_POINT_ENT = 2,
	ATTACH_POINT_BONE = 3
};

struct PhysConstraint
{
	unsigned short targetname;
	ConstraintType type;
	AttachPointType attach_point_type1;
	int target_index1;
	unsigned short target_ent1;
	char *target_bone1;
	AttachPointType attach_point_type2;
	int target_index2;
	unsigned short target_ent2;
	char *target_bone2;
	float offset[3];
	float pos[3];
	float pos2[3];
	float dir[3];
	int flags;
	int timeout;
	int min_health;
	int max_health;
	float distance;
	float damp;
	float power;
	float scale[3];
	float spin_scale;
	float minAngle;
	float maxAngle;
	Material *material;
	int constraintHandle;
	int rope_index;
};

struct PhysConstraints
{
	char *name;
	unsigned int count;
	PhysConstraint data[16];
};

PhysConstraints *PhysConstraintsLoadFile( const char *name, void *( *Alloc )( int ) );
PhysConstraints *PhysConstraintsPrecache( const char *name, void *( *Alloc )( int ) );

#endif
