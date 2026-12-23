/*
===========================================================================
cod2map (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/

#ifndef __COM_MEMORY_H__
#define __COM_MEMORY_H__

enum
{
	TOP_DOWN_THRESHOLD = 0x20000
};

enum
{
	FILEDATA_AITYPE = 0,
	FILEDATA_ANIMSCRIPTS_TRAVERSE = 1,
	FILEDATA_XANIMLIST = 2,
	FILEDATA_XMODELSURFS = 3,
	FILEDATA_XMODELPARTS = 4,
	FILEDATA_XMODEL = 5,
	FILEDATA_XANIM = 6,
	FILEDATA_PHYSPRESET = 7,
	FILEDATA_PHYSCONSTRAINTS = 8
};

#ifdef __cplusplus
extern "C" {
#endif

void Z_FreeInternal( void *ptr );
void Z_VirtualFreeInternal( void *ptr );
void Z_VirtualDecommitInternal( void *ptr, int size );
void *Z_TryMallocInternal( int size );
void *Z_MallocInternal( int size );
void *Z_MallocGarbageInternal( int size );
void *Z_TryVirtualAllocInternal( int size, const char *name );
void *Z_VirtualAllocInternal( int size );
void *Z_VirtualReserve( int size );
void Z_VirtualCommitInternal( void *ptr, int size );
char *CopyStringInternal( const char *in );
void ReplaceStringInternal( char **str, const char *in );
void FreeStringInternal( const char *str );

void Com_InitHunkMemory( void );
void Com_FreeHunkMemory( void );
void *Hunk_FindDataForFile( int type, const char *name );
int Hunk_DataOnHunk( void *data );
const char *Hunk_SetDataForFile( int type, const char *name, void *data, void *( *alloc )( int size ) );
void Hunk_AddData( int type, void *data, void *( *alloc )( int size ) );
void Hunk_OverrideDataForFile( int type, const char *name, void *data );
int Hunk_SetMark( void );
void Hunk_ClearToMark( int mark );
int Hunk_SetMarkLow( void );
void Hunk_ClearToMarkLow( int mark );
void Hunk_Clear( void );
int Hunk_Used( void );
void *Hunk_AllocateTempMemoryHighInternal( int size );
void Hunk_ClearTempMemoryHigh( void );
void *Hunk_AllocateTempMemoryInternal( int size );
void Hunk_FreeTempMemory( void *buf );
void Hunk_ClearTempMemory( void );
void Hunk_CheckTempMemoryClear( void );
void Hunk_CheckTempMemoryHighClear( void );
int Hunk_HideTempMemory( void );
void Hunk_ShowTempMemory( int permanent );
int Hunk_HideTempMemoryHigh( void );
void Hunk_ShowTempMemoryHigh( int permanent );

#ifdef __cplusplus
}

void *Hunk_AllocInternal( int size );
void *Hunk_AllocAlignInternal( int size, int alignment );
void *Hunk_AllocLowInternal( int size );
void *Hunk_AllocLowAlignInternal( int size, int alignment );
#endif

enum
{
	TRACK_MISC_SWAP = 3
};

struct HunkUser
{
	HunkUser *current;
	HunkUser *next;
	int maxSize;
	int end;
	int pos;
	int committed;
	const char *name;
	bool fixed;
	bool tempMem;
	bool debugMem;
	int type;
	unsigned char buf[1];
};
HunkUser *Hunk_UserCreate( int maxSize, const char *name, bool fixed, bool tempMem, bool debugMem, int type );
void *Hunk_UserAlloc( HunkUser *user, int size, int alignment );
void *Hunk_UserAllocAlign( HunkUser *user, int size );
void *Hunk_UserAllocAlignStrict( HunkUser *user, int size );
void Hunk_UserSetPos( HunkUser *user, void *pos );
void Hunk_UserReset( HunkUser *user );
void Hunk_UserDestroy( HunkUser *user );
char *Hunk_CopyString( HunkUser *user, const char *in );
void Hunk_InitDebugMemory( void );
void *Hunk_AllocDebugMem( int size, const char *name );
void Hunk_FreeDebugMem( void *ptr );
enum XAssetType;

struct XAnimParts_s;
struct XModel;
struct Material;
struct GfxImage;
struct snd_alias_list_t;
struct SndCurve;
struct clipMap_t;
struct GfxWorld;
struct GfxLightDef;
struct Font_s;
struct MenuList;
struct menuDef_t;
struct LocalizeEntry;
struct WeaponDef;
struct SndDriverGlobals;
struct EffectTemplate;
struct FxImpactTable;
struct RawFile;

typedef union
{
	struct XAnimParts_s *parts;
	struct XModel *model;
	struct Material *material;
	struct GfxImage *image;
	struct snd_alias_list_t *sound;
	struct SndCurve *sndCurve;
	struct clipMap_t *clipMap;
	struct GfxWorld *world;
	struct GfxLightDef *lightDef;
	struct Font_s *font;
	struct MenuList *menuList;
	struct menuDef_t *menu;
	struct LocalizeEntry *localize;
	struct WeaponDef *weapon;
	struct SndDriverGlobals *sndDriverGlobals;
	struct EffectTemplate *fx;
	struct FxImpactTable *impactFx;
	struct RawFile *rawfile;
	void *data;
} XAssetHeader;

int DB_GetAllXAssetOfType( XAssetType type, XAssetHeader *assets, int maxCount );
void DB_EnumXAssets( XAssetType type, void ( *func )( XAssetHeader, void * ), void *inData, bool includeOverride );
#endif
