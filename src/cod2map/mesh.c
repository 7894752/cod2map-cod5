#include "qbsp.h"
#include "../src/universal/com_math.h"
#include "../common/q_shared.h"

/*
===============================================================

MESH SUBDIVISION

===============================================================
*/

static drawVert_t expand[MAX_EXPANDED_AXIS][MAX_EXPANDED_AXIS];

const int	neighbors[8][2] = {
	{0,1}, {1,1}, {1,0}, {1,-1}, {0,-1}, {-1,-1}, {-1,0}, {-1,1}
};

/*
============
LerpDrawVert
============
*/
void LerpDrawVert( drawVert_t *a, drawVert_t *b, drawVert_t *out ) {
	out->xyz[0] = 0.5f * (a->xyz[0] + b->xyz[0]);
	out->xyz[1] = 0.5f * (a->xyz[1] + b->xyz[1]);
	out->xyz[2] = 0.5f * (a->xyz[2] + b->xyz[2]);

	out->st[0] = 0.5f * (a->st[0] + b->st[0]);
	out->st[1] = 0.5f * (a->st[1] + b->st[1]);

	out->lightmap[0] = 0.5f * (a->lightmap[0] + b->lightmap[0]);
	out->lightmap[1] = 0.5f * (a->lightmap[1] + b->lightmap[1]);

	out->color[0] = (a->color[0] + b->color[0]) >> 1;
	out->color[1] = (a->color[1] + b->color[1]) >> 1;
	out->color[2] = (a->color[2] + b->color[2]) >> 1;
	out->color[3] = (a->color[3] + b->color[3]) >> 1;
}

#define MAX_CACHED_MESHES 16
static mesh_t	*cachedMeshes[MAX_CACHED_MESHES] = { 0 };

/*
=============
FreeMesh

Keeps the mesh for the next CopyMesh, emptying the cache when it is full
=============
*/
void FreeMesh( mesh_t *mesh ) {
	int		i;

	for ( i = 0 ; i < MAX_CACHED_MESHES ; i++ ) {
		if ( !cachedMeshes[i] ) {
			cachedMeshes[i] = mesh;
			return;
		}
	}

	for ( i = 0 ; i < MAX_CACHED_MESHES ; i++ ) {
		free( cachedMeshes[i] );
		cachedMeshes[i] = NULL;
	}
}

/*
=============
CopyMesh
=============
*/
mesh_t *CopyMesh( mesh_t *mesh ) {
	mesh_t	*out;
	int		size;
	int		i;

	out = NULL;
	for ( i = 0 ; i < MAX_CACHED_MESHES ; i++ ) {
		mesh_t *cached = cachedMeshes[i];
		if ( cached && cached->width == mesh->width && cached->height == mesh->height ) {
			out = cached;
			cachedMeshes[i] = NULL;
			break;
		}
	}

	size = mesh->width * mesh->height * sizeof( *out->verts );
	if ( !out ) {
		out = (mesh_t *)malloc( sizeof( *out ) + size );
	}
	out->width = mesh->width;
	out->height = mesh->height;
	out->verts = (drawVert_t *)( out + 1 );
	memcpy( out->verts, mesh->verts, size );

	return out;
}

/*
=================
TransposeMesh

Returns a transposed copy of the mesh, freeing the original
=================
*/
mesh_t *TransposeMesh( mesh_t *in ) {
	int			w, h;
	mesh_t		*out;

	out = (mesh_t *)malloc( sizeof( *out ) );
	out->width = in->height;
	out->height = in->width;
	out->verts = (drawVert_t *)malloc( out->width * out->height * sizeof( drawVert_t ) );

	for ( h = 0 ; h < in->height ; h++ ) {
		for ( w = 0 ; w < in->width ; w++ ) {
			out->verts[ w * in->height + h ] = in->verts[ h * in->width + w ];
		}
	}

	FreeMesh( in );

	return out;
}

/*
=============
InvertMesh
=============
*/
void InvertMesh( mesh_t *in ) {
	int			w, h;
	drawVert_t	temp;

	for ( h = 0 ; h < in->height ; h++ ) {
		for ( w = 0 ; w < in->width / 2 ; w++ ) {
			temp = in->verts[ h * in->width + w ];
			in->verts[ h * in->width + w ] = in->verts[ h * in->width + in->width - 1 - w ];
			in->verts[ h * in->width + in->width - 1 - w ] = temp;
		}
	}
}

/*
=================
MakeMeshNormals

=================
*/
void MakeMeshNormals( mesh_t *in ) {
	int		i, j, k, dist;
	vec3_t	normal;
	vec3_t	sum;
	int		count;
	vec3_t	base;
	vec3_t	delta;
	int		x, y;
	drawVert_t	*dv;
	vec3_t		around[8], temp;
	qboolean	good[8];
	qboolean	wrapWidth, wrapHeight;
	float		len;

	wrapWidth = qfalse;
	for ( i = 0 ; i < in->height ; i++ ) {
		Vec3Sub( in->verts[i*in->width].xyz,
			in->verts[i*in->width+in->width-1].xyz, delta );
		len = Vec3Length( delta );
		if ( len > 1.0 ) {
			break;
		}
	}
	if ( i == in->height ) {
		wrapWidth = qtrue;
	}

	wrapHeight = qfalse;
	for ( i = 0 ; i < in->width ; i++ ) {
		Vec3Sub( in->verts[i].xyz,
			in->verts[i + (in->height-1)*in->width].xyz, delta );
		len = Vec3Length( delta );
		if ( len > 1.0 ) {
			break;
		}
	}
	if ( i == in->width) {
		wrapHeight = qtrue;
	}

	for ( i = 0 ; i < in->width ; i++ ) {
		for ( j = 0 ; j < in->height ; j++ ) {
			count = 0;
			dv = &in->verts[j*in->width+i];
			Vec3Copy( dv->xyz, base );
			for ( k = 0 ; k < 8 ; k++ ) {
				Vec3Clear( around[k] );
				good[k] = qfalse;

				for ( dist = 1 ; dist <= 3 ; dist++ ) {
					x = i + neighbors[k][0] * dist;
					y = j + neighbors[k][1] * dist;
					if ( wrapWidth ) {
						if ( x < 0 ) {
							x = in->width - 1 + x;
						} else if ( x >= in->width ) {
							x = 1 + x - in->width;
						}
					}
					if ( wrapHeight ) {
						if ( y < 0 ) {
							y = in->height - 1 + y;
						} else if ( y >= in->height ) {
							y = 1 + y - in->height;
						}
					}

					if ( x < 0 || x >= in->width || y < 0 || y >= in->height ) {
						break;					// edge of patch
					}
					Vec3Sub( in->verts[y*in->width+x].xyz, base, temp );
					if ( Vec3Normalize( temp ) == 0 ) {
						continue;				// degenerate edge, get more dist
					}
					good[k] = qtrue;
					Vec3Copy( temp, around[k] );
					break;					// good edge
				}
			}

			Vec3Clear( sum );
			for ( k = 0 ; k < 8 ; k++ ) {
				if ( !good[k] || !good[(k+1)&7] ) {
					continue;	// didn't get two points
				}
				Vec3Cross( around[(k+1)&7], around[k], normal );
				if ( Vec3Normalize( normal ) == 0 ) {
					continue;
				}
				Vec3Add( normal, sum, sum );
				count++;
			}
			if ( count == 0 ) {
//_printf("bad normal\n");
				count = 1;
			}
			Vec3NormalizeTo( sum, dv->normal );
		}
	}
}

/*
=============
GuessMeshPlane
=============
*/
qboolean GuessMeshPlane( mesh_t *in, vec4_t plane ) {
	int row, col, count;
	vec3_t edge1, edge2, cellNormal, normSum, sumPts;
	float distance, dist;

	Vec3Clear( normSum );
	Vec3Clear( sumPts );
	count = 0;
	for ( row = 0; row < in->height - 1; row++ ) {
		for ( col = 0; col < in->width - 1; col++ ) {
			Vec3Sub( in->verts[col + 1 + row * in->width].xyz,
				in->verts[col + row * in->width].xyz, edge1 );
			Vec3Sub( in->verts[col + (row + 1) * in->width].xyz,
				in->verts[col + row * in->width].xyz, edge2 );
			Vec3Cross( edge1, edge2, cellNormal );
			if ( Vec3Normalize( cellNormal ) > 0.001f ) {
				Vec3Add( normSum, cellNormal, normSum );
				Vec3Add( sumPts, in->verts[col + row * in->width].xyz, sumPts );
				count++;
			}

			Vec3Sub( in->verts[col + (row + 1) * in->width].xyz,
				in->verts[col + 1 + (row + 1) * in->width].xyz, edge1 );
			Vec3Sub( in->verts[col + 1 + row * in->width].xyz,
				in->verts[col + 1 + (row + 1) * in->width].xyz, edge2 );
			Vec3Cross( edge1, edge2, cellNormal );
			if ( Vec3Normalize( cellNormal ) > 0.001f ) {
				Vec3Add( normSum, cellNormal, normSum );
				Vec3Add( sumPts, in->verts[col + 1 + (row + 1) * in->width].xyz, sumPts );
				count++;
			}
		}
	}

	if ( Vec3Normalize( normSum ) < 0.001f )
		return qfalse;
	distance = Vec3Dot( sumPts, normSum ) / count;
	for ( col = 0; col < in->width - 1; col++ ) {
		for ( row = 0; row < in->height - 1; row++ ) {
			dist = Vec3Dot( normSum, in->verts[col + row * in->width].xyz ) - distance;
			if ( dist > 1.0f || dist < -1.0f )
				return qfalse;
		}
	}
	if ( plane ) {
		Vec3Copy( normSum, plane );
		plane[3] = distance;
	}
	return qtrue;
}

/*
=================
PutMeshOnCurve

Drops the aproximating points onto the curve
=================
*/
void PutMeshOnCurve( mesh_t in ) {
	int i, j;
	drawVert_t prev, next;

	for ( i = 0; i < in.width; i++ ) {
		for ( j = 1; j < in.height; j += 2 ) {
			LerpDrawVert( &in.verts[j*in.width+i],
				&in.verts[(j+1)*in.width+i], &prev );
			LerpDrawVert( &in.verts[j*in.width+i],
				&in.verts[(j-1)*in.width+i], &next );
			LerpDrawVert( &prev, &next, &in.verts[j*in.width+i] );
		}
	}

	for ( j = 0; j < in.height; j++ ) {
		for ( i = 1; i < in.width; i += 2 ) {
			LerpDrawVert( &in.verts[j*in.width+i],
				&in.verts[j*in.width+i+1], &prev );
			LerpDrawVert( &in.verts[j*in.width+i],
				&in.verts[j*in.width+i-1], &next );
			LerpDrawVert( &prev, &next, &in.verts[j*in.width+i] );
		}
	}
}

/*
=============
SubdivideMeshColumns
=============
*/
static void SubdivideMeshColumns( mesh_t *out, int j, float maxErrorSq, float minLengthSq, int *originalWidths ) {
	int			i, k;
	drawVert_t	prev, next, mid;
	vec3_t		prevxyz, nextxyz;
	vec3_t		delta;
	float		len;

	for ( ;; ) {
		if ( out->width + 2 >= MAX_EXPANDED_AXIS ) {
			return;
		}

		// check subdivided midpoints against control points
		for ( i = 0 ; i < out->height ; i++ ) {
			Vec3Sub( expand[i][j+1].xyz, expand[i][j].xyz, prevxyz );
			if ( Vec3LengthSq( prevxyz ) > minLengthSq ) {
				break;
			}
			Vec3Sub( expand[i][j+2].xyz, expand[i][j+1].xyz, nextxyz );
			if ( Vec3LengthSq( nextxyz ) > minLengthSq ) {
				break;
			}

			Vec3Sub( nextxyz, prevxyz, delta );
			len = Vec3LengthSq( delta ) * 0.0625;
			if ( len > maxErrorSq ) {
				break;
			}
		}

		if ( i == out->height ) {
			return;
		}

		// insert two columns and replace the peak
		out->width += 2;

		if ( originalWidths ) {
			for ( k = out->width - 1 ; k > j + 3 ; k-- ) {
				originalWidths[k] = originalWidths[k-2];
			}
			originalWidths[j+3] = originalWidths[j+1];
			originalWidths[j+2] = originalWidths[j+1];
			originalWidths[j+1] = originalWidths[j];
		}

		for ( i = 0 ; i < out->height ; i++ ) {
			LerpDrawVert( &expand[i][j], &expand[i][j+1], &prev );
			LerpDrawVert( &expand[i][j+1], &expand[i][j+2], &next );
			LerpDrawVert( &prev, &next, &mid );

			for ( k = out->width - 1 ; k > j + 3 ; k-- ) {
				expand[i][k] = expand[i][k-2];
			}
			expand[i][j + 1] = prev;
			expand[i][j + 2] = mid;
			expand[i][j + 3] = next;
		}

	}
}

/*
=============
SubdivideMeshRows
=============
*/
static void SubdivideMeshRows( mesh_t *out, int j, float maxErrorSq, float minLengthSq, int *originalHeights ) {
	int			i, k;
	drawVert_t	prev, next, mid;
	vec3_t		prevxyz, nextxyz;
	vec3_t		delta;
	float		len;

	for ( ;; ) {
		if ( out->height + 2 >= MAX_EXPANDED_AXIS ) {
			return;
		}

		// check subdivided midpoints against control points
		for ( i = 0 ; i < out->width ; i++ ) {
			Vec3Sub( expand[j+1][i].xyz, expand[j][i].xyz, prevxyz );
			if ( Vec3LengthSq( prevxyz ) > minLengthSq ) {
				break;
			}
			Vec3Sub( expand[j+2][i].xyz, expand[j+1][i].xyz, nextxyz );
			if ( Vec3LengthSq( nextxyz ) > minLengthSq ) {
				break;
			}

			Vec3Sub( nextxyz, prevxyz, delta );
			len = Vec3LengthSq( delta ) * 0.0625;
			if ( len > maxErrorSq ) {
				break;
			}
		}

		if ( i == out->width ) {
			return;
		}

		// insert two columns and replace the peak
		out->height += 2;

		if ( originalHeights ) {
			for ( k = out->height - 1 ; k > j + 3 ; k-- ) {
				originalHeights[k] = originalHeights[k-2];
			}
			originalHeights[j+3] = originalHeights[j+1];
			originalHeights[j+2] = originalHeights[j+1];
			originalHeights[j+1] = originalHeights[j];
		}

		for ( i = 0 ; i < out->width ; i++ ) {
			LerpDrawVert( &expand[j][i], &expand[j+1][i], &prev );
			LerpDrawVert( &expand[j+1][i], &expand[j+2][i], &next );
			LerpDrawVert( &prev, &next, &mid );

			for ( k = out->height - 1 ; k > j + 3 ; k-- ) {
				expand[k][i] = expand[k-2][i];
			}
			expand[j+1][i] = prev;
			expand[j+2][i] = mid;
			expand[j+3][i] = next;
		}

	}
}

/*
=================
SubdivideMesh
=================
*/
mesh_t *SubdivideMesh( mesh_t in, float maxError, float minLength, int *originalWidths, int *originalHeights ) {
	int			i, j;
	mesh_t		out;
	float		maxErrorSq, minLengthSq;

	out.width = in.width;
	out.height = in.height;

	for ( i = 0 ; i < in.width ; i++ ) {
		for ( j = 0 ; j < in.height ; j++ ) {
			expand[j][i] = in.verts[j*in.width+i];
		}
	}

	if ( originalHeights ) {
		for ( i = 0 ; i < in.height ; i++ ) {
			originalHeights[i] = i;
		}
	}
	if ( originalWidths ) {
		for ( i = 0 ; i < in.width ; i++ ) {
			originalWidths[i] = i;
		}
	}

	maxErrorSq = maxError * maxError;
	minLengthSq = minLength * minLength;

	// horizontal subdivisions
	for ( j = 0 ; j + 2 < out.width ; j += 2 ) {
		SubdivideMeshColumns( &out, j, maxErrorSq, minLengthSq, originalWidths );
	}

	// vertical subdivisions
	for ( j = 0 ; j + 2 < out.height ; j += 2 ) {
		SubdivideMeshRows( &out, j, maxErrorSq, minLengthSq, originalHeights );
	}

	// collapse the verts

	out.verts = &expand[0][0];
	for ( i = 1 ; i < out.height ; i++ ) {
		memmove( &out.verts[i*out.width], expand[i], out.width * sizeof(drawVert_t) );
	}

	return CopyMesh(&out);
}

/*
=============
RemoveLinearMeshColumnsRows
=============
*/
mesh_t *RemoveLinearMeshColumnsRows( mesh_t *in, int *widthtable, int *heighttable ) {
	int i, j, k;
	float len, maxLength;
	vec3_t proj, dir;
	mesh_t out;

	out.width = in->width;
	out.height = in->height;

	for ( i = 0 ; i < in->width ; i++ ) {
		for ( j = 0 ; j < in->height ; j++ ) {
			expand[j][i] = in->verts[j*in->width+i];
		}
	}

	for ( j = 1 ; j < out.width - 1; j++ ) {
		maxLength = 0;
		for ( i = 0 ; i < out.height ; i++ ) {
			ProjectPointOntoVector( expand[i][j].xyz, expand[i][j-1].xyz,
				expand[i][j+1].xyz, proj );
			Vec3Sub(expand[i][j].xyz, proj, dir);
			len = Vec3Length( dir );
			if (len > maxLength) {
				maxLength = len;
			}
		}
		if (maxLength < 0.1)
		{
			out.width--;
			for ( i = 0 ; i < out.height ; i++ ) {
				for (k = j; k < out.width; k++) {
					expand[i][k] = expand[i][k+1];
				}
			}
			if ( widthtable ) {
				for (k = j; k < out.width; k++) {
					widthtable[k] = widthtable[k+1];
				}
			}
			j--;
		}
	}
	for ( j = 1 ; j < out.height - 1; j++ ) {
		maxLength = 0;
		for ( i = 0 ; i < out.width ; i++ ) {
			ProjectPointOntoVector( expand[j][i].xyz, expand[j-1][i].xyz,
				expand[j+1][i].xyz, proj );
			Vec3Sub(expand[j][i].xyz, proj, dir);
			len = Vec3Length( dir );
			if (len > maxLength) {
				maxLength = len;
			}
		}
		if (maxLength < 0.1)
		{
			out.height--;
			for ( i = 0 ; i < out.width ; i++ ) {
				for (k = j; k < out.height; k++) {
					expand[k][i] = expand[k+1][i];
				}
			}
			if ( heighttable ) {
				for (k = j; k < out.height; k++) {
					heighttable[k] = heighttable[k+1];
				}
			}
			j--;
		}
	}
	// collapse the verts
	out.verts = &expand[0][0];
	for ( i = 1 ; i < out.height ; i++ ) {
		memmove( &out.verts[i*out.width], expand[i], out.width * sizeof(drawVert_t) );
	}

	return CopyMesh(&out);
}

/*
============
LerpDrawVertAmount
============
*/
void LerpDrawVertAmount( drawVert_t *a, drawVert_t *b, float amount, drawVert_t *out ) {
	out->xyz[0] = a->xyz[0] + amount * (b->xyz[0] - a->xyz[0]);
	out->xyz[1] = a->xyz[1] + amount * (b->xyz[1] - a->xyz[1]);
	out->xyz[2] = a->xyz[2] + amount * (b->xyz[2] - a->xyz[2]);

	out->st[0] = a->st[0] + amount * (b->st[0] - a->st[0]);
	out->st[1] = a->st[1] + amount * (b->st[1] - a->st[1]);

	out->lightmap[0] = a->lightmap[0] + amount * (b->lightmap[0] - a->lightmap[0]);
	out->lightmap[1] = a->lightmap[1] + amount * (b->lightmap[1] - a->lightmap[1]);

	out->color[0] = a->color[0] + amount * (b->color[0] - a->color[0]);
	out->color[1] = a->color[1] + amount * (b->color[1] - a->color[1]);
	out->color[2] = a->color[2] + amount * (b->color[2] - a->color[2]);
	out->color[3] = a->color[3] + amount * (b->color[3] - a->color[3]);

	out->normal[0] = a->normal[0] + amount * (b->normal[0] - a->normal[0]);
	out->normal[1] = a->normal[1] + amount * (b->normal[1] - a->normal[1]);
	out->normal[2] = a->normal[2] + amount * (b->normal[2] - a->normal[2]);
	Vec3Normalize( out->normal );
}

/*
=================
SubdivideMeshQuads
=================
*/
mesh_t *SubdivideMeshQuads( mesh_t *in, float minLength, int maxsize, int widthtable[], int heighttable[], int *originalWidths, int *originalHeights ) {
	int			i, j, k, w, h, maxsubdivisions, subdivisions;
	vec3_t		dir;
	float		length;
	float		maxLength, amount;
	mesh_t		out;

	out.width = in->width;
	out.height = in->height;

	for ( i = 0 ; i < in->width ; i++ ) {
		for ( j = 0 ; j < in->height ; j++ ) {
			expand[j][i] = in->verts[j*in->width+i];
		}
	}

	if (maxsize > MAX_EXPANDED_AXIS)
		Error("SubdivideMeshQuads: maxsize > MAX_EXPANDED_AXIS");

	// horizontal subdivisions

	maxsubdivisions = (maxsize - in->width) / (in->width - 1);

	for ( w = 0, j = 0 ; w < in->width - 1; w++, j += subdivisions + 1) {
		maxLength = 0;
		for ( i = 0 ; i < out.height ; i++ ) {
			Vec3Sub(expand[i][j+1].xyz, expand[i][j].xyz, dir);
			length = Vec3Length(dir);
			if (length > maxLength) {
				maxLength = length;
			}
		}

		subdivisions = (int) (maxLength / minLength);
		if (subdivisions > maxsubdivisions)
			subdivisions = maxsubdivisions;

		widthtable[w] = subdivisions + 1;
		if (subdivisions <= 0)
			continue;

		out.width += subdivisions;

		if ( originalWidths ) {
			for ( k = out.width - 1; k >= j + subdivisions; k-- ) {
				originalWidths[k] = originalWidths[k-subdivisions];
			}
			for (k = 1; k <= subdivisions; k++) {
				originalWidths[j+k] = originalWidths[j];
			}
		}

		for ( i = 0 ; i < out.height ; i++ ) {
			for ( k = out.width - 1 ; k > j + subdivisions; k-- ) {
				expand[i][k] = expand[i][k-subdivisions];
			}
			for (k = 1; k <= subdivisions; k++)
			{
				amount = (float) k / (subdivisions + 1);
				LerpDrawVertAmount(&expand[i][j], &expand[i][j+subdivisions+1], amount, &expand[i][j+k]);
			}
		}
	}

	maxsubdivisions = (maxsize - in->height) / (in->height - 1);

	for ( h = 0, j = 0 ; h < in->height - 1; h++, j += subdivisions + 1) {
		maxLength = 0;
		for ( i = 0 ; i < out.width ; i++ ) {
			Vec3Sub(expand[j+1][i].xyz, expand[j][i].xyz, dir);
			length = Vec3Length(dir);
			if (length > maxLength) {
				maxLength = length;
			}
		}

		subdivisions = (int) (maxLength / minLength);
		if (subdivisions > maxsubdivisions)
			subdivisions = maxsubdivisions;

		heighttable[h] = subdivisions + 1;
		if (subdivisions <= 0)
			continue;

		out.height += subdivisions;

		if ( originalHeights ) {
			for ( k = out.height - 1; k >= j + subdivisions; k-- ) {
				originalHeights[k] = originalHeights[k-subdivisions];
			}
			for (k = 1; k <= subdivisions; k++) {
				originalHeights[j+k] = originalHeights[j];
			}
		}

		for ( i = 0 ; i < out.width ; i++ ) {
			for ( k = out.height - 1 ; k > j + subdivisions; k-- ) {
				expand[k][i] = expand[k-subdivisions][i];
			}
			for (k = 1; k <= subdivisions; k++)
			{
				amount = (float) k / (subdivisions + 1);
				LerpDrawVertAmount(&expand[j][i], &expand[j+subdivisions+1][i], amount, &expand[j+k][i]);
			}
		}
	}

	// collapse the verts
	out.verts = &expand[0][0];
	for ( i = 1 ; i < out.height ; i++ ) {
		memmove( &out.verts[i*out.width], expand[i], out.width * sizeof(drawVert_t) );
	}

	return CopyMesh(&out);
}
