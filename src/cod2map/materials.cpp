/*
===========================================================================
cod2map (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/
#include "../common/cmdlib.h"
#include "../common/q_shared.h"
#include "../src/universal/assertive.h"
#define COD2MAP_MATERIALS_CPP
#include "materials.h"
#include <limits.h>
#include "../common/bspfile.h"
#include "../src/universal/surfaceflags.h"
#include <ctype.h>
#include "../src/universal/com_math.h"

#define MAX_MATERIALS 4096
#define MAX_TECHNIQUE_SETS 4096

#include <algorithm>

static TechniqueSetInfo techniqueSets[MAX_TECHNIQUE_SETS] = { 0 };
static int techniqueSetCount = 0;
static int materialCount = 0;
static MaterialRef materials[MAX_MATERIALS] = { 0 };
float subdivisions = 0;

extern "C" int FS_ReadFile( const char *qpath, void **buffer );
extern "C" void FS_FreeFile( void *buffer );

int CompareMaterialNames( const void *a, const void *b );
static bool CompareMaterials( const MaterialRef &mat0, const MaterialRef &mat1 );
static unsigned int Material_GetDepthSortType( const MaterialRef &material );
static const char *Material_FindTexture( const MaterialRaw *material, const char *name );
static const char *FindTechniqueKey( const char *text, const char *key );
static bool Material_UsesPolygonOffset( const MaterialRaw *material );
static const LayeredTechniqueSetInfo *Material_FindLayeredTechniqueSet( const MaterialRaw *material );

static void PrintLayeredMaterialName( const char *mtlName )
{
	const char *nameIter;
	int materialIndex;
	assertWithString( mtlName[0] == '*' && isdigit( mtlName[1] ), mtlName );
	nameIter = mtlName + 1;
	for ( ;; )
	{
		materialIndex = 0;
		do
		{
			materialIndex = materialIndex * 10 + *nameIter - '0';
			nameIter++;
		} while ( isdigit( *nameIter ) );
		printf( "        %s\n", dshaders[materialIndex].material );
		if ( *nameIter == 'n' )
			nameIter++;
		if ( !*nameIter )
			return;
		assert( *nameIter == '_' );
		nameIter++;
	}
}

int CompareMaterialNames( const void *a, const void *b )
{
	const char *name0 = *(const char *const *)a;
	const char *name1 = *(const char *const *)b;
	if ( name0[0] == '*' )
	{
		if ( name1[0] != '*' )
			return 1;
	}
	else if ( name1[0] == '*' )
		return -1;
	return _stricmp( name0, name1 );
}

void PrintMaterialList( void )
{
	const char *mtlNames[MAX_MAP_MATERIALS];
	int i;
	for ( i = 0; i < numShaders; i++ )
		mtlNames[i] = dshaders[i].material;
	qsort( mtlNames, numShaders, sizeof( mtlNames[0] ), CompareMaterialNames );
	printf( "\n\nMaterial list:\n" );
	for ( i = 0; i < numShaders; i++ )
	{
		printf( "%4i: %s\n", i + 1, mtlNames[i] );
		if ( mtlNames[i][0] == '*' )
			PrintLayeredMaterialName( mtlNames[i] );
	}
}

void SortMaterials( void )
{
	std::sort( materials, materials + materialCount, CompareMaterials );
}

static unsigned int Material_GetDepthSortType( const MaterialRef &material )
{
	if ( !( material.material->stateBits[1] & 0x30 ) )
		return 3;
	return material.techniqueSet->techniqueType;
}

static bool CompareMaterials( const MaterialRef &mat0, const MaterialRef &mat1 )
{
	const TechniqueSetInfo *techSet[2];
	int comparison;
	bool hasLightmap[2];
	unsigned int depthSortType[2];
	const char *techSetName[2];
	const char *materialName[2];

	techSet[0] = mat0.techniqueSet;
	techSet[1] = mat1.techniqueSet;
	if ( mat0.material == mat1.material )
		return false;
	if ( techSet[0]->hasLitTechnique != techSet[1]->hasLitTechnique )
		return techSet[0]->hasLitTechnique;
	hasLightmap[0] = ( mat0.material->info.gameFlags & 2 ) != 0;
	hasLightmap[1] = ( mat1.material->info.gameFlags & 2 ) != 0;
	if ( techSet[1]->hasLitTechnique )
	{
		assert( !techSet[0]->hasEmissiveTechnique );
		assert( !techSet[1]->hasEmissiveTechnique );
		comparison = mat0.material->info.sortKey - mat1.material->info.sortKey;
		if ( comparison )
			return comparison < 0;
		if ( hasLightmap[0] != hasLightmap[1] )
			return hasLightmap[0];
	}
	else
	{
		assert( !hasLightmap[0] );
		assert( !hasLightmap[1] );
		if ( techSet[0]->hasEmissiveTechnique != techSet[1]->hasEmissiveTechnique )
			return techSet[0]->hasEmissiveTechnique;
		comparison = mat0.material->info.sortKey - mat1.material->info.sortKey;
		if ( comparison )
			return comparison < 0;
	}
	depthSortType[0] = Material_GetDepthSortType( mat0 );
	depthSortType[1] = Material_GetDepthSortType( mat1 );
	if ( depthSortType[0] != depthSortType[1] )
		return depthSortType[0] < depthSortType[1];
	if ( techSet[0] != techSet[1] )
	{
		comparison = strcmp( techSet[0]->pixelShaderName, techSet[1]->pixelShaderName );
		if ( comparison )
			return comparison < 0;
		comparison = strcmp( techSet[0]->vertexShaderName, techSet[1]->vertexShaderName );
		if ( comparison )
			return comparison < 0;
		techSetName[0] = Material_GetTechniqueSetName( mat0.material );
		techSetName[1] = Material_GetTechniqueSetName( mat1.material );
		comparison = strcmp( techSetName[0], techSetName[1] );
		assert( comparison );
		return comparison < 0;
	}
	materialName[0] = Material_GetName( mat0.material );
	materialName[1] = Material_GetName( mat1.material );
	comparison = strcmp( materialName[0], materialName[1] );
	assert( comparison );
	return comparison < 0;
}

bool MaterialHasHigherPriority( const MaterialRaw *material0, const MaterialRaw *material1 )
{
	int i;
	for ( i = 0; i < materialCount; i++ )
	{
		if ( materials[i].material == material0 )
			return true;
		if ( materials[i].material == material1 )
			return false;
	}
	sanityCheckFail( "inconceivable" );
	return false;
}

int GetMaterialIndex( const MaterialRaw *material )
{
	int i;
	for ( i = 0; i < materialCount; i++ )
	{
		if ( materials[i].material == material )
			return i;
	}
	sanityCheckFail( "inconceivable" );
	return INT_MAX;
}

static MaterialRef *FindMaterial( const char *name, int variant )
{
	const char *materialName;
	for ( int i = 0; i < materialCount; i++ )
	{
		if ( materials[i].variant != variant )
			continue;
		materialName = Material_GetName( materials[i].material );
		if ( !strcmp( name, materialName ) )
			return &materials[i];
	}
	return NULL;
}

static const char *Material_FindTexture( const MaterialRaw *material, const char *name )
{
	const MaterialTextureDefRaw *textures;
	int i;
	textures = Material_GetTextureTable( material );
	for ( i = 0; i < material->textureCount; i++ )
	{
		const char *textureName = Material_GetString( material, textures[i].nameOffset );
		if ( !strcmp( textureName, name ) )
			return Material_GetString( material, textures[i].imageNameOffset );
	}
	return NULL;
}

bool Material_HasDetailMap( const MaterialRaw *material )
{
	return Material_FindTexture( material, "detailMap" ) != NULL;
}

bool Material_HasNormalMap( const MaterialRaw *material )
{
	const char *normalMap;
	normalMap = Material_FindTexture( material, "normalMap" );
	return normalMap && strcmp( normalMap, "$identitynormalmap" );
}

bool Material_HasSpecularMap( const MaterialRaw *material )
{
	return Material_FindTexture( material, "specularMap" ) != NULL;
}

static const char *FindTechniqueKey( const char *text, const char *key )
{
	return strstr( text, key );
}

static bool ReadTechniqueName( const char *text, const char *key, char *name )
{
	const char *start;
	const char *end;
	int length;
	start = FindTechniqueKey( text, key );
	if ( !start )
		return false;
	end = strchr( start, ';' );
	assert( end );
	start = end;
	while ( isalnum( start[-1] ) || start[-1] == '_' )
		start--;
	length = end - start;
	memcpy( name, start, length );
	name[length] = '\0';
	return true;
}

static const char *ReadTechniqueString( const char *text, const char *key )
{
	const char *found;
	const char *start;
	const char *end;
	int length;
	char value[64];
	found = strstr( text, key );
	if ( !found )
		return "";
	found = strchr( found, '"' );
	if ( !found )
		return "";
	start = found + 1;
	end = strchr( start, '"' );
	if ( !end )
		return "";
	length = I_min( end - start, sizeof( value ) - 1 );
	memcpy( value, start, length );
	value[length] = '\0';
	return _strdup( value );
}

static void ReadTechniqueShaders( TechniqueSetInfo *info, const char *text, const char *key )
{
	char filename[1024];
	char techniqueName[MAX_QPATH];
	char *techniqueText;
	ReadTechniqueName( text, key, techniqueName );
	sprintf( filename, "techniques/%s.tech", techniqueName );
	if ( FS_ReadFile( filename, (void **)&techniqueText ) < 0 )
	{
		info->pixelShaderName = "";
		info->vertexShaderName = "";
	}
	else
	{
		info->pixelShaderName = ReadTechniqueString( techniqueText, "pixelShader" );
		info->vertexShaderName = ReadTechniqueString( techniqueText, "vertexShader" );
		FS_FreeFile( techniqueText );
	}
}

static unsigned int ReadTechniqueType( const char *text )
{
	char depthTechnique[MAX_QPATH];
	char floatZTechnique[MAX_QPATH];
	if ( !ReadTechniqueName( text, "\"depth prepass\":", depthTechnique ) )
	{
		if ( ReadTechniqueName( text, "build floatz", floatZTechnique ) )
			return 2;
		return 3;
	}
	if ( !strcmp( depthTechnique, "zprepass" ) )
		return 0;
	return 1;
}

static const char *techsetPrefix[] = { "", "m_", "mc_", "w_", "wc_" };

static void ReadTechniqueSetInfo( TechniqueSetInfo *info, int variant )
{
	char filename[1024];
	char *text;
	Com_sprintf( filename, sizeof( filename ), "techsets/%s%s.techset", techsetPrefix[variant], info->name );
	if ( FS_ReadFile( filename, (void **)&text ) < 0 )
	{
		info->hasShadowMapDepth = false;
		info->hasLitTechnique = false;
		info->hasEmissiveTechnique = false;
		info->techniqueType = 3;
		info->pixelShaderName = "";
		info->vertexShaderName = "";
		return;
	}
	assert( !strchr( text, '/' ) );
	info->hasShadowMapDepth = FindTechniqueKey( text, "\"build shadowmap depth\":" ) != NULL;
	info->hasLitTechnique = FindTechniqueKey( text, "\"lit\":" ) != NULL;
	info->hasEmissiveTechnique = FindTechniqueKey( text, "\"emissive\":" ) != NULL;
	info->techniqueType = ReadTechniqueType( text );
	if ( info->hasLitTechnique )
		ReadTechniqueShaders( info, text, "\"lit\":" );
	else if ( info->hasEmissiveTechnique )
		ReadTechniqueShaders( info, text, "\"emissive\":" );
	else
	{
		info->pixelShaderName = "";
		info->vertexShaderName = "";
	}
	FS_FreeFile( text );
}

static TechniqueSetInfo *LoadTechniqueSetInfo( const char *name, int variant )
{
	int i;
	TechniqueSetInfo *info;
	for ( i = 0; i < techniqueSetCount; i++ )
	{
		if ( techniqueSets[i].variant != variant )
			continue;
		if ( !strcmp( name, techniqueSets[i].name ) )
			return &techniqueSets[i];
	}
	info = &techniqueSets[techniqueSetCount];
	techniqueSetCount++;
	info->name = name;
	info->variant = variant;
	ReadTechniqueSetInfo( info, variant );
	return info;
}

MaterialRef *LoadMaterial( const char *name, int variant )
{
	MaterialRef *entry;
	char matPath[1024];
	MaterialRaw *rawMat;
	int readSize;
	bool isDefault;

	entry = FindMaterial( name, variant );
	if ( entry )
		return entry;
	isDefault = !strcmp( name, "$default" );
	sprintf( matPath, "materials/%s", name );
	readSize = FS_ReadFile( matPath, (void **)&rawMat );
	if ( readSize < 0 )
	{
		if ( isDefault )
			Error( "Cannot find material '$default'" );
		printf( "Material '%s' is missing\n", name );
		return LoadMaterial( "$default", variant );
	}
	if ( readSize < sizeof( MaterialRaw ) )
	{
		if ( isDefault )
			Error( "Material '$default' is corrupt" );
		printf( "Material '%s' is corrupt\n", name );
		return LoadMaterial( "$default", variant );
	}
	entry = &materials[materialCount];
	entry->material = rawMat;
	entry->variant = variant;
	entry->techniqueSet = LoadTechniqueSetInfo( Material_GetTechniqueSetName( rawMat ), variant );
	materialCount++;
	return entry;
}

static bool Material_UsesPolygonOffset( const MaterialRaw *material )
{
	return ( material->stateBits[1] & 0x30 ) != 0;
}

bool Material_UsesShadowMapDepth( const MaterialRaw *material )
{
	int i;
	if ( material->info.surfaceFlags & SURF_SKY )
		return false;
	if ( Material_UsesPolygonOffset( material ) )
		return false;
	for ( i = 0; i < materialCount; i++ )
	{
		if ( materials[i].material == material )
			return materials[i].techniqueSet->hasShadowMapDepth;
	}
	sanityCheckFail( "inconceivable" );
	return false;
}

bool Material_AllowsShadowCasting( const MaterialRaw *material )
{
	if ( material->info.toolFlags & TOOL_LIGHTPORTAL )
		return true;
	if ( ( material->info.toolFlags & 0x70 ) != 0x10 )
		return false;
	if ( material->info.surfaceFlags & SURF_NOCASTSHADOW )
		return false;
	return true;
}

static const LayeredTechniqueSetInfo *Material_FindLayeredTechniqueSet( const MaterialRaw *material )
{
	const char *name;
	int lowIndex;
	int highIndex;
	int mid;
	int comparison;
	name = Material_GetTechniqueSetName( material );
	lowIndex = 0;
	highIndex = ARRAY_COUNT( layeredTechniqueSets );
	do
	{
		mid = ( lowIndex + highIndex ) / 2;
		comparison = I_strcmp( name, layeredTechniqueSets[mid].name );
		if ( comparison < 0 )
			highIndex = mid;
		else if ( comparison > 0 )
			lowIndex = mid + 1;
		else
			return &layeredTechniqueSets[mid];
	} while ( lowIndex < highIndex );
	return NULL;
}

bool Material_HasLayeredTechniqueSet( const MaterialRaw *material )
{
	return Material_FindLayeredTechniqueSet( material ) != NULL;
}

int Material_GetLayerLimit( const MaterialRaw *const *layerMaterials, int layerCount, bool allowSpecialBlend )
{
	const LayeredTechniqueSetInfo *info[MTL_LAYER_LIMIT];
	bool hasNormalMaps[MTL_LAYER_LIMIT];
	int normalMapCount;
	int layerIndex;
	if ( layerCount == 1 )
		return 1;
	assertRange( layerCount, 2, MTL_LAYER_LIMIT );
	if ( !allowSpecialBlend )
	{
		if ( ( layerMaterials[0]->info.toolFlags & 0x70 ) == 0x70 )
			return 1;
		for ( layerIndex = 1; layerIndex < layerCount; layerIndex++ )
		{
			if ( ( layerMaterials[layerIndex]->info.toolFlags & 0x70 ) != 0x70 )
				continue;
			layerCount = layerIndex;
			if ( layerCount == 1 )
				return 1;
			break;
		}
	}
	info[0] = Material_FindLayeredTechniqueSet( layerMaterials[0] );
	if ( !info[0] )
		return 1;
	if ( info[0]->format[0] == 'm' )
		return 1;
	hasNormalMaps[0] = strchr( info[0]->format, 'n' ) != NULL;
	normalMapCount = hasNormalMaps[0] ? 1 : 0;
	for ( layerIndex = 1; layerIndex < layerCount; layerIndex++ )
	{
		info[layerIndex] = Material_FindLayeredTechniqueSet( layerMaterials[layerIndex] );
		if ( !info[layerIndex] )
			return layerIndex;
		if ( info[layerIndex]->format[0] == 'm' && info[0]->format[0] != 'r' )
			return layerIndex;
		hasNormalMaps[layerIndex] = strchr( info[layerIndex]->format, 'n' ) != NULL;
		if ( hasNormalMaps[layerIndex] )
		{
			if ( layerIndex >= 3 )
				return layerIndex;
			normalMapCount++;
			if ( normalMapCount == 3 )
				return layerIndex + 1;
		}
	}
	return layerCount;
}
