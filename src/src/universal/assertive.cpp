/*
===========================================================================
cod2map (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#include "assertive.h"
#include "q_shared.h"
#include "com_math.h"

int alwaysfails = 0;
static bool shouldQuitOnError = false;
int marker_assertive;

void FixWindowsDesktop()
{
	HWND hwndDesktop;
	HDC hdc;
	WORD ramp[3][256];
	WORD i;

	ChangeDisplaySettingsA( NULL, 0 );
	hwndDesktop = GetDesktopWindow();
	hdc = GetDC( hwndDesktop );
	for ( i = 0; i < 256; i++ )
	{
		ramp[0][i] = 257 * i;
		ramp[1][i] = 257 * i;
		ramp[2][i] = 257 * i;
	}
	SetDeviceGammaRamp( hdc, ramp );
	ReleaseDC( hwndDesktop, hdc );
}

/*
=============
DoStackTrace

Stack traces are only collected by debug builds.
=============
*/
int DoStackTrace( char *msg, int skipCount, int type )
{
	return 0;
}

void RefreshQuitOnErrorCondition()
{
	shouldQuitOnError = false;
}

bool QuitOnError()
{
	RefreshQuitOnErrorCondition();
	return shouldQuitOnError;
}

void OutOfMemory( const char *file, int line )
{
	Com_Printf( CON_CHANNEL_SYSTEM, "Out of memory: filename '%s', line %d\n", file, line );
	exit( -1 );
}
