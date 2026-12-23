#define _WIN32_WINNT 0x0500
#include <windows.h>
#include "../universal/q_shared.h"
#include "../universal/com_memory.h"
#include <io.h>
#include <direct.h>
#define MAX_OSPATH 256
typedef int fileHandle_t;

int FS_Read( void *buffer, int len, fileHandle_t f );
int FS_Seek( fileHandle_t f, long offset, int origin );
bool Com_FilterPath( const char *filter, const char *name, int casesensitive );
int I_stricmpwild( const char *wild, const char *s );
#define MAX_FOUND_FILES     8192
int sys_timeBase;
int marker_win_shared;

/*
==============
Sys_Mkdir
==============
*/
void Sys_Mkdir( const char *path ) {
	_mkdir( path );
}

/*
=============
Sys_RemoveDirTree

Deletes a directory with all its files and subdirectories.
=============
*/
qboolean Sys_RemoveDirTree( const char *dir ) {
	char				path[MAX_OSPATH];
	struct _finddata_t	fileinfo;
	long				handle;
	bool				hasSlash;
	bool				failed;
	int					count;

	count = I_strlen( dir );
	hasSlash = dir[count - 1] == '\\' || dir[count - 1] == '/';
	Com_sprintf( path, sizeof( path ), hasSlash ? "%s*" : "%s\\*", dir, fileinfo.name );

	handle = _findfirst( path, &fileinfo );
	if ( handle != -1 ) {
		failed = false;
		do {
			if ( fileinfo.name[0] == '.' && ( !fileinfo.name[1] || ( fileinfo.name[1] == '.' && !fileinfo.name[2] ) ) ) {
				continue;
			}
			Com_sprintf( path, sizeof( path ), hasSlash ? "%s%s" : "%s\\%s", dir, fileinfo.name );
			if ( fileinfo.attrib & _A_SUBDIR ) {
				failed = !Sys_RemoveDirTree( path );
			} else {
				failed = remove( path ) == -1;
			}
		} while ( !failed && _findnext( handle, &fileinfo ) != -1 );
		_findclose( handle );
		if ( failed ) {
			return qfalse;
		}
	}
	if ( _rmdir( dir ) == -1 )
		return qfalse;
	return qtrue;
}

/*
==============
Sys_Cwd
==============
*/
const char *Sys_Cwd( void ) {
	static char cwd[MAX_OSPATH];

	_getcwd( cwd, sizeof( cwd ) - 1 );
	cwd[MAX_OSPATH - 1] = 0;

	return cwd;
}

/*
==============
Sys_DefaultCDPath
==============
*/
const char *Sys_DefaultCDPath( void ) {
	return "";
}

/*
=============
Sys_DefaultHomePath
=============
*/
const char *Sys_DefaultHomePath( void ) {
	return NULL;
}

/*
=============
Sys_DefaultInstallPath
=============
*/
const char *Sys_DefaultInstallPath( void )
{
	static char exePath[MAX_OSPATH];
	int len;
	HMODULE module;

	if ( !exePath[0] )
	{
		if ( IsDebuggerPresent() )
		{
			I_strncpyz( exePath, Sys_Cwd(), sizeof( exePath ) );
		}
		else
		{
			module = GetModuleHandleA( NULL );
			len = GetModuleFileNameA( module, exePath, sizeof( exePath ) );
			if ( len == sizeof( exePath ) )
				len--;
			while ( len && exePath[len] != '\\' && exePath[len] != '/' && exePath[len] != ':' )
				len--;
			exePath[len] = 0;
		}
	}
	return exePath;
}

/*
=============
Sys_ListFilteredFiles
=============
*/
static void Sys_ListFilteredFiles( HunkUser *user, const char *basedir, const char *subdirs,
		const char *filter, char **list, int *numfiles ) {

	char search[MAX_OSPATH], filename[MAX_OSPATH];
	struct _finddata_t findinfo;
	long findhandle;

	if ( *numfiles >= MAX_FOUND_FILES - 1 ) {
		return;
	}

	if ( strlen( subdirs ) ) {
		Com_sprintf( search, sizeof( search ), "%s\\%s\\*", basedir, subdirs );
	} else {
		Com_sprintf( search, sizeof( search ), "%s\\*", basedir );
	}

	findhandle = _findfirst( search, &findinfo );
	if ( findhandle == -1 ) {
		return;
	}

	do {
		if ( ( findinfo.attrib & _A_SUBDIR )
		     && ( !I_stricmp( findinfo.name, "." )
		       || !I_stricmp( findinfo.name, ".." )
		       || !I_stricmp( findinfo.name, "CVS" ) ) ) {
			continue;
		}

		if ( *numfiles >= MAX_FOUND_FILES - 1 ) {
			break;
		}

		if ( subdirs ) {
			Com_sprintf( filename, sizeof( filename ), "%s\\%s", subdirs, findinfo.name );
		} else {
			Com_sprintf( filename, sizeof( filename ), "%s", findinfo.name );
		}

		if ( !Com_FilterPath( filter, filename, qfalse ) ) {
			continue;
		}
		list[*numfiles] = Hunk_CopyString( user, filename );
		( *numfiles )++;
	} while ( _findnext( findhandle, &findinfo ) != -1 );

	_findclose( findhandle );
}

static bool HasFileExtension( const char *name, const char *extension )
{
	char search[MAX_OSPATH];

	Com_sprintf( search, sizeof( search ), "*.%s", extension );
	return I_stricmpwild( search, name ) == 0;
}

/*
=============
Sys_ListFiles
Enumerate files or subdirectories, with an optional filename filter.
=============
*/
char **Sys_ListFiles( const char *directory, const char *extension,
		const char *filter, int *numfiles, int wantsubs ) {
	char search[MAX_OSPATH];
	int nfiles;
	char **listCopy;
	long findhandle;
	char *list[MAX_FOUND_FILES];
	struct _finddata_t findinfo;
	int flag;
	int i;
	HunkUser *user;

	if ( filter ) {
		user = Hunk_UserCreate( 0x20000, "Sys_ListFiles", false, false, false, TRACK_MISC_SWAP );
		nfiles = 0;
		Sys_ListFilteredFiles( user, directory, "", filter, list, &nfiles );

		list[nfiles] = NULL;
		*numfiles = nfiles;

		if ( !nfiles ) {
			Hunk_UserDestroy( user );
			return NULL;
		}

		listCopy = (char **)Hunk_UserAlloc( user, ( nfiles + 2 ) * sizeof( *listCopy ), sizeof( *listCopy ) );
		*listCopy = (char *)user;
		listCopy++;
		for ( i = 0 ; i < nfiles ; i++ ) {
			listCopy[i] = list[i];
		}
		listCopy[i] = NULL;

		return listCopy;
	}

	if ( !extension ) {
		extension = "";
	}

	if ( extension[0] == '/' && extension[1] == 0 ) {
		extension = "";
		flag = 0;
	} else {
		flag = _A_SUBDIR;
	}

	if ( extension[0] ) {
		Com_sprintf( search, sizeof( search ), "%s\\*.%s", directory, extension );
	} else {
		Com_sprintf( search, sizeof( search ), "%s\\*", directory );
	}

	nfiles = 0;

	findhandle = _findfirst( search, &findinfo );
	if ( findhandle == -1 ) {
		*numfiles = 0;
		return NULL;
	}

	user = Hunk_UserCreate( 0x20000, "Sys_ListFiles", false, false, false, TRACK_MISC_SWAP );

	do {
		if ( ( !wantsubs && flag ^ ( findinfo.attrib & _A_SUBDIR ) ) || ( wantsubs && findinfo.attrib & _A_SUBDIR ) ) {
			if ( ( findinfo.attrib & _A_SUBDIR )
				&& ( !I_stricmp( findinfo.name, "." )
					|| !I_stricmp( findinfo.name, ".." )
					|| !I_stricmp( findinfo.name, "CVS" ) ) ) {
				continue;
			}
			if ( extension[0] && !HasFileExtension( findinfo.name, extension ) ) {
				continue;
			}
			list[nfiles] = Hunk_CopyString( user, findinfo.name );
			nfiles++;
			if ( nfiles == MAX_FOUND_FILES - 1 ) {
				break;
			}
		}
	} while ( _findnext( findhandle, &findinfo ) != -1 );

	list[nfiles] = NULL;
	_findclose( findhandle );
	*numfiles = nfiles;

	if ( !nfiles ) {
		Hunk_UserDestroy( user );
		return NULL;
	}

	listCopy = (char **)Hunk_UserAlloc( user, ( nfiles + 2 ) * sizeof( *listCopy ), sizeof( *listCopy ) );
	*listCopy = (char *)user;
	listCopy++;
	for ( i = 0 ; i < nfiles ; i++ ) {
		listCopy[i] = list[i];
	}
	listCopy[i] = NULL;

	return listCopy;
}

/*
=============
Sys_FreeFileList
Release every owned filename and the pointer list.
=============
*/
void Sys_FreeFileList( char **list ) {
	if ( !list ) {
		return;
	}
	list--;
	Hunk_UserDestroy( (HunkUser *)*list );
}

/*
=============
Sys_DirectoryHasContents
Ignore the special directory entries when testing for usable contents.
=============
*/
int Sys_DirectoryHasContents( const char *path ) {
	struct _finddata_t findinfo;
	long findhandle;
	char search[MAX_OSPATH];

	Com_sprintf( search, sizeof( search ), "%s\\*", path );
	findhandle = _findfirst( search, &findinfo );
	if ( findhandle == -1 ) {
		return 0;
	}

	do {
		if ( ( findinfo.attrib & _A_SUBDIR )
			&& ( !I_stricmp( findinfo.name, "." )
				|| !I_stricmp( findinfo.name, ".." )
				|| !I_stricmp( findinfo.name, "CVS" ) ) ) {
			continue;
		}
		_findclose( findhandle );
		return 1;
	} while ( _findnext( findhandle, &findinfo ) != -1 );
	_findclose( findhandle );
	return 0;
}

/*
===============
Sys_InitStreamThread

================
*/
void Sys_InitStreamThread( void ) {
}

/*
===============
Sys_ShutdownStreamThread

================
*/
void Sys_ShutdownStreamThread( void ) {
}

/*
===============
Sys_BeginStreamedFile

================
*/
void Sys_BeginStreamedFile( int f, int readAhead ) {
}

/*
===============
Sys_EndStreamedFile

================
*/
void Sys_EndStreamedFile( int f ) {
}

/*
===============
Sys_StreamedRead

================
*/
int Sys_StreamedRead( void *buffer, int size, int count, fileHandle_t f ) {
	return FS_Read( buffer, size * count, f );
}

/*
===============
Sys_StreamSeek

================
*/
void Sys_StreamSeek( fileHandle_t f, int offset, int origin ) {
	FS_Seek( f, offset, origin );
}
