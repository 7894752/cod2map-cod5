/*
===========================================================================
cod2map (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/

#include <stddef.h>
#include <string.h>
#include "../universal/q_shared.h"
#include "../universal/assertive.h"
#include "../universal/com_memory.h"
#include "../universal/file_system.h"
#include "physconstraints_db.h"

enum
{
	CFT_TYPE = CSPFT_NUM_BASE_FIELD_TYPES,
	CFT_NUM
};

static const char *s_constraintTypeNames[NUM_CONSTRAINT_TYPES] =
{
	"none",
	"point",
	"distance",
	"hinge",
	"joint",
	"actuator",
	"fake_shake",
	"launch",
	"rope"
};

static cspField_t physConstraintsFields[] =
{
	{ "c1_type", offsetof( PhysConstraints, data[0].type ), CFT_TYPE },
	{ "c1_bone1_name", offsetof( PhysConstraints, data[0].target_bone1 ), CSPFT_STRING },
	{ "c1_bone2_name", offsetof( PhysConstraints, data[0].target_bone2 ), CSPFT_STRING },
	{ "c1_offsetX", offsetof( PhysConstraints, data[0].offset[0] ), CSPFT_FLOAT },
	{ "c1_offsetY", offsetof( PhysConstraints, data[0].offset[1] ), CSPFT_FLOAT },
	{ "c1_offsetZ", offsetof( PhysConstraints, data[0].offset[2] ), CSPFT_FLOAT },
	{ "c1_timeout", offsetof( PhysConstraints, data[0].timeout ), CSPFT_INT },
	{ "c1_min_health", offsetof( PhysConstraints, data[0].min_health ), CSPFT_INT },
	{ "c1_max_health", offsetof( PhysConstraints, data[0].max_health ), CSPFT_INT },
	{ "c1_damp", offsetof( PhysConstraints, data[0].damp ), CSPFT_FLOAT },
	{ "c1_power", offsetof( PhysConstraints, data[0].power ), CSPFT_FLOAT },
	{ "c1_spin_scale", offsetof( PhysConstraints, data[0].spin_scale ), CSPFT_FLOAT },
	{ "c1_shakescalex", offsetof( PhysConstraints, data[0].scale[0] ), CSPFT_FLOAT },
	{ "c1_shakescaley", offsetof( PhysConstraints, data[0].scale[1] ), CSPFT_FLOAT },
	{ "c1_shakescalez", offsetof( PhysConstraints, data[0].scale[2] ), CSPFT_FLOAT },
	{ "c1_min_angle", offsetof( PhysConstraints, data[0].minAngle ), CSPFT_FLOAT },
	{ "c1_max_angle", offsetof( PhysConstraints, data[0].maxAngle ), CSPFT_FLOAT },
	{ "c1_yaw", offsetof( PhysConstraints, data[0].scale[1] ), CSPFT_FLOAT },
	{ "c1_pitch", offsetof( PhysConstraints, data[0].scale[0] ), CSPFT_FLOAT },
	{ "c2_type", offsetof( PhysConstraints, data[1].type ), CFT_TYPE },
	{ "c2_bone1_name", offsetof( PhysConstraints, data[1].target_bone1 ), CSPFT_STRING },
	{ "c2_bone2_name", offsetof( PhysConstraints, data[1].target_bone2 ), CSPFT_STRING },
	{ "c2_offsetX", offsetof( PhysConstraints, data[1].offset[0] ), CSPFT_FLOAT },
	{ "c2_offsetY", offsetof( PhysConstraints, data[1].offset[1] ), CSPFT_FLOAT },
	{ "c2_offsetZ", offsetof( PhysConstraints, data[1].offset[2] ), CSPFT_FLOAT },
	{ "c2_timeout", offsetof( PhysConstraints, data[1].timeout ), CSPFT_INT },
	{ "c2_min_health", offsetof( PhysConstraints, data[1].min_health ), CSPFT_INT },
	{ "c2_max_health", offsetof( PhysConstraints, data[1].max_health ), CSPFT_INT },
	{ "c2_damp", offsetof( PhysConstraints, data[1].damp ), CSPFT_FLOAT },
	{ "c2_power", offsetof( PhysConstraints, data[1].power ), CSPFT_FLOAT },
	{ "c2_min_angle", offsetof( PhysConstraints, data[1].minAngle ), CSPFT_FLOAT },
	{ "c2_max_angle", offsetof( PhysConstraints, data[1].maxAngle ), CSPFT_FLOAT },
	{ "c3_type", offsetof( PhysConstraints, data[2].type ), CFT_TYPE },
	{ "c3_bone1_name", offsetof( PhysConstraints, data[2].target_bone1 ), CSPFT_STRING },
	{ "c3_bone2_name", offsetof( PhysConstraints, data[2].target_bone2 ), CSPFT_STRING },
	{ "c3_offsetX", offsetof( PhysConstraints, data[2].offset[0] ), CSPFT_FLOAT },
	{ "c3_offsetY", offsetof( PhysConstraints, data[2].offset[1] ), CSPFT_FLOAT },
	{ "c3_offsetZ", offsetof( PhysConstraints, data[2].offset[2] ), CSPFT_FLOAT },
	{ "c3_timeout", offsetof( PhysConstraints, data[2].timeout ), CSPFT_INT },
	{ "c3_min_health", offsetof( PhysConstraints, data[2].min_health ), CSPFT_INT },
	{ "c3_max_health", offsetof( PhysConstraints, data[2].max_health ), CSPFT_INT },
	{ "c3_damp", offsetof( PhysConstraints, data[2].damp ), CSPFT_FLOAT },
	{ "c3_power", offsetof( PhysConstraints, data[2].power ), CSPFT_FLOAT },
	{ "c3_min_angle", offsetof( PhysConstraints, data[2].minAngle ), CSPFT_FLOAT },
	{ "c3_max_angle", offsetof( PhysConstraints, data[2].maxAngle ), CSPFT_FLOAT },
	{ "c4_type", offsetof( PhysConstraints, data[3].type ), CFT_TYPE },
	{ "c4_bone1_name", offsetof( PhysConstraints, data[3].target_bone1 ), CSPFT_STRING },
	{ "c4_bone2_name", offsetof( PhysConstraints, data[3].target_bone2 ), CSPFT_STRING },
	{ "c4_offsetX", offsetof( PhysConstraints, data[3].offset[0] ), CSPFT_FLOAT },
	{ "c4_offsetY", offsetof( PhysConstraints, data[3].offset[1] ), CSPFT_FLOAT },
	{ "c4_offsetZ", offsetof( PhysConstraints, data[3].offset[2] ), CSPFT_FLOAT },
	{ "c4_timeout", offsetof( PhysConstraints, data[3].timeout ), CSPFT_INT },
	{ "c4_min_health", offsetof( PhysConstraints, data[3].min_health ), CSPFT_INT },
	{ "c4_max_health", offsetof( PhysConstraints, data[3].max_health ), CSPFT_INT },
	{ "c4_damp", offsetof( PhysConstraints, data[3].damp ), CSPFT_FLOAT },
	{ "c4_power", offsetof( PhysConstraints, data[3].power ), CSPFT_FLOAT },
	{ "c4_min_angle", offsetof( PhysConstraints, data[3].minAngle ), CSPFT_FLOAT },
	{ "c4_max_angle", offsetof( PhysConstraints, data[3].maxAngle ), CSPFT_FLOAT },
};

/*
=============
PhysConstraints_Strcpy
=============
*/
static void PhysConstraints_Strcpy( unsigned char *member, const char *keyValue )
{
	char **memberString;
	char *buf;

	memberString = (char **)member;
	if ( !*keyValue )
	{
		*memberString = "";
		return;
	}
	buf = (char *)Hunk_AllocLowAlignInternal( strlen( keyValue ) + 1, 1 );
	strcpy( buf, keyValue );
	*memberString = buf;
}

/*
=============
CON_ParseSpecificField
=============
*/
static int CON_ParseSpecificField( unsigned char *pStruct, const char *pValue, const int fieldType, const int fieldOffset )
{
	PhysConstraints *constraints;
	int i;

	constraints = (PhysConstraints *)pStruct;
	PhysConstraint &constraint = constraints->data[constraints->count];
	if ( fieldType != CFT_TYPE )
	{
		Com_Error( ERR_DROP, "Bad constraint field type %i\n", fieldType );
		return 0;
	}
	for ( i = 0; i < NUM_CONSTRAINT_TYPES; i++ )
	{
		if ( !I_stricmp( pValue, s_constraintTypeNames[i] ) )
		{
			if ( i != CONSTRAINT_NONE )
			{
				constraint.type = (ConstraintType)i;
				if ( constraints->count >= ARRAY_COUNT( constraints->data ) )
					Com_Error( ERR_DROP, "Cosntraints array overflow\n" );
				constraints->count++;
			}
			break;
		}
	}
	if ( i == NUM_CONSTRAINT_TYPES )
		Com_Error( ERR_DROP, "Unknown constraint type [s]\n", pValue );
	return 1;
}

/*
=============
PhysConstraintsLoadFile
=============
*/
PhysConstraints *PhysConstraintsLoadFile( const char *name, void *( *Alloc )( int ) )
{
	char filename[MAX_QPATH];
	char buffer[8192];
	const char *identifierStr;
	int fileSize;
	int fileHandle;
	PhysConstraints *physConstraints;

	identifierStr = "PHYSCONSTRAINTS";
	const int identifierStrLength = strlen( identifierStr );

	if ( !strlen( name ) )
		return NULL;
	if ( Com_sprintf( filename, sizeof( filename ), "physconstraints/%s", name ) < 0 )
	{
		Com_PrintError( CON_CHANNEL_PHYS, "ERROR: filename '%s' too long\n", filename );
		return NULL;
	}
	fileSize = FS_FOpenFileByMode( filename, &fileHandle, FS_READ );
	if ( fileSize < 0 )
	{
		Com_PrintError( CON_CHANNEL_PHYS, "ERROR: physics constraints '%s' not found\n", name );
		return NULL;
	}
	FS_Read( buffer, identifierStrLength, fileHandle );
	buffer[identifierStrLength] = 0;
	if ( strncmp( buffer, identifierStr, identifierStrLength ) )
	{
		Com_PrintError( CON_CHANNEL_PHYS, "ERROR: file [%s] is not a physics constraints file\n", name );
		FS_FCloseFile( fileHandle );
		return NULL;
	}
	if ( fileSize - identifierStrLength >= (int)sizeof( buffer ) )
	{
		Com_PrintError( CON_CHANNEL_PHYS, "ERROR: physics constraints file [%s] is to big\n", name );
		FS_FCloseFile( fileHandle );
		return NULL;
	}
	FS_Read( buffer, fileSize - identifierStrLength, fileHandle );
	buffer[fileSize - identifierStrLength] = 0;
	FS_FCloseFile( fileHandle );
	if ( !Info_Validate( buffer ) )
	{
		Com_PrintError( CON_CHANNEL_PHYS, "ERROR: physics constraints file [%s] is not valid\n", name );
		return NULL;
	}

	physConstraints = (PhysConstraints *)Alloc( sizeof( PhysConstraints ) );
	memset( physConstraints, 0, sizeof( PhysConstraints ) );
	for ( int i = 0; i < ARRAY_COUNT( physConstraints->data ); i++ )
	{
		physConstraints->data[i].target_bone1 = "";
		physConstraints->data[i].attach_point_type1 = ATTACH_POINT_BONE;
		physConstraints->data[i].target_bone2 = "";
		physConstraints->data[i].attach_point_type2 = ATTACH_POINT_BONE;
	}
	if ( !ParseConfigStringToStruct( (unsigned char *)physConstraints, physConstraintsFields, ARRAY_COUNT( physConstraintsFields ),
			buffer, CFT_NUM, CON_ParseSpecificField, PhysConstraints_Strcpy ) )
		return NULL;
	int count = physConstraints->count;
	for ( int ci = 0; ci < count; ci++ )
	{
		PhysConstraint &constraint = physConstraints->data[ci];
		if ( constraint.type == CONSTRAINT_ACTUATOR )
		{
			if ( physConstraints->count >= ARRAY_COUNT( physConstraints->data ) )
				Com_Error( ERR_DROP, "Cosntraints array overflow\n" );
			PhysConstraint &point_constraint = physConstraints->data[physConstraints->count++];
			point_constraint = constraint;
			point_constraint.type = CONSTRAINT_POINT;
		}
		else if ( constraint.type == CONSTRAINT_LAUNCH )
		{
			constraint.scale[2] = 0.0f;
		}
	}
	return physConstraints;
}

/*
=============
PhysConstraintsPrecache
=============
*/
PhysConstraints *PhysConstraintsPrecache( const char *name, void *( *Alloc )( int ) )
{
	PhysConstraints *physConstraints;

	physConstraints = (PhysConstraints *)Hunk_FindDataForFile( FILEDATA_PHYSCONSTRAINTS, name );
	if ( physConstraints )
		return physConstraints;
	if ( !Alloc )
		return NULL;
	physConstraints = PhysConstraintsLoadFile( name, Alloc );
	if ( physConstraints )
	{
		physConstraints->name = (char *)Hunk_SetDataForFile( FILEDATA_PHYSCONSTRAINTS, name, physConstraints, Alloc );
		return physConstraints;
	}
	return NULL;
}
