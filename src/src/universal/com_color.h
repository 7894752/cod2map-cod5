/*
===========================================================================
Colour packing helpers (bytes and floats).
===========================================================================
*/
#ifndef COM_COLOR_H
#define COM_COLOR_H

#include "com_math.h"

inline void Byte4Copy( const unsigned char from[4], unsigned char to[4] )
{
	*(int *)to = *(const int *)from;
}

inline bool Byte4Compare( const unsigned char a[4], const unsigned char b[4] )
{
	return *(const int *)a == *(const int *)b;
}

__inline void Byte4SetRgba( unsigned char rgba[4], unsigned char r, unsigned char g, unsigned char b, unsigned char a )
{
	unsigned int color = r | (g << 8) | (b << 16) | (a << 24);
	*(unsigned int *)rgba = color;
}

__inline void Byte4SetBgra( unsigned char bgra[4], unsigned char r, unsigned char g, unsigned char b, unsigned char a )
{
	unsigned int color = b | (g << 8) | (r << 16) | (a << 24);
	*(unsigned int *)bgra = color;
}

__inline void Byte4CopyRgbaToVertexColor( const unsigned char from[4], unsigned char to[4] )
{
	Byte4SetBgra( to, from[0], from[1], from[2], from[3] );
}

__inline unsigned char ByteFromFloatColor( float from )
{
	return I_max( 0, I_min( 255, FastRound( from * 255.0 ) ) );
}

__inline void Byte4PackVertexColor( const vec4_t from, unsigned char to[4] )
{
	to[2] = ByteFromFloatColor( from[0] );
	to[1] = ByteFromFloatColor( from[1] );
	to[0] = ByteFromFloatColor( from[2] );
	to[3] = ByteFromFloatColor( from[3] );
}

#endif
