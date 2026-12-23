/*
===========================================================================
Target platform selection (-platform option).
===========================================================================
*/
#include <stdio.h>
#include "cmdlib.h"
#include <string.h>
#include "../src/universal/assertive.h"

extern "C"
{
	const char *platformNames[4] = {0, "pc", "xenon", "ps3"};
	int targetPlatform = 0;
}

/*
=============
PlatformSelect
=============
*/
extern "C" int PlatformSelect(const char *name)
{
	assert( name );
	for (int i = 0; i < 4; ++i)
	{
		if (!platformNames[i])
			continue;
		if (_stricmp(name, platformNames[i]))
			continue;

		if (targetPlatform && targetPlatform != i)
		{
			Error("Error: Target platform already set as %s, trying to set again as %s\n",
				platformNames[targetPlatform], platformNames[i]);
			return 0;
		}
		targetPlatform = i;
		return 1;
	}
	return 0;
}

/*
=============
ListPlatformCmdLineOptions
=============
*/
void ListPlatformCmdLineOptions()
{
	for (int i = 0; i < 4; ++i)
	{
		if (platformNames[i])
			printf("  %s\n", platformNames[i]);
	}
}

/*
=============
IsPlatformValid
=============
*/
extern "C" int IsPlatformValid()
{
	if (targetPlatform)
		return 1;
	printf("No platform specified.  '-platform' must be set using one of the following:\n");
	ListPlatformCmdLineOptions();
	return 0;
}
