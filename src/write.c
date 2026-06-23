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

int totalframes = 0;
float totalseconds = 0;
extern int numcommandnodes;

byte *pData;
byte *pStart;
studiohdr_t *phdr;
studioseqhdr_t *pseqhdr;

#define MAX_SIZE_REPORT_MODELS MAXSTUDIOMODELS_TOTAL

typedef struct
{
	const char *name;
	byte *start;
	int length;
	int numverts;
	int numnorms;
	int nummesh;
	int numtris;
} sizereport_model_t;

static sizereport_model_t g_sizereport_models[MAX_SIZE_REPORT_MODELS];
static int g_sizereport_num_models;
static int g_sizereport_bones;
static int g_sizereport_sequences;
static int g_sizereport_models_bytes;
static int g_sizereport_textures;
static int g_sizereport_external_textures;
static int g_sizereport_seqgroups;
static int g_output_num_files;
static char g_output_files[MAXSTUDIOGROUPS + 2][1024];
static int g_output_sizes[MAXSTUDIOGROUPS + 2];

static void SizeReport_Reset( void )
{
	g_sizereport_num_models = 0;
	g_sizereport_bones = 0;
	g_sizereport_sequences = 0;
	g_sizereport_models_bytes = 0;
	g_sizereport_textures = 0;
	g_sizereport_external_textures = 0;
	g_sizereport_seqgroups = 0;
	g_output_num_files = 0;
}

static void OutputSummary_Add( const char *filename, int size )
{
	if (g_output_num_files >= MAXSTUDIOGROUPS + 2)
	{
		return;
	}

	strcpy(g_output_files[g_output_num_files], filename);
	g_output_sizes[g_output_num_files] = size;
	g_output_num_files++;
}

static void OutputSummary_Print( void )
{
	int i;

	printf("---------------------\n");
	printf("output files written:\n");
	for (i = 0; i < g_output_num_files; i++)
	{
		printf("  %s (%d bytes)\n", g_output_files[i], g_output_sizes[i]);
	}
	printf("---------------------\n");
}

static void SizeReport_AddModel( const char *name, byte *start, int length, int numverts, int numnorms, int nummesh, int numtris )
{
	if (g_sizereport_num_models >= MAX_SIZE_REPORT_MODELS)
	{
		return;
	}

	g_sizereport_models[g_sizereport_num_models].name = name;
	g_sizereport_models[g_sizereport_num_models].start = start;
	g_sizereport_models[g_sizereport_num_models].length = length;
	g_sizereport_models[g_sizereport_num_models].numverts = numverts;
	g_sizereport_models[g_sizereport_num_models].numnorms = numnorms;
	g_sizereport_models[g_sizereport_num_models].nummesh = nummesh;
	g_sizereport_models[g_sizereport_num_models].numtris = numtris;
	g_sizereport_num_models++;
}

static int SizeReport_TextureSavings( void )
{
	int i, j;
	int saved = 0;

	for (i = 0; i < numtextures; i++)
	{
		for (j = 0; j < i; j++)
		{
			if (texture[i].size == texture[j].size
				&& texture[i].skinwidth == texture[j].skinwidth
				&& texture[i].skinheight == texture[j].skinheight
				&& texture[i].pdata
				&& texture[j].pdata
				&& memcmp(texture[i].pdata, texture[j].pdata, texture[i].size) == 0)
			{
				saved += texture[i].size;
				break;
			}
		}
	}

	return saved;
}

static int SizeReport_ModelSavings( void )
{
	int i, j;
	int saved = 0;

	for (i = 0; i < g_sizereport_num_models; i++)
	{
		for (j = 0; j < i; j++)
		{
			if (g_sizereport_models[i].length == g_sizereport_models[j].length
				&& g_sizereport_models[i].length > 0
				&& !strcmp(g_sizereport_models[i].name, g_sizereport_models[j].name)
				&& g_sizereport_models[i].numverts == g_sizereport_models[j].numverts
				&& g_sizereport_models[i].numnorms == g_sizereport_models[j].numnorms
				&& g_sizereport_models[i].nummesh == g_sizereport_models[j].nummesh
				&& g_sizereport_models[i].numtris == g_sizereport_models[j].numtris)
			{
				saved += g_sizereport_models[i].length;
				break;
			}
		}
	}

	return saved;
}

static void SizeReport_Print( int main_total )
{
	int i;
	int texture_saved;
	int model_saved;
	int saved;

	if (!size_report)
	{
		return;
	}

	texture_saved = SizeReport_TextureSavings();
	model_saved = SizeReport_ModelSavings();
	saved = texture_saved + model_saved;

	printf("---------------------\n");
	printf("size report:\n");
	printf("  bones      %8d bytes\n", g_sizereport_bones);
	printf("  sequences  %8d bytes\n", g_sizereport_sequences);
	printf("  models     %8d bytes\n", g_sizereport_models_bytes);
	printf("  textures   %8d bytes%s\n", split_textures ? g_sizereport_external_textures : g_sizereport_textures, split_textures ? " (external)" : "");
	printf("  seqgroups  %8d bytes\n", g_sizereport_seqgroups);
	printf("  main total %8d bytes\n", main_total);

	printf("  model entries:\n");
	for (i = 0; i < g_sizereport_num_models; i++)
	{
		printf("    %-32s %8d bytes (%d verts, %d normals, %d meshes, %d tris)\n",
			g_sizereport_models[i].name,
			g_sizereport_models[i].length,
			g_sizereport_models[i].numverts,
			g_sizereport_models[i].numnorms,
			g_sizereport_models[i].nummesh,
			g_sizereport_models[i].numtris);
	}

	printf("  duplicate texture payload savings: %d bytes\n", texture_saved);
	printf("  duplicate model payload savings:   %d bytes (same source-name candidates)\n", model_saved);
	printf("Size Saved: %d bytes (%.2f KiB)\n", saved, saved / 1024.0f);
	printf("---------------------\n");
}

#define ALIGN( a ) a = (byte *)(((uintptr_t)((byte *)a + 3)) & ~(uintptr_t)3)
void WriteBoneInfo( )
{
	int i, j;
	mstudiobone_t *pbone;
	mstudiobonecontroller_t *pbonecontroller;
	mstudioattachment_t *pattachment;
	mstudiobbox_t *pbbox;

	// save bone info
	pbone = (mstudiobone_t *)pData;
	phdr->numbones = numbones;
	phdr->boneindex = (pData - pStart);

	for (i = 0; i < numbones; i++)
	{
		strcpy( pbone[i].name, bonetable[i].name );
		pbone[i].parent			= bonetable[i].parent;
		pbone[i].flags			= bonetable[i].flags;
		pbone[i].value[0]		= bonetable[i].pos[0];
		pbone[i].value[1]		= bonetable[i].pos[1];
		pbone[i].value[2]		= bonetable[i].pos[2];
		pbone[i].value[3]		= bonetable[i].rot[0];
		pbone[i].value[4]		= bonetable[i].rot[1];
		pbone[i].value[5]		= bonetable[i].rot[2];
		pbone[i].scale[0]		= bonetable[i].posscale[0];
		pbone[i].scale[1]		= bonetable[i].posscale[1];
		pbone[i].scale[2]		= bonetable[i].posscale[2];
		pbone[i].scale[3]		= bonetable[i].rotscale[0];
		pbone[i].scale[4]		= bonetable[i].rotscale[1];
		pbone[i].scale[5]		= bonetable[i].rotscale[2];
	}
	pData += numbones * sizeof( mstudiobone_t );
	ALIGN( pData );

	// map bonecontroller to bones
	for (i = 0; i < numbones; i++) {
		for (j = 0; j < 6; j++)	{
			pbone[i].bonecontroller[j] = -1;
		}
	}

	for (i = 0; i < numbonecontrollers; i++) {
		j = bonecontroller[i].bone;
		switch( bonecontroller[i].type & STUDIO_TYPES )
		{
		case STUDIO_X:
			pbone[j].bonecontroller[0] = i;
			break;
		case STUDIO_Y:
			pbone[j].bonecontroller[1] = i;
			break;
		case STUDIO_Z:
			pbone[j].bonecontroller[2] = i;
			break;
		case STUDIO_XR:
			pbone[j].bonecontroller[3] = i;
			break;
		case STUDIO_YR:
			pbone[j].bonecontroller[4] = i;
			break;
		case STUDIO_ZR:
			pbone[j].bonecontroller[5] = i;
			break;
		default:
			printf("unknown bonecontroller type\n");
			exit(1);
		}
	}


	// save bonecontroller info
	pbonecontroller = (mstudiobonecontroller_t *)pData;
	phdr->numbonecontrollers = numbonecontrollers;
	phdr->bonecontrollerindex = (pData - pStart);

	for (i = 0; i < numbonecontrollers; i++) {
		pbonecontroller[i].bone			= bonecontroller[i].bone;
		pbonecontroller[i].index		= bonecontroller[i].index;
		pbonecontroller[i].type			= bonecontroller[i].type;
		pbonecontroller[i].start		= bonecontroller[i].start;
		pbonecontroller[i].end			= bonecontroller[i].end;
	}
	pData += numbonecontrollers * sizeof( mstudiobonecontroller_t );
	ALIGN( pData );

	// save attachment info
	pattachment = (mstudioattachment_t *)pData;
	phdr->numattachments = numattachments;
	phdr->attachmentindex = (pData - pStart);

	for (i = 0; i < numattachments; i++) {
		pattachment[i].bone			= attachment[i].bone;
		VectorCopy( attachment[i].org, pattachment[i].org );
	}
	pData += numattachments * sizeof( mstudioattachment_t );
	ALIGN( pData );


	// save bbox info
	pbbox = (mstudiobbox_t *)pData;
	phdr->numhitboxes = numhitboxes;
	phdr->hitboxindex = (pData - pStart);

	for (i = 0; i < numhitboxes; i++) {
		pbbox[i].bone				= hitbox[i].bone;
		pbbox[i].group				= hitbox[i].group;
		VectorCopy( hitbox[i].bmin, pbbox[i].bbmin );
		VectorCopy( hitbox[i].bmax, pbbox[i].bbmax );
	}
	pData += numhitboxes * sizeof( mstudiobbox_t );
	ALIGN( pData );

}


void WriteSequenceInfo( )
{
	int i, j;

	mstudioseqgroup_t	*pseqgroup;
	mstudioseqdesc_t	*pseqdesc;
	mstudioseqdesc_t	*pbaseseqdesc;
	mstudioevent_t		*pevent;
	mstudiopivot_t		*ppivot;
	byte				*ptransition;

	// save sequence info
	pseqdesc = (mstudioseqdesc_t *)pData;
	pbaseseqdesc = pseqdesc;
	phdr->numseq = numseq;
	phdr->seqindex = (pData - pStart);
	pData += numseq * sizeof( mstudioseqdesc_t );

	for (i = 0; i < numseq; i++, pseqdesc++)
	{
		strcpy( pseqdesc->label, sequence[i].name );
		pseqdesc->numframes		= sequence[i].numframes;
		pseqdesc->fps			= sequence[i].fps;
		pseqdesc->flags			= sequence[i].flags;

		pseqdesc->numblends		= sequence[i].numblends;

		pseqdesc->blendtype[0]	= sequence[i].blendtype[0];
		pseqdesc->blendtype[1]	= sequence[i].blendtype[1];
		pseqdesc->blendstart[0] = sequence[i].blendstart[0];
		pseqdesc->blendend[0]	= sequence[i].blendend[0];
		pseqdesc->blendstart[1] = sequence[i].blendstart[1];
		pseqdesc->blendend[1]	= sequence[i].blendend[1];

		pseqdesc->motiontype	= sequence[i].motiontype;
		pseqdesc->motionbone	= 0; // sequence[i].motionbone;
		VectorCopy( sequence[i].linearmovement, pseqdesc->linearmovement );

		pseqdesc->seqgroup		= sequence[i].seqgroup;

		pseqdesc->animindex		= sequence[i].animindex;

		pseqdesc->activity		= sequence[i].activity;
		pseqdesc->actweight		= sequence[i].actweight;

		VectorCopy( sequence[i].bmin, pseqdesc->bbmin );
		VectorCopy( sequence[i].bmax, pseqdesc->bbmax );

		pseqdesc->entrynode		= sequence[i].entrynode;
		pseqdesc->exitnode		= sequence[i].exitnode;
		pseqdesc->nodeflags		= sequence[i].nodeflags;

		totalframes				+= sequence[i].numframes;
		totalseconds			+= sequence[i].numframes / sequence[i].fps;

		// save events
		pevent					= (mstudioevent_t *)pData;
		pseqdesc->numevents		= sequence[i].numevents;
		pseqdesc->eventindex	= (pData - pStart);
		pData += pseqdesc->numevents * sizeof( mstudioevent_t );
		for (j = 0; j < sequence[i].numevents; j++)
		{
			pevent[j].frame		= sequence[i].event[j].frame - sequence[i].frameoffset;
			pevent[j].event		= sequence[i].event[j].event;
			memcpy( pevent[j].options, sequence[i].event[j].options, sizeof( pevent[j].options ) );
		}
		ALIGN( pData );

		// save pivots
		ppivot					= (mstudiopivot_t *)pData;
		pseqdesc->numpivots		= sequence[i].numpivots;
		pseqdesc->pivotindex	= (pData - pStart);
		pData += pseqdesc->numpivots * sizeof( mstudiopivot_t );
		for (j = 0; j < sequence[i].numpivots; j++)
		{
			VectorCopy( sequence[i].pivot[j].org, ppivot[j].org );
			ppivot[j].start		= sequence[i].pivot[j].start - sequence[i].frameoffset;
			ppivot[j].end		= sequence[i].pivot[j].end - sequence[i].frameoffset;
		}
		ALIGN( pData );
	}

	// save sequence group info
	pseqgroup = (mstudioseqgroup_t *)pData;
	phdr->numseqgroups = numseqgroups;
	phdr->seqgroupindex = (pData - pStart);
	pData += phdr->numseqgroups * sizeof( mstudioseqgroup_t );
	ALIGN( pData );

	for (i = 0; i < numseqgroups; i++)
	{
		strcpy( pseqgroup[i].label, sequencegroup[i].label );
		strcpy( pseqgroup[i].name, sequencegroup[i].name );
	}

	// save transition graph
	ptransition	= (byte *)pData;
	phdr->numtransitions = numxnodes;
	phdr->transitionindex = (pData - pStart);
	pData += numxnodes * numxnodes * sizeof( byte );
	ALIGN( pData );
	for (i = 0; i < numxnodes; i++)
	{
		for (j = 0; j < numxnodes; j++)
		{
			*ptransition++ = xnode[i][j];
		}
	}
}


byte *WriteAnimations( byte *pData, byte *pStart, int group )
{
	int i, j, k;
	int	q, n;

	mstudioanim_t		*panim;
	mstudioanimvalue_t	*panimvalue;

	// hack for seqgroup 0
	// pseqgroup->data = (pData - pStart);

	for (i = 0; i < numseq; i++)
	{
		if (sequence[i].seqgroup == group)
		{
			// save animations
			panim					= (mstudioanim_t *)pData;
			sequence[i].animindex	= (pData - pStart);
			pData += sequence[i].numblends * numbones * sizeof( mstudioanim_t );
			ALIGN( pData );

			panimvalue					= (mstudioanimvalue_t *)pData;
			for (q = 0; q < sequence[i].numblends; q++)
			{
				// save animation value info
				for (j = 0; j < numbones; j++)
				{
					for (k = 0; k < 6; k++)
					{
						if (sequence[i].panim[q]->numanim[j][k] == 0)
						{
							panim->offset[k] = 0;
						}
						else
						{
							panim->offset[k] = ((byte *)panimvalue - (byte *)panim);
							for (n = 0; n < sequence[i].panim[q]->numanim[j][k]; n++)
							{
								panimvalue->value = sequence[i].panim[q]->anim[j][k][n].value;
								panimvalue++;
							}
						}
					}
					if (((byte *)panimvalue - (byte *)panim) > 65535)
						Error("sequence \"%s\" is greate than 64K\n", sequence[i].name );
					panim++;
				}
			}

			// printf("raw bone data %d : %s\n", (byte *)panimvalue - pData, sequence[i].name);
			pData = (byte *)panimvalue;
			ALIGN( pData );
		}
	}
	return pData;
}

void WriteTextures( )
{
	int i, j;
	mstudiotexture_t *ptexture;
	short	*pref;

	// save bone info
	ptexture = (mstudiotexture_t *)pData;
	phdr->numtextures = numtextures;
	phdr->textureindex = (pData - pStart);
	pData += numtextures * sizeof( mstudiotexture_t );
	ALIGN( pData );

	phdr->skinindex = (pData - pStart);
	phdr->numskinref = numskinref;
	phdr->numskinfamilies = numskinfamilies;
	pref	= (short *)pData;

	for (i = 0; i < phdr->numskinfamilies; i++)
	{
		for (j = 0; j < phdr->numskinref; j++)
		{
			*pref = skinref[i][j];
			pref++;
		}
	}
	pData = (byte *)pref;
	ALIGN( pData );

	phdr->texturedataindex = (pData - pStart); 	// must be the end of the file!

	for (i = 0; i < numtextures; i++) {
		strcpy( ptexture[i].name, texture[i].name );
		ptexture[i].flags		= texture[i].flags;
		ptexture[i].width		= texture[i].skinwidth;
		ptexture[i].height		= texture[i].skinheight;
		ptexture[i].index		= (pData - pStart);
		memcpy( pData, texture[i].pdata, texture[i].size );
		pData += texture[i].size;
	}
	ALIGN( pData );
}


void WriteModel( )
{
	int i, j, k;

	mstudiobodyparts_t	*pbodypart;
	mstudiomodel_t	*pmodel;
	// vec3_t			*bbox;
	byte			*pbone;
	vec3_t			*pvert;
	vec3_t			*pnorm;
	mstudiomesh_t	*pmesh;
	s_trianglevert_t *psrctri;
	byte			*cur;
	int				total_tris = 0;
	int				total_strips = 0;

	pbodypart = (mstudiobodyparts_t *)pData;
	phdr->numbodyparts = numbodyparts;
	phdr->bodypartindex = (pData - pStart);
	pData += numbodyparts * sizeof( mstudiobodyparts_t );

	pmodel = (mstudiomodel_t *)pData;
	pData += nummodels * sizeof( mstudiomodel_t );

	for (i = 0, j = 0; i < numbodyparts; i++)
	{
		strcpy( pbodypart[i].name, bodypart[i].name );
		pbodypart[i].nummodels		= bodypart[i].nummodels;
		pbodypart[i].base			= bodypart[i].base;
		pbodypart[i].modelindex		= ((byte *)&pmodel[j]) - pStart;
		j += bodypart[i].nummodels;
	}
	ALIGN( pData );

	cur = pData;
	for (i = 0; i < nummodels; i++)
	{
		byte *model_start;
		int normmap[MAXSTUDIOVERTS];
		int normimap[MAXSTUDIOVERTS];
		int n = 0;
		int model_tris = 0;

		model_start = pData;
		strcpy( pmodel[i].name, model[i]->name );

		// save bbox info

		// remap normals to be sorted by skin reference
		for (j = 0; j < model[i]->nummesh; j++)
		{
			for (k = 0; k < model[i]->numnorms; k++)
			{
				if (model[i]->normal[k].skinref == model[i]->pmesh[j]->skinref)
				{
					normmap[k] = n;
					normimap[n] = k;
					n++;
					model[i]->pmesh[j]->numnorms++;
				}
			}
		}

		// save vertice bones
		pbone = pData;
		pmodel[i].numverts	= model[i]->numverts;
		pmodel[i].vertinfoindex = (pData - pStart);
		for (j = 0; j < pmodel[i].numverts; j++)
		{
			*pbone++ = model[i]->vert[j].bone;
		}
		ALIGN( pbone );

		// save normal bones
		pmodel[i].numnorms	= model[i]->numnorms;
		pmodel[i].norminfoindex = ((byte *)pbone - pStart);
		for (j = 0; j < pmodel[i].numnorms; j++)
		{
			*pbone++ = model[i]->normal[normimap[j]].bone;
		}
		ALIGN( pbone );

		pData = pbone;

		// save group info
		pvert = (vec3_t *)pData;
		pData += model[i]->numverts * sizeof( vec3_t );
		pmodel[i].vertindex		= ((byte *)pvert - pStart);
		ALIGN( pData );

		pnorm = (vec3_t *)pData;
		pData += model[i]->numnorms * sizeof( vec3_t );
		pmodel[i].normindex		= ((byte *)pnorm - pStart);
		ALIGN( pData );

		for (j = 0; j < model[i]->numverts; j++)
		{
			VectorCopy( model[i]->vert[j].org, pvert[j] );
		}

		for (j = 0; j < model[i]->numnorms; j++)
		{
			VectorCopy( model[i]->normal[normimap[j]].org, pnorm[j] );
		}
		printf("vertices  %6ld bytes (%d vertices, %d normals)\n", (long)(pData - cur), model[i]->numverts, model[i]->numnorms);
		cur = pData;

		// save mesh info
		pmesh = (mstudiomesh_t *)pData;
		pmodel[i].nummesh		= model[i]->nummesh;
		pmodel[i].meshindex		= (pData - pStart);
		pData += pmodel[i].nummesh * sizeof( mstudiomesh_t );
		ALIGN( pData );

		total_tris = 0;
		total_strips = 0;
		for (j = 0; j < model[i]->nummesh; j++)
		{
			int numCmdBytes;
			byte *pCmdSrc;

			pmesh[j].numtris	= model[i]->pmesh[j]->numtris;
			pmesh[j].skinref	= model[i]->pmesh[j]->skinref;
			pmesh[j].numnorms	= model[i]->pmesh[j]->numnorms;

			psrctri				= (s_trianglevert_t *)(model[i]->pmesh[j]->triangle);
			for (k = 0; k < pmesh[j].numtris * 3; k++)
			{
				psrctri->normindex	= normmap[psrctri->normindex];
				psrctri++;
			}

			numCmdBytes = BuildTris( model[i]->pmesh[j]->triangle, model[i]->pmesh[j], &pCmdSrc );

			pmesh[j].triindex	= (pData - pStart);
			memcpy( pData, pCmdSrc, numCmdBytes );
			pData += numCmdBytes;
			ALIGN( pData );
			total_tris += pmesh[j].numtris;
			model_tris += pmesh[j].numtris;
			total_strips += numcommandnodes;
		}
		SizeReport_AddModel( model[i]->name, model_start, pData - model_start, model[i]->numverts, model[i]->numnorms, model[i]->nummesh, model_tris );
		printf("mesh      %6ld bytes (%d tris, %d strips)\n", (long)(pData - cur), total_tris, total_strips);
		cur = pData;
	}
}



#define FILEBUFFER (64 * 1024 * 1024)
#define STUDIOMDL_OUTPUT_LIMIT (32 * 1024 * 1024)
#define STUDIOMDL_HUNK_WARNING_SIZE (20 * 1024 * 1024)

void CheckFileBuffer( const char *section )
{
	int length = pData - pStart;

	if (length < 0 || length >= FILEBUFFER)
	{
		Error("%s exceeded studiomdl scratch buffer (%d / %d bytes)\n", section, length, FILEBUFFER);
	}
}

void CheckOutputResourceSize( const char *filename, int length )
{
	if (length <= 0 || length >= STUDIOMDL_OUTPUT_LIMIT)
	{
		Error("%s is %d bytes; studiomdl output files must be smaller than %d bytes\n",
			filename,
			length,
			STUDIOMDL_OUTPUT_LIMIT);
	}

	if (length >= STUDIOMDL_HUNK_WARNING_SIZE)
	{
		printf("WARNING: %s is %d bytes; large cached MDLs can fail at runtime with Cache_TryAlloc if the client/server hunk has less contiguous free space\n",
			filename,
			length);
	}
}


void WriteFile (void)
{
	FILE		*modelouthandle;
	int			total = 0;
	int			i;

	SizeReport_Reset();

	pStart = kalloc( 1, FILEBUFFER );

	StripExtension (outname);

	for (i = 1; i < numseqgroups; i++)
	{
		// write the non-default sequence group data to separate files
		char groupname[128], localname[128];

		sprintf( groupname, "%s%02d.mdl", outname, i );

		printf ("writing %s:\n", groupname);
		modelouthandle = SafeOpenWrite (groupname);

		pseqhdr = (studioseqhdr_t *)pStart;
		pseqhdr->id = IDSTUDIOSEQHEADER;
		pseqhdr->version = STUDIO_VERSION;

		pData = pStart + sizeof( studioseqhdr_t );

		pData = WriteAnimations( pData, pStart, i );
		CheckFileBuffer( "sequence group" );

		ExtractFileBase( groupname, localname );
		sprintf( sequencegroup[i].name, "models\\%s.mdl", localname );
		strcpy( pseqhdr->name, sequencegroup[i].name );
		pseqhdr->length = pData - pStart;
		CheckOutputResourceSize( groupname, pseqhdr->length );
		g_sizereport_seqgroups += pseqhdr->length;
		OutputSummary_Add( groupname, pseqhdr->length );

		printf("total     %6d\n", pseqhdr->length );

		SafeWrite( modelouthandle, pStart, pseqhdr->length );

		fclose (modelouthandle);
		memset( pStart, 0, pseqhdr->length );
	}

	if (split_textures)
	{
		// write textures out to a separate file
		char texname[128];

		sprintf( texname, "%sT.mdl", outname );

		printf ("writing %s:\n", texname);
		modelouthandle = SafeOpenWrite (texname);

		phdr = (studiohdr_t *)pStart;
		phdr->ident = IDSTUDIOHEADER;
		phdr->version = STUDIO_VERSION;

		pData = (byte *)phdr + sizeof( studiohdr_t );

		WriteTextures( );
		CheckFileBuffer( "external texture model" );

		phdr->length = pData - pStart;
		CheckOutputResourceSize( texname, phdr->length );
		g_sizereport_external_textures = phdr->length;
		OutputSummary_Add( texname, phdr->length );
		printf("textures  %6d bytes\n", phdr->length );

		SafeWrite( modelouthandle, pStart, phdr->length );

		fclose (modelouthandle);
		memset( pStart, 0, phdr->length );
		pData = pStart;
	}

//
// write the model output file
//
	strcat (outname, ".mdl");

	printf ("---------------------\n");
	printf ("building %s:\n", outname);

	phdr = (studiohdr_t *)pStart;

	phdr->ident = IDSTUDIOHEADER;
	phdr->version = STUDIO_VERSION;
	strcpy( phdr->name, outname );
	VectorCopy( eyeposition, phdr->eyeposition );
	VectorCopy( bbox[0], phdr->min );
	VectorCopy( bbox[1], phdr->max );
	VectorCopy( cbox[0], phdr->bbmin );
	VectorCopy( cbox[1], phdr->bbmax );

	phdr->flags = gflags;

	pData = (byte *)phdr + sizeof( studiohdr_t );

	WriteBoneInfo( );
	CheckFileBuffer( "bone data" );
	g_sizereport_bones = pData - pStart - total;
	printf("bones     %6d bytes (%d)\n", pData - pStart - total, numbones );
	total = pData - pStart;

	pData = WriteAnimations( pData, pStart, 0 );
	CheckFileBuffer( "animation data" );

	WriteSequenceInfo( );
	CheckFileBuffer( "sequence info" );
	g_sizereport_sequences = pData - pStart - total;
	printf("sequences %6d bytes (%d frames) [%d:%02d]\n", pData - pStart - total, totalframes, (int)totalseconds / 60, (int)totalseconds % 60 );
	total  = pData - pStart;

	WriteModel( );
	CheckFileBuffer( "model data" );
	g_sizereport_models_bytes = pData - pStart - total;
	printf("models    %6d bytes\n", pData - pStart - total );
	total  = pData - pStart;

	if (!split_textures)
	{
		WriteTextures( );
		CheckFileBuffer( "texture data" );
		g_sizereport_textures = pData - pStart - total;
		printf("textures  %6d bytes\n", pData - pStart - total );
	}

	phdr->length = pData - pStart;

	printf("total     %6d\n", phdr->length );
	SizeReport_Print( phdr->length );
	CheckOutputResourceSize( outname, phdr->length );

	printf ("writing %s:\n", outname);
	modelouthandle = SafeOpenWrite (outname);
	SafeWrite( modelouthandle, pStart, phdr->length );
	OutputSummary_Add( outname, phdr->length );
	OutputSummary_Print();

	fclose (modelouthandle);
}



