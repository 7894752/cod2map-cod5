#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <io.h>
#include <stdarg.h>
#include "q_shared.h"
#include "assertive.h"
#include "com_memory.h"
#include "dvar.h"
#include "file_system.h"
#include "../../third_party/minizip-0.15/unzip_layout.h"
#include "../qcommon/com_fileaccess.h"
#include "../qcommon/threads_interlock_pc.h"
#define MAX_OSPATH				256
#define MAX_ZPATH				256
#define MAX_FOUND_FILES			8192
#define FILE_LIST_HUNK_SIZE		0x20000
#define MAX_MAIN_FILE_HANDLES	49
#define MAX_STREAM_FILE_HANDLES	10
#define MAX_FILE_HANDLES		(1 + MAX_MAIN_FILE_HANDLES + MAX_STREAM_FILE_HANDLES + 1 + 1)
#define MAX_IWD_FILES			1024
#define MAXPRINTMSG				4096
#define PATH_SEP				'\\'
#define UNZ_OK					0

typedef struct unz_s *unzFile;

extern "C" {
unzFile unzOpen( const char *path );
unzFile unzReOpen( const char *path, unzFile file );
int unzClose( unzFile file );
int unzGetGlobalInfo( unzFile file, unz_global_info *pglobal_info );
int unzGoToFirstFile( unzFile file );
int unzGoToNextFile( unzFile file );
int unzGetCurrentFileInfo( unzFile file, unz_file_info *pfile_info, char *szFileName, unsigned long fileNameBufferSize,
	void *extraField, unsigned long extraFieldBufferSize, char *szComment, unsigned long commentBufferSize );
int unzGetCurrentFileInfoPosition( unzFile file, unsigned long *pos );
int unzSetCurrentFileInfoPosition( unzFile file, unsigned long pos );
int unzOpenCurrentFile( unzFile file );
int unzReadCurrentFile( unzFile file, void *buf, unsigned len );
int unzCloseCurrentFile( unzFile file );
long unztell( unzFile file );
}

void Sys_Mkdir( const char *path );
bool Sys_IsMainThread( void );
bool Sys_IsRenderThread( void );
const char *Sys_Cwd( void );
const char *Sys_DefaultCDPath( void );
const char *Sys_DefaultHomePath( void );
char **Sys_ListFiles( const char *directory, const char *extension, const char *filter, int *numfiles, int wantsubs );
void Sys_FreeFileList( char **list );
int Sys_DirectoryHasContents( const char *dir );
bool I_islower( int c );
char *I_strlwr( char *s );
bool Com_FilterPath( const char *filter, const char *name, int casesensitive );

#define FS_UNSET_FILE_LENGTH 6969

enum FsThread
{
	FS_THREAD_MAIN,
	FS_THREAD_STREAM,
	FS_THREAD_DATABASE,
	FS_THREAD_BACKEND,
	FS_THREAD_SERVER,
	FS_THREAD_COUNT,
	FS_THREAD_INVALID
};

enum FsListBehavior_e;

enum
{
	FS_LOOK_IN_MAIN = 1,
	FS_LOOK_IN_DEV = 2,
	FS_LOOK_IN_TEMP = 4,
	FS_LOOK_IN_RAW = 8,
	FS_LOOK_IN_RAWSHARED = 16,
	FS_LOOK_IN_DEVRAW = 32,
	FS_LOOK_IN_ALL = 63
};

struct fileInIwd_s
{
	unsigned long pos;
	char *name;
	fileInIwd_s *next;
};

struct pack_t
{
	char iwdFilename[MAX_OSPATH];
	char iwdBasename[MAX_OSPATH];
	char iwdGamename[MAX_OSPATH];
	unzFile handle;
	volatile unsigned int hasOpenFile;
	int numfiles;
	bool referenced;
	int hashSize;
	fileInIwd_s **hashTable;
	fileInIwd_s *buildBuffer;
};

struct directory_t
{
	char path[MAX_OSPATH];
	char gamedir[MAX_OSPATH];
};

struct searchpath_s
{
	searchpath_s *next;
	pack_t *iwd;
	directory_t *dir;
	int bLocalized;
	int ignore;
	int ignorePureCheck;
	int language;
};

union qfile_gus
{
	FILE *o;
	unzFile z;
};

struct qfile_us
{
	qfile_gus file;
	int unique;
};

struct fileHandleData_t
{
	qfile_us handleFiles;
	int handleSync;
	int fileSize;
	int zipFilePos;
	pack_t *zipFile;
	int streamed;
	char name[MAX_ZPATH];
};

int marker_com_files;
char fs_gamedir[MAX_OSPATH];
static const dvar_s *fs_debug;
static const dvar_s *fs_copyfiles;
static const dvar_s *fs_cdpath;
static const dvar_s *fs_basepath;
static const dvar_s *fs_basegame;
static const dvar_s *fs_useOldAssets;
const dvar_s *fs_gameDirVar;
static const dvar_s *fs_ignoreLocalized;
static const dvar_s *fs_homepath;
const dvar_s *fs_usedevdir;
static searchpath_s *fs_searchpaths = NULL;
static fileHandleData_t fsh[MAX_FILE_HANDLES];
static int fs_loadStack;
static int fs_iwdFileCount = 0;
int com_fileAccessed;
static const char *default_config;
static char lastValidBase[MAX_OSPATH];
static char lastValidGame[MAX_OSPATH];

extern "C" void FS_FreeFileList( const char **list, int allocTrackType );

static void FS_BuildOSPathForThread( const char *base, const char *game, const char *qpath, char ospath[], FsThread thread );
static int FS_FOpenFileWriteToDirForThread( const char *filename, const char *dir, FsThread thread );
static FsThread FS_GetCurrentThread( void );
static bool FS_IsBackupSubStr( const char *filenameSubStr );
static int FS_FOpenFileReadForThread( const char *filename, int *file, FsThread thread );
static void *FS_AllocMem( int bytes );
static void FS_FreeMem( void *buffer );
extern "C" int FS_ReadFile( const char *qpath, void **buffer );
extern "C" void FS_FreeFile( void *buffer );
static int FS_ReturnPath( const char *zname, char *zpath, int *depth );
static int FS_AddFileToList( HunkUser *user, const char *name, const char *list[], int nfiles );
extern "C" const char **FS_ListFiles( const char *path, const char *extension, FsListBehavior_e behavior, int *numfiles, int allocTrackType );
extern "C" const char **FS_ListFilteredFilesInLocation( const char *path, const char *extension, const char *filter, FsListBehavior_e behavior, int *numfiles, int lookInFlags, int allocTrackType );
extern "C" void FS_FreeFileList( const char **list, int allocTrackType );
static void FS_ShutdownSearchPaths( searchpath_s *p );
extern "C" const char **FS_ListFilesInLocation( const char *path, const char *extension, FsListBehavior_e behavior, int *numfiles, int location, int allocTrackType );

int FS_Initialized( void )
{
	return fs_searchpaths != NULL;
}

static void *FS_AllocMem( int bytes )
{
	return Hunk_AllocateTempMemoryInternal( bytes );
}

static void FS_FreeMem( void *buffer )
{
	Hunk_FreeTempMemory( buffer );
}

void FS_CheckFileSystemStarted( void )
{
	if ( !fs_searchpaths )
		Com_Error( ERR_FATAL, "Filesystem call made without initialization\n" );
}

int FS_LoadStack( void )
{
	return fs_loadStack;
}

int FS_UseSearchPath( const searchpath_s *pSearch )
{
	if ( pSearch->bLocalized && fs_ignoreLocalized->current.enabled )
		return 0;
	return 1;
}

int FS_LanguageHasAssets( int iLanguage )
{
	searchpath_s *pSearch;

	for ( pSearch = fs_searchpaths; pSearch; pSearch = pSearch->next )
	{
		if ( pSearch->bLocalized && pSearch->language == iLanguage )
			return 1;
	}
	return 0;
}

long FS_HashFileName( const char *fname, int hashSize )
{
	int i;
	long hash;
	int letter;

	hash = 0;
	i = 0;
	while ( fname[i] != '\0' )
	{
		letter = tolower( fname[i] );
		if ( letter == '.' )
			break;
		if ( letter == '\\' )
			letter = '/';
		hash += letter * (i + 119);
		i++;
	}
	hash = (hash ^ (hash >> 10) ^ (hash >> 20));
	hash &= (hashSize - 1);
	return hash;
}

static FsThread FS_GetCurrentThread( void )
{
	if ( Sys_IsMainThread() )
		return FS_THREAD_MAIN;
	return FS_THREAD_INVALID;
}

static int FS_HandleForFile( FsThread thread )
{
	int i;
	int first;
	int count;

	switch ( thread )
	{
	case FS_THREAD_MAIN:
		assert( Sys_IsMainThread() );
		first = 1;
		count = MAX_MAIN_FILE_HANDLES;
		break;
	case FS_THREAD_STREAM:
		first = 1 + MAX_MAIN_FILE_HANDLES;
		count = MAX_STREAM_FILE_HANDLES;
		break;
	case FS_THREAD_BACKEND:
		first = 1 + MAX_MAIN_FILE_HANDLES + MAX_STREAM_FILE_HANDLES + 1;
		count = 1;
		break;
	default:
		assertMsg( thread == FS_THREAD_DATABASE, "%i, %i", thread, FS_THREAD_DATABASE );
		assert( Sys_IsMainThread() );
		first = 1 + MAX_MAIN_FILE_HANDLES + MAX_STREAM_FILE_HANDLES;
		count = 1;
	}
	for ( i = 0; i < count; i++ )
	{
		if ( !fsh[first + i].handleFiles.file.o )
			return first + i;
	}
	if ( thread == FS_THREAD_MAIN )
	{
		for ( i = 1; i < MAX_FILE_HANDLES; i++ )
			Com_Printf( CON_CHANNEL_FILES, "FILE %2i: '%s' 0x%x\n", i, fsh[i].name, fsh[i].handleFiles.file.o );
		Com_Error( ERR_DROP, "FS_HandleForFile: none free" );
	}
	Com_PrintWarning( CON_CHANNEL_FILES, "FILE %2i: '%s' 0x%x\n", first, fsh[first].name, fsh[first].handleFiles.file.o );
	Com_PrintWarning( CON_CHANNEL_FILES, "FS_HandleForFile: none free (%d)\n", thread );
	return 0;
}

FILE *FS_FileForHandle( int f )
{
	assertWithInt( f > 0 && f < MAX_FILE_HANDLES, f );
	assert( !fsh[f].zipFile );
	assert( fsh[f].handleFiles.file.o );
	return fsh[f].handleFiles.file.o;
}

int FS_filelength( int f )
{
	FILE *h;
	unzFile z;
	assert( f );
	FS_CheckFileSystemStarted();
	if ( fsh[f].zipFile )
	{
		z = fsh[f].handleFiles.file.z;
		return z->cur_file_info.uncompressed_size;
	}
	else
	{
		h = FS_FileForHandle( f );
		return FileWrapper_GetFileSize( h );
	}
}

void FS_ReplaceSeparators( char *path )
{
	char *src;
	char *dst;
	bool wasSep;

	wasSep = false;
	for ( src = path, dst = path; *src; src++ )
	{
		if ( *src == '/' || *src == '\\' )
		{
			if ( !wasSep )
			{
				wasSep = true;
				*dst++ = PATH_SEP;
			}
		}
		else
		{
			wasSep = false;
			*dst++ = *src;
		}
	}
	*dst = 0;
}

static void FS_BuildOSPathForThread( const char *base, const char *game, const char *qpath, char ospath[], FsThread thread )
{
	int lenBase;
	int lenGame;
	int lenQpath;

	assert( base );
	assert( qpath );
	assert( ospath );
	if ( !game || !game[0] )
		game = fs_gamedir;
	lenBase = I_strlen( base );
	lenGame = I_strlen( game );
	lenQpath = I_strlen( qpath );
	if ( lenBase + 1 + lenGame + 1 + lenQpath >= MAX_OSPATH )
	{
		if ( thread )
		{
			*ospath = 0;
			return;
		}
		Com_Error( ERR_FATAL, "FS_BuildOSPath: os path length exceeded\n" );
	}
	memcpy( ospath, base, lenBase );
	ospath[lenBase] = '/';
	memcpy( ospath + lenBase + 1, game, lenGame );
	ospath[lenBase + 1 + lenGame] = '/';
	memcpy( ospath + lenBase + 1 + lenGame + 1, qpath, lenQpath + 1 );
	FS_ReplaceSeparators( ospath );
}

void FS_BuildOSPath( const char *base, const char *game, const char *qpath, char ospath[] )
{
	FS_BuildOSPathForThread( base, game, qpath, ospath, FS_THREAD_MAIN );
}

int FS_CreatePath( char *OSPath )
{
	char *ofs;

	if ( strstr( OSPath, "::" ) )
	{
		Com_PrintWarning( CON_CHANNEL_FILES, "WARNING: refusing to create relative path \"%s\"\n", OSPath );
		return 1;
	}
	for ( ofs = OSPath + 1; *ofs; ofs++ )
	{
		if ( *ofs == PATH_SEP )
		{
			*ofs = 0;
			Sys_Mkdir( OSPath );
			*ofs = PATH_SEP;
		}
	}
	return 0;
}

int FS_FileExists( const char *file )
{
	FILE *f;
	char testpath[MAX_OSPATH];

	FS_BuildOSPath( fs_homepath->current.string, fs_gamedir, file, testpath );
	f = fopen( testpath, "rb" );
	if ( f )
	{
		fclose( f );
		return 1;
	}
	return 0;
}

int FS_OSFPathExists( const char *ospath )
{
	FILE *f;

	f = fopen( ospath, "rb" );
	if ( f )
	{
		fclose( f );
		return 1;
	}
	return 0;
}

void FS_CopyFile( char *fromOSPath, char *toOSPath )
{
	FILE *f;
	int len;
	byte *buf;

	f = fopen( fromOSPath, "rb" );
	if ( !f )
		return;
	len = FileWrapper_GetFileSize( f );
	buf = (byte *)malloc( len );
	if ( fread( buf, 1, len, f ) != len )
		Com_Error( ERR_FATAL, "Short read in FS_CopyFile()\n" );
	fclose( f );
	if ( FS_CreatePath( toOSPath ) )
	{
		free( buf );
		return;
	}
	f = fopen( toOSPath, "wb" );
	if ( !f )
	{
		free( buf );
		return;
	}
	if ( fwrite( buf, 1, len, f ) != len )
		Com_Error( ERR_FATAL, "Short write in FS_CopyFile()\n" );
	fclose( f );
	free( buf );
}

void FS_Remove( const char *osPath )
{
	remove( osPath );
}

void FS_Rename( const char *from, const char *fromDir, const char *to, const char *toDir )
{
	char from_ospath[MAX_OSPATH];
	char to_ospath[MAX_OSPATH];

	FS_CheckFileSystemStarted();
	FS_BuildOSPath( fs_homepath->current.string, fromDir, from, from_ospath );
	FS_BuildOSPath( fs_homepath->current.string, toDir, to, to_ospath );
	if ( fs_debug->current.integer )
		Com_Printf( CON_CHANNEL_FILES, "FS_Rename: %s --> %s\n", from_ospath, to_ospath );
	if ( rename( from_ospath, to_ospath ) )
	{
		FS_Remove( to_ospath );
		if ( rename( from_ospath, to_ospath ) )
		{
			FS_CopyFile( from_ospath, to_ospath );
			FS_Remove( from_ospath );
		}
	}
}

void FS_FCloseFile( int h )
{
	FILE *f;

	FS_CheckFileSystemStarted();
	assert( !fsh[h].streamed );
	if ( fsh[h].zipFile )
	{
		unzCloseCurrentFile( fsh[h].handleFiles.file.z );
		if ( fsh[h].handleFiles.unique )
			unzClose( fsh[h].handleFiles.file.z );
		else
		{
			assert( fsh[h].zipFile->hasOpenFile );
			fsh[h].zipFile->hasOpenFile = 0;
		}
		Com_Memset( &fsh[h], 0, sizeof( fsh[h] ) );
	}
	else
	{
		if ( h )
		{
			f = FS_FileForHandle( h );
			fclose( f );
		}
		Com_Memset( &fsh[h], 0, sizeof( fsh[h] ) );
	}
}

void FS_FCloseLogFile( int h )
{
	FS_FCloseFile( h );
}

static int FS_GetHandleAndOpenFile( const char *filename, const char *ospath, FsThread thread )
{
	FILE *fp;
	int f;

	fp = fopen( ospath, "wb" );
	if ( !fp )
		return 0;
	f = FS_HandleForFile( thread );
	fsh[f].zipFile = NULL;
	fsh[f].handleFiles.file.o = fp;
	I_strncpyz( fsh[f].name, filename, sizeof( fsh[f].name ) );
	fsh[f].handleSync = 0;
	return f;
}

static int FS_FOpenFileWriteToDirForThread( const char *filename, const char *dir, FsThread thread )
{
	char ospath[MAX_OSPATH];

	FS_CheckFileSystemStarted();
	FS_BuildOSPath( fs_homepath->current.string, dir, filename, ospath );
	if ( fs_debug->current.integer )
		Com_Printf( CON_CHANNEL_FILES, "FS_FOpenFileWriteToDirForThread: %s\n", ospath );
	if ( FS_CreatePath( ospath ) )
		return 0;
	return FS_GetHandleAndOpenFile( filename, ospath, thread );
}

int FS_FOpenFileWriteToDir( const char *filename, const char *dir )
{
	return FS_FOpenFileWriteToDirForThread( filename, dir, FS_THREAD_MAIN );
}

int FS_FOpenFileWrite( const char *filename )
{
	return FS_FOpenFileWriteToDirForThread( filename, fs_gamedir, FS_THREAD_MAIN );
}

int FS_FOpenFileWriteCurrentThread( const char *filename )
{
	FsThread thread;
	thread = FS_GetCurrentThread();
	if ( thread == FS_THREAD_INVALID )
	{
		Com_PrintError( CON_CHANNEL_ERROR, "FS_FOpenFileWriteCurrentThread for an unknown thread\n" );
		return 0;
	}
	return FS_FOpenFileWriteToDirForThread( filename, fs_gamedir, thread );
}

int FS_FOpenTextFileWrite( const char *filename )
{
	char ospath[MAX_OSPATH];
	int h = 0;
	FILE *f;

	FS_CheckFileSystemStarted();
	h = FS_HandleForFile( FS_THREAD_MAIN );
	fsh[h].zipFile = NULL;
	FS_BuildOSPath( fs_homepath->current.string, fs_gamedir, filename, ospath );
	if ( fs_debug->current.integer )
		Com_Printf( CON_CHANNEL_FILES, "FS_FOpenFileWrite: %s\n", ospath );
	if ( FS_CreatePath( ospath ) )
		return 0;
	f = fopen( ospath, "w+t" );
	fsh[h].handleFiles.file.o = f;
	I_strncpyz( fsh[h].name, filename, sizeof( fsh[h].name ) );
	fsh[h].handleSync = 0;
	if ( !fsh[h].handleFiles.file.o )
		h = 0;
	return h;
}

int FS_FOpenFileAppend( const char *filename )
{
	char ospath[MAX_OSPATH];
	int h;
	FILE *f;

	assert( Sys_IsMainThread() || Sys_IsRenderThread() );
	h = 0;
	FS_CheckFileSystemStarted();
	h = FS_HandleForFile( Sys_IsMainThread() ? FS_THREAD_MAIN : FS_THREAD_BACKEND );
	fsh[h].zipFile = NULL;
	I_strncpyz( fsh[h].name, filename, sizeof( fsh[h].name ) );
	FS_BuildOSPath( fs_homepath->current.string, fs_gamedir, filename, ospath );
	if ( fs_debug->current.integer )
		Com_Printf( CON_CHANNEL_FILES, "FS_FOpenFileAppend: %s\n", ospath );
	if ( FS_CreatePath( ospath ) )
		return 0;
	f = fopen( ospath, "at" );
	fsh[h].handleFiles.file.o = f;
	fsh[h].handleSync = 0;
	if ( !fsh[h].handleFiles.file.o )
		h = 0;
	return h;
}

int FS_FilenameCompare( const char *s1, const char *s2 )
{
	int c1;
	int c2;

	do
	{
		c1 = *s1++;
		c2 = *s2++;
		if ( I_islower( c1 ) )
			c1 -= ('a' - 'A');
		if ( I_islower( c2 ) )
			c2 -= ('a' - 'A');
		if ( c1 == '\\' || c1 == ':' )
			c1 = '/';
		if ( c2 == '\\' || c2 == ':' )
			c2 = '/';
		if ( c1 != c2 )
			return -1;
	} while ( c1 );
	return 0;
}

int FS_FileCompare( const char *s1, const char *s2 )
{
	FILE *f1, *f2;
	size_t len1, len2, pos;
	byte *b1, *b2, *p1, *p2;

	f1 = fopen( s1, "rb" );
	if ( !f1 )
		Com_Error( ERR_FATAL, "FS_FileCompare: %s does not exist\n", s1 );
	f2 = fopen( s2, "rb" );
	if ( !f2 )
	{
		fclose( f1 );
		return 0;
	}
	len1 = FileWrapper_GetFileSize( f1 );
	len2 = FileWrapper_GetFileSize( f2 );
	if ( len1 != len2 )
	{
		fclose( f1 );
		fclose( f2 );
		return 0;
	}
	b1 = (byte *)Z_MallocInternal( len1 );
	if ( fread( b1, 1, len1, f1 ) != len1 )
		Com_Error( ERR_FATAL, "Short read in FS_FileCompare()\n" );
	fclose( f1 );
	b2 = (byte *)Z_MallocInternal( len2 );
	if ( fread( b2, 1, len2, f2 ) != len2 )
		Com_Error( ERR_FATAL, "Short read in FS_FileCompare()\n" );
	fclose( f2 );
	p1 = b1;
	p2 = b2;
	for ( pos = 0; pos < len1; pos++, p1++, p2++ )
	{
		if ( *p1 != *p2 )
		{
			free( b1 );
			free( b2 );
			return 0;
		}
	}
	free( b1 );
	free( b2 );
	return 1;
}

const char *FS_ShiftedStrStr( const char *string, const char *substring, int shift )
{
	char buf[MAX_OSPATH];
	int i;

	for ( i = 0; substring[i]; i++ )
		buf[i] = substring[i] + shift;
	buf[i] = '\0';
	return strstr( string, buf );
}

static bool FS_IsBackupSubStr( const char *filenameSubStr )
{
	if ( filenameSubStr[0] == '.' && filenameSubStr[1] == '.' )
		return true;
	if ( filenameSubStr[0] == ':' && filenameSubStr[1] == ':' )
		return true;
	return false;
}

static bool FS_SanitizeFilename( const char *filename, char sanitizedName[], int sanitizedNameSize )
{
	int srcIndex;
	int dstIndex;

	assert( filename );
	assert( sanitizedName );
	assertWithInt( sanitizedNameSize > 0, sanitizedNameSize );
	srcIndex = 0;
	while ( FS_IsSeparator( filename[srcIndex] ) )
		srcIndex++;
	dstIndex = 0;
	for ( ; filename[srcIndex]; srcIndex++ )
	{
		if ( FS_IsBackupSubStr( &filename[srcIndex] ) )
			return false;
		if ( filename[srcIndex] == '.' && (!filename[srcIndex + 1] || FS_IsSeparator( filename[srcIndex + 1] )) )
			continue;
		if ( dstIndex + 1 >= sanitizedNameSize )
		{
			vassert( dstIndex + 1 < sanitizedNameSize, "%s", va( "%i + 1 > %i", dstIndex, sanitizedNameSize ) );
			return false;
		}
		if ( !FS_IsSeparator( filename[srcIndex] ) )
			sanitizedName[dstIndex] = filename[srcIndex];
		else
		{
			sanitizedName[dstIndex] = '/';
			while ( FS_IsSeparator( filename[srcIndex + 1] ) )
				srcIndex++;
		}
		dstIndex++;
	}
	sanityCheckMsg( dstIndex <= srcIndex, "%i, %i", dstIndex, srcIndex );
	sanitizedName[dstIndex] = '\0';
	return true;
}

static bool FS_FilesAreLoadedGlobally( const char *filename )
{
	const char *extensions[8];
	int filenameLen;
	int extensionNum;

	extensions[0] = ".hlsl";
	extensions[1] = ".txt";
	extensions[2] = ".cfg";
	extensions[3] = ".levelshots";
	extensions[4] = ".menu";
	extensions[5] = ".arena";
	extensions[6] = ".str";
	extensions[7] = "";
	filenameLen = I_strlen( filename );
	extensionNum = 0;
	while ( *extensions[extensionNum] )
	{
		if ( !I_stricmp( filename + filenameLen - strlen( extensions[extensionNum] ), extensions[extensionNum] ) )
			return true;
		extensionNum++;
	}
	return false;
}

static int FS_FOpenFileReadForThread( const char *filename, int *file, FsThread thread )
{
	searchpath_s *search;
	directory_t *dir;
	pack_t *iwd;
	char sanitizedName[MAX_OSPATH];
	fileInIwd_s *iwdFile;
	long hash;
	FILE *filetemp;
	file_in_zip_read_info_s *ziptemp;
	unz_s *zfi;
	char netpath[MAX_OSPATH];

	hash = 0;
	assert( filename );
	FS_CheckFileSystemStarted();
	if ( !FS_SanitizeFilename( filename, sanitizedName, sizeof( sanitizedName ) ) )
	{
		if ( file )
			*file = 0;
		return -1;
	}
	if ( !file )
	{
		for ( search = fs_searchpaths; search; search = search->next )
		{
			if ( !FS_UseSearchPath( search ) )
				continue;
			if ( search->iwd )
				hash = FS_HashFileName( sanitizedName, search->iwd->hashSize );
			if ( search->iwd && search->iwd->hashTable[hash] )
			{
				iwd = search->iwd;
				iwdFile = iwd->hashTable[hash];
				do
				{
					if ( !FS_FilenameCompare( iwdFile->name, sanitizedName ) )
						return 1;
					iwdFile = iwdFile->next;
				} while ( iwdFile );
			}
			else if ( search->dir )
			{
				dir = search->dir;
				FS_BuildOSPathForThread( dir->path, dir->gamedir, sanitizedName, netpath, thread );
				if ( !_access( netpath, 0 ) )
					return 1;
			}
		}
		return -1;
	}
	*file = FS_HandleForFile( thread );
	if ( !*file )
		return -1;
	for ( search = fs_searchpaths; search; search = search->next )
	{
		if ( !FS_UseSearchPath( search ) )
			continue;
		iwd = search->iwd;
		if ( iwd )
			hash = FS_HashFileName( sanitizedName, iwd->hashSize );
		if ( iwd && iwd->hashTable[hash] )
		{
			iwdFile = iwd->hashTable[hash];
			do
			{
				if ( !FS_FilenameCompare( iwdFile->name, sanitizedName ) )
				{
					if ( !iwd->referenced && !FS_FilesAreLoadedGlobally( sanitizedName ) )
						iwd->referenced = true;
					if ( Sys_InterlockedCompareExchange( (volatile long *)&iwd->hasOpenFile, 1, 0 ) == 1 )
					{
						fsh[*file].handleFiles.unique = 1;
						fsh[*file].handleFiles.file.z = unzReOpen( iwd->iwdFilename, iwd->handle );
						if ( !fsh[*file].handleFiles.file.z )
						{
							if ( thread )
							{
								FS_FCloseFile( *file );
								*file = 0;
								return -1;
							}
							Com_Error( ERR_FATAL, "Couldn't reopen %s", iwd->iwdFilename );
						}
					}
					else
					{
						fsh[*file].handleFiles.unique = 0;
						fsh[*file].handleFiles.file.z = iwd->handle;
					}
					I_strncpyz( fsh[*file].name, sanitizedName, sizeof( fsh[*file].name ) );
					fsh[*file].zipFile = iwd;
					zfi = fsh[*file].handleFiles.file.z;
					filetemp = zfi->file;
					ziptemp = zfi->pfile_in_zip_read;
					unzSetCurrentFileInfoPosition( iwd->handle, iwdFile->pos );
					Com_Memcpy( zfi, iwd->handle, sizeof( unz_s ) );
					zfi->file = filetemp;
					zfi->pfile_in_zip_read = ziptemp;
					unzOpenCurrentFile( fsh[*file].handleFiles.file.z );
					fsh[*file].zipFilePos = iwdFile->pos;
					if ( fs_debug->current.integer && !thread )
						Com_Printf( CON_CHANNEL_FILES, "FS_FOpenFileRead: %s (found in '%s')\n", sanitizedName, iwd->iwdFilename );
					return zfi->cur_file_info.uncompressed_size;
				}
				iwdFile = iwdFile->next;
			} while ( iwdFile );
		}
		else if ( search->dir )
		{
			dir = search->dir;
			FS_BuildOSPathForThread( dir->path, dir->gamedir, sanitizedName, netpath, thread );
			fsh[*file].handleFiles.file.o = fopen( netpath, "rb" );
			if ( !fsh[*file].handleFiles.file.o )
				continue;
			I_strncpyz( fsh[*file].name, sanitizedName, sizeof( fsh[*file].name ) );
			fsh[*file].zipFile = NULL;
			if ( fs_debug->current.integer && !thread )
				Com_Printf( CON_CHANNEL_FILES, "FS_FOpenFileRead: %s (found in '%s/%s')\n", sanitizedName, dir->path, dir->gamedir );
			if ( fs_copyfiles->current.enabled && !I_stricmp( dir->path, fs_cdpath->current.string ) )
			{
				char copypath[MAX_OSPATH];

				FS_BuildOSPathForThread( fs_basepath->current.string, dir->gamedir, sanitizedName, copypath, thread );
				FS_CopyFile( netpath, copypath );
			}
			return FS_filelength( *file );
		}
	}
	if ( fs_debug->current.integer && !thread )
		Com_Printf( CON_CHANNEL_FILES, "Can't find %s\n", filename );
	*file = 0;
	return -1;
}

int FS_FOpenFileReadStream( const char *filename, int *file )
{
	return FS_FOpenFileReadForThread( filename, file, FS_THREAD_STREAM );
}

int FS_FOpenFileReadDatabase( const char *filename, int *file )
{
	return FS_FOpenFileReadForThread( filename, file, FS_THREAD_DATABASE );
}

int FS_FOpenFileRead( const char *filename, int *file )
{
	com_fileAccessed = 1;
	return FS_FOpenFileReadForThread( filename, file, FS_THREAD_MAIN );
}

int FS_FOpenFileReadCurrentThread( const char *filename, int *file )
{
	FsThread thread;
	thread = FS_GetCurrentThread();
	if ( thread == FS_THREAD_INVALID )
	{
		Com_PrintError( CON_CHANNEL_ERROR, "FS_FOpenFileReadCurrentThread for an unknown thread\n" );
		if ( file )
			*file = 0;
		return -1;
	}
	return FS_FOpenFileReadForThread( filename, file, thread );
}

int FS_TouchFile( const char *name )
{
	return FS_FOpenFileRead( name, NULL ) != -1;
}

const char *FS_ShortOSFilePath( const char *filename )
{
	searchpath_s *search;
	FILE *file;
	char ospath[MAX_OSPATH];

	for ( search = fs_searchpaths; search; search = search->next )
	{
		if ( !FS_UseSearchPath( search ) )
			continue;
		if ( search->dir )
		{
			directory_t *dir;
			dir = search->dir;
			FS_BuildOSPath( dir->path, dir->gamedir, filename, ospath );
			file = fopen( ospath, "rb" );
			if ( !file )
				continue;
			fclose( file );
			return va( "%s/%s", dir->gamedir, filename );
		}
	}
	return NULL;
}

int FS_Delete( const char *filename )
{
	char ospath[MAX_OSPATH];

	FS_CheckFileSystemStarted();
	assert( filename );
	if ( !filename[0] )
		return 0;
	FS_BuildOSPath( fs_homepath->current.string, fs_gamedir, filename, ospath );
	if ( remove( ospath ) != -1 )
		return 1;
	return 0;
}

int FS_DeleteInDir( const char *filename, const char *dir )
{
	char ospath[MAX_OSPATH];

	FS_CheckFileSystemStarted();
	assert( filename );
	if ( !filename[0] )
		return 0;
	FS_BuildOSPath( fs_homepath->current.string, dir, filename, ospath );
	if ( remove( ospath ) != -1 )
		return 1;
	return 0;
}

int FS_MakeReadOnly( const char *filename, int readOnly )
{
	char ospath[MAX_OSPATH];
	DWORD attributes;
	DWORD newAttributes;

	FS_CheckFileSystemStarted();
	assert( filename && filename[0] );
	FS_BuildOSPath( fs_homepath->current.string, fs_gamedir, filename, ospath );
	attributes = GetFileAttributesA( ospath );
	newAttributes = !readOnly ? (attributes & ~FILE_ATTRIBUTE_READONLY) : (attributes | FILE_ATTRIBUTE_READONLY);
	if ( newAttributes == attributes )
		return 0;
	SetFileAttributesA( ospath, newAttributes );
	return 1;
}

int FS_Read( void *buffer, int len, int f )
{
	int block;
	int remaining;
	int read;
	byte *buf;
	int tries;
	FILE *file;

	FS_CheckFileSystemStarted();
	if ( !f )
		return 0;
	if ( fsh[f].zipFile )
	{
		read = unzReadCurrentFile( fsh[f].handleFiles.file.z, buffer, len );
		return read;
	}
	file = FS_FileForHandle( f );
	buf = (byte *)buffer;
	remaining = len;
	tries = 0;
	while ( remaining )
	{
		block = remaining;
		read = fread( buf, 1, block, file );
		if ( read == 0 )
		{
			if ( !tries )
				tries = 1;
			else
				return len - remaining;
		}
		else if ( read == -1 )
		{
			if ( f >= 1 + MAX_MAIN_FILE_HANDLES && f < 1 + MAX_MAIN_FILE_HANDLES + MAX_STREAM_FILE_HANDLES )
				return -1;
			Com_Error( ERR_FATAL, "FS_Read: -1 bytes read" );
		}
		remaining -= read;
		buf += read;
	}
	return len;
}

int FS_Write( const void *buffer, int len, int h )
{
	int block;
	int remaining;
	int written;
	byte *buf;
	int tries;
	FILE *f;

	FS_CheckFileSystemStarted();
	if ( !h )
		return 0;
	f = FS_FileForHandle( h );
	buf = (byte *)buffer;
	remaining = len;
	tries = 0;
	while ( remaining )
	{
		block = remaining;
		written = fwrite( buf, 1, block, f );
		if ( written == 0 )
		{
			if ( tries )
				return 0;
			tries = 1;
		}
		if ( written == -1 )
			return 0;
		remaining -= written;
		buf += written;
	}
	if ( fsh[h].handleSync )
		fflush( f );
	return len;
}

int FS_WriteLog( const void *buffer, int len, int h )
{
	return FS_Write( buffer, len, h );
}

void FS_Printf( int h, const char *fmt, ... )
{
	va_list argptr;
	char msg[MAXPRINTMSG];

	va_start( argptr, fmt );
	_vsnprintf( msg, sizeof( msg ), fmt, argptr );
	va_end( argptr );
	FS_Write( msg, I_strlen( msg ), h );
}

int FS_Seek( int f, long offset, int origin )
{
	int iZipPos;
	int iZipOffset;

	FS_CheckFileSystemStarted();
	assert( !fsh[f].streamed );
	if ( fsh[f].zipFile )
	{
		if ( !offset && origin == FS_SEEK_SET )
		{
			unzSetCurrentFileInfoPosition( fsh[f].handleFiles.file.z, fsh[f].zipFilePos );
			return unzOpenCurrentFile( fsh[f].handleFiles.file.z );
		}
		else if ( !offset && origin == FS_SEEK_CUR )
		{
			return 0;
		}
		else
		{
			int read;
			iZipPos = unztell( fsh[f].handleFiles.file.z );

			if ( origin == FS_SEEK_CUR )
			{
				assert( offset != 0 );
				if ( offset < 0 )
				{
					unzSetCurrentFileInfoPosition( fsh[f].handleFiles.file.z, fsh[f].zipFilePos );
					unzOpenCurrentFile( fsh[f].handleFiles.file.z );
					iZipOffset = iZipPos + offset;
				}
				else
				{
					iZipOffset = offset;
				}
			}
			else if ( origin == FS_SEEK_END )
			{
				if ( offset + FS_filelength( f ) < iZipPos )
				{
					unzSetCurrentFileInfoPosition( fsh[f].handleFiles.file.z, fsh[f].zipFilePos );
					unzOpenCurrentFile( fsh[f].handleFiles.file.z );
					iZipOffset = offset + FS_filelength( f );
				}
				else
				{
					iZipOffset = offset + FS_filelength( f ) - iZipPos;
				}
			}
			else if ( origin == FS_SEEK_SET )
			{
				if ( offset < iZipPos )
				{
					unzSetCurrentFileInfoPosition( fsh[f].handleFiles.file.z, fsh[f].zipFilePos );
					unzOpenCurrentFile( fsh[f].handleFiles.file.z );
					iZipOffset = offset;
				}
				else
				{
					iZipOffset = offset - iZipPos;
				}
			}

			else
			{
				assertFail( va( "Bad origin %i in FS_Seek", origin ) );
				return -1;
			}
			read = unzReadCurrentFile( fsh[f].handleFiles.file.z, NULL, iZipOffset );
			if ( !read )
				return -1;
			return 0;
		}
	}
	else
	{
		FILE *file;
		file = FS_FileForHandle( f );
		return FileWrapper_Seek( file, offset, origin );
	}
}

extern "C" int FS_ReadFile( const char *qpath, void **buffer )
{
	int h;
	byte *buf;
	int len;

	FS_CheckFileSystemStarted();
	if ( !qpath || !qpath[0] )
		Com_Error( ERR_FATAL, "FS_ReadFile with empty name\n" );
	buf = NULL;
	len = FS_FOpenFileRead( qpath, &h );
	if ( !h )
	{
		if ( buffer )
			*buffer = NULL;
		return -1;
	}
	if ( !buffer )
	{
		FS_FCloseFile( h );
		return len;
	}
	fs_loadStack++;
	buf = (byte *)FS_AllocMem( len + 1 );
	*buffer = buf;
	FS_Read( buf, len, h );
	buf[len] = 0;
	FS_FCloseFile( h );
	return len;
}

void FS_ResetFiles( void )
{
	fs_loadStack = 0;
}

extern "C" void FS_FreeFile( void *buffer )
{
	FS_CheckFileSystemStarted();
	assert( buffer );
	fs_loadStack--;
	FS_FreeMem( buffer );
}

int FS_WriteFileToDir( const char *filename, const char *dir, const void *buffer, int size )
{
	int f;
	int actualSize;

	FS_CheckFileSystemStarted();
	assert( filename );
	assert( buffer );
	f = FS_FOpenFileWriteToDir( filename, dir );
	if ( !f )
	{
		Com_Printf( CON_CHANNEL_FILES, "Failed to open %s\n", filename );
		return 0;
	}
	actualSize = FS_Write( buffer, size, f );
	FS_FCloseFile( f );
	if ( actualSize == size )
		return 1;
	FS_Delete( filename );
	return 0;
}

int FS_WriteFile( const char *filename, const void *buffer, int size )
{
	int f;
	int actualSize;

	FS_CheckFileSystemStarted();
	assert( filename );
	assert( buffer );
	f = FS_FOpenFileWrite( filename );
	if ( !f )
	{
		Com_Printf( CON_CHANNEL_FILES, "Failed to open %s\n", filename );
		return 0;
	}
	actualSize = FS_Write( buffer, size, f );
	FS_FCloseFile( f );
	if ( actualSize == size )
		return 1;
	FS_Delete( filename );
	return 0;
}

int FS_GetFileOsPath( const char *filename, char *ospath )
{
	searchpath_s *search;
	directory_t *dir;
	FILE *fp;
	char sanitizedName[MAX_OSPATH];

	assert( filename );
	assert( ospath );
	if ( !FS_SanitizeFilename( filename, sanitizedName, sizeof( sanitizedName ) ) )
		return -1;
	for ( search = fs_searchpaths; search; search = search->next )
	{
		if ( !FS_UseSearchPath( search ) )
			continue;
		if ( search->iwd )
			continue;
		dir = search->dir;
		FS_BuildOSPathForThread( dir->path, dir->gamedir, sanitizedName, ospath, FS_THREAD_MAIN );
		fp = fopen( ospath, "rb" );
		if ( !fp )
			continue;
		fclose( fp );
		return 0;
	}
	return -1;
}

int FS_OpenFileOverwrite( const char *qpath )
{
	char ospath[MAX_OSPATH];
	DWORD oldAttributes;
	DWORD newAttributes;

	FS_CheckFileSystemStarted();
	assert( qpath );
	if ( FS_GetFileOsPath( qpath, ospath ) < 0 )
	{
		Com_Error( ERR_DROP, "FS_FOpenFileOverWrite: Failed to open %s for writing.  It either does not exist or is in a iwd file.", qpath );
	}
	if ( fs_debug->current.integer )
		Com_Printf( CON_CHANNEL_FILES, "FS_FOpenFileOverWrite: %s\n", ospath );
	oldAttributes = GetFileAttributesA( ospath );
	newAttributes = oldAttributes & ~FILE_ATTRIBUTE_READONLY;
	if ( newAttributes != oldAttributes )
		SetFileAttributesA( ospath, newAttributes );
	return FS_GetHandleAndOpenFile( qpath, ospath, FS_THREAD_MAIN );
}

static pack_t *FS_LoadZipFile( char *zipfile, const char *basename )
{
	fileInIwd_s *buildBuffer;
	pack_t *iwd;
	unzFile uf;
	int err;
	unz_global_info gi;
	char filename_inzip[MAX_ZPATH];
	unz_file_info file_info;
	unsigned int i;
	unsigned int len;
	long hash;
	int fs_numHeaderLongs;
	int *fs_headerLongs;
	char *namePtr;

	fs_numHeaderLongs = 0;
	uf = unzOpen( zipfile );
	err = unzGetGlobalInfo( uf, &gi );
	if ( err != UNZ_OK )
		return NULL;
	fs_iwdFileCount += gi.number_entry;
	len = 0;
	unzGoToFirstFile( uf );
	for ( i = 0; i < gi.number_entry; i++ )
	{
		err = unzGetCurrentFileInfo( uf, &file_info, filename_inzip, sizeof( filename_inzip ), NULL, 0, NULL, 0 );
		if ( err != UNZ_OK )
			break;
		len += I_strlen( filename_inzip ) + 1;
		unzGoToNextFile( uf );
	}
	buildBuffer = (fileInIwd_s *)Z_MallocInternal( ( gi.number_entry * sizeof( fileInIwd_s ) ) + len );
	namePtr = ((char *)buildBuffer) + gi.number_entry * sizeof( fileInIwd_s );
	fs_headerLongs = (int *)Z_MallocInternal( gi.number_entry * sizeof( int ) );
	for ( i = 1; i <= MAX_IWD_FILES; i <<= 1 )
	{
		if ( i > gi.number_entry )
			break;
	}
	iwd = (pack_t *)Z_MallocInternal( sizeof( pack_t ) + i * sizeof( fileInIwd_s * ) );
	iwd->hashSize = i;
	iwd->hashTable = (fileInIwd_s **)( ((char *)iwd) + sizeof( pack_t ) );
	for ( i = 0; i < iwd->hashSize; i++ )
		iwd->hashTable[i] = NULL;
	I_strncpyz( iwd->iwdFilename, zipfile, sizeof( iwd->iwdFilename ) );
	I_strncpyz( iwd->iwdBasename, basename, sizeof( iwd->iwdBasename ) );
	if ( strlen( iwd->iwdBasename ) > 4 && !I_stricmp( iwd->iwdBasename + strlen( iwd->iwdBasename ) - 4, ".iwd" ) )
		iwd->iwdBasename[strlen( iwd->iwdBasename ) - 4] = 0;
	iwd->handle = uf;
	iwd->numfiles = gi.number_entry;
	iwd->hasOpenFile = 0;
	unzGoToFirstFile( uf );
	for ( i = 0; i < gi.number_entry; i++ )
	{
		err = unzGetCurrentFileInfo( uf, &file_info, filename_inzip, sizeof( filename_inzip ), NULL, 0, NULL, 0 );
		if ( err != UNZ_OK )
			break;
		if ( file_info.uncompressed_size > 0 )
			fs_headerLongs[fs_numHeaderLongs++] = LittleLong_Util( file_info.crc );
		I_strlwr( filename_inzip );
		hash = FS_HashFileName( filename_inzip, iwd->hashSize );
		buildBuffer[i].name = namePtr;
		strcpy( buildBuffer[i].name, filename_inzip );
		namePtr += strlen( filename_inzip ) + 1;
		unzGetCurrentFileInfoPosition( uf, &buildBuffer[i].pos );
		buildBuffer[i].next = iwd->hashTable[hash];
		iwd->hashTable[hash] = &buildBuffer[i];
		unzGoToNextFile( uf );
	}
	Z_FreeInternal( fs_headerLongs );
	iwd->buildBuffer = buildBuffer;
	return iwd;
}

static int FS_ReturnPath( const char *zname, char *zpath, int *depth )
{
	int len;
	int at;
	int newdep;

	newdep = 0;
	zpath[0] = 0;
	len = 0;
	at = 0;
	while ( zname[at] != 0 )
	{
		if ( zname[at] == '/' || zname[at] == '\\' )
		{
			len = at;
			newdep++;
		}
		at++;
	}
	strcpy( zpath, zname );
	zpath[len] = 0;
	if ( len + 1 == at )
		newdep--;
	*depth = newdep;
	return len;
}

static int FS_AddFileToList( HunkUser *user, const char *name, const char *list[], int nfiles )
{
	int i;

	if ( nfiles == MAX_FOUND_FILES - 1 )
		return nfiles;
	for ( i = 0; i < nfiles; i++ )
	{
		if ( !I_stricmp( name, list[i] ) )
			return nfiles;
	}
	list[nfiles] = Hunk_CopyString( user, name );
	nfiles++;
	return nfiles;
}

const char **FS_ListFilteredFiles( searchpath_s *searchPath, const char *path, const char *extension, const char *filter, FsListBehavior_e behavior, int *numfiles, int allocTrackType )
{
	int nfiles;
	const char **list;
	searchpath_s *search;
	int i;
	int pathLength;
	int extensionLength;
	int length;
	int pathDepth;
	int temp;
	pack_t *iwd;
	fileInIwd_s *buildBuffer;
	char zpath[MAX_ZPATH];
	char sanitizedPath[MAX_OSPATH];
	bool isDirSearch;

	FS_CheckFileSystemStarted();
	if ( !path )
	{
		*numfiles = 0;
		return NULL;
	}
	if ( !extension )
		extension = "";
	if ( !FS_SanitizeFilename( path, sanitizedPath, sizeof( sanitizedPath ) ) )
	{
		*numfiles = 0;
		return NULL;
	}
	isDirSearch = I_stricmp( extension, "/" ) == 0;
	pathLength = I_strlen( sanitizedPath );
	if ( pathLength && (sanitizedPath[pathLength - 1] == '\\' || sanitizedPath[pathLength - 1] == '/') )
		pathLength--;
	extensionLength = I_strlen( extension );
	nfiles = 0;
	FS_ReturnPath( sanitizedPath, zpath, &pathDepth );
	if ( sanitizedPath[0] )
		pathDepth++;
	HunkUser *user = Hunk_UserCreate( FILE_LIST_HUNK_SIZE, "FS_ListFilteredFiles", false, false, false, TRACK_MISC_SWAP );
	list = (const char **)Hunk_UserAlloc( user, (MAX_FOUND_FILES + 1) * sizeof( *list ), sizeof( *list ) );
	*list++ = (const char *)user;
	for ( search = searchPath; search; search = search->next )
	{
		if ( !FS_UseSearchPath( search ) )
			continue;
		if ( search->iwd )
		{
			iwd = search->iwd;
			buildBuffer = iwd->buildBuffer;
			for ( i = 0; i < iwd->numfiles; i++ )
			{
				char *name;
				int zpathLen;
				int depth;

				name = buildBuffer[i].name;
				if ( filter )
				{
					if ( !Com_FilterPath( filter, name, 0 ) )
						continue;
					nfiles = FS_AddFileToList( user, name, list, nfiles );
				}
				else
				{
					zpathLen = FS_ReturnPath( name, zpath, &depth );
					if ( depth != pathDepth || pathLength > zpathLen || (pathLength > 0 && name[pathLength] != '/') || I_strnicmp( name, sanitizedPath, pathLength ) )
						continue;
					if ( isDirSearch )
					{
						sanityCheck( extensionLength == 1 );
						sanityCheck( extension[0] == '/' && extension[1] == '\0' );
						if ( name[strlen( name ) - 1] != '/' )
							continue;
					}
					else if ( extensionLength )
					{
						length = I_strlen( name );
						if ( length <= extensionLength )
							continue;
						if ( name[length - extensionLength - 1] != '.' )
							continue;
						if ( I_stricmp( name + length - extensionLength, extension ) )
							continue;
					}
					temp = pathLength;
					if ( pathLength )
						temp++;
					if ( isDirSearch )
					{
						char dirName[MAX_QPATH];

						strcpy( dirName, &name[temp] );
						dirName[strlen( dirName ) - 1] = 0;
						nfiles = FS_AddFileToList( user, dirName, list, nfiles );
					}
					else
					{
						nfiles = FS_AddFileToList( user, &name[temp], list, nfiles );
					}
				}
			}
		}
		else if ( search->dir )
		{
			char netpath[MAX_OSPATH];
			int numSysFiles;
			char **sysFiles;

			FS_BuildOSPath( search->dir->path, search->dir->gamedir, sanitizedPath, netpath );
			sysFiles = Sys_ListFiles( netpath, extension, filter, &numSysFiles, isDirSearch );
			for ( i = 0; i < numSysFiles; i++ )
			{
				char *name;

				name = sysFiles[i];
				nfiles = FS_AddFileToList( user, name, list, nfiles );
			}
			Sys_FreeFileList( sysFiles );
		}
	}
	*numfiles = nfiles;
	if ( !nfiles )
	{
		Hunk_UserDestroy( user );
		return NULL;
	}
	list[nfiles] = NULL;
	return list;
}

extern "C" const char **FS_ListFiles( const char *path, const char *extension, FsListBehavior_e behavior, int *numfiles, int allocTrackType )
{
	return FS_ListFilteredFiles( fs_searchpaths, path, extension, NULL, behavior, numfiles, allocTrackType );
}

extern "C" const char **FS_ListFilesInLocation( const char *path, const char *extension, FsListBehavior_e behavior, int *numfiles, int location, int allocTrackType )
{
	return FS_ListFilteredFilesInLocation( path, extension, NULL, behavior, numfiles, location, allocTrackType );
}

static bool FS_CheckLocation( const char *path, int location )
{
	if ( location == FS_LOOK_IN_ALL )
		return true;
	if ( (location & FS_LOOK_IN_MAIN) && !I_strncmp( path, "main", 4 ) )
		return true;
	if ( (location & FS_LOOK_IN_DEV) && !I_strncmp( path, "dev", 3 ) )
		return true;
	if ( (location & FS_LOOK_IN_TEMP) && !I_strncmp( path, "temp", 4 ) )
		return true;
	if ( (location & FS_LOOK_IN_RAW) && !I_strncmp( path, "raw", 3 ) )
		return true;
	if ( (location & FS_LOOK_IN_RAWSHARED) && !I_strncmp( path, "raw_shared", 10 ) )
		return true;
	if ( (location & FS_LOOK_IN_DEVRAW) && !I_strncmp( path, "devraw", 6 ) )
		return true;
	return false;
}

extern "C" const char **FS_ListFilteredFilesInLocation( const char *path, const char *extension, const char *filter, FsListBehavior_e behavior, int *numfiles, int lookInFlags, int allocTrackType )
{
	searchpath_s *search;
	searchpath_s *locationSearch;
	searchpath_s *locationSearchPath;
	char *pathDir;
	const char **result;
	HunkUser *user;

	user = Hunk_UserCreate( FILE_LIST_HUNK_SIZE, "FS_ListFilteredFilesInLocation", false, false, false, TRACK_MISC_SWAP );
	locationSearchPath = NULL;
	locationSearch = NULL;
	for ( search = fs_searchpaths; search; search = search->next )
	{
		if ( search->dir )
			pathDir = search->dir->gamedir;
		else if ( search->iwd )
			pathDir = search->iwd->iwdGamename;
		else
			pathDir = NULL;
		assert( pathDir );
		if ( !FS_CheckLocation( pathDir, lookInFlags ) )
			continue;
		if ( locationSearchPath )
		{
			locationSearch->next = (searchpath_s *)Hunk_UserAlloc( user, sizeof( searchpath_s ), 4 );
			locationSearch = locationSearch->next;
		}
		else
		{
			locationSearchPath = (searchpath_s *)Hunk_UserAlloc( user, sizeof( searchpath_s ), 4 );
			locationSearch = locationSearchPath;
		}
		locationSearch->next = NULL;
		locationSearch->dir = search->dir;
		locationSearch->language = search->language;
		locationSearch->bLocalized = search->bLocalized;
		locationSearch->iwd = search->iwd;
	}
	result = FS_ListFilteredFiles( locationSearchPath, path, extension, filter, behavior, numfiles, allocTrackType );
	Hunk_UserDestroy( user );
	return result;
}

extern "C" void FS_FreeFileList( const char **list, int allocTrackType )
{
	if ( !list )
		return;
	--list;
	Hunk_UserDestroy( (HunkUser *)*list );
}

int FS_GetFileList( const char *path, const char *extension, FsListBehavior_e behavior, char *listbuf, int bufsize )
{
	int fileCount;
	int i;
	int nTotal;
	int nLen;
	const char **fileNames;

	*listbuf = 0;
	fileCount = 0;
	nTotal = 0;
	fileNames = FS_ListFiles( path, extension, behavior, &fileCount, TRACK_MISC_SWAP );
	for ( i = 0; i < fileCount; i++ )
	{
		nLen = I_strlen( fileNames[i] ) + 1;
		if ( nTotal + nLen + 1 < bufsize )
		{
			strcpy( listbuf, fileNames[i] );
			listbuf += nLen;
			nTotal += nLen;
		}
		else
		{
			fileCount = i;
			break;
		}
	}
	FS_FreeFileList( fileNames, TRACK_MISC_SWAP );
	return fileCount;
}

void FS_ConvertPath( char *s )
{
	while ( *s )
	{
		if ( *s == '\\' || *s == ':' )
			*s = '/';
		s++;
	}
}

int FS_PathCmp( const char *s1, const char *s2 )
{
	int c1;
	int c2;

	do
	{
		c1 = *s1++;
		c2 = *s2++;
		if ( I_islower( c1 ) )
			c1 -= ('a' - 'A');
		if ( I_islower( c2 ) )
			c2 -= ('a' - 'A');
		if ( c1 == '\\' || c1 == ':' )
			c1 = '/';
		if ( c2 == '\\' || c2 == ':' )
			c2 = '/';
		if ( c1 < c2 )
			return -1;
		if ( c1 > c2 )
			return 1;
	} while ( c1 );
	return 0;
}

void FS_SortFileList( const char **filelist, int numfiles )
{
	int i;
	int j;
	int k;
	int numsortedfiles;
	const char **sortedlist;

	sortedlist = (const char **)Z_MallocInternal( ( numfiles + 1 ) * sizeof( *sortedlist ) );
	sortedlist[0] = NULL;
	numsortedfiles = 0;
	for ( i = 0; i < numfiles; i++ )
	{
		for ( j = 0; j < numsortedfiles; j++ )
		{
			if ( FS_PathCmp( filelist[i], sortedlist[j] ) < 0 )
				break;
		}
		for ( k = numsortedfiles; k > j; k-- )
			sortedlist[k] = sortedlist[k - 1];
		sortedlist[j] = filelist[i];
		numsortedfiles++;
	}
	Com_Memcpy( filelist, sortedlist, numfiles * sizeof( *filelist ) );
	Z_FreeInternal( sortedlist );
}

void FS_DisplayPath( int bLanguageCull )
{
	searchpath_s *s;
	int i;

	if ( fs_ignoreLocalized->current.enabled )
		Com_Printf( CON_CHANNEL_FILES, "    localized assets are being ignored\n" );
	Com_Printf( CON_CHANNEL_FILES, "Current search path:\n" );
	for ( s = fs_searchpaths; s; s = s->next )
	{
		if ( bLanguageCull && !FS_UseSearchPath( s ) )
			continue;
		if ( s->iwd )
			Com_Printf( CON_CHANNEL_FILES, "%s (%i files)\n", s->iwd->iwdFilename, s->iwd->numfiles );
		else
			Com_Printf( CON_CHANNEL_FILES, "%s/%s\n", s->dir->path, s->dir->gamedir );
	}
	Com_Printf( CON_CHANNEL_FILES, "\nFile Handles:\n" );
	for ( i = 1; i < MAX_FILE_HANDLES; i++ )
	{
		if ( fsh[i].handleFiles.file.o )
			Com_Printf( CON_CHANNEL_FILES, "handle %i: %s\n", i, fsh[i].name );
	}
}

void FS_FullPath_f( void )
{
	FS_DisplayPath( 0 );
}

void FS_Path_f( void )
{
	FS_DisplayPath( 0 );
}

static const char *IwdFileLanguage( const char *iwdFileName )
{
	static char languageName[2][MAX_QPATH];
	static int languageIndex;
	int i;

	languageIndex ^= 1;
	if ( strlen( iwdFileName ) < 10 )
	{
		languageName[languageIndex][0] = 0;
	}
	else
	{
		i = 10;
		memset( languageName[languageIndex], 0, sizeof( languageName[languageIndex] ) );
		for ( ; i < MAX_QPATH && iwdFileName[i] && isalpha( iwdFileName[i] ); i++ )
			languageName[languageIndex][i - 10] = iwdFileName[i];
	}
	return languageName[languageIndex];
}

static int iwdsort( const void *a, const void *b )
{
	const char *aa;
	const char *bb;

	aa = *(const char **)a;
	bb = *(const char **)b;
	if ( !I_strncmp( aa, "          ", 10 ) && !I_strncmp( bb, "          ", 10 ) )
	{
		const char *languageA;
		const char *languageB;

		languageA = IwdFileLanguage( aa );
		languageB = IwdFileLanguage( bb );
		if ( !I_stricmp( languageA, "english" ) )
		{
			if ( I_stricmp( languageB, "english" ) )
				return -1;
		}
		else if ( !I_stricmp( languageB, "english" ) )
		{
			return 1;
		}
	}
	return FS_PathCmp( aa, bb );
}

static void FS_AddSearchPath( searchpath_s *search )
{
	searchpath_s **pSearch;

	pSearch = &fs_searchpaths;
	if ( search->bLocalized )
	{
		while ( *pSearch && !(*pSearch)->bLocalized )
			pSearch = &(*pSearch)->next;
	}
	search->next = *pSearch;
	*pSearch = search;
}

static void FS_AddIwdFilesForGameDirectory( const char *path, const char *pszGameFolder )
{
	char iwdfile[MAX_OSPATH];
	char **iwdfiles;
	int numfiles;
	char *sorted[MAX_IWD_FILES];
	int i;
	int bIwdLocalized;
	int iIwdLanguage;
	const char *pszIwdLanguageName;
	pack_t *iwd;
	searchpath_s *search;

	FS_BuildOSPath( path, pszGameFolder, "", iwdfile );
	iwdfile[strlen( iwdfile ) - 1] = 0;
	iwdfiles = Sys_ListFiles( iwdfile, "iwd", NULL, &numfiles, 0 );
	if ( numfiles > MAX_IWD_FILES )
	{
		Com_PrintWarning( CON_CHANNEL_FILES, "WARNING: Exceeded max number of iwd files in %s/%s (%1/%1)\n", path, pszGameFolder, numfiles, MAX_IWD_FILES );
		numfiles = MAX_IWD_FILES;
	}
	int restrictNames = !I_stricmp( pszGameFolder, "main" ) && !I_stricmp( path, fs_basepath->current.string );
	for ( i = 0; i < numfiles; i++ )
	{
		sorted[i] = iwdfiles[i];
		if ( !I_strncmp( sorted[i], "localized_", 10 ) )
			memcpy( sorted[i], "          ", 10 );
	}
	qsort( sorted, numfiles, sizeof( char * ), iwdsort );
	for ( i = 0; i < numfiles; i++ )
	{
		if ( !I_strncmp( sorted[i], "          ", 10 ) )
		{
			memcpy( sorted[i], "localized_", 10 );
			bIwdLocalized = 1;
			pszIwdLanguageName = IwdFileLanguage( sorted[i] );
			if ( !*pszIwdLanguageName )
			{
				Com_PrintWarning( CON_CHANNEL_FILES, "WARNING: Localized assets iwd file %s/%s/%s has invalid name (no language specified). Proper naming convention is: localized_[language]_iwd#.iwd\n", path, pszGameFolder, sorted[i] );
				continue;
			}
			if ( I_stricmp( pszIwdLanguageName, "english" ) )
				continue;
			iIwdLanguage = 0;
		}
		else
		{
			if ( restrictNames && I_strnicmp( sorted[i], "iw_", 3 ) )
			{
				Com_PrintWarning( CON_CHANNEL_FILES, "WARNING: Invalid IWD %s in \\main.\n", sorted[i] );
				continue;
			}
			bIwdLocalized = 0;
			iIwdLanguage = 0;
		}
		FS_BuildOSPath( path, pszGameFolder, sorted[i], iwdfile );
		iwd = FS_LoadZipFile( iwdfile, sorted[i] );
		if ( !iwd )
			continue;
		strcpy( iwd->iwdGamename, pszGameFolder );
		search = (searchpath_s *)Z_MallocInternal( sizeof( searchpath_s ) );
		search->iwd = iwd;
		search->bLocalized = bIwdLocalized;
		search->language = iIwdLanguage;
		FS_AddSearchPath( search );
	}
	Sys_FreeFileList( iwdfiles );
}

static void FS_AddGameDirectory(const char *path, const char *dir, int bLanguageDirectory, int iLanguage)
{
	char ospath[MAX_OSPATH];
	char gameFolder[MAX_QPATH];
	assert(bLanguageDirectory || (!bLanguageDirectory && !iLanguage));
	if (bLanguageDirectory)
		Com_sprintf(gameFolder, sizeof(gameFolder), "%s/%s", dir, "english");
	else
		I_strncpyz(gameFolder, dir, sizeof(gameFolder));
	for (searchpath_s *item = fs_searchpaths; item; item = item->next)
	{
		if (item->dir && !I_stricmp(item->dir->path, path) &&
		    !I_stricmp(item->dir->gamedir, gameFolder))
		{
			if (item->bLocalized != bLanguageDirectory)
				Com_PrintWarning(CON_CHANNEL_FILES, "WARNING: game folder %s/%s added as both localized & non-localized. Using folder as %s\n",
				                 path, gameFolder, item->bLocalized ? "localized" : "non-localized");
			if (item->bLocalized && item->language != iLanguage)
				Com_PrintWarning(CON_CHANNEL_FILES, "WARNING: game folder %s/%s re-added as localized folder with different language\n",
				                 path, gameFolder);
			return;
		}
	}
	if (bLanguageDirectory)
	{
		FS_BuildOSPathForThread(path, gameFolder, "", ospath, FS_THREAD_MAIN);
		ospath[strlen(ospath) - 1] = 0;
		if (!Sys_DirectoryHasContents(ospath))
			return;
	}
	else
		I_strncpyz(fs_gamedir, gameFolder, sizeof(fs_gamedir));
	searchpath_s *search = (searchpath_s *)Z_MallocInternal(sizeof(searchpath_s));
	search->dir = (directory_t *)Z_MallocInternal(sizeof(directory_t));
	I_strncpyz(search->dir->path, path, sizeof(search->dir->path));
	I_strncpyz(search->dir->gamedir, gameFolder, sizeof(search->dir->gamedir));
	search->bLocalized = bLanguageDirectory;
	search->language = iLanguage;
	if (fs_usedevdir->current.enabled)
	{
		search->ignore = 0;
		search->ignorePureCheck = 1;
	}
	else
	{
		search->ignore = !I_stricmp(dir, "main");
		search->ignorePureCheck = !I_stricmp(dir, "players");
	}
	FS_AddSearchPath( search );
	FS_AddIwdFilesForGameDirectory(path, gameFolder);
}

static void FS_AddLocalizedGameDirectory( const char *path, const char *dir )
{
	FS_AddGameDirectory( path, dir, 1, 0 );
	FS_AddGameDirectory( path, dir, 0, 0 );
}

static void FS_ShutdownSearchPaths( searchpath_s *p )
{
	searchpath_s *next;

	for ( ; p; p = next )
	{
		next = p->next;
		if ( p->iwd )
		{
			unzClose( p->iwd->handle );
			Z_FreeInternal( p->iwd->buildBuffer );
			Z_FreeInternal( p->iwd );
		}
		if ( p->dir )
			Z_FreeInternal( p->dir );
		Z_FreeInternal( p );
	}
}

void FS_Shutdown( int closemfp )
{
	int i;

	for ( i = 1; i < MAX_FILE_HANDLES; i++ )
	{
		if ( fsh[i].fileSize )
			FS_FCloseFile( i );
	}
	FS_ShutdownSearchPaths( fs_searchpaths );
	fs_searchpaths = NULL;
}

static void FS_RegisterDvars( void )
{
	const char *homePath;

	fs_debug = Dvar_RegisterInt( "fs_debug", 0, 0, 2, 0, "Enable file system debugging information" );
	fs_copyfiles = Dvar_RegisterBool( "fs_copyfiles", false, DVAR_INIT, "Copy all used files to another location" );
	fs_cdpath = Dvar_RegisterString( "fs_cdpath", Sys_DefaultCDPath(), DVAR_INIT, "CD path" );
	fs_basepath = Dvar_RegisterString( "fs_basepath", Sys_Cwd(), DVAR_INIT | DVAR_CHANGEABLE_RESET, "Base game path" );
	fs_basegame = Dvar_RegisterString( "fs_basegame", "", DVAR_INIT, "Base game name" );
	fs_gameDirVar = Dvar_RegisterString( "fs_game", "", DVAR_INIT | DVAR_SYSTEMINFO | DVAR_SERVERINFO, "Game data directory. Must be \"\" or a sub directory of 'mods/'." );
	fs_ignoreLocalized = Dvar_RegisterBool( "fs_ignoreLocalized", false, DVAR_CHEAT | DVAR_LATCH, "Ignore localized files" );
	homePath = Sys_DefaultHomePath();
	if ( !homePath || !homePath[0] )
		homePath = fs_basepath->reset.string;
	fs_homepath = Dvar_RegisterString( "fs_homepath", homePath, DVAR_INIT, "Game home path" );
	fs_usedevdir = Dvar_RegisterBool( "fs_usedevdir", true, DVAR_INIT, "Use development directories." );
}

void FS_Startup(const char *gameName)
{
	Com_Printf(CON_CHANNEL_FILES, "----- FS_Startup -----\n");
	FS_RegisterDvars();
	if (*fs_basepath->current.string && fs_usedevdir->current.enabled)
	{
		FS_AddLocalizedGameDirectory(fs_basepath->current.string, "devraw_shared");
		FS_AddLocalizedGameDirectory(fs_basepath->current.string, "devraw");
		FS_AddLocalizedGameDirectory(fs_basepath->current.string, "raw_shared");
		FS_AddLocalizedGameDirectory(fs_basepath->current.string, "raw");
	}
	if (*fs_homepath->current.string && I_stricmp(fs_basepath->current.string, fs_homepath->current.string) && fs_usedevdir->current.enabled)
	{
		FS_AddLocalizedGameDirectory(fs_homepath->current.string, "devraw_shared");
		FS_AddLocalizedGameDirectory(fs_homepath->current.string, "devraw");
		FS_AddLocalizedGameDirectory(fs_homepath->current.string, "raw_shared");
		FS_AddLocalizedGameDirectory(fs_homepath->current.string, "raw");
	}
	if (*fs_cdpath->current.string && I_stricmp(fs_basepath->current.string, fs_cdpath->current.string))
	{
		if (fs_usedevdir->current.enabled)
		{
			FS_AddLocalizedGameDirectory(fs_cdpath->current.string, "devraw_shared");
			FS_AddLocalizedGameDirectory(fs_cdpath->current.string, "devraw");
			FS_AddLocalizedGameDirectory(fs_cdpath->current.string, "raw_shared");
			FS_AddLocalizedGameDirectory(fs_cdpath->current.string, "raw");
		}
		FS_AddLocalizedGameDirectory(fs_cdpath->current.string, gameName);
	}
	if (*fs_basepath->current.string)
	{
		FS_AddLocalizedGameDirectory(fs_basepath->current.string, va("%s_shared", gameName));
		FS_AddLocalizedGameDirectory(fs_basepath->current.string, gameName);
	}
	if (*fs_basepath->current.string && I_stricmp(fs_homepath->current.string, fs_basepath->current.string))
	{
		FS_AddLocalizedGameDirectory(fs_basepath->current.string, va("%s_shared", gameName));
		FS_AddLocalizedGameDirectory(fs_homepath->current.string, gameName);
	}
	if (*fs_basegame->current.string && !I_stricmp(gameName, "main") && I_stricmp(fs_basegame->current.string, gameName))
	{
		if (*fs_cdpath->current.string)
			FS_AddLocalizedGameDirectory(fs_cdpath->current.string, fs_basegame->current.string);
		if (*fs_basepath->current.string)
			FS_AddLocalizedGameDirectory(fs_basepath->current.string, fs_basegame->current.string);
		if (*fs_homepath->current.string && I_stricmp(fs_homepath->current.string, fs_basepath->current.string))
			FS_AddLocalizedGameDirectory(fs_homepath->current.string, fs_basegame->current.string);
	}
	if (*fs_gameDirVar->current.string && !I_stricmp(gameName, "main") && I_stricmp(fs_gameDirVar->current.string, gameName))
	{
		if (*fs_cdpath->current.string)
			FS_AddLocalizedGameDirectory(fs_cdpath->current.string, fs_gameDirVar->current.string);
		if (*fs_basepath->current.string)
			FS_AddLocalizedGameDirectory(fs_basepath->current.string, fs_gameDirVar->current.string);
		if (*fs_homepath->current.string && I_stricmp(fs_homepath->current.string, fs_basepath->current.string))
			FS_AddLocalizedGameDirectory(fs_homepath->current.string, fs_gameDirVar->current.string);
	}
	FS_Path_f();
	Dvar_ClearModified(fs_gameDirVar);
	Com_Printf(CON_CHANNEL_FILES, "----------------------\n");
	Com_Printf(CON_CHANNEL_FILES, "%d files in iwd files\n", fs_iwdFileCount);
}

void FS_ClearIwdReferences( void )
{
	searchpath_s *search;

	for ( search = fs_searchpaths; search; search = search->next )
	{
		if ( search->iwd )
			search->iwd->referenced = false;
	}
}

static bool FS_GetDefaultConfig( void )
{
	return FS_ReadFile( "fileSysCheck.cfg", NULL ) > 0;
}

void FS_InitFilesystem( void )
{
	FS_Startup( "main" );
	if ( !FS_GetDefaultConfig() )
		Com_Error( ERR_FATAL, "Couldn't load %s.  Make sure Call of Duty is run from the correct folder.", "fileSysCheck.cfg" );
	I_strncpyz( lastValidBase, fs_basepath->current.string, sizeof( lastValidBase ) );
	I_strncpyz( lastValidGame, fs_gameDirVar->current.string, sizeof( lastValidGame ) );
}

static void FS_Restart( int localClientNum, int checksumFeed )
{
	FS_Shutdown( 0 );
	FS_Startup( "main" );
	if ( FS_ReadFile( "default.cfg", NULL ) <= 0 )
	{
		if ( lastValidBase[0] )
		{
			Dvar_SetString( fs_basepath, lastValidBase );
			Dvar_SetString( fs_gameDirVar, lastValidGame );
			lastValidBase[0] = 0;
			lastValidGame[0] = 0;
			FS_Restart( localClientNum, checksumFeed );
			Com_Error( ERR_DROP, "Invalid game folder\n" );
		}
		Com_Error( ERR_FATAL, "Couldn't load %s.  Make sure Call of Duty is run from the correct folder.", "default.cfg" );
	}
	I_strncpyz( lastValidBase, fs_basepath->current.string, sizeof( lastValidBase ) );
	I_strncpyz( lastValidGame, fs_gameDirVar->current.string, sizeof( lastValidGame ) );
}

qboolean FS_NeedRestart( int checksumFeed )
{
	if ( fs_gameDirVar->modified )
		return qtrue;
	return qfalse;
}

qboolean FS_ConditionalRestart( int localClientNum, int checksumFeed )
{
	if ( FS_NeedRestart( checksumFeed ) )
	{
		FS_Restart( localClientNum, checksumFeed );
		return qtrue;
	}
	return qfalse;
}

int FS_FOpenFileByMode( const char *qpath, int *f, fsMode_t mode )
{
	int r = FS_UNSET_FILE_LENGTH;
	qboolean sync = qfalse;

	switch ( mode )
	{
	case FS_READ:
		r = FS_FOpenFileRead( qpath, f );
		break;
	case FS_WRITE:
		*f = FS_FOpenFileWrite( qpath );
		r = 0;
		if ( !*f )
			r = -1;
		break;
	case FS_APPEND_SYNC:
		sync = qtrue;
	case FS_APPEND:
		*f = FS_FOpenFileAppend( qpath );
		r = 0;
		if ( !*f )
			r = -1;
		break;
	default:
		Com_Error( ERR_FATAL, "FSH_FOpenFile: bad mode" );
		break;
	}
	if ( !f )
		return r;
	if ( *f )
	{
		fsh[*f].fileSize = r;
		fsh[*f].streamed = qfalse;
	}
	fsh[*f].handleSync = sync;
	return r;
}

int FS_FTell( int f )
{
	return fsh[f].zipFile ? unztell( fsh[f].handleFiles.file.z ) : ftell( FS_FileForHandle( f ) );
}

void FS_Flush( int f )
{
	fflush( FS_FileForHandle( f ) );
}

void Com_GetBspFilename( char *filename, int size, const char *mapname )
{
	Com_sprintf( filename, size, "maps/%s.d3dbsp", mapname );
}
