/*
===========================================================================
cod2map (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/

#include "../universal/q_shared.h"
#include <windows.h>

static void *g_threadValues[1][5] = { { NULL } };

/*
=============
Sys_InitMainThread
=============
*/
void Sys_InitMainThread( void )
{
}

/*
=============
Sys_IsRenderThread
=============
*/
bool Sys_IsRenderThread( void )
{
	return false;
}

/*
=============
Sys_IsMainThread
=============
*/
bool Sys_IsMainThread( void )
{
	return true;
}

/*
=============
Sys_SetValue
=============
*/
void Sys_SetValue( int valueIndex, void *data )
{
	g_threadValues[0][valueIndex] = data;
}

/*
=============
Sys_GetValue
=============
*/
void *Sys_GetValue( int valueIndex )
{
	return g_threadValues[0][valueIndex];
}
