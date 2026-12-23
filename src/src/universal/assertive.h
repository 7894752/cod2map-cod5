/*
===========================================================================
cod2map (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/

#ifndef ASSERTIVE_H
#define ASSERTIVE_H

#ifdef __cplusplus
extern "C" {
#endif
void MyAssertHandler( const char *filename, int line, int type, const char *fmt, ... );
extern int alwaysfails;
#ifdef __cplusplus
}
#endif

#ifdef _DEBUG

#undef assert
#define assert( expr ) if ( expr ) {} else MyAssertHandler( __FILE__, __LINE__, 0, "%s", #expr )

#define sanityCheck( expr ) if (expr) {} else MyAssertHandler( __FILE__, __LINE__, 1, "%s", #expr )

#define assertRange( value, minimum, maximum ) (((value) >= (minimum) && (value) <= (maximum)) ? (void)0 : MyAssertHandler( __FILE__, __LINE__, 0, #value " not in [" #minimum ", " #maximum "]\n\t%i not in [%i, %i]", value, minimum, maximum ))

#define sanityCheckRange( value, minimum, maximum ) (((value) >= (minimum) && (value) <= (maximum)) ? (void)0 : MyAssertHandler( __FILE__, __LINE__, 1, #value " not in [" #minimum ", " #maximum "]\n\t%i not in [%i, %i]", value, minimum, maximum ))

#define assertFloatRange( value, minimum, maximum ) (((minimum) <= (value) && (value) <= (maximum)) ? (void)0 : MyAssertHandler( __FILE__, __LINE__, 0, #value " not in [" #minimum ", " #maximum "]\n\t%g not in [%g, %g]", (double)(value), (double)(minimum), (double)(maximum) ))

#define ARRAY_COUNT( array ) (sizeof( array ) / (sizeof( array[0] ) * (sizeof( array ) != 4 || sizeof( array[0] ) <= 4)))

#define assertWithDouble_( expr, value ) ( (expr) ? (void)0 : MyAssertHandler( __FILE__, __LINE__, 0, "%s\n\t(" #value ") = %lg", #expr, value ) )
#define assertWithDouble( expr, value ) assertWithDouble_( (expr), value )

#define assertWithInt_( expr, value ) if (expr) {} else MyAssertHandler( __FILE__, __LINE__, 0, "%s\n\t(" #value ") = %i", #expr, value )
#define assertWithInt( expr, value ) assertWithInt_( (expr), value )
#define vassert( expr, fmt, ... ) if (expr) {} else MyAssertHandler( __FILE__, __LINE__, 0, "%s\n\t" fmt, #expr, __VA_ARGS__ )
#define vsanityCheck( expr, fmt, ... ) if (expr) {} else MyAssertHandler( __FILE__, __LINE__, 1, "%s\n\t" fmt, #expr, __VA_ARGS__ )
#define assertMsg( expr, ... ) if (expr) {} else MyAssertHandler( __FILE__, __LINE__, 0, #expr "\n\t" __VA_ARGS__ )
#define assertFail( msg ) if (alwaysfails) {} else MyAssertHandler( __FILE__, __LINE__, 0, msg )

#define assertWithFloat_( expr, value ) if (expr) {} else MyAssertHandler( __FILE__, __LINE__, 0, "%s\n\t(" #value ") = %g", #expr, value )
#define assertWithFloat( expr, value ) assertWithFloat_( (expr), value )
#define sanityCheckMsg( expr, ... ) if (expr) {} else MyAssertHandler( __FILE__, __LINE__, 1, #expr "\n\t" __VA_ARGS__ )
#define sanityCheckFloatGt( a, b ) if ( (double)(a) > (double)(b) ) {} else MyAssertHandler( __FILE__, __LINE__, 1, #a " > " #b "\n\t%g, %g", (double)(a), (double)(b) )
#define sanityCheckFail( msg ) if (alwaysfails) {} else MyAssertHandler( __FILE__, __LINE__, 1, msg )

#define sanityCheckWithInt_( expr, value ) if (expr) {} else MyAssertHandler( __FILE__, __LINE__, 1, "%s\n\t(" #value ") = %i", #expr, value )
#define sanityCheckWithInt( expr, value ) sanityCheckWithInt_( (expr), value )
#define sanityCheckWithFloat_( expr, value ) if (expr) {} else MyAssertHandler( __FILE__, __LINE__, 1, "%s\n\t(" #value ") = %g", #expr, value )
#define sanityCheckWithFloat( expr, value ) sanityCheckWithFloat_( (expr), value )

#define assertWithString_( expr, value ) if (expr) {} else MyAssertHandler( __FILE__, __LINE__, 0, "%s\n\t(" #value ") = %s", #expr, value )
#define assertWithString( expr, value ) assertWithString_( (expr), value )
#define bcassert( index, size ) if ((unsigned)(index) < (unsigned)(size)) {} else MyAssertHandler( __FILE__, __LINE__, 0, #index " doesn't index " #size "\n\t%i not in [0, %i)", index, size )
#define bcsanityCheck( index, size ) if ((unsigned)(index) < (unsigned)(size)) {} else MyAssertHandler( __FILE__, __LINE__, 1, #index " doesn't index " #size "\n\t%i not in [0, %i)", index, size )

#else

#undef assert
#define ASSERT_OFF( expr ) ((void)0)
#define assert( expr ) ASSERT_OFF( expr )
#define sanityCheck( expr ) ASSERT_OFF( expr )
#define assertRange( value, minimum, maximum ) ((void)0)
#define sanityCheckRange( value, minimum, maximum ) ((void)0)
#define assertFloatRange( value, minimum, maximum ) ((void)0)
#define ARRAY_COUNT( array ) (sizeof( array ) / (sizeof( array[0] ) * (sizeof( array ) != 4 || sizeof( array[0] ) <= 4)))
#define assertWithDouble( expr, value ) ASSERT_OFF( expr )
#define assertWithInt( expr, value ) ASSERT_OFF( expr )
#define vassert( expr, fmt, ... ) ASSERT_OFF( expr )
#define vsanityCheck( expr, fmt, ... ) ASSERT_OFF( expr )
#define assertMsg( expr, ... ) ASSERT_OFF( expr )
#define assertFail( msg ) ((void)0)
#define assertWithFloat( expr, value ) ASSERT_OFF( expr )
#define sanityCheckMsg( expr, ... ) ASSERT_OFF( expr )
#define sanityCheckFloatGt( a, b ) ((void)0)
#define sanityCheckFail( msg ) ((void)0)
#define sanityCheckWithInt( expr, value ) ASSERT_OFF( expr )
#define sanityCheckWithFloat( expr, value ) ASSERT_OFF( expr )
#define assertWithString( expr, value ) ASSERT_OFF( expr )
#define bcassert( index, size ) ((void)0)
#define bcsanityCheck( index, size ) ((void)0)

#endif

#ifdef __cplusplus
template< class Type >
inline Type truncate_cast( int i ) {
	assertMsg( i == static_cast< Type >( i ), "%i, %i", i, static_cast< Type >( i ) );
	return static_cast< Type >( i );
}
#endif

#endif
