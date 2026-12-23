/*
===========================================================================
cod2map (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/
#ifndef COD2MAP_MATERIALS_H
#define COD2MAP_MATERIALS_H

#define MTL_LAYER_LIMIT 5
#define MTL_NORMAL_LAYER_LIMIT 3
#define MATERIAL_DEFAULT_NAME "$default"

struct MaterialInfoRaw
{
	unsigned int nameOffset;
	unsigned int refImageOffset;
	unsigned char gameFlags;
	unsigned char sortKey;
	unsigned char textureAtlasRowCount;
	unsigned char textureAtlasColumnCount;
	float maxDeformMove;
	unsigned char stateFlags;
	unsigned char cameraRegion;
	unsigned short toolFlags;
	unsigned int surfaceTypeBits;
	unsigned short width;
	unsigned short height;
	float tessSize;
	int surfaceFlags;
	int contents;
};

struct MaterialRaw
{
	MaterialInfoRaw info;
	unsigned int stateBits[2];
	unsigned short textureCount;
	unsigned short literalCount;
	unsigned int techniqueSetNameOffset;
	unsigned int textureTableOffset;
	unsigned int literalTableOffset;
};

struct TechniqueSetInfo
{
	const char *name;
	int variant;
	bool hasShadowMapDepth;
	bool hasLitTechnique;
	bool hasEmissiveTechnique;
	unsigned int techniqueType;
	const char *pixelShaderName;
	const char *vertexShaderName;
};

struct MaterialRef
{
	MaterialRaw *material;
	TechniqueSetInfo *techniqueSet;
	int variant;
};

struct LayeredTechniqueSetInfo
{
	const char *name;
	const char *prefix;
	const char *layeredPrefix;
	const char *format;
};

struct MaterialTextureDefRaw
{
	unsigned int nameOffset;
	unsigned char samplerState;
	unsigned char semantic;
	unsigned char reserved[2];
	unsigned int imageNameOffset;
};

__inline const char *Material_GetString( const MaterialRaw *material, unsigned int offset )
{
	return (const char *)material + offset;
}

__inline const char *Material_GetName( const MaterialRaw *material )
{
	return Material_GetString( material, material->info.nameOffset );
}

__inline const char *Material_GetTechniqueSetName( const MaterialRaw *material )
{
	return Material_GetString( material, material->techniqueSetNameOffset );
}

__inline const MaterialTextureDefRaw *Material_GetTextureTable( const MaterialRaw *material )
{
	return (const MaterialTextureDefRaw *)( (const char *)material + material->textureTableOffset );
}

struct MaterialLiteralDefRaw
{
	unsigned int nameOffset;
	vec4_t literal;
};

__inline const MaterialLiteralDefRaw *Material_GetLiteralTable( const MaterialRaw *material )
{
	return (const MaterialLiteralDefRaw *)( (const char *)material + material->literalTableOffset );
}

int Material_GetLayerLimit( const MaterialRaw *const *layerMaterials, int layerCount, bool allowSpecialBlend );

void PrintMaterialList( void );

bool MaterialHasHigherPriority( const MaterialRaw *material0, const MaterialRaw *material1 );
int GetMaterialIndex( const MaterialRaw *material );
bool Material_HasNormalMap( const MaterialRaw *material );
MaterialRef *LoadMaterial( const char *name, int variant );

#if defined( COD2MAP_MATERIALS_CPP ) || defined( COD2MAP_TRIS_COALESCE_CPP )
static const LayeredTechniqueSetInfo layeredTechniqueSets[] =
{
	{ "l_sm_a0c0", "l_sm_", "l_[hsm|sm]_", "a0c0" },
	{ "l_sm_a0c0d0", "l_sm_", "l_[hsm|sm]_", "a0c0d0" },
	{ "l_sm_a0c0d0n0", "l_sm_", "l_[hsm|sm]_", "a0c0d0n0" },
	{ "l_sm_a0c0d0n0s0", "l_sm_", "l_[hsm|sm]_", "a0c0d0n0s0" },
	{ "l_sm_a0c0d0s0", "l_sm_", "l_[hsm|sm]_", "a0c0d0s0" },
	{ "l_sm_a0c0n0", "l_sm_", "l_[hsm|sm]_", "a0c0n0" },
	{ "l_sm_a0c0n0s0", "l_sm_", "l_[hsm|sm]_", "a0c0n0s0" },
	{ "l_sm_a0c0s0", "l_sm_", "l_[hsm|sm]_", "a0c0s0" },
	{ "l_sm_b0c0", "l_sm_", "l_[hsm|sm]_", "b0c0" },
	{ "l_sm_b0c0_sco", "l_sm_", "l_[hsm|sm]_", "b0c0_sco" },
	{ "l_sm_b0c0d0", "l_sm_", "l_[hsm|sm]_", "b0c0d0" },
	{ "l_sm_b0c0d0_sco", "l_sm_", "l_[hsm|sm]_", "b0c0d0_sco" },
	{ "l_sm_b0c0d0n0", "l_sm_", "l_[hsm|sm]_", "b0c0d0n0" },
	{ "l_sm_b0c0d0n0_sco", "l_sm_", "l_[hsm|sm]_", "b0c0d0n0_sco" },
	{ "l_sm_b0c0d0n0s0", "l_sm_", "l_[hsm|sm]_", "b0c0d0n0s0" },
	{ "l_sm_b0c0d0n0s0_sco", "l_sm_", "l_[hsm|sm]_", "b0c0d0n0s0_sco" },
	{ "l_sm_b0c0d0s0", "l_sm_", "l_[hsm|sm]_", "b0c0d0s0" },
	{ "l_sm_b0c0d0s0_sco", "l_sm_", "l_[hsm|sm]_", "b0c0d0s0_sco" },
	{ "l_sm_b0c0n0", "l_sm_", "l_[hsm|sm]_", "b0c0n0" },
	{ "l_sm_b0c0n0_sco", "l_sm_", "l_[hsm|sm]_", "b0c0n0_sco" },
	{ "l_sm_b0c0n0s0", "l_sm_", "l_[hsm|sm]_", "b0c0n0s0" },
	{ "l_sm_b0c0n0s0_sco", "l_sm_", "l_[hsm|sm]_", "b0c0n0s0_sco" },
	{ "l_sm_b0c0s0", "l_sm_", "l_[hsm|sm]_", "b0c0s0" },
	{ "l_sm_b0c0s0_sco", "l_sm_", "l_[hsm|sm]_", "b0c0s0_sco" },
	{ "l_sm_r0c0", "l_sm_", "l_[hsm|sm]_", "r0c0" },
	{ "l_sm_r0c0_sco", "l_sm_", "l_[hsm|sm]_", "r0c0_sco" },
	{ "l_sm_r0c0d0", "l_sm_", "l_[hsm|sm]_", "r0c0d0" },
	{ "l_sm_r0c0d0_sco", "l_sm_", "l_[hsm|sm]_", "r0c0d0_sco" },
	{ "l_sm_r0c0d0n0", "l_sm_", "l_[hsm|sm]_", "r0c0d0n0" },
	{ "l_sm_r0c0d0n0_sco", "l_sm_", "l_[hsm|sm]_", "r0c0d0n0_sco" },
	{ "l_sm_r0c0d0n0s0", "l_sm_", "l_[hsm|sm]_", "r0c0d0n0s0" },
	{ "l_sm_r0c0d0n0s0_sco", "l_sm_", "l_[hsm|sm]_", "r0c0d0n0s0_sco" },
	{ "l_sm_r0c0d0s0", "l_sm_", "l_[hsm|sm]_", "r0c0d0s0" },
	{ "l_sm_r0c0d0s0_sco", "l_sm_", "l_[hsm|sm]_", "r0c0d0s0_sco" },
	{ "l_sm_r0c0n0", "l_sm_", "l_[hsm|sm]_", "r0c0n0" },
	{ "l_sm_r0c0n0_sco", "l_sm_", "l_[hsm|sm]_", "r0c0n0_sco" },
	{ "l_sm_r0c0n0s0", "l_sm_", "l_[hsm|sm]_", "r0c0n0s0" },
	{ "l_sm_r0c0n0s0_sco", "l_sm_", "l_[hsm|sm]_", "r0c0n0s0_sco" },
	{ "l_sm_r0c0s0", "l_sm_", "l_[hsm|sm]_", "r0c0s0" },
	{ "l_sm_r0c0s0_sco", "l_sm_", "l_[hsm|sm]_", "r0c0s0_sco" },
	{ "l_sm_t0c0", "l_sm_", "l_[hsm|sm]_", "t0c0" },
	{ "l_sm_t0c0_sco", "l_sm_", "l_[hsm|sm]_", "t0c0_sco" },
	{ "l_sm_t0c0d0", "l_sm_", "l_[hsm|sm]_", "t0c0d0" },
	{ "l_sm_t0c0d0_sco", "l_sm_", "l_[hsm|sm]_", "t0c0d0_sco" },
	{ "l_sm_t0c0d0n0", "l_sm_", "l_[hsm|sm]_", "t0c0d0n0" },
	{ "l_sm_t0c0d0n0_sco", "l_sm_", "l_[hsm|sm]_", "t0c0d0n0_sco" },
	{ "l_sm_t0c0d0n0s0", "l_sm_", "l_[hsm|sm]_", "t0c0d0n0s0" },
	{ "l_sm_t0c0d0n0s0_sco", "l_sm_", "l_[hsm|sm]_", "t0c0d0n0s0_sco" },
	{ "l_sm_t0c0d0s0", "l_sm_", "l_[hsm|sm]_", "t0c0d0s0" },
	{ "l_sm_t0c0d0s0_sco", "l_sm_", "l_[hsm|sm]_", "t0c0d0s0_sco" },
	{ "l_sm_t0c0n0", "l_sm_", "l_[hsm|sm]_", "t0c0n0" },
	{ "l_sm_t0c0n0_sco", "l_sm_", "l_[hsm|sm]_", "t0c0n0_sco" },
	{ "l_sm_t0c0n0s0", "l_sm_", "l_[hsm|sm]_", "t0c0n0s0" },
	{ "l_sm_t0c0n0s0_sco", "l_sm_", "l_[hsm|sm]_", "t0c0n0s0_sco" },
	{ "l_sm_t0c0s0", "l_sm_", "l_[hsm|sm]_", "t0c0s0" },
	{ "l_sm_t0c0s0_sco", "l_sm_", "l_[hsm|sm]_", "t0c0s0_sco" },
	{ "unlit_multiply", NULL, NULL, "m0c0" },
};
#endif
#endif
