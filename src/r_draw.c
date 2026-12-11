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

#include "i_colors.h"
#include "m_config.h"
#include "p_local.h"
#include "r_main.h"
#include "st_stuff.h"
#include "v_video.h"

#define NOFUZZ  251

//
// All drawing to the view buffer is accomplished in this file.
// The other refresh files only know about coordinates,
//  not the architecture of the frame buffer.
// Conveniently, the frame buffer is a linear one,
//  and we need only the base address,
//  and the total size == width * height * depth / 8.
//

int             viewwidth;
int             viewheight;
int             viewwindowx;
int             viewwindowy;

int             fuzzrange[3];
int             fuzz1pos;
int             fuzz2pos;
int             fuzz1table[MAXSCREENAREA];
int             fuzz2table[MAXSCREENAREA];

static byte     *ylookup0[MAXHEIGHT];
static byte     *ylookup1[MAXHEIGHT];

static byte     flipindex[256];

lighttable_t    *dc_colormap[2];
lighttable_t    *dc_nextcolormap[2];
lighttable_t    *dc_sectorcolormap;
int             dc_x;
int             dc_yl;
int             dc_yh;
int             dc_z;
fixed_t         dc_iscale;
fixed_t         dc_texturemid;
fixed_t         dc_texheight;
fixed_t         dc_texturefrac;
byte            dc_solidbloodcolor;
byte            *dc_bloodcolor;
byte            *dc_brightmap;
int             dc_floorclip;
int             dc_ceilingclip;
int             dc_numposts;
byte            *dc_source;
byte            *dc_translation;

int             ditherxoffset;
int             ditheryoffset;

#define DITHERSIZE              4
#define DITHERMASK              (DITHERSIZE - 1)
#define RADIALLIGHTBIAS         (4 * FRACUNIT)
#define RADIALLIGHTDITHERCUTOFF 192

static const byte dithermatrix[DITHERSIZE][DITHERSIZE] =
{
    {   0, 224,  48, 208 },
    { 176,  80, 128,  96 },
    { 192,  32, 240,  16 },
    { 112, 144,  64, 160 }
};

static const byte dithercolumns[DITHERSIZE][DITHERSIZE] =
{
    {   0, 176, 192, 112 },
    { 224,  80,  32, 144 },
    {  48, 128, 240,  64 },
    { 208,  96,  16, 160 }
};

static byte     dithercolumn[DITHERSIZE][256][DITHERSIZE];
static byte     ditherspan[DITHERSIZE][256][DITHERSIZE];
static float    radiallightsquared[MAXLIGHTZ + 1];
static float    radiallightditherstep[MAXLIGHTZ];

const byte *R_GetDitherColumn(const int x, const int z)
{
    return dithercolumn[((x + ditherxoffset) / (r_detail == r_detail_low ? lowpixelwidth : 1)) & DITHERMASK][z];
}

int R_GetDitherRow(const int y)
{
    return ((y / (r_detail == r_detail_low ? lowpixelrows : 1)) & DITHERMASK);
}

//
// A column is a vertical slice/span from a wall texture that,
//  given the DOOM style restrictions on the view orientation,
//  will always have constant z-depth.
// Thus a special case loop for very fast rendering can
//  be used. It has also been used with Wolfenstein 3D.
//

void R_DrawColumn(void)
{
    int                 count = dc_yh - dc_yl + 1;
    byte                *dest = ylookup0[dc_yl] + dc_x;
    fixed_t             frac = dc_texturefrac;
    const lighttable_t  *colormap = dc_colormap[0];

    while (--count)
    {
        *dest = dc_sectorcolormap[colormap[dc_source[frac >> FRACBITS]]];
        dest += SCREENWIDTH;
        frac += dc_iscale;
    }

    *dest = dc_sectorcolormap[colormap[dc_source[frac >> FRACBITS]]];
}

void R_DrawColumnWithBrightmap(void)
{
    int     count = dc_yh - dc_yl + 1;
    byte    *dest = ylookup0[dc_yl] + dc_x;
    fixed_t frac = dc_texturefrac;
    byte    dot;

    while (--count)
    {
        dot = dc_source[frac >> FRACBITS];
        *dest = dc_sectorcolormap[dc_colormap[dc_brightmap[dot]][dot]];
        dest += SCREENWIDTH;
        frac += dc_iscale;
    }

    dot = dc_source[frac >> FRACBITS];
    *dest = dc_sectorcolormap[dc_colormap[dc_brightmap[dot]][dot]];
}

void R_DrawLowResDitheredColumn(void)
{
    int                 count = dc_yh - dc_yl + 1;
    byte                *dest = ylookup0[dc_yl] + dc_x;
    fixed_t             frac = dc_texturefrac;
    const lighttable_t  *colormap[2] = { dc_colormap[0], dc_nextcolormap[0] };
    const byte          *dither = dithercolumn[((dc_x + ditherxoffset) / lowpixelwidth) & DITHERMASK][dc_z];
    int                 yphase = (dc_yl / lowpixelrows) & DITHERMASK;
    int                 lowy = dc_yl % lowpixelrows;

    while (--count)
    {
        *dest = dc_sectorcolormap[colormap[dither[yphase]][dc_source[frac >> FRACBITS]]];
        dest += SCREENWIDTH;
        frac += dc_iscale;

        if (++lowy == lowpixelrows)
        {
            lowy = 0;
            yphase = (yphase + 1) & DITHERMASK;
        }
    }

    *dest = dc_sectorcolormap[colormap[dither[yphase]][dc_source[frac >> FRACBITS]]];
}

void R_DrawDitheredColumn(void)
{
    int                 count = dc_yh - dc_yl + 1;
    byte                *dest = ylookup0[dc_yl] + dc_x;
    fixed_t             frac = dc_texturefrac;
    const lighttable_t  *colormap[2] = { dc_colormap[0], dc_nextcolormap[0] };
    const byte          *dither = dithercolumn[(dc_x + ditherxoffset) & DITHERMASK][dc_z];
    int                 yphase = dc_yl & DITHERMASK;

    while (--count)
    {
        *dest = dc_sectorcolormap[colormap[dither[yphase]][dc_source[frac >> FRACBITS]]];
        dest += SCREENWIDTH;
        frac += dc_iscale;
        yphase = (yphase + 1) & DITHERMASK;
    }

    *dest = dc_sectorcolormap[colormap[dither[yphase]][dc_source[frac >> FRACBITS]]];
}

void R_DrawLowResDitheredColumnWithBrightmap(void)
{
    int                 count = dc_yh - dc_yl + 1;
    byte                *dest = ylookup0[dc_yl] + dc_x;
    fixed_t             frac = dc_texturefrac;
    const lighttable_t  *colormap[2][2] = { { dc_colormap[0], dc_nextcolormap[0] },
                                            { fullcolormap,   fullcolormap       } };
    byte                dot;
    const byte          *dither = dithercolumn[((dc_x + ditherxoffset) / lowpixelwidth) & DITHERMASK][dc_z];
    int                 yphase = (dc_yl / lowpixelrows) & DITHERMASK;
    int                 lowy = dc_yl % lowpixelrows;

    while (--count)
    {
        dot = dc_source[frac >> FRACBITS];
        *dest = dc_sectorcolormap[colormap[dc_brightmap[dot]][dither[yphase]][dot]];
        dest += SCREENWIDTH;
        frac += dc_iscale;

        if (++lowy == lowpixelrows)
        {
            lowy = 0;
            yphase = (yphase + 1) & DITHERMASK;
        }
    }

    dot = dc_source[frac >> FRACBITS];
    *dest = dc_sectorcolormap[colormap[dc_brightmap[dot]][dither[yphase]][dot]];
}

void R_DrawDitheredColumnWithBrightmap(void)
{
    int                 count = dc_yh - dc_yl + 1;
    byte                *dest = ylookup0[dc_yl] + dc_x;
    fixed_t             frac = dc_texturefrac;
    const lighttable_t  *colormap[2][2] = { { dc_colormap[0], dc_nextcolormap[0] },
                                            { fullcolormap,   fullcolormap       } };
    byte                dot;
    const byte          *dither = dithercolumn[(dc_x + ditherxoffset) & DITHERMASK][dc_z];
    int                 yphase = dc_yl & DITHERMASK;

    while (--count)
    {
        dot = dc_source[frac >> FRACBITS];
        *dest = dc_sectorcolormap[colormap[dc_brightmap[dot]][dither[yphase]][dot]];
        dest += SCREENWIDTH;
        frac += dc_iscale;
        yphase = (yphase + 1) & DITHERMASK;
    }

    dot = dc_source[frac >> FRACBITS];
    *dest = dc_sectorcolormap[colormap[dc_brightmap[dot]][dither[yphase]][dot]];
}

void R_DrawCorrectedColumn(void)
{
    int                 count = dc_yh - dc_yl + 1;
    byte                *dest = ylookup0[dc_yl] + dc_x;
    fixed_t             frac = dc_texturefrac;
    const lighttable_t  *colormap = dc_colormap[0];

    while (--count)
    {
        *dest = dc_sectorcolormap[colormap[nearestcolors[dc_source[frac >> FRACBITS]]]];
        dest += SCREENWIDTH;
        frac += dc_iscale;
    }

    *dest = dc_sectorcolormap[colormap[nearestcolors[dc_source[frac >> FRACBITS]]]];
}

void R_DrawCorrectedLowResDitheredColumn(void)
{
    int                 count = dc_yh - dc_yl + 1;
    byte                *dest = ylookup0[dc_yl] + dc_x;
    fixed_t             frac = dc_texturefrac;
    const lighttable_t  *colormap[2] = { dc_colormap[0], dc_nextcolormap[0] };
    const byte          *dither = dithercolumn[((dc_x + ditherxoffset) / lowpixelwidth) & DITHERMASK][dc_z];
    int                 yphase = (dc_yl / lowpixelrows) & DITHERMASK;
    int                 lowy = dc_yl % lowpixelrows;

    while (--count)
    {
        *dest = dc_sectorcolormap[colormap[dither[yphase]][nearestcolors[dc_source[frac >> FRACBITS]]]];
        dest += SCREENWIDTH;
        frac += dc_iscale;

        if (++lowy == lowpixelrows)
        {
            lowy = 0;
            yphase = (yphase + 1) & DITHERMASK;
        }
    }

    *dest = dc_sectorcolormap[colormap[dither[yphase]][nearestcolors[dc_source[frac >> FRACBITS]]]];
}

void R_DrawCorrectedDitheredColumn(void)
{
    int                 count = dc_yh - dc_yl + 1;
    byte                *dest = ylookup0[dc_yl] + dc_x;
    fixed_t             frac = dc_texturefrac;
    const lighttable_t  *colormap[2] = { dc_colormap[0], dc_nextcolormap[0] };
    const byte          *dither = dithercolumn[(dc_x + ditherxoffset) & DITHERMASK][dc_z];
    int                 yphase = dc_yl & DITHERMASK;

    while (--count)
    {
        *dest = dc_sectorcolormap[colormap[dither[yphase]][nearestcolors[dc_source[frac >> FRACBITS]]]];
        dest += SCREENWIDTH;
        frac += dc_iscale;
        yphase = (yphase + 1) & DITHERMASK;
    }

    *dest = dc_sectorcolormap[colormap[dither[yphase]][nearestcolors[dc_source[frac >> FRACBITS]]]];
}

void R_DrawSolidColorColumn(void)
{
    int         count = dc_yh - dc_yl + 1;
    byte        *dest = ylookup0[dc_yl] + dc_x;
    const byte  color = dc_sectorcolormap[dc_colormap[0][NOTEXTURECOLOR]];

    while (--count)
    {
        *dest = color;
        dest += SCREENWIDTH;
    }

    *dest = color;
}

void R_DrawLowResDitheredSolidColorColumn(void)
{
    int                 count = dc_yh - dc_yl + 1;
    byte                *dest = ylookup0[dc_yl] + dc_x;
    const lighttable_t  *colormap[2] = { dc_colormap[0], dc_nextcolormap[0] };
    const byte          *dither = dithercolumn[((dc_x + ditherxoffset) / lowpixelwidth) & DITHERMASK][dc_z];
    int                 yphase = (dc_yl / lowpixelrows) & DITHERMASK;
    int                 lowy = dc_yl % lowpixelrows;

    while (--count)
    {
        *dest = dc_sectorcolormap[colormap[dither[yphase]][NOTEXTURECOLOR]];
        dest += SCREENWIDTH;

        if (++lowy == lowpixelrows)
        {
            lowy = 0;
            yphase = (yphase + 1) & DITHERMASK;
        }
    }

    *dest = dc_sectorcolormap[colormap[dither[yphase]][NOTEXTURECOLOR]];
}

void R_DrawDitheredSolidColorColumn(void)
{
    int                 count = dc_yh - dc_yl + 1;
    byte                *dest = ylookup0[dc_yl] + dc_x;
    const lighttable_t  *colormap[2] = { dc_colormap[0], dc_nextcolormap[0] };
    const byte          *dither = dithercolumn[(dc_x + ditherxoffset) & DITHERMASK][dc_z];
    int                 yphase = dc_yl & DITHERMASK;

    while (--count)
    {
        *dest = dc_sectorcolormap[colormap[dither[yphase]][NOTEXTURECOLOR]];
        dest += SCREENWIDTH;
        yphase = (yphase + 1) & DITHERMASK;
    }

    *dest = dc_sectorcolormap[colormap[dither[yphase]][NOTEXTURECOLOR]];
}

static inline void R_DrawSolidColorColumnWithBrightmapCore(const bool wall, const bool dithered,
    const int pixelwidth, const int pixelrows)
{
    static const byte   nodither[DITHERSIZE];
    int                 count = dc_yh - dc_yl + 1;
    byte                *dest = ylookup0[dc_yl] + dc_x;
    fixed_t             frac = (wall ? dc_texturemid + (dc_yl - centery) * dc_iscale : dc_texturefrac);
    const int           mask = dc_texheight - 1;
    const fixed_t       height = dc_texheight << FRACBITS;
    const bool          wrap = (wall && (dc_texheight & mask));
    const byte          full = dc_sectorcolormap[fullcolormap[NOTEXTURECOLOR]];
    const byte          colors[2][2] = { { dc_sectorcolormap[dc_colormap[0][NOTEXTURECOLOR]],
                                           dc_sectorcolormap[dc_nextcolormap[0][NOTEXTURECOLOR]] },
                                         { full, full } };
    const byte          *dither = (dithered ? dithercolumn[((dc_x + ditherxoffset) / pixelwidth) & DITHERMASK][dc_z] : nodither);
    int                 yphase = (dc_yl / pixelrows) & DITHERMASK;
    int                 lowy = dc_yl % pixelrows;

    if (wrap)
    {
        if (frac < 0)
            while ((frac += height) < 0);
        else
            while (frac >= height)
                frac -= height;
    }

    while (count--)
    {
        const byte  dot = dc_source[(wall && !wrap ? (frac >> FRACBITS) & mask : frac >> FRACBITS)];

        *dest = colors[dc_brightmap[dot]][dither[yphase]];
        dest += SCREENWIDTH;
        frac += dc_iscale;

        if (wrap && frac >= height)
            frac -= height;

        if (++lowy == pixelrows)
        {
            lowy = 0;
            yphase = (yphase + 1) & DITHERMASK;
        }
    }
}

void R_DrawSolidColorColumnWithBrightmap(void)
{
    R_DrawSolidColorColumnWithBrightmapCore(false, false, 1, 1);
}

void R_DrawLowResDitheredSolidColorColumnWithBrightmap(void)
{
    R_DrawSolidColorColumnWithBrightmapCore(false, true, lowpixelwidth, lowpixelrows);
}

void R_DrawDitheredSolidColorColumnWithBrightmap(void)
{
    R_DrawSolidColorColumnWithBrightmapCore(false, true, 1, 1);
}

void R_DrawSolidColorWallColumnWithBrightmap(void)
{
    R_DrawSolidColorColumnWithBrightmapCore(true, false, 1, 1);
}

void R_DrawLowResDitheredSolidColorWallColumnWithBrightmap(void)
{
    R_DrawSolidColorColumnWithBrightmapCore(true, true, lowpixelwidth, lowpixelrows);
}

void R_DrawDitheredSolidColorWallColumnWithBrightmap(void)
{
    R_DrawSolidColorColumnWithBrightmapCore(true, true, 1, 1);
}

void R_DrawShadowPixel(const int x, const int y, const byte *tint, const byte black)
{
    byte    *dest = ylookup0[y] + x;

    *dest = (tint ? tint[*dest] : black);
}

void R_DrawBloodSplatColumn(void)
{
    int     count = dc_yh - dc_yl + 1;
    byte    *dest = ylookup0[dc_yl] + dc_x;

    while (--count)
    {
        *dest = dc_sectorcolormap[*(*dest + dc_bloodcolor)];
        dest += SCREENWIDTH;
    }

    *dest = dc_sectorcolormap[*(*dest + dc_bloodcolor)];
}

void R_DrawSolidBloodSplatColumn(void)
{
    int     count = dc_yh - dc_yl + 1;
    byte    *dest = ylookup0[dc_yl] + dc_x;

    while (--count)
    {
        *dest = dc_sectorcolormap[dc_solidbloodcolor];
        dest += SCREENWIDTH;
    }

    *dest = dc_sectorcolormap[dc_solidbloodcolor];
}

void R_DrawWallColumn(void)
{
    int                 count = dc_yh - dc_yl + 1;
    byte                *dest = ylookup0[dc_yl] + dc_x;
    fixed_t             frac = dc_texturemid + (dc_yl - centery) * dc_iscale;
    const lighttable_t  *colormap = dc_colormap[0];
    fixed_t             heightmask = dc_texheight - 1;

    if (dc_texheight & heightmask)
    {
        heightmask = (heightmask + 1) << FRACBITS;

        if (frac < 0)
            while ((frac += heightmask) < 0);
        else
            while (frac >= heightmask)
                frac -= heightmask;

        if (ds_sectorcolormap == nocolormap)
        {
            while (count > 2)
            {
                *dest = colormap[dc_source[frac >> FRACBITS]];
                dest += SCREENWIDTH;

                if ((frac += dc_iscale) >= heightmask)
                    frac -= heightmask;

                *dest = colormap[dc_source[frac >> FRACBITS]];
                dest += SCREENWIDTH;

                if ((frac += dc_iscale) >= heightmask)
                    frac -= heightmask;
                count -= 2;
            }

            while (--count)
            {
                *dest = colormap[dc_source[frac >> FRACBITS]];
                dest += SCREENWIDTH;

                if ((frac += dc_iscale) >= heightmask)
                    frac -= heightmask;
            }

            *dest = colormap[dc_source[frac >> FRACBITS]];
        }
        else
        {
            while (count > 2)
            {
                *dest = dc_sectorcolormap[colormap[dc_source[frac >> FRACBITS]]];
                dest += SCREENWIDTH;

                if ((frac += dc_iscale) >= heightmask)
                    frac -= heightmask;

                *dest = dc_sectorcolormap[colormap[dc_source[frac >> FRACBITS]]];
                dest += SCREENWIDTH;

                if ((frac += dc_iscale) >= heightmask)
                    frac -= heightmask;
                count -= 2;
            }

            while (--count)
            {
                *dest = dc_sectorcolormap[colormap[dc_source[frac >> FRACBITS]]];
                dest += SCREENWIDTH;

                if ((frac += dc_iscale) >= heightmask)
                    frac -= heightmask;
            }

            *dest = dc_sectorcolormap[colormap[dc_source[frac >> FRACBITS]]];
        }
    }
    else
    {
        if (ds_sectorcolormap == nocolormap)
        {
            while (count > 2)
            {
                *dest = colormap[dc_source[(frac >> FRACBITS) & heightmask]];
                dest += SCREENWIDTH;
                frac += dc_iscale;

                *dest = colormap[dc_source[(frac >> FRACBITS) & heightmask]];
                dest += SCREENWIDTH;
                frac += dc_iscale;
                count -= 2;
            }

            while (--count)
            {
                *dest = colormap[dc_source[(frac >> FRACBITS) & heightmask]];
                dest += SCREENWIDTH;
                frac += dc_iscale;
            }

            *dest = colormap[dc_source[(frac >> FRACBITS) & heightmask]];
        }
        else
        {
            while (count > 2)
            {
                *dest = dc_sectorcolormap[colormap[dc_source[(frac >> FRACBITS) & heightmask]]];
                dest += SCREENWIDTH;
                frac += dc_iscale;

                *dest = dc_sectorcolormap[colormap[dc_source[(frac >> FRACBITS) & heightmask]]];
                dest += SCREENWIDTH;
                frac += dc_iscale;
                count -= 2;
            }

            while (--count)
            {
                *dest = dc_sectorcolormap[colormap[dc_source[(frac >> FRACBITS) & heightmask]]];
                dest += SCREENWIDTH;
                frac += dc_iscale;
            }

            *dest = dc_sectorcolormap[colormap[dc_source[(frac >> FRACBITS) & heightmask]]];
        }
    }
}

void R_DrawLowResDitheredWallColumn(void)
{
    int                 count = dc_yh - dc_yl + 1;
    byte                *dest = ylookup0[dc_yl] + dc_x;
    fixed_t             frac = dc_texturemid + (dc_yl - centery) * dc_iscale;
    const lighttable_t  *colormap[2] = { dc_colormap[0], dc_nextcolormap[0] };
    fixed_t             heightmask = dc_texheight - 1;
    const byte          *dither = dithercolumn[((dc_x + ditherxoffset) / lowpixelwidth) & DITHERMASK][dc_z];
    int                 yphase = (dc_yl / lowpixelrows) & DITHERMASK;
    int                 lowy = dc_yl % lowpixelrows;

    if (dc_texheight & heightmask)
    {
        heightmask = (heightmask + 1) << FRACBITS;

        if (frac < 0)
            while ((frac += heightmask) < 0);
        else
            while (frac >= heightmask)
                frac -= heightmask;

        if (ds_sectorcolormap == nocolormap)
        {
            while (--count)
            {
                *dest = colormap[dither[yphase]][dc_source[frac >> FRACBITS]];
                dest += SCREENWIDTH;

                if ((frac += dc_iscale) >= heightmask)
                    frac -= heightmask;

                if (++lowy == lowpixelrows)
                {
                    lowy = 0;
                    yphase = (yphase + 1) & DITHERMASK;
                }
            }

            *dest = colormap[dither[yphase]][dc_source[frac >> FRACBITS]];
        }
        else
        {
            while (--count)
            {
                *dest = dc_sectorcolormap[colormap[dither[yphase]][dc_source[frac >> FRACBITS]]];
                dest += SCREENWIDTH;

                if ((frac += dc_iscale) >= heightmask)
                    frac -= heightmask;

                if (++lowy == lowpixelrows)
                {
                    lowy = 0;
                    yphase = (yphase + 1) & DITHERMASK;
                }
            }

            *dest = dc_sectorcolormap[colormap[dither[yphase]][dc_source[frac >> FRACBITS]]];
        }
    }
    else
    {
        if (ds_sectorcolormap == nocolormap)
        {
            while (--count)
            {
                *dest = colormap[dither[yphase]][dc_source[(frac >> FRACBITS) & heightmask]];
                dest += SCREENWIDTH;
                frac += dc_iscale;

                if (++lowy == lowpixelrows)
                {
                    lowy = 0;
                    yphase = (yphase + 1) & DITHERMASK;
                }
            }

            *dest = colormap[dither[yphase]][dc_source[(frac >> FRACBITS) & heightmask]];
        }
        else
        {
            while (--count)
            {
                *dest = dc_sectorcolormap[colormap[dither[yphase]][dc_source[(frac >> FRACBITS) & heightmask]]];
                dest += SCREENWIDTH;
                frac += dc_iscale;

                if (++lowy == lowpixelrows)
                {
                    lowy = 0;
                    yphase = (yphase + 1) & DITHERMASK;
                }
            }

            *dest = dc_sectorcolormap[colormap[dither[yphase]][dc_source[(frac >> FRACBITS) & heightmask]]];
        }
    }
}

void R_DrawDitheredWallColumn(void)
{
    int                 count = dc_yh - dc_yl + 1;
    byte                *dest = ylookup0[dc_yl] + dc_x;
    fixed_t             frac = dc_texturemid + (dc_yl - centery) * dc_iscale;
    const lighttable_t  *colormap[2] = { dc_colormap[0], dc_nextcolormap[0] };
    fixed_t             heightmask = dc_texheight - 1;
    const byte          *dither = dithercolumn[(dc_x + ditherxoffset) & DITHERMASK][dc_z];
    int                 yphase = dc_yl & DITHERMASK;

    if (dc_texheight & heightmask)
    {
        heightmask = (heightmask + 1) << FRACBITS;

        if (frac < 0)
            while ((frac += heightmask) < 0);
        else
            while (frac >= heightmask)
                frac -= heightmask;

        if (dc_sectorcolormap == nocolormap)
        {
            while (count > 4)
            {
                *dest = colormap[dither[yphase]][dc_source[frac >> FRACBITS]];
                dest += SCREENWIDTH;

                if ((frac += dc_iscale) >= heightmask)
                    frac -= heightmask;

                yphase = (yphase + 1) & DITHERMASK;

                *dest = colormap[dither[yphase]][dc_source[frac >> FRACBITS]];
                dest += SCREENWIDTH;

                if ((frac += dc_iscale) >= heightmask)
                    frac -= heightmask;

                yphase = (yphase + 1) & DITHERMASK;

                *dest = colormap[dither[yphase]][dc_source[frac >> FRACBITS]];
                dest += SCREENWIDTH;

                if ((frac += dc_iscale) >= heightmask)
                    frac -= heightmask;

                yphase = (yphase + 1) & DITHERMASK;

                *dest = colormap[dither[yphase]][dc_source[frac >> FRACBITS]];
                dest += SCREENWIDTH;

                if ((frac += dc_iscale) >= heightmask)
                    frac -= heightmask;

                yphase = (yphase + 1) & DITHERMASK;
                count -= 4;
            }

            while (--count)
            {
                *dest = colormap[dither[yphase]][dc_source[frac >> FRACBITS]];
                dest += SCREENWIDTH;

                if ((frac += dc_iscale) >= heightmask)
                    frac -= heightmask;

                yphase = (yphase + 1) & DITHERMASK;
            }

            *dest = colormap[dither[yphase]][dc_source[frac >> FRACBITS]];
        }
        else
        {
            while (count > 4)
            {
                *dest = dc_sectorcolormap[colormap[dither[yphase]][dc_source[frac >> FRACBITS]]];
                dest += SCREENWIDTH;

                if ((frac += dc_iscale) >= heightmask)
                    frac -= heightmask;

                yphase = (yphase + 1) & DITHERMASK;

                *dest = dc_sectorcolormap[colormap[dither[yphase]][dc_source[frac >> FRACBITS]]];
                dest += SCREENWIDTH;

                if ((frac += dc_iscale) >= heightmask)
                    frac -= heightmask;

                yphase = (yphase + 1) & DITHERMASK;

                *dest = dc_sectorcolormap[colormap[dither[yphase]][dc_source[frac >> FRACBITS]]];
                dest += SCREENWIDTH;

                if ((frac += dc_iscale) >= heightmask)
                    frac -= heightmask;

                yphase = (yphase + 1) & DITHERMASK;

                *dest = dc_sectorcolormap[colormap[dither[yphase]][dc_source[frac >> FRACBITS]]];
                dest += SCREENWIDTH;

                if ((frac += dc_iscale) >= heightmask)
                    frac -= heightmask;

                yphase = (yphase + 1) & DITHERMASK;
                count -= 4;
            }

            while (--count)
            {
                *dest = dc_sectorcolormap[colormap[dither[yphase]][dc_source[frac >> FRACBITS]]];
                dest += SCREENWIDTH;

                if ((frac += dc_iscale) >= heightmask)
                    frac -= heightmask;

                yphase = (yphase + 1) & DITHERMASK;
            }

            *dest = dc_sectorcolormap[colormap[dither[yphase]][dc_source[frac >> FRACBITS]]];
        }
    }
    else
    {
        if (dc_sectorcolormap == nocolormap)
        {
            while (count > 4)
            {
                *dest = colormap[dither[yphase]][dc_source[(frac >> FRACBITS) & heightmask]];
                dest += SCREENWIDTH;
                frac += dc_iscale;
                yphase = (yphase + 1) & DITHERMASK;

                *dest = colormap[dither[yphase]][dc_source[(frac >> FRACBITS) & heightmask]];
                dest += SCREENWIDTH;
                frac += dc_iscale;
                yphase = (yphase + 1) & DITHERMASK;

                *dest = colormap[dither[yphase]][dc_source[(frac >> FRACBITS) & heightmask]];
                dest += SCREENWIDTH;
                frac += dc_iscale;
                yphase = (yphase + 1) & DITHERMASK;

                *dest = colormap[dither[yphase]][dc_source[(frac >> FRACBITS) & heightmask]];
                dest += SCREENWIDTH;
                frac += dc_iscale;
                yphase = (yphase + 1) & DITHERMASK;
                count -= 4;
            }

            while (--count)
            {
                *dest = colormap[dither[yphase]][dc_source[(frac >> FRACBITS) & heightmask]];
                dest += SCREENWIDTH;
                frac += dc_iscale;
                yphase = (yphase + 1) & DITHERMASK;
            }

            *dest = colormap[dither[yphase]][dc_source[(frac >> FRACBITS) & heightmask]];
        }
        else
        {
            while (count > 4)
            {
                *dest = dc_sectorcolormap[colormap[dither[yphase]][dc_source[(frac >> FRACBITS) & heightmask]]];
                dest += SCREENWIDTH;
                frac += dc_iscale;
                yphase = (yphase + 1) & DITHERMASK;

                *dest = dc_sectorcolormap[colormap[dither[yphase]][dc_source[(frac >> FRACBITS) & heightmask]]];
                dest += SCREENWIDTH;
                frac += dc_iscale;
                yphase = (yphase + 1) & DITHERMASK;

                *dest = dc_sectorcolormap[colormap[dither[yphase]][dc_source[(frac >> FRACBITS) & heightmask]]];
                dest += SCREENWIDTH;
                frac += dc_iscale;
                yphase = (yphase + 1) & DITHERMASK;

                *dest = dc_sectorcolormap[colormap[dither[yphase]][dc_source[(frac >> FRACBITS) & heightmask]]];
                dest += SCREENWIDTH;
                frac += dc_iscale;
                yphase = (yphase + 1) & DITHERMASK;
                count -= 4;
            }

            while (--count)
            {
                *dest = dc_sectorcolormap[colormap[dither[yphase]][dc_source[(frac >> FRACBITS) & heightmask]]];
                dest += SCREENWIDTH;
                frac += dc_iscale;
                yphase = (yphase + 1) & DITHERMASK;
            }

            *dest = dc_sectorcolormap[colormap[dither[yphase]][dc_source[(frac >> FRACBITS) & heightmask]]];
        }
    }
}

void R_DrawWallColumnWithBrightmap(void)
{
    int     count = dc_yh - dc_yl + 1;
    byte    *dest = ylookup0[dc_yl] + dc_x;
    fixed_t frac = dc_texturemid + (dc_yl - centery) * dc_iscale;
    fixed_t heightmask = dc_texheight - 1;
    byte    dot;

    if (dc_texheight & heightmask)
    {
        heightmask = (heightmask + 1) << FRACBITS;

        if (frac < 0)
            while ((frac += heightmask) < 0);
        else
            while (frac >= heightmask)
                frac -= heightmask;

        if (ds_sectorcolormap == nocolormap)
        {
            while (--count)
            {
                dot = dc_source[frac >> FRACBITS];
                *dest = dc_colormap[dc_brightmap[dot]][dot];
                dest += SCREENWIDTH;

                if ((frac += dc_iscale) >= heightmask)
                    frac -= heightmask;
            }

            dot = dc_source[frac >> FRACBITS];
            *dest = dc_colormap[dc_brightmap[dot]][dot];
        }
        else
        {
            while (--count)
            {
                dot = dc_source[frac >> FRACBITS];
                *dest = dc_sectorcolormap[dc_colormap[dc_brightmap[dot]][dot]];
                dest += SCREENWIDTH;

                if ((frac += dc_iscale) >= heightmask)
                    frac -= heightmask;
            }

            dot = dc_source[frac >> FRACBITS];
            *dest = dc_sectorcolormap[dc_colormap[dc_brightmap[dot]][dot]];
        }
    }
    else
    {
        if (ds_sectorcolormap == nocolormap)
        {
            while (--count)
            {
                dot = dc_source[(frac >> FRACBITS) & heightmask];
                *dest = dc_colormap[dc_brightmap[dot]][dot];
                dest += SCREENWIDTH;
                frac += dc_iscale;
            }

            dot = dc_source[(frac >> FRACBITS) & heightmask];
            *dest = dc_colormap[dc_brightmap[dot]][dot];
        }
        else
        {
            while (--count)
            {
                dot = dc_source[(frac >> FRACBITS) & heightmask];
                *dest = dc_sectorcolormap[dc_colormap[dc_brightmap[dot]][dot]];
                dest += SCREENWIDTH;
                frac += dc_iscale;
            }

            dot = dc_source[(frac >> FRACBITS) & heightmask];
            *dest = dc_sectorcolormap[dc_colormap[dc_brightmap[dot]][dot]];
        }
    }
}

void R_DrawLowResDitheredWallColumnWithBrightmap(void)
{
    int                 count = dc_yh - dc_yl + 1;
    byte                *dest = ylookup0[dc_yl] + dc_x;
    fixed_t             frac = dc_texturemid + (dc_yl - centery) * dc_iscale;
    const lighttable_t  *colormap[2][2] = { { dc_colormap[0], dc_nextcolormap[0] },
                                            { fullcolormap,   fullcolormap       } };
    fixed_t             heightmask = dc_texheight - 1;
    byte                dot;
    const byte          *dither = dithercolumn[((dc_x + ditherxoffset) / lowpixelwidth) & DITHERMASK][dc_z];
    int                 yphase = (dc_yl / lowpixelrows) & DITHERMASK;
    int                 lowy = dc_yl % lowpixelrows;

    if (dc_texheight & heightmask)
    {
        heightmask = (heightmask + 1) << FRACBITS;

        if (frac < 0)
            while ((frac += heightmask) < 0);
        else
            while (frac >= heightmask)
                frac -= heightmask;

        if (ds_sectorcolormap == nocolormap)
        {
            while (--count)
            {
                dot = dc_source[frac >> FRACBITS];
                *dest = colormap[dc_brightmap[dot]][dither[yphase]][dot];
                dest += SCREENWIDTH;

                if ((frac += dc_iscale) >= heightmask)
                    frac -= heightmask;

                if (++lowy == lowpixelrows)
                {
                    lowy = 0;
                    yphase = (yphase + 1) & DITHERMASK;
                }
            }

            dot = dc_source[frac >> FRACBITS];
            *dest = colormap[dc_brightmap[dot]][dither[yphase]][dot];
        }
        else
        {
            while (--count)
            {
                dot = dc_source[frac >> FRACBITS];
                *dest = dc_sectorcolormap[colormap[dc_brightmap[dot]][dither[yphase]][dot]];
                dest += SCREENWIDTH;

                if ((frac += dc_iscale) >= heightmask)
                    frac -= heightmask;

                if (++lowy == lowpixelrows)
                {
                    lowy = 0;
                    yphase = (yphase + 1) & DITHERMASK;
                }
            }

            dot = dc_source[frac >> FRACBITS];
            *dest = dc_sectorcolormap[colormap[dc_brightmap[dot]][dither[yphase]][dot]];
        }
    }
    else
    {
        if (ds_sectorcolormap == nocolormap)
        {
            while (--count)
            {
                dot = dc_source[(frac >> FRACBITS) & heightmask];
                *dest = colormap[dc_brightmap[dot]][dither[yphase]][dot];
                dest += SCREENWIDTH;
                frac += dc_iscale;

                if (++lowy == lowpixelrows)
                {
                    lowy = 0;
                    yphase = (yphase + 1) & DITHERMASK;
                }
            }

            dot = dc_source[(frac >> FRACBITS) & heightmask];
            *dest = colormap[dc_brightmap[dot]][dither[yphase]][dot];
        }
        else
        {
            while (--count)
            {
                dot = dc_source[(frac >> FRACBITS) & heightmask];
                *dest = dc_sectorcolormap[colormap[dc_brightmap[dot]][dither[yphase]][dot]];
                dest += SCREENWIDTH;
                frac += dc_iscale;

                if (++lowy == lowpixelrows)
                {
                    lowy = 0;
                    yphase = (yphase + 1) & DITHERMASK;
                }
            }

            dot = dc_source[(frac >> FRACBITS) & heightmask];
            *dest = dc_sectorcolormap[colormap[dc_brightmap[dot]][dither[yphase]][dot]];
        }
    }
}

void R_DrawDitheredWallColumnWithBrightmap(void)
{
    int                 count = dc_yh - dc_yl + 1;
    byte                *dest = ylookup0[dc_yl] + dc_x;
    fixed_t             frac = dc_texturemid + (dc_yl - centery) * dc_iscale;
    const lighttable_t  *colormap[2][2] = { { dc_colormap[0], dc_nextcolormap[0] },
                                            { fullcolormap,   fullcolormap       } };
    fixed_t             heightmask = dc_texheight - 1;
    byte                dot;
    const byte          *dither = dithercolumn[(dc_x + ditherxoffset) & DITHERMASK][dc_z];
    int                 yphase = dc_yl & DITHERMASK;

    if (dc_texheight & heightmask)
    {
        heightmask = (heightmask + 1) << FRACBITS;

        if (frac < 0)
            while ((frac += heightmask) < 0);
        else
            while (frac >= heightmask)
                frac -= heightmask;

        if (ds_sectorcolormap == nocolormap)
        {
            while (--count)
            {
                dot = dc_source[frac >> FRACBITS];
                *dest = colormap[dc_brightmap[dot]][dither[yphase]][dot];
                dest += SCREENWIDTH;

                if ((frac += dc_iscale) >= heightmask)
                    frac -= heightmask;

                yphase = (yphase + 1) & DITHERMASK;
            }

            dot = dc_source[frac >> FRACBITS];
            *dest = colormap[dc_brightmap[dot]][dither[yphase]][dot];
        }
        else
        {
            while (--count)
            {
                dot = dc_source[frac >> FRACBITS];
                *dest = dc_sectorcolormap[colormap[dc_brightmap[dot]][dither[yphase]][dot]];
                dest += SCREENWIDTH;

                if ((frac += dc_iscale) >= heightmask)
                    frac -= heightmask;

                yphase = (yphase + 1) & DITHERMASK;
            }

            dot = dc_source[frac >> FRACBITS];
            *dest = dc_sectorcolormap[colormap[dc_brightmap[dot]][dither[yphase]][dot]];
        }
    }
    else
    {
        if (ds_sectorcolormap == nocolormap)
        {
            while (--count)
            {
                dot = dc_source[(frac >> FRACBITS) & heightmask];
                *dest = colormap[dc_brightmap[dot]][dither[yphase]][dot];
                dest += SCREENWIDTH;
                frac += dc_iscale;
                yphase = (yphase + 1) & DITHERMASK;
            }

            dot = dc_source[(frac >> FRACBITS) & heightmask];
            *dest = colormap[dc_brightmap[dot]][dither[yphase]][dot];
        }
        else
        {
            while (--count)
            {
                dot = dc_source[(frac >> FRACBITS) & heightmask];
                *dest = dc_sectorcolormap[colormap[dc_brightmap[dot]][dither[yphase]][dot]];
                dest += SCREENWIDTH;
                frac += dc_iscale;
                yphase = (yphase + 1) & DITHERMASK;
            }

            dot = dc_source[(frac >> FRACBITS) & heightmask];
            *dest = dc_sectorcolormap[colormap[dc_brightmap[dot]][dither[yphase]][dot]];
        }
    }
}

void R_DrawPlayerSpriteColumn(void)
{
    int     count = dc_yh - dc_yl + 1;
    byte    *dest = ylookup1[dc_yl] + dc_x;
    fixed_t frac = dc_texturefrac;

    while (--count)
    {
        *dest = dc_source[frac >> FRACBITS];
        dest += SCREENWIDTH;
        frac += dc_iscale;
    }

    *dest = dc_source[frac >> FRACBITS];
}

void R_DrawSkyColumn(void)
{
    int                 count = dc_yh - dc_yl + 1;
    byte                *dest = ylookup0[dc_yl] + dc_x;
    fixed_t             frac = dc_texturemid + (dc_yl - centery) * dc_iscale;
    const lighttable_t  *colormap = dc_colormap[0];
    fixed_t             heightmask = dc_texheight - 1;
    byte                dot;

    if (dc_texheight & heightmask)
    {
        heightmask = (heightmask + 1) << FRACBITS;

        if (frac < 0)
            while ((frac += heightmask) < 0);
        else
            while (frac >= heightmask)
                frac -= heightmask;

        while (--count)
        {
            if ((dot = dc_source[frac >> FRACBITS]))
                *dest = dc_sectorcolormap[colormap[dot]];

            dest += SCREENWIDTH;

            if ((frac += dc_iscale) >= heightmask)
                frac -= heightmask;
        }

        if ((dot = dc_source[frac >> FRACBITS]))
            *dest = dc_sectorcolormap[colormap[dot]];
    }
    else
    {
        while (--count)
        {
            if ((dot = dc_source[(frac >> FRACBITS) & heightmask]))
                *dest = dc_sectorcolormap[colormap[dot]];

            dest += SCREENWIDTH;
            frac += dc_iscale;
        }

        if ((dot = dc_source[(frac >> FRACBITS) & heightmask]))
            *dest = dc_sectorcolormap[colormap[dot]];
    }
}

void R_DrawFlippedSkyColumn(void)
{
    int                 count = dc_yh - dc_yl + 1;
    byte                *dest = ylookup0[dc_yl] + dc_x;
    fixed_t             frac = dc_texturemid + (dc_yl - centery) * dc_iscale;
    const lighttable_t  *colormap = dc_colormap[0];

    while (--count)
    {
        *dest = dc_sectorcolormap[colormap[dc_source[flipindex[frac >> FRACBITS]]]];
        dest += SCREENWIDTH;
        frac += dc_iscale;
    }

    *dest = dc_sectorcolormap[colormap[dc_source[flipindex[frac >> FRACBITS]]]];
}

void R_DrawTranslucentBloodColumn(void)
{
    int                 count = dc_yh - dc_yl + 1;
    byte                *dest = ylookup0[dc_yl] + dc_x;
    fixed_t             frac = dc_texturefrac;
    const lighttable_t  *colormap = dc_colormap[0];

    while (--count)
    {
        *dest = dc_sectorcolormap[tinttab33[(*dest << 8) + colormap[dc_translation[dc_source[frac >> FRACBITS]]]]];
        dest += SCREENWIDTH;
        frac += dc_iscale;
    }

    *dest = dc_sectorcolormap[tinttab33[(*dest << 8) + colormap[dc_translation[dc_source[frac >> FRACBITS]]]]];
}

void R_DrawTranslucentColumn(void)
{
    int                 count = dc_yh - dc_yl + 1;
    byte                *dest = ylookup0[dc_yl] + dc_x;
    fixed_t             frac = dc_texturefrac;
    const lighttable_t  *colormap = dc_colormap[0];

    while (--count)
    {
        *dest = dc_sectorcolormap[tinttabadditive[(*dest << 8) + colormap[dc_source[frac >> FRACBITS]]]];
        dest += SCREENWIDTH;
        frac += dc_iscale;
    }

    *dest = dc_sectorcolormap[tinttabadditive[(*dest << 8) + colormap[dc_source[frac >> FRACBITS]]]];
}

void R_DrawTranslucent50Column(void)
{
    int                 count = dc_yh - dc_yl + 1;
    byte                *dest = ylookup0[dc_yl] + dc_x;
    fixed_t             frac = dc_texturefrac;
    const lighttable_t  *colormap = dc_colormap[0];

    while (--count)
    {
        *dest = dc_sectorcolormap[tranmap[(*dest << 8) + colormap[dc_source[frac >> FRACBITS]]]];
        dest += SCREENWIDTH;
        frac += dc_iscale;
    }

    *dest = dc_sectorcolormap[tranmap[(*dest << 8) + colormap[dc_source[frac >> FRACBITS]]]];
}

void R_DrawTranslucent50ColumnWithBrightmap(void)
{
    int     count = dc_yh - dc_yl + 1;
    byte    *dest = ylookup0[dc_yl] + dc_x;
    fixed_t frac = dc_texturefrac;
    byte    dot;

    while (--count)
    {
        dot = dc_source[frac >> FRACBITS];
        *dest = dc_sectorcolormap[tranmap[(*dest << 8) + dc_colormap[dc_brightmap[dot]][dot]]];
        dest += SCREENWIDTH;
        frac += dc_iscale;
    }

    dot = dc_source[frac >> FRACBITS];
    *dest = dc_sectorcolormap[tranmap[(*dest << 8) + dc_colormap[dc_brightmap[dot]][dot]]];
}

void R_DrawDitheredTranslucent50ColumnWithBrightmap(void)
{
    int                 count = dc_yh - dc_yl + 1;
    byte                *dest = ylookup0[dc_yl] + dc_x;
    fixed_t             frac = dc_texturefrac;
    const lighttable_t  *colormap[2][2] = { { dc_colormap[0], dc_nextcolormap[0] },
                                            { fullcolormap,   fullcolormap       } };
    byte                dot;
    const byte          *dither = dithercolumn[(dc_x + ditherxoffset) & DITHERMASK][dc_z];
    int                 yphase = dc_yl & DITHERMASK;

    while (--count)
    {
        dot = dc_source[frac >> FRACBITS];
        *dest = dc_sectorcolormap[tranmap[(*dest << 8) + colormap[dc_brightmap[dot]][dither[yphase]][dot]]];
        dest += SCREENWIDTH;
        frac += dc_iscale;
        yphase = (yphase + 1) & DITHERMASK;
    }

    dot = dc_source[frac >> FRACBITS];
    *dest = dc_sectorcolormap[tranmap[(*dest << 8) + colormap[dc_brightmap[dot]][dither[yphase]][dot]]];
}

void R_DrawLowResDitheredTranslucent50ColumnWithBrightmap(void)
{
    int                 count = dc_yh - dc_yl + 1;
    byte                *dest = ylookup0[dc_yl] + dc_x;
    fixed_t             frac = dc_texturefrac;
    const lighttable_t  *colormap[2][2] = { { dc_colormap[0], dc_nextcolormap[0] },
                                            { fullcolormap,   fullcolormap       } };
    byte                dot;
    const byte          *dither = dithercolumn[((dc_x + ditherxoffset) / lowpixelwidth) & DITHERMASK][dc_z];
    int                 yphase = (dc_yl / lowpixelrows) & DITHERMASK;
    int                 lowy = dc_yl % lowpixelrows;

    while (--count)
    {
        dot = dc_source[frac >> FRACBITS];
        *dest = dc_sectorcolormap[tranmap[(*dest << 8) + colormap[dc_brightmap[dot]][dither[yphase]][dot]]];
        dest += SCREENWIDTH;
        frac += dc_iscale;

        if (++lowy == lowpixelrows)
        {
            lowy = 0;
            yphase = (yphase + 1) & DITHERMASK;
        }
    }

    dot = dc_source[frac >> FRACBITS];
    *dest = dc_sectorcolormap[tranmap[(*dest << 8) + colormap[dc_brightmap[dot]][dither[yphase]][dot]]];
}

void R_DrawLowResDitheredTranslucent50Column(void)
{
    int                 count = dc_yh - dc_yl + 1;
    byte                *dest = ylookup0[dc_yl] + dc_x;
    fixed_t             frac = dc_texturefrac;
    const lighttable_t  *colormap[2] = { dc_colormap[0], dc_nextcolormap[0] };
    const byte          *dither = dithercolumn[((dc_x + ditherxoffset) / lowpixelwidth) & DITHERMASK][dc_z];
    int                 yphase = (dc_yl / lowpixelrows) & DITHERMASK;
    int                 lowy = dc_yl % lowpixelrows;

    while (--count)
    {
        *dest = dc_sectorcolormap[tranmap[(*dest << 8) + colormap[dither[yphase]]
            [dc_source[frac >> FRACBITS]]]];
        dest += SCREENWIDTH;
        frac += dc_iscale;

        if (++lowy == lowpixelrows)
        {
            lowy = 0;
            yphase = (yphase + 1) & DITHERMASK;
        }
    }

    *dest = dc_sectorcolormap[tranmap[(*dest << 8) + colormap[dither[yphase]]
        [dc_source[frac >> FRACBITS]]]];
}

void R_DrawDitheredTranslucent50Column(void)
{
    int                 count = dc_yh - dc_yl + 1;
    byte                *dest = ylookup0[dc_yl] + dc_x;
    fixed_t             frac = dc_texturefrac;
    const lighttable_t  *colormap[2] = { dc_colormap[0], dc_nextcolormap[0] };
    const byte          *dither = dithercolumn[(dc_x + ditherxoffset) & DITHERMASK][dc_z];
    int                 yphase = dc_yl & DITHERMASK;

    while (--count)
    {
        *dest = dc_sectorcolormap[tranmap[(*dest << 8) + colormap[dither[yphase]]
            [dc_source[frac >> FRACBITS]]]];
        dest += SCREENWIDTH;
        frac += dc_iscale;
        yphase = (yphase + 1) & DITHERMASK;
    }

    *dest = dc_sectorcolormap[tranmap[(*dest << 8) + colormap[dither[yphase]]
        [dc_source[frac >> FRACBITS]]]];
}

void R_DrawCorrectedTranslucent50Column(void)
{
    int                 count = dc_yh - dc_yl + 1;
    byte                *dest = ylookup0[dc_yl] + dc_x;
    fixed_t             frac = dc_texturefrac;
    const lighttable_t  *colormap = dc_colormap[0];

    while (--count)
    {
        *dest = dc_sectorcolormap[tranmap[(*dest << 8) + colormap[nearestcolors[dc_source[frac >> FRACBITS]]]]];
        dest += SCREENWIDTH;
        frac += dc_iscale;
    }

    *dest = dc_sectorcolormap[tranmap[(*dest << 8) + colormap[nearestcolors[dc_source[frac >> FRACBITS]]]]];
}

void R_DrawTranslucent50SolidColorColumn(void)
{
    int         count = dc_yh - dc_yl + 1;
    byte        *dest = ylookup0[dc_yl] + dc_x;
    const int   color = (NOTEXTURECOLOR << 8);

    while (--count)
    {
        *dest = dc_sectorcolormap[tranmap[color + *dest]];
        dest += SCREENWIDTH;
    }

    *dest = dc_sectorcolormap[tranmap[color + *dest]];
}

void R_DrawSubtractiveSolidColorColumn(void)
{
    int     count = dc_yh - dc_yl + 1;
    byte    *dest = ylookup0[dc_yl] + dc_x;

    while (--count)
    {
        *dest = tinttabsubtractive[*dest << 8];
        dest += SCREENWIDTH;
    }

    *dest = tinttabsubtractive[*dest << 8];
}

void R_DrawLowResDitheredTranslucent50SolidColorColumn(void)
{
    int                 count = dc_yh - dc_yl + 1;
    byte                *dest = ylookup0[dc_yl] + dc_x;
    const lighttable_t  *colormap[2] = { dc_colormap[0], dc_nextcolormap[0] };
    const byte          *dither = dithercolumn[((dc_x + ditherxoffset) / lowpixelwidth) & DITHERMASK][dc_z];
    int                 yphase = (dc_yl / lowpixelrows) & DITHERMASK;
    int                 lowy = dc_yl % lowpixelrows;

    while (--count)
    {
        *dest = dc_sectorcolormap[tranmap[(*dest << 8) + colormap[dither[yphase]][NOTEXTURECOLOR]]];
        dest += SCREENWIDTH;

        if (++lowy == lowpixelrows)
        {
            lowy = 0;
            yphase = (yphase + 1) & DITHERMASK;
        }
    }

    *dest = dc_sectorcolormap[tranmap[(*dest << 8) + colormap[dither[yphase]][NOTEXTURECOLOR]]];
}

void R_DrawDitheredTranslucent50SolidColorColumn(void)
{
    int                 count = dc_yh - dc_yl + 1;
    byte                *dest = ylookup0[dc_yl] + dc_x;
    const lighttable_t  *colormap[2] = { dc_colormap[0], dc_nextcolormap[0] };
    const byte          *dither = dithercolumn[(dc_x + ditherxoffset) & DITHERMASK][dc_z];
    int                 yphase = dc_yl & DITHERMASK;

    while (--count)
    {
        *dest = dc_sectorcolormap[tranmap[(*dest << 8) + colormap[dither[yphase]][NOTEXTURECOLOR]]];
        dest += SCREENWIDTH;
        yphase = (yphase + 1) & DITHERMASK;
    }

    *dest = dc_sectorcolormap[tranmap[(*dest << 8) + colormap[dither[yphase]][NOTEXTURECOLOR]]];
}

// Draws a sprite in a solid color, but only translucent where the sprite's pixels are set in mask
static inline void R_DrawPartialTranslucentSolidColorColumn(const byte *mask)
{
    int         count = dc_yh - dc_yl + 1;
    byte        *dest = ylookup0[dc_yl] + dc_x;
    fixed_t     frac = dc_texturefrac;
    const byte  color = dc_colormap[0][NOTEXTURECOLOR];

    while (--count)
    {
        *dest = dc_sectorcolormap[mask[dc_source[frac >> FRACBITS]] ? tranmap[(*dest << 8) + color] : color];
        dest += SCREENWIDTH;
        frac += dc_iscale;
    }

    *dest = dc_sectorcolormap[mask[dc_source[frac >> FRACBITS]] ? tranmap[(*dest << 8) + color] : color];
}

static inline void R_DrawLowResDitheredPartialTranslucentSolidColorColumn(const byte *mask)
{
    int                 count = dc_yh - dc_yl + 1;
    byte                *dest = ylookup0[dc_yl] + dc_x;
    fixed_t             frac = dc_texturefrac;
    const lighttable_t  *colormap[2] = { dc_colormap[0], dc_nextcolormap[0] };
    const byte          *dither = dithercolumn[((dc_x + ditherxoffset) / lowpixelwidth) & DITHERMASK][dc_z];
    int                 yphase = (dc_yl / lowpixelrows) & DITHERMASK;
    int                 lowy = dc_yl % lowpixelrows;
    byte                color;

    while (--count)
    {
        color = colormap[dither[yphase]][NOTEXTURECOLOR];
        *dest = dc_sectorcolormap[mask[dc_source[frac >> FRACBITS]] ? tranmap[(*dest << 8) + color] : color];
        dest += SCREENWIDTH;
        frac += dc_iscale;

        if (++lowy == lowpixelrows)
        {
            lowy = 0;
            yphase = (yphase + 1) & DITHERMASK;
        }
    }

    color = colormap[dither[yphase]][NOTEXTURECOLOR];
    *dest = dc_sectorcolormap[mask[dc_source[frac >> FRACBITS]] ? tranmap[(*dest << 8) + color] : color];
}

static inline void R_DrawDitheredPartialTranslucentSolidColorColumn(const byte *mask)
{
    int                 count = dc_yh - dc_yl + 1;
    byte                *dest = ylookup0[dc_yl] + dc_x;
    fixed_t             frac = dc_texturefrac;
    const lighttable_t  *colormap[2] = { dc_colormap[0], dc_nextcolormap[0] };
    const byte          *dither = dithercolumn[(dc_x + ditherxoffset) & DITHERMASK][dc_z];
    int                 yphase = dc_yl & DITHERMASK;
    byte                color;

    while (--count)
    {
        color = colormap[dither[yphase]][NOTEXTURECOLOR];
        *dest = dc_sectorcolormap[mask[dc_source[frac >> FRACBITS]] ? tranmap[(*dest << 8) + color] : color];
        dest += SCREENWIDTH;
        frac += dc_iscale;
        yphase = (yphase + 1) & DITHERMASK;
    }

    color = colormap[dither[yphase]][NOTEXTURECOLOR];
    *dest = dc_sectorcolormap[mask[dc_source[frac >> FRACBITS]] ? tranmap[(*dest << 8) + color] : color];
}

void R_DrawTranslucentRedSolidColorColumn(void)
{
    R_DrawPartialTranslucentSolidColorColumn(translucentreds);
}

void R_DrawTranslucentRedWhite1SolidColorColumn(void)
{
    R_DrawPartialTranslucentSolidColorColumn(translucentredwhites1);
}

void R_DrawTranslucentRedWhite2SolidColorColumn(void)
{
    R_DrawPartialTranslucentSolidColorColumn(translucentredwhites2);
}

void R_DrawTranslucentGreenSolidColorColumn(void)
{
    R_DrawPartialTranslucentSolidColorColumn(translucentgreens);
}

void R_DrawTranslucentBlueSolidColorColumn(void)
{
    R_DrawPartialTranslucentSolidColorColumn(translucentblues);
}

void R_DrawLowResDitheredTranslucentRedSolidColorColumn(void)
{
    R_DrawLowResDitheredPartialTranslucentSolidColorColumn(translucentreds);
}

void R_DrawLowResDitheredTranslucentRedWhite1SolidColorColumn(void)
{
    R_DrawLowResDitheredPartialTranslucentSolidColorColumn(translucentredwhites1);
}

void R_DrawLowResDitheredTranslucentRedWhite2SolidColorColumn(void)
{
    R_DrawLowResDitheredPartialTranslucentSolidColorColumn(translucentredwhites2);
}

void R_DrawLowResDitheredTranslucentGreenSolidColorColumn(void)
{
    R_DrawLowResDitheredPartialTranslucentSolidColorColumn(translucentgreens);
}

void R_DrawLowResDitheredTranslucentBlueSolidColorColumn(void)
{
    R_DrawLowResDitheredPartialTranslucentSolidColorColumn(translucentblues);
}

void R_DrawDitheredTranslucentRedSolidColorColumn(void)
{
    R_DrawDitheredPartialTranslucentSolidColorColumn(translucentreds);
}

void R_DrawDitheredTranslucentRedWhite1SolidColorColumn(void)
{
    R_DrawDitheredPartialTranslucentSolidColorColumn(translucentredwhites1);
}

void R_DrawDitheredTranslucentRedWhite2SolidColorColumn(void)
{
    R_DrawDitheredPartialTranslucentSolidColorColumn(translucentredwhites2);
}

void R_DrawDitheredTranslucentGreenSolidColorColumn(void)
{
    R_DrawDitheredPartialTranslucentSolidColorColumn(translucentgreens);
}

void R_DrawDitheredTranslucentBlueSolidColorColumn(void)
{
    R_DrawDitheredPartialTranslucentSolidColorColumn(translucentblues);
}

void R_DrawTranslucent33Column(void)
{
    int                 count = dc_yh - dc_yl + 1;
    byte                *dest = ylookup0[dc_yl] + dc_x;
    fixed_t             frac = dc_texturefrac;
    const lighttable_t  *colormap = dc_colormap[0];

    while (--count)
    {
        *dest = dc_sectorcolormap[tinttab33[(*dest << 8) + colormap[dc_source[frac >> FRACBITS]]]];
        dest += SCREENWIDTH;
        frac += dc_iscale;
    }

    *dest = dc_sectorcolormap[tinttab33[(*dest << 8) + colormap[dc_source[frac >> FRACBITS]]]];
}

void R_DrawTranslucentRedColumn(void)
{
    int                 count = dc_yh - dc_yl + 1;
    byte                *dest = ylookup0[dc_yl] + dc_x;
    fixed_t             frac = dc_texturefrac;
    const lighttable_t  *colormap = dc_colormap[0];

    while (--count)
    {
        *dest = dc_sectorcolormap[tinttabred[(*dest << 8) + colormap[dc_source[frac >> FRACBITS]]]];
        dest += SCREENWIDTH;
        frac += dc_iscale;
    }

    *dest = dc_sectorcolormap[tinttabred[(*dest << 8) + colormap[dc_source[frac >> FRACBITS]]]];
}

void R_DrawTranslucentRedWhiteColumn1(void)
{
    int                 count = dc_yh - dc_yl + 1;
    byte                *dest = ylookup0[dc_yl] + dc_x;
    fixed_t             frac = dc_texturefrac;
    const lighttable_t  *colormap = dc_colormap[0];

    while (--count)
    {
        *dest = dc_sectorcolormap[tinttabredwhite1[(*dest << 8) + colormap[dc_source[frac >> FRACBITS]]]];
        dest += SCREENWIDTH;
        frac += dc_iscale;
    }

    *dest = dc_sectorcolormap[tinttabredwhite1[(*dest << 8) + colormap[dc_source[frac >> FRACBITS]]]];
}

void R_DrawTranslucentRedWhiteColumn2(void)
{
    int                 count = dc_yh - dc_yl + 1;
    byte                *dest = ylookup0[dc_yl] + dc_x;
    fixed_t             frac = dc_texturefrac;
    const lighttable_t  *colormap = dc_colormap[0];

    while (--count)
    {
        *dest = dc_sectorcolormap[tinttabredwhite2[(*dest << 8) + colormap[dc_source[frac >> FRACBITS]]]];
        dest += SCREENWIDTH;
        frac += dc_iscale;
    }

    *dest = dc_sectorcolormap[tinttabredwhite2[(*dest << 8) + colormap[dc_source[frac >> FRACBITS]]]];
}

void R_DrawTranslucentRedWhite50Column(void)
{
    int                 count = dc_yh - dc_yl + 1;
    byte                *dest = ylookup0[dc_yl] + dc_x;
    fixed_t             frac = dc_texturefrac;
    const lighttable_t  *colormap = dc_colormap[0];

    while (--count)
    {
        *dest = dc_sectorcolormap[tinttabredwhite50[(*dest << 8) + colormap[dc_source[frac >> FRACBITS]]]];
        dest += SCREENWIDTH;
        frac += dc_iscale;
    }

    *dest = dc_sectorcolormap[tinttabredwhite50[(*dest << 8) + colormap[dc_source[frac >> FRACBITS]]]];
}

void R_DrawTranslucentGreenColumn(void)
{
    int                 count = dc_yh - dc_yl + 1;
    byte                *dest = ylookup0[dc_yl] + dc_x;
    fixed_t             frac = dc_texturefrac;
    const lighttable_t  *colormap = dc_colormap[0];

    while (--count)
    {
        *dest = dc_sectorcolormap[tinttabgreen[(*dest << 8) + colormap[dc_source[frac >> FRACBITS]]]];
        dest += SCREENWIDTH;
        frac += dc_iscale;
    }

    *dest = dc_sectorcolormap[tinttabgreen[(*dest << 8) + colormap[dc_source[frac >> FRACBITS]]]];
}

void R_DrawTranslucentBlueColumn(void)
{
    int                 count = dc_yh - dc_yl + 1;
    byte                *dest = ylookup0[dc_yl] + dc_x;
    fixed_t             frac = dc_texturefrac;
    const lighttable_t  *colormap = dc_colormap[0];

    while (--count)
    {
        *dest = dc_sectorcolormap[tinttabblue[(*dest << 8) + colormap[dc_source[frac >> FRACBITS]]]];
        dest += SCREENWIDTH;
        frac += dc_iscale;
    }

    *dest = dc_sectorcolormap[tinttabblue[(*dest << 8) + colormap[dc_source[frac >> FRACBITS]]]];
}

void R_DrawTranslucentRed33Column(void)
{
    int                 count = dc_yh - dc_yl + 1;
    byte                *dest = ylookup0[dc_yl] + dc_x;
    fixed_t             frac = dc_texturefrac;
    const lighttable_t  *colormap = dc_colormap[0];

    while (--count)
    {
        *dest = dc_sectorcolormap[tinttabred33[(*dest << 8) + colormap[dc_source[frac >> FRACBITS]]]];
        dest += SCREENWIDTH;
        frac += dc_iscale;
    }

    *dest = dc_sectorcolormap[tinttabred33[(*dest << 8) + colormap[dc_source[frac >> FRACBITS]]]];
}

void R_DrawTranslucentGreen33Column(void)
{
    int                 count = dc_yh - dc_yl + 1;
    byte                *dest = ylookup0[dc_yl] + dc_x;
    fixed_t             frac = dc_texturefrac;
    const lighttable_t  *colormap = dc_colormap[0];

    while (--count)
    {
        *dest = dc_sectorcolormap[tinttabgreen33[(*dest << 8) + colormap[dc_source[frac >> FRACBITS]]]];
        dest += SCREENWIDTH;
        frac += dc_iscale;
    }

    *dest = dc_sectorcolormap[tinttabgreen33[(*dest << 8) + colormap[dc_source[frac >> FRACBITS]]]];
}

void R_DrawTranslucentBlue25Column(void)
{
    int                 count = dc_yh - dc_yl + 1;
    byte                *dest = ylookup0[dc_yl] + dc_x;
    fixed_t             frac = dc_texturefrac;
    const lighttable_t  *colormap = dc_colormap[0];

    while (--count)
    {
        *dest = dc_sectorcolormap[tinttabblue25[(*dest << 8) + colormap[dc_source[frac >> FRACBITS]]]];
        dest += SCREENWIDTH;
        frac += dc_iscale;
    }

    *dest = dc_sectorcolormap[tinttabblue25[(*dest << 8) + colormap[dc_source[frac >> FRACBITS]]]];
}

void R_DrawFuzzColumn(void)
{
    byte    *dest;
    int     count;

    if (dc_x & 1)
        return;

    if (!(count = (dc_yh - dc_yl) / 2))
        return;

    dest = ylookup0[dc_yl] + dc_x;

    // top
    BIGFUZZYPIXEL(6, (fuzz1table[fuzz1pos++] = FUZZ1((dc_yl >= 2 ? -1 : 0), 1)));

    dest += SCREENWIDTH * 2;

    while (--count)
    {
        // middle
        BIGFUZZYPIXEL(6, (fuzz1table[fuzz1pos++] = FUZZ1(-1, 1)));
        dest += SCREENWIDTH * 2;
    }

    // bottom
    if (dc_yl & 1)
        HALFBIGFUZZYPIXEL(5, (fuzz1table[fuzz1pos++] = FUZZ1(-1, 0)));
    else
        BIGFUZZYPIXEL(5, (fuzz1table[fuzz1pos++] = FUZZ1(-1, 0)));
}

void R_DrawFuzzColumns(void)
{
    const int   width = viewwindowx + viewwidth;
    const int   height = (viewwindowy + viewheight) * SCREENWIDTH;

    for (int y = viewwindowy * SCREENWIDTH; y < height; y += SCREENWIDTH * 2)
        for (int x = viewwindowx + y; x < width + y; x += 2)
        {
            const byte  *source = screens[1] + x;

            if (*source != NOFUZZ)
            {
                byte    *dest = screens[0] + x;

                if (y == height - SCREENWIDTH * 2)
                    BIGFUZZYPIXEL(5, (fuzz2table[fuzz2pos++] = FUZZ2(-1, 0)));
                else if (y >= SCREENWIDTH * 2 && *(source - SCREENWIDTH * 2) == NOFUZZ)
                    BIGFUZZYPIXEL(8, (fuzz2table[fuzz2pos++] = FUZZ2(-1, 1)));
                else
                    BIGFUZZYPIXEL(6, (fuzz2table[fuzz2pos++] = FUZZ2((y >= SCREENWIDTH * 2 ? -1 : 0), 1)));
            }
        }
}

//
// R_DrawTranslatedColumn
//
byte    translationtables[256 * 3];

void R_DrawTranslatedColumn(void)
{
    int                 count = dc_yh - dc_yl + 1;
    byte                *dest = ylookup0[dc_yl] + dc_x;
    fixed_t             frac = dc_texturefrac;
    const lighttable_t  *colormap = dc_colormap[0];

    while (--count)
    {
        *dest = dc_sectorcolormap[colormap[dc_translation[dc_source[frac >> FRACBITS]]]];
        dest += SCREENWIDTH;
        frac += dc_iscale;
    }

    *dest = dc_sectorcolormap[colormap[dc_translation[dc_source[frac >> FRACBITS]]]];
}

void R_DrawLowResDitheredTranslatedColumn(void)
{
    int                 count = dc_yh - dc_yl + 1;
    byte                *dest = ylookup0[dc_yl] + dc_x;
    fixed_t             frac = dc_texturefrac;
    const lighttable_t  *colormap[2] = { dc_colormap[0], dc_nextcolormap[0] };
    const byte          *dither = dithercolumn[((dc_x + ditherxoffset) / lowpixelwidth) & DITHERMASK][dc_z];
    int                 yphase = (dc_yl / lowpixelrows) & DITHERMASK;
    int                 lowy = dc_yl % lowpixelrows;

    while (--count)
    {
        *dest = dc_sectorcolormap[colormap[dither[yphase]][dc_translation[dc_source[frac >> FRACBITS]]]];
        dest += SCREENWIDTH;
        frac += dc_iscale;

        if (++lowy == lowpixelrows)
        {
            lowy = 0;
            yphase = (yphase + 1) & DITHERMASK;
        }
    }

    *dest = dc_sectorcolormap[colormap[dither[yphase]][dc_translation[dc_source[frac >> FRACBITS]]]];
}

void R_DrawDitheredTranslatedColumn(void)
{
    int                 count = dc_yh - dc_yl + 1;
    byte                *dest = ylookup0[dc_yl] + dc_x;
    fixed_t             frac = dc_texturefrac;
    const lighttable_t  *colormap[2] = { dc_colormap[0], dc_nextcolormap[0] };
    const byte          *dither = dithercolumn[(dc_x + ditherxoffset) & DITHERMASK][dc_z];
    int                 yphase = dc_yl & DITHERMASK;

    while (--count)
    {
        *dest = dc_sectorcolormap[colormap[dither[yphase]][dc_translation[dc_source[frac >> FRACBITS]]]];
        dest += SCREENWIDTH;
        frac += dc_iscale;
        yphase = (yphase + 1) & DITHERMASK;
    }

    *dest = dc_sectorcolormap[colormap[dither[yphase]][dc_translation[dc_source[frac >> FRACBITS]]]];
}

//
// R_InitTranslationTables
// Creates the translation tables to map
//  the green color ramp to gray, brown, red.
// Assumes a given structure of the PLAYPAL.
// Could be read from a lump instead.
//
void R_InitTranslationTables(void)
{
    // translate just the 16 green colors
    for (int i = 0; i < 256; i++)
        if (i >= 0x70 && i <= 0x7F)
        {
            // map green ramp to gray, brown, red
            translationtables[i] = 0x60 + (i & 0x0F);
            translationtables[i + 256] = 0x40 + (i & 0x0F);
            translationtables[i + 512] = 0x20 + (i & 0x0F);
        }
        else
        {
            // keep all other colors as is
            translationtables[i] = i;
            translationtables[i + 256] = i;
            translationtables[i + 512] = i;
        }
}

//
// R_DrawSpan
// With DOOM style restrictions on view orientation,
//  the floors and ceilings consist of horizontal slices
//  or spans with constant z depth.
// However, rotation around the world z axis is possible,
//  thus this mapping, while simpler and faster than
//  perspective correct texture mapping, has to traverse
//  the texture at an angle in all but a few cases.
// In consequence, flats are not stored by column (like walls),
//  and the inner loop has to step in texture space u and v.
//
int             ds_x1;
int             ds_x2;
int             ds_y;
int             ds_z;

lighttable_t    *ds_colormap[2];
lighttable_t    **ds_zlight;
lighttable_t    *ds_sectorcolormap;

fixed_t         ds_xfrac;
fixed_t         ds_yfrac;
fixed_t         ds_xstep;
fixed_t         ds_ystep;
float           ds_radiallightdistance;
float           ds_radiallightdistancestep;
float           ds_radiallightstep;
float           ds_radiallightstepstep;

// start of flat tile image
byte            *ds_source;
byte            *ds_brightmap;

int             ds_flatwidth;
int             ds_flatheight;

static inline int R_FlatIndex(const fixed_t xfrac, const fixed_t yfrac)
{
    int x = (xfrac >> FRACBITS) % ds_flatwidth;
    int y = (yfrac >> FRACBITS) % ds_flatheight;

    if (x < 0)
        x += ds_flatwidth;

    if (y < 0)
        y += ds_flatheight;

    return (y * ds_flatwidth + x);
}

#define R_FlatIndex64(xfrac, yfrac) \
    ((((yfrac) >> FRACBITS) & 63) << 6 | ((xfrac) >> FRACBITS) & 63)

static inline int R_GetInitialRadialLightIndex(void)
{
    int low = 0;
    int high = MAXLIGHTZ;

    while (low + 1 < high)
    {
        const int   mid = (low + high) >> 1;

        if (ds_radiallightdistance < radiallightsquared[mid])
            high = mid;
        else
            low = mid;
    }

    return low;
}

static inline void R_InitRadialLightDistance(void)
{
    ds_z = R_GetInitialRadialLightIndex();
}

static inline void R_UpdateRadialLightIndex(void)
{
    int z = BETWEEN(0, ds_z, MAXLIGHTZ - 1);

    while (z < MAXLIGHTZ - 1 && ds_radiallightdistance >= radiallightsquared[z + 1])
        z++;

    while (z > 0 && ds_radiallightdistance < radiallightsquared[z])
        z--;

    ds_z = z;
}

static inline void R_UpdateRadialLightColormap(const lighttable_t **colormap, int *lightindex)
{
    R_UpdateRadialLightIndex();

    if (ds_z != *lightindex)
    {
        *lightindex = ds_z;
        *colormap = ds_zlight[ds_z];
    }
}

static inline int R_GetRadialLightDitherLevel(void)
{
    if (ds_z >= RADIALLIGHTDITHERCUTOFF)
        return 0;

    return BETWEEN(0, (int)((ds_radiallightdistance - radiallightsquared[ds_z]) * radiallightditherstep[ds_z]), 255);
}

static inline void R_UpdateRadialDitheredLightColormaps(const lighttable_t **colormap,
    const lighttable_t **nextcolormap, int *lightindex)
{
    R_UpdateRadialLightIndex();

    if (ds_z != *lightindex)
    {
        *lightindex = ds_z;
        *colormap = ds_zlight[ds_z];
        *nextcolormap = ds_zlight[MIN(ds_z + 1, MAXLIGHTZ - 1)];
    }
}

static inline void R_StepRadialLightDistance(const float count)
{
    ds_radiallightdistance += ds_radiallightdistancestep * count
        + ds_radiallightstepstep * (count * (count - 1.0f) * 0.5f);
    ds_radiallightdistancestep += ds_radiallightstepstep * count;
}

//
// Draws the actual span.
//
void R_DrawSpan(void)
{
    int                 count = ds_x2 - ds_x1;
    byte                *dest = ylookup0[ds_y] + ds_x1;
    const lighttable_t  *colormap = ds_colormap[0];

    if (ds_sectorcolormap == nocolormap)
    {
        while (count >= 5)
        {
            *dest++ = colormap[ds_source[R_FlatIndex(ds_xfrac, ds_yfrac)]];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            *dest++ = colormap[ds_source[R_FlatIndex(ds_xfrac, ds_yfrac)]];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            *dest++ = colormap[ds_source[R_FlatIndex(ds_xfrac, ds_yfrac)]];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            *dest++ = colormap[ds_source[R_FlatIndex(ds_xfrac, ds_yfrac)]];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            count -= 4;
        }

        while (--count)
        {
            *dest++ = colormap[ds_source[R_FlatIndex(ds_xfrac, ds_yfrac)]];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;
        }

        *dest = colormap[ds_source[R_FlatIndex(ds_xfrac, ds_yfrac)]];
    }
    else
    {
        while (count >= 5)
        {
            *dest++ = ds_sectorcolormap[colormap[ds_source[R_FlatIndex(ds_xfrac, ds_yfrac)]]];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            *dest++ = ds_sectorcolormap[colormap[ds_source[R_FlatIndex(ds_xfrac, ds_yfrac)]]];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            *dest++ = ds_sectorcolormap[colormap[ds_source[R_FlatIndex(ds_xfrac, ds_yfrac)]]];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            *dest++ = ds_sectorcolormap[colormap[ds_source[R_FlatIndex(ds_xfrac, ds_yfrac)]]];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            count -= 4;
        }

        while (--count)
        {
            *dest++ = ds_sectorcolormap[colormap[ds_source[R_FlatIndex(ds_xfrac, ds_yfrac)]]];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;
        }

        *dest = ds_sectorcolormap[colormap[ds_source[R_FlatIndex(ds_xfrac, ds_yfrac)]]];
    }
}

void R_DrawRadialSpan(void)
{
    int                 count = ds_x2 - ds_x1;
    byte                *dest = ylookup0[ds_y] + ds_x1;
    int                 lightindex;
    const lighttable_t  *colormap;

    R_InitRadialLightDistance();

    lightindex = ds_z;
    colormap = ds_zlight[lightindex];

    if (ds_sectorcolormap == nocolormap)
    {
        while (count >= 5)
        {
            *dest++ = colormap[ds_source[R_FlatIndex(ds_xfrac, ds_yfrac)]];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            *dest++ = colormap[ds_source[R_FlatIndex(ds_xfrac, ds_yfrac)]];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            *dest++ = colormap[ds_source[R_FlatIndex(ds_xfrac, ds_yfrac)]];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            *dest++ = colormap[ds_source[R_FlatIndex(ds_xfrac, ds_yfrac)]];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            count -= 4;
            R_StepRadialLightDistance(4.0f);
            R_UpdateRadialLightColormap(&colormap, &lightindex);
        }

        while (--count)
        {
            *dest++ = colormap[ds_source[R_FlatIndex(ds_xfrac, ds_yfrac)]];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;
        }

        *dest = colormap[ds_source[R_FlatIndex(ds_xfrac, ds_yfrac)]];
    }
    else
    {
        while (count >= 5)
        {
            *dest++ = ds_sectorcolormap[colormap[ds_source[R_FlatIndex(ds_xfrac, ds_yfrac)]]];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            *dest++ = ds_sectorcolormap[colormap[ds_source[R_FlatIndex(ds_xfrac, ds_yfrac)]]];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            *dest++ = ds_sectorcolormap[colormap[ds_source[R_FlatIndex(ds_xfrac, ds_yfrac)]]];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            *dest++ = ds_sectorcolormap[colormap[ds_source[R_FlatIndex(ds_xfrac, ds_yfrac)]]];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            count -= 4;
            R_StepRadialLightDistance(4.0f);
            R_UpdateRadialLightColormap(&colormap, &lightindex);
        }

        while (--count)
        {
            *dest++ = ds_sectorcolormap[colormap[ds_source[R_FlatIndex(ds_xfrac, ds_yfrac)]]];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;
        }

        *dest = ds_sectorcolormap[colormap[ds_source[R_FlatIndex(ds_xfrac, ds_yfrac)]]];
    }
}

void R_DrawSpanWithBrightmap(void)
{
    int                 count = ds_x2 - ds_x1;
    byte                *dest = ylookup0[ds_y] + ds_x1;
    const lighttable_t  *colormap[2] = { ds_colormap[0], fullcolormap };
    byte                dot;

    if (ds_sectorcolormap == nocolormap)
    {
        while (count >= 5)
        {
            dot = ds_source[R_FlatIndex(ds_xfrac, ds_yfrac)];
            *dest++ = colormap[ds_brightmap[dot]][dot];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            dot = ds_source[R_FlatIndex(ds_xfrac, ds_yfrac)];
            *dest++ = colormap[ds_brightmap[dot]][dot];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            dot = ds_source[R_FlatIndex(ds_xfrac, ds_yfrac)];
            *dest++ = colormap[ds_brightmap[dot]][dot];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            dot = ds_source[R_FlatIndex(ds_xfrac, ds_yfrac)];
            *dest++ = colormap[ds_brightmap[dot]][dot];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            count -= 4;
        }

        while (--count)
        {
            dot = ds_source[R_FlatIndex(ds_xfrac, ds_yfrac)];
            *dest++ = colormap[ds_brightmap[dot]][dot];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;
        }

        dot = ds_source[R_FlatIndex(ds_xfrac, ds_yfrac)];
        *dest = colormap[ds_brightmap[dot]][dot];
    }
    else
    {
        while (count >= 5)
        {
            dot = ds_source[R_FlatIndex(ds_xfrac, ds_yfrac)];
            *dest++ = ds_sectorcolormap[colormap[ds_brightmap[dot]][dot]];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            dot = ds_source[R_FlatIndex(ds_xfrac, ds_yfrac)];
            *dest++ = ds_sectorcolormap[colormap[ds_brightmap[dot]][dot]];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            dot = ds_source[R_FlatIndex(ds_xfrac, ds_yfrac)];
            *dest++ = ds_sectorcolormap[colormap[ds_brightmap[dot]][dot]];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            dot = ds_source[R_FlatIndex(ds_xfrac, ds_yfrac)];
            *dest++ = ds_sectorcolormap[colormap[ds_brightmap[dot]][dot]];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            count -= 4;
        }

        while (--count)
        {
            dot = ds_source[R_FlatIndex(ds_xfrac, ds_yfrac)];
            *dest++ = ds_sectorcolormap[colormap[ds_brightmap[dot]][dot]];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;
        }

        dot = ds_source[R_FlatIndex(ds_xfrac, ds_yfrac)];
        *dest = ds_sectorcolormap[colormap[ds_brightmap[dot]][dot]];
    }
}

void R_DrawRadialSpanWithBrightmap(void)
{
    int                 count = ds_x2 - ds_x1;
    byte                *dest = ylookup0[ds_y] + ds_x1;
    byte                dot;
    int                 lightindex;
    const lighttable_t  *colormap;

    R_InitRadialLightDistance();

    lightindex = ds_z;
    colormap = ds_zlight[lightindex];

    if (ds_sectorcolormap == nocolormap)
    {
        while (count >= 5)
        {
            dot = ds_source[R_FlatIndex(ds_xfrac, ds_yfrac)];
            *dest++ = (ds_brightmap[dot] ? fullcolormap : colormap)[dot];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            dot = ds_source[R_FlatIndex(ds_xfrac, ds_yfrac)];
            *dest++ = (ds_brightmap[dot] ? fullcolormap : colormap)[dot];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            dot = ds_source[R_FlatIndex(ds_xfrac, ds_yfrac)];
            *dest++ = (ds_brightmap[dot] ? fullcolormap : colormap)[dot];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            dot = ds_source[R_FlatIndex(ds_xfrac, ds_yfrac)];
            *dest++ = (ds_brightmap[dot] ? fullcolormap : colormap)[dot];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            count -= 4;
            R_StepRadialLightDistance(4.0f);
            R_UpdateRadialLightColormap(&colormap, &lightindex);
        }

        while (--count)
        {
            dot = ds_source[R_FlatIndex(ds_xfrac, ds_yfrac)];
            *dest++ = (ds_brightmap[dot] ? fullcolormap : colormap)[dot];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;
        }

        dot = ds_source[R_FlatIndex(ds_xfrac, ds_yfrac)];
        *dest = (ds_brightmap[dot] ? fullcolormap : colormap)[dot];
    }
    else
    {
        while (count >= 5)
        {
            dot = ds_source[R_FlatIndex(ds_xfrac, ds_yfrac)];
            *dest++ = ds_sectorcolormap[(ds_brightmap[dot] ? fullcolormap : colormap)[dot]];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            dot = ds_source[R_FlatIndex(ds_xfrac, ds_yfrac)];
            *dest++ = ds_sectorcolormap[(ds_brightmap[dot] ? fullcolormap : colormap)[dot]];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            dot = ds_source[R_FlatIndex(ds_xfrac, ds_yfrac)];
            *dest++ = ds_sectorcolormap[(ds_brightmap[dot] ? fullcolormap : colormap)[dot]];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            dot = ds_source[R_FlatIndex(ds_xfrac, ds_yfrac)];
            *dest++ = ds_sectorcolormap[(ds_brightmap[dot] ? fullcolormap : colormap)[dot]];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            count -= 4;
            R_StepRadialLightDistance(4.0f);
            R_UpdateRadialLightColormap(&colormap, &lightindex);
        }

        while (--count)
        {
            dot = ds_source[R_FlatIndex(ds_xfrac, ds_yfrac)];
            *dest++ = ds_sectorcolormap[(ds_brightmap[dot] ? fullcolormap : colormap)[dot]];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;
        }

        dot = ds_source[R_FlatIndex(ds_xfrac, ds_yfrac)];
        *dest = ds_sectorcolormap[(ds_brightmap[dot] ? fullcolormap : colormap)[dot]];
    }
}

void R_DrawLowResDitheredSpan(void)
{
    int         count = ds_x2 - ds_x1;
    byte        *dest = ylookup0[ds_y] + ds_x1;
    const byte  *dither = ditherspan[(ds_y / lowpixelrows) & DITHERMASK][ds_z];
    const int   x = ds_x1 + ditherxoffset;
    int         lowx = x % lowpixelwidth;
    int         xphase = (x / lowpixelwidth) & DITHERMASK;

    while (--count)
    {
        *dest++ = ds_sectorcolormap[ds_colormap[dither[xphase]]
            [ds_source[R_FlatIndex(ds_xfrac, ds_yfrac)]]];
        ds_xfrac += ds_xstep;
        ds_yfrac += ds_ystep;

        if (++lowx == lowpixelwidth)
        {
            lowx = 0;
            xphase = (xphase + 1) & DITHERMASK;
        }
    }

    *dest = ds_sectorcolormap[ds_colormap[dither[xphase]]
        [ds_source[R_FlatIndex(ds_xfrac, ds_yfrac)]]];
}

void R_DrawLowResDitheredRadialSpan(void)
{
    int                 count = ds_x2 - ds_x1;
    byte                *dest = ylookup0[ds_y] + ds_x1;
    const int           yphase = (ds_y / lowpixelrows) & DITHERMASK;
    const int           x = ds_x1 + ditherxoffset;
    int                 lowx = x % lowpixelwidth;
    int                 xphase = (x / lowpixelwidth) & DITHERMASK;
    int                 lightindex;
    const lighttable_t  *colormap;
    const lighttable_t  *nextcolormap;
    const byte          *dither;
    int                 radialpixelstep;

    R_InitRadialLightDistance();

    lightindex = ds_z;
    colormap = ds_zlight[lightindex];
    nextcolormap = ds_zlight[MIN(lightindex + 1, MAXLIGHTZ - 1)];
    dither = ditherspan[yphase][R_GetRadialLightDitherLevel()];
    radialpixelstep = lowpixelwidth - lowx;

    while (--count)
    {
        *dest++ = ds_sectorcolormap[(dither[xphase] ? nextcolormap : colormap)
            [ds_source[R_FlatIndex(ds_xfrac, ds_yfrac)]]];
        ds_xfrac += ds_xstep;
        ds_yfrac += ds_ystep;

        if (++lowx == lowpixelwidth)
        {
            lowx = 0;
            xphase = (xphase + 1) & DITHERMASK;

            R_StepRadialLightDistance((float)radialpixelstep);
            R_UpdateRadialDitheredLightColormaps(&colormap, &nextcolormap, &lightindex);

            dither = ditherspan[yphase][R_GetRadialLightDitherLevel()];
            radialpixelstep = lowpixelwidth;
        }
    }

    *dest = ds_sectorcolormap[(dither[xphase] ? nextcolormap : colormap)
        [ds_source[R_FlatIndex(ds_xfrac, ds_yfrac)]]];
}

void R_DrawLowResDitheredSpanWithBrightmap(void)
{
    int                 count = ds_x2 - ds_x1;
    byte                *dest = ylookup0[ds_y] + ds_x1;
    byte                dot;
    const byte          *dither = ditherspan[(ds_y / lowpixelrows) & DITHERMASK][ds_z];
    const int           x = ds_x1 + ditherxoffset;
    int                 lowx = x % lowpixelwidth;
    int                 xphase = (x / lowpixelwidth) & DITHERMASK;
    const lighttable_t  *colormap[2][2] = { { ds_colormap[0], ds_colormap[1] },
                                            { fullcolormap,   fullcolormap   } };

    while (--count)
    {
        dot = ds_source[R_FlatIndex(ds_xfrac, ds_yfrac)];
        *dest++ = ds_sectorcolormap[colormap[ds_brightmap[dot]][dither[xphase]][dot]];
        ds_xfrac += ds_xstep;
        ds_yfrac += ds_ystep;

        if (++lowx == lowpixelwidth)
        {
            lowx = 0;
            xphase = (xphase + 1) & DITHERMASK;
        }
    }

    dot = ds_source[R_FlatIndex(ds_xfrac, ds_yfrac)];
    *dest = ds_sectorcolormap[colormap[ds_brightmap[dot]][dither[xphase]][dot]];
}

void R_DrawLowResDitheredRadialSpanWithBrightmap(void)
{
    int                 count = ds_x2 - ds_x1;
    byte                *dest = ylookup0[ds_y] + ds_x1;
    byte                dot;
    const int           yphase = (ds_y / lowpixelrows) & DITHERMASK;
    const int           x = ds_x1 + ditherxoffset;
    int                 lowx = x % lowpixelwidth;
    int                 xphase = (x / lowpixelwidth) & DITHERMASK;
    int                 lightindex;
    const lighttable_t  *colormap;
    const lighttable_t  *nextcolormap;
    const byte          *dither;
    int                 radialpixelstep;

    R_InitRadialLightDistance();

    lightindex = ds_z;
    colormap = ds_zlight[lightindex];
    nextcolormap = ds_zlight[MIN(lightindex + 1, MAXLIGHTZ - 1)];
    dither = ditherspan[yphase][R_GetRadialLightDitherLevel()];
    radialpixelstep = lowpixelwidth - lowx;

    while (--count)
    {
        dot = ds_source[R_FlatIndex(ds_xfrac, ds_yfrac)];
        *dest++ = ds_sectorcolormap[(ds_brightmap[dot] ? fullcolormap :
            (dither[xphase] ? nextcolormap : colormap))[dot]];
        ds_xfrac += ds_xstep;
        ds_yfrac += ds_ystep;

        if (++lowx == lowpixelwidth)
        {
            lowx = 0;
            xphase = (xphase + 1) & DITHERMASK;

            R_StepRadialLightDistance((float)radialpixelstep);
            R_UpdateRadialDitheredLightColormaps(&colormap, &nextcolormap, &lightindex);

            dither = ditherspan[yphase][R_GetRadialLightDitherLevel()];
            radialpixelstep = lowpixelwidth;
        }
    }

    dot = ds_source[R_FlatIndex(ds_xfrac, ds_yfrac)];
    *dest = ds_sectorcolormap[(ds_brightmap[dot] ? fullcolormap :
        (dither[xphase] ? nextcolormap : colormap))[dot]];
}

void R_DrawDitheredSpan(void)
{
    int         count = ds_x2 - ds_x1;
    byte        *dest = ylookup0[ds_y] + ds_x1;
    const byte  *dither = ditherspan[(ds_y + ditheryoffset) & DITHERMASK][ds_z];
    int         xphase = (ds_x1 + ditherxoffset) & DITHERMASK;

    if (ds_sectorcolormap == nocolormap)
    {
        while (count >= 5)
        {
            *dest++ = ds_colormap[dither[xphase]][ds_source[R_FlatIndex(ds_xfrac, ds_yfrac)]];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            *dest++ = ds_colormap[dither[(xphase + 1) & DITHERMASK]][ds_source[R_FlatIndex(ds_xfrac, ds_yfrac)]];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            *dest++ = ds_colormap[dither[(xphase + 2) & DITHERMASK]][ds_source[R_FlatIndex(ds_xfrac, ds_yfrac)]];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            *dest++ = ds_colormap[dither[(xphase + 3) & DITHERMASK]][ds_source[R_FlatIndex(ds_xfrac, ds_yfrac)]];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            count -= 4;
        }

        while (--count)
        {
            *dest++ = ds_colormap[dither[xphase]][ds_source[R_FlatIndex(ds_xfrac, ds_yfrac)]];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;
            xphase = (xphase + 1) & DITHERMASK;
        }

        *dest = ds_colormap[dither[xphase]][ds_source[R_FlatIndex(ds_xfrac, ds_yfrac)]];
    }
    else
    {
        while (count >= 5)
        {
            *dest++ = ds_sectorcolormap[ds_colormap[dither[xphase]]
                [ds_source[R_FlatIndex(ds_xfrac, ds_yfrac)]]];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            *dest++ = ds_sectorcolormap[ds_colormap[dither[(xphase + 1) & DITHERMASK]]
                [ds_source[R_FlatIndex(ds_xfrac, ds_yfrac)]]];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            *dest++ = ds_sectorcolormap[ds_colormap[dither[(xphase + 2) & DITHERMASK]]
                [ds_source[R_FlatIndex(ds_xfrac, ds_yfrac)]]];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            *dest++ = ds_sectorcolormap[ds_colormap[dither[(xphase + 3) & DITHERMASK]]
                [ds_source[R_FlatIndex(ds_xfrac, ds_yfrac)]]];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            count -= 4;
        }

        while (--count)
        {
            *dest++ = ds_sectorcolormap[ds_colormap[dither[xphase]]
                [ds_source[R_FlatIndex(ds_xfrac, ds_yfrac)]]];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;
            xphase = (xphase + 1) & DITHERMASK;
        }

        *dest = ds_sectorcolormap[ds_colormap[dither[xphase]]
            [ds_source[R_FlatIndex(ds_xfrac, ds_yfrac)]]];
    }
}

void R_DrawDitheredRadialSpan(void)
{
    int                 count = ds_x2 - ds_x1;
    byte                *dest = ylookup0[ds_y] + ds_x1;
    const int           yphase = (ds_y + ditheryoffset) & DITHERMASK;
    int                 xphase = (ds_x1 + ditherxoffset) & DITHERMASK;
    int                 lightindex;
    const lighttable_t  *colormap;
    const lighttable_t  *nextcolormap;
    const byte          *dither;

    R_InitRadialLightDistance();

    lightindex = ds_z;
    colormap = ds_zlight[lightindex];
    nextcolormap = ds_zlight[MIN(lightindex + 1, MAXLIGHTZ - 1)];
    dither = ditherspan[yphase][R_GetRadialLightDitherLevel()];

    if (ds_sectorcolormap == nocolormap)
    {
        while (count >= 5)
        {
            *dest++ = (dither[xphase] ? nextcolormap : colormap)[ds_source[R_FlatIndex(ds_xfrac, ds_yfrac)]];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            *dest++ = (dither[(xphase + 1) & DITHERMASK] ? nextcolormap : colormap)[ds_source[R_FlatIndex(ds_xfrac, ds_yfrac)]];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            *dest++ = (dither[(xphase + 2) & DITHERMASK] ? nextcolormap : colormap)[ds_source[R_FlatIndex(ds_xfrac, ds_yfrac)]];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            *dest++ = (dither[(xphase + 3) & DITHERMASK] ? nextcolormap : colormap)[ds_source[R_FlatIndex(ds_xfrac, ds_yfrac)]];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            count -= 4;
            R_StepRadialLightDistance(4.0f);
            R_UpdateRadialDitheredLightColormaps(&colormap, &nextcolormap, &lightindex);

            dither = ditherspan[yphase][R_GetRadialLightDitherLevel()];
        }

        while (--count)
        {
            *dest++ = (dither[xphase] ? nextcolormap : colormap)[ds_source[R_FlatIndex(ds_xfrac, ds_yfrac)]];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            xphase = (xphase + 1) & DITHERMASK;
        }

        *dest = (dither[xphase] ? nextcolormap : colormap)[ds_source[R_FlatIndex(ds_xfrac, ds_yfrac)]];
    }
    else
    {
        while (count >= 5)
        {
            *dest++ = ds_sectorcolormap[(dither[xphase] ? nextcolormap : colormap)
                [ds_source[R_FlatIndex(ds_xfrac, ds_yfrac)]]];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            *dest++ = ds_sectorcolormap[(dither[(xphase + 1) & DITHERMASK] ? nextcolormap : colormap)
                [ds_source[R_FlatIndex(ds_xfrac, ds_yfrac)]]];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            *dest++ = ds_sectorcolormap[(dither[(xphase + 2) & DITHERMASK] ? nextcolormap : colormap)
                [ds_source[R_FlatIndex(ds_xfrac, ds_yfrac)]]];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            *dest++ = ds_sectorcolormap[(dither[(xphase + 3) & DITHERMASK] ? nextcolormap : colormap)
                [ds_source[R_FlatIndex(ds_xfrac, ds_yfrac)]]];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            count -= 4;
            R_StepRadialLightDistance(4.0f);
            R_UpdateRadialDitheredLightColormaps(&colormap, &nextcolormap, &lightindex);

            dither = ditherspan[yphase][R_GetRadialLightDitherLevel()];
        }

        while (--count)
        {
            *dest++ = ds_sectorcolormap[(dither[xphase] ? nextcolormap : colormap)
                [ds_source[R_FlatIndex(ds_xfrac, ds_yfrac)]]];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            xphase = (xphase + 1) & DITHERMASK;
        }

        *dest = ds_sectorcolormap[(dither[xphase] ? nextcolormap : colormap)
            [ds_source[R_FlatIndex(ds_xfrac, ds_yfrac)]]];
    }
}

void R_DrawDitheredSpanWithBrightmap(void)
{
    int                 count = ds_x2 - ds_x1;
    byte                *dest = ylookup0[ds_y] + ds_x1;
    byte                dot;
    const byte          *dither = ditherspan[(ds_y + ditheryoffset) & DITHERMASK][ds_z];
    int                 xphase = (ds_x1 + ditherxoffset) & DITHERMASK;
    const lighttable_t  *colormap[2][2] = { { ds_colormap[0], ds_colormap[1] },
                                            { fullcolormap,   fullcolormap   } };

    if (ds_sectorcolormap == nocolormap)
    {
        while (count >= 5)
        {
            dot = ds_source[R_FlatIndex(ds_xfrac, ds_yfrac)];
            *dest++ = colormap[ds_brightmap[dot]][dither[xphase]][dot];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            dot = ds_source[R_FlatIndex(ds_xfrac, ds_yfrac)];
            *dest++ = colormap[ds_brightmap[dot]][dither[(xphase + 1) & DITHERMASK]][dot];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            dot = ds_source[R_FlatIndex(ds_xfrac, ds_yfrac)];
            *dest++ = colormap[ds_brightmap[dot]][dither[(xphase + 2) & DITHERMASK]][dot];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            dot = ds_source[R_FlatIndex(ds_xfrac, ds_yfrac)];
            *dest++ = colormap[ds_brightmap[dot]][dither[(xphase + 3) & DITHERMASK]][dot];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            count -= 4;
        }

        while (--count)
        {
            dot = ds_source[R_FlatIndex(ds_xfrac, ds_yfrac)];
            *dest++ = colormap[ds_brightmap[dot]][dither[xphase]][dot];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;
            xphase = (xphase + 1) & DITHERMASK;
        }

        dot = ds_source[R_FlatIndex(ds_xfrac, ds_yfrac)];
        *dest = colormap[ds_brightmap[dot]][dither[xphase]][dot];
    }
    else
    {
        while (count >= 5)
        {
            dot = ds_source[R_FlatIndex(ds_xfrac, ds_yfrac)];
            *dest++ = ds_sectorcolormap[colormap[ds_brightmap[dot]][dither[xphase]][dot]];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            dot = ds_source[R_FlatIndex(ds_xfrac, ds_yfrac)];
            *dest++ = ds_sectorcolormap[colormap[ds_brightmap[dot]][dither[(xphase + 1) & DITHERMASK]][dot]];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            dot = ds_source[R_FlatIndex(ds_xfrac, ds_yfrac)];
            *dest++ = ds_sectorcolormap[colormap[ds_brightmap[dot]][dither[(xphase + 2) & DITHERMASK]][dot]];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            dot = ds_source[R_FlatIndex(ds_xfrac, ds_yfrac)];
            *dest++ = ds_sectorcolormap[colormap[ds_brightmap[dot]][dither[(xphase + 3) & DITHERMASK]][dot]];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            count -= 4;
        }

        while (--count)
        {
            dot = ds_source[R_FlatIndex(ds_xfrac, ds_yfrac)];
            *dest++ = ds_sectorcolormap[colormap[ds_brightmap[dot]][dither[xphase]][dot]];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;
            xphase = (xphase + 1) & DITHERMASK;
        }

        dot = ds_source[R_FlatIndex(ds_xfrac, ds_yfrac)];
        *dest = ds_sectorcolormap[colormap[ds_brightmap[dot]][dither[xphase]][dot]];
    }
}

void R_DrawDitheredRadialSpanWithBrightmap(void)
{
    int                 count = ds_x2 - ds_x1;
    byte                *dest = ylookup0[ds_y] + ds_x1;
    byte                dot;
    const int           yphase = (ds_y + ditheryoffset) & DITHERMASK;
    int                 xphase = (ds_x1 + ditherxoffset) & DITHERMASK;
    int                 lightindex;
    const lighttable_t  *colormap;
    const lighttable_t  *nextcolormap;
    const byte          *dither;

    R_InitRadialLightDistance();

    lightindex = ds_z;
    colormap = ds_zlight[lightindex];
    nextcolormap = ds_zlight[MIN(lightindex + 1, MAXLIGHTZ - 1)];
    dither = ditherspan[yphase][R_GetRadialLightDitherLevel()];

    if (ds_sectorcolormap == nocolormap)
    {
        while (count >= 5)
        {
            dot = ds_source[R_FlatIndex(ds_xfrac, ds_yfrac)];
            *dest++ = (ds_brightmap[dot] ? fullcolormap : (dither[xphase] ? nextcolormap : colormap))[dot];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            dot = ds_source[R_FlatIndex(ds_xfrac, ds_yfrac)];
            *dest++ = (ds_brightmap[dot] ? fullcolormap : (dither[(xphase + 1) & DITHERMASK] ? nextcolormap : colormap))[dot];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            dot = ds_source[R_FlatIndex(ds_xfrac, ds_yfrac)];
            *dest++ = (ds_brightmap[dot] ? fullcolormap : (dither[(xphase + 2) & DITHERMASK] ? nextcolormap : colormap))[dot];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            dot = ds_source[R_FlatIndex(ds_xfrac, ds_yfrac)];
            *dest++ = (ds_brightmap[dot] ? fullcolormap : (dither[(xphase + 3) & DITHERMASK] ? nextcolormap : colormap))[dot];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            count -= 4;
            R_StepRadialLightDistance(4.0f);
            R_UpdateRadialDitheredLightColormaps(&colormap, &nextcolormap, &lightindex);

            dither = ditherspan[yphase][R_GetRadialLightDitherLevel()];
        }

        while (--count)
        {
            dot = ds_source[R_FlatIndex(ds_xfrac, ds_yfrac)];
            *dest++ = (ds_brightmap[dot] ? fullcolormap : (dither[xphase] ? nextcolormap : colormap))[dot];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            xphase = (xphase + 1) & DITHERMASK;
        }

        dot = ds_source[R_FlatIndex(ds_xfrac, ds_yfrac)];
        *dest = (ds_brightmap[dot] ? fullcolormap : (dither[xphase] ? nextcolormap : colormap))[dot];
    }
    else
    {
        while (count >= 5)
        {
            dot = ds_source[R_FlatIndex(ds_xfrac, ds_yfrac)];
            *dest++ = ds_sectorcolormap[(ds_brightmap[dot] ? fullcolormap :
                (dither[xphase] ? nextcolormap : colormap))[dot]];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            dot = ds_source[R_FlatIndex(ds_xfrac, ds_yfrac)];
            *dest++ = ds_sectorcolormap[(ds_brightmap[dot] ? fullcolormap :
                (dither[(xphase + 1) & DITHERMASK] ? nextcolormap : colormap))[dot]];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            dot = ds_source[R_FlatIndex(ds_xfrac, ds_yfrac)];
            *dest++ = ds_sectorcolormap[(ds_brightmap[dot] ? fullcolormap :
                (dither[(xphase + 2) & DITHERMASK] ? nextcolormap : colormap))[dot]];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            dot = ds_source[R_FlatIndex(ds_xfrac, ds_yfrac)];
            *dest++ = ds_sectorcolormap[(ds_brightmap[dot] ? fullcolormap :
                (dither[(xphase + 3) & DITHERMASK] ? nextcolormap : colormap))[dot]];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            count -= 4;
            R_StepRadialLightDistance(4.0f);
            R_UpdateRadialDitheredLightColormaps(&colormap, &nextcolormap, &lightindex);

            dither = ditherspan[yphase][R_GetRadialLightDitherLevel()];
        }

        while (--count)
        {
            dot = ds_source[R_FlatIndex(ds_xfrac, ds_yfrac)];
            *dest++ = ds_sectorcolormap[(ds_brightmap[dot] ? fullcolormap :
                (dither[xphase] ? nextcolormap : colormap))[dot]];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            xphase = (xphase + 1) & DITHERMASK;
        }

        dot = ds_source[R_FlatIndex(ds_xfrac, ds_yfrac)];
        *dest = ds_sectorcolormap[(ds_brightmap[dot] ? fullcolormap :
            (dither[xphase] ? nextcolormap : colormap))[dot]];
    }
}

void R_DrawSpan64(void)
{
    int                 count = ds_x2 - ds_x1;
    byte                *dest = ylookup0[ds_y] + ds_x1;
    const lighttable_t  *colormap = ds_colormap[0];

    if (ds_sectorcolormap == nocolormap)
    {
        while (count >= 5)
        {
            *dest++ = colormap[ds_source[R_FlatIndex64(ds_xfrac, ds_yfrac)]];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            *dest++ = colormap[ds_source[R_FlatIndex64(ds_xfrac, ds_yfrac)]];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            *dest++ = colormap[ds_source[R_FlatIndex64(ds_xfrac, ds_yfrac)]];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            *dest++ = colormap[ds_source[R_FlatIndex64(ds_xfrac, ds_yfrac)]];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            count -= 4;
        }

        while (--count)
        {
            *dest++ = colormap[ds_source[R_FlatIndex64(ds_xfrac, ds_yfrac)]];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;
        }

        *dest = colormap[ds_source[R_FlatIndex64(ds_xfrac, ds_yfrac)]];
    }
    else
    {
        while (count >= 5)
        {
            *dest++ = ds_sectorcolormap[colormap[ds_source[R_FlatIndex64(ds_xfrac, ds_yfrac)]]];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            *dest++ = ds_sectorcolormap[colormap[ds_source[R_FlatIndex64(ds_xfrac, ds_yfrac)]]];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            *dest++ = ds_sectorcolormap[colormap[ds_source[R_FlatIndex64(ds_xfrac, ds_yfrac)]]];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            *dest++ = ds_sectorcolormap[colormap[ds_source[R_FlatIndex64(ds_xfrac, ds_yfrac)]]];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            count -= 4;
        }

        while (--count)
        {
            *dest++ = ds_sectorcolormap[colormap[ds_source[R_FlatIndex64(ds_xfrac, ds_yfrac)]]];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;
        }

        *dest = ds_sectorcolormap[colormap[ds_source[R_FlatIndex64(ds_xfrac, ds_yfrac)]]];
    }
}

void R_DrawRadialSpan64(void)
{
    int                 count = ds_x2 - ds_x1;
    byte                *dest = ylookup0[ds_y] + ds_x1;
    int                 lightindex;
    const lighttable_t  *colormap;

    R_InitRadialLightDistance();

    lightindex = ds_z;
    colormap = ds_zlight[lightindex];

    if (ds_sectorcolormap == nocolormap)
    {
        while (count >= 5)
        {
            *dest++ = colormap[ds_source[R_FlatIndex64(ds_xfrac, ds_yfrac)]];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            *dest++ = colormap[ds_source[R_FlatIndex64(ds_xfrac, ds_yfrac)]];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            *dest++ = colormap[ds_source[R_FlatIndex64(ds_xfrac, ds_yfrac)]];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            *dest++ = colormap[ds_source[R_FlatIndex64(ds_xfrac, ds_yfrac)]];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            count -= 4;
            R_StepRadialLightDistance(4.0f);
            R_UpdateRadialLightColormap(&colormap, &lightindex);
        }

        while (--count)
        {
            *dest++ = colormap[ds_source[R_FlatIndex64(ds_xfrac, ds_yfrac)]];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;
        }

        *dest = colormap[ds_source[R_FlatIndex64(ds_xfrac, ds_yfrac)]];
    }
    else
    {
        while (count >= 5)
        {
            *dest++ = ds_sectorcolormap[colormap[ds_source[R_FlatIndex64(ds_xfrac, ds_yfrac)]]];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            *dest++ = ds_sectorcolormap[colormap[ds_source[R_FlatIndex64(ds_xfrac, ds_yfrac)]]];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            *dest++ = ds_sectorcolormap[colormap[ds_source[R_FlatIndex64(ds_xfrac, ds_yfrac)]]];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            *dest++ = ds_sectorcolormap[colormap[ds_source[R_FlatIndex64(ds_xfrac, ds_yfrac)]]];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            count -= 4;
            R_StepRadialLightDistance(4.0f);
            R_UpdateRadialLightColormap(&colormap, &lightindex);
        }

        while (--count)
        {
            *dest++ = ds_sectorcolormap[colormap[ds_source[R_FlatIndex64(ds_xfrac, ds_yfrac)]]];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;
        }

        *dest = ds_sectorcolormap[colormap[ds_source[R_FlatIndex64(ds_xfrac, ds_yfrac)]]];
    }
}

void R_DrawSpanWithBrightmap64(void)
{
    int                 count = ds_x2 - ds_x1;
    byte                *dest = ylookup0[ds_y] + ds_x1;
    const lighttable_t  *colormap[2] = { ds_colormap[0], fullcolormap };
    byte                dot;

    if (ds_sectorcolormap == nocolormap)
    {
        while (count >= 5)
        {
            dot = ds_source[R_FlatIndex64(ds_xfrac, ds_yfrac)];
            *dest++ = colormap[ds_brightmap[dot]][dot];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            dot = ds_source[R_FlatIndex64(ds_xfrac, ds_yfrac)];
            *dest++ = colormap[ds_brightmap[dot]][dot];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            dot = ds_source[R_FlatIndex64(ds_xfrac, ds_yfrac)];
            *dest++ = colormap[ds_brightmap[dot]][dot];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            dot = ds_source[R_FlatIndex64(ds_xfrac, ds_yfrac)];
            *dest++ = colormap[ds_brightmap[dot]][dot];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            count -= 4;
        }

        while (--count)
        {
            dot = ds_source[R_FlatIndex64(ds_xfrac, ds_yfrac)];
            *dest++ = colormap[ds_brightmap[dot]][dot];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;
        }

        dot = ds_source[R_FlatIndex64(ds_xfrac, ds_yfrac)];
        *dest = colormap[ds_brightmap[dot]][dot];
    }
    else
    {
        while (count >= 5)
        {
            dot = ds_source[R_FlatIndex64(ds_xfrac, ds_yfrac)];
            *dest++ = ds_sectorcolormap[colormap[ds_brightmap[dot]][dot]];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            dot = ds_source[R_FlatIndex64(ds_xfrac, ds_yfrac)];
            *dest++ = ds_sectorcolormap[colormap[ds_brightmap[dot]][dot]];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            dot = ds_source[R_FlatIndex64(ds_xfrac, ds_yfrac)];
            *dest++ = ds_sectorcolormap[colormap[ds_brightmap[dot]][dot]];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            dot = ds_source[R_FlatIndex64(ds_xfrac, ds_yfrac)];
            *dest++ = ds_sectorcolormap[colormap[ds_brightmap[dot]][dot]];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            count -= 4;
        }

        while (--count)
        {
            dot = ds_source[R_FlatIndex64(ds_xfrac, ds_yfrac)];
            *dest++ = ds_sectorcolormap[colormap[ds_brightmap[dot]][dot]];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;
        }

        dot = ds_source[R_FlatIndex64(ds_xfrac, ds_yfrac)];
        *dest = ds_sectorcolormap[colormap[ds_brightmap[dot]][dot]];
    }
}

void R_DrawRadialSpanWithBrightmap64(void)
{
    int                 count = ds_x2 - ds_x1;
    byte                *dest = ylookup0[ds_y] + ds_x1;
    byte                dot;
    int                 lightindex;
    const lighttable_t  *colormap;

    R_InitRadialLightDistance();

    lightindex = ds_z;
    colormap = ds_zlight[lightindex];

    if (ds_sectorcolormap == nocolormap)
    {
        while (count >= 5)
        {
            dot = ds_source[R_FlatIndex64(ds_xfrac, ds_yfrac)];
            *dest++ = (ds_brightmap[dot] ? fullcolormap : colormap)[dot];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            dot = ds_source[R_FlatIndex64(ds_xfrac, ds_yfrac)];
            *dest++ = (ds_brightmap[dot] ? fullcolormap : colormap)[dot];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            dot = ds_source[R_FlatIndex64(ds_xfrac, ds_yfrac)];
            *dest++ = (ds_brightmap[dot] ? fullcolormap : colormap)[dot];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            dot = ds_source[R_FlatIndex64(ds_xfrac, ds_yfrac)];
            *dest++ = (ds_brightmap[dot] ? fullcolormap : colormap)[dot];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            count -= 4;
            R_StepRadialLightDistance(4.0f);
            R_UpdateRadialLightColormap(&colormap, &lightindex);
        }

        while (--count)
        {
            dot = ds_source[R_FlatIndex64(ds_xfrac, ds_yfrac)];
            *dest++ = (ds_brightmap[dot] ? fullcolormap : colormap)[dot];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;
        }

        dot = ds_source[R_FlatIndex64(ds_xfrac, ds_yfrac)];
        *dest = (ds_brightmap[dot] ? fullcolormap : colormap)[dot];
    }
    else
    {
        while (count >= 5)
        {
            dot = ds_source[R_FlatIndex64(ds_xfrac, ds_yfrac)];
            *dest++ = ds_sectorcolormap[(ds_brightmap[dot] ? fullcolormap : colormap)[dot]];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            dot = ds_source[R_FlatIndex64(ds_xfrac, ds_yfrac)];
            *dest++ = ds_sectorcolormap[(ds_brightmap[dot] ? fullcolormap : colormap)[dot]];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            dot = ds_source[R_FlatIndex64(ds_xfrac, ds_yfrac)];
            *dest++ = ds_sectorcolormap[(ds_brightmap[dot] ? fullcolormap : colormap)[dot]];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            dot = ds_source[R_FlatIndex64(ds_xfrac, ds_yfrac)];
            *dest++ = ds_sectorcolormap[(ds_brightmap[dot] ? fullcolormap : colormap)[dot]];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            count -= 4;
            R_StepRadialLightDistance(4.0f);
            R_UpdateRadialLightColormap(&colormap, &lightindex);
        }

        while (--count)
        {
            dot = ds_source[R_FlatIndex64(ds_xfrac, ds_yfrac)];
            *dest++ = ds_sectorcolormap[(ds_brightmap[dot] ? fullcolormap : colormap)[dot]];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;
        }

        dot = ds_source[R_FlatIndex64(ds_xfrac, ds_yfrac)];
        *dest = ds_sectorcolormap[(ds_brightmap[dot] ? fullcolormap : colormap)[dot]];
    }
}

void R_DrawLowResDitheredSpan64(void)
{
    int         count = ds_x2 - ds_x1;
    byte        *dest = ylookup0[ds_y] + ds_x1;
    const byte  *dither = ditherspan[(ds_y / lowpixelrows) & DITHERMASK][ds_z];
    const int   x = ds_x1 + ditherxoffset;
    int         lowx = x % lowpixelwidth;
    int         xphase = (x / lowpixelwidth) & DITHERMASK;

    while (--count)
    {
        *dest++ = ds_sectorcolormap[ds_colormap[dither[xphase]]
            [ds_source[R_FlatIndex64(ds_xfrac, ds_yfrac)]]];
        ds_xfrac += ds_xstep;
        ds_yfrac += ds_ystep;

        if (++lowx == lowpixelwidth)
        {
            lowx = 0;
            xphase = (xphase + 1) & DITHERMASK;
        }
    }

    *dest = ds_sectorcolormap[ds_colormap[dither[xphase]]
        [ds_source[R_FlatIndex64(ds_xfrac, ds_yfrac)]]];
}

void R_DrawLowResDitheredRadialSpan64(void)
{
    int                 count = ds_x2 - ds_x1;
    byte                *dest = ylookup0[ds_y] + ds_x1;
    const int           yphase = (ds_y / lowpixelrows) & DITHERMASK;
    const int           x = ds_x1 + ditherxoffset;
    int                 lowx = x % lowpixelwidth;
    int                 xphase = (x / lowpixelwidth) & DITHERMASK;
    int                 lightindex;
    const lighttable_t  *colormap;
    const lighttable_t  *nextcolormap;
    const byte          *dither;
    int                 radialpixelstep;

    R_InitRadialLightDistance();

    lightindex = ds_z;
    colormap = ds_zlight[lightindex];
    nextcolormap = ds_zlight[MIN(lightindex + 1, MAXLIGHTZ - 1)];
    dither = ditherspan[yphase][R_GetRadialLightDitherLevel()];
    radialpixelstep = lowpixelwidth - lowx;

    while (--count)
    {
        *dest++ = ds_sectorcolormap[(dither[xphase] ? nextcolormap : colormap)
            [ds_source[R_FlatIndex64(ds_xfrac, ds_yfrac)]]];
        ds_xfrac += ds_xstep;
        ds_yfrac += ds_ystep;

        if (++lowx == lowpixelwidth)
        {
            lowx = 0;
            xphase = (xphase + 1) & DITHERMASK;

            R_StepRadialLightDistance((float)radialpixelstep);
            R_UpdateRadialDitheredLightColormaps(&colormap, &nextcolormap, &lightindex);

            dither = ditherspan[yphase][R_GetRadialLightDitherLevel()];
            radialpixelstep = lowpixelwidth;
        }
    }

    *dest = ds_sectorcolormap[(dither[xphase] ? nextcolormap : colormap)
        [ds_source[R_FlatIndex64(ds_xfrac, ds_yfrac)]]];
}

void R_DrawLowResDitheredSpanWithBrightmap64(void)
{
    int                 count = ds_x2 - ds_x1;
    byte                *dest = ylookup0[ds_y] + ds_x1;
    byte                dot;
    const byte          *dither = ditherspan[(ds_y / lowpixelrows) & DITHERMASK][ds_z];
    const int           x = ds_x1 + ditherxoffset;
    int                 lowx = x % lowpixelwidth;
    int                 xphase = (x / lowpixelwidth) & DITHERMASK;
    const lighttable_t  *colormap[2][2] = { { ds_colormap[0], ds_colormap[1] },
                                            { fullcolormap,   fullcolormap   } };

    while (--count)
    {
        dot = ds_source[R_FlatIndex64(ds_xfrac, ds_yfrac)];
        *dest++ = ds_sectorcolormap[colormap[ds_brightmap[dot]][dither[xphase]][dot]];
        ds_xfrac += ds_xstep;
        ds_yfrac += ds_ystep;

        if (++lowx == lowpixelwidth)
        {
            lowx = 0;
            xphase = (xphase + 1) & DITHERMASK;
        }
    }

    dot = ds_source[R_FlatIndex64(ds_xfrac, ds_yfrac)];
    *dest = ds_sectorcolormap[colormap[ds_brightmap[dot]][dither[xphase]][dot]];
}

void R_DrawLowResDitheredRadialSpanWithBrightmap64(void)
{
    int                 count = ds_x2 - ds_x1;
    byte                *dest = ylookup0[ds_y] + ds_x1;
    byte                dot;
    const int           yphase = (ds_y / lowpixelrows) & DITHERMASK;
    const int           x = ds_x1 + ditherxoffset;
    int                 lowx = x % lowpixelwidth;
    int                 xphase = (x / lowpixelwidth) & DITHERMASK;
    int                 lightindex;
    const lighttable_t  *colormap;
    const lighttable_t  *nextcolormap;
    const byte          *dither;
    int                 radialpixelstep;

    R_InitRadialLightDistance();

    lightindex = ds_z;
    colormap = ds_zlight[lightindex];
    nextcolormap = ds_zlight[MIN(lightindex + 1, MAXLIGHTZ - 1)];
    dither = ditherspan[yphase][R_GetRadialLightDitherLevel()];
    radialpixelstep = lowpixelwidth - lowx;

    while (--count)
    {
        dot = ds_source[R_FlatIndex64(ds_xfrac, ds_yfrac)];
        *dest++ = ds_sectorcolormap[(ds_brightmap[dot] ? fullcolormap :
            (dither[xphase] ? nextcolormap : colormap))[dot]];
        ds_xfrac += ds_xstep;
        ds_yfrac += ds_ystep;

        if (++lowx == lowpixelwidth)
        {
            lowx = 0;
            xphase = (xphase + 1) & DITHERMASK;

            R_StepRadialLightDistance((float)radialpixelstep);
            R_UpdateRadialDitheredLightColormaps(&colormap, &nextcolormap, &lightindex);

            dither = ditherspan[yphase][R_GetRadialLightDitherLevel()];
            radialpixelstep = lowpixelwidth;
        }
    }

    dot = ds_source[R_FlatIndex64(ds_xfrac, ds_yfrac)];
    *dest = ds_sectorcolormap[(ds_brightmap[dot] ? fullcolormap :
        (dither[xphase] ? nextcolormap : colormap))[dot]];
}

void R_DrawDitheredSpan64(void)
{
    int         count = ds_x2 - ds_x1;
    byte        *dest = ylookup0[ds_y] + ds_x1;
    const byte  *dither = ditherspan[(ds_y + ditheryoffset) & DITHERMASK][ds_z];
    int         xphase = (ds_x1 + ditherxoffset) & DITHERMASK;

    while (count >= 5)
    {
        *dest++ = ds_sectorcolormap[ds_colormap[dither[xphase]]
            [ds_source[R_FlatIndex64(ds_xfrac, ds_yfrac)]]];
        ds_xfrac += ds_xstep;
        ds_yfrac += ds_ystep;

        *dest++ = ds_sectorcolormap[ds_colormap[dither[(xphase + 1) & DITHERMASK]]
            [ds_source[R_FlatIndex64(ds_xfrac, ds_yfrac)]]];
        ds_xfrac += ds_xstep;
        ds_yfrac += ds_ystep;

        *dest++ = ds_sectorcolormap[ds_colormap[dither[(xphase + 2) & DITHERMASK]]
            [ds_source[R_FlatIndex64(ds_xfrac, ds_yfrac)]]];
        ds_xfrac += ds_xstep;
        ds_yfrac += ds_ystep;

        *dest++ = ds_sectorcolormap[ds_colormap[dither[(xphase + 3) & DITHERMASK]]
            [ds_source[R_FlatIndex64(ds_xfrac, ds_yfrac)]]];
        ds_xfrac += ds_xstep;
        ds_yfrac += ds_ystep;

        count -= 4;
    }

    while (--count)
    {
        *dest++ = ds_sectorcolormap[ds_colormap[dither[xphase]]
            [ds_source[R_FlatIndex64(ds_xfrac, ds_yfrac)]]];
        ds_xfrac += ds_xstep;
        ds_yfrac += ds_ystep;
        xphase = (xphase + 1) & DITHERMASK;
    }

    *dest = ds_sectorcolormap[ds_colormap[dither[xphase]]
        [ds_source[R_FlatIndex64(ds_xfrac, ds_yfrac)]]];
}

void R_DrawDitheredRadialSpan64(void)
{
    int                 count = ds_x2 - ds_x1;
    byte                *dest = ylookup0[ds_y] + ds_x1;
    const int           yphase = (ds_y + ditheryoffset) & DITHERMASK;
    int                 xphase = (ds_x1 + ditherxoffset) & DITHERMASK;
    int                 lightindex;
    const lighttable_t  *colormap;
    const lighttable_t  *nextcolormap;
    const byte          *dither;

    R_InitRadialLightDistance();

    lightindex = ds_z;
    colormap = ds_zlight[lightindex];
    nextcolormap = ds_zlight[MIN(lightindex + 1, MAXLIGHTZ - 1)];
    dither = ditherspan[yphase][R_GetRadialLightDitherLevel()];

    if (ds_sectorcolormap == nocolormap)
    {
        while (count >= 5)
        {
            *dest++ = (dither[xphase] ? nextcolormap : colormap)[ds_source[R_FlatIndex64(ds_xfrac, ds_yfrac)]];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            *dest++ = (dither[(xphase + 1) & DITHERMASK] ? nextcolormap : colormap)[ds_source[R_FlatIndex64(ds_xfrac, ds_yfrac)]];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            *dest++ = (dither[(xphase + 2) & DITHERMASK] ? nextcolormap : colormap)[ds_source[R_FlatIndex64(ds_xfrac, ds_yfrac)]];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            *dest++ = (dither[(xphase + 3) & DITHERMASK] ? nextcolormap : colormap)[ds_source[R_FlatIndex64(ds_xfrac, ds_yfrac)]];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            count -= 4;

            R_StepRadialLightDistance(4.0f);
            R_UpdateRadialDitheredLightColormaps(&colormap, &nextcolormap, &lightindex);
            dither = ditherspan[yphase][R_GetRadialLightDitherLevel()];
        }

        while (--count)
        {
            *dest++ = (dither[xphase] ? nextcolormap : colormap)[ds_source[R_FlatIndex64(ds_xfrac, ds_yfrac)]];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            xphase = (xphase + 1) & DITHERMASK;
        }

        *dest = (dither[xphase] ? nextcolormap : colormap)[ds_source[R_FlatIndex64(ds_xfrac, ds_yfrac)]];
    }
    else
    {
        while (count >= 5)
        {
            *dest++ = ds_sectorcolormap[(dither[xphase] ? nextcolormap : colormap)
                [ds_source[R_FlatIndex64(ds_xfrac, ds_yfrac)]]];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            *dest++ = ds_sectorcolormap[(dither[(xphase + 1) & DITHERMASK] ? nextcolormap : colormap)
                [ds_source[R_FlatIndex64(ds_xfrac, ds_yfrac)]]];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            *dest++ = ds_sectorcolormap[(dither[(xphase + 2) & DITHERMASK] ? nextcolormap : colormap)
                [ds_source[R_FlatIndex64(ds_xfrac, ds_yfrac)]]];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            *dest++ = ds_sectorcolormap[(dither[(xphase + 3) & DITHERMASK] ? nextcolormap : colormap)
                [ds_source[R_FlatIndex64(ds_xfrac, ds_yfrac)]]];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            count -= 4;

            R_StepRadialLightDistance(4.0f);
            R_UpdateRadialDitheredLightColormaps(&colormap, &nextcolormap, &lightindex);
            dither = ditherspan[yphase][R_GetRadialLightDitherLevel()];
        }

        while (--count)
        {
            *dest++ = ds_sectorcolormap[(dither[xphase] ? nextcolormap : colormap)
                [ds_source[R_FlatIndex64(ds_xfrac, ds_yfrac)]]];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;
            xphase = (xphase + 1) & DITHERMASK;
        }

        *dest = ds_sectorcolormap[(dither[xphase] ? nextcolormap : colormap)
            [ds_source[R_FlatIndex64(ds_xfrac, ds_yfrac)]]];
    }
}

void R_DrawDitheredSpanWithBrightmap64(void)
{
    int                 count = ds_x2 - ds_x1;
    byte                *dest = ylookup0[ds_y] + ds_x1;
    byte                dot;
    const byte          *dither = ditherspan[(ds_y + ditheryoffset) & DITHERMASK][ds_z];
    int                 xphase = (ds_x1 + ditherxoffset) & DITHERMASK;
    const lighttable_t  *colormap[2][2] = { { ds_colormap[0], ds_colormap[1] },
                                            { fullcolormap,   fullcolormap   } };

    if (ds_sectorcolormap == nocolormap)
    {
        while (count >= 5)
        {
            dot = ds_source[R_FlatIndex64(ds_xfrac, ds_yfrac)];
            *dest++ = colormap[ds_brightmap[dot]][dither[xphase]][dot];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            dot = ds_source[R_FlatIndex64(ds_xfrac, ds_yfrac)];
            *dest++ = colormap[ds_brightmap[dot]][dither[(xphase + 1) & DITHERMASK]][dot];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            dot = ds_source[R_FlatIndex64(ds_xfrac, ds_yfrac)];
            *dest++ = colormap[ds_brightmap[dot]][dither[(xphase + 2) & DITHERMASK]][dot];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            dot = ds_source[R_FlatIndex64(ds_xfrac, ds_yfrac)];
            *dest++ = colormap[ds_brightmap[dot]][dither[(xphase + 3) & DITHERMASK]][dot];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            count -= 4;
        }

        while (--count)
        {
            dot = ds_source[R_FlatIndex64(ds_xfrac, ds_yfrac)];
            *dest++ = colormap[ds_brightmap[dot]][dither[xphase]][dot];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;
            xphase = (xphase + 1) & DITHERMASK;
        }

        dot = ds_source[R_FlatIndex64(ds_xfrac, ds_yfrac)];
        *dest = colormap[ds_brightmap[dot]][dither[xphase]][dot];
    }
    else
    {
        while (count >= 5)
        {
            dot = ds_source[R_FlatIndex64(ds_xfrac, ds_yfrac)];
            *dest++ = ds_sectorcolormap[colormap[ds_brightmap[dot]][dither[xphase]][dot]];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            dot = ds_source[R_FlatIndex64(ds_xfrac, ds_yfrac)];
            *dest++ = ds_sectorcolormap[colormap[ds_brightmap[dot]][dither[(xphase + 1) & DITHERMASK]][dot]];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            dot = ds_source[R_FlatIndex64(ds_xfrac, ds_yfrac)];
            *dest++ = ds_sectorcolormap[colormap[ds_brightmap[dot]][dither[(xphase + 2) & DITHERMASK]][dot]];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            dot = ds_source[R_FlatIndex64(ds_xfrac, ds_yfrac)];
            *dest++ = ds_sectorcolormap[colormap[ds_brightmap[dot]][dither[(xphase + 3) & DITHERMASK]][dot]];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            count -= 4;
        }

        while (--count)
        {
            dot = ds_source[R_FlatIndex64(ds_xfrac, ds_yfrac)];
            *dest++ = ds_sectorcolormap[colormap[ds_brightmap[dot]][dither[xphase]][dot]];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;
            xphase = (xphase + 1) & DITHERMASK;
        }

        dot = ds_source[R_FlatIndex64(ds_xfrac, ds_yfrac)];
        *dest = ds_sectorcolormap[colormap[ds_brightmap[dot]][dither[xphase]][dot]];
    }
}

void R_DrawDitheredRadialSpanWithBrightmap64(void)
{
    int                 count = ds_x2 - ds_x1;
    byte                *dest = ylookup0[ds_y] + ds_x1;
    byte                dot;
    const int           yphase = (ds_y + ditheryoffset) & DITHERMASK;
    int                 xphase = (ds_x1 + ditherxoffset) & DITHERMASK;
    int                 lightindex;
    const lighttable_t  *colormap;
    const lighttable_t  *nextcolormap;
    const byte          *dither;

    R_InitRadialLightDistance();

    lightindex = ds_z;
    colormap = ds_zlight[lightindex];
    nextcolormap = ds_zlight[MIN(lightindex + 1, MAXLIGHTZ - 1)];
    dither = ditherspan[yphase][R_GetRadialLightDitherLevel()];

    if (ds_sectorcolormap == nocolormap)
    {
        while (count >= 5)
        {
            dot = ds_source[R_FlatIndex64(ds_xfrac, ds_yfrac)];
            *dest++ = (ds_brightmap[dot] ? fullcolormap : (dither[xphase] ? nextcolormap : colormap))[dot];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            dot = ds_source[R_FlatIndex64(ds_xfrac, ds_yfrac)];
            *dest++ = (ds_brightmap[dot] ? fullcolormap : (dither[(xphase + 1) & DITHERMASK] ? nextcolormap : colormap))[dot];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            dot = ds_source[R_FlatIndex64(ds_xfrac, ds_yfrac)];
            *dest++ = (ds_brightmap[dot] ? fullcolormap : (dither[(xphase + 2) & DITHERMASK] ? nextcolormap : colormap))[dot];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            dot = ds_source[R_FlatIndex64(ds_xfrac, ds_yfrac)];
            *dest++ = (ds_brightmap[dot] ? fullcolormap : (dither[(xphase + 3) & DITHERMASK] ? nextcolormap : colormap))[dot];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            count -= 4;
            R_StepRadialLightDistance(4.0f);
            R_UpdateRadialDitheredLightColormaps(&colormap, &nextcolormap, &lightindex);

            dither = ditherspan[yphase][R_GetRadialLightDitherLevel()];
        }

        while (--count)
        {
            dot = ds_source[R_FlatIndex64(ds_xfrac, ds_yfrac)];
            *dest++ = (ds_brightmap[dot] ? fullcolormap : (dither[xphase] ? nextcolormap : colormap))[dot];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            xphase = (xphase + 1) & DITHERMASK;
        }

        dot = ds_source[R_FlatIndex64(ds_xfrac, ds_yfrac)];
        *dest = (ds_brightmap[dot] ? fullcolormap : (dither[xphase] ? nextcolormap : colormap))[dot];
    }
    else
    {
        while (count >= 5)
        {
            dot = ds_source[R_FlatIndex64(ds_xfrac, ds_yfrac)];
            *dest++ = ds_sectorcolormap[(ds_brightmap[dot] ? fullcolormap :
                (dither[xphase] ? nextcolormap : colormap))[dot]];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            dot = ds_source[R_FlatIndex64(ds_xfrac, ds_yfrac)];
            *dest++ = ds_sectorcolormap[(ds_brightmap[dot] ? fullcolormap :
                (dither[(xphase + 1) & DITHERMASK] ? nextcolormap : colormap))[dot]];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            dot = ds_source[R_FlatIndex64(ds_xfrac, ds_yfrac)];
            *dest++ = ds_sectorcolormap[(ds_brightmap[dot] ? fullcolormap :
                (dither[(xphase + 2) & DITHERMASK] ? nextcolormap : colormap))[dot]];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            dot = ds_source[R_FlatIndex64(ds_xfrac, ds_yfrac)];
            *dest++ = ds_sectorcolormap[(ds_brightmap[dot] ? fullcolormap :
                (dither[(xphase + 3) & DITHERMASK] ? nextcolormap : colormap))[dot]];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            count -= 4;
            R_StepRadialLightDistance(4.0f);
            R_UpdateRadialDitheredLightColormaps(&colormap, &nextcolormap, &lightindex);

            dither = ditherspan[yphase][R_GetRadialLightDitherLevel()];
        }

        while (--count)
        {
            dot = ds_source[R_FlatIndex64(ds_xfrac, ds_yfrac)];
            *dest++ = ds_sectorcolormap[(ds_brightmap[dot] ? fullcolormap :
                (dither[xphase] ? nextcolormap : colormap))[dot]];
            ds_xfrac += ds_xstep;
            ds_yfrac += ds_ystep;

            xphase = (xphase + 1) & DITHERMASK;
        }

        dot = ds_source[R_FlatIndex64(ds_xfrac, ds_yfrac)];
        *dest = ds_sectorcolormap[(ds_brightmap[dot] ? fullcolormap :
            (dither[xphase] ? nextcolormap : colormap))[dot]];
    }
}

void R_DrawSolidColorSpan(void)
{
    int         count = ds_x2 - ds_x1;
    byte        *dest = ylookup0[ds_y] + ds_x1;
    const byte  color = ds_sectorcolormap[ds_colormap[0][NOTEXTURECOLOR]];

    while (--count)
        *dest++ = color;

    *dest = color;
}

void R_DrawRadialSolidColorSpan(void)
{
    int                 count = ds_x2 - ds_x1;
    byte                *dest = ylookup0[ds_y] + ds_x1;
    int                 radialpixelcount = 4;
    int                 lightindex;
    const lighttable_t  *colormap;

    R_InitRadialLightDistance();

    lightindex = ds_z;
    colormap = ds_zlight[lightindex];

    while (--count)
    {
        *dest++ = ds_sectorcolormap[colormap[NOTEXTURECOLOR]];

        if (!--radialpixelcount)
        {
            R_StepRadialLightDistance(4.0f);
            R_UpdateRadialLightColormap(&colormap, &lightindex);

            radialpixelcount = 4;
        }
    }

    *dest = ds_sectorcolormap[colormap[NOTEXTURECOLOR]];
}

void R_DrawLowResDitheredSolidColorSpan(void)
{
    int         count = ds_x2 - ds_x1;
    byte        *dest = ylookup0[ds_y] + ds_x1;
    const byte  *dither = ditherspan[(ds_y / lowpixelrows) & DITHERMASK][ds_z];
    const int   x = ds_x1 + ditherxoffset;
    int         lowx = x % lowpixelwidth;
    int         xphase = (x / lowpixelwidth) & DITHERMASK;

    while (--count)
    {
        *dest++ = ds_sectorcolormap[ds_colormap[dither[xphase]][NOTEXTURECOLOR]];

        if (++lowx == lowpixelwidth)
        {
            lowx = 0;
            xphase = (xphase + 1) & DITHERMASK;
        }
    }

    *dest = ds_sectorcolormap[ds_colormap[dither[xphase]][NOTEXTURECOLOR]];
}

void R_DrawLowResDitheredRadialSolidColorSpan(void)
{
    int                 count = ds_x2 - ds_x1;
    byte                *dest = ylookup0[ds_y] + ds_x1;
    const int           yphase = (ds_y / lowpixelrows) & DITHERMASK;
    const int           x = ds_x1 + ditherxoffset;
    int                 lowx = x % lowpixelwidth;
    int                 xphase = (x / lowpixelwidth) & DITHERMASK;
    int                 lightindex;
    const lighttable_t  *colormap;
    const lighttable_t  *nextcolormap;
    const byte          *dither;
    int                 radialpixelstep;

    R_InitRadialLightDistance();

    lightindex = ds_z;
    colormap = ds_zlight[lightindex];
    nextcolormap = ds_zlight[MIN(lightindex + 1, MAXLIGHTZ - 1)];
    dither = ditherspan[yphase][R_GetRadialLightDitherLevel()];
    radialpixelstep = lowpixelwidth - lowx;

    while (--count)
    {
        *dest++ = ds_sectorcolormap[(dither[xphase] ? nextcolormap : colormap)[NOTEXTURECOLOR]];

        if (++lowx == lowpixelwidth)
        {
            lowx = 0;
            xphase = (xphase + 1) & DITHERMASK;

            R_StepRadialLightDistance((float)radialpixelstep);
            R_UpdateRadialDitheredLightColormaps(&colormap, &nextcolormap, &lightindex);

            dither = ditherspan[yphase][R_GetRadialLightDitherLevel()];
            radialpixelstep = lowpixelwidth;
        }
    }

    *dest = ds_sectorcolormap[(dither[xphase] ? nextcolormap : colormap)[NOTEXTURECOLOR]];
}

void R_DrawDitheredSolidColorSpan(void)
{
    int         count = ds_x2 - ds_x1;
    byte        *dest = ylookup0[ds_y] + ds_x1;
    const byte  *dither = ditherspan[(ds_y + ditheryoffset) & DITHERMASK][ds_z];
    int         xphase = (ds_x1 + ditherxoffset) & DITHERMASK;

    while (--count)
    {
        *dest++ = ds_sectorcolormap[ds_colormap[dither[xphase]][NOTEXTURECOLOR]];
        xphase = (xphase + 1) & DITHERMASK;
    }

    *dest = ds_sectorcolormap[ds_colormap[dither[xphase]][NOTEXTURECOLOR]];
}

void R_DrawDitheredRadialSolidColorSpan(void)
{
    int                 count = ds_x2 - ds_x1;
    byte                *dest = ylookup0[ds_y] + ds_x1;
    const int           yphase = (ds_y + ditheryoffset) & DITHERMASK;
    int                 xphase = (ds_x1 + ditherxoffset) & DITHERMASK;
    int                 lightindex;
    const lighttable_t  *colormap;
    const lighttable_t  *nextcolormap;
    const byte          *dither;
    int                 radialpixelcount = 4;

    R_InitRadialLightDistance();

    lightindex = ds_z;
    colormap = ds_zlight[lightindex];
    nextcolormap = ds_zlight[MIN(lightindex + 1, MAXLIGHTZ - 1)];
    dither = ditherspan[yphase][R_GetRadialLightDitherLevel()];

    while (--count)
    {
        *dest++ = ds_sectorcolormap[(dither[xphase] ? nextcolormap : colormap)
            [NOTEXTURECOLOR]];

        if (!--radialpixelcount)
        {
            R_StepRadialLightDistance(4.0f);
            R_UpdateRadialDitheredLightColormaps(&colormap, &nextcolormap, &lightindex);

            dither = ditherspan[yphase][R_GetRadialLightDitherLevel()];
            radialpixelcount = 4;
        }

        xphase = (xphase + 1) & DITHERMASK;
    }

    *dest = ds_sectorcolormap[(dither[xphase] ? nextcolormap : colormap)
        [NOTEXTURECOLOR]];
}

//
// R_InitBuffer
//
void R_InitBuffer(void)
{
    const int   end = (viewwindowy + viewheight) * SCREENWIDTH + viewwindowx + viewwidth;

    for (int i = 0, y = viewwindowy * SCREENWIDTH + viewwindowx; y < end; i++, y += SCREENWIDTH)
    {
        ylookup0[i] = screens[0] + y;
        ylookup1[i] = screens[1] + y;
    }

    fuzzrange[0] = -SCREENWIDTH * 2;
    fuzzrange[1] = 0;
    fuzzrange[2] = SCREENWIDTH * 2;

    memset(fuzz1table, 0, MAXSCREENAREA * sizeof(int));
    memset(fuzz2table, 0, MAXSCREENAREA * sizeof(int));

    for (int x = 0; x < DITHERSIZE; x++)
        for (int z = 0; z < 256; z++)
            for (int y = 0; y < DITHERSIZE; y++)
                dithercolumn[x][z][y] = (dithercolumns[x][y] < z);

    for (int y = 0; y < DITHERSIZE; y++)
        for (int z = 0; z < 256; z++)
            for (int x = 0; x < DITHERSIZE; x++)
                ditherspan[y][z][x] = (dithermatrix[y][x] < z);

    for (int i = 0; i < 256; i++)
        flipindex[i] = (i < 128 ? i : 126 - (i & 127));

    for (int i = 0; i <= MAXLIGHTZ; i++)
    {
        const float distance = (float)(RADIALLIGHTBIAS + ((fixed_t)i << LIGHTZSHIFT));

        radiallightsquared[i] = distance * distance;
    }

    for (int i = 1; i <= MAXLIGHTZ; i++)
        radiallightditherstep[i - 1] = 256.0f / (radiallightsquared[i] - radiallightsquared[i - 1]);
}

void R_FillBezel(void)
{
    byte    *dest = &screens[0][(SCREENHEIGHT - SBARHEIGHT) * SCREENWIDTH];

    for (int y = SCREENHEIGHT - SBARHEIGHT; y < SCREENHEIGHT; y++)
        for (int x = 0; x < SCREENWIDTH; x += 2)
        {
            const byte  dot = grnrock[(((y >> 1) & 63) << 6) + ((x >> 1) & 63)];

            *dest++ = dot;
            *dest++ = dot;
        }

    if (st_drawbrdr)
    {
        for (int x = 0; x < (SCREENWIDTH - NONWIDEWIDTH) / 2 / 2; x += 8)
            V_DrawPatch(x - WIDESCREENDELTA, VANILLAHEIGHT - VANILLASBARHEIGHT, 0, brdr_b);

        for (int x = SCREENWIDTH / 2 - 8; x >= (SCREENWIDTH + NONWIDEWIDTH) / 2 / 2 - 8; x -= 8)
            V_DrawPatch(x - WIDESCREENDELTA, VANILLAHEIGHT - VANILLASBARHEIGHT, 0, brdr_b);
    }
}

//
// R_FillBackScreen
// Fills the back screen with a pattern for variable screen sizes.
// Also draws a beveled edge.
//
void R_FillBackScreen(void)
{
    byte    *dest = screens[1];

    for (int y = 0; y < SCREENHEIGHT - SBARHEIGHT; y++)
        for (int x = 0; x < SCREENWIDTH; x += 2)
        {
            const byte  dot = grnrock[(((y >> 1) & 63) << 6) + ((x >> 1) & 63)];

            *dest++ = dot;
            *dest++ = dot;
        }

    if (st_drawbrdr)
    {
        const int   x1 = viewwindowx / 2 - WIDESCREENDELTA;
        const int   y1 = viewwindowy / 2;
        const int   x2 = viewwidth / 2 + x1;
        const int   y2 = viewheight / 2 + y1;

        for (int x = x1; x < x2 - 8; x += 8)
        {
            V_DrawPatch(x, y1 - 8, 1, brdr_t);
            V_DrawPatch(x, y2, 1, brdr_b);
        }

        V_DrawPatch(x2 - 8, y1 - 8, 1, brdr_t);
        V_DrawPatch(x2 - 8, y2, 1, brdr_b);

        for (int y = y1; y < y2 - 8; y += 8)
        {
            V_DrawPatch(x1 - 8, y, 1, brdr_l);
            V_DrawPatch(x2, y, 1, brdr_r);
        }

        V_DrawPatch(x1 - 8, y2 - 8, 1, brdr_l);
        V_DrawPatch(x2, y2 - 8, 1, brdr_r);

        V_DrawPatch(x1 - 8, y1 - 8, 1, brdr_tl);
        V_DrawPatch(x2, y1 - 8, 1, brdr_tr);
        V_DrawPatch(x1 - 8, y2, 1, brdr_bl);
        V_DrawPatch(x2, y2, 1, brdr_br);
    }
}

//
// Copy a screen buffer.
//
void R_VideoErase(unsigned int offset, int count)
{
    memcpy(screens[0] + offset, screens[1] + offset, count);
}

//
// R_DrawViewBorder
// Draws the border around the view for different size windows?
//
void R_DrawViewBorder(void)
{
    const int   top = (SCREENHEIGHT - SBARHEIGHT - viewheight) * SCREENWIDTH / 2;
    int         side = (SCREENWIDTH - viewwidth) / 2;
    int         offset = top - side;
    const int   count = top + side;

    // copy top and one line of left side
    R_VideoErase(0, count);

    // copy one line of right side and bottom
    R_VideoErase(viewheight * SCREENWIDTH + offset, count);

    side *= 2;

    // copy sides using wraparound
    for (int y = 1; y < viewheight; y++)
    {
        offset += SCREENWIDTH;
        R_VideoErase(offset, side);
    }
}
