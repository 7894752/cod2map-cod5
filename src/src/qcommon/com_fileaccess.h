#ifndef FILE_WRAPPER_H
#define FILE_WRAPPER_H

#include <stdio.h>

#define FS_SEEK_CUR 0
#define FS_SEEK_END 1
#define FS_SEEK_SET 2

#ifdef __cplusplus
extern "C" {
#endif

__inline int FS_IsSeparator( char c )
{
	return c == '/' || c == '\\';
}

__inline int FileWrapper_Seek(void *h, long offset, long origin)
{
	int crtOrigin;
	switch (origin) {
	case FS_SEEK_CUR: crtOrigin = SEEK_CUR; break;
	case FS_SEEK_END: crtOrigin = SEEK_END; break;
	case FS_SEEK_SET: crtOrigin = SEEK_SET; break;
	default:
#ifdef assertFail
		assertFail( va( "Bad origin %i in FS_Seek", origin ) );
#endif
		return 0;
	}
	return fseek((FILE *)h, offset, crtOrigin);
}

__inline int FileWrapper_GetFileSize(void *h)
{
	long position;
	long length;
	position = ftell((FILE *)h);
	fseek((FILE *)h, 0, SEEK_END);
	length = ftell((FILE *)h);
	fseek((FILE *)h, position, SEEK_SET);
	return length;
}

#ifdef __cplusplus
}
#endif

#endif
