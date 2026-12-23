#include <algorithm>
#include <ctype.h>
#include <float.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../../common/q_shared.h"
#include "assertive.h"
#include "com_math.h"
#include "com_memory.h"
#include "q_parse.h"
#include "dvar.h"
#include "com_color.h"

#define DVAR_POOL_SIZE 4096
#define DVAR_HASH_SIZE 256
#define DVAR_HASH_CHARACTER_BIAS 119
#define DVAR_INVALID_ENUM_INDEX -1337

int dvar_modifiedFlags;
int dvarCount;
static bool isLoadingAutoExecGlobalFlag;
static bool isDvarSystemActive;
static const dvar_s *sortedDvars[DVAR_POOL_SIZE];
static const dvar_s *dvar_cheats;
static dvar_s *dvarHashTable[DVAR_HASH_SIZE];
static dvar_s dvarPool[DVAR_POOL_SIZE];
static bool areDvarsSorted = false;

/*
=============
Dvar_CompareNames
=============
*/
static bool Dvar_CompareNames(const dvar_s *dvar0, const dvar_s *dvar1);
static const char *Dvar_AllocNameString( const char *name );
static void Dvar_FreeNameString( const char *name );
static bool Dvar_ShouldFreeCurrentString(dvar_s *dvar);
static bool Dvar_ShouldFreeLatchedString(dvar_s *dvar);
static bool Dvar_ShouldFreeResetString(dvar_s *dvar);
static void Dvar_FreeString(DvarValue *value);
static void Dvar_AssignCurrentStringValue(
	dvar_s *dvar,
	DvarValue *dest,
	const char *string);
static void Dvar_AssignLatchedStringValue(
	dvar_s *dvar,
	DvarValue *dest,
	const char *string);
static void Dvar_AssignResetStringValue(
	dvar_s *dvar,
	DvarValue *dest,
	const char *string);
static DvarValue Dvar_StringToValue(
	unsigned char type,
	DvarLimits domain,
	const char *string);
static void Dvar_ClampVectorToDomain( float *vector, int components, float min, float max );
static bool Dvar_VectorInDomain( const float *vector, int components, float min, float max );
static const char *Dvar_DomainToString_Internal( unsigned char type, DvarLimits domain, char *outBuffer, int outBufferLen, int *outLineCount );
static int Dvar_ValuesEqual( unsigned char type, DvarValue val0, DvarValue val1 );
static void Dvar_SetLatchedValue(dvar_s *dvar, DvarValue value);
static dvar_s *Dvar_FindMalleableVar( const char *dvarName );
static void Dvar_MakeExplicitType(dvar_s *dvar, const char *dvarName, unsigned char type,
	unsigned short flags, DvarValue resetValue, DvarLimits domain);
static DvarValue Dvar_GetReinterpretedResetValue( dvar_s *dvar, DvarValue value, unsigned char type, unsigned short flags, DvarLimits domain );
static void Dvar_ReinterpretDvar(
	dvar_s *dvar,
	const char *dvarName,
	unsigned char type,
	unsigned short flags,
	DvarValue value,
	DvarLimits domain);
static const dvar_s *Dvar_RegisterNew(
	const char *dvarName,
	unsigned char type,
	unsigned short flags,
	DvarValue value,
	DvarLimits domain,
	const char *description);
static const dvar_s *Dvar_RegisterVariant( const char *dvarName, unsigned char type, unsigned short flags, DvarValue value, DvarLimits domain, const char *description );
static void Dvar_SetFromStringFromSource( const dvar_s *dvar, const char *string, DvarSetSource source );
void Dvar_SetVec4ByName(
	const char *dvarName, float x, float y, float z, float w);
void Dvar_SetColorByName(
	const char *dvarName, float r, float g, float b, float a);
dvar_s *Dvar_SetFromStringByNameFromSource(
	const char *dvarName, const char *string, DvarSetSource source, unsigned short flags);
void Dvar_Sort();

void Dvar_Sort()
{
	std::sort(sortedDvars, sortedDvars + dvarCount, Dvar_CompareNames);
	areDvarsSorted = true;
}

/*
=============
Dvar_CompareNames
=============
*/
static bool Dvar_CompareNames(const dvar_s *dvar0, const dvar_s *dvar1)
{
	return I_stricmp(dvar0->name, dvar1->name) < 0;
}

const dvar_s *Dvar_GetAtIndex( int index )
{
	bcassert( index, dvarCount );
	return &dvarPool[index];
}

void Dvar_ForEach(void (*callback)(const dvar_s *dvar, void *userData), void *userData)
{
	if (!areDvarsSorted)
		Dvar_Sort();
	for (int dvarIter = 0; dvarIter < dvarCount; ++dvarIter)
		callback(sortedDvars[dvarIter], userData);
}

void Dvar_ForEachName( void (*callback)( const char * ) )
{
	if ( !areDvarsSorted )
		Dvar_Sort();
	for ( int dvarIter = 0; dvarIter < dvarCount; ++dvarIter )
		callback( sortedDvars[dvarIter]->name );
}

void Dvar_SetInAutoExec( bool inAutoExec )
{
	isLoadingAutoExecGlobalFlag = inAutoExec;
}

bool Dvar_IsSystemActive( void )
{
	return isDvarSystemActive;
}

static long generateHashValue( const char *fname )
{
	int i;
	long hash;
	int letter;

	if ( !fname )
		Com_Error( ERR_DROP, "null name in generateHashValue" );
	hash = 0;
	i = 0;
	while ( fname[i] != '\0' )
	{
		letter = tolower( fname[i] );
		hash += letter * (i + DVAR_HASH_CHARACTER_BIAS);
		i++;
	}
	hash &= DVAR_HASH_SIZE - 1;
	return hash;
}

bool Dvar_IsValidName( const char *dvarName )
{
	int index;
	char nameChar;

	if ( !dvarName )
		return false;
	for ( index = 0; dvarName[index]; index++ )
	{
		nameChar = dvarName[index];
		if ( !isalnum( nameChar ) && nameChar != '_' )
			return false;
	}
	return true;
}

static const char *Dvar_AllocNameString( const char *name )
{
	return CopyStringInternal( name );
}

static void Dvar_FreeNameString( const char *name )
{
	FreeStringInternal( name );
}

static void Dvar_CopyString(const char *string, DvarValue *value)
{
	assert( string);
	value->string = CopyStringInternal(string);
}

static void Dvar_WeakCopyString(const char *string, DvarValue *value)
{
	assert( string);
	value->string = string;
}

static bool Dvar_ShouldFreeCurrentString(dvar_s *dvar)
{
	return dvar->current.string != 0 &&
		dvar->current.string != dvar->latched.string &&
		dvar->current.string != dvar->reset.string;
}

static bool Dvar_ShouldFreeLatchedString(dvar_s *dvar)
{
	return dvar->latched.string != 0 &&
		dvar->latched.string != dvar->current.string &&
		dvar->latched.string != dvar->reset.string;
}

static bool Dvar_ShouldFreeResetString(dvar_s *dvar)
{
	return dvar->reset.string != 0 &&
		dvar->reset.string != dvar->current.string &&
		dvar->reset.string != dvar->latched.string;
}

static void Dvar_FreeString(DvarValue *value)
{
	FreeStringInternal(value->string);
	value->string = 0;
}

static void Dvar_AssignCurrentStringValue(
	dvar_s *dvar,
	DvarValue *dest,
	const char *string)
{
	assert( string);
	if (dvar->latched.string && (string == dvar->latched.string || !strcmp(string, dvar->latched.string)))
	{
		Dvar_WeakCopyString(dvar->latched.string, dest);
	}
	else if (dvar->reset.string && (string == dvar->reset.string || !strcmp(string, dvar->reset.string)))
	{
		Dvar_WeakCopyString(dvar->reset.string, dest);
	}
	else
	{
		Dvar_CopyString(string, dest);
	}
}

static void Dvar_AssignLatchedStringValue(
	dvar_s *dvar,
	DvarValue *dest,
	const char *string)
{
	assert( string);
	if (dvar->current.string && (string == dvar->current.string || !strcmp(string, dvar->current.string)))
	{
		Dvar_WeakCopyString(dvar->current.string, dest);
	}
	else if (dvar->reset.string && (string == dvar->reset.string || !strcmp(string, dvar->reset.string)))
	{
		Dvar_WeakCopyString(dvar->reset.string, dest);
	}
	else
	{
		Dvar_CopyString(string, dest);
	}
}

static void Dvar_AssignResetStringValue(
	dvar_s *dvar,
	DvarValue *dest,
	const char *string)
{
	assert( string);
	if (dvar->current.string && (string == dvar->current.string || !strcmp(string, dvar->current.string)))
	{
		Dvar_WeakCopyString(dvar->current.string, dest);
	}
	else if (dvar->latched.string && (string == dvar->latched.string || !strcmp(string, dvar->latched.string)))
	{
		Dvar_WeakCopyString(dvar->latched.string, dest);
	}
	else
	{
		Dvar_CopyString(string, dest);
	}
}

const char *Dvar_EnumToString( const dvar_s *dvar )
{
	assert( dvar );
	assert( dvar->name );
	assertWithString( dvar->type == DVAR_TYPE_ENUM, dvar->name );
	assertWithString( dvar->domain.enumeration.strings, dvar->name );
	assertWithInt( dvar->current.integer >= 0 && dvar->current.integer < dvar->domain.enumeration.stringCount || dvar->current.integer == 0, dvar->current.integer );
	if ( !dvar->domain.enumeration.stringCount )
		return "";
	return dvar->domain.enumeration.strings[dvar->current.integer];
}

const char *Dvar_IndexStringToEnumString( const dvar_s *dvar, const char *indexString )
{
	int enumIndex;
	int indexStringLength;
	int indexStringIndex;

	assert( dvar );
	assert( dvar->name );
	assertWithString( dvar->type == DVAR_TYPE_ENUM, dvar->name );
	assertWithString( dvar->domain.enumeration.strings, dvar->name );
	assertWithString( indexString, dvar->name );

	if ( !dvar->domain.enumeration.stringCount )
		return "";
	indexStringLength = I_strlen( indexString );
	for ( indexStringIndex = 0; indexStringIndex < indexStringLength; indexStringIndex++ )
	{
		if ( !isdigit( indexString[indexStringIndex] ) )
			return "";
	}
	enumIndex = atoi( indexString );
	if ( enumIndex < 0 || enumIndex >= dvar->domain.enumeration.stringCount )
		return "";
	return dvar->domain.enumeration.strings[enumIndex];
}

static const char *Dvar_ValueToString( const dvar_s *dvar, DvarValue value )
{
	switch ( dvar->type )
	{
	case DVAR_TYPE_BOOL:
		return value.enabled ? "1" : "0";
	case DVAR_TYPE_INT:
		return va( "%i", value.integer );
	case DVAR_TYPE_FLOAT:
		return va( "%g", value.value );
	case DVAR_TYPE_FLOAT_2:
		return va( "%g %g", value.vector[0], value.vector[1] );
	case DVAR_TYPE_FLOAT_3:
		return va( "%g %g %g", value.vector[0], value.vector[1], value.vector[2] );
	case DVAR_TYPE_FLOAT_4:
		return va( "%g %g %g %g", value.vector[0], value.vector[1], value.vector[2], value.vector[3] );
	case DVAR_TYPE_COLOR:
		return va( "%g %g %g %g", value.color[0] * (1.0f / 255.0f), value.color[1] * (1.0f / 255.0f), value.color[2] * (1.0f / 255.0f), value.color[3] * (1.0f / 255.0f) );
	case DVAR_TYPE_ENUM:
		assertWithInt( value.integer >= 0 && value.integer < dvar->domain.enumeration.stringCount || value.integer == 0, value.integer );

		if ( !dvar->domain.enumeration.stringCount )
			return "";
		return dvar->domain.enumeration.strings[value.integer];
	case DVAR_TYPE_STRING:
		assertWithString( value.string, dvar->name );

		return va( "%s", value.string );
	default:
		sanityCheckFail( va( "unhandled dvar type '%i'", dvar->type ) );
		return "";
	}
}

static bool Dvar_StringToBool( const char *string )
{
	assert( string );
	return atoi( string ) != 0;
}

static int Dvar_StringToInt( const char *string )
{
	assert( string );
	return atoi( string );
}

static float Dvar_StringToFloat( const char *string )
{
	assert( string );
	return (float)atof( string );
}

static void Dvar_StringToVec2(const char *string, float vector[2])
{
	assert( string);
	Vec2Clear( vector );
	sscanf(string, "%g %g", &vector[0], &vector[1]);
}

static void Dvar_StringToVec3(const char *string, float vector[3])
{
	assert( string);
	Vec3Clear( vector );
	if (*string != '(')
		sscanf(string, "%g %g %g", &vector[0], &vector[1], &vector[2]);
	else
		sscanf(string, "( %g, %g, %g )", &vector[0], &vector[1], &vector[2]);
}

static void Dvar_StringToVec4(const char *string, float vector[4])
{
	assert( string);
	Vec4Clear(vector);
	sscanf(string, "%g %g %g %g", &vector[0], &vector[1], &vector[2], &vector[3]);
}

static int Dvar_StringToEnum( const DvarLimits *domain, const char *string )
{
	int stringIndex;
	const char *digit;
	int len;

	assert( domain );
	assert( string );
	for ( stringIndex = 0; stringIndex < domain->enumeration.stringCount; stringIndex++ )
	{
		if ( !I_stricmp( string, domain->enumeration.strings[stringIndex] ) )
			return stringIndex;
	}
	stringIndex = 0;
	for ( digit = string; *digit; digit++ )
	{
		if ( *digit < '0' || *digit > '9' )
			return DVAR_INVALID_ENUM_INDEX;
		stringIndex = stringIndex * 10 + *digit - '0';
	}
	if ( stringIndex >= 0 && stringIndex < domain->enumeration.stringCount )
		return stringIndex;
	len = I_strlen( string );
	for ( stringIndex = 0; stringIndex < domain->enumeration.stringCount; stringIndex++ )
	{
		if ( !I_strnicmp( string, domain->enumeration.strings[stringIndex], len ) )
			return stringIndex;
	}
	return DVAR_INVALID_ENUM_INDEX;
}

static void Dvar_StringToColor( const char *string, unsigned char color[4] )
{
	float colorVec[4];

	Vec4Clear( colorVec );
	sscanf( string, "%g %g %g %g", &colorVec[0], &colorVec[1], &colorVec[2], &colorVec[3] );
	color[0] = (unsigned char)FastRound( 255.0f * I_fmax( 0.0f, I_fmin( 1.0f, colorVec[0] ) ) );
	color[1] = (unsigned char)FastRound( 255.0f * I_fmax( 0.0f, I_fmin( 1.0f, colorVec[1] ) ) );
	color[2] = (unsigned char)FastRound( 255.0f * I_fmax( 0.0f, I_fmin( 1.0f, colorVec[2] ) ) );
	color[3] = (unsigned char)FastRound( 255.0f * I_fmax( 0.0f, I_fmin( 1.0f, colorVec[3] ) ) );
}

static DvarValue Dvar_StringToValue(
	unsigned char type,
	DvarLimits domain,
	const char *string)
{
	assert( string);

	DvarValue value;
	switch (type)
	{
	case DVAR_TYPE_BOOL:
		value.enabled = Dvar_StringToBool(string);
		break;
	case DVAR_TYPE_INT:
		value.integer = Dvar_StringToInt(string);
		break;
	case DVAR_TYPE_FLOAT:
		value.value = Dvar_StringToFloat(string);
		break;
	case DVAR_TYPE_FLOAT_2:
		Dvar_StringToVec2(string, value.vector);
		break;
	case DVAR_TYPE_FLOAT_3:
		Dvar_StringToVec3(string, value.vector);
		break;
	case DVAR_TYPE_FLOAT_4:
		Dvar_StringToVec4(string, value.vector);
		break;
	case DVAR_TYPE_ENUM:
		value.integer = Dvar_StringToEnum(&domain, string);
		break;
	case DVAR_TYPE_STRING:
		value.string = string;
		break;
	case DVAR_TYPE_COLOR:
		Dvar_StringToColor(string, value.color);
		break;
	default:
		sanityCheckFail( va( "unhandled dvar type '%i'", type ) );
		value.integer = 0;
		break;
	}
	return value;
}

const char *Dvar_DisplayableValue( const dvar_s *dvar )
{
	assert( dvar );
	return Dvar_ValueToString( dvar, dvar->current );
}

const char *Dvar_DisplayableResetValue( const dvar_s *dvar )
{
	assert( dvar );
	return Dvar_ValueToString( dvar, dvar->reset );
}

const char *Dvar_DisplayableLatchedValue( const dvar_s *dvar )
{
	assert( dvar );
	return Dvar_ValueToString( dvar, dvar->latched );
}

static void Dvar_ClampVectorToDomain( float *vector, int components, float min, float max )
{
	int channel;

	for ( channel = 0; channel < components; channel++ )
	{
		if ( vector[channel] < min )
			vector[channel] = min;
		else if ( vector[channel] > max )
			vector[channel] = max;
	}
}

static bool Dvar_VectorInDomain( const float *vector, int components, float min, float max )
{
	int channel;

	for ( channel = 0; channel < components; channel++ )
	{
		if ( vector[channel] < min )
			return false;
		if ( vector[channel] > max )
			return false;
	}
	return true;
}

static DvarValue Dvar_ClampValueToDomain( unsigned char type, DvarValue value, const DvarValue resetValue, DvarLimits domain )
{
	switch ( type )
	{
	case DVAR_TYPE_BOOL:
		value.enabled = value.enabled != 0;
		break;
	case DVAR_TYPE_INT:
		assert( domain.integer.min <= domain.integer.max );

		if ( value.integer < domain.integer.min )
			value.integer = domain.integer.min;
		else if ( value.integer > domain.integer.max )
			value.integer = domain.integer.max;
		break;
	case DVAR_TYPE_FLOAT:
		if ( value.value < domain.value.min )
			value.value = domain.value.min;
		else if ( value.value > domain.value.max )
			value.value = domain.value.max;
		break;
	case DVAR_TYPE_FLOAT_2:
		Dvar_ClampVectorToDomain( value.vector, 2, domain.value.min, domain.value.max );
		break;
	case DVAR_TYPE_FLOAT_3:
		Dvar_ClampVectorToDomain( value.vector, 3, domain.value.min, domain.value.max );
		break;
	case DVAR_TYPE_FLOAT_4:
		Dvar_ClampVectorToDomain( value.vector, 4, domain.value.min, domain.value.max );
		break;
	case DVAR_TYPE_STRING:
		break;
	case DVAR_TYPE_ENUM:
		if ( value.integer < 0 || value.integer >= domain.enumeration.stringCount )
		{
			value.integer = resetValue.integer;
			assertWithInt( value.integer >= 0 && value.integer < domain.enumeration.stringCount || value.integer == 0, value.integer );
		}
		break;
	case DVAR_TYPE_COLOR:
		break;
	default:
		sanityCheckFail( va( "unhandled dvar type '%i'", type ) );
		break;
	}
	return value;
}

bool Dvar_ValueInDomain( unsigned char type, DvarValue value, DvarLimits domain )
{
	switch ( type )
	{
	case DVAR_TYPE_BOOL:
		assert( value.enabled == true || value.enabled == false );

		return true;
	case DVAR_TYPE_INT:
		assert( domain.integer.min <= domain.integer.max );

		if ( value.integer < domain.integer.min )
			return false;
		if ( value.integer > domain.integer.max )
			return false;
		return true;
	case DVAR_TYPE_FLOAT:
		if ( value.value < domain.value.min )
			return false;
		else if ( value.value > domain.value.max )
			return false;
		return true;
	case DVAR_TYPE_ENUM:
		return value.integer >= 0 && value.integer < domain.enumeration.stringCount || value.integer == 0;
	case DVAR_TYPE_FLOAT_2:
		return Dvar_VectorInDomain( value.vector, 2, domain.value.min, domain.value.max );
	case DVAR_TYPE_FLOAT_3:
		return Dvar_VectorInDomain( value.vector, 3, domain.value.min, domain.value.max );
	case DVAR_TYPE_FLOAT_4:
		return Dvar_VectorInDomain( value.vector, 4, domain.value.min, domain.value.max );
	case DVAR_TYPE_STRING:
		return true;
	case DVAR_TYPE_COLOR:
		return true;
	default:
		sanityCheckFail( va( "unhandled dvar type '%i'", type ) );
		return false;
	}
}

static void Dvar_VectorDomainToString( int components, DvarLimits domain, char *outBuffer, int outBufferLen )
{
	if ( domain.value.min != -FLT_MAX )
	{
		if ( domain.value.max != FLT_MAX )
			_snprintf( outBuffer, outBufferLen, "Domain is any %iD vector with components from %g to %g", components, domain.value.min, domain.value.max );
		else
			_snprintf( outBuffer, outBufferLen, "Domain is any %iD vector with components %g or bigger", components, domain.value.min );
	}
	else if ( domain.value.max != FLT_MAX )
		_snprintf( outBuffer, outBufferLen, "Domain is any %iD vector with components %g or smaller", components, domain.value.max );
	else
		_snprintf( outBuffer, outBufferLen, "Domain is any %iD vector", components );
}

static const char *Dvar_DomainToString_Internal( unsigned char type, DvarLimits domain, char *outBuffer, int outBufferLen, int *outLineCount )
{
	char *outBufferEnd;
	char *outBufferWalk;
	int charsWritten;
	int stringIndex;

	assert( outBufferLen > 0 );

	outBufferEnd = &outBuffer[outBufferLen];
	if ( outLineCount )
		*outLineCount = 0;
	switch ( type )
	{
	case DVAR_TYPE_BOOL:
		_snprintf( outBuffer, outBufferLen, "Domain is 0 or 1" );
		break;
	case DVAR_TYPE_INT:
		if ( domain.integer.min != INT_MIN )
		{
			if ( domain.integer.max != INT_MAX )
				_snprintf( outBuffer, outBufferLen, "Domain is any integer from %i to %i", domain.integer.min, domain.integer.max );
			else
				_snprintf( outBuffer, outBufferLen, "Domain is any integer %i or bigger", domain.integer.min );
		}
		else if ( domain.integer.max != INT_MAX )
			_snprintf( outBuffer, outBufferLen, "Domain is any integer %i or smaller", domain.integer.max );
		else
			_snprintf( outBuffer, outBufferLen, "Domain is any integer" );
		break;
	case DVAR_TYPE_FLOAT:
		if ( domain.value.min != -FLT_MAX )
		{
			if ( domain.value.max != FLT_MAX )
				_snprintf( outBuffer, outBufferLen, "Domain is any number from %g to %g", domain.value.min, domain.value.max );
			else
				_snprintf( outBuffer, outBufferLen, "Domain is any number %g or bigger", domain.value.min );
		}
		else if ( domain.value.max != FLT_MAX )
			_snprintf( outBuffer, outBufferLen, "Domain is any number %g or smaller", domain.value.max );
		else
			_snprintf( outBuffer, outBufferLen, "Domain is any number" );
		break;
	case DVAR_TYPE_FLOAT_2:
		Dvar_VectorDomainToString( 2, domain, outBuffer, outBufferLen );
		break;
	case DVAR_TYPE_FLOAT_3:
		Dvar_VectorDomainToString( 3, domain, outBuffer, outBufferLen );
		break;
	case DVAR_TYPE_FLOAT_4:
		Dvar_VectorDomainToString( 4, domain, outBuffer, outBufferLen );
		break;
	case DVAR_TYPE_STRING:
		_snprintf( outBuffer, outBufferLen, "Domain is any text" );
		break;
	case DVAR_TYPE_ENUM:
		charsWritten = _snprintf( outBuffer, outBufferEnd - outBuffer, "Domain is one of the following:" );
		if ( charsWritten < 0 )
			break;
		outBufferWalk = outBuffer + charsWritten;
		for ( stringIndex = 0; stringIndex < domain.enumeration.stringCount; stringIndex++ )
		{
			charsWritten = _snprintf( outBufferWalk, outBufferEnd - outBufferWalk, "\n  %2i: %s", stringIndex, domain.enumeration.strings[stringIndex] );
			if ( charsWritten < 0 )
				break;
			if ( outLineCount )
				++*outLineCount;
			outBufferWalk += charsWritten;
		}
		break;
	case DVAR_TYPE_COLOR:
		_snprintf( outBuffer, outBufferLen, "Domain is any 4-component color, in RGBA format" );
		break;
	default:
		sanityCheckFail( va( "unhandled dvar type '%i'", type ) );
		outBuffer[0] = 0;
		break;
	}
	outBufferEnd[-1] = 0;
	return outBuffer;
}

const char *Dvar_DomainToString( unsigned char type, DvarLimits domain, char *outBuffer, int outBufferLen )
{
	return Dvar_DomainToString_Internal( type, domain, outBuffer, outBufferLen, NULL );
}

const char *Dvar_DomainToString_GetLines( unsigned char type, DvarLimits domain, char *outBuffer, int outBufferLen, int *outLineCount )
{
	assert( outLineCount );
	return Dvar_DomainToString_Internal( type, domain, outBuffer, outBufferLen, outLineCount );
}

void Dvar_PrintDomain( unsigned char type, DvarLimits domain )
{
	char domainBuffer[1024];

	Com_Printf( CON_CHANNEL_SYSTEM, "  %s\n", Dvar_DomainToString( type, domain, domainBuffer, sizeof( domainBuffer ) ) );
}

static int Dvar_ValuesEqual( unsigned char type, DvarValue val0, DvarValue val1 )
{
	switch ( type )
	{
	case DVAR_TYPE_BOOL:
		return val0.enabled == val1.enabled;
	case DVAR_TYPE_INT:
		return val0.integer == val1.integer;
	case DVAR_TYPE_FLOAT:
		return val0.value == val1.value;
	case DVAR_TYPE_FLOAT_2:
		return Vec2Compare( val0.vector, val1.vector );
	case DVAR_TYPE_FLOAT_3:
		return Vec3Compare( val0.vector, val1.vector );
	case DVAR_TYPE_FLOAT_4:
		return Vec4Compare( val0.vector, val1.vector );
	case DVAR_TYPE_COLOR:
		return Byte4Compare( val0.color, val1.color );
	case DVAR_TYPE_ENUM:
		return val0.integer == val1.integer;
	case DVAR_TYPE_STRING:
		assert( val0.string );
		assert( val1.string );

		return strcmp( val0.string, val1.string ) == 0;
	default:
		sanityCheckFail( va( "unhandled dvar type '%i'", type ) );
		return false;
	}
}

static void Dvar_SetLatchedValue(dvar_s *dvar, DvarValue value)
{
	switch (dvar->type)
	{
	case DVAR_TYPE_STRING:
		if (dvar->latched.string != value.string)
		{
			const bool shouldFree = Dvar_ShouldFreeLatchedString(dvar);
			DvarValue latchedString;
			DvarValue oldString;
			if (shouldFree)
				oldString.string = dvar->latched.string;
			Dvar_AssignLatchedStringValue( dvar, &latchedString, value.string );
			dvar->latched.string = latchedString.string;
			if (shouldFree)
				Dvar_FreeString(&oldString);
		}
		break;
	case DVAR_TYPE_FLOAT_2:
		Vec2Copy(value.vector, dvar->latched.vector);
		break;
	case DVAR_TYPE_FLOAT_3:
		Vec3Copy(value.vector, dvar->latched.vector);
		break;
	case DVAR_TYPE_FLOAT_4:
		Vec4Copy(value.vector, dvar->latched.vector);
		break;
	default:
		dvar->latched = value;
		break;
	}
}

bool Dvar_HasLatchedValue( const dvar_s *dvar )
{
	return !Dvar_ValuesEqual( dvar->type, dvar->current, dvar->latched );
}

static void Dvar_SetVariant(dvar_s *dvar, DvarValue value, DvarSetSource source)
{
	assert( dvar);
	assert( dvar->name);
	if (!Dvar_ValueInDomain(dvar->type, value, dvar->domain))
	{
		Com_Printf(CON_CHANNEL_ERROR, "'%s' is not a valid value for dvar '%s'\n",
			Dvar_ValueToString(dvar, value), dvar->name);
		Dvar_PrintDomain(dvar->type, dvar->domain);
		if (dvar->type == DVAR_TYPE_ENUM)
		{
			assertWithString( Dvar_ValueInDomain( dvar->type, dvar->reset, dvar->domain ), dvar->name );
			Dvar_SetVariant(dvar, dvar->reset, source);
		}
		return;
	}
	if (source == DVAR_SOURCE_EXTERNAL || source == DVAR_SOURCE_SCRIPT)
	{
		if (dvar->flags & DVAR_ROM)
		{
			Com_Printf(CON_CHANNEL_ERROR, "%s is read only.\n", dvar->name);
			return;
		}
		if (dvar->flags & DVAR_INIT)
		{
			Com_Printf(CON_CHANNEL_ERROR, "%s is write protected.\n", dvar->name);
			return;
		}
		if (source == DVAR_SOURCE_EXTERNAL && (dvar->flags & DVAR_CHEAT) && !dvar_cheats->current.enabled)
		{
			Com_Printf(CON_CHANNEL_ERROR, "%s is cheat protected.\n", dvar->name);
			return;
		}
		if (dvar->flags & DVAR_LATCH)
		{
			Dvar_SetLatchedValue(dvar, value);
			if (!Dvar_ValuesEqual(dvar->type, dvar->latched, dvar->current))
				Com_Printf(CON_CHANNEL_SYSTEM, "%s will be changed upon restarting.\n", dvar->name);
			return;
		}
	}
	if (Dvar_ValuesEqual(dvar->type, dvar->current, value))
	{
		Dvar_SetLatchedValue(dvar, dvar->current);
		return;
	}
	dvar_modifiedFlags |= dvar->flags;
	switch (dvar->type)
	{
	case DVAR_TYPE_STRING:
	{
		assert( dvar->name );
		assertWithString( value.string != dvar->current.string || value.string == dvar->latched.string || value.string == dvar->reset.string, dvar->name );
		const bool shouldFreeString = Dvar_ShouldFreeCurrentString(dvar);
		DvarValue oldString;
		if (shouldFreeString)
			oldString.string = dvar->current.string;
		DvarValue currentString;
		Dvar_AssignCurrentStringValue(dvar, &currentString, value.string);
		dvar->current.string = currentString.string;
		if (Dvar_ShouldFreeLatchedString(dvar))
			Dvar_FreeString(&dvar->latched);
		dvar->latched.string = dvar->current.string;
		if (shouldFreeString)
			Dvar_FreeString(&oldString);
	}
	break;
	case DVAR_TYPE_FLOAT_2:
		Vec2Copy(value.vector, dvar->current.vector);
		Vec2Copy(value.vector, dvar->latched.vector);
		break;
	case DVAR_TYPE_FLOAT_3:
		Vec3Copy(value.vector, dvar->current.vector);
		Vec3Copy(value.vector, dvar->latched.vector);
		break;
	case DVAR_TYPE_FLOAT_4:
		Vec4Copy(value.vector, dvar->current.vector);
		Vec4Copy(value.vector, dvar->latched.vector);
		break;
	default:
		dvar->current = value;
		dvar->latched = value;
		break;
	}
	dvar->modified = true;
}

static dvar_s *Dvar_FindMalleableVar( const char *dvarName )
{
	dvar_s *var;
	long hash;

	hash = generateHashValue( dvarName );
	for ( var = dvarHashTable[hash]; var; var = var->hashNext )
	{
		if ( !I_stricmp( dvarName, var->name ) )
			return var;
	}
	return NULL;
}

const dvar_s *Dvar_FindVar( const char *dvarName )
{
	return Dvar_FindMalleableVar( dvarName );
}

void Dvar_ClearModified( const dvar_s *dvar )
{
	assert( dvar );
	((dvar_s *)dvar)->modified = false;
}

void Dvar_SetModified( const dvar_s *dvar )
{
	assert( dvar );
	((dvar_s *)dvar)->modified = true;
}

void Dvar_UpdateEnumDomain( const dvar_s *dvar, const char *stringTable[] )
{
	int stringCount;
	dvar_s *malleableDvar;

	assert( dvar );
	assert( dvar->name );
	assertWithString( stringTable, dvar->name );
	vassert( dvar->type == DVAR_TYPE_ENUM, "%s", va( "dvar %s type %i", dvar->name, dvar->type ) );

	stringCount = 0;
	while ( stringTable[stringCount] )
		stringCount++;
	vassert( dvar->reset.integer >= 0 && (dvar->reset.integer < stringCount || dvar->reset.integer == 0), "%s", va( "name %i reset %i count %i", dvar->name, dvar->reset.integer, stringCount ) );
	malleableDvar = (dvar_s *)dvar;
	malleableDvar->domain.enumeration.stringCount = stringCount;
	malleableDvar->domain.enumeration.strings = stringTable;
	malleableDvar->current = Dvar_ClampValueToDomain( dvar->type, dvar->current, dvar->reset, dvar->domain );
	malleableDvar->latched = dvar->current;
}

bool Dvar_GetBool( const char *dvarName )
{
	const dvar_s *dvar;

	dvar = Dvar_FindVar( dvarName );
	if ( !dvar )
		return false;
	assertWithInt( dvar->type == DVAR_TYPE_BOOL || (dvar->type == DVAR_TYPE_STRING && (dvar->flags & DVAR_EXTERNAL)), dvar->type );
	if ( dvar->type == DVAR_TYPE_BOOL )
		return dvar->current.enabled;
	return Dvar_StringToBool( dvar->current.string );
}

int Dvar_GetInt( const char *dvarName )
{
	const dvar_s *dvar;

	dvar = Dvar_FindVar( dvarName );
	if ( !dvar )
		return 0;
	assertWithInt( dvar->type == DVAR_TYPE_INT || dvar->type == DVAR_TYPE_ENUM || (dvar->type == DVAR_TYPE_STRING && (dvar->flags & DVAR_EXTERNAL)), dvar->type );
	if ( dvar->type == DVAR_TYPE_INT || dvar->type == DVAR_TYPE_ENUM )
		return dvar->current.integer;
	return Dvar_StringToInt( dvar->current.string );
}

float Dvar_GetFloat( const char *dvarName )
{
	const dvar_s *dvar;

	dvar = Dvar_FindVar( dvarName );
	if ( !dvar )
		return 0.0f;
	assertWithInt( dvar->type == DVAR_TYPE_FLOAT || (dvar->type == DVAR_TYPE_STRING && (dvar->flags & DVAR_EXTERNAL)), dvar->type );
	if ( dvar->type == DVAR_TYPE_FLOAT )
		return dvar->current.value;
	return Dvar_StringToFloat( dvar->current.string );
}

void Dvar_GetVec3( const char *dvarName, float *result )
{
	const dvar_s *dvar;

	dvar = Dvar_FindVar( dvarName );
	if ( !dvar )
	{
		Vec3Copy( vec3_origin, result );
		return;
	}
	assert( dvar->type == DVAR_TYPE_FLOAT_3 );
	Vec3Copy( dvar->current.vector, result );
}

const char *Dvar_GetString( const char *dvarName )
{
	const dvar_s *dvar;

	dvar = Dvar_FindVar( dvarName );
	if ( !dvar )
		return "";
	assertWithInt( dvar->type == DVAR_TYPE_STRING || dvar->type == DVAR_TYPE_ENUM, dvar->type );
	if ( dvar->type == DVAR_TYPE_ENUM )
		return Dvar_EnumToString( dvar );
	return dvar->current.string;
}

const char *Dvar_GetVariantString( const char *dvarName )
{
	const dvar_s *dvar;

	dvar = Dvar_FindVar( dvarName );
	if ( !dvar )
		return "";
	return Dvar_ValueToString( dvar, dvar->current );
}

void Dvar_GetUnpackedColor( const dvar_s *dvar, float expandedColor[4] )
{
	unsigned char color[4];

	assert( dvar );
	assertWithInt( dvar->type == DVAR_TYPE_COLOR || (dvar->type == DVAR_TYPE_STRING && (dvar->flags & DVAR_EXTERNAL)), dvar->type );
	if ( dvar->type == DVAR_TYPE_COLOR )
		Byte4Copy( dvar->current.color, color );
	else
		Dvar_StringToColor( dvar->current.string, color );
	expandedColor[0] = color[0] * (1.0f / 255.0f);
	expandedColor[1] = color[1] * (1.0f / 255.0f);
	expandedColor[2] = color[2] * (1.0f / 255.0f);
	expandedColor[3] = color[3] * (1.0f / 255.0f);
}

void Dvar_GetUnpackedColorByName( const char *dvarName, float expandedColor[4] )
{
	const dvar_s *dvar;

	dvar = Dvar_FindVar( dvarName );
	if ( dvar )
	{
		Dvar_GetUnpackedColor( dvar, expandedColor );
		return;
	}
	Vec4Copy( colorWhite, expandedColor );
}

void Dvar_Shutdown( void )
{
	dvar_s *dvar;
	int dvarIter;

	isDvarSystemActive = false;
	for ( dvarIter = 0; dvarIter < dvarCount; ++dvarIter )
	{
		dvar = &dvarPool[dvarIter];
		if ( dvar->type == DVAR_TYPE_STRING )
		{
			if ( Dvar_ShouldFreeCurrentString( dvar ) )
				Dvar_FreeString( &dvar->current );
			dvar->current.string = NULL;
			if ( Dvar_ShouldFreeResetString( dvar ) )
				Dvar_FreeString( &dvar->reset );
			dvar->reset.string = NULL;
			if ( Dvar_ShouldFreeLatchedString( dvar ) )
				Dvar_FreeString( &dvar->latched );
			dvar->latched.string = NULL;
		}
		if ( dvar->flags & DVAR_EXTERNAL )
			Dvar_FreeNameString( dvar->name );
	}
	dvarCount = 0;
	dvar_cheats = NULL;
	dvar_modifiedFlags = 0;
	memset( dvarHashTable, 0, sizeof( dvarHashTable ) );
}

static void Dvar_PerformUnregistration(dvar_s *dvar)
{
	assert( dvar);
	if (!(dvar->flags & DVAR_EXTERNAL))
	{
		dvar->flags |= DVAR_EXTERNAL;
		dvar->name = Dvar_AllocNameString( dvar->name);
	}
	if (dvar->type == DVAR_TYPE_STRING)
		return;
	Dvar_CopyString(Dvar_DisplayableLatchedValue(dvar), &dvar->current);
	if (Dvar_ShouldFreeLatchedString(dvar))
		Dvar_FreeString(&dvar->latched);
	dvar->latched.string = 0;
	Dvar_WeakCopyString(dvar->current.string, &dvar->latched);
	if (Dvar_ShouldFreeResetString(dvar))
		Dvar_FreeString(&dvar->reset);
	dvar->reset.string = 0;
	DvarValue resetString;
	Dvar_AssignResetStringValue(dvar, &resetString, Dvar_DisplayableResetValue(dvar));
	dvar->reset.string = resetString.string;
	dvar->type = DVAR_TYPE_STRING;
}

static void Dvar_UpdateResetValue(dvar_s *dvar, DvarValue value)
{
	assert( dvar);

	switch (dvar->type)
	{
	case DVAR_TYPE_STRING:
		if (dvar->reset.string != value.string)
		{
			const bool shouldFree = Dvar_ShouldFreeResetString(dvar);
			DvarValue oldString;
			if (shouldFree)
				oldString.string = dvar->reset.string;
			DvarValue resetString;
			Dvar_AssignResetStringValue(dvar, &resetString, value.string);
			dvar->reset.string = resetString.string;
			if (shouldFree)
				Dvar_FreeString(&oldString);
		}
		break;
	case DVAR_TYPE_FLOAT_2:
		Vec2Copy(value.vector, dvar->reset.vector);
		break;
	case DVAR_TYPE_FLOAT_3:
		Vec3Copy(value.vector, dvar->reset.vector);
		break;
	case DVAR_TYPE_FLOAT_4:
		Vec4Copy(value.vector, dvar->reset.vector);
		break;
	default:
		dvar->reset = value;
		break;
	}
}

void Dvar_ChangeResetValue( const dvar_s *dvar, DvarValue value )
{
	assert( dvar );
	assert( dvar->name );
	assertWithString( dvar->flags & DVAR_CHANGEABLE_RESET, dvar->name );
	Dvar_UpdateResetValue( (dvar_s *)dvar, value );
}

static void Dvar_UpdateValue(dvar_s *dvar, DvarValue value)
{
	assert( dvar);
	switch (dvar->type)
	{
	case DVAR_TYPE_STRING:
		if (value.string != dvar->current.string)
		{
			const bool shouldFree = Dvar_ShouldFreeCurrentString(dvar);
			DvarValue oldString;
			if (shouldFree)
				oldString.string = dvar->current.string;
			DvarValue currentString;
			Dvar_AssignCurrentStringValue(dvar, &currentString, value.string);
			dvar->current.string = currentString.string;
			if (Dvar_ShouldFreeLatchedString(dvar))
				Dvar_FreeString(&dvar->latched);
			dvar->latched.string = 0;
			Dvar_WeakCopyString(dvar->current.string, &dvar->latched);
			if (shouldFree)
				Dvar_FreeString(&oldString);
		}
		break;
	case DVAR_TYPE_FLOAT_2:
		Vec2Copy(value.vector, dvar->current.vector);
		Vec2Copy(value.vector, dvar->latched.vector);
		break;
	case DVAR_TYPE_FLOAT_3:
		Vec3Copy(value.vector, dvar->current.vector);
		Vec3Copy(value.vector, dvar->latched.vector);
		break;
	case DVAR_TYPE_FLOAT_4:
		Vec4Copy(value.vector, dvar->current.vector);
		Vec4Copy(value.vector, dvar->latched.vector);
		break;
	default:
		dvar->current = value;
		dvar->latched = value;
		break;
	}
}

static void Dvar_MakeExplicitType(dvar_s *dvar, const char *dvarName, unsigned char type,
	unsigned short flags, DvarValue resetValue, DvarLimits domain)
{
	assertWithInt( dvar->type == DVAR_TYPE_STRING, dvar->type );
	dvar->type = type;
	dvar->domain = domain;
	DvarValue castValue;
	if ((flags & DVAR_ROM) || ((flags & DVAR_CHEAT) && dvar_cheats && !dvar_cheats->current.enabled))
		castValue = resetValue;
	else
	{
		castValue = Dvar_StringToValue(dvar->type, dvar->domain, dvar->current.string);
		castValue = Dvar_ClampValueToDomain(type, castValue, resetValue, domain);
	}
	bool wasString = dvar->type == DVAR_TYPE_STRING && castValue.string;
	if (wasString)
		castValue.string = CopyStringInternal( castValue.string );
	if (dvar->type != DVAR_TYPE_STRING && Dvar_ShouldFreeCurrentString(dvar))
		Dvar_FreeString(&dvar->current);
	dvar->current.string = 0;
	if (Dvar_ShouldFreeLatchedString(dvar))
		Dvar_FreeString(&dvar->latched);
	dvar->latched.string = 0;
	if (Dvar_ShouldFreeResetString(dvar))
		Dvar_FreeString(&dvar->reset);
	dvar->reset.string = 0;
	Dvar_UpdateResetValue(dvar, resetValue);
	Dvar_UpdateValue(dvar, castValue);
	dvar_modifiedFlags |= flags;
	if (wasString)
		FreeStringInternal( castValue.string );
}

static DvarValue Dvar_GetReinterpretedResetValue( dvar_s *dvar, DvarValue value, unsigned char type, unsigned short flags, DvarLimits domain )
{
	DvarValue resetValue;
	bool defaultOverrideAllowed;

	defaultOverrideAllowed = !(dvar->flags & (DVAR_ROM | DVAR_INIT | DVAR_CHEAT));
	if ( (dvar->flags & DVAR_AUTOEXEC) && (flags & DVAR_SAVED) && defaultOverrideAllowed )
		resetValue = Dvar_StringToValue( type, domain, dvar->reset.string );
	else
		resetValue = value;
	return resetValue;
}

static void Dvar_ReinterpretDvar( dvar_s *dvar, const char *dvarName, unsigned char type, unsigned short flags, DvarValue value, DvarLimits domain )
{
	DvarValue resetValue;

	if ( !(dvar->flags & DVAR_EXTERNAL) || (flags & DVAR_EXTERNAL) )
		return;
	resetValue = Dvar_GetReinterpretedResetValue( dvar, value, type, flags, domain );
	Dvar_PerformUnregistration( dvar );
	Dvar_FreeNameString( dvar->name );
	dvar->name = dvarName;
	dvar->flags &= ~DVAR_EXTERNAL;
	Dvar_MakeExplicitType( dvar, dvarName, type, flags, resetValue, domain );
}

void Dvar_MakeLatchedValueCurrent( const dvar_s *dvar )
{
	Dvar_SetVariant( (dvar_s *)dvar, dvar->latched, DVAR_SOURCE_INTERNAL );
}

void Dvar_ClearLatchedValue( const dvar_s *dvar )
{
	if ( !Dvar_HasLatchedValue( dvar ) )
		return;
	Dvar_SetLatchedValue( (dvar_s *)dvar, dvar->current );
}

static void Dvar_Reregister( dvar_s *dvar, const char *dvarName, unsigned char type, unsigned short flags, DvarValue resetValue, DvarLimits domain, const char *description )
{
	assert( dvar );
	assert( dvarName );
	vassert( dvar->type == type || (dvar->flags & DVAR_EXTERNAL), "%s", va( "%s: %i != %i", dvarName, dvar->type, type ) );

	if ( (dvar->flags ^ flags) & DVAR_EXTERNAL )
	{
		Dvar_ReinterpretDvar( dvar, dvarName, type, flags, resetValue, domain );
	}
	if ( (dvar->flags & DVAR_EXTERNAL) && dvar->type != type )
	{
		vassert( dvar->type == DVAR_TYPE_STRING, "%s", va( "dvar %s, type %i", dvar->name, dvar->type ) );

		Dvar_MakeExplicitType( dvar, dvarName, type, flags, resetValue, domain );
	}
	assertWithString( dvar->type == type, dvarName );
	vassert( (dvar->flags & (DVAR_CHANGEABLE_RESET|DVAR_SAVED|DVAR_AUTOEXEC)) || Dvar_ValuesEqual( type, dvar->reset, resetValue ), "%s", va( "dvar %s, %s != %s", dvarName, Dvar_DisplayableResetValue( dvar ), Dvar_ValueToString( dvar, resetValue ) ) );
	dvar->flags |= flags;
	if ( description )
		dvar->description = description;
	if ( (dvar->flags & DVAR_CHEAT) && dvar_cheats && !dvar_cheats->current.enabled )
	{
		Dvar_SetVariant( dvar, dvar->reset, DVAR_SOURCE_INTERNAL );
		Dvar_SetLatchedValue( dvar, dvar->reset );
	}
	if ( dvar->flags & DVAR_LATCH )
		Dvar_MakeLatchedValueCurrent( dvar );
}

static const dvar_s *Dvar_RegisterNew(
	const char *dvarName,
	unsigned char type,
	unsigned short flags,
	DvarValue value,
	DvarLimits domain,
	const char *description)
{
	dvar_s *dvar;
	if (dvarCount >= DVAR_POOL_SIZE)
		Com_Error(ERR_FATAL, "Can't create dvar '%s': %i dvars already exist", dvarName, DVAR_POOL_SIZE);

	dvar = &dvarPool[dvarCount];
	sortedDvars[dvarCount] = dvar;
	areDvarsSorted = false;
	++dvarCount;
	dvar->type = type;
	if (flags & DVAR_EXTERNAL)
		dvar->name = Dvar_AllocNameString( dvarName);
	else
		dvar->name = dvarName;
	switch (type)
	{
	case DVAR_TYPE_STRING:
		Dvar_CopyString(value.string, &dvar->current);
		Dvar_WeakCopyString(dvar->current.string, &dvar->latched);
		Dvar_WeakCopyString(dvar->current.string, &dvar->reset);
		break;
	case DVAR_TYPE_FLOAT_2:
		Vec2Copy(value.vector, dvar->current.vector);
		Vec2Copy(value.vector, dvar->latched.vector);
		Vec2Copy(value.vector, dvar->reset.vector);
		break;
	case DVAR_TYPE_FLOAT_3:
		Vec3Copy(value.vector, dvar->current.vector);
		Vec3Copy(value.vector, dvar->latched.vector);
		Vec3Copy(value.vector, dvar->reset.vector);
		break;
	case DVAR_TYPE_FLOAT_4:
		Vec4Copy(value.vector, dvar->current.vector);
		Vec4Copy(value.vector, dvar->latched.vector);
		Vec4Copy(value.vector, dvar->reset.vector);
		break;
	default:
		dvar->current = value;
		dvar->latched = value;
		dvar->reset = value;
		break;
	}
	dvar->domain = domain;
	dvar->modified = false;
	dvar->flags = flags;
	dvar->description = description;
	const int hash = generateHashValue(dvarName);
	dvar->hashNext = dvarHashTable[hash];
	dvarHashTable[hash] = dvar;
	return dvar;
}

static const dvar_s *Dvar_RegisterVariant( const char *dvarName, unsigned char type, unsigned short flags, DvarValue value, DvarLimits domain, const char *description )
{
	dvar_s *dvar;

	assertWithString( (flags & DVAR_EXTERNAL) || CanKeepStringPointer( dvarName ), dvarName );
	dvar = Dvar_FindMalleableVar( dvarName );
	if ( dvar )
	{
		Dvar_Reregister( dvar, dvarName, type, flags, value, domain, description );
		return dvar;
	}
	return Dvar_RegisterNew( dvarName, type, flags, value, domain, description );
}

const dvar_s *Dvar_RegisterBool( const char *dvarName, bool value, unsigned short flags, const char *description )
{
	DvarValue dvarValue;
	DvarLimits dvarDomain;

	dvarValue.integer = 0;
	dvarValue.enabled = value;
	memset( &dvarDomain, 0, sizeof( dvarDomain ) );
	return Dvar_RegisterVariant( dvarName, DVAR_TYPE_BOOL, flags, dvarValue, dvarDomain, description );
}

const dvar_s *Dvar_RegisterInt( const char *dvarName, int value, int min, int max, unsigned short flags, const char *description )
{
	DvarValue dvarValue;
	DvarLimits dvarDomain;

	dvarValue.integer = value;
	dvarDomain.integer.min = min;
	dvarDomain.integer.max = max;
	return Dvar_RegisterVariant( dvarName, DVAR_TYPE_INT, flags, dvarValue, dvarDomain, description );
}

const dvar_s *Dvar_RegisterFloat( const char *dvarName, float value, float min, float max, unsigned short flags, const char *description )
{
	DvarValue dvarValue;
	DvarLimits dvarDomain;

	dvarValue.value = value;
	dvarDomain.value.min = min;
	dvarDomain.value.max = max;
	return Dvar_RegisterVariant( dvarName, DVAR_TYPE_FLOAT, flags, dvarValue, dvarDomain, description );
}

const dvar_s *Dvar_RegisterVec2( const char *dvarName, float x, float y, float min, float max, unsigned short flags, const char *description )
{
	DvarValue dvarValue;
	DvarLimits dvarDomain;

	Vec2Set( dvarValue.vector, x, y );

	dvarDomain.value.min = min;
	dvarDomain.value.max = max;
	return Dvar_RegisterVariant( dvarName, DVAR_TYPE_FLOAT_2, flags, dvarValue, dvarDomain, description );
}

const dvar_s *Dvar_RegisterVec3( const char *dvarName, float x, float y, float z, float min, float max, unsigned short flags, const char *description )
{
	DvarValue dvarValue;
	DvarLimits dvarDomain;

	Vec3Set( dvarValue.vector, x, y, z );

	dvarDomain.value.min = min;
	dvarDomain.value.max = max;
	return Dvar_RegisterVariant( dvarName, DVAR_TYPE_FLOAT_3, flags, dvarValue, dvarDomain, description );
}

const dvar_s *Dvar_RegisterVec4( const char *dvarName, float x, float y, float z, float w, float min, float max, unsigned short flags, const char *description )
{
	DvarValue dvarValue;
	DvarLimits dvarDomain;

	Vec4Set( dvarValue.vector, x, y, z, w );

	dvarDomain.value.min = min;
	dvarDomain.value.max = max;
	return Dvar_RegisterVariant( dvarName, DVAR_TYPE_FLOAT_4, flags, dvarValue, dvarDomain, description );
}

const dvar_s *Dvar_RegisterString( const char *dvarName, const char *value, unsigned short flags, const char *description )
{
	DvarValue dvarValue;
	DvarLimits dvarDomain;

	assert( dvarName );
	assert( value );
	assertWithString( (flags & DVAR_EXTERNAL) || CanKeepStringPointer( value ), dvarName );
	dvarValue.string = value;
	memset( &dvarDomain, 0, sizeof( dvarDomain ) );
	return Dvar_RegisterVariant( dvarName, DVAR_TYPE_STRING, flags, dvarValue, dvarDomain, description );
}

const dvar_s *Dvar_RegisterEnum( const char *dvarName, const char *valueList[], int defaultIndex, unsigned short flags, const char *description )
{
	DvarValue dvarValue;
	DvarLimits dvarDomain;

	assert( dvarName );
	assert( valueList );

	dvarValue.integer = defaultIndex;
	dvarDomain.enumeration.strings = valueList;
	dvarDomain.enumeration.stringCount = 0;
	while ( valueList[dvarDomain.enumeration.stringCount] )
		dvarDomain.enumeration.stringCount++;
	assertWithString( defaultIndex >= 0 && defaultIndex < dvarDomain.enumeration.stringCount || defaultIndex == 0, dvarName );
	return Dvar_RegisterVariant( dvarName, DVAR_TYPE_ENUM, flags, dvarValue, dvarDomain, description );
}

const dvar_s *Dvar_RegisterColor( const char *dvarName, float r, float g, float b, float a, unsigned short flags, const char *description )
{
	DvarValue dvarValue;
	DvarLimits dvarDomain;

	dvarValue.color[0] = (unsigned char)FastRound( 255.0f * I_fmax( 0.0f, I_fmin( 1.0f, r ) ) + 0.001f );
	dvarValue.color[1] = (unsigned char)FastRound( 255.0f * I_fmax( 0.0f, I_fmin( 1.0f, g ) ) + 0.001f );
	dvarValue.color[2] = (unsigned char)FastRound( 255.0f * I_fmax( 0.0f, I_fmin( 1.0f, b ) ) + 0.001f );
	dvarValue.color[3] = (unsigned char)FastRound( 255.0f * I_fmax( 0.0f, I_fmin( 1.0f, a ) ) + 0.001f );
	memset( &dvarDomain, 0, sizeof( dvarDomain ) );
	return Dvar_RegisterVariant( dvarName, DVAR_TYPE_COLOR, flags, dvarValue, dvarDomain, description );
}

void Dvar_SetBoolFromSource( const dvar_s *dvar, bool value, DvarSetSource source )
{
	DvarValue newValue;

	assert( dvar );
	assert( dvar->name );
	assertWithString( dvar->type == DVAR_TYPE_BOOL || (dvar->type == DVAR_TYPE_STRING && (dvar->flags & DVAR_EXTERNAL)), dvar->name );
	if ( dvar->type == DVAR_TYPE_BOOL )
		newValue.enabled = value;
	else
		newValue.string = value ? "1" : "0";
	Dvar_SetVariant( (dvar_s *)dvar, newValue, source );
}

void Dvar_SetIntFromSource( const dvar_s *dvar, int value, DvarSetSource source )
{
	DvarValue newValue;
	char string[32];

	assert( dvar );
	assert( dvar->name );
	assertWithString( dvar->type == DVAR_TYPE_INT || dvar->type == DVAR_TYPE_ENUM || (dvar->type == DVAR_TYPE_STRING && (dvar->flags & DVAR_EXTERNAL)), dvar->name );
	if ( dvar->type == DVAR_TYPE_INT || dvar->type == DVAR_TYPE_ENUM )
	{
		newValue.integer = value;
	}
	else
	{
		Com_sprintf( string, sizeof( string ), "%i", value );
		newValue.string = string;
	}
	Dvar_SetVariant( (dvar_s *)dvar, newValue, source );
}

void Dvar_SetFloatFromSource( const dvar_s *dvar, float value, DvarSetSource source )
{
	DvarValue newValue;
	char string[32];

	assert( dvar );
	assert( dvar->name );
	assertWithString( dvar->type == DVAR_TYPE_FLOAT || (dvar->type == DVAR_TYPE_STRING && (dvar->flags & DVAR_EXTERNAL)), dvar->name );
	if ( dvar->type == DVAR_TYPE_FLOAT )
	{
		newValue.value = value;
	}
	else
	{
		Com_sprintf( string, sizeof( string ), "%g", value );
		newValue.string = string;
	}
	Dvar_SetVariant( (dvar_s *)dvar, newValue, source );
}

void Dvar_SetVec2FromSource( const dvar_s *dvar, float x, float y, DvarSetSource source )
{
	DvarValue newValue;

	char string[64];

	assert( dvar );
	assert( dvar->name );
	assertWithString( dvar->type == DVAR_TYPE_FLOAT_2 || (dvar->type == DVAR_TYPE_STRING && (dvar->flags & DVAR_EXTERNAL)), dvar->name );
	if ( dvar->type == DVAR_TYPE_FLOAT_2 )
	{
		Vec2Set( newValue.vector, x, y );

	}
	else
	{
		Com_sprintf( string, sizeof( string ), "%g %g", x, y );
		newValue.string = string;
	}
	Dvar_SetVariant( (dvar_s *)dvar, newValue, source );
}

void Dvar_SetVec3FromSource( const dvar_s *dvar, float x, float y, float z, DvarSetSource source )
{
	DvarValue newValue;

	char string[96];

	assert( dvar );
	assert( dvar->name );
	assertWithString( dvar->type == DVAR_TYPE_FLOAT_3 || (dvar->type == DVAR_TYPE_STRING && (dvar->flags & DVAR_EXTERNAL)), dvar->name );
	if ( dvar->type == DVAR_TYPE_FLOAT_3 )
	{
		Vec3Set( newValue.vector, x, y, z );

	}
	else
	{
		Com_sprintf( string, sizeof( string ), "%g %g %g", x, y, z );
		newValue.string = string;
	}
	Dvar_SetVariant( (dvar_s *)dvar, newValue, source );
}

void Dvar_SetVec4FromSource( const dvar_s *dvar, float x, float y, float z, float w, DvarSetSource source )
{
	DvarValue newValue;

	char string[128];

	assert( dvar );
	assert( dvar->name );
	assertWithString( dvar->type == DVAR_TYPE_FLOAT_4 || (dvar->type == DVAR_TYPE_STRING && (dvar->flags & DVAR_EXTERNAL)), dvar->name );
	if ( dvar->type == DVAR_TYPE_FLOAT_4 )
	{
		Vec4Set( newValue.vector, x, y, z, w );

	}
	else
	{
		Com_sprintf( string, sizeof( string ), "%g %g %g %g", x, y, z, w );
		newValue.string = string;
	}
	Dvar_SetVariant( (dvar_s *)dvar, newValue, source );
}

static void Dvar_SetStringFromSource( const dvar_s *dvar, const char *string, DvarSetSource source )
{
	DvarValue newValue;
	char stringCopy[1024];

	assert( dvar );
	assert( dvar->name );
	assertWithString( dvar->type == DVAR_TYPE_STRING || dvar->type == DVAR_TYPE_ENUM, dvar->name );
	assert( string );

	if ( dvar->type == DVAR_TYPE_STRING )
	{
		I_strncpyz( stringCopy, string, sizeof( stringCopy ) );
		newValue.string = stringCopy;
	}
	else
	{
		newValue.integer = Dvar_StringToEnum( &dvar->domain, string );
		vassert( newValue.integer != DVAR_INVALID_ENUM_INDEX, "%s", va( "%s doesn't include %s", dvar->name, string ) );
	}
	Dvar_SetVariant( (dvar_s *)dvar, newValue, source );
}

void Dvar_SetColorFromSource( const dvar_s *dvar, float r, float g, float b, float a, DvarSetSource source )
{
	DvarValue newValue;
	char string[128];

	assert( dvar );
	assert( dvar->name );
	assertWithString( dvar->type == DVAR_TYPE_COLOR || (dvar->type == DVAR_TYPE_STRING && (dvar->flags & DVAR_EXTERNAL)), dvar->name );
	if ( dvar->type == DVAR_TYPE_COLOR )
	{
		newValue.color[0] = (unsigned char)FastRound( 255.0f * I_fmax( 0.0f, I_fmin( 1.0f, r ) ) );
		newValue.color[1] = (unsigned char)FastRound( 255.0f * I_fmax( 0.0f, I_fmin( 1.0f, g ) ) );
		newValue.color[2] = (unsigned char)FastRound( 255.0f * I_fmax( 0.0f, I_fmin( 1.0f, b ) ) );
		newValue.color[3] = (unsigned char)FastRound( 255.0f * I_fmax( 0.0f, I_fmin( 1.0f, a ) ) );
	}
	else
	{
		Com_sprintf( string, sizeof( string ), "%g %g %g %g", r, g, b, a );
		newValue.string = string;
	}
	Dvar_SetVariant( (dvar_s *)dvar, newValue, source );
}

void Dvar_SetBool( const dvar_s *dvar, bool value )
{
	Dvar_SetBoolFromSource( dvar, value, DVAR_SOURCE_INTERNAL );
}

void Dvar_SetInt( const dvar_s *dvar, int value )
{
	Dvar_SetIntFromSource( dvar, value, DVAR_SOURCE_INTERNAL );
}

void Dvar_SetFloat( const dvar_s *dvar, float value )
{
	Dvar_SetFloatFromSource( dvar, value, DVAR_SOURCE_INTERNAL );
}

void Dvar_SetVec2( const dvar_s *dvar, float x, float y )
{
	Dvar_SetVec2FromSource( dvar, x, y, DVAR_SOURCE_INTERNAL );
}

void Dvar_SetVec3( const dvar_s *dvar, float x, float y, float z )
{
	Dvar_SetVec3FromSource( dvar, x, y, z, DVAR_SOURCE_INTERNAL );
}

void Dvar_SetVec4( const dvar_s *dvar, float x, float y, float z, float w )
{
	Dvar_SetVec4FromSource( dvar, x, y, z, w, DVAR_SOURCE_INTERNAL );
}

void Dvar_SetString( const dvar_s *dvar, const char *value )
{
	Dvar_SetStringFromSource( dvar, value, DVAR_SOURCE_INTERNAL );
}

void Dvar_SetColor( const dvar_s *dvar, float r, float g, float b, float a )
{
	Dvar_SetColorFromSource( dvar, r, g, b, a, DVAR_SOURCE_INTERNAL );
}

static void Dvar_SetFromStringFromSource( const dvar_s *dvar, const char *string, DvarSetSource source )
{
	char buf[1024];
	DvarValue newValue;

	I_strncpyz( buf, string, sizeof( buf ) );
	newValue = Dvar_StringToValue( dvar->type, dvar->domain, buf );
	if ( dvar->type == DVAR_TYPE_ENUM && newValue.integer == DVAR_INVALID_ENUM_INDEX )
	{
		Com_Printf( CON_CHANNEL_SYSTEM, "'%s' is not a valid value for dvar '%s'\n", buf, dvar->name );
		Dvar_PrintDomain( dvar->type, dvar->domain );
		newValue = dvar->reset;
	}
	Dvar_SetVariant( (dvar_s *)dvar, newValue, source );
}

void Dvar_SetFromString( const dvar_s *dvar, const char *string )
{
	Dvar_SetFromStringFromSource( dvar, string, DVAR_SOURCE_INTERNAL );
}

void Dvar_SetBoolByName( const char *dvarName, bool value )
{
	const dvar_s *dvar;

	dvar = Dvar_FindVar( dvarName );
	if ( dvar )
		Dvar_SetBool( dvar, value );
	else
		Dvar_RegisterString( dvarName, value ? "1" : "0", DVAR_EXTERNAL, "External Dvar" );
}

void Dvar_SetIntByName(const char *dvarName, int value)
{
	const dvar_s *dvar = Dvar_FindVar(dvarName);
	if (dvar)
	{
		Dvar_SetInt(dvar, value);
		return;
	}
	char string[32];
	Com_sprintf(string, sizeof(string), "%i", value);
	Dvar_RegisterString(dvarName, string, DVAR_EXTERNAL, "External Dvar");
}

void Dvar_SetFloatByName( const char *dvarName, float value )
{
	const dvar_s *dvar;
	char string[32];

	dvar = Dvar_FindVar( dvarName );
	if ( dvar )
	{
		Dvar_SetFloat( dvar, value );
		return;
	}
	Com_sprintf( string, sizeof( string ), "%g", value );
	Dvar_RegisterString( dvarName, string, DVAR_EXTERNAL, "External Dvar" );
}

void Dvar_SetVec2ByName( const char *dvarName, float x, float y )
{
	const dvar_s *dvar;
	char string[64];

	dvar = Dvar_FindVar( dvarName );
	if ( dvar )
	{
		Dvar_SetVec2( dvar, x, y );
		return;
	}
	Com_sprintf( string, sizeof( string ), "%g %g", x, y );
	Dvar_RegisterString( dvarName, string, DVAR_EXTERNAL, "External Dvar" );
}

void Dvar_SetVec3ByName( const char *dvarName, float x, float y, float z )
{
	const dvar_s *dvar;
	char string[128];

	dvar = Dvar_FindVar( dvarName );
	if ( dvar )
	{
		Dvar_SetVec3( dvar, x, y, z );
		return;
	}
	Com_sprintf( string, sizeof( string ), "%g %g %g", x, y, z );
	Dvar_RegisterString( dvarName, string, DVAR_EXTERNAL, "External Dvar" );
}

void Dvar_SetVec4ByName( const char *dvarName, float x, float y, float z, float w )
{
	const dvar_s *dvar;
	char string[128];

	dvar = Dvar_FindVar( dvarName );
	if ( dvar )
	{
		Dvar_SetVec4( dvar, x, y, z, w );
		return;
	}
	Com_sprintf( string, sizeof( string ), "%g %g %g %g", x, y, z, w );
	Dvar_RegisterString( dvarName, string, DVAR_EXTERNAL, "External Dvar" );
}

void Dvar_SetStringByName(const char *dvarName, const char *value)
{
	const dvar_s *dvar = Dvar_FindVar(dvarName);
	if (dvar)
		Dvar_SetString(dvar, value);
	else
		Dvar_RegisterString(dvarName, value, DVAR_EXTERNAL, "External Dvar");
}

void Dvar_SetColorByName( const char *dvarName, float r, float g, float b, float a )
{
	const dvar_s *dvar;
	char string[128];

	dvar = Dvar_FindVar( dvarName );
	if ( dvar )
	{
		Dvar_SetColor( dvar, r, g, b, a );
		return;
	}
	Com_sprintf( string, sizeof( string ), "%g %g %g %g", r, g, b, a );
	Dvar_RegisterString( dvarName, string, DVAR_EXTERNAL, "External Dvar" );
}

dvar_s *Dvar_SetFromStringByNameFromSource(
	const char *dvarName, const char *string, DvarSetSource source, unsigned short flags)
{
	dvar_s *dvar = (dvar_s *)Dvar_FindVar(dvarName);
	if (!dvar)
		dvar = (dvar_s *)Dvar_RegisterString( dvarName, string, flags | DVAR_EXTERNAL, "External Dvar" );
	else
		Dvar_SetFromStringFromSource(dvar, string, source);
	return dvar;
}

void Dvar_SetFromStringByName( const char *dvarName, const char *string )
{
	Dvar_SetFromStringByNameFromSource( dvarName, string, DVAR_SOURCE_INTERNAL, 0 );
}

void Dvar_SetCommand( const char *dvarName, const char *string )
{
	const dvar_s *dvar;

	dvar = Dvar_SetFromStringByNameFromSource( dvarName, string, DVAR_SOURCE_EXTERNAL, 0 );
	if ( dvar && isLoadingAutoExecGlobalFlag )
	{
		Dvar_AddFlags( dvar, DVAR_AUTOEXEC );
		Dvar_UpdateResetValue( (dvar_s *)dvar, dvar->current );
	}
}

void Dvar_AddFlags( const dvar_s *dvar, int flags )
{
	assert( dvar );
	assertWithInt( (flags & (DVAR_CHEAT | DVAR_INIT | DVAR_ROM | DVAR_EXTERNAL | DVAR_LATCH)) == 0, flags );
	((dvar_s *)dvar)->flags |= flags;
}

void Dvar_Reset( const dvar_s *dvar, DvarSetSource setSource )
{
	assert( dvar );
	Dvar_SetVariant( (dvar_s *)dvar, dvar->reset, setSource );
}

void Dvar_SetCheatState( void )
{
	dvar_s *dvar;
	int dvarIter;

	for ( dvarIter = 0; dvarIter < dvarCount; ++dvarIter )
	{
		dvar = &dvarPool[dvarIter];
		if ( dvar->flags & DVAR_CHEAT )
			Dvar_SetVariant( dvar, dvar->reset, DVAR_SOURCE_INTERNAL );
	}
}

void Dvar_Init()
{
	isDvarSystemActive = true;
	dvar_cheats = Dvar_RegisterBool( "sv_cheats", true, DVAR_INIT | DVAR_SYSTEMINFO, "External Dvar" );
}

void Dvar_ResetScriptInfo( void )
{
	int dvarIter;

	for ( dvarIter = 0; dvarIter < dvarCount; ++dvarIter )
		dvarPool[dvarIter].flags &= ~DVAR_SCRIPTINFO;
}

bool Dvar_AnyLatchedValues( void )
{
	int dvarIter;
	for ( dvarIter = 0; dvarIter < dvarCount; ++dvarIter )
	{
		if ( Dvar_HasLatchedValue( &dvarPool[dvarIter] ) )
			return true;
	}
	return false;
}

void Dvar_ResetDvars( unsigned int filter, DvarSetSource setSource )
{
	dvar_s *dvar;
	int dvarIter;

	for ( dvarIter = 0; dvarIter < dvarCount; ++dvarIter )
	{
		dvar = &dvarPool[dvarIter];
		if ( dvar->flags & filter )
			Dvar_Reset( dvar, setSource );
	}
}

int Com_SaveDvarsToBuffer( const char *dvarnames[], unsigned int numDvars, char *buffer, unsigned int bufsize )
{
	Com_Error( ERR_FATAL, "Com_SaveDvarsToBuffer not handled" );
	return 0;
}

int Com_LoadDvarsFromBuffer( const char *dvarnames[], unsigned int numDvars, const char *buffer, const char *filename )
{
	return Com_LoadDvarsFromBufferOptional( dvarnames, NULL, numDvars, buffer, filename );
}

int Com_LoadDvarsFromBufferOptional( const char *dvarnames[], bool *wasLoaded, unsigned int numDvars, const char *buffer, const char *filename )
{
	Com_Error( ERR_FATAL, "Com_LoadDvarsFromBuffer not handled" );
	return 0;
}

int marker_dvar;
