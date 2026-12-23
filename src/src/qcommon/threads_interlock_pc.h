/*
===========================================================================
cod2map (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/

#ifndef __THREADS_INTERLOCK_PC_H__
#define __THREADS_INTERLOCK_PC_H__

inline int Sys_InterlockedCompareExchange( volatile long *destination, int value, int comperand )
{
	int result;
	result = *destination;
	if ( result == comperand )
		*destination = value;
	return result;
}

#endif
