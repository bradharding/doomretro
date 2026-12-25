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

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>

#include "c_cmds.h"
#include "c_console.h"
#include "d_iwad.h"
#include "d_main.h"
#include "doomstat.h"
#include "hu_lib.h"
#include "i_colors.h"
#include "i_swap.h"
#include "i_video.h"
#include "m_array.h"
#include "m_config.h"
#include "m_menu.h"
#include "m_misc.h"
#include "p_setup.h"
#include "r_draw.h"
#include "v_video.h"
#include "version.h"
#include "w_wad.h"
#include "z_zone.h"

byte                *screens[NUMSCREENS];

int                 lowpixelwidth;
int                 lowpixelheight;
int                 lowpixelrows;

int                 consoleoutputclipy = INT_MAX;

static int          menuhighlightfade = 100;
static int          menupressfade;
static bool         menusliderhighlight;

static bool         drawingmenuelements;
static byte         menushadowmask[MAXSCREENAREA];
static byte         menushadowblur[MAXSCREENAREA];
static bool         menuelementmask[MAXSCREENAREA];
static int          menushadowleft, menushadowright, menushadowtop, menushadowbottom;

static bool         bighudnumbershadow;
static bool         bighudnumbergray;
static bool         numbergrayisshadow;
static const byte   *hudnumbertranslation;

byte V_GetMenuHighlightColor(byte color, bool highlight);

void (*postprocessfunc)(byte *, int, int, int, int, int, int, int);

byte    *colortranslation[10];
byte    digitstranslation[3][256];
byte    cr_gold[256];
byte    cr_none[256];

typedef struct
{
    const char  *name;
    byte        **lump;
} colortranslation_t;

static colortranslation_t colortranslations[] =
{
    { "CRRED",    &colortranslation[0] },
    { "CRGRAY",   &colortranslation[1] },
    { "CRGREEN",  &colortranslation[2] },
    { "CRBLUE",   &colortranslation[3] },
    { "CRYELLOW", &colortranslation[4] },
    { "CRBLACK",  &colortranslation[5] },
    { "CRPURPLE", &colortranslation[6] },
    { "CRWHITE",  &colortranslation[7] },
    { "CRORANGE", &colortranslation[8] },
    { "",         NULL                 }
};

void V_InitColorTranslation(void)
{
    const byte  *palette = W_CacheLumpNameFromResourceWAD("PLAYPAL");
    const byte  *green = W_CacheLumpNameFromResourceWAD("CRGREEN");
    const byte  *blue = W_CacheLumpNameFromResourceWAD("CRBLUE");

    numbergrayisshadow = (PLAYPAL[DARKGRAY3 * 3] == PLAYPAL[DARKGRAY3 * 3 + 1]
        && PLAYPAL[DARKGRAY3 * 3] == PLAYPAL[DARKGRAY3 * 3 + 2]
        && PLAYPAL[DARKGRAY3 * 3] <= palette[DARKGRAY1 * 3]);

    for (colortranslation_t *p = colortranslations; *p->name; p++)
    {
        const byte  *translation = W_CacheLumpNameFromResourceWAD(p->name);
        byte        *remapped = Z_Malloc(256, PU_STATIC, NULL);

        for (int i = 0; i < 256; i++)
            remapped[i] = (BTSX ? translation[i] : nearestcolors[translation[i]]);

        *p->lump = remapped;
    }

    for (int i = 0; i < 256; i++)
    {
        const int   bright = MAX(PLAYPAL[i * 3], MAX(PLAYPAL[i * 3 + 1], PLAYPAL[i * 3 + 2]));
        int         red = RED1;
        int         difference = INT_MAX;

        cr_gold[i] = I_GoldTranslation(PLAYPAL, (byte)i);
        cr_none[i] = i;

        for (int j = RED1; j < RED1 + 16; j++)
        {
            const int   diff = ABS(bright - palette[j * 3]);

            if (diff < difference)
            {
                difference = diff;
                red = j;
            }
        }

        digitstranslation[0][i] = nearestcolors[red];
        digitstranslation[1][i] = nearestcolors[green[red]];
        digitstranslation[2][i] = nearestcolors[blue[red]];
    }
}

static bool V_ShouldSkipSmallPatchSample(int index, int count)
{
    int skipcount;
    int start;

    if (count <= 4 || index < 0 || index >= count)
        return false;

    skipcount = count / 4;
    start = (count - skipcount * 4) / 2;

    if (index < start)
        return false;

    return (((index - start) % 4) == 3 && (index - start) / 4 < skipcount);
}

static int V_GetSmallPatchOffset(int index, int count)
{
    int offset = 0;

    for (int i = 0; i < index; i++)
        if (V_ShouldSkipSmallPatchSample(i, count))
            offset++;

    return (index - offset);
}

void V_DrawSmallColoredPatch(int x, int y, int screen, patch_t *patch, byte color)
{
    const int   width = LITTLESHORT(patch->width) << FRACBITS;

    x += WIDESCREENDELTA;

    for (int col = 0; col < width; col += DXI)
    {
        const int   sourcecol = col >> FRACBITS;

        if (!V_ShouldSkipSmallPatchSample(sourcecol, LITTLESHORT(patch->width)))
        {
            const int   smallx = V_GetSmallPatchOffset(sourcecol, LITTLESHORT(patch->width));
            const int   dx = ((x + smallx) * DX) >> FRACBITS;
            column_t    *column = (column_t *)((byte *)patch + LITTLELONG(patch->columnoffset[sourcecol]));

            while (column->topdelta != 0xFF)
            {
                const byte  length = column->length;

                for (int row = 0; row < length; row++)
                {
                    const int   sourcey = column->topdelta + row;

                    if (!V_ShouldSkipSmallPatchSample(sourcey, LITTLESHORT(patch->height)))
                    {
                        const int   smally = V_GetSmallPatchOffset(sourcey, LITTLESHORT(patch->height));
                        const int   dy = ((y + smally) * DY) >> FRACBITS;
                        const int   dx2 = ((x + smallx + 1) * DX) >> FRACBITS;
                        const int   dy2 = ((y + smally + 1) * DY) >> FRACBITS;

                        for (int yy = dy; yy < MAX(dy + 1, dy2) && yy < SCREENHEIGHT; yy++)
                            for (int xx = dx; xx < MAX(dx + 1, dx2) && xx < SCREENWIDTH; xx++)
                                if (yy >= 0 && xx >= 0)
                                    screens[screen][yy * SCREENWIDTH + xx] = color;
                    }
                }

                column = (column_t *)((byte *)column + length + 4);
            }
        }
    }
}

void V_DrawSmallDropShadowPatch(int x, int y, int screen, patch_t *patch, const byte *tinttab)
{
    const int   width = LITTLESHORT(patch->width) << FRACBITS;
    static byte mask[MAXSCREENAREA];
    int         minscreenx = SCREENWIDTH;
    int         maxscreenx = -1;
    int         minscreeny = SCREENHEIGHT;
    int         maxscreeny = -1;

    x += WIDESCREENDELTA;

    for (int yoffset = -1; yoffset <= 1; yoffset++)
        for (int xoffset = -1; xoffset <= 1; xoffset++)
            for (int col = 0; col < width; col += DXI)
            {
                const int   sourcecol = col >> FRACBITS;

                if (!V_ShouldSkipSmallPatchSample(sourcecol, LITTLESHORT(patch->width)))
                {
                    const int   smallx = V_GetSmallPatchOffset(sourcecol, LITTLESHORT(patch->width));
                    const int   screenx = (((x + xoffset + smallx) * DX) >> FRACBITS) + 2;
                    const int   screenx2 = (((x + xoffset + smallx + 1) * DX) >> FRACBITS) + 2;
                    column_t    *column = (column_t *)((byte *)patch + LITTLELONG(patch->columnoffset[sourcecol]));

                    while (column->topdelta != 0xFF)
                    {
                        const byte  length = column->length;

                        for (int row = 0; row < length; row++)
                        {
                            const int   sourcey = column->topdelta + row;

                            if (!V_ShouldSkipSmallPatchSample(sourcey, LITTLESHORT(patch->height)))
                            {
                                const int   smally = V_GetSmallPatchOffset(sourcey, LITTLESHORT(patch->height));
                                const int   screeny = (((y + yoffset + smally) * DY) >> FRACBITS) + 2;
                                const int   screeny2 = (((y + yoffset + smally + 1) * DY) >> FRACBITS) + 2;
                                const int   xx1 = MAX(0, screenx);
                                const int   xx2 = MIN(SCREENWIDTH, MAX(screenx + 1, screenx2));
                                const int   yy1 = MAX(0, screeny);
                                const int   yy2 = MIN(SCREENHEIGHT, MAX(screeny + 1, screeny2));

                                for (int yy = yy1; yy < yy2; yy++)
                                    for (int xx = xx1; xx < xx2; xx++)
                                        mask[yy * SCREENWIDTH + xx] = 1;

                                if (xx2 > xx1 && yy2 > yy1)
                                {
                                    minscreenx = MIN(minscreenx, xx1);
                                    maxscreenx = MAX(maxscreenx, xx2);
                                    minscreeny = MIN(minscreeny, yy1);
                                    maxscreeny = MAX(maxscreeny, yy2);
                                }
                            }
                        }

                        column = (column_t *)((byte *)column + length + 4);
                    }
                }
            }

    for (int yy = minscreeny; yy < maxscreeny; yy++)
        for (int xx = minscreenx; xx < maxscreenx; xx++)
        {
            const int   i = yy * SCREENWIDTH + xx;

            if (mask[i])
            {
                byte    *dest = &screens[screen][i];

                *dest = tinttab[*dest];
                mask[i] = 0;
            }
        }
}

void V_DrawSmallTintedPatch(int x, int y, int screen, patch_t *patch, const byte *tinttab)
{
    const int   width = LITTLESHORT(patch->width) << FRACBITS;

    x += WIDESCREENDELTA;

    for (int col = 0; col < width; col += DXI)
    {
        const int   sourcecol = col >> FRACBITS;

        if (!V_ShouldSkipSmallPatchSample(sourcecol, LITTLESHORT(patch->width)))
        {
            const int   smallx = V_GetSmallPatchOffset(sourcecol, LITTLESHORT(patch->width));
            const int   dx = ((x + smallx) * DX) >> FRACBITS;
            column_t    *column = (column_t *)((byte *)patch + LITTLELONG(patch->columnoffset[sourcecol]));

            while (column->topdelta != 0xFF)
            {
                const byte  *source = (byte *)column + 3;
                const byte  length = column->length;

                for (int row = 0; row < length; row++)
                {
                    const int   sourcey = column->topdelta + row;

                    if (!V_ShouldSkipSmallPatchSample(sourcey, LITTLESHORT(patch->height)))
                    {
                        const int   smally = V_GetSmallPatchOffset(sourcey, LITTLESHORT(patch->height));
                        const int   dy = ((y + smally) * DY) >> FRACBITS;
                        const int   dx2 = ((x + smallx + 1) * DX) >> FRACBITS;
                        const int   dy2 = ((y + smally + 1) * DY) >> FRACBITS;

                        for (int yy = dy; yy < MAX(dy + 1, dy2) && yy < SCREENHEIGHT; yy++)
                            for (int xx = dx; xx < MAX(dx + 1, dx2) && xx < SCREENWIDTH; xx++)
                                if (yy >= 0 && xx >= 0)
                                    screens[screen][yy * SCREENWIDTH + xx] = tinttab[source[row]];
                    }
                }

                column = (column_t *)((byte *)column + length + 4);
            }
        }
    }
}

void V_DrawDropShadowPatch(int x, int y, int screen, patch_t *patch, const byte *tinttab)
{
    const int   width = LITTLESHORT(patch->width) << FRACBITS;

    x += WIDESCREENDELTA - LITTLESHORT(patch->leftoffset);
    y -= LITTLESHORT(patch->topoffset);

    const int   top = ((y * DY) >> FRACBITS) + 2;
    int         screenx = ((x * DX) >> FRACBITS) + 2;

    for (int col = 0; col < width; col += DXI, screenx++)
    {
        column_t    *column = (column_t *)((byte *)patch + LITTLELONG(patch->columnoffset[col >> FRACBITS]));

        while (column->topdelta != 0xFF)
        {
            const int   posttop = top + ((column->topdelta * DY) >> FRACBITS);
            const byte  length = column->length;
            const int   count = (length * DY) >> FRACBITS;
            const int   cliptop = MAX(0, posttop);
            const int   clipbottom = MIN(SCREENHEIGHT, posttop + count);

            if (screenx >= 0 && screenx < SCREENWIDTH && cliptop < clipbottom)
            {
                byte    *dest = &screens[screen][cliptop * SCREENWIDTH + screenx];

                for (int yy = cliptop; yy < clipbottom; yy++)
                {
                    *dest = tinttab[*dest];
                    dest += SCREENWIDTH;
                }
            }

            column = (column_t *)((byte *)column + length + 4);
        }
    }
}

void V_DrawTranslucentPatch(int x, int y, int screen, patch_t *patch, const byte *tinttab)
{
    int         col = 0;
    const int   width = LITTLESHORT(patch->width) << FRACBITS;
    int         screenx;

    x += WIDESCREENDELTA - LITTLESHORT(patch->leftoffset);
    y -= LITTLESHORT(patch->topoffset);

    if ((screenx = (x * DX) >> FRACBITS) < 0)
    {
        col += DXI * -screenx;
        screenx = 0;
    }

    for (; col < width && screenx < SCREENWIDTH; col += DXI, screenx++)
    {
        column_t    *column = (column_t *)((byte *)patch + LITTLELONG(patch->columnoffset[col >> FRACBITS]));

        while (column->topdelta != 0xFF)
        {
            const byte  *source = (byte *)column + 3;
            const byte  length = column->length;
            const int   top = ((y + column->topdelta) * DY) >> FRACBITS;
            const int   count = (length * DY) >> FRACBITS;
            const int   cliptop = MAX(0, top);
            const int   clipbottom = MIN(SCREENHEIGHT, top + count);

            if (cliptop < clipbottom)
            {
                byte    *dest = &screens[screen][cliptop * SCREENWIDTH + screenx];
                int     srccol = (cliptop - top) * DYI;

                for (int row = cliptop; row < clipbottom; row++)
                {
                    *dest = tinttab[(source[srccol >> FRACBITS] << 8) + *dest];
                    dest += SCREENWIDTH;
                    srccol += DYI;
                }
            }

            column = (column_t *)((byte *)column + length + 4);
        }
    }
}

//
// V_FillRect
//
void V_FillRect(int screen, int x, int y, int width, int height, int color1, int color2,
    bool left, bool right, const byte *tinttab1, const byte *tinttab2)
{
    byte    *dest = &screens[screen][y * SCREENWIDTH + x];

    while (height--)
    {
        memset(dest, color1, width);
        dest += SCREENWIDTH;
    }
}

void V_FillTransRect(int screen, int x, int y, int width, int height, int color1, int color2,
    bool left, bool right, const byte *tinttab1, const byte *tinttab2)
{
    byte    *dest = &screens[screen][y * SCREENWIDTH + x];

    tinttab1 += ((size_t)color1 << 8);

    for (int xx = 0; xx < width; xx++)
    {
        byte    *dot = dest + xx;

        for (int yy = 0; yy < height; yy++, dot += SCREENWIDTH)
            *dot = *(tinttab1 + *dot);
    }
}

void V_FillSoftTransRect(int screen, int x, int y, int width, int height, int color1, int color2,
    bool left, bool right, const byte *tinttab1, const byte *tinttab2)
{
    byte    *dest = &screens[screen][y * SCREENWIDTH + x];
    byte    *dot;

    tinttab1 += ((size_t)color1 << 8);
    tinttab2 += ((size_t)color2 << 8);

    for (int xx = 0; xx < width; xx++)
    {
        dot = dest + xx;

        for (int yy = 0; yy < height; yy++, dot += SCREENWIDTH)
            *dot = *(tinttab1 + *dot);
    }

    if (left)
    {
        dot = dest - 1 - 2 * (size_t)SCREENWIDTH;
        *dot = *(tinttab2 + *dot);
        dot += SCREENWIDTH;

        for (int yy = 0; yy < height + 2; yy++, dot += SCREENWIDTH)
            *dot = *(tinttab2 + *dot);

        *dot = *(tinttab2 + *dot);
        dot = dest - 2 - SCREENWIDTH;

        for (int yy = 0; yy < height + 2; yy++, dot += SCREENWIDTH)
            *dot = *(tinttab2 + *dot);
    }

    for (int xx = 0; xx < width; xx++)
    {
        dot = dest + xx - 2 * (size_t)SCREENWIDTH;
        *dot = *(tinttab2 + *dot);
        dot += SCREENWIDTH;
        *dot = *(tinttab2 + *dot);
        dot += ((size_t)height + 1) * SCREENWIDTH;
        *dot = *(tinttab2 + *dot);
        dot += SCREENWIDTH;
        *dot = *(tinttab2 + *dot);
    }

    if (right)
    {
        dot = dest + width - 2 * (size_t)SCREENWIDTH;
        *dot = *(tinttab2 + *dot);
        dot += SCREENWIDTH;

        for (int yy = 0; yy < height + 2; yy++, dot += SCREENWIDTH)
            *dot = *(tinttab2 + *dot);

        *dot = *(tinttab2 + *dot);
        dot = dest + width + 1 - SCREENWIDTH;

        for (int yy = 0; yy < height + 2; yy++, dot += SCREENWIDTH)
            *dot = *(tinttab2 + *dot);
    }
}

//
// V_DrawPatch
// Masks a column based masked pic to the screen.
//
void V_DrawPatch(int x, int y, int screen, patch_t *patch)
{
    int         col = 0;
    const int   width = LITTLESHORT(patch->width) << FRACBITS;
    int         screenx;

    x += WIDESCREENDELTA - LITTLESHORT(patch->leftoffset);
    y -= LITTLESHORT(patch->topoffset);

    if ((screenx = (x * DX) >> FRACBITS) < 0)
    {
        col += DXI * -screenx;
        screenx = 0;
    }

    for (; col < width && screenx < SCREENWIDTH; col += DXI, screenx++)
    {
        column_t    *column = (column_t *)((byte *)patch + LITTLELONG(patch->columnoffset[col >> FRACBITS]));

        // step through the posts in a column
        while (column->topdelta != 0xFF)
        {
            const byte  *source = (byte *)column + 3;
            const byte  length = column->length;
            const int   top = ((y + column->topdelta) * DY) >> FRACBITS;
            const int   count = (length * DY) >> FRACBITS;
            const int   cliptop = MAX(0, top);
            const int   clipbottom = MIN(SCREENHEIGHT, top + count);

            if (cliptop < clipbottom)
            {
                byte    *dest = &screens[screen][cliptop * SCREENWIDTH + screenx];
                int     srccol = (cliptop - top) * DYI;

                for (int row = cliptop; row < clipbottom; row++)
                {
                    *dest = source[srccol >> FRACBITS];
                    dest += SCREENWIDTH;
                    srccol += DYI;
                }
            }

            column = (column_t *)((byte *)column + length + 4);
        }
    }
}

static bool V_IsNumberShadow(const byte dot, const byte *translation)
{
    return (dot == DARKGRAY3 && (!translation || numbergrayisshadow));
}

void V_DrawTranslatedPatch(int x, int y, int screen, patch_t *patch, const byte *translation)
{
    int         col = 0;
    const int   width = LITTLESHORT(patch->width) << FRACBITS;
    int         screenx;

    if (!translation)
    {
        V_DrawPatch(x, y, screen, patch);
        return;
    }

    x += WIDESCREENDELTA - LITTLESHORT(patch->leftoffset);
    y -= LITTLESHORT(patch->topoffset);

    if ((screenx = (x * DX) >> FRACBITS) < 0)
    {
        col += DXI * -screenx;
        screenx = 0;
    }

    for (; col < width && screenx < SCREENWIDTH; col += DXI, screenx++)
    {
        column_t    *column = (column_t *)((byte *)patch + LITTLELONG(patch->columnoffset[col >> FRACBITS]));

        while (column->topdelta != 0xFF)
        {
            const byte  *source = (byte *)column + 3;
            const byte  length = column->length;
            const int   top = ((y + column->topdelta) * DY) >> FRACBITS;
            const int   count = (length * DY) >> FRACBITS;
            const int   cliptop = MAX(0, top);
            const int   clipbottom = MIN(SCREENHEIGHT, top + count);

            if (cliptop < clipbottom)
            {
                byte    *dest = &screens[screen][cliptop * SCREENWIDTH + screenx];
                int     srccol = (cliptop - top) * DYI;

                for (int row = cliptop; row < clipbottom; row++)
                {
                    const byte  dot = source[srccol >> FRACBITS];

                    *dest = (V_IsNumberShadow(dot, translation) ? dot : translation[dot]);
                    dest += SCREENWIDTH;
                    srccol += DYI;
                }
            }

            column = (column_t *)((byte *)column + length + 4);
        }
    }
}

void V_DrawTintedPatch(int x, int y, int screen, patch_t *patch, const byte *tinttab)
{
    int         col = 0;
    const int   width = LITTLESHORT(patch->width) << FRACBITS;
    int         screenx;

    x += WIDESCREENDELTA;

    if ((screenx = (x * DX) >> FRACBITS) < 0)
    {
        col += DXI * -screenx;
        screenx = 0;
    }

    for (; col < width && screenx < SCREENWIDTH; col += DXI, screenx++)
    {
        column_t    *column = (column_t *)((byte *)patch + LITTLELONG(patch->columnoffset[col >> FRACBITS]));

        // step through the posts in a column
        while (column->topdelta != 0xFF)
        {
            const byte  *source = (byte *)column + 3;
            const byte  length = column->length;
            const int   top = ((y + column->topdelta) * DY) >> FRACBITS;
            const int   count = (length * DY) >> FRACBITS;
            const int   cliptop = MAX(0, top);
            const int   clipbottom = MIN(SCREENHEIGHT, top + count);

            if (cliptop < clipbottom)
            {
                byte    *dest = &screens[screen][cliptop * SCREENWIDTH + screenx];
                int     srccol = (cliptop - top) * DYI;

                for (int row = cliptop; row < clipbottom; row++)
                {
                    *dest = tinttab[source[srccol >> FRACBITS]];
                    dest += SCREENWIDTH;
                    srccol += DYI;
                }
            }

            column = (column_t *)((byte *)column + length + 4);
        }
    }
}

void V_DrawWidePatch(int x, int y, int screen, patch_t *patch)
{
    byte        *desttop;
    int         col = 0;
    const int   width = LITTLESHORT(patch->width) << FRACBITS;

    if (x < 0)
    {
        col += DXI * ((-x * DX) >> FRACBITS);
        x = 0;
        desttop = &screens[screen][((y * DY) >> FRACBITS) * SCREENWIDTH];
    }
    else
    {
        x = (x * DX) >> FRACBITS;
        desttop = &screens[screen][((y * DY) >> FRACBITS) * SCREENWIDTH + x];
    }

    for (; col < width; x++, col += DXI, desttop++)
    {
        column_t    *column;
        int         topdelta;

        if (x >= SCREENWIDTH)
            break;

        column = (column_t *)((byte *)patch + LITTLELONG(patch->columnoffset[col >> FRACBITS]));

        while ((topdelta = column->topdelta) != 0xFF)
        {
            byte        *dest = &desttop[((topdelta * DY) >> FRACBITS) * SCREENWIDTH];
            const byte  *source = (byte *)column + 3;
            const byte  length = column->length;
            int         count = (length * DY) >> FRACBITS;
            int         srccol = 0;
            int         top = ((y + topdelta) * DY) >> FRACBITS;

            if (top + count > SCREENHEIGHT)
                count = SCREENHEIGHT - top;

            while (count-- > 0)
            {
                if (top++ >= 0)
                    *dest = source[srccol >> FRACBITS];

                srccol += DYI;
                dest += SCREENWIDTH;
            }

            column = (column_t *)((byte *)column + length + 4);
        }
    }
}

void V_FillPillarboxes(int screen, int color)
{
    const int   pillarwidth = (SCREENWIDTH - NONWIDEWIDTH) / 2;
    byte        *base = screens[screen];
    byte        *end = base + (size_t)SCREENWIDTH * ((size_t)SCREENHEIGHT - 1);

    memset(base, color, pillarwidth);

    for (byte *row = base; row < end; row += SCREENWIDTH)
        memset(row + SCREENWIDTH - pillarwidth, color, (size_t)pillarwidth * 2);

    memset(base + (size_t)SCREENWIDTH * SCREENHEIGHT - pillarwidth, color, pillarwidth);
}

void V_DrawPagePatch(int screen, patch_t *patch)
{
    if (!patch)
        return;

    if (SCREENWIDTH != NONWIDEWIDTH)
    {
        static patch_t  *prevpatch = NULL;
        static int      pillarboxcolor;

        if (prevpatch != patch)
        {
            pillarboxcolor = FindDominantEdgeColor(patch);
            prevpatch = patch;
        }

        V_FillPillarboxes(screen, pillarboxcolor);
    }

    V_DrawWidePatch((SCREENWIDTH / 2 - LITTLESHORT(patch->width)) / 2, 0, screen, patch);
}

void V_DrawShadowPatch(int x, int y, patch_t *patch)
{
    byte        *desttop;
    const int   width = LITTLESHORT(patch->width) << FRACBITS;

    x += WIDESCREENDELTA - LITTLESHORT(patch->leftoffset);

    desttop = &screens[0][((y * DY) >> FRACBITS) * SCREENWIDTH + ((x * DX) >> FRACBITS)];

    for (int col = 0; col < width; col += DXI, desttop++)
    {
        column_t    *column = (column_t *)((byte *)patch + LITTLELONG(patch->columnoffset[col >> FRACBITS]));

        // step through the posts in a column
        while (column->topdelta != 0xFF)
        {
            byte        *dest = &desttop[((column->topdelta * DY / 10) >> FRACBITS) * SCREENWIDTH];
            const byte  length = column->length;
            int         count = ((length * DY / 10) >> FRACBITS) + 1;

            if (count == 1)
                *dest = black25[*dest];
            else if (count == 2)
            {
                *dest = black25[*dest];
                dest += SCREENWIDTH;
                *dest = black25[*dest];
            }
            else
            {
                count--;
                *dest = black25[*dest];
                dest += SCREENWIDTH;

                while (--count)
                {
                    *dest = black40[*dest];
                    dest += SCREENWIDTH;
                }

                *dest = black25[*dest];
            }

            column = (column_t *)((byte *)column + length + 4);
        }
    }
}

void V_DrawSolidShadowPatch(int x, int y, patch_t *patch)
{
    byte        *desttop;
    const int   width = LITTLESHORT(patch->width) << FRACBITS;

    x += WIDESCREENDELTA - LITTLESHORT(patch->leftoffset);

    desttop = &screens[0][((y * DY) >> FRACBITS) * SCREENWIDTH + ((x * DX) >> FRACBITS)];

    for (int col = 0; col < width; col += DXI, desttop++)
    {
        column_t    *column = (column_t *)((byte *)patch + LITTLELONG(patch->columnoffset[col >> FRACBITS]));

        // step through the posts in a column
        while (column->topdelta != 0xFF)
        {
            byte        *dest = &desttop[((column->topdelta * DY / 10) >> FRACBITS) * SCREENWIDTH];
            const byte  length = column->length;
            int         count = ((length * DY / 10) >> FRACBITS) + 1;

            while (--count)
            {
                *dest = nearestblack;
                dest += SCREENWIDTH;
            }

            *dest = nearestblack;
            column = (column_t *)((byte *)column + length + 4);
        }
    }
}

void V_DrawSpectreShadowPatch(int x, int y, patch_t *patch)
{
    byte        *desttop;
    const int   width = LITTLESHORT(patch->width) << FRACBITS;

    x += WIDESCREENDELTA - LITTLESHORT(patch->leftoffset);

    desttop = &screens[0][((y * DY) >> FRACBITS) * SCREENWIDTH + ((x * DX) >> FRACBITS)];

    for (int col = 0; col < width; col += DXI, desttop++)
    {
        column_t    *column = (column_t *)((byte *)patch + LITTLELONG(patch->columnoffset[col >> FRACBITS]));

        // step through the posts in a column
        while (column->topdelta != 0xFF)
        {
            byte        *dest = &desttop[((column->topdelta * DY / 10) >> FRACBITS) * SCREENWIDTH];
            const byte  length = column->length;
            int         count = ((length * DY / 10) >> FRACBITS) + 1;

            dest += SCREENWIDTH;

            while (--count)
            {
                *dest = black25[*dest];
                dest += SCREENWIDTH;
            }

            column = (column_t *)((byte *)column + length + 4);
        }
    }
}

void V_DrawBigStatusBarPatch(int x, int y, short width, patch_t *patch)
{
    int     startcol = 0;
    int     endcol = width;
    byte    *desttop;

    if (endcol > SCREENWIDTH)
    {
        startcol = (endcol - SCREENWIDTH) / 2;
        endcol = SCREENWIDTH + startcol;
        x = 0;
    }

    desttop = &screens[0][(size_t)y * SCREENWIDTH + x];

    for (int col = startcol; col < endcol; col++, desttop++)
    {
        const byte  *source = (byte *)patch + LITTLELONG(patch->columnoffset[col]) + 3;
        byte        *dest = desttop;

        for (int row = 0; row < SBARHEIGHT; row++)
        {
            *dest = *source++;
            dest += SCREENWIDTH;
        }
    }
}

void V_DrawBigPatch(int x, int y, short width, short height, patch_t *patch)
{
    int     startcol = 0;
    int     endcol = width;
    int     startrow = MAX(0, -y);
    int     endrow = MIN(height, SCREENHEIGHT - y);
    byte    *desttop;

    if (startrow >= endrow)
        return;

    if (endcol > SCREENWIDTH)
    {
        startcol = (endcol - SCREENWIDTH) / 2;
        endcol = SCREENWIDTH + startcol;
        x = 0;
    }

    desttop = &screens[0][(size_t)(y + startrow) * SCREENWIDTH + x];

    for (int col = startcol; col < endcol; col++, desttop++)
    {
        const column_t  *column = (column_t *)((byte *)patch + LITTLELONG(patch->columnoffset[col]));
        int             skip = startrow;
        int             count = endrow - startrow;
        int             run;
        const byte      *source;
        byte            *dest = desttop;

        while (skip >= column->length)
        {
            skip -= column->length;
            column = (column_t *)((byte *)column + column->length + 4);
        }

        source = (byte *)column + 3 + skip;
        run = column->length - skip;

        while (count > 0)
        {
            int     pixels = MIN(count, run);

            count -= pixels;

            while (pixels >= 4)
            {
                *dest = *source++;
                dest += SCREENWIDTH;
                *dest = *source++;
                dest += SCREENWIDTH;
                *dest = *source++;
                dest += SCREENWIDTH;
                *dest = *source++;
                dest += SCREENWIDTH;
                pixels -= 4;
            }

            while (pixels-- > 0)
            {
                *dest = *source++;
                dest += SCREENWIDTH;
            }

            if (count > 0)
            {
                column = (column_t *)((byte *)column + column->length + 4);
                source = (byte *)column + 3;
                run = column->length;
            }
        }
    }
}

void V_DrawMenuBorderPatch(int x, int y, patch_t *patch)
{
    byte        *desttopleft = &screens[0][y * SCREENWIDTH + x];
    byte        *desttopright = &screens[0][y * SCREENWIDTH + SCREENWIDTH - x - 1];
    const int   width = LITTLESHORT(patch->width);
    const int   black = (nearestblack << 8);

    for (int col = 0; col < width; col++, desttopleft++, desttopright--)
    {
        column_t    *column = (column_t *)((byte *)patch + LITTLELONG(patch->columnoffset[col]));
        int         td;
        int         topdelta = -1;
        int         lastlength = 0;

        // step through the posts in a column
        while ((td = column->topdelta) != 0xFF)
        {
            byte    *source = (byte *)column + 3;
            byte    *destleft;
            byte    *destright;
            int     count;

            topdelta = (td < topdelta + lastlength - 1 ? topdelta + td : td);
            destleft = &desttopleft[topdelta * SCREENWIDTH];
            destright = &desttopright[topdelta * SCREENWIDTH];
            count = lastlength = column->length;

            while (count-- > 0)
            {
                if (*source == GRAY3)
                {
                    *destleft = tinttab50[*destleft + black];
                    *destright = tinttab50[*destright + black];
                }
                else if (*source == DARKGRAY2)
                {
                    *destleft = tinttab20[*destleft + black];
                    *destright = tinttab20[*destright + black];
                }
                else
                {
                    *destleft = nearestblack;
                    *destright = nearestblack;
                }

                source++;
                destleft += SCREENWIDTH;
                destright += SCREENWIDTH;
            }

            column = (column_t *)((byte *)column + lastlength + 4);
        }
    }
}

void V_DrawColorBackPatch(const int x, const int y, const patch_t *patch, const int width,
    const int height, const int color)
{
    byte    *desttop = &screens[0][y * SCREENWIDTH + x];

    for (int col = 0; col < width; col++, desttop++)
    {
        byte    *source = (byte *)patch + LITTLELONG(patch->columnoffset[col]) + 3;
        byte    *dest = desttop;

        for (int i = 0; i < height; i++)
        {
            if (*source == WHITE)
                *dest = color;
            else if (*source != BLACK)
                *dest = tinttab33[*dest];

            source++;
            dest += SCREENWIDTH;
        }
    }
}

static int V_ConsoleHeaderEdge(const int color, const int x, const int row, const int width, const int height);

static void V_DrawConsoleTextPatchInternal(const int x, const int y, const patch_t *patch, const int width,
    const int color1, const int color2, const bool italics, const byte *tinttab, const bool colorback)
{
    byte        *desttop = &screens[0][y * SCREENWIDTH + x];
    const int   italicize[] = { 2, 2, 2, 1, 1, 1, 1, 0, 0, 0, 0, -1, -1, -1 };

    for (int col = 0; col < width - 1; col++, desttop++)
    {
        byte    *source = (byte *)patch + LITTLELONG(patch->columnoffset[col]) + 3;
        byte    *dest = desttop;

        for (int i = 0; i < CONSOLELINEHEIGHT; i++)
        {
            if (y + i >= 0 && y + i < consoleoutputclipy && *source)
            {
                byte    *dot = dest;
                int     color = (*source == WHITE || color2 == NOBACKGROUNDCOLOR ? color1 : color2);

                if (colorback)
                    color = (!i || !col ? tinttab10[(nearestwhite << 8) + color] :
                        V_ConsoleHeaderEdge(color, col, i, width - 1, CONSOLELINEHEIGHT - 2));

                if (italics)
                    dot += italicize[i];

                if (y + i == consoleoutputclipy - 1)
                    *dot = tinttab10[((!tinttab ? color : tinttab[(color << 8) + *dot]) << 8) + *dot];
                else if (y + i == consoleoutputclipy - 2)
                    *dot = tinttab20[((!tinttab ? color : tinttab[(color << 8) + *dot]) << 8) + *dot];
                else if (y + i == consoleoutputclipy - 3)
                    *dot = tinttab30[((!tinttab ? color : tinttab[(color << 8) + *dot]) << 8) + *dot];
                else if (y + i == consoleoutputclipy - 4)
                    *dot = tinttab40[((!tinttab ? color : tinttab[(color << 8) + *dot]) << 8) + *dot];
                else if (y + i == consoleoutputclipy - 5)
                    *dot = tinttab50[((!tinttab ? color : tinttab[(color << 8) + *dot]) << 8) + *dot];
                else if (y + i == consoleoutputclipy - 6)
                    *dot = tinttab60[((!tinttab ? color : tinttab[(color << 8) + *dot]) << 8) + *dot];
                else if (y + i == consoleoutputclipy - 7)
                    *dot = tinttab70[((!tinttab ? color : tinttab[(color << 8) + *dot]) << 8) + *dot];
                else if (y + i == consoleoutputclipy - 8)
                    *dot = tinttab80[((!tinttab ? color : tinttab[(color << 8) + *dot]) << 8) + *dot];
                else if (y + i == consoleoutputclipy - 9)
                    *dot = tinttab90[((!tinttab ? color : tinttab[(color << 8) + *dot]) << 8) + *dot];
                else
                {
                    *dot = (!tinttab ? color : tinttab[(color << 8) + *dot]);

                    if (!(y + i))
                        *dot = tinttab40[*dot];
                    else if (y + i == 1)
                        *dot = tinttab20[*dot];
                    else if (y + i == 2)
                        *dot = tinttab10[*dot];
                }
            }

            source++;
            dest += SCREENWIDTH;
        }
    }
}

void V_DrawConsoleTextPatch(const int x, const int y, const patch_t *patch, const int width,
    const int color1, const int color2, const bool italics, const byte *tinttab)
{
    V_DrawConsoleTextPatchInternal(x, y, patch, width, color1, color2, italics, tinttab, false);
}

void V_DrawConsoleColorBackPatch(const int x, const int y, const patch_t *patch, const int width, const int color)
{
    V_DrawConsoleTextPatchInternal(x, y, patch, width, color, NOBACKGROUNDCOLOR, false, NULL, true);
}

void V_DrawConsoleSelectedTextPatch(const int x, const int y, const patch_t *patch, const int width,
    const int color1, const int color2, const bool italics, const byte *tinttab)
{
    byte    *desttop = &screens[0][y * SCREENWIDTH + x];

    for (int col = 0; col < width; col++, desttop++)
    {
        byte    *source = (byte *)patch + LITTLELONG(patch->columnoffset[col]) + 3;
        byte    *dest = desttop;

        for (int i = 0; i < CONSOLELINEHEIGHT; i++)
        {
            if (y + i >= 0 && y + i < consoleoutputclipy)
            {
                if (*source == WHITE)
                    *dest = color1;
                else if (*dest != color1 && color2 != NOBACKGROUNDCOLOR)
                    *dest = color2;

                if (y + i == consoleoutputclipy - 1)
                    *dest = tinttab90[*dest];
                else if (y + i == consoleoutputclipy - 2)
                    *dest = tinttab80[*dest];
                else if (y + i == consoleoutputclipy - 3)
                    *dest = tinttab70[*dest];
                else if (y + i == consoleoutputclipy - 4)
                    *dest = tinttab60[*dest];
                else if (y + i == consoleoutputclipy - 5)
                    *dest = tinttab50[*dest];
                else if (y + i == consoleoutputclipy - 6)
                    *dest = tinttab40[*dest];
                else if (y + i == consoleoutputclipy - 7)
                    *dest = tinttab30[*dest];
                else if (y + i == consoleoutputclipy - 8)
                    *dest = tinttab20[*dest];
                else if (y + i == consoleoutputclipy - 9)
                    *dest = tinttab10[*dest];
            }

            source++;
            dest += SCREENWIDTH;
        }
    }
}

void V_DrawOverlayTextPatch(byte *screen, int screenwidth, int x,
    int y, patch_t *patch, int width, int color, int shadowcolor, const byte *tinttab)
{
    byte    *desttop = &screen[y * screenwidth + x];

    for (int col = 0; col < width; col++, desttop++)
    {
        column_t    *column = (column_t *)((byte *)patch + LITTLELONG(patch->columnoffset[col]));
        int         topdelta;
        const byte  length = column->length;

        // step through the posts in a column
        while ((topdelta = column->topdelta) != 0xFF)
        {
            byte    *source = (byte *)column + 3;
            byte    *dest = &desttop[topdelta * screenwidth];
            bool    shadow = false;

            for (int i = 0; i < length; i++)
            {
                if (*source++)
                {
                    *dest = (tinttab ? tinttab[(color << 8) + *dest] : color);
                    shadow = (color != shadowcolor);
                }
                else if (shadow && shadowcolor != -1)
                {
                    *dest = (tinttab ? black10[*dest] : shadowcolor);
                    shadow = false;
                }

                dest += screenwidth;
            }

            if (shadow && shadowcolor != -1)
                *dest = (tinttab ? black10[*dest] : shadowcolor);

            column = (column_t *)((byte *)column + length + 4);
        }
    }
}

static int V_ConsoleHeaderEdge(const int color, const int x, const int row, const int width, const int height)
{
    return (!row ? white5[color] : (row == height - 1 ? black10[color] :
        (!x ? white5[color] : (x == width - 1 ? black10[color] : color))));
}

void V_DrawConsoleHeaderPatch(int x, int y, patch_t *patch, const int maxwidth, const int color1,
    const int color2)
{
    byte        *desttop = &screens[0][y * SCREENWIDTH + x];
    const int   patchwidth = MIN(LITTLESHORT(patch->width), maxwidth);
    const int   patchheight = LITTLESHORT(patch->height);

    for (int col = 0; col < patchwidth; col++, desttop++)
    {
        const column_t  *column = (column_t *)((byte *)patch + LITTLELONG(patch->columnoffset[col]));
        byte            *source = (byte *)column + 3;
        byte            *dest = desttop;
        int             count = column->length;
        int             height = y + 1;
        int             row = column->topdelta;

        while (count-- > 0)
        {
            if (height > 0 && height < consoleoutputclipy)
            {
                int color = (*source == WHITE ? (color2 == nearestblack ?
                                tinttab20[color1 + nearestblack] : color2) : tinttab40[color1 + *dest]);

                color = V_ConsoleHeaderEdge(color, col, row, maxwidth, patchheight);

                if (height == consoleoutputclipy - 1)
                    *dest = tinttab25[(color << 8) + *dest];
                else if (height == consoleoutputclipy - 2)
                    *dest = tinttab50[(color << 8) + *dest];
                else if (height == consoleoutputclipy - 3)
                    *dest = tinttab75[(color << 8) + *dest];
                else
                {
                    *dest = color;

                    if (height == 1)
                        *dest = tinttab40[*dest];
                    else if (height == 2)
                        *dest = tinttab20[*dest];
                    else if (height == 3)
                        *dest = tinttab10[*dest];
                }

                if (col == patchwidth - 1)
                    for (int xx = 1; xx <= maxwidth - patchwidth; xx++)
                    {
                        byte    *dot = dest + xx;
                        int     dotcolor = tinttab40[color1 + *dot];

                        dotcolor = V_ConsoleHeaderEdge(dotcolor, col + xx, row, maxwidth, patchheight);

                        if (height == consoleoutputclipy - 1)
                            *dot = tinttab25[(dotcolor << 8) + *dot];
                        else if (height == consoleoutputclipy - 2)
                            *dot = tinttab50[(dotcolor << 8) + *dot];
                        else if (height == consoleoutputclipy - 3)
                            *dot = tinttab75[(dotcolor << 8) + *dot];
                        else
                        {
                            *dot = dotcolor;

                            if (height == 1)
                                *dot = tinttab40[*dot];
                            else if (height == 2)
                                *dot = tinttab20[*dot];
                            else if (height == 3)
                                *dot = tinttab10[*dot];
                        }
                    }
            }

            source++;
            dest += SCREENWIDTH;
            height++;
            row++;
        }
    }
}

void V_DrawConsoleBrandingPatch(int x, int y, patch_t *patch, const int color1, const int color2,
    const int color3)
{
    byte        *desttop = &screens[0][y * SCREENWIDTH + x];
    const int   width = LITTLESHORT(patch->width);

    for (int col = 0; col < width; col++, desttop++, x++)
    {
        const column_t  *column = (column_t *)((byte *)patch + LITTLELONG(patch->columnoffset[col]));
        byte            *source = (byte *)column + 3;
        byte            *dest = desttop;
        int             count = column->length;
        int             height = y + 1;
        bool            top = true;

        if (x > SCREENWIDTH)
            return;

        while (count-- > 0)
        {
            if (*source && height > 0)
            {
                const bool  highlight = top;

                top = false;

                if (*source == WHITE)
                    *dest = (color3 == nearestblack ? tinttab20[color1 + nearestblack] : color3);
                else if (*source == LIGHTGRAY2)
                    *dest = (color3 == nearestblack ? tinttab33[color1 + nearestblack] : nearestcolors[LIGHTGRAY2]);
                else if (*source == CONSOLEEDGECOLOR2)
                    *dest = tinttab60[color2 + *dest];
                else
                    *dest = tinttab60[color1 + *dest];

                if (height == 1)
                    *dest = tinttab60[*dest];
                else if (height == 2)
                    *dest = tinttab30[*dest];

                if (highlight)
                    *dest = tinttab15[(nearestwhite << 8) + *dest];

                if (col == width - 1)
                    for (int xx = 1; xx < SCREENWIDTH - x; xx++)
                    {
                        byte    *dot = dest + xx;

                        *dot = tinttab60[color1 + *dot];

                        if (height == 1)
                            *dot = tinttab60[*dot];
                        else if (height == 2)
                            *dot = tinttab30[*dot];

                        if (highlight)
                            *dot = tinttab15[(nearestwhite << 8) + *dot];
                    }
            }

            source++;
            dest += SCREENWIDTH;
            height++;
        }
    }
}

bool V_IsEmptyPatch(patch_t *patch)
{
    const int   width = LITTLESHORT(patch->width);

    for (int col = 0; col < width; col++)
    {
        column_t    *column = (column_t *)((byte *)patch + LITTLELONG(patch->columnoffset[col]));

        // step through the posts in a column
        while (column->topdelta != 0xFF)
        {
            if (column->length)
                return false;

            column = (column_t *)((byte *)column + 4);
        }
    }

    return true;
}

void V_DrawPatchToTempScreen(int x, int y, patch_t *patch, byte *cr, int screenwidth)
{
    byte        *desttop;
    const int   width = LITTLESHORT(patch->width) << FRACBITS;

    x -= LITTLESHORT(patch->leftoffset);
    y -= LITTLESHORT(patch->topoffset);

    desttop = &tempscreen[((y * DY) >> FRACBITS) * screenwidth + ((x * DX) >> FRACBITS)];

    for (int col = 0; col < width; col += DXI, desttop++)
    {
        column_t    *column = (column_t *)((byte *)patch + LITTLELONG(patch->columnoffset[col >> FRACBITS]));

        // step through the posts in a column
        while (column->topdelta != 0xFF)
        {
            const byte  *source = (byte *)column + 3;
            byte        *dest = &desttop[((column->topdelta * DY) >> FRACBITS) * screenwidth];
            const byte  length = column->length;
            int         count = (length * DY) >> FRACBITS;
            int         srccol = 0;

            while (count-- > 0)
            {
                *dest = cr[source[srccol >> FRACBITS]];
                dest += screenwidth;

                if (!vanilla)
                    *(dest + screenwidth + 2) = nearestblack;

                srccol += DYI;
            }

            column = (column_t *)((byte *)column + length + 4);
        }
    }
}

void V_DrawAltHUDText(int x, int y, byte *screen, patch_t *patch,
    bool italics, int color, int shadowcolor, int screenwidth, const byte *tinttab)
{
    byte        *desttop = &screen[y * screenwidth + x];
    const int   width = LITTLESHORT(patch->width);
    const int   italicize[] = { 2, 2, 2, 1, 1, 1, 1, 0, 0, 0, 0, -1, -1, -1 };

    for (int col = 0; col < width; col++, desttop++)
    {
        column_t    *column = (column_t *)((byte *)patch + LITTLELONG(patch->columnoffset[col]));
        int         topdelta;
        const byte  length = column->length;

        // step through the posts in a column
        while ((topdelta = column->topdelta) != 0xFF)
        {
            byte    *source = (byte *)column + 3;
            byte    *dest = &desttop[topdelta * screenwidth];
            bool    shadow = false;

            for (int i = 0; i < length; i++)
            {
                if (*source++)
                {
                    byte    *dot = dest;

                    if (italics)
                        dot += italicize[i];

                    *dot = color;
                    shadow = true;
                }
                else if (shadow && shadowcolor != -1)
                {
                    if (italics)
                        *(dest + italicize[i]) = shadowcolor;
                    else
                        *dest = shadowcolor;

                    shadow = false;
                }

                dest += screenwidth;
            }

            if (shadow && shadowcolor != -1)
            {
                if (italics)
                    *(dest + italicize[length - 1]) = shadowcolor;
                else
                    *dest = shadowcolor;
            }

            column = (column_t *)((byte *)column + length + 4);
        }
    }
}

void V_DrawTranslucentAltHUDText(int x, int y, byte *screen, patch_t *patch,
    bool italics, int color, int shadowcolor, int screenwidth, const byte *tinttab)
{
    byte        *desttop = &screen[y * screenwidth + x];
    const int   width = LITTLESHORT(patch->width);
    const int   italicize[] = { 2, 2, 2, 1, 1, 1, 1, 0, 0, 0, 0, -1, -1, -1 };

    for (int col = 0; col < width; col++, desttop++)
    {
        column_t    *column = (column_t *)((byte *)patch + LITTLELONG(patch->columnoffset[col]));
        int         topdelta;
        const byte  length = column->length;

        // step through the posts in a column
        while ((topdelta = column->topdelta) != 0xFF)
        {
            byte    *source = (byte *)column + 3;
            byte    *dest = &desttop[topdelta * screenwidth];
            bool    shadow = false;

            for (int i = 0; i < length; i++)
            {
                if (*source++)
                {
                    byte    *dot = dest;

                    if (italics)
                        dot += italicize[i];

                    *dot = tinttab[(color << 8) + *dot];
                    shadow = true;
                }
                else if (shadow && shadowcolor != -1)
                {
                    if (italics)
                        *(dest + italicize[i]) = black10[*(dest + italicize[i])];
                    else
                        *dest = black10[*dest];

                    shadow = false;
                }

                dest += screenwidth;
            }

            if (shadow && shadowcolor != -1)
            {
                if (italics)
                    *(dest + italicize[length - 1]) = black10[*(dest + italicize[length - 1])];
                else
                    *dest = black10[*dest];
            }

            column = (column_t *)((byte *)column + length + 4);
        }
    }
}

void V_BeginMenuElements(void)
{
    drawingmenuelements = true;
    memset(menushadowmask, 0, SCREENAREA);
    memset(menuelementmask, 0, SCREENAREA * sizeof(*menuelementmask));
    menushadowleft = SCREENWIDTH;
    menushadowright = -1;
    menushadowtop = SCREENHEIGHT;
    menushadowbottom = -1;
}

static void V_AddMenuShadow(int x, int y)
{
    if (x >= 0 && x < SCREENWIDTH && y >= 0 && y < SCREENHEIGHT)
    {
        menushadowmask[y * SCREENWIDTH + x] = 255;
        menushadowleft = MIN(menushadowleft, x);
        menushadowright = MAX(menushadowright, x);
        menushadowtop = MIN(menushadowtop, y);
        menushadowbottom = MAX(menushadowbottom, y);
    }
}

void V_EndMenuElements(bool dithered)
{
    static const int    kernel[7] = { 1, 2, 3, 4, 3, 2, 1 };
    static byte         dither[1024];
    static bool         ditherready;
    int                 left;
    int                 right;
    int                 top;
    int                 bottom;

    drawingmenuelements = false;

    if (!menushadow || menushadowright < menushadowleft)
        return;

    if (!dithered)
    {
        for (int y = menushadowtop; y <= menushadowbottom; y++)
            for (int x = menushadowleft; x <= menushadowright; x++)
            {
                const int   offset = y * SCREENWIDTH + x;

                if (menushadowmask[offset] && !menuelementmask[offset])
                    screens[0][offset] = black40[screens[0][offset]];
            }

        return;
    }

    if (!ditherready)
    {
        C_BuildDither(dither);
        ditherready = true;
    }

    left = MAX(0, menushadowleft - 3);
    right = MIN(SCREENWIDTH - 1, menushadowright + 3);
    top = MAX(0, menushadowtop - 3);
    bottom = MIN(SCREENHEIGHT - 1, menushadowbottom + 3);

    for (int y = top; y <= bottom; y++)
        for (int x = left; x <= right; x++)
        {
            int sum = 0;

            for (int k = -3; k <= 3; k++)
                if (x + k >= 0 && x + k < SCREENWIDTH)
                    sum += kernel[k + 3] * menushadowmask[y * SCREENWIDTH + x + k];

            menushadowblur[y * SCREENWIDTH + x] = (sum + 8) / 16;
        }

    for (int y = top; y <= bottom; y++)
        for (int x = left; x <= right; x++)
            if (!menuelementmask[y * SCREENWIDTH + x])
            {
                int sum = 0;
                int darkness;
                int shade;

                for (int k = -3; k <= 3; k++)
                    if (y + k >= top && y + k <= bottom)
                        sum += kernel[k + 3] * menushadowblur[(y + k) * SCREENWIDTH + x];

                darkness = (sum * 20 + 127) / 255;
                shade = (darkness >> 4) + ((darkness & 15) > dither[(x & 31) | ((y & 31) << 5)]);

                if (shade)
                {
                    byte    *dest = &screens[0][y * SCREENWIDTH + x];

                    *dest = colormaps[0][shade * 256 + *dest];
                }
            }
}

void V_DrawMenuPatch(int x, int y, patch_t *patch, bool highlight, int shadowwidth)
{
    const int   width = LITTLESHORT(patch->width) << FRACBITS;
    int         top;
    int         screenx;

    x += WIDESCREENDELTA - LITTLESHORT(patch->leftoffset);
    y -= LITTLESHORT(patch->topoffset);

    top = (y * DY) >> FRACBITS;
    screenx = (x * DX) >> FRACBITS;

    for (int col = 0, i = 0; col < width; col += DXI, i++)
    {
        const int   currentx = screenx + i;

        if (currentx >= SCREENWIDTH)
            break;

        if (currentx + 2 < 0)
            continue;

        column_t    *column = (column_t *)((byte *)patch + LITTLELONG(patch->columnoffset[col >> FRACBITS]));

        // step through the posts in a column
        while (column->topdelta != 0xFF)
        {
            const byte  *source = (byte *)column + 3;
            const byte  length = column->length;
            int         currenty = top + ((column->topdelta * DY) >> FRACBITS);
            int         count = (length * DY) >> FRACBITS;
            int         srccol = 0;

            while (count-- > 0 && currenty < SCREENHEIGHT)
            {
                if (currenty >= 0 && currentx >= 0)
                {
                    const byte  dot = source[srccol >> FRACBITS];
                    byte        *dest = &screens[0][currenty * SCREENWIDTH + currentx];

                    *dest = V_GetMenuHighlightColor(dot, highlight);

                    if (drawingmenuelements)
                        menuelementmask[currenty * SCREENWIDTH + currentx] = true;
                }

                if (menushadow && i <= shadowwidth && currenty + 2 >= 0 && currenty + 2 < SCREENHEIGHT
                    && currentx + 2 < SCREENWIDTH)
                {
                    if (drawingmenuelements)
                        V_AddMenuShadow(currentx + 2, currenty + 2);
                    else
                    {
                        byte    *dot = &screens[0][(currenty + 2) * SCREENWIDTH + currentx + 2];

                        if (*dot != BROWN1 && *dot != BROWN2)
                            *dot = black40[*dot];
                    }
                }

                currenty++;
                srccol += DYI;
            }

            column = (column_t *)((byte *)column + length + 4);
        }
    }
}

void V_DrawBigFontPatch(int x, int y, patch_t *patch, bool highlight, int shadowwidth)
{
    if (drawingmenuelements)
    {
        V_DrawMenuPatch(x, y, patch, highlight, shadowwidth);
        return;
    }

    byte        *desttop;
    const int   width = LITTLESHORT(patch->width) << FRACBITS;
    int         startx = x;

    x += WIDESCREENDELTA - LITTLESHORT(patch->leftoffset);
    y -= LITTLESHORT(patch->topoffset);

    desttop = &tempscreen[((y * DY) >> FRACBITS) * SCREENWIDTH + ((x * DX) >> FRACBITS)];

    for (int col = 0, i = 0; col < width; col += DXI, i++, desttop++)
    {
        column_t    *column = (column_t *)((byte *)patch + LITTLELONG(patch->columnoffset[col >> FRACBITS]));
        const int   currentx = ((startx * DX) >> FRACBITS) + i;

        if (currentx + WIDESCREENDELTA * 2 >= SCREENWIDTH)
            break;

        // step through the posts in a column
        while (column->topdelta != 0xFF)
        {
            const byte  *source = (byte *)column + 3;
            byte        *dest = &desttop[((column->topdelta * DY) >> FRACBITS) * SCREENWIDTH];
            const byte  length = column->length;
            int         count = (length * DY) >> FRACBITS;
            int         srccol = 0;

            while (count-- > 0)
            {
                const int   height = (((y + column->topdelta + length) * DY) >> FRACBITS) - count;

                if (height > 0)
                {
                    const byte  dot = source[srccol >> FRACBITS];

                    *dest = V_GetMenuHighlightColor(dot, highlight);
                }

                dest += SCREENWIDTH;

                if (menushadow && height + 2 > 0 && i <= shadowwidth && currentx + 2 < SCREENWIDTH)
                {
                    byte    *dot = dest + SCREENWIDTH + 2;

                    if (*dot != BROWN1 && *dot != BROWN2)
                        *dot = PINK2;
                }

                srccol += DYI;
            }

            column = (column_t *)((byte *)column + length + 4);
        }
    }
}

void V_DrawHelpPatch(patch_t *patch)
{
    byte        *desttop = &screens[0][((WIDESCREENDELTA * DX) >> FRACBITS)];
    const int   width = LITTLESHORT(patch->width) << FRACBITS;

    for (int col = 0; col < width; col += DXI, desttop++)
    {
        column_t    *column = (column_t *)((byte *)patch + LITTLELONG(patch->columnoffset[col >> FRACBITS]));

        // step through the posts in a column
        while (column->topdelta != 0xFF)
        {
            const byte  *source = (byte *)column + 3;
            byte        *dest = &desttop[((column->topdelta * DY) >> FRACBITS) * SCREENWIDTH];
            const byte  length = column->length;
            int         count = (length * DY) >> FRACBITS;
            int         srccol = 0;

            while (count-- > 0)
            {
                byte    *dot;

                *dest = nearestcolors[source[srccol >> FRACBITS]];
                dest += SCREENWIDTH;
                dot = dest + SCREENWIDTH + 2;
                *dot = black40[*dot];
                srccol += DYI;
            }

            column = (column_t *)((byte *)column + length + 4);
        }
    }
}

void V_DrawSmallHUDPatch(int x, int y, patch_t *patch, const byte *tinttab)
{
    byte        *desttop = &screens[0][y * SCREENWIDTH + x];
    const int   width = LITTLESHORT(patch->width);

    for (int col = 0; col < width; col++, desttop++)
    {
        column_t    *column = (column_t *)((byte *)patch + LITTLELONG(patch->columnoffset[col]));

        // step through the posts in a column
        while (column->topdelta != 0xFF)
        {
            byte        *source = (byte *)column + 3;
            byte        *dest = &desttop[column->topdelta * SCREENWIDTH];
            const byte  length = column->length;
            byte        count = length;

            while (count-- > 0)
            {
                *dest = *source++;
                dest += SCREENWIDTH;
            }

            column = (column_t *)((byte *)column + length + 4);
        }
    }
}

void V_DrawBigHUDPatch(int x, int y, patch_t *patch, const byte *tinttab)
{
    int         col = 0;
    const int   width = LITTLESHORT(patch->width) << FRACBITS;
    int         screenx;

    x += WIDESCREENDELTA;

    if ((screenx = (x * DX) >> FRACBITS) < 0)
    {
        col += DXI * -screenx;
        screenx = 0;
    }

    for (; col < width && screenx < SCREENWIDTH; col += DXI, screenx++)
    {
        column_t    *column = (column_t *)((byte *)patch + LITTLELONG(patch->columnoffset[col >> FRACBITS]));

        // step through the posts in a column
        while (column->topdelta != 0xFF)
        {
            const byte  *source = (byte *)column + 3;
            const byte  length = column->length;
            const int   top = ((y + column->topdelta) * DY) >> FRACBITS;
            const int   count = (length * DY) >> FRACBITS;
            const int   cliptop = MAX(0, top);
            const int   clipbottom = MIN(SCREENHEIGHT, top + count);

            if (cliptop < clipbottom)
            {
                byte    *dest = &screens[0][cliptop * SCREENWIDTH + screenx];
                int     srccol = (cliptop - top) * DYI;

                for (int row = cliptop; row < clipbottom; row++)
                {
                    *dest = source[srccol >> FRACBITS];
                    dest += SCREENWIDTH;
                    srccol += DYI;
                }
            }

            column = (column_t *)((byte *)column + length + 4);
        }
    }
}

void V_SetHUDNumberShadow(patch_t *patch, const bool replaced)
{
    const int   width = LITTLESHORT(patch->width);

    bighudnumbergray = replaced;

    for (int col = 0; col < width; col++)
    {
        column_t    *column = (column_t *)((byte *)patch + LITTLELONG(patch->columnoffset[col]));

        while (column->topdelta != 0xFF)
        {
            const byte  *source = (byte *)column + 3;

            for (int row = 0; row < column->length; row++)
                if (source[row] == DARKGRAY3)
                {
                    bighudnumbershadow = true;
                    return;
                }

            column = (column_t *)((byte *)column + column->length + 4);
        }
    }
}

void V_SetHUDNumberTranslation(const byte *translation)
{
    hudnumbertranslation = translation;
}

static byte V_TranslateHUDNumberDot(const byte dot)
{
    return (hudnumbertranslation && !V_IsNumberShadow(dot, hudnumbertranslation) ? hudnumbertranslation[dot] : dot);
}

static void V_DrawBigHUDPatchInternal(int x, int y, patch_t *patch, const bool translucent,
    const bool number, const bool highlight, const byte *tinttab)
{
    int         col = 0;
    const int   width = LITTLESHORT(patch->width) << FRACBITS;
    const bool  shadow = (!number || (r_hud_translucency && !bighudnumbershadow));
    int         screenx;

    x += WIDESCREENDELTA;

    if ((screenx = (x * DX) >> FRACBITS) < 0)
    {
        col += DXI * -screenx;
        screenx = 0;
    }

    for (; col < width && screenx < SCREENWIDTH; col += DXI, screenx++)
    {
        column_t    *column = (column_t *)((byte *)patch + LITTLELONG(patch->columnoffset[col >> FRACBITS]));

        while (column->topdelta != 0xFF)
        {
            const byte  *source = (byte *)column + 3;
            const byte  length = column->length;
            const int   top = ((y + column->topdelta) * DY) >> FRACBITS;
            const int   count = (length * DY) >> FRACBITS;
            const int   cliptop = MAX(0, top);
            const int   clipbottom = MIN(SCREENHEIGHT, top + count);

            if (cliptop < clipbottom)
            {
                byte    *dest = &screens[0][cliptop * SCREENWIDTH + screenx];
                int     srccol = (cliptop - top) * DYI;

                for (int row = cliptop; row < clipbottom; row++)
                {
                    const byte  original = source[srccol >> FRACBITS];
                    const byte  dot = (number ? V_TranslateHUDNumberDot(original) : original);
                    const bool  numbershadow = (number && V_IsNumberShadow(original, hudnumbertranslation));

                    if (shadow && row + 2 < SCREENHEIGHT && screenx + 2 < SCREENWIDTH)
                        *(dest + 2 * SCREENWIDTH + 2) = tinttab33[*(dest + 2 * SCREENWIDTH + 2)];

                    if (translucent)
                        *dest = (numbershadow ? (bighudnumbergray ? dot : tinttab33[*dest]) :
                            (highlight ? white5[dot] : (tinttab ? tinttab[(dot << 8) + *dest] :
                            tinttab75[(dot << 8) + *dest])));
                    else
                        *dest = (highlight && (number ? !numbershadow : dot != DARKGRAY3) ? white5[dot] : dot);

                    dest += SCREENWIDTH;
                    srccol += DYI;
                }
            }

            column = (column_t *)((byte *)column + length + 4);
        }
    }
}

void V_DrawTranslucentBigHUDPatch(int x, int y, patch_t *patch, const byte *tinttab)
{
    V_DrawBigHUDPatchInternal(x, y, patch, true, false, false, tinttab);
}

void V_DrawBigHUDNumberPatch(int x, int y, patch_t *patch, const byte *tinttab)
{
    V_DrawBigHUDPatchInternal(x, y, patch, false, true, false, tinttab);
}

void V_DrawHighlightedBigHUDNumberPatch(int x, int y, patch_t *patch, const byte *tinttab)
{
    V_DrawBigHUDPatchInternal(x, y, patch, false, true, true, tinttab);
}

void V_DrawTranslucentBigHUDNumberPatch(int x, int y, patch_t *patch, const byte *tinttab)
{
    V_DrawBigHUDPatchInternal(x, y, patch, true, true, false, tinttab);
}

void V_DrawTranslucentHighlightedBigHUDNumberPatch(int x, int y, patch_t *patch, const byte *tinttab)
{
    V_DrawBigHUDPatchInternal(x, y, patch, true, true, true, tinttab);
}

void V_DrawSmallHUDNumberPatch(int x, int y, patch_t *patch, const byte *tinttab)
{
    byte        *desttop = &screens[0][y * SCREENWIDTH + x];
    const int   width = LITTLESHORT(patch->width);

    for (int col = 0; col < width; col++, desttop++)
    {
        column_t    *column = (column_t *)((byte *)patch + LITTLELONG(patch->columnoffset[col]));

        while (column->topdelta != 0xFF)
        {
            const byte  *source = (byte *)column + 3;
            byte        *dest = &desttop[column->topdelta * SCREENWIDTH];
            const byte  length = column->length;
            byte        count = length;

            while (count-- > 0)
            {
                if (r_hud_translucency && !bighudnumbershadow && dest - screens[0] + SCREENWIDTH + 1 < SCREENAREA)
                    *(dest + SCREENWIDTH + 1) = tinttab33[*(dest + SCREENWIDTH + 1)];

                *dest++ = V_TranslateHUDNumberDot(*source++);
                dest += SCREENWIDTH - 1;
            }

            column = (column_t *)((byte *)column + length + 4);
        }
    }
}

void V_DrawHighlightedSmallHUDNumberPatch(int x, int y, patch_t *patch, const byte *tinttab)
{
    byte        *desttop = &screens[0][y * SCREENWIDTH + x];
    const int   width = LITTLESHORT(patch->width);

    for (int col = 0; col < width; col++, desttop++)
    {
        column_t    *column = (column_t *)((byte *)patch + LITTLELONG(patch->columnoffset[col]));

        // step through the posts in a column
        while (column->topdelta != 0xFF)
        {
            byte        *source = (byte *)column + 3;
            byte        *dest = &desttop[column->topdelta * SCREENWIDTH];
            const byte  length = column->length;
            byte        count = length;

            while (count-- > 0)
            {
                const byte  dot = *source++;

                if (r_hud_translucency && !bighudnumbershadow && dest - screens[0] + SCREENWIDTH + 1 < SCREENAREA)
                    *(dest + SCREENWIDTH + 1) = tinttab33[*(dest + SCREENWIDTH + 1)];

                *dest = (V_IsNumberShadow(dot, hudnumbertranslation) ? dot : white5[V_TranslateHUDNumberDot(dot)]);
                dest += SCREENWIDTH;
            }

            column = (column_t *)((byte *)column + length + 4);
        }
    }
}

void V_DrawTranslucentHighlightedSmallHUDNumberPatch(int x, int y, patch_t *patch, const byte *tinttab)
{
    byte        *desttop = &screens[0][y * SCREENWIDTH + x];
    const int   width = LITTLESHORT(patch->width);

    for (int col = 0; col < width; col++, desttop++)
    {
        column_t    *column = (column_t *)((byte *)patch + LITTLELONG(patch->columnoffset[col]));

        // step through the posts in a column
        while (column->topdelta != 0xFF)
        {
            byte        *source = (byte *)column + 3;
            byte        *dest = &desttop[column->topdelta * SCREENWIDTH];
            const byte  length = column->length;
            byte        count = length;

            while (count-- > 0)
            {
                const byte  dot = *source++;

                if (r_hud_translucency && !bighudnumbershadow && dest - screens[0] + SCREENWIDTH + 1 < SCREENAREA)
                    *(dest + SCREENWIDTH + 1) = tinttab33[*(dest + SCREENWIDTH + 1)];

                *dest = (V_IsNumberShadow(dot, hudnumbertranslation) ? (bighudnumbergray ? dot : tinttab33[*dest]) :
                    white5[V_TranslateHUDNumberDot(dot)]);
                dest += SCREENWIDTH;
            }

            column = (column_t *)((byte *)column + length + 4);
        }
    }
}

void V_DrawTranslucentSmallHUDPatch(int x, int y, patch_t *patch, const byte *tinttab)
{
    byte        *desttop = &screens[0][y * SCREENWIDTH + x];
    const int   width = LITTLESHORT(patch->width);

    for (int col = 0; col < width; col++, desttop++)
    {
        column_t    *column = (column_t *)((byte *)patch + LITTLELONG(patch->columnoffset[col]));

        // step through the posts in a column
        while (column->topdelta != 0xFF)
        {
            byte        *source = (byte *)column + 3;
            byte        *dest = &desttop[column->topdelta * SCREENWIDTH];
            const byte  length = column->length;
            byte        count = length;

            while (count-- > 0)
            {
                *dest = tinttab[(*source++ << 8) + *dest];
                dest += SCREENWIDTH;
            }

            *dest = tinttab33[*dest];

            column = (column_t *)((byte *)column + length + 4);
        }
    }
}

void V_DrawTranslucentSmallHUDNumberPatch(int x, int y, patch_t *patch, const byte *tinttab)
{
    byte        *desttop = &screens[0][y * SCREENWIDTH + x];
    const int   width = LITTLESHORT(patch->width);

    for (int col = 0; col < width; col++, desttop++)
    {
        column_t    *column = (column_t *)((byte *)patch + LITTLELONG(patch->columnoffset[col]));

        // step through the posts in a column
        while (column->topdelta != 0xFF)
        {
            byte        *source = (byte *)column + 3;
            byte        *dest = &desttop[column->topdelta * SCREENWIDTH];
            const byte  length = column->length;
            byte        count = length;

            while (count-- > 0)
            {
                const byte  dot = *source++;

                if (r_hud_translucency && !bighudnumbershadow && dest - screens[0] + SCREENWIDTH + 1 < SCREENAREA)
                    *(dest + SCREENWIDTH + 1) = tinttab33[*(dest + SCREENWIDTH + 1)];

                *dest = (V_IsNumberShadow(dot, hudnumbertranslation) ? (bighudnumbergray ? dot : tinttab33[*dest]) :
                    tinttab[(V_TranslateHUDNumberDot(dot) << 8) + *dest]);
                dest += SCREENWIDTH;
            }

            column = (column_t *)((byte *)column + length + 4);
        }
    }
}

void V_DrawAltHUDPatch(int x, int y, patch_t *patch, int from, int to, const byte *tinttab, int shadowcolor)
{
    const int   width = LITTLESHORT(patch->width);
    byte        *desttop;

    x -= LITTLESHORT(patch->leftoffset);
    y -= LITTLESHORT(patch->topoffset);

    desttop = &screens[0][y * SCREENWIDTH + x];

    for (int col = 0; col < width; col++, desttop++)
    {
        column_t    *column = (column_t *)((byte *)patch + LITTLELONG(patch->columnoffset[col]));

        // step through the posts in a column
        while (column->topdelta != 0xFF)
        {
            byte        *source = (byte *)column + 3;
            byte        *dest = &desttop[column->topdelta * SCREENWIDTH];
            const byte  length = column->length;
            byte        count = length;
            byte        dot = 0;

            while (count-- > 0)
            {
                if ((dot = *source++) == from)
                    *dest = to;
                else if (dot)
                    *dest = nearestcolors[dot];

                dest += SCREENWIDTH;
            }

            column = (column_t *)((byte *)column + length + 4);

            if (shadowcolor != -1 && dot != DARKGRAY1)
                *dest = shadowcolor;
        }
    }
}

void V_DrawTranslucentAltHUDPatch(int x, int y, patch_t *patch, int from, int to, const byte *tinttab, int shadowcolor)
{
    const int   width = LITTLESHORT(patch->width);
    byte        *desttop;

    x -= LITTLESHORT(patch->leftoffset);
    y -= LITTLESHORT(patch->topoffset);

    desttop = &screens[0][y * SCREENWIDTH + x];

    if (tinttab)
        to <<= 8;

    for (int col = 0; col < width; col++, desttop++)
    {
        column_t    *column = (column_t *)((byte *)patch + LITTLELONG(patch->columnoffset[col]));

        // step through the posts in a column
        while (column->topdelta != 0xFF)
        {
            byte        *source = (byte *)column + 3;
            byte        *dest = &desttop[column->topdelta * SCREENWIDTH];
            const byte  length = column->length;
            byte        count = length;
            byte        dot = 0;

            while (count-- > 0)
            {
                if ((dot = *source++) == from)
                    *dest = (tinttab ? tinttab[to + *dest] : to);
                else if (dot == DARKGRAY1)
                    *dest = tinttab20[(nearestwhite << 8) + *dest];
                else if (dot)
                {
                    if (from == -1)
                        *dest = tinttab20[(nearestwhite << 8) + *dest];
                    else if (tinttab)
                        *dest = tinttab[(nearestcolors[dot] << 8) + *dest];
                }

                dest += SCREENWIDTH;
            }

            column = (column_t *)((byte *)column + length + 4);

            if (shadowcolor != -1 && dot != DARKGRAY1)
                *dest = black10[*dest];
        }
    }
}

void V_DrawAltHUDWeaponPatch(int x, int y, patch_t *patch, int color, int shadowcolor, const byte *tinttab)
{
    const int   width = LITTLESHORT(patch->width);
    byte        *desttop = &screens[0][y * SCREENWIDTH + x + width];

    for (int col = 0; col < width; col++, desttop--)
    {
        column_t    *column = (column_t *)((byte *)patch + LITTLELONG(patch->columnoffset[col]));
        int         yy = y;

        if (x + width - col >= SCREENWIDTH)
            continue;

        // step through the posts in a column
        while (column->topdelta != 0xFF)
        {
            byte        *dest = &desttop[column->topdelta * SCREENWIDTH];
            const byte  length = column->length;
            byte        count = length;

            while (count-- > 0)
            {
                *dest = color;
                dest += SCREENWIDTH;

                if (++yy == SCREENHEIGHT)
                    break;
            }

            column = (column_t *)((byte *)column + length + 4);

            if (shadowcolor != -1)
                *dest = shadowcolor;
        }
    }
}

void V_DrawTranslucentAltHUDWeaponPatch(int x, int y, patch_t *patch, int color, int shadowcolor, const byte *tinttab)
{
    const int   width = LITTLESHORT(patch->width);
    byte        *desttop = &screens[0][y * SCREENWIDTH + x + width];

    for (int col = 0; col < width; col++, desttop--)
    {
        column_t    *column = (column_t *)((byte *)patch + LITTLELONG(patch->columnoffset[col]));
        int         yy = y;

        if (x + width - col >= SCREENWIDTH)
            continue;

        // step through the posts in a column
        while (column->topdelta != 0xFF)
        {
            byte        *dest = &desttop[column->topdelta * SCREENWIDTH];
            const byte  length = column->length;
            byte        count = length;

            while (count-- > 0)
            {
                *dest = tinttab[(color << 8) + *dest];
                dest += SCREENWIDTH;

                if (++yy == SCREENHEIGHT - 1)
                    break;
            }

            column = (column_t *)((byte *)column + length + 4);
            *dest = black10[*dest];
        }
    }
}

void V_DrawTranslucentRedPatch(int x, int y, patch_t *patch)
{
    byte        *desttop;
    const int   width = LITTLESHORT(patch->width) << FRACBITS;

    x += WIDESCREENDELTA - LITTLESHORT(patch->leftoffset);
    y -= LITTLESHORT(patch->topoffset);

    desttop = &screens[0][((y * DY) >> FRACBITS) * SCREENWIDTH + ((x * DX) >> FRACBITS)];

    for (int col = 0; col < width; col += DXI, desttop++)
    {
        column_t    *column = (column_t *)((byte *)patch + LITTLELONG(patch->columnoffset[col >> FRACBITS]));

        // step through the posts in a column
        while (column->topdelta != 0xFF)
        {
            const byte  *source = (byte *)column + 3;
            byte        *dest = &desttop[((column->topdelta * DY) >> FRACBITS) * SCREENWIDTH];
            const byte  length = column->length;
            int         count = (length * DY) >> FRACBITS;
            int         srccol = 0;

            while (count-- > 0)
            {
                *dest = tinttabred[(*dest << 8) + source[srccol >> FRACBITS]];
                dest += SCREENWIDTH;
                srccol += DYI;
            }

            column = (column_t *)((byte *)column + length + 4);
        }
    }
}

//
// V_DrawFlippedPatch
//
// The co-ordinates for this procedure are always based upon a
// 320x200 screen and multiplies the size of the patch by the
// scaledwidth and scaledheight. The purpose of this is to produce
// a clean and undistorted patch upon the screen, The scaled screen
// size is based upon the nearest whole number ratio from the
// current screen size to 320x200.
//
// This Procedure flips the patch horizontally.
//
void V_DrawFlippedPatch(int x, int y, patch_t *patch)
{
    byte        *desttop;
    const int   width = LITTLESHORT(patch->width) << FRACBITS;

    x += WIDESCREENDELTA - LITTLESHORT(patch->leftoffset);
    y -= LITTLESHORT(patch->topoffset);

    desttop = &screens[0][((y * DY) >> FRACBITS) * SCREENWIDTH + ((x * DX) >> FRACBITS)];

    for (int col = 0; col < width; col += DXI, desttop++)
    {
        column_t    *column = (column_t *)((byte *)patch
                        + LITTLELONG(patch->columnoffset[LITTLESHORT(patch->width) - 1 - (col >> FRACBITS)]));

        // step through the posts in a column
        while (column->topdelta != 0xFF)
        {
            const byte  *source = (byte *)column + 3;
            byte        *dest = &desttop[((column->topdelta * DY) >> FRACBITS) * SCREENWIDTH];
            const byte  length = column->length;
            int         count = (length * DY) >> FRACBITS;
            int         srccol = 0;

            while (count-- > 0)
            {
                *dest = source[srccol >> FRACBITS];
                dest += SCREENWIDTH;
                srccol += DYI;
            }

            column = (column_t *)((byte *)column + length + 4);
        }
    }
}

void V_DrawFlippedShadowPatch(int x, int y, patch_t *patch)
{
    byte        *desttop;
    const int   width = LITTLESHORT(patch->width) << FRACBITS;
    const int   black = (nearestblack << 8);
    const byte  *body = &tinttab40[black];
    const byte  *edge = &tinttab25[black];

    x += WIDESCREENDELTA - LITTLESHORT(patch->leftoffset);
    y -= LITTLESHORT(patch->topoffset) / 10;

    desttop = &screens[0][(((y + 3) * DY) >> FRACBITS) * SCREENWIDTH + ((x * DX) >> FRACBITS)];

    for (int col = 0; col < width; col += DXI, desttop++)
    {
        column_t    *column = (column_t *)((byte *)patch
                        + LITTLELONG(patch->columnoffset[LITTLESHORT(patch->width) - 1 - (col >> FRACBITS)]));

        // step through the posts in a column
        while (column->topdelta != 0xFF)
        {
            byte        *dest = &desttop[((column->topdelta * DY / 10) >> FRACBITS) * SCREENWIDTH];
            const byte  length = column->length;
            int         count = ((length * DY / 10) >> FRACBITS) + 1;

            if (count == 1)
                *dest = edge[*dest];
            else if (count == 2)
            {
                *dest = edge[*dest];
                dest += SCREENWIDTH;
                *dest = edge[*dest];
            }
            else
            {
                count--;
                *dest = edge[*dest];
                dest += SCREENWIDTH;

                while (--count)
                {
                    *dest = body[*dest];
                    dest += SCREENWIDTH;
                }

                *dest = edge[*dest];
            }

            column = (column_t *)((byte *)column + length + 4);
        }
    }
}

void V_DrawFlippedSolidShadowPatch(int x, int y, patch_t *patch)
{
    byte        *desttop;
    const int   width = LITTLESHORT(patch->width) << FRACBITS;

    x += WIDESCREENDELTA - LITTLESHORT(patch->leftoffset);
    y -= LITTLESHORT(patch->topoffset) / 10;

    desttop = &screens[0][(((y + 3) * DY) >> FRACBITS) * SCREENWIDTH + ((x * DX) >> FRACBITS)];

    for (int col = 0; col < width; col += DXI, desttop++)
    {
        column_t    *column = (column_t *)((byte *)patch
                        + LITTLELONG(patch->columnoffset[LITTLESHORT(patch->width) - 1 - (col >> FRACBITS)]));

        // step through the posts in a column
        while (column->topdelta != 0xFF)
        {
            byte        *dest = &desttop[((column->topdelta * DY / 10) >> FRACBITS) * SCREENWIDTH];
            const byte  length = column->length;
            int         count = ((length * DY / 10) >> FRACBITS) + 1;

            while (--count)
            {
                *dest = nearestblack;
                dest += SCREENWIDTH;
            }

            *dest = nearestblack;
            column = (column_t *)((byte *)column + length + 4);
        }
    }
}

void V_DrawFlippedSpectreShadowPatch(int x, int y, patch_t *patch)
{
    byte        *desttop;
    const int   width = LITTLESHORT(patch->width) << FRACBITS;

    x += WIDESCREENDELTA - LITTLESHORT(patch->leftoffset);
    y -= LITTLESHORT(patch->topoffset) / 10;

    desttop = &screens[0][(((y + 3) * DY) >> FRACBITS) * SCREENWIDTH + ((x * DX) >> FRACBITS)];

    for (int col = 0; col < width; col += DXI, desttop++)
    {
        column_t    *column = (column_t *)((byte *)patch
                        + LITTLELONG(patch->columnoffset[LITTLESHORT(patch->width) - 1 - (col >> FRACBITS)]));

        // step through the posts in a column
        while (column->topdelta != 0xFF)
        {
            byte        *dest = &desttop[((column->topdelta * DY / 10) >> FRACBITS) * SCREENWIDTH];
            const byte  length = column->length;
            int         count = ((length * DY / 10) >> FRACBITS) + 1;

            dest += SCREENWIDTH;

            while (--count)
            {
                *dest = black25[*dest];
                dest += SCREENWIDTH;
            }

            column = (column_t *)((byte *)column + length + 4);
        }
    }
}

void V_DrawFlippedTranslucentRedPatch(int x, int y, patch_t *patch)
{
    byte        *desttop;
    const int   width = LITTLESHORT(patch->width) << FRACBITS;

    x += WIDESCREENDELTA - LITTLESHORT(patch->leftoffset);
    y -= LITTLESHORT(patch->topoffset);

    desttop = &screens[0][((y * DY) >> FRACBITS) * SCREENWIDTH + ((x * DX) >> FRACBITS)];

    for (int col = 0; col < width; col += DXI, desttop++)
    {
        column_t    *column = (column_t *)((byte *)patch
                        + LITTLELONG(patch->columnoffset[LITTLESHORT(patch->width) - 1 - (col >> FRACBITS)]));

        // step through the posts in a column
        while (column->topdelta != 0xFF)
        {
            const byte  *source = (byte *)column + 3;
            byte        *dest = &desttop[((column->topdelta * DY) >> FRACBITS) * SCREENWIDTH];
            const byte  length = column->length;
            int         count = (length * DY) >> FRACBITS;
            int         srccol = 0;

            while (count-- > 0)
            {
                *dest = tinttabred[(*dest << 8) + source[srccol >> FRACBITS]];
                dest += SCREENWIDTH;
                srccol += DYI;
            }

            column = (column_t *)((byte *)column + length + 4);
        }
    }
}

void V_DrawFuzzPatch(int x, int y, patch_t *patch)
{
    byte        *desttop;
    int         lastsourcecol = -1;
    int         lastfuzzpos = 0;
    const int   width = LITTLESHORT(patch->width) << FRACBITS;

    x += WIDESCREENDELTA - LITTLESHORT(patch->leftoffset);
    y -= LITTLESHORT(patch->topoffset);

    fuzz1pos = 0;

    desttop = &screens[0][((y * DY) >> FRACBITS) * SCREENWIDTH + ((x * DX) >> FRACBITS)];

    for (int col = 0; col < width; col += DXI, desttop++)
    {
        const int   sourcecol = col >> FRACBITS;
        const bool  duplicate = (sourcecol == lastsourcecol);
        int         fuzzpos = (duplicate ? lastfuzzpos : fuzz1pos);
        column_t    *column = (column_t *)((byte *)patch + LITTLELONG(patch->columnoffset[sourcecol]));

        while (column->topdelta != 0xFF)
        {
            byte        *dest = &desttop[((column->topdelta * DY) >> FRACBITS) * SCREENWIDTH];
            const byte  length = column->length;
            int         count = (length * DY) >> FRACBITS;

            while (count-- > 0)
            {
                if (count & 1)
                {
                    fuzzpos++;

                    if (!duplicate && !menuactive && !consoleactive && !paused)
                        fuzz1table[fuzzpos] = FUZZ1(-1, 1);
                }

                *dest = fullcolormap[6 * 256 + dest[fuzz1table[fuzzpos]]];
                dest += SCREENWIDTH;
            }

            column = (column_t *)((byte *)column + length + 4);
        }

        if (!duplicate)
        {
            lastsourcecol = sourcecol;
            lastfuzzpos = fuzz1pos;
            fuzz1pos = fuzzpos;
        }
    }
}

void V_DrawFlippedFuzzPatch(int x, int y, patch_t *patch)
{
    byte                *desttop;
    int                 lastsourcecol = -1;
    int                 lastfuzzpos = 0;
    const int           columns = LITTLESHORT(patch->width);
    const int           step = DXI;
    unsigned int        width;

    if (columns <= 0 || columns > (int)arrlen(patch->columnoffset) || step <= 0)
        return;

    width = (unsigned int)columns << FRACBITS;

    x += WIDESCREENDELTA - LITTLESHORT(patch->leftoffset);
    y -= LITTLESHORT(patch->topoffset);

    fuzz1pos = 0;

    desttop = &screens[0][((y * DY) >> FRACBITS) * SCREENWIDTH + ((x * DX) >> FRACBITS)];

    for (unsigned int col = 0; col < width; col += step, desttop++)
    {
        const int   sourcecol = (width - 1 - col) >> FRACBITS;
        const bool  duplicate = (sourcecol == lastsourcecol);
        int         fuzzpos = (duplicate ? lastfuzzpos : fuzz1pos);
        column_t    *column = (column_t *)((byte *)patch + LITTLELONG(patch->columnoffset[sourcecol]));

        while (column->topdelta != 0xFF)
        {
            byte        *dest = &desttop[((column->topdelta * DY) >> FRACBITS) * SCREENWIDTH];
            const byte  length = column->length;
            int         count = (length * DY) >> FRACBITS;

            while (count-- > 0)
            {
                if (count & 1)
                {
                    fuzzpos++;

                    if (!duplicate && !menuactive && !consoleactive && !paused)
                        fuzz1table[fuzzpos] = FUZZ1(-1, 1);
                }

                *dest = fullcolormap[6 * 256 + dest[fuzz1table[fuzzpos]]];
                dest += SCREENWIDTH;
            }

            column = (column_t *)((byte *)column + length + 4);
        }

        if (!duplicate)
        {
            lastsourcecol = sourcecol;
            lastfuzzpos = fuzz1pos;
            fuzz1pos = fuzzpos;
        }
    }
}

static const byte nogreen[256] =
{
    1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1
};

void V_DrawNoGreenPatchWithShadow(int x, int y, patch_t *patch)
{
    byte        *desttop;
    const int   width = LITTLESHORT(patch->width) << FRACBITS;

    x += WIDESCREENDELTA - LITTLESHORT(patch->leftoffset);
    y -= LITTLESHORT(patch->topoffset);

    desttop = &screens[0][((y * DY) >> FRACBITS) * SCREENWIDTH + ((x * DX) >> FRACBITS)];

    for (int col = 0; col < width; col += DXI, desttop++)
    {
        column_t    *column = (column_t *)((byte *)patch + LITTLELONG(patch->columnoffset[col >> FRACBITS]));

        // step through the posts in a column
        while (column->topdelta != 0xFF)
        {
            const byte  *source = (byte *)column + 3;
            byte        *dest = &desttop[((column->topdelta * DY) >> FRACBITS) * SCREENWIDTH];
            const byte  length = column->length;
            int         count = (length * DY) >> FRACBITS;
            int         srccol = 0;

            while (count-- > 0)
            {
                const byte  src = source[srccol >> FRACBITS];

                if (nogreen[src])
                {
                    *dest = src;

                    if (drawingmenuelements)
                    {
                        const int   offset = (int)(dest - screens[0]);

                        menuelementmask[offset] = true;

                        if (menushadow)
                            V_AddMenuShadow(offset % SCREENWIDTH + 2, offset / SCREENWIDTH + 2);
                    }
                    else
                    {
                        byte    *dot = dest + 2 * (size_t)SCREENWIDTH + 2;

                        if (*dot != BROWN1 && *dot != BROWN2)
                            *dot = black40[*dot];
                    }
                }

                dest += SCREENWIDTH;
                srccol += DYI;
            }

            column = (column_t *)((byte *)column + length + 4);
        }
    }
}

void V_DrawTranslucentNoGreenPatch(int x, int y, patch_t *patch)
{
    byte        *desttop;
    const int   width = LITTLESHORT(patch->width) << FRACBITS;

    x += WIDESCREENDELTA - LITTLESHORT(patch->leftoffset);
    y -= LITTLESHORT(patch->topoffset);

    desttop = &screens[0][((y * DY) >> FRACBITS) * SCREENWIDTH + ((x * DX) >> FRACBITS)];

    for (int col = 0; col < width; col += DXI, desttop++)
    {
        column_t    *column = (column_t *)((byte *)patch + LITTLELONG(patch->columnoffset[col >> FRACBITS]));

        // step through the posts in a column
        while (column->topdelta != 0xFF)
        {
            const byte  *source = (byte *)column + 3;
            byte        *dest = &desttop[((column->topdelta * DY) >> FRACBITS) * SCREENWIDTH];
            const byte  length = column->length;
            int         count = (length * DY) >> FRACBITS;
            int         srccol = 0;

            while (count-- > 0)
            {
                const byte  src = source[srccol >> FRACBITS];

                if (nogreen[src])
                    *dest = tinttab25[(*dest << 8) + src];

                dest += SCREENWIDTH;
                srccol += DYI;
            }

            column = (column_t *)((byte *)column + length + 4);
        }
    }
}

void V_DrawPixel(int x, int y, byte color, bool highlight, bool shadow)
{
    if (drawingmenuelements)
    {
        const int   screenx = (x + WIDESCREENDELTA) * 2;
        const int   screeny = y * 2;

        for (int yy = screeny; yy < screeny + 2; yy++)
            for (int xx = screenx; xx < screenx + 2; xx++)
                if (xx >= 0 && xx < SCREENWIDTH && yy >= 0 && yy < SCREENHEIGHT)
                {
                    if (color == PINK1)
                    {
                        if (shadow && menushadow)
                            V_AddMenuShadow(xx, yy);
                    }
                    else if (color && color != 32)
                    {
                        const int   offset = yy * SCREENWIDTH + xx;

                        screens[0][offset] = V_GetMenuHighlightColor(color, highlight);
                        menuelementmask[offset] = true;
                    }
                }

        return;
    }

    if (color == PINK1)
    {
        if (shadow && menushadow)
        {
            byte    *dot = *screens + (((size_t)y * SCREENWIDTH + x + WIDESCREENDELTA) * 2);

            *dot = black40[*dot];
            dot++;
            *dot = black40[*dot];
            dot += SCREENWIDTH;
            *dot = black40[*dot];
            dot--;
            *dot = black40[*dot];
        }
    }
    else if (color && color != 32)
    {
        byte    *dot = *screens + (((size_t)y * SCREENWIDTH + x + WIDESCREENDELTA) * 2);

        color = V_GetMenuHighlightColor(color, highlight);

        *(dot++) = color;
        *dot = color;
        *(dot += SCREENWIDTH) = color;
        *(--dot) = color;
    }
}

static byte V_BlendMenuHighlight(byte from, byte to, int fade)
{
    struct
    {
        int         threshold;
        const byte  *tinttab;
    } menuhighlighttinttabs[] = {
        { 90, tinttab90 },
        { 80, tinttab80 },
        { 75, tinttab75 },
        { 70, tinttab70 },
        { 66, tinttab66 },
        { 60, tinttab60 },
        { 50, tinttab50 },
        { 45, tinttab45 },
        { 40, tinttab40 },
        { 33, tinttab33 },
        { 30, tinttab30 },
        { 25, tinttab25 },
        { 20, tinttab20 },
        { 15, tinttab15 },
        { 10, tinttab10 },
        {  5, tinttab5  }
    };

    const int   index = from + (to << 8);

    for (int i = 0; i < arrlen(menuhighlighttinttabs); i++)
        if (fade >= menuhighlighttinttabs[i].threshold)
            return menuhighlighttinttabs[i].tinttab[index];

    return tinttab4[index];
}

byte V_GetMenuHighlightColor(byte color, bool highlight)
{
    byte    base;

    if (!menuhighlight)
        return color;

    if (!highlight || menuhighlightfade <= 0)
        base = colormaps[0][6 * 256 + color];
    else if (menuhighlightfade >= 100)
        base = gold4[color];
    else
        base = V_BlendMenuHighlight(colormaps[0][6 * 256 + color], gold4[color], menuhighlightfade);

    if (menupressfade > 0)
    {
        const byte  pressed = (highlight ? (menusliderhighlight ? white10[color] : gold11[color]) : gold4[color]);

        return (menupressfade >= 100 ? pressed : V_BlendMenuHighlight(base, pressed, menupressfade));
    }

    return base;
}

void V_SetMenuHighlightFade(int fade)
{
    menuhighlightfade = BETWEEN(0, fade, 100);
    menupressfade = 0;
}

void V_SetMenuPressFade(int fade)
{
    menupressfade = BETWEEN(0, fade, 100);
}

void V_SetMenuSliderHighlight(bool slider)
{
    menusliderhighlight = slider;
}

static void V_LowGraphicDetail(byte *screen, int screenwidth, int left,
    int top, int width, int height, int pixelwidth, int pixelheight)
{
    for (int y = top; y < height; y += pixelheight)
    {
        const int   maxy = MIN(pixelheight, height - y);

        for (int x = left; x < width; x += pixelwidth)
        {
            const int       blockw = MIN(pixelwidth, width - x);
            byte * restrict dot = screen + y + x;
            const byte      color = *dot;

            if (blockw > 1)
                memset(dot + 1, color, ((size_t)blockw - 1));

            for (int yy = screenwidth; yy < maxy; yy += screenwidth)
                memset(dot + yy, color, (size_t)blockw);
        }
    }
}

static void V_LowGraphicDetail_Antialiased(byte *screen, int screenwidth,
    int left, int top, int width, int height, int pixelwidth, int pixelheight)
{
    for (int y = top; y < height; y += pixelheight)
    {
        const int   maxy = MIN(pixelheight, height - y);

        for (int x = left; x < width; x += pixelwidth)
        {
            const int       blockw = MIN(pixelwidth, width - x);
            byte * restrict dot1 = screen + y + x;
            byte            color;

            if (y + pixelheight < height)
            {
                if (x + pixelwidth < width)
                {
                    const byte  *dot2 = dot1 + pixelwidth;
                    const byte  *dot3 = dot2 + pixelheight;
                    const byte  *dot4 = dot3 - pixelwidth;

                    color = tinttab50[(tinttab50[(*dot1 << 8) + *dot2] << 8)
                        + tinttab50[(*dot3 << 8) + *dot4]];
                }
                else
                    color = tinttab50[(*dot1 << 8) + *(dot1 + pixelheight)];

                for (int yy = 0; yy < maxy; yy += screenwidth)
                    memset(dot1 + yy, color, (size_t)blockw);
            }
            else if (x + pixelwidth < width)
            {
                color = tinttab50[(*dot1 << 8) + *(dot1 + pixelwidth)];

                for (int yy = 0; yy < maxy; yy += screenwidth)
                    memset(dot1 + yy, color, (size_t)blockw);
            }
            else
            {
                color = *dot1;

                if (blockw > 1)
                    memset(dot1 + 1, color, ((size_t)blockw - 1));

                for (int yy = screenwidth; yy < maxy; yy += screenwidth)
                    memset(dot1 + yy, color, (size_t)blockw);
            }
        }
    }
}

void V_LowGraphicDetail_2x2(byte *screen, int screenwidth, int left,
    int top, int width, int height, int pixelwidth, int pixelheight)
{
    const int   xend = width - 1;

    for (int y = top; y < height; y += 2 * screenwidth)
    {
        byte    *row0 = screen + y;
        byte    *row1 = row0 + screenwidth;

        for (int x = left; x < xend; x += 2)
        {
            byte        *dot0 = row0 + x;
            const byte  color = *dot0;

            dot0[1] = color;
            row1[x] = color;
            row1[x + 1] = color;
        }
    }
}

static void V_LowGraphicDetail_2x2_Antialiased(byte *screen, int screenwidth,
    int left, int top, int width, int height, int pixelwidth, int pixelheight)
{
    const int   xend = width - 1;

    for (int y = top; y < height; y += 2 * screenwidth)
    {
        byte   *row0 = screen + y;
        byte   *row1 = row0 + screenwidth;

        for (int x = left; x < xend; x += 2)
        {
            byte        *dot1 = row0 + x;
            const byte  *dot2 = dot1 + 1;
            const byte  *dot3 = dot2 + screenwidth;
            const byte  *dot4 = dot3 - 1;
            const byte  color = tinttab50[(tinttab50[(*dot1 << 8) + *dot2] << 8)
                            + tinttab50[(*dot3 << 8) + *dot4]];

            dot1[0] = color;
            dot1[1] = color;
            row1[x] = color;
            row1[x + 1] = color;
        }
    }
}

void GetPixelSize(void)
{
    int width = -1;
    int height = -1;

    if (sscanf(r_lowpixelsize, "%2dx%2d", &width, &height) == 2
        && ((width >= 2 && height >= 1) || (width >= 1 && height >= 2)))
    {
        lowpixelwidth = width;
        lowpixelrows = height;
        lowpixelheight = height * SCREENWIDTH;

        if (width == 2 && height == 2)
            postprocessfunc = (r_antialiasing ? &V_LowGraphicDetail_2x2_Antialiased : &V_LowGraphicDetail_2x2);
        else
            postprocessfunc = (r_antialiasing ? &V_LowGraphicDetail_Antialiased : &V_LowGraphicDetail);
    }
    else
    {
        r_lowpixelsize = r_lowpixelsize_default;
        M_SaveCVARs();

        lowpixelwidth = 2;
        lowpixelrows = 2;
        lowpixelheight = 2 * SCREENWIDTH;

        postprocessfunc = (r_antialiasing ? &V_LowGraphicDetail_2x2_Antialiased : &V_LowGraphicDetail_2x2);
    }
}

void V_InvertScreen(void)
{
    const int           width = viewwindowx + viewwidth;
    const int           height = (viewwindowy + viewheight) * SCREENWIDTH;
    const lighttable_t  *colormap = &colormaps[0][32 * 256];

    for (int y = viewwindowy * SCREENWIDTH; y < height; y += SCREENWIDTH)
        for (int x = viewwindowx; x < width; x++)
        {
            byte    *dot = *screens + y + x;

            *dot = *(colormap + *dot);
        }
}

//
// V_Init
//
void V_Init(void)
{
    byte    *base = Z_Malloc(MAXSCREENAREA * NUMSCREENS, PU_STATIC, NULL);

    for (int i = 0; i < NUMSCREENS; i++)
        screens[i] = &base[i * MAXSCREENAREA];
}

typedef struct
{
    byte    row_off;
    byte    *pixels;
} vpost_t;

typedef struct
{
    vpost_t *posts;
} vcolumn_t;

#define PUTBYTE(r, v)  \
    *r = (uint8_t)(v); \
    r++

#define PUTSHORT(r, v)                              \
    *r = (byte)(((uint16_t)(v) >> 0) & 0xFF);       \
    *(r + 1) = (byte)(((uint16_t)(v) >> 8) & 0xFF); \
    r += 2

#define PUTLONG(r, v)                                \
    *r = (byte)(((uint32_t)(v) >> 0) & 0xFF);        \
    *(r + 1) = (byte)(((uint32_t)(v) >> 8) & 0xFF);  \
    *(r + 2) = (byte)(((uint32_t)(v) >> 16) & 0xFF); \
    *(r + 3) = (byte)(((uint32_t)(v) >> 24) & 0xFF); \
    r += 4

//
// Converts a linear graphic to a patch with transparency. Mostly straight
// from psxwadgen, which is mostly straight from SLADE.
//
patch_t *V_LinearToTransPatch(const byte *data, int width, int height, int color_key)
{
    vcolumn_t   *columns = NULL;
    size_t      size = 0;
    byte        *output;
    byte        *rover;
    byte        *col_offsets;
    int         numcolumns;

    // Go through columns
    for (int c = 0; c < width; c++)
    {
        vcolumn_t   col = { 0 };
        vpost_t     post = { 0 };
        bool        ispost = false;
        bool        first_254 = true;   // first 254 pixels use absolute offsets
        byte        row_off = 0;
        uint32_t    offset = c;

        post.row_off = 0;

        for (int r = 0; r < height; r++)
        {
            // if we're at offset 254, create a dummy post for tall DOOM GFX support
            if (row_off == 254)
            {
                // Finish current post if any
                if (ispost)
                {
                    array_push(col.posts, post);
                    post.pixels = NULL;
                    ispost = false;
                }

                // Begin relative offsets
                first_254 = false;

                // Create dummy post
                post.row_off = 254;
                array_push(col.posts, post);

                // Clear post
                row_off = 0;
            }

            // If the current pixel is not transparent, add it to the current post
            if (data[offset] != color_key)
            {
                // If we're not currently building a post, begin one and set its offset
                if (!ispost)
                {
                    // Set offset
                    post.row_off = row_off;

                    // Reset offset if we're in relative offsets mode
                    if (!first_254)
                        row_off = 0;

                    // Start post
                    ispost = true;
                }

                // Add the pixel to the post
                array_push(post.pixels, data[offset]);
            }
            else if (ispost)
            {
                // If the current pixel is transparent and we are currently
                // building a post, add the current post to the list and clear it
                array_push(col.posts, post);
                post.pixels = NULL;
                ispost = false;
            }

            // Go to next row
            offset += width;
            row_off++;
        }

        // If the column ended with a post, add it
        if (ispost)
            array_push(col.posts, post);

        // Add the column data
        array_push(columns, col);
    }

    numcolumns = array_size(columns);

    // Calculate needed memory size to allocate patch buffer
    size += 4 * sizeof(int16_t);                                // 4 header shorts
    size += (size_t)numcolumns * sizeof(int32_t);               // offsets table

    if (columns)
    {
        for (int c = 0; c < numcolumns; c++)
        {
            vcolumn_t   *column = &columns[c];
            const int   numposts = array_size(column->posts);

            if (!column->posts)
            {
                size++;                                             // room for 0xFF cap byte
                continue;
            }

            for (int p = 0; p < numposts; p++)
            {
                vpost_t *post = &column->posts[p];
                size_t  post_len = 0;

                post_len += 2;                                      // two bytes for post header
                post_len++;                                         // dummy byte
                post_len += array_size(post->pixels);               // pixels
                post_len++;                                         // dummy byte

                size += post_len;
            }

            size++;                                                 // room for 0xFF cap byte
        }
    }

    output = I_Malloc(size);
    rover = output;

    // write header fields
    PUTSHORT(rover, width);
    PUTSHORT(rover, height);

    // This is written to afterwards
    PUTSHORT(rover, 0);
    PUTSHORT(rover, 0);

    // set starting position of column offsets table, and skip over it
    col_offsets = rover;

    rover += (size_t)numcolumns * 4;

    if (columns)
    {
        for (int c = 0; c < numcolumns; c++)
        {
            vcolumn_t   *column = &columns[c];
            const int   numposts = array_size(column->posts);

            // write column offset to offset table
            uint32_t    offs = (uint32_t)(rover - output);

            PUTLONG(col_offsets, offs);

            if (!column->posts)
            {
                PUTBYTE(rover, 0xFF);
                continue;
            }

            // write column posts
            for (int p = 0; p < numposts; p++)
            {
                vpost_t *post = &column->posts[p];
                int     numpixels = array_size(post->pixels);
                byte    lastval = 0;

                if (numpixels && post->pixels)
                    lastval = post->pixels[0];

                // Write row offset
                PUTBYTE(rover, post->row_off);

                // Write number of pixels
                PUTBYTE(rover, numpixels);

                // Write pad byte
                PUTBYTE(rover, lastval);

                // Write pixels
                if (post->pixels)
                {
                    for (int a = 0; a < numpixels; a++)
                    {
                        lastval = post->pixels[a];
                        PUTBYTE(rover, lastval);
                    }
                }

                // Write pad byte
                PUTBYTE(rover, lastval);

                array_free(post->pixels);
            }

            // Write 255 cap byte
            PUTBYTE(rover, 0xFF);

            array_free(column->posts);
        }
    }

    array_free(columns);

    // Done!
    return (patch_t *)output;
}
