// tristrip - convert triangle list into tristrips and fans
#pragma warning( disable : 4244 )
#pragma warning( disable : 4237 )
#pragma warning( disable : 4305 )

#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include "cmdlib.h"
#include "scriplib.h"
#include "mathlib.h"
#include "studio.h"
#include "studiomdl.h"

int		used[MAXSTUDIOTRIANGLES];
// the command list holds counts and s/t values that are valid for
// every frame
short	commands[MAXSTUDIOTRIANGLES * 13];
int		numcommands;
// all frames will have their vertexes rearranged and expanded
// so they are in the order expected by the command list
int		allverts, alltris;
int		stripverts[MAXSTUDIOTRIANGLES+2];
int		striptris[MAXSTUDIOTRIANGLES+2];
int		stripcount;
int		neighbortri[MAXSTUDIOTRIANGLES][3];
int		neighboredge[MAXSTUDIOTRIANGLES][3];

s_trianglevert_t (*triangles)[3];
s_mesh_t *pmesh;

typedef struct
{
	s_trianglevert_t a;
	s_trianglevert_t b;
	int tri;
	int edge;
	int next;
} edgehash_t;

static edgehash_t *edgehash_edges;
static int *edgehash_buckets;
static int *edgehash_bucket_tails;
static int edgehash_bucket_count;
static int edgehash_num_edges;

static unsigned EdgeHashVert( const s_trianglevert_t *v )
{
	unsigned h;

	h = (unsigned)v->vertindex * 73856093u;
	h ^= (unsigned)v->normindex * 19349663u;
	h ^= (unsigned)v->s * 83492791u;
	h ^= (unsigned)v->t * 2654435761u;
	return h;
}

static unsigned EdgeHashPair( const s_trianglevert_t *a, const s_trianglevert_t *b )
{
	return EdgeHashVert(a) ^ (EdgeHashVert(b) * 16777619u);
}

static int EdgeHashEqual( const s_trianglevert_t *a, const s_trianglevert_t *b, const s_trianglevert_t *c, const s_trianglevert_t *d )
{
	return memcmp(a, c, sizeof(*a)) == 0 && memcmp(b, d, sizeof(*b)) == 0;
}

static void EdgeHash_Free( void )
{
	free(edgehash_edges);
	free(edgehash_buckets);
	free(edgehash_bucket_tails);
	edgehash_edges = NULL;
	edgehash_buckets = NULL;
	edgehash_bucket_tails = NULL;
	edgehash_bucket_count = 0;
	edgehash_num_edges = 0;
}

static void EdgeHash_Init( int numtris )
{
	int i;

	EdgeHash_Free();

	edgehash_bucket_count = 1;
	while (edgehash_bucket_count < numtris * 6)
	{
		edgehash_bucket_count <<= 1;
	}

	edgehash_edges = calloc(numtris * 3, sizeof(*edgehash_edges));
	edgehash_buckets = malloc(edgehash_bucket_count * sizeof(*edgehash_buckets));
	edgehash_bucket_tails = malloc(edgehash_bucket_count * sizeof(*edgehash_bucket_tails));
	if (!edgehash_edges || !edgehash_buckets || !edgehash_bucket_tails)
	{
		Error("out of memory building triangle edge hash\n");
	}

	for (i = 0; i < edgehash_bucket_count; i++)
	{
		edgehash_buckets[i] = -1;
		edgehash_bucket_tails[i] = -1;
	}
}

static void EdgeHash_Insert( int tri, int edge )
{
	s_trianglevert_t *verts;
	unsigned bucket;
	edgehash_t *entry;

	verts = &triangles[tri][0];
	bucket = EdgeHashPair(&verts[edge], &verts[(edge + 1) % 3]) & (edgehash_bucket_count - 1);
	entry = &edgehash_edges[edgehash_num_edges++];
	entry->a = verts[edge];
	entry->b = verts[(edge + 1) % 3];
	entry->tri = tri;
	entry->edge = edge;
	entry->next = -1;

	if (edgehash_bucket_tails[bucket] == -1)
	{
		edgehash_buckets[bucket] = edgehash_num_edges - 1;
	}
	else
	{
		edgehash_edges[edgehash_bucket_tails[bucket]].next = edgehash_num_edges - 1;
	}
	edgehash_bucket_tails[bucket] = edgehash_num_edges - 1;
}

static int EdgeHash_FindReverse( int starttri, int startv, int *outtri, int *outedge )
{
	s_trianglevert_t *verts;
	s_trianglevert_t *m1;
	s_trianglevert_t *m2;
	unsigned bucket;
	int edge_index;

	verts = &triangles[starttri][0];
	m1 = &verts[(startv + 1) % 3];
	m2 = &verts[startv];
	bucket = EdgeHashPair(m1, m2) & (edgehash_bucket_count - 1);

	for (edge_index = edgehash_buckets[bucket]; edge_index != -1; edge_index = edgehash_edges[edge_index].next)
	{
		edgehash_t *entry = &edgehash_edges[edge_index];

		if (entry->tri <= starttri)
		{
			continue;
		}
		if (used[entry->tri] == 7)
		{
			continue;
		}
		if (EdgeHashEqual(&entry->a, &entry->b, m1, m2))
		{
			*outtri = entry->tri;
			*outedge = entry->edge;
			return 1;
		}
	}

	return 0;
}

static void BuildNeighborHash( void )
{
	int i, k;

	EdgeHash_Init(pmesh->numtris);

	for (i = 0; i < pmesh->numtris; i++)
	{
		for (k = 0; k < 3; k++)
		{
			EdgeHash_Insert(i, k);
		}
	}

	for (i = 0; i < pmesh->numtris; i++)
	{
		for (k = 0; k < 3; k++)
		{
			int j;
			int edge;

			if (used[i] & (1 << k))
				continue;

			if (EdgeHash_FindReverse(i, k, &j, &edge))
			{
				neighbortri[i][k] = j;
				neighboredge[i][k] = edge;

				neighbortri[j][edge] = i;
				neighboredge[j][edge] = k;

				used[i] |= (1 << k);
				used[j] |= (1 << edge);
			}
		}
	}

	EdgeHash_Free();
}

int	StripLength (int starttri, int startv)
{
	int			j;
	int			k;

	used[starttri] = 2;

	stripverts[0] = (startv)%3;
	stripverts[1] = (startv+1)%3;
	stripverts[2] = (startv+2)%3;

	striptris[0] = starttri;
	striptris[1] = starttri;
	striptris[2] = starttri;
	stripcount = 3;

	while( 1 )
	{
		if (stripcount & 1)
		{
			j = neighbortri[starttri][(startv+1)%3];
			k = neighboredge[starttri][(startv+1)%3];
		}
		else
		{
			j = neighbortri[starttri][(startv+2)%3];
			k = neighboredge[starttri][(startv+2)%3];
		}
		if (j == -1 || used[j])
			goto done;

		stripverts[stripcount] = (k+2)%3;
		striptris[stripcount] = j;
		stripcount++;

		used[j] = 2;

		starttri = j;
		startv = k;
	}

done:

	// clear the temp used flags
	for (j=0 ; j<pmesh->numtris ; j++)
		if (used[j] == 2)
			used[j] = 0;

	return stripcount;
}

int	FanLength (int starttri, int startv)
{
	int		j;
	int		k;

	used[starttri] = 2;

	stripverts[0] = (startv)%3;
	stripverts[1] = (startv+1)%3;
	stripverts[2] = (startv+2)%3;

	striptris[0] = starttri;
	striptris[1] = starttri;
	striptris[2] = starttri;
	stripcount = 3;

	while( 1 )
	{
		j = neighbortri[starttri][(startv+2)%3];
		k = neighboredge[starttri][(startv+2)%3];

		if (j == -1 || used[j])
			goto done;

		stripverts[stripcount] = (k+2)%3;
		striptris[stripcount] = j;
		stripcount++;

		used[j] = 2;

		starttri = j;
		startv = k;
	}

done:

	// clear the temp used flags
	for (j=0 ; j<pmesh->numtris ; j++)
		if (used[j] == 2)
			used[j] = 0;

	return stripcount;
}

//Generate a list of trifans or strips for the model, which holds for all frames
int	numcommandnodes;

int BuildTris (s_trianglevert_t (*x)[3], s_mesh_t *y, byte **ppdata )
{
	int		i, j, k, m;
	int		startv;
	int		len, bestlen, besttype;
	int		bestverts[MAXSTUDIOTRIANGLES];
	int		besttris[MAXSTUDIOTRIANGLES];
	int		peak[MAXSTUDIOTRIANGLES];
	int		type;
	int		total = 0;
	long 	t;
	int		maxlen;

	triangles = x;
	pmesh = y;


	t = time( NULL );

	for (i=0 ; i<pmesh->numtris ; i++)
	{
		neighbortri[i][0] = neighbortri[i][1] = neighbortri[i][2] = -1;
		used[i] = 0;
		peak[i] = pmesh->numtris;
	}

	BuildNeighborHash();
	// printf("\n");

	//
	// build tristrips
	//
	numcommandnodes = 0;
	numcommands = 0;
	memset (used, 0, sizeof(used));

	for (i=0 ; i<pmesh->numtris ;)
	{
		// pick an unused triangle and start the trifan
		if (used[i])
		{
			i++;
			continue;
		}

		maxlen = 9999;
		bestlen = 0;
		m = 0;
		for (k = i; k < pmesh->numtris && bestlen < 127; k++)
		{
			int localpeak = 0;

			if (used[k])
				continue;

			if (peak[k] <= bestlen)
				continue;

			m++;
			for (type = 0 ; type < 2 ; type++)
			{
				for (startv =0 ; startv < 3 ; startv++)
				{
					if (type == 1)
						len = FanLength (k, startv);
					else
						len = StripLength (k, startv);
					if (len > 127)
					{
						// skip these, they are too long to encode
					}
					else if (len > bestlen)
					{
						besttype = type;
						bestlen = len;
						for (j=0 ; j<bestlen ; j++)
						{
							besttris[j] = striptris[j];
							bestverts[j] = stripverts[j];
						}
						// printf("%d %d\n", k, bestlen );
					}
					if (len > localpeak)
						localpeak = len;
				}
			}
			peak[k] = localpeak;
			if (localpeak == maxlen)
				break;
		}
		total += (bestlen - 2);

		// printf("%d (%d) %d\n", bestlen, pmesh->numtris - total, i );

		maxlen = bestlen;

		// mark the tris on the best strip as used
		for (j=0 ; j<bestlen ; j++)
			used[besttris[j]] = 1;

		if (besttype == 1)
			commands[numcommands++] = -bestlen;
		else
			commands[numcommands++] = bestlen;

		for (j=0 ; j<bestlen ; j++)
		{
			s_trianglevert_t *tri;

			tri = &triangles[besttris[j]][bestverts[j]];

			commands[numcommands++] = tri->vertindex;
			commands[numcommands++] = tri->normindex;
			commands[numcommands++] = tri->s;
			commands[numcommands++] = tri->t;
		}
		// printf("%d ", bestlen - 2 );
		numcommandnodes++;

		if (t != time(NULL))
		{
			printf("%2d%%\r", (total * 100) / pmesh->numtris );
			t = time(NULL);
		}
	}

	commands[numcommands++] = 0;		// end of list marker

	*ppdata = (byte *)commands;

	// printf("%d %d %d\n", numcommandnodes, numcommands, pmesh->numtris  );
	return numcommands * sizeof( short );
}

