/*
===========================================================================
cod2map (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/

#include <windows.h>
#include "q_shared.h"
#include "assertive.h"
#include "com_memory.h"
#define HUNK_MAGIC				0x89537892
#define HUNK_FREE_MAGIC			0x89537893
#define HUNK_MAX_ALIGNEMT		4096
#define FILE_HASH_SIZE			1024

struct fileData_s
{
	void *data;
	fileData_s *next;
	unsigned char type;
	char name[1];
};

typedef struct
{
	int permanent;
	int temp;
} hunkUsed_t;

struct hunkHeader_t
{
	unsigned int magic;
	int size;
	const char *name;
	int dummy;
};

bool Sys_IsMainThread( void );
bool Sys_IsRenderThread( void );
long FS_HashFileName( const char *fname, int hashSize );
int FS_LoadStack( void );
void Com_Memset( void *dest, int val, int count );

struct dvar_s;

int marker_com_memory;
dvar_s *com_dedicated;
static fileData_s *com_hunkData;
static fileData_s *com_fileDataHashTable[FILE_HASH_SIZE];
static int g_largeLocalPos = 0;
unsigned char g_largeLocalBuf[0x80000];
static unsigned char *s_hunkData = NULL;
static unsigned char *s_origHunkData = NULL;
static int s_hunkTotal;
static hunkUsed_t hunk_low;
static hunkUsed_t hunk_high;

static void Z_MallocFailed( int size );
static void *Z_TryMallocGarbageInternal( int size );
inline bool IsFastFileLoad( void ) { return true; }

// Reconstruction (not original source).
struct HunkDebugScope
{
	HunkDebugScope( HunkUser *user, int size, const char *name, int type );
};

HunkDebugScope::HunkDebugScope( HunkUser *user, int size, const char *name, int type )
{
}

void *Z_VirtualReserve( int size )
{
	assertWithInt( size > 0, size );
	return VirtualAlloc( NULL, size, ( size > TOP_DOWN_THRESHOLD ? 0 : MEM_TOP_DOWN ) | MEM_RESERVE, PAGE_READWRITE );
}

static BOOL Z_TryVirtualCommitInternal( void *ptr, int size )
{
	assertWithInt( size >= 0, size );
	return VirtualAlloc( ptr, size, ( size > TOP_DOWN_THRESHOLD ? 0 : MEM_TOP_DOWN ) | MEM_COMMIT, PAGE_READWRITE ) != NULL;
}

void Z_VirtualDecommitInternal( void *ptr, int size )
{
	assertWithInt( size >= 0, size );
	VirtualFree( ptr, size, MEM_DECOMMIT );
}

void Z_VirtualFreeInternal( void *ptr )
{
	VirtualFree( ptr, 0, MEM_RELEASE );
}

void *Z_TryVirtualAllocInternal( int size, const char *name )
{
	void *ptr;

	ptr = Z_VirtualReserve( size );
	if ( Z_TryVirtualCommitInternal( ptr, size ) )
		return ptr;
	Z_VirtualFreeInternal( ptr );
	return NULL;
}

void Z_VirtualCommitInternal( void *ptr, int size )
{
	if ( Z_TryVirtualCommitInternal( ptr, size ) )
	{
	}
	else
	{
		assertFail( va( "Z_VirtualCommit: failed to allocate %d bytes", size ) );
		Com_Printf( CON_CHANNEL_SYSTEM, "Z_VirtualCommit: failed to allocate %d bytes\n", size );
		Com_Error( ERR_FATAL, "Z_VirtualCommit: EXE_ERR_OUT_OF_MEMORY" );
	}
}

void Z_FreeInternal( void *ptr )
{
	free( ptr );
}

static void Z_MallocFailed( int size )
{
	assertFail( va( "Z_Malloc: failed to allocate %d bytes", size ) );
	Com_PrintError( CON_CHANNEL_SYSTEM, "Z_Malloc: failed to allocate %d bytes\n", size );
	Com_Error( ERR_FATAL, "Z_Malloc: EXE_ERR_OUT_OF_MEMORY" );
}

static void *Z_TryMallocGarbageInternal( int size )
{
	return malloc( size );
}

void *Z_TryMallocInternal( int size )
{
	void *buf;

	buf = Z_TryMallocGarbageInternal( size );
	if ( buf )
		Com_Memset( buf, 0, size );
	return buf;
}

void *Z_MallocInternal( int size )
{
	void *buf;

	buf = Z_TryMallocInternal( size );
	if ( !buf )
		Z_MallocFailed( size );
	return buf;
}

void *Z_MallocGarbageInternal( int size )
{
	void *buf;

	buf = Z_TryMallocGarbageInternal( size );
	if ( !buf )
		Z_MallocFailed( size );
	return buf;
}

void *Z_VirtualAllocInternal( int size )
{
	void *buf;

	buf = Z_TryVirtualAllocInternal( size, "" );
	if ( !buf )
	{
		assertFail( va( "Z_VirtualAlloc: failed to allocate %d bytes", size ) );
		Com_Printf( CON_CHANNEL_SYSTEM, "Z_VirtualAlloc: failed to allocate %d bytes\n", size );
		Com_Error( ERR_FATAL, "Z_VirtualAlloc: EXE_ERR_OUT_OF_MEMORY" );
	}
	return buf;
}

char *CopyStringInternal( const char *in )
{
	char *out;

	assert( in );
	out = (char *)Z_MallocInternal( I_strlen( in ) + 1 );
	strcpy( out, in );
	return out;
}

void ReplaceStringInternal( char **str, const char *in )
{
	unsigned int len;
	char *newStr;

	assert( str );
	assert( in );
	len = I_strlen( in );
	if ( *str )
		Z_FreeInternal( *str );
	newStr = (char *)Z_MallocInternal( len + 1 );
	*str = newStr;
	strcpy( newStr, in );
}

void FreeStringInternal( const char *str )
{
	assert( str );
	Z_FreeInternal( (void *)str );
}

void Com_InitHunkMemory( void )
{
	assert( Sys_IsMainThread() );
	assert( !s_hunkData );
	if ( FS_LoadStack() )
		Com_Error( ERR_FATAL, "Hunk initialization failed. File system load stack not zero" );
	if ( IsFastFileLoad() )
		s_hunkTotal = 0xC000000;
	s_hunkData = (unsigned char *)VirtualAlloc( NULL, s_hunkTotal, MEM_COMMIT, PAGE_READWRITE );
	if ( !s_hunkData )
		Com_Error( ERR_FATAL, va( "EXE_ERR_HUNK_ALLOC_FAILED%i", s_hunkTotal / (1024 * 1024) ) );
	s_origHunkData = s_hunkData;
	Hunk_Clear();
}

void Com_FreeHunkMemory( void )
{
	assert( Sys_IsMainThread() );
	assert( s_hunkData );
	memset( com_fileDataHashTable, 0, sizeof( com_fileDataHashTable ) );
	assert( s_origHunkData );
	VirtualFree( s_origHunkData, 0, MEM_RELEASE );
	s_origHunkData = NULL;
	s_hunkData = NULL;
	s_hunkTotal = 0;
	memset( &hunk_low, 0, sizeof( hunk_low ) );
	memset( &hunk_high, 0, sizeof( hunk_high ) );
}

static void *Hunk_FindDataForFileInternal( int type, const char *name, int hash )
{
	fileData_s *searchFileData;

	for ( searchFileData = com_fileDataHashTable[hash]; searchFileData; searchFileData = searchFileData->next )
	{
		if ( searchFileData->type != type )
			continue;
		if ( !I_stricmp( searchFileData->name, name ) )
			return searchFileData->data;
	}
	return NULL;
}

void *Hunk_FindDataForFile( int type, const char *name )
{
	int hash;

	hash = FS_HashFileName( name, FILE_HASH_SIZE );
	return Hunk_FindDataForFileInternal( type, name, hash );
}

int Hunk_DataOnHunk( void *data )
{
	assert( Sys_IsMainThread() );
	assert( s_hunkData );

	if ( data < s_hunkData )
		return 0;
	if ( data >= s_hunkData + s_hunkTotal )
		return 0;
	return 1;
}

const char *Hunk_SetDataForFile( int type, const char *name, void *data, void *( *alloc )( int size ) )
{
	fileData_s *fileData;
	int hash;

	assert( Sys_IsMainThread() );

	hash = FS_HashFileName( name, FILE_HASH_SIZE );
	assert( !Hunk_FindDataForFileInternal( type, name, hash ) );

	fileData = (fileData_s *)alloc( I_strlen( name ) + 10 );
	fileData->data = data;
	fileData->type = type;
	assert( type == fileData->type );
	strcpy( fileData->name, name );
	fileData->next = com_fileDataHashTable[hash];
	com_fileDataHashTable[hash] = fileData;
	return fileData->name;
}

void Hunk_AddData( int type, void *data, void *( *alloc )( int size ) )
{
	fileData_s *fileData;

	assert( Sys_IsMainThread() );

	fileData = (fileData_s *)alloc( 9 );
	fileData->data = data;
	fileData->type = type;
	assert( type == fileData->type );
	fileData->next = com_hunkData;
	com_hunkData = fileData;
}

void Hunk_OverrideDataForFile( int type, const char *name, void *data )
{
	int hash;
	fileData_s *searchFileData;

	assert( Sys_IsMainThread() );

	hash = FS_HashFileName( name, FILE_HASH_SIZE );
	for ( searchFileData = com_fileDataHashTable[hash]; searchFileData; searchFileData = searchFileData->next )
	{
		if ( searchFileData->type != type )
			continue;
		if ( !I_stricmp( searchFileData->name, name ) )
		{
			searchFileData->data = data;
			return;
		}
	}
	assertFail( "Hunk_OverrideDataForFile: could not find data" );
}

static void Hunk_ClearDataFor( fileData_s **pFileData, unsigned char *low, unsigned char *high )
{
	fileData_s *fileData;
	void *data;

	assert( Sys_IsMainThread() );
	while ( *pFileData )
	{
		fileData = *pFileData;
		if ( (unsigned char *)fileData < low || (unsigned char *)fileData >= high )
		{
			pFileData = &fileData->next;
			continue;
		}
		*pFileData = fileData->next;
		data = fileData->data;
	}
}

static void Hunk_ClearData( void )
{
	unsigned char *low;
	unsigned char *high;
	unsigned int hash;
	fileData_s **pFileData;

	assert( Sys_IsMainThread() );
	low = s_hunkData + hunk_low.permanent;
	high = s_hunkData + s_hunkTotal - hunk_high.permanent;
	for ( hash = 0; hash < FILE_HASH_SIZE; hash++ )
	{
		pFileData = &com_fileDataHashTable[hash];
		Hunk_ClearDataFor( pFileData, low, high );
	}
	Hunk_ClearDataFor( &com_hunkData, low, high );
}

struct AssetList
{
	int assetCount;
	int maxCount;
	XAssetHeader *assets;
};

static void Hunk_EnumData( XAssetType type, void ( *func )( XAssetHeader, void * ), void *inData, bool includeOverride );
static void Hunk_AddAsset( XAssetHeader asset, void *data );

static int DB_GetAllXAssetOfType_LoadObj( XAssetType type, XAssetHeader *assets, int maxCount )
{
	AssetList assetList;

	assetList.assets = assets;
	assetList.assetCount = 0;
	assetList.maxCount = maxCount;
	DB_EnumXAssets( type, Hunk_AddAsset, &assetList, false );
	return assetList.assetCount;
}

int DB_GetAllXAssetOfType( XAssetType type, XAssetHeader *assets, int maxCount )
{
	return DB_GetAllXAssetOfType_LoadObj( type, assets, maxCount );
}

static void Hunk_EnumDataFor( fileData_s *fileData, int type, void ( *func )( XAssetHeader, void * ), void *inData )
{
	XAssetHeader header = { 0 };
	void *data;
	for ( ; fileData; fileData = fileData->next )
	{
		if ( fileData->type != type )
			continue;
		data = fileData->data;
		switch ( fileData->type )
		{
		case 5:
			header.data = data;
			break;
		default:
			continue;
		}
		func( header, inData );
	}
}

static void Hunk_EnumData( XAssetType type, void ( *func )( XAssetHeader, void * ), void *inData, bool includeOverride )
{
	int fileType;
	unsigned int hash;
	fileData_s *fileData;
	switch ( type )
	{
	case 5:
		fileType = 5;
		break;
	default:
		return;
	}
	for ( hash = 0; hash < FILE_HASH_SIZE; hash++ )
	{
		fileData = com_fileDataHashTable[hash];
		Hunk_EnumDataFor( fileData, fileType, func, inData );
	}
}

static void Hunk_AddAsset( XAssetHeader asset, void *data )
{
	AssetList *assetList;

	assert( data );
	assetList = (AssetList *)data;
	assert( assetList->assetCount < assetList->maxCount );
	assetList->assets[assetList->assetCount++] = asset;
}

void DB_EnumXAssets( XAssetType type, void ( *func )( XAssetHeader, void * ), void *inData, bool includeOverride )
{
	Hunk_EnumData( type, func, inData, includeOverride );
}

int Hunk_SetMark( void )
{
	assert( Sys_IsMainThread() );
	return hunk_high.permanent;
}

void Hunk_ClearToMark( int mark )
{
	assert( Sys_IsMainThread() );
	hunk_high.temp = mark;
	hunk_high.permanent = hunk_high.temp;
	Hunk_ClearData();
}

int Hunk_SetMarkLow( void )
{
	assert( Sys_IsMainThread() );
	return hunk_low.permanent;
}

void Hunk_ClearToMarkLow( int mark )
{
	assert( Sys_IsMainThread() );
	hunk_low.temp = mark;
	hunk_low.permanent = hunk_low.temp;
	Hunk_ClearData();
}

void Hunk_Clear( void )
{
	assert( Sys_IsMainThread() );
	hunk_low.permanent = 0;
	hunk_low.temp = 0;
	hunk_high.permanent = 0;
	hunk_high.temp = 0;
	Hunk_ClearData();
}

int Hunk_Used( void )
{
	assert( Sys_IsMainThread() || Sys_IsRenderThread() );
	return hunk_low.permanent + hunk_high.permanent;
}

void *Hunk_AllocInternal( int size )
{
	assert( Sys_IsMainThread() );
	return Hunk_AllocAlignInternal( size, 32 );
}

void *Hunk_AllocAlignInternal( int size, int alignment )
{
	unsigned char *buf;

	assert( Sys_IsMainThread() );
	assert( s_hunkData );

	assert( !(alignment & (alignment - 1)) );
	assert( alignment <= HUNK_MAX_ALIGNEMT );

	alignment--;

	hunk_high.permanent += size;
	hunk_high.permanent = ( hunk_high.permanent + alignment ) & ~alignment;
	hunk_high.temp = hunk_high.permanent;
	if ( hunk_low.temp + hunk_high.temp > s_hunkTotal )
	{
		Com_Error( ERR_DROP, "Hunk_AllocAlign failed on %i bytes (total %i MB, low %i MB, high %i MB)", size,
			s_hunkTotal / ( 1024 * 1024 ), hunk_low.temp / ( 1024 * 1024 ), hunk_high.temp / ( 1024 * 1024 ) );
	}
	buf = s_hunkData + s_hunkTotal - hunk_high.permanent;
	assert( !(((psize_int)buf) & alignment) );
	memset( buf, 0, size );
	return buf;
}

void *Hunk_AllocateTempMemoryHighInternal( int size )
{
	unsigned char *buf;

	assert( Sys_IsMainThread() );
	assert( s_hunkData );

	hunk_high.temp += size;
	hunk_high.temp = ( hunk_high.temp + 15 ) & ~15;
	if ( hunk_low.temp + hunk_high.temp > s_hunkTotal )
	{
		Com_Error( ERR_DROP, "Hunk_AllocateTempMemoryHigh: failed on %i bytes (total %i MB, low %i MB, high %i MB)", size,
			s_hunkTotal / ( 1024 * 1024 ), hunk_low.temp / ( 1024 * 1024 ), hunk_high.temp / ( 1024 * 1024 ) );
	}
	buf = s_hunkData + s_hunkTotal - hunk_high.temp;
	assert( !(((psize_int)buf) & 15) );
	return buf;
}

void Hunk_ClearTempMemoryHigh( void )
{
	assert( Sys_IsMainThread() );
	hunk_high.temp = hunk_high.permanent;
}

void *Hunk_AllocLowInternal( int size )
{
	assert( Sys_IsMainThread() );
	return Hunk_AllocLowAlignInternal( size, 32 );
}

void *Hunk_AllocLowAlignInternal( int size, int alignment )
{
	unsigned char *buf;

	assert( Sys_IsMainThread() );
	assert( s_hunkData );

	assert( !(alignment & (alignment - 1)) );
	assert( alignment <= HUNK_MAX_ALIGNEMT );

	alignment--;

	hunk_low.permanent = ( hunk_low.permanent + alignment ) & ~alignment;
	buf = s_hunkData + hunk_low.permanent;
	assert( !(((psize_int)buf) & alignment) );
	hunk_low.permanent += size;
	hunk_low.temp = hunk_low.permanent;
	if ( hunk_low.temp + hunk_high.temp > s_hunkTotal )
	{
		Com_Error( ERR_DROP, "Hunk_AllocLowAlign failed on %i bytes (total %i MB, low %i MB, high %i MB)", size,
			s_hunkTotal / ( 1024 * 1024 ), hunk_low.temp / ( 1024 * 1024 ), hunk_high.temp / ( 1024 * 1024 ) );
	}
	memset( buf, 0, size );
	return buf;
}

void *Hunk_AllocateTempMemoryInternal( int size )
{
	void *buf;
	hunkHeader_t *hdr;
	int prevTemp;

	assert( Sys_IsMainThread() );

	if ( !s_hunkData )
		return Z_MallocInternal( size );
	assert( s_hunkData );

	size += sizeof( hunkHeader_t );
	prevTemp = hunk_low.temp;
	hunk_low.temp = ( hunk_low.temp + 15 ) & ~15;
	buf = s_hunkData + hunk_low.temp;
	hunk_low.temp += size;
	if ( hunk_low.temp + hunk_high.temp > s_hunkTotal )
	{
		Com_Error( ERR_DROP, "Hunk_AllocateTempMemory: failed on %i bytes (total %i MB, low %i MB, high %i MB), needs %i more hunk bytes", size,
			s_hunkTotal / ( 1024 * 1024 ), hunk_low.temp / ( 1024 * 1024 ), hunk_high.temp / ( 1024 * 1024 ),
			hunk_low.temp + hunk_high.temp - s_hunkTotal );
	}

	hdr = (hunkHeader_t *)buf;
	buf = (void *)( hdr + 1 );
	assert( !(((psize_int)buf) & 15) );
	hdr->magic = HUNK_MAGIC;
	hdr->size = hunk_low.temp - prevTemp;
	return buf;
}

void Hunk_FreeTempMemory( void *buf )
{
	hunkHeader_t *hdr;

	assert( Sys_IsMainThread() );

	if ( !s_hunkData )
	{
		Z_FreeInternal( buf );
		return;
	}

	assert( s_hunkData );
	assert( buf );
	hdr = ( (hunkHeader_t *)buf ) - 1;
	if ( hdr->magic != HUNK_MAGIC )
		Com_Error( ERR_FATAL, "Hunk_FreeTempMemory: bad magic" );
	hdr->magic = HUNK_FREE_MAGIC;
	assert( hdr == (void *)( s_hunkData + ((hunk_low.temp - hdr->size + 15) & ~15) ) );
	hunk_low.temp -= hdr->size;
}

void Hunk_ClearTempMemory( void )
{
	assert( Sys_IsMainThread() );
	assert( s_hunkData );
	hunk_low.temp = hunk_low.permanent;
}

int Hunk_HideTempMemory( void )
{
	int permanent;

	assert( Sys_IsMainThread() );
	permanent = hunk_low.permanent;
	hunk_low.permanent = hunk_low.temp;
	return permanent;
}

void Hunk_ShowTempMemory( int permanent )
{
	assert( Sys_IsMainThread() );
	hunk_low.permanent = permanent;
}

int Hunk_HideTempMemoryHigh( void )
{
	int permanent;

	assert( Sys_IsMainThread() );
	permanent = hunk_high.permanent;
	hunk_high.permanent = hunk_high.temp;
	return permanent;
}

void Hunk_ShowTempMemoryHigh( int permanent )
{
	assert( Sys_IsMainThread() );
	hunk_high.permanent = permanent;
}

void Hunk_CheckTempMemoryClear( void )
{
	assert( Sys_IsMainThread() );
	assert( s_hunkData );
	assert( hunk_low.temp == hunk_low.permanent );
}

void Hunk_CheckTempMemoryHighClear( void )
{
	assert( Sys_IsMainThread() );
	assert( s_hunkData );
	assert( hunk_high.temp == hunk_high.permanent );
}

void Hunk_InitDebugMemory( void )
{
}

void *Hunk_AllocDebugMem( int size, const char *name )
{
	Com_Error( ERR_FATAL, "script debug info is not enabled" );
	return NULL;
}

void Hunk_FreeDebugMem( void *ptr )
{
	Com_Error( ERR_FATAL, "script debug info is not enabled" );
}

HunkUser *Hunk_UserCreate( int maxSize, const char *name, bool fixed, bool tempMem, bool debugMem, int type )
{
	HunkUser *user;

	assertWithInt( !(maxSize % (4*1024)), maxSize );
	if ( debugMem )
	{
		user = (HunkUser *)VirtualAlloc( NULL, maxSize, ( maxSize > TOP_DOWN_THRESHOLD ? 0 : MEM_TOP_DOWN ) | MEM_RESERVE, PAGE_READWRITE );
		if ( !VirtualAlloc( user, offsetof( HunkUser, buf ), MEM_TOP_DOWN | MEM_COMMIT, PAGE_READWRITE ) )
		{
			Com_Printf( CON_CHANNEL_SYSTEM, "Z_VirtualCommit: failed to allocate %d bytes\n", offsetof( HunkUser, buf ) );
			Com_Error( ERR_FATAL, "Z_VirtualCommit: EXE_ERR_OUT_OF_MEMORY" );
		}
	}
	else
	{
		user = (HunkUser *)Z_VirtualReserve( maxSize );
		Z_VirtualCommitInternal( user, offsetof( HunkUser, buf ) );
	}
	user->end = (psize_int)user + maxSize;
	user->pos = ((psize_int)user->buf + 31) & ~31;
	assertWithInt( !(user->pos & 31), user->pos );
	user->committed = (user->pos + 4095) & ~4095;
	user->maxSize = maxSize;
	user->current = user;
	user->fixed = fixed;
	user->name = name;
	user->tempMem = tempMem;
	user->debugMem = debugMem;
	user->type = type;
	assert( !user->next );
	return user;
}

void *Hunk_UserAlloc( HunkUser *user, int size, int alignment )
{
	long result;
	HunkUser *current;
	HunkUser *newCurrent;

	assert( user );
	vassert( static_cast< uint >( size ) <= user->maxSize - offsetof( HunkUser, buf ), "%s", va( "size: %d, maxSize: %d", size, user->maxSize - offsetof( HunkUser, buf ) ) );
	assert( !(alignment & (alignment - 1)) );
	assert( alignment <= HUNK_MAX_ALIGNEMT );
	alignment--;
	current = user->current;
	for ( ;; )
	{
		int newPos;

		result = (current->pos + alignment) & ~alignment;
		newPos = result + size;
		if ( newPos <= current->end )
		{
			current->pos = newPos;
			break;
		}
		if ( user->fixed )
			Com_Error( ERR_FATAL, "Hunk_UserAlloc: out of memory" );
		newCurrent = Hunk_UserCreate( user->maxSize, user->name, false, user->tempMem, user->debugMem, user->type );
		user->current = newCurrent;
		current->next = newCurrent;
		current = newCurrent;
	}
	if ( current->pos > current->committed )
	{
		long range = ((current->pos + 4096) & ~4095) - current->committed;

		if ( user->debugMem )
			Z_VirtualCommitInternal( (void *)current->committed, range );
		else
			Z_VirtualCommitInternal( (void *)current->committed, range );
		current->committed += range;
	}
	return (void *)result;
}

void *Hunk_UserAllocAlign( HunkUser *user, int size )
{
	return Hunk_UserAlloc( user, size, 1 );
}

void *Hunk_UserAllocAlignStrict( HunkUser *user, int size )
{
	return Hunk_UserAlloc( user, size, 1 );
}

void Hunk_UserSetPos( HunkUser *user, void *pos )
{
	assert( user->fixed );
	assert( pos >= user->buf );
	assert( (psize_int)pos <= user->pos );
	user->pos = (psize_int)pos;
}

void Hunk_UserReset( HunkUser *user )
{
	psize_int pos;

	if ( user->next )
	{
		Hunk_UserDestroy( user->next );
		user->current = user;
		user->next = NULL;
	}
	pos = ((psize_int)user->buf + 4095) & ~4095;
	if ( pos != ((user->pos + 4095) & ~4095) )
	{
		assert( user->pos - pos > 0 );
		Z_VirtualDecommitInternal( (void *)pos, user->pos - pos );
	}
	user->pos = (psize_int)user->buf;
	user->committed = (user->pos + 4095) & ~4095;
	memset( user->buf, 0, 4096 - offsetof( HunkUser, buf ) );
}

void Hunk_UserDestroy( HunkUser *user )
{
	HunkUser *current;
	HunkUser *newCurrent;

	for ( current = user->next; current; current = newCurrent )
	{
		newCurrent = current->next;
		Z_VirtualFreeInternal( current );
	}
	Z_VirtualFreeInternal( user );
}

char *Hunk_CopyString( HunkUser *user, const char *in )
{
	char *out;

	out = (char *)Hunk_UserAlloc( user, I_strlen( in ) + 1, 1 );
	strcpy( out, in );
	return out;
}
