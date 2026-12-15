/*
==============================================================================

                                 DOOM Retro
           The classic, refined DOOM source port. For Windows PC.

==============================================================================

    Copyright © 1993-2027 by id Software LLC, a ZeniMax Media company.
    Copyright © 2013-2027 by Brad Harding <mailto:brad@doomretro.com>.

    This file is a part of DOOM Retro.

    DOOM Retro is free software: you can redistribute it and/or modify it
    under the terms of the GNU General Public License as published by the
    Free Software Foundation, either version 3 of the license, or (at your
    option) any later version.

    DOOM Retro is distributed in the hope that it will be useful, but
    WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU
    General Public License for more details.

    You should have received a copy of the GNU General Public License
    along with DOOM Retro. If not, see <https://www.gnu.org/licenses/>.

    DOOM is a registered trademark of id Software LLC, a ZeniMax Media
    company, in the US and/or other countries, and is used without
    permission. All other trademarks are the property of their respective
    holders. DOOM Retro is in no way affiliated with nor endorsed by
    id Software.

==============================================================================
*/

#include <ctype.h>
#include <limits.h>
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "c_console.h"
#include "d_loop.h"
#include "d_main.h"
#include "doomstat.h"
#include "i_colors.h"
#include "i_system.h"
#include "i_video.h"
#include "m_config.h"
#include "m_fixed.h"
#include "p_mobj.h"
#include "p_spec.h"
#include "r_bsp.h"
#include "r_data.h"
#include "r_draw.h"
#include "r_main.h"
#include "r_state.h"
#include "r_things.h"
#include "r_voxels.h"
#include "sprites.h"
#include "tables.h"
#include "v_video.h"
#include "w_wad.h"

static voxel_t          **bindings;
static bool             *spritereplaced;
static voxel_t          **modelsbylump;
static bool             treeshadowset;
static visvoxel_t       *visvoxels;
static int              numvisvoxels;
static int              maxvisvoxels;
static fixed_t          eyex, eyey;
static int              drawx1, drawx2;
static unsigned int     *shadowstamps;
static unsigned int     shadowstamp;
static int              shadowcliptop[MAXWIDTH];
static int              shadowclipbot[MAXWIDTH];
static int              cellcliptop[MAXWIDTH];
static int              cellclipbot[MAXWIDTH];

static voxeldepth_t     *voxeldepth;
static unsigned int     voxelframe;

static subsector_t      *lightsubsector;
static vxlighting_t     lightsubsectorlighting;

static bool             vxwhite;
static bool             vxinsideexplosion;
static const byte       *vxbrightmap;
static const byte       *vxtranslation;

static fixed_t VX_ProjectScreenX(fixed_t x, fixed_t scale)
{
    const int64_t   limit = (int64_t)MAXWIDTH * FRACUNIT;
    const int64_t   projected = (int64_t)centerxfrac + (((int64_t)x * scale) >> FRACBITS);

    return (fixed_t)(projected < -limit ? -limit : (projected > limit * 2 ? limit * 2 : projected));
}

static fixed_t VX_ProjectScreenY(fixed_t z, fixed_t scale)
{
    const int64_t   limit = (int64_t)MAXHEIGHT * FRACUNIT;
    const int64_t   projected = (int64_t)centeryfrac - (((int64_t)z * scale) >> FRACBITS);

    return (fixed_t)(projected < -limit ? -limit : (projected > limit * 2 ? limit * 2 : projected));
}

static const byte *VX_TintForThing(const mobj_t *thing)
{
    if (!r_sprites_translucency)
        return NULL;

    if (thing->state && thing->state->tranmap && !(thing->flags & MF_FUZZ))
        return thing->state->tranmap;

    return R_GetColumnTint(viewplayer && ISINVULNERABILITYCOLORMAP(viewplayer->fixedcolormap) && r_textures ?
        thing->altcolfunc : thing->colfunc);
}

static byte VX_LitColor(const vxlighting_t *light, byte color,
    const byte *dither, const int row, const byte *tint, const byte under)
{
    byte    lit;

    if (vxwhite)
        color = nearestwhite;
    else
    {
        const bool  bright = (vxbrightmap && vxbrightmap[color]);

        if (vxtranslation)
            color = vxtranslation[color];

        if (bright)
            return light->sectorcolormap[(tint ? tint[(under << 8) + fullcolormap[color]] : fullcolormap[color])];
    }

    lit = (dither && dither[R_GetDitherRow(row)] ? light->nextcolormap : light->colormap)[color];

    return light->sectorcolormap[(tint ? tint[(under << 8) + lit] : lit)];
}

static void VX_UpdateCellLighting(const vissprite_t *spr, const fixed_t wx, const fixed_t wy, vxlighting_t *light)
{
    subsector_t *subsector = R_PointInSubsector(wx, wy);

    if (subsector != lightsubsector)
    {
        sector_t    *sector = subsector->sector;
        sector_t    tempsec;
        int         floorlightlevel;
        int         ceilinglightlevel;
        int         lightlevel;
        const int   scaleindex = MIN(spr->scale >> LIGHTSCALESHIFT, MAXLIGHTSCALE - 1);

        R_FakeFlat(sector, &tempsec, &floorlightlevel, &ceilinglightlevel, false);

        lightlevel = (floorlightlevel + ceilinglightlevel) >> 1;

        lightsubsectorlighting.colormap =
            scalelight[BETWEEN(0, ((lightlevel - 2) >> LIGHTSEGSHIFT) + extralight, LIGHTLEVELS - 1)][scaleindex];
        lightsubsectorlighting.nextcolormap =
            scalelight[BETWEEN(0, ((lightlevel + 2) >> LIGHTSEGSHIFT) + extralight, LIGHTLEVELS - 1)][scaleindex];
        lightsubsectorlighting.rows = scalelight[BETWEEN(0, ((lightlevel - 2) >> LIGHTSEGSHIFT) + extralight, LIGHTLEVELS - 1)];
        lightsubsectorlighting.nextrows = scalelight[BETWEEN(0, ((lightlevel + 2) >> LIGHTSEGSHIFT) + extralight, LIGHTLEVELS - 1)];
        lightsubsectorlighting.sectorcolormap = R_GetSectorColormap(sector);
        lightsubsector = subsector;
    }

    *light = lightsubsectorlighting;
}

static bool VX_DepthPass(const int pixel, const fixed_t depth, const int owner, byte *under)
{
    voxeldepth_t    *d = &voxeldepth[pixel];

    if (d->frame != voxelframe)
    {
        d->frame = voxelframe;
        d->owner = 0;
    }

    if (d->owner && d->owner != owner && d->depth > depth)
        return false;

    if (d->owner == owner)
        *under = d->under;
    else
        d->under = *under;

    d->depth = depth;
    d->owner = owner;
    return true;
}

static unsigned int VX_ReadU32(const byte *p)
{
    return ((unsigned int)p[0] | (unsigned int)p[1] << 8 | (unsigned int)p[2] << 16 | (unsigned int)p[3] << 24);
}

static fixed_t VX_ReadPivot(const byte *p)
{
    return (fixed_t)((int64_t)(signed int)VX_ReadU32(p) * (FRACUNIT >> 8));
}

// Remaps a voxel's 6-bit palette to the game's palette
static void VX_BuildRemap(const byte *playpal, const byte *voxelpalette, byte *remap)
{
    static byte cachedpalette[768];
    static byte cachedplaypal[768];
    static byte cachedremap[256];
    static bool cached;
    byte        *doompal;
    int         saturated = 0;
    int         aligned = 0;
    bool        recolor;

    if (cached && !memcmp(cachedpalette, voxelpalette, 768) && !memcmp(cachedplaypal, playpal, 768))
    {
        memcpy(remap, cachedremap, 256);
        return;
    }

    doompal = W_CacheLumpNameFromResourceWAD("PLAYPAL");

    for (int i = 0; i < 256; i++)
    {
        const vector_t  hsv = I_GetHSV(&doompal[i * 3]);

        if (hsv.y >= 0.4f && hsv.z >= 0.25f)
        {
            saturated++;
            aligned += I_SameColor(&doompal[i * 3], &playpal[i * 3]);
        }
    }

    recolor = (aligned * 100 >= saturated * 85);

    for (int i = 0; i < 256; i++)
    {
        const int   red = (voxelpalette[i * 3] << 2);
        const int   green = (voxelpalette[i * 3 + 1] << 2);
        const int   blue = (voxelpalette[i * 3 + 2] << 2);
        const int   doomcolor = I_GetNearestColor(doompal, red, green, blue);

        if (recolor && I_SameColor(&doompal[doomcolor * 3], &playpal[doomcolor * 3]))
            remap[i] = (byte)doomcolor;
        else
            remap[i] = (byte)I_GetNearestColor((byte *)playpal, red, green, blue);
    }

    memcpy(cachedpalette, voxelpalette, 768);
    memcpy(cachedplaypal, playpal, 768);
    memcpy(cachedremap, remap, 256);

    cached = true;
}

static voxel_t *VX_Decode(const byte *source, int length)
{
    const byte  *p = source;
    const byte  *end = source + length;
    byte        *playpal;
    voxel_t     *v;
    int         xoffsets[257];
    int         minoffset = INT32_MAX;
    int         maxoffset = 0;
    int         numoffsets;
    byte        remap[256];
    fixed_t     xradius, yradius, zradius;

    if (length < 40 + 768)
        return NULL;

    v = I_Calloc(1, sizeof(*v));
    p += 4;
    v->xsize = (int)VX_ReadU32(p);
    p += 4;
    v->ysize = (int)VX_ReadU32(p);
    p += 4;
    v->zsize = (int)VX_ReadU32(p);
    p += 4;

    if (v->xsize <= 0 || v->xsize > 256
        || v->ysize <= 0 || v->ysize > 256
        || v->zsize <= 0 || v->zsize > 256)
        goto badvoxel;

    v->xpivot = VX_ReadPivot(p);
    p += 4;
    v->ypivot = VX_ReadPivot(p);
    p += 4;
    v->zpivot = VX_ReadPivot(p);
    p += 4;

    xradius = MAX(v->xpivot, (v->xsize << FRACBITS) - v->xpivot);
    yradius = MAX(v->ypivot, (v->ysize << FRACBITS) - v->ypivot);
    zradius = MAX(v->zpivot, (v->zsize << FRACBITS) - v->zpivot);
    v->lodradius = MAX((fixed_t)sqrt((double)((int64_t)xradius * xradius + (int64_t)yradius * yradius)), zradius);

    if (p + (v->xsize + 1) * 4 > end - 768)
        goto badvoxel;

    for (int x = 0; x <= v->xsize; x++, p += 4)
        xoffsets[x] = (int)VX_ReadU32(p);

    numoffsets = v->xsize * (v->ysize + 1);

    if (p + numoffsets * 2 > end - 768)
        goto badvoxel;

    v->offsets = I_Malloc(numoffsets * sizeof(*v->offsets));

    for (int x = 0; x < v->xsize; x++)
        for (int y = 0; y <= v->ysize; y++, p += 2)
        {
            const int   offset = (p[0] | p[1] << 8) + xoffsets[x];

            v->offsets[y * v->xsize + x] = offset;
            minoffset = MIN(minoffset, offset);
            maxoffset = MAX(maxoffset, offset);
        }

    if (minoffset < 0 || maxoffset <= minoffset || 7 * 4 + maxoffset > length - 768)
        goto badvoxel;

    v->data = I_Malloc(maxoffset - minoffset);
    memcpy(v->data, source + 7 * 4 + minoffset, maxoffset - minoffset);

    for (int i = 0; i < numoffsets; i++)
        v->offsets[i] -= minoffset;

    playpal = W_CacheLumpName("PLAYPAL");

    VX_BuildRemap(playpal, source + length - 768, remap);

    for (int x = 0; x < v->xsize; x++)
        for (int y = 0; y < v->ysize; y++)
        {
            byte    *slab = v->data + v->offsets[y * v->xsize + x];
            byte    *slabend = v->data + v->offsets[(y + 1) * v->xsize + x];

            while (slab + 3 <= slabend)
            {
                const int   len = slab[1];

                slab += 3;

                if (slab + len > slabend)
                    break;

                for (int i = 0; i < len; i++)
                    slab[i] = remap[slab[i]];

                slab += len;
            }
        }

    return v;

badvoxel:
    free(v->offsets);
    free(v->data);
    free(v);

    return NULL;
}

static voxel_t *VX_ModelForName(const char *name)
{
    const int   lump = W_CheckNumForNameInNamespace(name, ns_voxels);

    if (lump < 0)
        return NULL;

    if (!modelsbylump[lump])
    {
        const byte  *data = W_CacheLumpNum(lump);

        modelsbylump[lump] = VX_Decode(data, W_LumpLength(lump));
        W_ReleaseLumpNum(lump);
    }

    return modelsbylump[lump];
}

static int VX_FindSprite(const char *name)
{
    // VoxelDoom uses alternate sprite families for the four spheres so
    // GZDoom can toggle them. Map those families back to vanilla actors.
    static const struct
    {
        const char  *voxel;
        const char  *doom;
    } aliases[] = {
        { "VINV", "PINV" },
        { "VOUL", "SOUL" },
        { "VINS", "PINS" },
        { "VEGA", "MEGA" },
        { "VISL", "MISL" }
    };

    for (int alias = 0; alias < arrlen(aliases); alias++)
        if (!strncasecmp(name, aliases[alias].voxel, 4))
        {
            name = aliases[alias].doom;
            break;
        }

    for (int i = 0; i < numsprites; i++)
        if (sprnames[i] && !strncasecmp(sprnames[i], name, 4))
            return i;

    return -1;
}

static void VX_ParseVoxelDef(const byte *data, int length)
{
    char        *p = (char *)data;
    const char  *end = p + length;

    while (p < end)
    {
        char    key[9] = { 0 };
        char    model[9] = { 0 };
        char    *lineend;
        int     keylen = 0;
        int     modellen = 0;

        while (p < end && isspace((unsigned char)*p))
            p++;

        if (p + 1 < end && p[0] == '/' && p[1] == '/')
        {
            while (p < end && *p != '\n')
                p++;

            continue;
        }

        if (p + 1 < end && p[0] == '/' && p[1] == '*')
        {
            p += 2;

            while (p + 1 < end && !(p[0] == '*' && p[1] == '/'))
                p++;

            p += (p + 1 < end ? 2 : 0);
            continue;
        }

        if (p >= end || !(isalnum((unsigned char)*p) || strchr("[]^\\", *p)))
        {
            p++;
            continue;
        }

        while (p < end && (isalnum((unsigned char)*p) || strchr("[]^\\", *p)))
        {
            if (keylen < 8)
                key[keylen++] = *p;

            p++;
        }

        while (p < end && isspace((unsigned char)*p))
            p++;

        if (p >= end || *p++ != '=')
            continue;

        while (p < end && isspace((unsigned char)*p))
            p++;

        if (p >= end || *p++ != '"')
            continue;

        while (p < end && *p != '"')
        {
            if (modellen < 8)
                model[modellen++] = *p;

            p++;
        }

        if (p < end)
            p++;

        lineend = p;

        while (lineend < end && *lineend != '\n')
            lineend++;

        if (keylen >= 5)
        {
            const int   spr = VX_FindSprite(key);
            int         frame = key[4] - 'A';

            if (key[4] == '^' || key[4] == '\\')
                frame = 27;
            else if (key[4] == '[')
                frame = 26;
            else if (key[4] == ']')
                frame = 28;

            if (spr >= 0 && frame >= 0 && frame < VX_MAXFRAMES
                && (!spritereplaced[spr] || r_voxels == r_voxels_on))
            {
                voxel_t *v = VX_ModelForName(model);

                if (v)
                    bindings[spr * VX_MAXFRAMES + frame] = v;
            }
        }

        p = lineend;
    }
}

void VX_Init(void)
{
    if (modelsbylump)
        for (int i = 0; i < numlumps; i++)
            if (modelsbylump[i])
            {
                free(modelsbylump[i]->offsets);
                free(modelsbylump[i]->data);
                free(modelsbylump[i]);
            }

    free(bindings);
    free(modelsbylump);
    free(spritereplaced);

    numvisvoxels = 0;

    if (treeshadowset)
    {
        mobjinfo[MT_MISC76].flags2 &= ~MF2_CASTSHADOW;
        treeshadowset = false;
    }

    bindings = I_Calloc((size_t)numsprites * VX_MAXFRAMES, sizeof(*bindings));
    modelsbylump = I_Calloc(numlumps, sizeof(*modelsbylump));
    spritereplaced = I_Calloc(numsprites, sizeof(*spritereplaced));

    if (r_voxels == r_voxels_off)
        return;

    for (int i = 0; i < numspritelumps; i++)
    {
        const lumpinfo_t    *lump = lumpinfo[firstspritelump + i];

        if (lump->wadfile->type != PWAD || D_IsResourceWAD(lump->wadfile->path))
            continue;

        for (int spr = 0; spr < numsprites; spr++)
            if (sprnames[spr] && !strncasecmp(lump->name, sprnames[spr], 4))
                spritereplaced[spr] = true;
    }

    for (int spr = 0; spr < numsprites; spr++)
    {
        if (spritereplaced[spr] && r_voxels == r_voxels_auto)
            continue;

        for (int frame = 0; frame < VX_MAXFRAMES; frame++)
        {
            char    name[9] = { 0 };
            char    framechar = (frame == 26 ? '[' : (frame == 27 ? '^' : (frame == 28 ? ']' : 'A' + frame)));

            if (!sprnames[spr])
                continue;

            M_snprintf(name, sizeof(name), "%.4s%c", sprnames[spr], framechar);
            bindings[spr * VX_MAXFRAMES + frame] = VX_ModelForName(name);

            if (!bindings[spr * VX_MAXFRAMES + frame] && spr == SPR_MISL && frame >= 1 && frame <= 3)
            {
                name[0] = 'V';
                name[1] = 'I';
                name[2] = 'S';
                name[3] = 'L';
                bindings[spr * VX_MAXFRAMES + frame] = VX_ModelForName(name);
            }
        }
    }

    for (int i = 0; i < numlumps; i++)
        if (lumpinfo[i]->namespace == ns_global && !strncasecmp(lumpinfo[i]->name, "VOXELDEF", 8))
            VX_ParseVoxelDef(W_CacheLumpNum(i), W_LumpLength(i));

    for (int frame = 0; frame < VX_MAXFRAMES; frame++)
    {
        bindings[SPR_BLUD * VX_MAXFRAMES + frame] = NULL;
        bindings[SPR_PUFF * VX_MAXFRAMES + frame] = NULL;
    }

    if (bindings[SPR_TRE2 * VX_MAXFRAMES] && !(mobjinfo[MT_MISC76].flags2 & MF2_CASTSHADOW))
    {
        mobjinfo[MT_MISC76].flags2 |= MF2_CASTSHADOW;
        treeshadowset = true;
    }
}

bool VX_SpriteHasVoxels(const int spr)
{
    if (!bindings || spr < 0 || spr >= numsprites)
        return false;

    for (int frame = 0; frame < VX_MAXFRAMES; frame++)
        if (bindings[spr * VX_MAXFRAMES + frame])
            return true;

    return false;
}

void VX_ClearVoxels(void)
{
    numvisvoxels = 0;

    if (!++voxelframe)
    {
        if (voxeldepth)
            memset(voxeldepth, 0, MAXSCREENAREA * sizeof(*voxeldepth));

        voxelframe = 1;
    }
}

static int VX_NewVisVoxel(void)
{
    if (numvisvoxels >= maxvisvoxels)
    {
        maxvisvoxels = (maxvisvoxels ? maxvisvoxels * 2 : 128);
        visvoxels = I_Realloc(visvoxels, maxvisvoxels * sizeof(*visvoxels));
    }

    return numvisvoxels++;
}

bool VX_ProjectVoxel(mobj_t *thing, fixed_t gx, fixed_t gy, fixed_t gz)
{
    const int   spr = thing->sprite;
    const int   frame = (thing->frame & FF_FRAMEMASK);
    voxel_t     *v;
    fixed_t     dx, dy;
    fixed_t     maxdistance;
    fixed_t     tx, ty;
    fixed_t     c;
    fixed_t     s;
    fixed_t     cornersx[4], cornersy[4];
    int64_t     rightedge;
    bool        outsideleft = true;
    bool        outsideright = true;
    fixed_t     xscale;
    angle_t     angle;
    angle_t     angleoffset;
    int         x1 = viewwidth - 1;
    int         x2 = 0;
    int         index;
    visvoxel_t  *vv;
    vissprite_t *vis;
    fixed_t     relative;
    fixed_t     tlx, tly;
    fixed_t     rockx = 0, rocky = 0;
    bool        spin = false;

    if (!bindings || spr < 0 || spr >= numsprites || frame >= VX_MAXFRAMES)
        return false;

    if (!(v = bindings[spr * VX_MAXFRAMES + frame]))
        return false;

    dx = gx - viewx;
    dy = gy - viewy;
    maxdistance = (fixed_t)MIN((int64_t)VX_MAXDISTANCE, (int64_t)v->lodradius * VX_LODRADIUSFACTOR);

    if ((int64_t)dx * dx + (int64_t)dy * dy > (int64_t)maxdistance * maxdistance)
        return false;

    tx = FixedMul(dx, viewsin) - FixedMul(dy, viewcos);
    ty = FixedMul(dx, viewcos) + FixedMul(dy, viewsin);

    if (ty < -(v->xsize + v->ysize) * FRACUNIT)
        return true;

    xscale = (ty < VX_MINZ ? 15000 * FRACUNIT - ty : FixedDiv(projection, ty));

    if (thing->flags & MF_SPECIAL)
    {
        const int       lump = sprites[spr].spriteframes[frame].lump[0];
        const fixed_t   topoffset = (thing->info->dehacked || !r_fixspriteoffsets ? spritetopoffset[lump] : newspritetopoffset[lump]);
        const fixed_t   lift = MAX(0, topoffset - spriteheight[lump] - (v->zpivot - (v->zsize << FRACBITS)));

        gz += lift;

        if (spr == SPR_PINV || spr == SPR_PINS || spr == SPR_SOUL || spr == SPR_MEGA)
            angle = R_PointToAngle(gx, gy) + ANG180;
        else if (r_voxelangles == r_voxelangles_spin)
        {
            const int64_t   phase = (int64_t)(maptime + thing->floatbob * 2) * FRACUNIT
                                + (interpolatesprites && !paused && !menuactive ? fractionaltic : 0);

            angle = thing->angle - (angle_t)(((uint64_t)(phase % ((int64_t)VX_SPINTICS * FRACUNIT)) << 32)
                / ((uint64_t)VX_SPINTICS * FRACUNIT));

            gz += MAX(0, VX_HOVERZ - lift);
            spin = true;
        }
        else if (r_voxelangles == r_voxelangles_face)
            angle = viewangle + ANG180;
        else
            angle = thing->angle;
    }
    else if (thing->type == MT_SPAWNSHOT)
    {
        const int64_t   phase = (int64_t)maptime * FRACUNIT
                            + (interpolatesprites && !paused && !menuactive ? fractionaltic : 0);

        angle = thing->angle - (angle_t)(((uint64_t)(phase % ((int64_t)VX_FASTSPINTICS * FRACUNIT)) << 32)
            / ((uint64_t)VX_FASTSPINTICS * FRACUNIT));
        spin = true;
    }
    else
        angle = thing->angle;

    angleoffset = thing->info->angleoffset;
    angleoffset = ((angleoffset % 45) ? angleoffset * (ANG45 / 45) : ANG45 * (angleoffset / 45));
    angle += angleoffset;

    if ((thing->flags2 & MF2_FEETARECLIPPED) && !(thing->flags2 & MF2_NOLIQUIDBOB)
        && !thing->subsector->sector->heightsec && r_liquid_bobsprites && r_liquid_rocksprites && !spin)
    {
        const fixed_t       factor = BETWEEN(FRACUNIT / 2, FixedDiv(v->zsize << FRACBITS,
                                MAX(MAX(v->xsize, v->ysize) << FRACBITS, FRACUNIT)), FRACUNIT * 2);
        const fixed_t       slope = BETWEEN(-FRACUNIT / 7, FixedMul(animatedliquiddiffs[((thing->floatbob
                                + liquidrocktic) & (ANIMATEDLIQUIDDIFFS - 1))] * 3 / 2, factor), FRACUNIT / 7);
        const unsigned int  axis = ((unsigned int)(thing->floatbob * 2654435761u) >> 8) & FINEMASK;

        rockx = FixedMul(slope, finecosine[axis]);
        rocky = FixedMul(slope, finesine[axis]);
    }

    relative = (ANG180 - viewangle + angle) >> ANGLETOFINESHIFT;
    c = finecosine[relative];
    s = finesine[relative];

    tlx = tx - FixedMul(v->xpivot, c) - FixedMul(v->ypivot, s);
    tly = ty - FixedMul(v->xpivot, s) + FixedMul(v->ypivot, c);

    cornersx[0] = tlx;
    cornersy[0] = tly;
    cornersx[1] = tlx + v->ysize * s;
    cornersy[1] = tly - v->ysize * c;
    cornersx[2] = cornersx[1] + v->xsize * c;
    cornersy[2] = cornersy[1] + v->xsize * s;
    cornersx[3] = tlx + v->xsize * c;
    cornersy[3] = tly + v->xsize * s;

    rightedge = ((int64_t)viewwidth << FRACBITS) - centerxfrac;

    for (int i = 0; i < 4; i++)
    {
        const int64_t   proj = (int64_t)cornersx[i] * projection;

        outsideleft = (outsideleft && proj + (int64_t)centerxfrac * cornersy[i] < 0);
        outsideright = (outsideright && proj - rightedge * cornersy[i] >= 0);
    }

    if (outsideleft || outsideright)
        return true;

    for (int i = 0; i < 4; i++)
    {
        int x;

        // A footprint crossing the near plane may cover the whole view.
        // Keep it as a voxel; individual cells are clipped while drawing.
        if (cornersy[i] < VX_MINZ)
        {
            x1 = 0;
            x2 = viewwidth - 1;
            break;
        }

        x = VX_ProjectScreenX(cornersx[i], FixedDiv(projection, cornersy[i])) >> FRACBITS;

        x1 = MIN(x1, x);
        x2 = MAX(x2, x);
    }

    x1 = BETWEEN(0, x1, viewwidth - 1);
    x2 = BETWEEN(0, x2, viewwidth - 1);

    index = VX_NewVisVoxel();

    vv = &visvoxels[index];

    vv->model = v;
    vv->angle = angle;
    vv->tlx = tlx;
    vv->tly = tly;
    vv->c = c;
    vv->s = s;
    vv->liquidclip = false;
    vv->rockx = rockx;
    vv->rocky = rocky;
    vv->shadow = ((thing->flags2 & MF2_CASTSHADOW) && r_shadows && !fixedcolormap && xscale >= FRACUNIT / 4
        && (int64_t)dx * dx <= (int64_t)SHADOWDISTANCE * SHADOWDISTANCE - (int64_t)dy * dy);
    vv->tint = VX_TintForThing(thing);
    vv->lightrows = NULL;
    vv->nextlightrows = NULL;
    vv->brightmap = NULL;

    if (usebrightmaps)
    {
        if (thing->state && thing->state->brightmap)
            vv->brightmap = thing->state->brightmap;
        else if (frame < sprites[spr].numframes)
            vv->brightmap = spritebrightmap[sprites[spr].spriteframes[frame].lump[0]];
    }

    vis = R_NewVisSprite();

    memset(vis, 0, sizeof(*vis));

    vis->voxelindex = index;
    vis->drawfunc = VX_DrawVoxel;
    vis->mobj = thing;
    vis->heightsec = thing->subsector->sector->heightsec;
    vis->scale = xscale;
    vis->gx = gx;
    vis->gy = gy;
    vis->gz = gz;
    vis->gzt = gz + v->zpivot;

    // Match DOOM Retro's sprite foot clipping in liquid sectors. Sink the
    // model slightly, then clip it against the animated liquid surface.
    if ((thing->flags2 & MF2_FEETARECLIPPED) && !thing->subsector->sector->heightsec
        && r_liquid_clipsprites && v->zsize >= 4 && !spin)
    {
        vis->gzt -= (MIN(v->zsize / 4, 10) << FRACBITS);
        vv->liquidclip = true;
        vv->liquidclipz = thing->subsector->sector->interpfloorheight
            + (r_liquid_bobsprites ? animatedliquiddiff : 0);
    }

    vis->x1 = x1;
    vis->x2 = x2;
    vis->fullbright = !!((thing->frame & FF_FULLBRIGHT) || thing->info->fullbright);
    vis->sectorcolormap = (viewplayer && ISINVULNERABILITYCOLORMAP(viewplayer->fixedcolormap) ?
        fullcolormap : R_GetSectorColormap(thing->subsector->sector));

    vv->percolumnlighting = (r_percolumnlighting && !vis->fullbright && !fixedcolormap
        && (thing->flags & (MF_SHOOTABLE | MF_CORPSE | MF_SPECIAL)));

    if (fixedcolormap)
        vis->colormap = vis->nextcolormap = fixedcolormap;
    else if (vis->fullbright)
        vis->colormap = vis->nextcolormap = fullcolormap;
    else
    {
        const short lightlevel = thing->subsector->sector->lightlevel;
        const int   light = BETWEEN(0, ((lightlevel - 2) >> LIGHTSEGSHIFT) + extralight, LIGHTLEVELS - 1);
        const int   nextlight = BETWEEN(0, ((lightlevel + 2) >> LIGHTSEGSHIFT) + extralight, LIGHTLEVELS - 1);
        const int   scaleindex = MIN(xscale >> LIGHTSCALESHIFT, MAXLIGHTSCALE - 1);

        vis->colormap = scalelight[light][scaleindex];
        vis->nextcolormap = scalelight[nextlight][scaleindex];

        vv->lightrows = scalelight[light];
        vv->nextlightrows = scalelight[nextlight];
    }

    return true;
}

static void VX_DrawFuzz(const int x, const int yl, const int yh)
{
    if (yl > yh)
        return;

    dc_x = x;
    dc_yl = MAX(0, yl);
    dc_yh = MIN(viewheight - 1, yh);

    // R_DrawFuzzColumn writes 2x2 blocks. Keep its final block
    // inside the view at the bottom and right edges. Normal sprite
    // posts satisfy these assumptions implicitly, but an enlarged
    // or near-plane-clipped voxel slab can reach the last row.
    if (!(dc_yl & 1))
        dc_yh = MIN(dc_yh, viewheight - 2);

    if (dc_x + 1 < viewwidth && dc_yh - dc_yl >= 2)
        R_DrawFuzzColumn();
}

static fixed_t VX_RockHeight(const vissprite_t *spr, const visvoxel_t *vv, const fixed_t cx, const fixed_t cy)
{
    const fixed_t   wx = viewx + FixedMul(cx, viewsin) + FixedMul(cy, viewcos) - spr->gx;
    const fixed_t   wy = viewy - FixedMul(cx, viewcos) + FixedMul(cy, viewsin) - spr->gy;

    return (FixedMul(wx, vv->rockx) + FixedMul(wy, vv->rocky));
}

static void VX_DrawColumn(const vissprite_t *spr, int x, int y, const bool nearcap)
{
    const visvoxel_t    *vv = &visvoxels[spr->voxelindex];
    const voxel_t       *v = vv->model;
    const int           offsets1 = v->offsets[y * v->xsize + x];
    const int           offsets2 = v->offsets[(y + 1) * v->xsize + x];
    int                 *sprcliptop = mceilingclip;
    int                 *sprclipbot = mfloorclip;
    int                 owner;
    int                 qux, quy;
    int                 quadrant;
    fixed_t             px[4], py[4];
    fixed_t             ax, ay;
    fixed_t             bx, by;
    fixed_t             cx, cy;
    fixed_t             dx, dy;
    fixed_t             ascale, bscale, cscale, dscale;
    byte                aface, bface;
    byte                *dest;
    static const int    acorners[9] = { 3, 3, 2, 0, -1, 2, 0, 1, 1 };
    static const byte   afaces[9] = { F_BACK, F_BACK, F_RIGHT, F_LEFT, 0, F_RIGHT, F_LEFT, F_FRONT, F_FRONT };
    static const byte   bfaces[9] = { F_LEFT, 0, F_BACK, 0, 0, 0, F_FRONT, 0, F_RIGHT };
    fixed_t             uxstart, uxend;
    int64_t             slopeab = 0;
    int64_t             slopebc = 0;
    fixed_t             rocka = 0;
    fixed_t             rockb = 0;
    fixed_t             rockc = 0;
    fixed_t             rockd = 0;
    int64_t             rslopeab = 0;
    int64_t             rslopebc = 0;
    vxlighting_t        light;
    fixed_t             cellx, celly;
    fixed_t             worldx, worldy;
    fixed_t             floorz, ceilingz;
    fixed_t             capleft = INT_MAX;
    fixed_t             capright = INT_MIN;
    const sector_t      *sector;
    bool                clipfloor;

    if (offsets1 >= offsets2)
        return;

    qux = (eyex < (x << FRACBITS) ? 0 : (eyex < ((x + 1) << FRACBITS) ? 1 : 2));
    quy = (eyey < (y << FRACBITS) ? 0 : (eyey < ((y + 1) << FRACBITS) ? 1 : 2));
    quadrant = quy * 3 + qux;

    if (!nearcap && quadrant == 4)
        return;

    px[0] = vv->tlx + x * vv->c + y * vv->s;
    py[0] = vv->tly + x * vv->s - y * vv->c;
    px[1] = px[0] + vv->s;
    py[1] = py[0] - vv->c;
    px[2] = px[1] + vv->c;
    py[2] = py[1] + vv->s;
    px[3] = px[0] + vv->c;
    py[3] = py[0] + vv->s;

    if (nearcap)
    {
        for (int i = 0; i < 4; i++)
        {
            const int   j = (i + 1) & 3;

            if ((py[i] < VX_MINZ) != (py[j] < VX_MINZ))
            {
                const fixed_t   intersection = px[i] + (fixed_t)((int64_t)(px[j] - px[i])
                                    * (VX_MINZ - py[i]) / (py[j] - py[i]));

                capleft = MIN(capleft, intersection);
                capright = MAX(capright, intersection);
            }
        }

        if (capleft >= capright)
            return;

        ax = dx = capleft;
        bx = cx = capright;
        ay = by = cy = dy = VX_MINZ;
    }
    else
    {
        int idx = acorners[quadrant];

        ax = px[idx];
        ay = py[idx];
        idx = (idx + 1) & 3;
        bx = px[idx];
        by = py[idx];
        idx = (idx + 1) & 3;
        cx = px[idx];
        cy = py[idx];
        idx = (idx + 1) & 3;
        dx = px[idx];
        dy = py[idx];

        if (ay < VX_MINZ && by < VX_MINZ && cy < VX_MINZ && dy < VX_MINZ)
            return;
    }

    owner = spr->voxelindex + 1;
    dest = screens[0] + viewwindowy * SCREENWIDTH + viewwindowx;

    // Clip cells which straddle the view plane instead of dropping the
    // entire cell. Dropped cells were the source of the alternating
    // screen-height bands seen when the camera approached a voxel.
    ay = MAX(ay, VX_MINZ);
    by = MAX(by, VX_MINZ);
    cy = MAX(cy, VX_MINZ);
    dy = MAX(dy, VX_MINZ);

    ascale = FixedDiv(projection, ay);
    bscale = FixedDiv(projection, by);
    cscale = FixedDiv(projection, cy);
    dscale = FixedDiv(projection, dy);
    ax = VX_ProjectScreenX(ax, ascale);
    bx = VX_ProjectScreenX(bx, bscale);
    cx = VX_ProjectScreenX(cx, cscale);
    dx = VX_ProjectScreenX(dx, dscale);
    aface = (nearcap ? F_LEFT : afaces[quadrant]);
    bface = (nearcap ? F_LEFT : bfaces[quadrant]);

    if (nearcap && (vv->rockx || vv->rocky))
    {
        rocka = rockd = VX_RockHeight(spr, vv, capleft, VX_MINZ);
        rockb = rockc = VX_RockHeight(spr, vv, capright, VX_MINZ);

        if (bx != ax)
            rslopeab = ((int64_t)(rockb - rocka) << 16) / (bx - ax);
    }
    else if (vv->rockx || vv->rocky)
    {
        const int   i0 = acorners[quadrant];
        const int   i1 = (i0 + 1) & 3;
        const int   i2 = (i1 + 1) & 3;
        const int   i3 = (i2 + 1) & 3;

        rocka = VX_RockHeight(spr, vv, px[i0], py[i0]);
        rockb = VX_RockHeight(spr, vv, px[i1], py[i1]);
        rockc = VX_RockHeight(spr, vv, px[i2], py[i2]);
        rockd = VX_RockHeight(spr, vv, px[i3], py[i3]);

        if (bx != ax)
            rslopeab = ((int64_t)(rockb - rocka) << 16) / (bx - ax);

        if (cx != bx)
            rslopebc = ((int64_t)(rockc - rockb) << 16) / (cx - bx);
    }

    uxstart = MAX(((ax - 1) | FRACMASK) + 1, drawx1 << FRACBITS);
    uxend = MIN(MAX(cx, bx), (drawx2 + 1) << FRACBITS);

    if (bx != ax)
        slopeab = ((int64_t)(bscale - ascale) << 16) / (bx - ax);

    if (cx != bx)
        slopebc = ((int64_t)(cscale - bscale) << 16) / (cx - bx);

    light.colormap = spr->colormap;
    light.nextcolormap = spr->nextcolormap;
    light.sectorcolormap = spr->sectorcolormap;
    light.rows = vv->lightrows;
    light.nextrows = vv->nextlightrows;

    if (uxstart >= uxend)
        return;

    cellx = (nearcap ? capleft + (capright - capleft) / 2 : px[0] + ((vv->s + vv->c) >> 1));
    celly = (nearcap ? VX_MINZ : py[0] + ((vv->s - vv->c) >> 1));
    worldx = viewx + FixedMul(cellx, viewsin) + FixedMul(celly, viewcos);
    worldy = viewy - FixedMul(cellx, viewcos) + FixedMul(celly, viewsin);
    sector = R_PointInSubsector(worldx, worldy)->sector;
    floorz = sector->interpfloorheight - viewz;
    ceilingz = sector->interpceilingheight - viewz;
    clipfloor = (sector->terraintype < LIQUID || sector->heightsec);

    R_ClipToDrawSegs(uxstart >> FRACBITS, (uxend - 1) >> FRACBITS,
        FixedDiv(projection, MAX(celly, VX_MINZ)), worldx, worldy, cellcliptop, cellclipbot, true,
        (vv->liquidclip ? spr->mobj->subsector->sector : NULL));

    mceilingclip = sprcliptop;
    mfloorclip = sprclipbot;

    if (vv->percolumnlighting)
        VX_UpdateCellLighting(spr, worldx, worldy, &light);

    for (fixed_t ux = uxstart; ux < uxend; ux += FRACUNIT)
    {
        fixed_t     scale;
        fixed_t     iscale = 0;
        fixed_t     widescale = 0;
        fixed_t     colrock = 0;
        fixed_t     rockdiff = 0;
        bool        widescaleset = false;
        const byte  *dither;
        const int   screenx = ux >> FRACBITS;
        const byte  *slab = v->data + offsets1;
        const byte  *slabend = v->data + offsets2;
        const byte  sideface = (ux > bx ? bface : aface);
        fixed_t     cliptop;
        fixed_t     clipbottom;

        if (screenx > drawx2)
            break;

        if (screenx < drawx1)
            continue;

        cliptop = BETWEEN(0, (MAX(mceilingclip[screenx], cellcliptop[screenx]) + 1) << FRACBITS,
            (viewheight << FRACBITS));
        clipbottom = BETWEEN(-1, (MIN(mfloorclip[screenx], cellclipbot[screenx]) << FRACBITS) - 1,
            (viewheight << FRACBITS) - 1);

        if (cliptop > clipbottom)
            continue;

        if (ux > bx && cx != bx)
            scale = bscale + (fixed_t)((slopebc * (ux - bx)) >> 16);
        else if (bx != ax)
            scale = ascale + (fixed_t)((slopeab * (ux - ax)) >> 16);
        else
            scale = bscale;

        if (scale <= 0)
            continue;

        cliptop = MAX(cliptop, VX_ProjectScreenY(ceilingz, scale));

        if (clipfloor)
            clipbottom = MIN(clipbottom, VX_ProjectScreenY(floorz, scale) - 1);

        if (cliptop > clipbottom)
            continue;

        if (vv->rockx || vv->rocky)
        {
            if (ux > bx && cx != bx)
                colrock = rockb + (fixed_t)((rslopebc * (ux - bx)) >> 16);
            else if (bx != ax)
                colrock = rocka + (fixed_t)((rslopeab * (ux - ax)) >> 16);
            else
                colrock = rockb;
        }

        if (light.rows)
        {
            const int   scaleindex = MIN(scale >> LIGHTSCALESHIFT, MAXLIGHTSCALE - 1);

            light.colormap = light.rows[scaleindex];
            light.nextcolormap = light.nextrows[scaleindex];
        }

        dither = (r_ditheredlighting ? R_GetDitherColumn(screenx, (scale >> 5) & 255) : NULL);

        if (vv->liquidclip)
        {
            clipbottom = MIN(clipbottom, centeryfrac - FixedMul(vv->liquidclipz - viewz, scale) - 1);

            if (cliptop > clipbottom)
                continue;
        }

        while (slab + 3 <= slabend)
        {
            const int       top = *slab++;
            const int       len = *slab++;
            int             face = *slab++;
            const fixed_t   topz = spr->gzt - viewz - (top << FRACBITS) + colrock;
            const fixed_t   bottomz = topz - (len << FRACBITS);

            if (!len || slab + len > slabend)
                break;

            if (vxinsideexplosion)
                face = (F_LEFT | F_RIGHT | F_BACK | F_FRONT | F_TOP | F_BOTTOM);

            if (nearcap)
                face = F_LEFT;

            if (topz > ceilingz || (clipfloor && topz < floorz))
                face &= ~F_TOP;

            if (bottomz > ceilingz || (clipfloor && bottomz < floorz))
                face &= ~F_BOTTOM;

            if (!(face & sideface)
                && !((face & F_TOP) && topz < 0)
                && !((face & F_BOTTOM) && topz > (len << FRACBITS)))
            {
                slab += len;
                continue;
            }
            else
            {
                fixed_t         uy1 = VX_ProjectScreenY(topz, scale);
                fixed_t         uy2 = VX_ProjectScreenY(topz - (len << FRACBITS), scale);
                const fixed_t   originaluy1 = uy1;
                const fixed_t   originaluy2 = uy2;
                const bool      side = (!!(face & sideface) && originaluy2 >= cliptop && originaluy1 <= clipbottom);

                // Clamp both ends. The top and bottom face loops also use these
                // values, so one-sided clipping can otherwise write past the
                // framebuffer when a voxel crosses a floor or ceiling edge.
                uy1 = BETWEEN(cliptop, uy1, clipbottom);
                uy2 = BETWEEN(cliptop, uy2, clipbottom);

                if (((face & F_TOP) || (face & F_BOTTOM)) && !widescaleset)
                {
                    widescaleset = true;

                    if (ux > cx && bx != cx)
                        widescale = cscale + FixedMul(bscale - cscale, FixedDiv(ux - cx, bx - cx));
                    else if (ux > dx && cx != dx)
                        widescale = dscale + FixedMul(cscale - dscale, FixedDiv(ux - dx, cx - dx));
                    else if (dx != ax)
                        widescale = ascale + FixedMul(dscale - ascale, FixedDiv(ux - ax, dx - ax));

                    if (vv->rockx || vv->rocky)
                    {
                        fixed_t widerock = colrock;

                        if (ux > cx && bx != cx)
                            widerock = rockc + FixedMul(rockb - rockc, FixedDiv(ux - cx, bx - cx));
                        else if (ux > dx && cx != dx)
                            widerock = rockd + FixedMul(rockc - rockd, FixedDiv(ux - dx, cx - dx));
                        else if (dx != ax)
                            widerock = rocka + FixedMul(rockd - rocka, FixedDiv(ux - ax, dx - ax));

                        rockdiff = widerock - colrock;
                    }
                }

                if ((spr->mobj->flags & MF_FUZZ) && r_textures)
                {
                    fixed_t yl = uy1;
                    fixed_t yh = uy2;

                    if ((face & F_TOP) && topz < 0)
                        yl = MIN(yl, MAX(((VX_ProjectScreenY(topz + rockdiff, widescale) - 1) | FRACMASK) + 1, cliptop));
                    else if ((face & F_BOTTOM) && topz > (len << FRACBITS))
                        yh = MAX(yh, MIN(VX_ProjectScreenY(topz + rockdiff - (len << FRACBITS), widescale), clipbottom));

                    if (side)
                        VX_DrawFuzz(screenx, yl >> FRACBITS, yh >> FRACBITS);
                    else
                    {
                        if (yl < uy1)
                            VX_DrawFuzz(screenx, yl >> FRACBITS, (uy1 - 1) >> FRACBITS);

                        if (yh > uy2)
                            VX_DrawFuzz(screenx, (uy2 >> FRACBITS) + 1, yh >> FRACBITS);
                    }

                    slab += len;
                    continue;
                }

                if ((face & F_TOP) && topz < 0)
                {
                    // Start on an exact screen row. Without this ceil operation,
                    // the fractional top-face walk can stop one row before the
                    // side-face walk starts, leaving horizontal background-colored
                    // seams between otherwise adjacent voxel faces.
                    fixed_t uy = MAX(((VX_ProjectScreenY(topz + rockdiff, widescale) - 1) | FRACMASK) + 1, cliptop);
                    int     pixel = (uy >> FRACBITS) * SCREENWIDTH + screenx;

                    for (; uy < uy1; uy += FRACUNIT, pixel += SCREENWIDTH)
                    {
                        byte    under = dest[pixel];

                        if (VX_DepthPass(pixel, widescale, owner, &under))
                            dest[pixel] = VX_LitColor(&light, slab[0], dither, uy >> FRACBITS, vv->tint, under);
                    }
                }
                else if ((face & F_BOTTOM) && topz > (len << FRACBITS))
                {
                    fixed_t uy = MIN(VX_ProjectScreenY(topz + rockdiff - (len << FRACBITS), widescale), clipbottom);
                    int     pixel = (uy >> FRACBITS) * SCREENWIDTH + screenx;

                    for (; uy > uy2; uy -= FRACUNIT, pixel -= SCREENWIDTH)
                    {
                        byte    under = dest[pixel];

                        if (VX_DepthPass(pixel, widescale, owner, &under))
                            dest[pixel] = VX_LitColor(&light, slab[len - 1], dither, uy >> FRACBITS, vv->tint, under);
                    }
                }

                if (side)
                {
                    fixed_t uy = ((uy1 - 1) | FRACMASK) + 1;
                    int     pixel = (uy >> FRACBITS) * SCREENWIDTH + screenx;

                    if (!iscale)
                        iscale = FixedDiv(FRACUNIT, scale);

                    for (; uy <= uy2; uy += FRACUNIT, pixel += SCREENWIDTH)
                    {
                        byte    under = dest[pixel];

                        if (VX_DepthPass(pixel, scale, owner, &under))
                        {
                            const int   source = BETWEEN(0, (int)(((int64_t)((uy - originaluy1) >> FRACBITS)
                                * iscale) >> FRACBITS), len - 1);

                            dest[pixel] = VX_LitColor(&light, slab[source], dither, uy >> FRACBITS, vv->tint, under);
                        }
                    }
                }

                slab += len;
            }
        }
    }
}

static void VX_RecursiveDraw(const vissprite_t *spr, int x, int y, int width, int height)
{
    if (width == 1 && height == 1)
    {
        VX_DrawColumn(spr, x, y, false);
        return;
    }

    if (width >= height)
    {
        const int   left = width / 2;
        const int   right = width - left;

        if (eyex < ((x * 2 + width) << (FRACBITS - 1)))
        {
            VX_RecursiveDraw(spr, x + left, y, right, height);
            VX_RecursiveDraw(spr, x, y, left, height);
        }
        else
        {
            VX_RecursiveDraw(spr, x, y, left, height);
            VX_RecursiveDraw(spr, x + left, y, right, height);
        }
    }
    else
    {
        const int   top = height / 2;
        const int   bottom = height - top;

        if (eyey < ((y * 2 + height) << (FRACBITS - 1)))
        {
            VX_RecursiveDraw(spr, x, y + top, width, bottom);
            VX_RecursiveDraw(spr, x, y, width, top);
        }
        else
        {
            VX_RecursiveDraw(spr, x, y, width, top);
            VX_RecursiveDraw(spr, x, y + top, width, bottom);
        }
    }
}

static int VX_ClipNear(const vxpoint_t *in, vxpoint_t *out)
{
    int n = 0;

    for (int i = 0; i < 4; i++)
    {
        const vxpoint_t a = in[i];
        const vxpoint_t b = in[(i + 1) & 3];
        const bool      ain = (a.y >= VX_MINZ);
        const bool      bin = (b.y >= VX_MINZ);

        if (ain)
            out[n++] = a;

        if (ain != bin)
        {
            const int64_t   t = ((int64_t)(VX_MINZ - a.y) << FRACBITS) / (b.y - a.y);

            out[n].x = a.x + (fixed_t)(((int64_t)(b.x - a.x) * t) >> FRACBITS);
            out[n].y = VX_MINZ;
            n++;
        }
    }

    return n;
}

// Projects each column of voxels straight down onto the floor beneath it, so
// the shadow of a voxel hanging over a ledge is split across different heights.
static void VX_DrawShadow(const vissprite_t *spr)
{
    const visvoxel_t    *vv = &visvoxels[spr->voxelindex];
    const voxel_t       *v = vv->model;
    const mobj_t        *mobj = spr->mobj;
    byte                *dest = screens[0] + viewwindowy * SCREENWIDTH + viewwindowx;
    const byte          black = spr->colormap[nearestblack];
    const byte          *tint;
    const byte          *softtints[3];
    const int64_t       distx = (int64_t)spr->gx - viewx;
    const int64_t       disty = (int64_t)spr->gy - viewy;
    bool                soft;
    unsigned int        mark;
    int                 bx1 = INT_MAX, bx2 = INT_MIN;
    int                 by1 = INT_MAX, by2 = INT_MIN;

    R_GetShadowTints(mobj, spr->fullbright, black, &tint, softtints);

    soft = (r_shadows_soft && tint && distx * distx + disty * disty
        < (int64_t)SHADOWSOFTDISTANCE * SHADOWSOFTDISTANCE);

    if (!shadowstamps)
        shadowstamps = I_Calloc(MAXSCREENAREA, sizeof(*shadowstamps));

    if (++shadowstamp >= 0x80000000u)
    {
        memset(shadowstamps, 0, MAXSCREENAREA * sizeof(*shadowstamps));
        shadowstamp = 1;
    }

    mark = shadowstamp << 1;

    for (int x = 0; x < v->xsize; x++)
        for (int y = 0; y < v->ysize; y++)
        {
            const int       offset1 = v->offsets[y * v->xsize + x];
            const int       offset2 = v->offsets[(y + 1) * v->xsize + x];
            const byte      *slab = v->data + offset1;
            const byte      *slabend = v->data + offset2;
            int             bottom = 0;
            int             top = INT_MAX;
            fixed_t         px[4], py[4];
            fixed_t         cx, cy;
            fixed_t         wx, wy;
            fixed_t         floorz;
            fixed_t         relz;
            const sector_t  *sector;
            vxpoint_t       quad[4];
            vxpoint_t       clipped[8];
            int64_t         sx[8], sy[8];
            int64_t         minx = INT64_MAX, maxx = INT64_MIN;
            int             n;
            int             x1, x2;

            if (offset1 >= offset2)
                continue;

            while (slab + 3 <= slabend)
            {
                const int   len = slab[1];

                if (!len || slab + 3 + len > slabend)
                    break;

                bottom = MAX(bottom, slab[0] + len);
                top = MIN(top, slab[0]);
                slab += 3 + len;
            }

            if (top == INT_MAX || (vv->liquidclip && spr->gzt - (top << FRACBITS) <= vv->liquidclipz))
                continue;

            px[0] = vv->tlx + x * vv->c + y * vv->s;
            py[0] = vv->tly + x * vv->s - y * vv->c;
            px[1] = px[0] + vv->s;
            py[1] = py[0] - vv->c;
            px[2] = px[1] + vv->c;
            py[2] = py[1] + vv->s;
            px[3] = px[0] + vv->c;
            py[3] = py[0] + vv->s;

            cx = px[0] + ((vv->s + vv->c) >> 1);
            cy = py[0] + ((vv->s - vv->c) >> 1);
            wx = viewx + FixedMul(cx, viewsin) + FixedMul(cy, viewcos);
            wy = viewy - FixedMul(cx, viewcos) + FixedMul(cy, viewsin);
            sector = R_PointInSubsector(wx, wy)->sector;
            floorz = (sector->heightsec ? sector->heightsec->interpfloorheight : sector->interpfloorheight);

            if (vv->liquidclip && sector == mobj->subsector->sector)
                floorz = vv->liquidclipz;

            if ((relz = floorz - viewz) >= 0 || floorz > spr->gzt - (bottom << FRACBITS) + 8 * FRACUNIT)
                continue;

            for (int i = 0; i < 4; i++)
            {
                quad[i].x = px[i];
                quad[i].y = py[i];
            }

            if ((n = VX_ClipNear(quad, clipped)) < 3)
                continue;

            for (int i = 0; i < n; i++)
            {
                const fixed_t   scale = FixedDiv(projection, clipped[i].y);

                sx[i] = VX_ProjectScreenX(clipped[i].x, scale);
                sy[i] = VX_ProjectScreenY(relz, scale);
                minx = MIN64(minx, sx[i]);
                maxx = MAX64(maxx, sx[i]);
            }

            x1 = MAX(spr->x1, (int)((minx + FRACMASK) >> FRACBITS));
            x2 = MIN(spr->x2, (int)(maxx >> FRACBITS));

            if (x1 > x2)
                continue;

            R_ClipToDrawSegs(x1, x2, FixedDiv(projection, MAX(cy, VX_MINZ)),
                wx, wy, shadowcliptop, shadowclipbot, false, NULL);

            for (int screenx = x1; screenx <= x2; screenx++)
            {
                const int64_t   ux = (int64_t)screenx << FRACBITS;
                int64_t         lo = INT64_MAX;
                int64_t         hi = INT64_MIN;
                int             yl;
                int             yh;

                for (int i = 0; i < n; i++)
                {
                    const int   j = (i + 1) % n;
                    int64_t     xx0 = sx[i], yy0 = sy[i];
                    int64_t     xx1 = sx[j], yy1 = sy[j];

                    if (xx0 > xx1)
                    {
                        int64_t temp = xx0;

                        xx0 = xx1;
                        xx1 = temp;
                        temp = yy0;
                        yy0 = yy1;
                        yy1 = temp;
                    }

                    if (ux < xx0 || ux > xx1)
                        continue;

                    if (xx0 == xx1)
                    {
                        lo = MIN64(lo, MIN64(yy0, yy1));
                        hi = MAX64(hi, MAX64(yy0, yy1));
                    }
                    else
                    {
                        int64_t uy = yy0 + (yy1 - yy0) * (ux - xx0) / (xx1 - xx0);

                        lo = MIN64(lo, uy);
                        hi = MAX64(hi, uy);
                    }
                }

                if (lo > hi)
                    continue;

                yl = (int)MAX64(MAX(0, MAX(mceilingclip[screenx], shadowcliptop[screenx]) + 1),
                    (lo + FRACMASK) >> FRACBITS);
                yh = (int)MIN64(MIN(viewheight - 1, MIN(mfloorclip[screenx], shadowclipbot[screenx]) - 1),
                    hi >> FRACBITS);

                if (!soft)
                {
                    for (int row = yl, pixel = yl * SCREENWIDTH + screenx; row <= yh; row++, pixel += SCREENWIDTH)
                        if (shadowstamps[pixel] != mark
                            && (voxeldepth[pixel].frame != voxelframe || !voxeldepth[pixel].owner))
                        {
                            shadowstamps[pixel] = mark;
                            dest[pixel] = (tint ? tint[dest[pixel]] : black);
                        }
                }
                else
                {
                    const int   rowlo = (int)MAX64(0, (lo + FRACMASK) >> FRACBITS);
                    const int   rowhi = (int)MIN64(viewheight - 1, hi >> FRACBITS);

                    for (int row = rowlo, pixel = rowlo * SCREENWIDTH + screenx; row <= rowhi;
                        row++, pixel += SCREENWIDTH)
                    {
                        if (shadowstamps[pixel] == mark)
                            continue;

                        if (row >= yl && row <= yh
                            && (voxeldepth[pixel].frame != voxelframe || !voxeldepth[pixel].owner))
                        {
                            shadowstamps[pixel] = mark;
                            bx1 = MIN(bx1, screenx);
                            bx2 = MAX(bx2, screenx);
                            by1 = MIN(by1, row);
                            by2 = MAX(by2, row);
                        }
                        else
                            shadowstamps[pixel] = mark + 1;
                    }
                }
            }
        }

    for (int y = by1; y <= by2; y++)
        for (int x = bx1; x <= bx2; x++)
        {
            const int   pixel = y * SCREENWIDTH + x;
            int         weight = 0;
            const byte  *edgetint;

            if (shadowstamps[pixel] != mark)
                continue;

            for (int dy = -1; dy <= 1; dy++)
                for (int dx = -1; dx <= 1; dx++)
                {
                    const int   nx = x + dx;
                    const int   ny = y + dy;

                    if (nx < 0 || nx >= viewwidth || ny < 0 || ny >= viewheight
                        || shadowstamps[ny * SCREENWIDTH + nx] >= mark)
                        weight += (2 - ABS(dx)) * (2 - ABS(dy));
                }

            if (weight >= 14)
                edgetint = tint;
            else if (weight >= 10)
                edgetint = softtints[0];
            else if (weight >= 6)
                edgetint = softtints[1];
            else
                edgetint = softtints[2];

            if (edgetint)
                dest[pixel] = edgetint[dest[pixel]];
        }
}

void VX_DrawVoxel(const vissprite_t *spr)
{
    const visvoxel_t    *vv = &visvoxels[spr->voxelindex];
    const voxel_t       *v = vv->model;
    const unsigned int  angle = (vv->angle + ANG90) >> ANGLETOFINESHIFT;
    const fixed_t       c = finecosine[angle];
    const fixed_t       s = finesine[angle];
    const fixed_t       dx = viewx - spr->gx;
    const fixed_t       dy = viewy - spr->gy;
    fixed_t             depthx, depthy;
    fixed_t             mindepth, maxdepth;

    fuzz1pos = 0;
    lightsubsector = NULL;

    if (!voxeldepth)
        voxeldepth = I_Calloc(MAXSCREENAREA, sizeof(*voxeldepth));

    drawx1 = spr->x1;
    drawx2 = spr->x2;

    while (drawx1 <= drawx2 && mfloorclip[drawx1] - mceilingclip[drawx1] < 2)
        drawx1++;

    while (drawx2 >= drawx1 && mfloorclip[drawx2] - mceilingclip[drawx2] < 2)
        drawx2--;

    if (drawx1 > drawx2)
        return;

    eyex = v->xpivot + FixedMul(dx, c) + FixedMul(dy, s);
    eyey = v->ypivot + FixedMul(dx, s) - FixedMul(dy, c);

    vxinsideexplosion = (((spr->mobj->flags2 & MF2_EXPLODING)
        || ((spr->mobj->flags | spr->mobj->info->flags) & MF_MISSILE))
        && eyex >= 0 && eyex < (v->xsize << FRACBITS)
        && eyey >= 0 && eyey < (v->ysize << FRACBITS)
        && spr->gzt - viewz >= 0 && spr->gzt - viewz < (v->zsize << FRACBITS));

    if (vv->shadow)
        VX_DrawShadow(spr);

    vxwhite = (!r_textures && !menuactive);
    vxbrightmap = (vxwhite ? NULL : vv->brightmap);
    vxtranslation = NULL;

    if (!vxwhite)
    {
        if (spr->mobj->colfunc == bloodcolfunc)
            vxtranslation = colortranslation[spr->mobj->bloodcolor - 1];
        else if (spr->mobj->flags & MF_TRANSLATION)
            vxtranslation = &translationtables[((spr->mobj->flags & MF_TRANSLATION) >> (MF_TRANSLATIONSHIFT - 8)) - 256];
    }

    VX_RecursiveDraw(spr, 0, 0, v->xsize, v->ysize);

    depthx = v->xsize * vv->s;
    depthy = -v->ysize * vv->c;
    mindepth = vv->tly + MIN(0, depthx) + MIN(0, depthy);
    maxdepth = vv->tly + MAX(0, depthx) + MAX(0, depthy);

    if (mindepth < VX_MINZ && maxdepth >= VX_MINZ)
        for (int x = 0; x < v->xsize; x++)
            for (int y = 0; y < v->ysize; y++)
                VX_DrawColumn(spr, x, y, true);
}
