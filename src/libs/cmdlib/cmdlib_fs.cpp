/*
===========================================================================
cod2map (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/
// Tool file system bootstrap.

void Swap_Init( void );
void Dvar_Init( void );
void Dvar_Shutdown( void );
void Dvar_SetStringByName( const char *dvarName, const char *string );
void FS_InitFilesystem( void );
void FS_Shutdown( int closemfp );

/*
=============
FS_InitToolFilesystem
=============
*/
extern "C" void FS_InitToolFilesystem( const char *basepath, const char *game, const char *basegame )
{
	Swap_Init();
	Dvar_Init();
	if ( basepath )
		Dvar_SetStringByName( "fs_basepath", basepath );
	if ( basegame )
		Dvar_SetStringByName( "fs_basegame", basegame );
	if ( game )
		Dvar_SetStringByName( "fs_game", game );
	FS_InitFilesystem();
}

/*
=============
ShutdownQ3MapFileSystem
=============
*/
extern "C" void ShutdownQ3MapFileSystem( void )
{
	FS_Shutdown( 1 );
	Dvar_Shutdown();
}
