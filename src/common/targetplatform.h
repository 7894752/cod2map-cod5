#ifndef TARGETPLATFORM_H
#define TARGETPLATFORM_H

enum { PLATFORM_VOID = 0, PLATFORM_PC = 1, PLATFORM_XENON = 2 };

#ifdef __cplusplus
extern "C" {
#endif
extern int targetPlatform;
extern const char *platformNames[4];
int PlatformSelect(const char *name);
int IsPlatformValid(void);
#ifdef __cplusplus
}
#endif

void ListPlatformCmdLineOptions(void);
#endif
