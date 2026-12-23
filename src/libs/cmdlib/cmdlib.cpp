//
// start of shared cmdlib stuff
//

#include "cmdlib.h"
#include "windows.h"
#include "../../src/universal/assertive.h"
#include "../../src/universal/q_shared.h"
#include "../../common/targetplatform.h"
#ifdef WIN32
#include <direct.h>
#endif

#define PATHSEPERATOR   '/'

// rad additions
// 11.29.99
PFN_ERR *g_pfnError = NULL;
PFN_PRINTF *g_pfnPrintf = NULL;
PFN_ERR_NUM *g_pfnErrorNum = NULL;
PFN_PRINTF_NUM *g_pfnPrintfNum = NULL;

void Error(const char *pFormat, ...)
{
	if (g_pfnError)
	{
		va_list arg_ptr;
		va_start(arg_ptr, pFormat);
		g_pfnError(pFormat, arg_ptr);
		va_end(arg_ptr);
	}
}

void Printf(const char *pFormat, ...)
{
	if (g_pfnPrintf)
	{
		va_list arg_ptr;
		va_start(arg_ptr, pFormat);
		g_pfnPrintf(pFormat, arg_ptr);
		va_end(arg_ptr);
	}
}

void ErrorNum(int nErr, const char *pFormat, ...)
{
	if (g_pfnErrorNum)
	{
		va_list arg_ptr;
		va_start(arg_ptr, pFormat);
		g_pfnErrorNum(nErr, pFormat, arg_ptr);
		va_end(arg_ptr);
	}
}

void PrintfNum(int nErr, const char *pFormat, ...)
{
	if (g_pfnPrintfNum)
	{
		va_list arg_ptr;
		va_start(arg_ptr, pFormat);
		g_pfnPrintfNum(nErr, pFormat, arg_ptr);
		va_end(arg_ptr);
	}
}

void SetErrorHandler(PFN_ERR pe)
{
	g_pfnError = pe;
}

void SetPrintfHandler(PFN_PRINTF pe)
{
	g_pfnPrintf = pe;
}

void SetErrorHandlerNum(PFN_ERR_NUM pe)
{
	g_pfnErrorNum = pe;
}

void SetPrintfHandler(PFN_PRINTF_NUM pe)
{
	g_pfnPrintfNum = pe;
}

// rad end

#define MEM_BLOCKSIZE 4096
#define BASEDIRNAME "maps"

static void* qblockmalloc(int nSize)
{
	void *b;
	// round up to threshold
	int nAllocSize = nSize % MEM_BLOCKSIZE;
	if ( nAllocSize > 0)
	{
		nSize += MEM_BLOCKSIZE - nAllocSize;
	}
	b = malloc(nSize);
	memset (b, 0, nSize);
	return b;
}

void* qmalloc (size_t nSize)
{
	void *b;
	b = malloc(nSize + 1);
	memset (b, 0, nSize);
	return b;
}

/*
================
Q_filelength
================
*/
int Q_filelength (FILE *f)
{
	int		pos;
	int		end;

	pos = ftell (f);
	fseek (f, 0, SEEK_END);
	end = ftell (f);
	fseek (f, pos, SEEK_SET);

	return end;
}

// FIXME: need error handler
FILE *SafeOpenWrite (const char *filename)
{
	FILE	*f;

	f = fopen(filename, "wb");

	if (!f)
	{
		Error ("Error opening %s: %s",filename,strerror(errno));
	}

	return f;
}

FILE *SafeOpenRead (const char *filename)
{
	FILE	*f;

	f = fopen(filename, "rb");

	if (!f)
	{
		Error ("Error opening %s: %s",filename,strerror(errno));
	}

	return f;
}

void SafeRead (FILE *f, void *buffer, int count)
{
	int		countRead;

	assertWithInt( count > 0, count );
	countRead = fread (buffer, 1, count, f);
	if ( countRead != count )
		Error ("File read failure - read %i of %i bytes", countRead, count);
}

void SafeWrite (FILE *f, const void *buffer, int count)
{
	int		countWritten;

	assertWithInt( count >= 0, count );
	countWritten = fwrite (buffer, 1, count, f);
	if ( countWritten != count )
		Error ("File write failure - wrote %i of %i bytes", countWritten, count);
}

/*
==============
LoadFile
==============
*/
int LoadFile (const char *filename, void **bufferptr)
{
	FILE	*f;
	int    length;
	void    *buffer;

	*bufferptr = NULL;

	if (filename == NULL || strlen(filename) == 0)
	{
		return -1;
	}

	f = fopen (filename, "rb");
	if (!f)
	{
		return -1;
	}
	length = Q_filelength (f);
	buffer = qblockmalloc (length+1);
	((char *)buffer)[length] = 0;
	if ( length )
		SafeRead (f, buffer, length);
	fclose (f);

	*bufferptr = buffer;
	return length;
}

/*
==============
LoadFileNoCrash

returns -1 length if not present
==============
*/
int    LoadFileNoCrash (const char *filename, void **bufferptr)
{
	FILE	*f;
	int    length;
	void    *buffer;

	f = fopen (filename, "rb");
	if (!f)
		return -1;
	length = Q_filelength (f);
	buffer = qmalloc (length+1);
	((char *)buffer)[length] = 0;
	SafeRead (f, buffer, length);
	fclose (f);

	*bufferptr = buffer;
	return length;
}

/*
==============
SaveFile
==============
*/
void    SaveFile (const char *filename, void *buffer, int count)
{
	FILE	*f;

	f = SafeOpenWrite (filename);
	SafeWrite (f, buffer, count);
	fclose (f);
}

void DefaultExtension (char *path, const char *extension)
{
	char    *src;
	//
	// if path doesn't have a .EXT, append extension
	// (extension should include the .)
	//
	src = path + strlen(path) - 1;

	while (*src != PATHSEPERATOR && src != path)
	{
		if (*src == '.')
			return;                 // it has an extension
		src--;
	}

	strcat (path, extension);
}

void DefaultPath (char *path, char *basepath)
{
	char    temp[128];

	if (path[0] == PATHSEPERATOR)
		return;                   // absolute path location
	strcpy (temp,path);
	strcpy (path,basepath);
	strcat (path,temp);
}

/*
=============
StripFilename
=============
*/
void    StripFilename (char *path)
{
	int             length;

	length = I_strlen(path)-1;
	while (length > 0 && path[length] != PATHSEPERATOR)
		length--;
	path[length] = 0;
}

/*
=============
StripExtension
=============
*/
void    StripExtension (char *path)
{
	int             length;

	length = I_strlen(path)-1;
	while (length > 0 && path[length] != '.')
	{
		length--;
		if (path[length] == '/' || path[length] == '\\')
			return;		// no extension
	}
	if (length)
		path[length] = 0;
}

/*
====================
Extract file parts
====================
*/
void ExtractFilePath (const char *path, char *dest)
{
	const char *src;

	src = path + strlen(path) - 1;

	//
	// back up until a \ or the start
	//
	while (src != path && *(src-1) != PATHSEPERATOR)
		src--;

	memcpy (dest, path, src-path);
	dest[src-path] = 0;
}

void ExtractFileName (const char *path, char *dest)
{
	const char *src;

	src = path + strlen(path) - 1;

	//
	// back up until a \ or the start
	//
	while (src != path && *(src-1) != '/'
		&& *(src-1) != '\\' )
		src--;

	while (*src)
	{
		*dest++ = *src++;
	}
	*dest = 0;
}

void ExtractFileBase (const char *path, char *dest)
{
	const char *src;

	src = path + strlen(path) - 1;

	//
	// back up until a \ or the start
	//
	while (src != path && *(src-1) != '/'
		&& *(src-1) != '\\' )
		src--;

	while (*src && *src != '.')
	{
		*dest++ = *src++;
	}
	*dest = 0;
}

void ExtractFileExtension (const char *path, char *dest)
{
	const char *src;

	src = path + strlen(path) - 1;

	//
	// back up until a . or the start
	//
	while (src != path && *(src-1) != '.')
		src--;
	if (src == path)
	{
		*dest = 0;	// no extension
		return;
	}

	strcpy (dest,src);
}

void ConvertDOSToUnixName( char *dst, const char *src )
{
	while ( *src )
	{
		if ( *src == '\\' )
			*dst = '/';
		else
			*dst = *src;
		dst++; src++;
	}
	*dst = 0;
}

void ConvertUnixToDOSName( char *dst, const char *src )
{
	while ( *src )
	{
		if ( *src == '/' )
			*dst = '\\';
		else
			*dst = *src;
		dst++; src++;
	}
	*dst = 0;
}

char* StrDup(char* pStr)
{
	if (pStr)
	{
		return strcpy(new char[strlen(pStr)+1], pStr);
	}
	return NULL;
}

char* StrDup(const char* pStr)
{
	if (pStr)
	{
		return strcpy(new char[strlen(pStr)+1], pStr);
	}
	return NULL;
}

extern "C" {
int Q_strncasecmp(const char *, const char *, int);
double I_FloatTime(void);
void SetQdirFromPath( const char *path );
char *ExpandArg(const char *path);
char *ExpandGamePath(const char *path);
char *ExpandPath(const char *path);
void FS_InitToolFilesystem( const char *basepath, const char *game, const char *basegame );
void qprintf( const char *format, ... );
void _printf( const char *format, ... );
void    StripExtension (char *path);

qboolean verbose = qfalse;

char installDir[1024];

void Swap_Init( void );
void Cvar_Init( void );
void Cvar_Set( const char *var_name, const char *value );
void FS_InitFilesystem( void );
void FS_Shutdown( qboolean closemfp );
void Cvar_Shutdown( void );
void FreeFile( void *buffer );
void ShutdownQ3MapFileSystem( void );

}

/*
=============
qprintf
=============
*/
void qprintf( const char *format, ... ) {
	va_list argptr;

	if (!verbose)
		return;

	va_start (argptr,format);
	vprintf (format,argptr);
	va_end (argptr);

}

/*
=============
_printf
=============
*/
void _printf( const char *format, ... ) {
	va_list argptr;
	char text[4096];

	va_start (argptr,format);
	vsprintf (text, format, argptr);
	va_end (argptr);
	printf(text);
	fflush(stdout);
}

/*
=============
PreviousFolder

Returns the start of the path component in front of pos, or NULL
=============
*/
const char *PreviousFolder( const char *path, const char *pos )
{
	assert( path );

	if ( !pos )
		return NULL;

	assert( pos >= path );
	assert( *pos == '\0' || pos == path || pos[-1] == '/' );

	if ( pos == path )
		return NULL;

	do
	{
		pos--;
	} while ( pos != path && pos[-1] != '/' );

	return pos;
}

/*
=============
SetQdirFromPath
=============
*/
void SetQdirFromPath( const char *path )
{
	char	fullPath[1024];
	int		len;
	int		index;
	const char	*c;
	const char	*gameDir;

	len = GetFullPathName( path, sizeof( fullPath ), fullPath, NULL );
	if ( len <= 0 || len >= sizeof( fullPath ) )
		Error( "couldn't get full path for '%s'\n", path );
	for ( index = 0; index < len; index++ )
	{
		if ( fullPath[index] == '\\' )
			fullPath[index] = '/';
	}

	gameDir = BASEDIRNAME;
	len = I_strlen( gameDir );
	c = fullPath + strlen( fullPath );
	do
	{
		c = PreviousFolder( fullPath, c );
		if ( !c )
			Error( "No '%s' in '%s'\n", gameDir, fullPath );
	}
	while ( strnicmp( c, gameDir, len ) || ( c[len] && c[len] != '/' ) );

	c = PreviousFolder( fullPath, c );
	if ( !c || c == fullPath )
		Error( "There should be two folders below '%s' in a proper install\n", gameDir );

	len = c - fullPath;
	memcpy( installDir, fullPath, len );
	installDir[len] = 0;
	c = PreviousFolder( installDir, installDir + len );
	if ( c && !stricmp( c, "share/" ) )
	{
		strcpy( installDir + len - (sizeof( "share/" ) - 1), platformNames[targetPlatform] );
		strcat( installDir, "/" );
	}
	qprintf( "install directory: %s\n", installDir );
}

/*
=============
ReplaceDirectoryInPath
=============
*/
void ReplaceDirectoryInPath( char *path, const char *find, const char *replace )
{
	char	temp[1024];
	int		subLen;
	int		pos;
	char	*c;
	char	*end;

	int		length;

	subLen = I_strlen( find );
	for ( c = path + strlen( path ) - 1; c != path; c-- )
	{
		if ( !I_strnicmp( c, find, subLen ) )
		{
			end = c + subLen;
			length = 1;
			while ( *end && *end != '/' && *end != '\\' )
			{
				end++;
				length++;
			}
			memset( temp, 0, sizeof( temp ) );
			strncpy( temp, path, c - path );
			strcat( temp, replace );
			strcat( temp, end );
			for ( pos = 0; pos < strlen( installDir ); pos++ )
			{
				if ( temp[pos] == '\\' )
					temp[pos] = '/';
			}
			strcpy( path, temp );
		}
	}
}

/*
=============
ExpandArg
=============
*/
char *ExpandArg(const char *path)
{
	static char full[1024];

	if (path[0] != '/' && path[0] != '\\' && path[1] != ':')
	{
		Q_getwd(full);
		strcat(full, path);
	}
	else
		strcpy(full, path);
	return full;
}

/*
=============
ExpandPath
=============
*/
char *ExpandPath(const char *path)
{
	static char full[1024];

	if ( !installDir[0] )
		Error( "ExpandPath called without install dir set" );
	if (path[0] == '/' || path[0] == '\\' || path[1] == ':')
	{
		strcpy(full, path);
		return full;
	}
	sprintf(full, "%s%s", installDir, path);
	return full;
}

/*
================
I_FloatTime
================
*/
double I_FloatTime(void)
{
	static unsigned long sys_timeBase;
	unsigned long t;

	if (!sys_timeBase)
		sys_timeBase = timeGetTime();
	t = timeGetTime() - sys_timeBase;
	return t * 0.001;
}

/*
=============
Q_getwd
=============
*/
void Q_getwd (char *out)
{
	int i = 0;

#ifdef WIN32
	_getcwd (out, 256);
	strcat (out, "\\");
#else
	getcwd (out, 256);
	strcat (out, "/");
#endif
	while (out[i] != 0)
	{
		if (out[i] == '\\')
			out[i] = '/';
		i++;
	}
}

/*
=============
Com_Printf
=============
*/
void Com_Printf( int channel, const char *fmt, ... )
{
	va_list argptr;

	va_start( argptr, fmt );
	vprintf( fmt, argptr );
	va_end( argptr );
	fflush( stdout );
}

/*
=============
Com_DPrintf
=============
*/
void Com_DPrintf( int channel, const char *fmt, ... )
{
}

void Com_PrintError( int channel, const char *fmt, ... )
{
	va_list argptr;

	va_start( argptr, fmt );
	vprintf( fmt, argptr );
	va_end( argptr );
	fflush( stdout );
}

void Com_PrintWarning( int channel, const char *fmt, ... )
{
	va_list argptr;

	va_start( argptr, fmt );
	vprintf( fmt, argptr );
	va_end( argptr );
	fflush( stdout );
}
