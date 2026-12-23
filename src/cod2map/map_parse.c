/*
===========================================================================
Map parsing
===========================================================================
*/

#include "qbsp.h"
#include "../src/universal/q_parse.h"
#include <map>
#include <string>

typedef struct {
	const char	*name;
	int			flags;
} mapFlag_t;

static const mapFlag_t contentsFlags[] = {
	{ "weaponClip", CONTENTS_DETAIL | CONTENTS_CLIPSHOT | CONTENTS_MISSILECLIP },
	{ "nonColliding", CONTENTS_DETAIL | CONTENTS_NONCOLLIDING },
	{ "detail", CONTENTS_DETAIL },
	{ NULL, 0 }
};

static const mapFlag_t toolFlags[] = {
	{ "splitGeo", TOOL_SPLITGEO },
	{ "dontSplitLights", TOOL_DONTSPLITLIGHTS },
	{ NULL, 0 }
};

/*
================
ParseFlags
================
*/
static int ParseFlags( const char **data_p, const char *keyword, const mapFlag_t *table ) {
	int			flags;
	int			i;
	const char	*token;

	token = Com_Parse( data_p );
	if ( strcmp( token, keyword ) ) {
		Com_UngetToken();
		return 0;
	}

	flags = 0;
	for ( ;; ) {
		token = Com_ParseOnLine( data_p );
		if ( !token[0] ) {
			Error( "missing token for '%s'", keyword );
		}
		if ( token[0] == ';' ) {
			break;
		}
		i = 0;
		for ( ;; ) {
			if ( !table[i].name ) {
				Error( "'%s' is not a known token for '%s'", token, keyword );
			}
			if ( !strcmp( token, table[i].name ) ) {
				break;
			}
			i++;
		}
		flags |= table[i].flags;
	}
	return flags;
}

/*
================
ParseOptionalString
================
*/
void ParseOptionalString( const char **data_p, const char *keyword, const char *defaultValue, char *value ) {
	const char *token;

	token = Com_Parse( data_p );
	if ( strcmp( token, keyword ) ) {
		Com_UngetToken();
		if ( value ) {
			strcpy( value, defaultValue );
		}
	} else {
		token = Com_ParseOnLine( data_p );
		if ( value ) {
			if ( strlen( token ) ) {
				strcpy( value, token );
			} else {
				strcpy( value, defaultValue );
			}
		}
	}
}

/*
================
ParseBrushSmoothing
================
*/
void ParseBrushSmoothing( const char **data_p, char *value ) {
	ParseOptionalString( data_p, "smoothing", "smoothing_hard", value );
}

/*
================
ParsePatchSmoothing
================
*/
void ParsePatchSmoothing( const char **data_p, char *value ) {
	ParseOptionalString( data_p, "smoothing", "smoothing_smooth", value );
}

/*
================
ParseLayer
================
*/
void ParseLayer( const char **data_p, char *value ) {
	ParseOptionalString( data_p, "layer", "000_Global", value );
}

/*
================
SkipMapHeader
================
*/
void SkipMapHeader( const char **data_p ) {
	const char *token;

	for ( ;; ) {
		token = Com_Parse( data_p );
		if ( !*data_p ) break;
		if ( token[0] == '{' ) break;
		if ( !token ) break;
		token = Com_ParseOnLine( data_p );
	}
	Com_UngetToken();
}

/*
================
ParseContentsFlags
================
*/
int ParseContentsFlags( const char **data_p ) {
	return ParseFlags( data_p, "contents", contentsFlags );
}

/*
================
ParseToolFlags
================
*/
int ParseToolFlags( const char **data_p ) {
	return ParseFlags( data_p, "toolFlags", toolFlags );
}

/*
================
BeginMapParse
================
*/
void BeginMapParse( const char *filename ) {
	Com_BeginParseSession( filename );
	Com_SetSpaceDelimited( qfalse );
	Com_SetParseNegativeNumbers( qtrue );
}

/*
================
EndMapParse
================
*/
void EndMapParse( void ) {
	Com_EndParseSession();
}

typedef std::pair<int, std::string> PrefabColorKey;
typedef std::map<PrefabColorKey, std::string> PrefabColorMap;

static int prefabColorCounts[256];
static PrefabColorMap prefabColors;

static void GetUniquePrefabColor( const char *token, char *color, int *index )
{
	*color = token[0];
	*index = prefabColorCounts[*color];
	prefabColorCounts[*color]++;
}

extern "C" void UpdatePrefabColors( epair_t *epairs, int prefabIndex, const char *key )
{
	const char *epairVal;
	char *buf;
	char *token;
	char result[1024];
	char color;
	int colorCode;
	char colorStr[MAX_KEY];
	epairVal = ValueForKey( epairs, key );
	if ( !epairVal[0] ) return;
	buf = _strdup( epairVal );
	result[0] = 0;
	token = strtok( buf, " " );
	while ( token )
	{
		PrefabColorKey colorKey;
		PrefabColorMap::iterator mapIter;
		colorKey.first = prefabIndex;
		colorKey.second = token;
		mapIter = prefabColors.find( colorKey );
		if ( mapIter == prefabColors.end() )
		{

			GetUniquePrefabColor( token, &color, &colorCode );
			_snprintf( colorStr, sizeof( colorStr ), "%c%i ", color, colorCode );
			prefabColors[colorKey] = colorStr;
			strcat( result, colorStr );
		}
		else
		{
			strcat( result, mapIter->second.c_str() );
		}
		token = strtok( NULL, " " );
	}
	EPairList_SetKeyValue( epairs, key, result );
	free( buf );
}
