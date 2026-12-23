/*
===========================================================================
cod2map (Call of Duty: World at War) - file system interface.
===========================================================================
*/

#ifndef __FILE_SYSTEM_H__
#define __FILE_SYSTEM_H__

enum fsMode_t
{
	FS_READ,
	FS_WRITE,
	FS_APPEND,
	FS_APPEND_SYNC
};

int FS_FOpenFileByMode( const char *qpath, int *f, fsMode_t mode );
int FS_Read( void *buffer, int len, int f );
void FS_FCloseFile( int h );

#endif
