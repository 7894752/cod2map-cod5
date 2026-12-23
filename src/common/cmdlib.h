/*
===========================================================================
Copyright (C) 1999-2005 Id Software, Inc.

This file is part of Quake III Arena source code.

Quake III Arena source code is free software; you can redistribute it
and/or modify it under the terms of the GNU General Public License as
published by the Free Software Foundation; either version 2 of the License,
or (at your option) any later version.

Quake III Arena source code is distributed in the hope that it will be
useful, but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with Foobar; if not, write to the Free Software
Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA  02110-1301  USA
===========================================================================
*/

#ifndef CMDLIB_H
#define CMDLIB_H

#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#include "q_shared.h"

#ifdef _WIN32
#pragma warning(disable : 4244)
#endif

#ifdef __cplusplus
extern "C" {
#endif

double I_FloatTime( void );
void Error( const char *error, ... );
void qprintf( const char *format, ... );
void _printf( const char *format, ... );

extern qboolean verbose;
extern char qdir[1024];
void SetQdirFromPath( const char *path );
char *ExpandArg( const char *path );
void StripExtension( char *path );
FILE *SafeOpenWrite( const char *filename );
FILE *SafeOpenRead( const char *filename );
void SafeRead( FILE *f, void *buffer, int count );
void SafeWrite( FILE *f, const void *buffer, int count );
int LoadFile( const char *filename, void **bufferptr );

#ifdef __cplusplus
}
#endif

#endif
