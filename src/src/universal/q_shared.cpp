/*
===========================================================================
cod2map (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/

#include "q_shared.h"
#include "com_math.h"
#include "assertive.h"

const vec4_t colorBlack     = { 0.00f, 0.00f, 0.00f, 1.0f };
const vec4_t colorRed       = { 1.00f, 0.00f, 0.00f, 1.0f };
const vec4_t colorGreen     = { 0.00f, 1.00f, 0.00f, 1.0f };
const vec4_t colorLtGreen   = { 0.00f, 0.70f, 0.00f, 1.0f };
const vec4_t colorBlue      = { 0.00f, 0.00f, 1.00f, 1.0f };
const vec4_t colorLtBlue    = { 0.50f, 0.50f, 1.00f, 1.0f };
const vec4_t colorYellow    = { 1.00f, 1.00f, 0.00f, 1.0f };
const vec4_t colorLtYellow  = { 0.75f, 0.75f, 0.00f, 1.0f };
const vec4_t colorMdYellow  = { 0.50f, 0.50f, 0.00f, 1.0f };
const vec4_t colorMagenta   = { 1.00f, 0.00f, 1.00f, 1.0f };
const vec4_t colorCyan      = { 0.00f, 1.00f, 1.00f, 1.0f };
const vec4_t colorLtCyan    = { 0.00f, 0.75f, 0.75f, 1.0f };
const vec4_t colorMdCyan    = { 0.00f, 0.50f, 0.50f, 1.0f };
const vec4_t colorDkCyan    = { 0.00f, 0.25f, 0.25f, 1.0f };
const vec4_t colorWhite     = { 1.00f, 1.00f, 1.00f, 1.0f };
const vec4_t colorLtGrey    = { 0.75f, 0.75f, 0.75f, 1.0f };
const vec4_t colorMdGrey    = { 0.50f, 0.50f, 0.50f, 1.0f };
const vec4_t colorDkGrey    = { 0.25f, 0.25f, 0.25f, 1.0f };
const vec4_t colorOrange    = { 1.00f, 0.70f, 0.00f, 1.0f };
const vec4_t colorLtOrange  = { 0.75f, 0.525f, 0.00f, 1.0f };
const vec4_t colorWhiteFaded = { 1.00f, 1.00f, 1.00f, 0.75f };
const vec4_t colorGreenFaded = { 0.00f, 1.00f, 0.00f, 0.75f };
const vec4_t colorRedFaded   = { 0.75f, 0.25f, 0.00f, 0.75f };
enum { BIG_INFO_STRING = 8192, BIG_INFO_KEY = 8192, BIG_INFO_VALUE = 8192 };
enum { MAX_VA_STRING = 32000 };
enum { MAX_INFO_KEY = 1024, MAX_INFO_VALUE = 1024 };

static short ( *_BigShort )( short l );
static short ( *_LittleShort )( short l );
static int ( *_BigLong )( int l );
static int ( *_LittleLong )( int l );
static unsigned __int64 ( *_LittleLong64 )( unsigned __int64 l );
static float ( *_LittleFloatRead )( int l );
static int ( *_LittleFloatWrite )( float l );

static char va_temp_buffer[MAX_VA_STRING];
static char va_string[MAX_VA_STRING];
static char value1[2][BIG_INFO_VALUE];

struct cbrush_t;
struct cmodel_t;
struct PhysGeomList;

struct TraceCheckCount
{
	int global;
	int *partitions;
};

struct TraceThreadInfo
{
	TraceCheckCount checkcount;
	cbrush_t *box_brush;
	cmodel_t *box_model;
	PhysGeomList **geoms;
};

TraceThreadInfo g_traceThreadInfo[1];

/*
=============
ColorIndex
=============
*/
unsigned char ColorIndex( unsigned char c ) {
	unsigned char index = c - '0';
	return index < 10 ? index : 7;
}

/*
=============
Com_GetFilenameSubString
=============
*/
const char *Com_GetFilenameSubString( const char *pathname ) {
	const char *last;

	last = pathname;
	while ( *pathname ) {
		if ( *pathname == '/' || *pathname == '\\' ) {
			last = pathname + 1;
		}
		pathname++;
	}
	return last;
}

/*
=============
Com_AssembleFilepath
=============
*/
void Com_AssembleFilepath( const char *folder, const char *name, const char *extension, char *path, int maxCharCount )
{
	int folderLength;
	int nameLength;
	int extensionLength;

	assert( folder );
	assert( name );
	assert( extension );
	assert( path );
	assert( maxCharCount > 0 );

	folderLength = I_strlen( folder );
	nameLength = I_strlen( name );
	extensionLength = I_strlen( extension );
	if ( folderLength + nameLength + extensionLength >= maxCharCount )
		Com_Error( ERR_DROP, "filepath '%s%s%s' is longer than %i characters", folder, name, extension, maxCharCount - 1 );
	memcpy( path, folder, folderLength );
	path += folderLength;
	memcpy( path, name, nameLength );
	path += nameLength;
	memcpy( path, extension, extensionLength + 1 );
}

const char *Com_GetExtensionSubString( const char *filename )
{
	const char *substr;

	assert( filename );
	substr = 0;
	while ( *filename )
	{
		if ( *filename == '.' )
			substr = filename;
		else if ( *filename == '/' || *filename == '\\' )
			substr = 0;
		++filename;
	}
	if ( !substr )
		substr = filename;
	return substr;
}

/*
=============
Com_StripExtension
=============
*/
void Com_StripExtension( const char *in, char *out )
{
	const char *extension;

	extension = Com_GetExtensionSubString( in );
	while ( in != extension )
		*out++ = *in++;
	*out = 0;
}

/*
=============
Com_StripFilename
=============
*/
void Com_StripFilename( const char *in, char *out )
{
	const char *filename;
	int length;

	filename = Com_GetFilenameSubString( in );
	length = filename - in;
	memcpy( out, in, length );
	out[length] = 0;
}

/*
=============
Com_DefaultExtension
=============
*/
void Com_DefaultExtension( char *path, int maxSize, const char *extension ) {
	char oldPath[MAX_QPATH];
	char *src;

	src = path + strlen( path ) - 1;
	while ( *src != '/' && src != path ) {
		if ( *src == '.' ) {
			return;
		}
		src--;
	}

	I_strncpyz( oldPath, path, sizeof( oldPath ) );
	Com_sprintf( path, maxSize, "%s%s", oldPath, extension );
}

/*
=============
BigShort
=============
*/
short BigShort( short l )
{
	return _BigShort( l );
}

int BigLong( int l )
{
	return _BigLong( l );
}

unsigned __int64 LittleLong64( unsigned __int64 l )
{
	return _LittleLong64( l );
}

short LittleShort_Util( short l )
{
	return _LittleShort( l );
}

int LittleLong_Util( int l )
{
	return _LittleLong( l );
}

float LittleFloatRead_Util( int l )
{
	return _LittleFloatRead( l );
}

int LittleFloatWrite_Util( float l )
{
	return _LittleFloatWrite( l );
}

float LittleFloatRead( int l )
{
	return _LittleFloatRead( l );
}

int LittleFloatWrite( float l )
{
	return _LittleFloatWrite( l );
}

/*
=============
ShortSwap
=============
*/
short ShortSwap( short l ) {
	byte b1, b2;

	b1 = l & 255;
	b2 = ( l >> 8 ) & 255;

	return ( b1 << 8 ) + b2;
}

/*
=============
ShortNoSwap
=============
*/
short ShortNoSwap( short l ) {
	return l;
}

/*
=============
LongSwap
=============
*/
int LongSwap( int l ) {
	byte b1, b2, b3, b4;

	b1 = l & 255;
	b2 = ( l >> 8 ) & 255;
	b3 = ( l >> 16 ) & 255;
	b4 = ( l >> 24 ) & 255;

	return ( (int)b1 << 24 ) + ( (int)b2 << 16 ) + ( (int)b3 << 8 ) + b4;
}

/*
=============
LongNoSwap
=============
*/
int LongNoSwap( int l ) {
	return l;
}

/*
=============
Long64Swap
=============
*/
unsigned __int64 Long64Swap( unsigned __int64 l )
{
	byte b1, b2, b3, b4, b5, b6, b7, b8;

	b1 = l & 255;
	b2 = ( l >> 8 ) & 255;
	b3 = ( l >> 16 ) & 255;
	b4 = ( l >> 24 ) & 255;
	b5 = ( l >> 32 ) & 255;
	b6 = ( l >> 40 ) & 255;
	b7 = ( l >> 48 ) & 255;
	b8 = ( l >> 56 ) & 255;

	return ((unsigned __int64)b1 << 56) + ((unsigned __int64)b2 << 48)
		+ ((unsigned __int64)b3 << 40) + ((unsigned __int64)b4 << 32)
		+ ((unsigned __int64)b5 << 24) + ((unsigned __int64)b6 << 16)
		+ ((unsigned __int64)b7 << 8) + b8;
}

/*
=============
Long64NoSwap
=============
*/
unsigned __int64 Long64NoSwap( unsigned __int64 ll )
{
	return ll;
}

/*
=============
FloatReadSwap
=============
*/
float FloatReadSwap( int n )
{
	union
	{
		float f;
		int n;
		byte b[4];
	} dat1, dat2;

	dat1.n = n;
	dat2.b[0] = dat1.b[3];
	dat2.b[1] = dat1.b[2];
	dat2.b[2] = dat1.b[1];
	dat2.b[3] = dat1.b[0];
	return dat2.f;
}

float FloatReadNoSwap( int n )
{
	return IntAsFloat( n );
}

int FloatWriteSwap( float f )
{
	union
	{
		float f;
		int n;
		byte b[4];
	} dat1, dat2;

	dat1.f = f;
	dat2.b[0] = dat1.b[3];
	dat2.b[1] = dat1.b[2];
	dat2.b[2] = dat1.b[1];
	dat2.b[3] = dat1.b[0];
	return dat2.n;
}

int FloatWriteNoSwap( float f )
{
	return FloatAsInt( &f );
}

void Swap_InitLittleEndian( void )
{
	_BigShort = ShortSwap;
	_LittleShort = ShortNoSwap;
	_BigLong = LongSwap;
	_LittleLong = LongNoSwap;
	_LittleLong64 = Long64NoSwap;
	_LittleFloatRead = FloatReadNoSwap;
	_LittleFloatWrite = FloatWriteNoSwap;
}

void Swap_InitBigEndian( void )
{
	_BigShort = ShortNoSwap;
	_LittleShort = ShortSwap;
	_BigLong = LongNoSwap;
	_LittleLong = LongSwap;
	_LittleLong64 = Long64Swap;
	_LittleFloatRead = FloatReadSwap;
	_LittleFloatWrite = FloatWriteSwap;
}

/*
=============
Swap_Init
=============
*/
void Swap_Init( void )
{
	byte swaptest[2] = { 1, 0 };

	if ( *(short *)swaptest == 1 )
		Swap_InitLittleEndian();
	else
		Swap_InitBigEndian();
}

/*
=============
I_isprint
=============
*/
bool I_isprint( int c ) {
	return c >= 0x20 && c <= 0x7E;
}

/*
=============
I_islower
=============
*/
bool I_islower( int c ) {
	return c >= 'a' && c <= 'z';
}

/*
=============
I_isupper
=============
*/
bool I_isupper( int c ) {
	return c >= 'A' && c <= 'Z';
}

/*
=============
I_isalpha
=============
*/
bool I_isalpha( int c ) {
	return ( c >= 'a' && c <= 'z' ) || ( c >= 'A' && c <= 'Z' );
}

bool I_isdigit( int c ) {
	return c >= '0' && c <= '9';
}

bool I_isalnum( int c ) {
	return I_isalpha( c ) || I_isdigit( c );
}

bool I_isforfilename( int c )
{
	return I_isalnum( c ) || c == '_' || c == '-';
}

/*
=============
I_strncpyz

Safe strncpy that ensures a trailing zero
=============
*/
void I_strncpyz( char *dest, const char *src, int destsize )
{
	assert( src );
	assert( dest );
	assertWithInt( destsize >= 1, destsize );

	strncpy( dest, src, destsize - 1 );
	dest[destsize - 1] = 0;
}

/*
=============
I_strncpyzTail
=============
*/
void I_strncpyzTail( char *dest, const char *src, int destsize )
{
	int len;

	len = strlen( src );
	if ( len >= destsize )
		src += len - destsize + 1;
	strncpy( dest, src, destsize - 1 );
	dest[destsize - 1] = 0;
}

int I_strnicmp( const char *s0, const char *s1, int n )
{
	int c0, c1;

	do
	{
		c0 = (unsigned char)*s0;
		c1 = (unsigned char)*s1;
		s0++;
		s1++;
		if ( !n-- )
			return 0;
		if ( c0 != c1 )
		{
			if ( I_isupper( c0 ) )
				c0 += 'a' - 'A';
			if ( I_isupper( c1 ) )
				c1 += 'a' - 'A';
			if ( c0 != c1 )
				return c0 < c1 ? -1 : 1;
		}
	}
	while ( c0 );
	return 0;
}

/*
=============
I_strncmp
=============
*/
int I_strncmp( const char *s0, const char *s1, int n )
{
	int c0, c1;

	do
	{
		c0 = *s0++;
		c1 = *s1++;
		if ( !n-- )
			return 0;
		if ( c0 != c1 )
			return c0 < c1 ? -1 : 1;
	}
	while ( c0 );
	return 0;
}

const char *I_stristr( const char *s0, const char *substr )
{
	assert( s0 );
	assert( substr );
	int s0Char = 0;
	int substrChar;

	for ( s0Char = 0; s0[s0Char]; s0Char++ )
	{
		substrChar = -1;
		do
		{
			substrChar++;
			if ( !substr[substrChar] )
				return s0 + s0Char;
		} while ( tolower( s0[s0Char + substrChar] ) == tolower( substr[substrChar] ) );
	}
	return NULL;
}

int I_stricmp( const char *s0, const char *s1 )
{
	assert( s0 );
	assert( s1 );
	return I_strnicmp( s0, s1, 0x7fffffff );
}

int I_strcmp( const char *s0, const char *s1 )
{
	assert( s0 );
	assert( s1 );
	return I_strncmp( s0, s1, 0x7fffffff );
}

int I_stricmpwild( const char *wild, const char *s )
{
	char charWild, charRef;
	int delta;

	assert( wild );
	assert( s );
	do
	{
		charWild = *wild++;
		if ( charWild == '*' )
		{
			if ( !*wild )
				return 0;
			if ( *s && !I_stricmpwild( wild - 1, s + 1 ) )
				return 0;
			continue;
		}
		charRef = *s++;
		if ( charWild != charRef && charWild != '?' )
		{
			delta = tolower( charWild ) - tolower( charRef );
			if ( delta )
				return delta < 0 ? -1 : 1;
		}
	}
	while ( charWild );
	return 0;
}

/*
=============
I_strlwr
=============
*/
char *I_strlwr( char *s )
{
	char *iter;

	iter = s;
	while ( *iter )
	{
		if ( I_isupper( *iter ) )
			*iter += 'a' - 'A';
		iter++;
	}
	return s;
}

/*
=============
I_strupr
=============
*/
char *I_strupr( char *s )
{
	char *iter;

	iter = s;
	while ( *iter )
	{
		if ( I_islower( *iter ) )
			*iter -= 'a' - 'A';
		iter++;
	}
	return s;
}

/*
=============
I_iscsym
=============
*/
int I_iscsym( int c )
{
	if ( c >= 'a' && c <= 'z' )
		return 1;
	if ( c >= 'A' && c <= 'Z' )
		return 1;
	if ( c >= '0' && c <= '9' )
		return 1;
	if ( c == '_' )
		return 1;
	return 0;
}

/*
=============
I_strncat
=============
*/
void I_strncat( char *dest, int size, const char *src )
{
	int destLen;

	assert( size != sizeof( char * ) );
	destLen = I_strlen( dest );
	if ( destLen >= size )
		Com_Error( ERR_FATAL, "I_strncat: already overflowed" );
	I_strncpyz( dest + destLen, src, size - destLen );
}

/*
=============
I_DrawStrlen
=============
*/
int I_DrawStrlen( const char *str )
{
	const char *s;
	int count;

	s = str;
	count = 0;
	while ( *s )
	{
		if ( Q_IsColorString( s ) )
			s += 2;
		else
		{
			count++;
			s++;
		}
	}
	return count;
}

/*
=============
I_CleanStr
=============
*/
char *I_CleanStr( char *string )
{
	char *d;
	char *s;
	char c;
	int hadColor;

	do
	{
		hadColor = 0;
		s = string;
		d = string;
		while ( ( c = *s ) != 0 )
		{
			if ( Q_IsColorString( s ) )
			{
				s++;
				hadColor = 1;
			}
			else if ( c >= 0x20 && c <= 0x7E )
			{
				*d++ = c;
			}
			s++;
		}
		*d = 0;
	} while ( hadColor );
	return string;
}

char I_CleanChar( char character )
{
	if ( character == '\x92' )
		return '\'';
	return character;
}

int Com_sprintf( char *dest, int size, const char *fmt, ... ) {
	int len;
	va_list argptr;

	va_start( argptr, fmt );
	len = _vsnprintf( dest, size, fmt, argptr );
	va_end( argptr );

	dest[size - 1] = 0;
	return len;
}

/*
=============
Com_sprintfPos
=============
*/
int Com_sprintfPos( char *dest, const int destSize, int *destPos, const char *fmt, ... )
{
	int len;
	va_list argptr;
	char *destMod;
	int destModSize;

	if ( *destPos >= destSize - 1 )
		return -1;
	destMod = dest + *destPos;
	destModSize = destSize - *destPos;
	va_start( argptr, fmt );
	len = _vsnprintf( destMod, destModSize, fmt, argptr );
	va_end( argptr );
	destMod[destModSize - 1] = 0;
	if ( len == destModSize || len == -1 )
		*destPos = destSize - 1;
	else
		*destPos += len;
	return len;
}

/*
=============
CanKeepStringPointer
=============
*/
int CanKeepStringPointer( const char *string )
{
	char stackArray[4];

	if ( string >= stackArray && string < stackArray + 0x2000 )
		return 0;
	if ( string >= va_string && string < va_string + MAX_VA_STRING )
		return 0;
	return 1;
}

/*
=============
va

does a varargs printf into a temp buffer, so I don't need to have
varargs versions of all text functions.
=============
*/
char *va( const char *format, ... )
{
	va_list argptr;

	static int index = 0;
	char *buf;
	int len;

	va_start( argptr, format );
	len = _vsnprintf( va_temp_buffer, MAX_VA_STRING, format, argptr );
	va_temp_buffer[MAX_VA_STRING - 1] = 0;
	va_end( argptr );

	if ( len < 0 || len >= MAX_VA_STRING ) {
		Com_Error( ERR_DROP, "Attempted to overrun string in call to va()\n" );
	}
	if ( len + index >= MAX_VA_STRING - 1 ) {
		index = 0;
	}

	buf = &va_string[index];
	memcpy( buf, va_temp_buffer, len + 1 );
	index += len + 1;
	return buf;
}

/*
=============
Info_ValueForKey

Searches the string for the given
key and returns the associated value, or an empty string.
=============
*/
char *Info_ValueForKey( const char *s, const char *key )
{
	char pkey[BIG_INFO_KEY];
	static int valueindex = 0;
	char *result;
	char *o;

	if ( !s || !key )
		return "";

	valueindex ^= 1;
	if ( *s == '\\' )
		s++;
	for ( ;; )
	{
		o = pkey;
		while ( *s != '\\' )
		{
			if ( !*s )
				return "";
			*o++ = *s++;
			if ( o - pkey >= BIG_INFO_KEY )
				Com_Error( ERR_DROP, "Info_ValueForKey: oversize key %d", o - pkey );
		}
		*o = 0;
		s++;

		result = value1[valueindex];
		o = result;
		while ( *s != '\\' && *s )
		{
			*o++ = *s++;
			if ( o - result >= BIG_INFO_VALUE )
				Com_Error( ERR_DROP, "Info_ValueForKey: oversize key %d", o - result );
		}
		*o = 0;

		if ( !I_stricmp( key, pkey ) )
			return result;
		if ( !*s )
			break;
		s++;
	}
	return "";
}

/*
=============
Info_NextPair

Used to itterate through all the key/value pairs in an info string
=============
*/
void Info_NextPair( const char **head, char *key, char *value ) {
	char *o;
	const char *s;

	s = *head;
	if ( *s == '\\' ) {
		s++;
	}
	key[0] = 0;
	value[0] = 0;

	o = key;
	while ( *s != '\\' ) {
		if ( !*s ) {
			*o = 0;
			*head = s;
			return;
		}
		*o++ = *s++;
	}
	*o = 0;
	s++;

	o = value;
	while ( *s != '\\' && *s ) {
		*o++ = *s++;
	}
	*o = 0;
	*head = s;
}

/*
=============
Info_RemoveKey
=============
*/
void Info_RemoveKey(char *s, const char *key)
{
	char pkey[MAX_INFO_STRING];
	char value[MAX_INFO_STRING];
	char *start;
	char *o;

	if (strlen(s) >= MAX_INFO_STRING)
		Com_Error(ERR_DROP, "Info_RemoveKey: oversize infostring");

	if (strchr(key, '\\'))
		return;

	for (;;)
	{
		start = s;
		if (*s == '\\')
			++s;

		o = pkey;
		while (*s != '\\')
		{
			if (!*s)
				return;
			*o++ = *s++;
		}
		*o = '\0';
		++s;

		o = value;
		while (*s != '\\' && *s)
			*o++ = *s++;
		*o = '\0';

		if (!strcmp(key, pkey))
		{
			strcpy(start, s);
			return;
		}
		if (!*s)
			return;
	}
}

/*
=============
Info_RemoveKey_Big
=============
*/
void Info_RemoveKey_Big( char *s, const char *key ) {
	char *start;
	char pkey[BIG_INFO_KEY];
	char value[BIG_INFO_VALUE];
	char *o;

	if ( strlen( s ) >= BIG_INFO_STRING ) {
		Com_Error( ERR_DROP, "Info_RemoveKey_Big: oversize infostring" );
	}
	if ( strchr( key, '\\' ) ) {
		return;
	}

	for ( ;; ) {
		start = s;
		if ( *s == '\\' ) {
			s++;
		}
		o = pkey;
		while ( *s != '\\' ) {
			if ( !*s ) {
				return;
			}
			*o++ = *s++;
		}
		*o = 0;
		s++;

		o = value;
		while ( *s != '\\' && *s ) {
			if ( !*s ) {
				return;
			}
			*o++ = *s++;
		}
		*o = 0;

		if ( !strcmp( key, pkey ) ) {
			strcpy( start, s );
			return;
		}
		if ( !*s ) {
			return;
		}
	}
}

/*
=============
Info_Validate

Some characters are illegal in info strings because they
can mess up the server's parsing
=============
*/
int Info_Validate( const char *s ) {
	if ( strchr( s, '"' ) ) {
		return qfalse;
	}
	if ( strchr( s, ';' ) ) {
		return qfalse;
	}
	return qtrue;
}

/*
=============
Info_SetValueForKey

Changes or adds a key/value pair
=============
*/
void Info_SetValueForKey( char *s, const char *key, const char *value )
{
	char newi[MAX_INFO_STRING];
	char cleanValue[MAX_INFO_STRING];
	int i, j;
	int len;
	char c;

	assert( value );

	if ( strlen( s ) >= MAX_INFO_STRING )
	{
		Com_Printf( CON_CHANNEL_SYSTEM, "Info_SetValueForKey: oversize infostring" );
		return;
	}

	j = 0;
	for ( i = 0; i < MAX_INFO_STRING - 1; i++ )
	{
		c = value[i];
		if ( !c )
			break;
		if ( c == '\\' || c == ';' || c == '"' )
			continue;
		assert( j < MAX_INFO_STRING );
		cleanValue[j++] = c;
	}

	assert( j < MAX_INFO_STRING );
	cleanValue[j] = 0;

	if ( strchr( key, '\\' ) )
	{
		Com_Printf( CON_CHANNEL_SYSTEM, "Can't use keys with a \\\nkey: '%s'\nvalue: '%s'", key, value );
		return;
	}
	if ( strchr( key, ';' ) )
	{
		Com_Printf( CON_CHANNEL_SYSTEM, "Can't use keys with a semicolon\nkey: '%s'\nvalue: '%s'", key, value );
		return;
	}
	if ( strchr( key, '"' ) )
	{
		Com_Printf( CON_CHANNEL_SYSTEM, "Can't use keys with a \"\nkey: '%s'\nvalue: '%s'", key, value );
		return;
	}

	Info_RemoveKey( s, key );
	if ( !cleanValue[0] )
		return;

	len = Com_sprintf( newi, sizeof( newi ), "\\%s\\%s", key, cleanValue );
	if ( len <= 0 )
	{
		Com_Printf( CON_CHANNEL_SYSTEM, "Info buffer length exceeded, not including key/value pair in response\n" );
		return;
	}

	if ( strlen( newi ) + strlen( s ) > MAX_INFO_STRING )
	{
		Com_Printf( CON_CHANNEL_SYSTEM, "Info string length exceeded\nkey: '%s'\nvalue: '%s'\nInfo string:\n%s\n", key, value, s );
		return;
	}

	strcat( s, newi );
}

/*
=============
Info_SetValueForKey_Big

Changes or adds a key/value pair
=============
*/
void Info_SetValueForKey_Big( char *s, const char *key, const char *value )
{
	char newi[BIG_INFO_STRING];
	char cleanValue[BIG_INFO_STRING];
	int i, j;
	int len;
	char c;

	assert( value );

	if ( strlen( s ) >= BIG_INFO_STRING )
	{
		Com_Printf( CON_CHANNEL_SYSTEM, "Info_SetValueForKey: oversize infostring" );
		return;
	}

	j = 0;
	for ( i = 0; i < BIG_INFO_STRING - 1; i++ )
	{
		c = value[i];
		if ( !c )
			break;
		if ( c == '\\' || c == ';' || c == '"' )
			continue;
		assert( j < BIG_INFO_STRING );
		cleanValue[j++] = c;
	}

	assert( j < BIG_INFO_STRING );
	cleanValue[j] = 0;

	if ( strchr( key, '\\' ) )
	{
		Com_Printf( CON_CHANNEL_SYSTEM, "Can't use keys with a \\\nkey: '%s'\nvalue: '%s'", key, value );
		return;
	}
	if ( strchr( key, ';' ) )
	{
		Com_Printf( CON_CHANNEL_SYSTEM, "Can't use keys with a semicolon\nkey: '%s'\nvalue: '%s'", key, value );
		return;
	}
	if ( strchr( key, '"' ) )
	{
		Com_Printf( CON_CHANNEL_SYSTEM, "Can't use keys with a \"\nkey: '%s'\nvalue: '%s'", key, value );
		return;
	}

	Info_RemoveKey_Big( s, key );
	if ( !cleanValue[0] )
		return;

	len = Com_sprintf( newi, sizeof( newi ), "\\%s\\%s", key, cleanValue );
	if ( len <= 0 )
	{
		Com_Printf( CON_CHANNEL_SYSTEM, "Info buffer length exceeded, not including key/value pair in response\n" );
		return;
	}

	if ( strlen( newi ) + strlen( s ) > BIG_INFO_STRING )
	{
		Com_Printf( CON_CHANNEL_SYSTEM, "Big info string length exceeded\nkey: '%s'\nvalue: '%s'\nInfo string:\n%s\n", key, value, s );
		return;
	}

	strcat( s, newi );
}

int ParseConfigStringToStructCustomSize( unsigned char *pStruct, const cspField_t *pFieldList, const int iNumFields, const char *pszBuffer,
		const int iMaxFieldTypes, int ( *parseSpecialFieldType )( unsigned char *, const char *, const int, const int ),
		void ( *parseStrcpy )( unsigned char *, const char * ) );

/*
=============
ParseConfigStringToStruct
=============
*/
int ParseConfigStringToStruct( unsigned char *pStruct, const cspField_t *pFieldList, const int iNumFields, const char *pszBuffer,
		const int iMaxFieldTypes, int ( *parseSpecialFieldType )( unsigned char *, const char *, const int, const int ),
		void ( *parseStrcpy )( unsigned char *, const char * ) )
{
	return ParseConfigStringToStructCustomSize( pStruct, pFieldList, iNumFields, pszBuffer,
		iMaxFieldTypes, parseSpecialFieldType, parseStrcpy );
}

int ParseConfigStringToStructCustomSize( unsigned char *pStruct, const cspField_t *pFieldList, const int iNumFields, const char *pszBuffer,
		const int iMaxFieldTypes, int ( *parseSpecialFieldType )( unsigned char *, const char *, const int, const int ),
		void ( *parseStrcpy )( unsigned char *, const char * ) )
{
	int iField;
	const cspField_t *pField;
	const char *pszKeyValue;
	bool error = false;

	for ( iField = 0, pField = pFieldList; iField < iNumFields; iField++, pField++ )
	{
		pszKeyValue = Info_ValueForKey( pszBuffer, pField->szName );
		if ( !*pszKeyValue )
			continue;

		if ( pField->iFieldType < CSPFT_NUM_BASE_FIELD_TYPES )
		{
			switch ( pField->iFieldType )
			{
			case CSPFT_STRING:
				parseStrcpy( pStruct + pField->iOffset, pszKeyValue );
				break;
			case CSPFT_STRING_MAX_STRING_CHARS:
				I_strncpyz( (char *)( pStruct + pField->iOffset ), pszKeyValue, 1024 );
				break;
			case CSPFT_STRING_MAX_QPATH:
				I_strncpyz( (char *)( pStruct + pField->iOffset ), pszKeyValue, 64 );
				break;
			case CSPFT_STRING_MAX_OSPATH:
				I_strncpyz( (char *)( pStruct + pField->iOffset ), pszKeyValue, 256 );
				break;
			case CSPFT_INT:
				*(int *)( pStruct + pField->iOffset ) = atoi( pszKeyValue );
				break;
			case CSPFT_QBOOLEAN:
				*(int *)( pStruct + pField->iOffset ) = atoi( pszKeyValue ) != 0;
				break;
			case CSPFT_FLOAT:
				*(float *)( pStruct + pField->iOffset ) = (float)atof( pszKeyValue );
				break;
			case CSPFT_MILLISECONDS:
				*(int *)( pStruct + pField->iOffset ) = (int)( atof( pszKeyValue ) * 1000.0 );
				break;
			default:
				if ( pField->iFieldType < 0 ) {
					assertFail( va( "Negative field type %i given to ParseConfigStringToStruct\n", pField->iFieldType ) );
				} else
					assertFail( "ParseConfigStringToStruct is out of sync with the csParseFieldType_t enum list\n" );
			}
		}
		else if ( iMaxFieldTypes > 0 && pField->iFieldType < iMaxFieldTypes )
		{
			assert( parseSpecialFieldType != NULL );
			if ( !parseSpecialFieldType( pStruct, pszKeyValue, pField->iFieldType, pField->iOffset ) )
				return 0;
		}
		else
		{
			assertFail( va( "Bad field type %i\n", pField->iFieldType ) );
			Com_Error( ERR_DROP, "Bad field type %i\n", pField->iFieldType );
		}
	}

	if ( iField != iNumFields || error )
		return 0;
	return 1;
}

void OrientationPosToWorldPos( const orientation_t *orient, const vec3_t pos, vec3_t out )
{
	assert( pos != out );
	out[0] = orient->origin[0] + pos[0] * orient->axis[0][0] + pos[1] * orient->axis[1][0] + pos[2] * orient->axis[2][0];
	out[1] = orient->origin[1] + pos[0] * orient->axis[0][1] + pos[1] * orient->axis[1][1] + pos[2] * orient->axis[2][1];
	out[2] = orient->origin[2] + pos[0] * orient->axis[0][2] + pos[1] * orient->axis[1][2] + pos[2] * orient->axis[2][2];
}

void OrientationDirToWorldDir( const orientation_t *orient, const vec3_t dir, vec3_t out )
{
	assert( dir != out );
	out[0] = dir[0] * orient->axis[0][0] + dir[1] * orient->axis[1][0] + dir[2] * orient->axis[2][0];
	out[1] = dir[0] * orient->axis[0][1] + dir[1] * orient->axis[1][1] + dir[2] * orient->axis[2][1];
	out[2] = dir[0] * orient->axis[0][2] + dir[1] * orient->axis[1][2] + dir[2] * orient->axis[2][2];
}

void OrientationHPosToWorldHPos( const orientation_t *orient, const vec4_t pos, vec4_t out )
{
	assert( pos != out );
	out[0] = pos[3] * orient->origin[0] + pos[0] * orient->axis[0][0] + pos[1] * orient->axis[1][0] + pos[2] * orient->axis[2][0];
	out[1] = pos[3] * orient->origin[1] + pos[0] * orient->axis[0][1] + pos[1] * orient->axis[1][1] + pos[2] * orient->axis[2][1];
	out[2] = pos[3] * orient->origin[2] + pos[0] * orient->axis[0][2] + pos[1] * orient->axis[1][2] + pos[2] * orient->axis[2][2];
	out[3] = pos[3];
}

void OrientationPlaneToWorldPlane( const orientation_t *orient, const vec4_t plane, vec4_t out )
{
	assert( plane != out );
	OrientationDirToWorldDir( orient, plane, out );
	out[3] = Vec3Dot( orient->origin, out ) + plane[3];
}

void OrientationPosFromWorldPos( const orientation_t *orient, const vec3_t pos, vec3_t out )
{
	vec3_t delta;

	assert( pos != out );
	delta[0] = pos[0] - orient->origin[0];
	delta[1] = pos[1] - orient->origin[1];
	delta[2] = pos[2] - orient->origin[2];
	out[0] = (delta[0] * orient->axis[0][0] + delta[1] * orient->axis[0][1] + delta[2] * orient->axis[0][2]);
	out[1] = (delta[0] * orient->axis[1][0] + delta[1] * orient->axis[1][1] + delta[2] * orient->axis[1][2]);
	out[2] = (delta[0] * orient->axis[2][0] + delta[1] * orient->axis[2][1] + delta[2] * orient->axis[2][2]);
}

void OrientationDirFromWorldDir( const orientation_t *orient, const vec3_t dir, vec3_t out )
{
	assert( dir != out );
	out[0] = dir[0] * orient->axis[0][0] + dir[1] * orient->axis[0][1] + dir[2] * orient->axis[0][2];
	out[1] = dir[0] * orient->axis[1][0] + dir[1] * orient->axis[1][1] + dir[2] * orient->axis[1][2];
	out[2] = dir[0] * orient->axis[2][0] + dir[1] * orient->axis[2][1] + dir[2] * orient->axis[2][2];
}

void OrientationHPosFromWorldHPos( const orientation_t *orient, const vec4_t pos, vec4_t out )
{
	vec3_t delta;

	assert( pos != out );
	delta[0] = pos[0] - orient->origin[0] * pos[3];
	delta[1] = pos[1] - orient->origin[1] * pos[3];
	delta[2] = pos[2] - orient->origin[2] * pos[3];
	out[0] = delta[0] * orient->axis[0][0] + delta[1] * orient->axis[0][1] + delta[2] * orient->axis[0][2];
	out[1] = delta[0] * orient->axis[1][0] + delta[1] * orient->axis[1][1] + delta[2] * orient->axis[1][2];
	out[2] = delta[0] * orient->axis[2][0] + delta[1] * orient->axis[2][1] + delta[2] * orient->axis[2][2];
	out[3] = pos[3];
}

void OrientationConcatenate( const orientation_t *orFirst, const orientation_t *orSecond, orientation_t *out )
{
	assert( out != orFirst );
	assert( out != orSecond );
	OrientationDirToWorldDir( orSecond, orFirst->axis[0], out->axis[0] );
	OrientationDirToWorldDir( orSecond, orFirst->axis[1], out->axis[1] );
	OrientationDirToWorldDir( orSecond, orFirst->axis[2], out->axis[2] );
	OrientationPosToWorldPos( orSecond, orFirst->origin, out->origin );
}

void OrientationInvert( const orientation_t *orient, orientation_t *invOrient )
{
	vec3_t invOrigin;

	invOrient->axis[0][0] = orient->axis[0][0];
	invOrient->axis[0][1] = orient->axis[1][0];
	invOrient->axis[0][2] = orient->axis[2][0];
	invOrient->axis[1][0] = orient->axis[0][1];
	invOrient->axis[1][1] = orient->axis[1][1];
	invOrient->axis[1][2] = orient->axis[2][1];
	invOrient->axis[2][0] = orient->axis[0][2];
	invOrient->axis[2][1] = orient->axis[1][2];
	invOrient->axis[2][2] = orient->axis[2][2];
	Vec3Sub( vec3_origin, orient->origin, invOrigin );
	invOrient->origin[0] = invOrigin[0] * invOrient->axis[0][0] + invOrigin[1] * invOrient->axis[1][0] + invOrigin[2] * invOrient->axis[2][0];
	invOrient->origin[1] = invOrigin[0] * invOrient->axis[0][1] + invOrigin[1] * invOrient->axis[1][1] + invOrigin[2] * invOrient->axis[2][1];
	invOrient->origin[2] = invOrigin[0] * invOrient->axis[0][2] + invOrigin[1] * invOrient->axis[1][2] + invOrigin[2] * invOrient->axis[2][2];
}

void OrientationPlaneFromWorldPlane( const orientation_t *orient, const vec4_t plane, vec4_t out )
{
	assert( plane != out );
	OrientationDirFromWorldDir( orient, plane, out );
	out[3] = plane[3] - Vec3Dot( orient->origin, plane );
}

void ScaledOrientationPosToWorldPos( const orientation_t *orient, float scale, const vec3_t pos, vec3_t out )
{
	assert( pos != out );
	out[0] = orient->origin[0] + (pos[0] * orient->axis[0][0] + pos[1] * orient->axis[1][0] + pos[2] * orient->axis[2][0]) * scale;
	out[1] = orient->origin[1] + (pos[0] * orient->axis[0][1] + pos[1] * orient->axis[1][1] + pos[2] * orient->axis[2][1]) * scale;
	out[2] = orient->origin[2] + (pos[0] * orient->axis[0][2] + pos[1] * orient->axis[1][2] + pos[2] * orient->axis[2][2]) * scale;
}

void ScaledOrientationPlaneToWorldPlane( const orientation_t *orient, float scale, const vec4_t plane, vec4_t out )
{
	assert( plane != out );
	OrientationDirToWorldDir( orient, plane, out );
	out[3] = plane[3] * scale + Vec3Dot( orient->origin, out );
}

void ScaledOrientationPosFromWorldPos( const orientation_t *orient, float scale, const vec3_t pos, vec3_t out )
{
	vec3_t delta;
	float invScale;

	assert( pos != out );
	assert( scale );
	delta[0] = pos[0] - orient->origin[0];
	delta[1] = pos[1] - orient->origin[1];
	delta[2] = pos[2] - orient->origin[2];
	invScale = 1.0f / scale;
	out[0] = (delta[0] * orient->axis[0][0] + delta[1] * orient->axis[0][1] + delta[2] * orient->axis[0][2]) * invScale;
	out[1] = (delta[0] * orient->axis[1][0] + delta[1] * orient->axis[1][1] + delta[2] * orient->axis[1][2]) * invScale;
	out[2] = (delta[0] * orient->axis[2][0] + delta[1] * orient->axis[2][1] + delta[2] * orient->axis[2][2]) * invScale;
}

void ScaledOrientationPlaneFromWorldPlane( const orientation_t *orient, float scale, const vec4_t plane, vec4_t out )
{
	assert( plane != out );
	OrientationDirFromWorldDir( orient, plane, out );
	out[3] = (plane[3] - Vec3Dot( orient->origin, plane )) / scale;
}

int Com_IsLegacyXModelName( const char *name )
{
	return !I_strnicmp( name, "xmodel", 6 ) && (name[6] == '/' || name[6] == '\\');
}

int marker_q_shared;
