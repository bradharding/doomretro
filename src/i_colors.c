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

#include <math.h>
#include <stdlib.h>

#include "i_colors.h"
#include "i_swap.h"
#include "i_system.h"
#include "w_wad.h"

#define R   1
#define W   2
#define G   4
#define B   8
#define X  16

static const byte filter[256] =
{
    0,   X,   0,   0,   R|B, 0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   //   0 to  15
    R,   R,   R,   R,   R,   R,   R,   R,   R,   R,   R,   R,   R,   R,   R,   R,   //  16 to  31
    R,   R,   R,   R,   R,   R,   R,   R,   R,   R,   R,   R,   R,   R,   R,   R,   //  32 to  47
    W,   W,   W,   W,   W,   W,   W,   W,   W,   W,   W,   W,   W,   W,   W,   W,   //  48 to  63
    0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   X,   X,   X,   //  64 to  79
    R,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   //  80 to  95
    0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   //  96 to 111
    G,   G,   G,   G,   G,   G,   G,   G,   G,   G,   G,   G,   G,   G,   G,   G,   // 112 to 127
    0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   // 128 to 143
    0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   // 144 to 159
    R,   R,   R,   R,   R,   R,   R,   R,   R,   R,   R,   R,   R,   R,   R,   R,   // 160 to 175
    R,   R,   R,   R,   R,   R,   R,   R,   R,   R,   R,   R,   R,   R,   R,   R,   // 176 to 191
    B,   B,   B,   B,   B,   B,   B,   B,   B,   B,   B,   B,   B,   B,   B,   B,   // 192 to 207
    R,   R,   R,   R,   R,   R,   R,   R,   R,   R,   R,   R,   R,   R,   R,   R,   // 208 to 223
    R|B, R|B, R,   R,   R,   R,   R,   R,   X,   X,   X,   X,   0,   0,   0,   0,   // 224 to 239
    B,   B,   B,   B,   B,   B,   B,   B,   R,   R,   0,   0,   0,   0,   0,   0    // 240 to 255
};

#define ALL     0
#define REDS    R
#define WHITES  W
#define GREENS  G
#define BLUES   B
#define EXTRAS  X

byte        *tinttab4;
byte        *tinttab5;
byte        *tinttab6;
byte        *tinttab10;
byte        *tinttab11;
byte        *tinttab15;
byte        *tinttab20;
byte        *tinttab25;
byte        *tinttab30;
byte        *tinttab33;
byte        *tinttab40;
byte        *tinttab45;
byte        *tinttab50;
byte        *tinttab60;
byte        *tinttab66;
byte        *tinttab70;
byte        *tinttab75;
byte        *tinttab80;
byte        *tinttab90;

byte        *tranmap;

byte        *tinttabadditive;
byte        *tinttabsubtractive;
byte        *tinttabsplashadditive;
byte        *tinttabred;
byte        *tinttabredwhite1;
byte        *tinttabredwhite2;
byte        *tinttabgreen;
byte        *tinttabblue;

byte        *tinttabred33;
byte        *tinttabredwhite50;
byte        *tinttabgreen33;
byte        *tinttabblue25;

byte        translucentreds[256];
byte        translucentredwhites1[256];
byte        translucentredwhites2[256];
byte        translucentgreens[256];
byte        translucentblues[256];

byte        nearestcolors[256];
byte        samecolors[256];
byte        nearestblack;
byte        nearestdarkblue;
byte        nearestdarkgray;
byte        nearestgold;
byte        nearestgreen;
byte        nearestlightgray;
byte        nearestred;
byte        nearestwhite;
byte        nearestwhite2;

byte        *black5;
byte        *black10;
byte        *black25;
byte        *black40;
byte        *black75;
byte        *gold4;
byte        *gold10;
byte        *gold11;
byte        *white5;
byte        *white10;
byte        *white25;
byte        *white33;
byte        *white75;

static byte luminance[256];

int I_GetNearestColor(byte *palette, const byte red, const byte green, const byte blue)
{
    int bestdiff = INT_MAX;
    int bestcolor = 0;

    for (int i = 0; i < 256; i++)
    {
        // From <https://www.compuphase.com/cmetric.htm>
        const int   rmean = (red + *palette) / 2;
        const int   r = red - *palette++;
        const int   g = green - *palette++;
        const int   b = blue - *palette++;
        const int   diff = (((512 + rmean) * r * r) >> 8) + 4 * g * g + (((767 - rmean) * b * b) >> 8);

        if (!diff)
            return i;
        else if (diff < bestdiff)
        {
            bestcolor = i;
            bestdiff = diff;
        }
    }

    return bestcolor;
}

byte I_GetContrastingColor(byte backgroundcolor)
{
    return (luminance[backgroundcolor] < 192 ? nearestwhite : nearestblack);
}

// Returns true if, on average, the given 256-byte colormap row maps to bright colors
bool I_IsColormapBright(const byte *colormap)
{
    int total = 0;

    for (int i = 0; i < 256; i++)
        total += luminance[colormap[i]];

    return (total / 256 >= 128);
}

void I_InitColors(byte *palette)
{
    byte    *playpal = W_CacheLumpNameFromResourceWAD("PLAYPAL");

    for (int i = 0; i < 256; i++)
    {
        const byte  red = *playpal++;
        const byte  green = *playpal++;
        const byte  blue = *playpal++;

        nearestcolors[i] = I_GetNearestColor(palette, red, green, blue);
        samecolors[i] = i;
    }

    playpal = W_CacheLumpName("PLAYPAL");

    for (int i = 0; i < 256; i++)
    {
        const byte  red = *playpal++;
        const byte  green = *playpal++;
        const byte  blue = *playpal++;

        luminance[i] = (int)(red * 0.299f + green * 0.587f + blue * 0.114f);
    }

    nearestblack = nearestcolors[BLACK];
    nearestdarkblue = nearestcolors[DARKBLUE];
    nearestdarkgray = nearestcolors[DARKGRAY2];
    nearestgold = nearestcolors[YELLOW3];
    nearestgreen = nearestcolors[GREEN4];
    nearestlightgray = nearestcolors[LIGHTGRAY3];
    nearestred = nearestcolors[RED1];
    nearestwhite = nearestcolors[WHITE];
    nearestwhite2 = nearestcolors[WHITE2];

    black5 = &tinttab5[nearestblack << 8];
    black10 = &tinttab10[nearestblack << 8];
    black25 = &tinttab25[nearestblack << 8];
    black40 = &tinttab40[nearestblack << 8];
    black75 = &tinttab75[nearestblack << 8];
    gold4 = &tinttab4[nearestgold << 8];
    gold10 = &tinttab10[nearestgold << 8];
    gold11 = &tinttab11[nearestgold << 8];
    white5 = &tinttab5[nearestwhite << 8];
    white10 = &tinttab10[nearestwhite << 8];
    white25 = &tinttab25[nearestwhite << 8];
    white33 = &tinttab33[nearestwhite << 8];
    white75 = &tinttab75[nearestwhite << 8];
}

int FindBrightDominantColor(patch_t *patch)
{
    int         color = 0;
    int         colors[256] = { 0 };
    const int   width = LITTLESHORT(patch->width);

    for (int x = 0; x < width; x++)
    {
        column_t    *column = (column_t *)((byte *)patch + LITTLELONG(patch->columnoffset[x]));

        // step through the posts in a column
        while (column->topdelta != 0xFF)
        {
            byte        *source = (byte *)column + 3;
            const int   length = column->length;

            for (int y = 0; y < length; y++)
                colors[*source++]++;

            column = (column_t *)((byte *)column + length + 4);
        }
    }

    for (int i = 0, dominant = 1; i < 256; i++)
        if (colors[i] > dominant && luminance[i] >= 128)
        {
            color = i;
            dominant = colors[i];
        }

    if (!color)
        for (int i = 0, dominant = 1; i < 256; i++)
            if (colors[i] > dominant && luminance[i] >= 64)
            {
                color = i;
                dominant = colors[i];
            }

    return (color ? color : nearestwhite);
}

int FindDarkDominantColor(patch_t *patch)
{
    int         color = nearestblack;
    int         colors[256] = { 0 };
    const int   width = LITTLESHORT(patch->width);

    for (int x = 0; x < width; x++)
    {
        column_t    *column = (column_t *)((byte *)patch + LITTLELONG(patch->columnoffset[x]));

        // step through the posts in a column
        while (column->topdelta != 0xFF)
        {
            byte        *source = (byte *)column + 3;
            const int   length = column->length;

            for (int y = 0; y < length; y++)
                colors[*source++]++;

            column = (column_t *)((byte *)column + length + 4);
        }
    }

    for (int i = 0, dominant = 0; i < 256; i++)
        if (luminance[i] < 128 && colors[i] > dominant)
        {
            color = i;
            dominant = colors[i];
        }

    return color;
}

int FindDominantEdgeColor(patch_t *patch)
{
    int         color = 0;
    const int   width = LITTLESHORT(patch->width);

    if (width >= 16)
    {
        int colors[256] = { 0 };

        for (int x = 0; x < 16; x++)
        {
            column_t    *column = (column_t *)((byte *)patch + LITTLELONG(patch->columnoffset[x]));
            byte        *source = (byte *)column + 3;
            const byte  length = column->length;

            for (int y = 0; y < length; y++)
                colors[*source++]++;
        }

        for (int x = width - 16; x < width; x++)
        {
            column_t    *column = (column_t *)((byte *)patch + LITTLELONG(patch->columnoffset[x]));
            byte        *source = (byte *)column + 3;
            const byte  length = column->length;

            for (int y = 0; y < length; y++)
                colors[*source++]++;
        }

        for (int i = 0, dominant = 0; i < 256; i++)
            if (colors[i] > dominant)
            {
                color = i;
                dominant = colors[i];
            }
    }

    return color;
}

static byte *GenerateTintTable(byte *palette, int percent, int colors)
{
    byte    *result = I_Malloc(256 * 256 * sizeof(*result));

    for (int foreground = 0; foreground < 256; foreground++)
        if ((filter[foreground] & colors) || colors == ALL)
            for (int background = 0; background < 256; background++)
            {
                const byte  *color1 = &palette[background * 3];
                const byte  *color2 = &palette[foreground * 3];
                const byte  r = ((byte)color1[0] * percent + (byte)color2[0] * (100 - percent)) / 100;
                const byte  g = ((byte)color1[1] * percent + (byte)color2[1] * (100 - percent)) / 100;
                const byte  b = ((byte)color1[2] * percent + (byte)color2[2] * (100 - percent)) / 100;

                result[(background << 8) + foreground] = I_GetNearestColor(palette, r, g, b);
            }
        else
            for (int background = 0; background < 256; background++)
                result[(background << 8) + foreground] = foreground;

    return result;
}

static byte *GenerateAdditiveTintTable(byte *palette, int colors)
{
    byte    *result = I_Malloc(256 * 256 * sizeof(*result));

    for (int foreground = 0; foreground < 256; foreground++)
        if ((filter[foreground] & colors) || colors == ALL)
            for (int background = 0; background < 256; background++)
            {
                const byte  *color1 = &palette[background * 3];
                const byte  *color2 = &palette[foreground * 3];
                const byte  r = MIN(color1[0] + color2[0], 255);
                const byte  g = MIN(color1[1] + color2[1], 255);
                const byte  b = MIN(color1[2] + color2[2], 255);

                result[(background << 8) + foreground] = I_GetNearestColor(palette, r, g, b);
            }
        else
            for (int background = 0; background < 256; background++)
                result[(background << 8) + foreground] = foreground;

    return result;
}

static byte *GenerateSplashAdditiveTintTable(byte *palette)
{
    byte    *result = I_Malloc(256 * 256 * sizeof(*result));
    float   linear[256];
    byte    (*blend)[256] = I_Malloc(256 * sizeof(*blend));

    for (int i = 0; i < 256; i++)
    {
        const float value = i / 255.0f;

        linear[i] = (value <= 0.04045f ? value / 12.92f : powf((value + 0.055f) / 1.055f, 2.4f));
    }

    for (int foreground = 0; foreground < 256; foreground++)
        for (int background = 0; background < 256; background++)
        {
            const float light = fminf(1.0f, linear[background] + 0.8f * linear[foreground]);
            const float value = (light <= 0.0031308f ? light * 12.92f : 1.055f * powf(light, 1.0f / 2.4f) - 0.055f);

            blend[foreground][background] = (byte)(fminf(1.0f, value) * 255.0f + 0.5f);
        }

    for (int foreground = 0; foreground < 256; foreground++)
        for (int background = 0; background < 256; background++)
        {
            const byte  *fg = palette + foreground * 3;
            const byte  *bg = palette + background * 3;

            result[(foreground << 8) + background] = I_GetNearestColor(palette,
                blend[fg[0]][bg[0]], blend[fg[1]][bg[1]], blend[fg[2]][bg[2]]);
        }

    free(blend);

    return result;
}

static byte *GenerateSubtractiveTintTable(byte *palette, const int amount)
{
    byte    *result = I_Malloc(256 * 256 * sizeof(*result));

    for (int background = 0; background < 256; background++)
    {
        const byte  *color = &palette[background * 3];
        const byte  r = MAX(color[0] - amount, 0);
        const byte  g = MAX(color[1] - amount, 0);
        const byte  b = MAX(color[2] - amount, 0);
        const byte  nearest = I_GetNearestColor(palette, r, g, b);

        for (int foreground = 0; foreground < 256; foreground++)
            result[(background << 8) + foreground] = nearest;
    }

    return result;
}

void I_InitTintTables(byte *palette)
{
    const int   lump = W_CheckNumForName("TRANMAP");

    tinttab4 = GenerateTintTable(palette, 4, ALL);
    tinttab5 = GenerateTintTable(palette, 5, ALL);
    tinttab6 = GenerateTintTable(palette, 6, ALL);
    tinttab10 = GenerateTintTable(palette, 10, ALL);
    tinttab11 = GenerateTintTable(palette, 11, ALL);
    tinttab15 = GenerateTintTable(palette, 15, ALL);
    tinttab20 = GenerateTintTable(palette, 20, ALL);
    tinttab25 = GenerateTintTable(palette, 25, ALL);
    tinttab30 = GenerateTintTable(palette, 30, ALL);
    tinttab33 = GenerateTintTable(palette, 33, ALL);
    tinttab40 = GenerateTintTable(palette, 40, ALL);
    tinttab45 = GenerateTintTable(palette, 45, ALL);
    tinttab50 = GenerateTintTable(palette, 50, ALL);
    tinttab60 = GenerateTintTable(palette, 60, ALL);
    tinttab66 = GenerateTintTable(palette, 66, ALL);
    tinttab70 = GenerateTintTable(palette, 70, ALL);
    tinttab75 = GenerateTintTable(palette, 75, ALL);
    tinttab80 = GenerateTintTable(palette, 80, ALL);
    tinttab90 = GenerateTintTable(palette, 90, ALL);

    tranmap = (lump != -1 ? W_CacheLumpNum(lump) : tinttab50);

    tinttabadditive = GenerateAdditiveTintTable(palette, ALL);
    tinttabsubtractive = GenerateSubtractiveTintTable(palette, 64);
    tinttabsplashadditive = GenerateSplashAdditiveTintTable(W_CacheLastLumpName("SPLSHPAL"));
    tinttabred = GenerateAdditiveTintTable(palette, REDS);
    tinttabredwhite1 = GenerateAdditiveTintTable(palette, (REDS | WHITES));
    tinttabredwhite2 = GenerateAdditiveTintTable(palette, (REDS | WHITES | EXTRAS));
    tinttabgreen = GenerateAdditiveTintTable(palette, GREENS);
    tinttabblue = GenerateAdditiveTintTable(palette, BLUES);

    tinttabred33 = GenerateTintTable(palette, 33, REDS);
    tinttabredwhite50 = GenerateTintTable(palette, 50, (REDS | WHITES));
    tinttabgreen33 = GenerateTintTable(palette, 33, GREENS);
    tinttabblue25 = GenerateTintTable(palette, 25, BLUES);

    for (int i = 0; i < 256; i++)
    {
        translucentreds[i] = !!(filter[i] & REDS);
        translucentredwhites1[i] = !!(filter[i] & (REDS | WHITES));
        translucentredwhites2[i] = !!(filter[i] & (REDS | WHITES | EXTRAS));
        translucentgreens[i] = !!(filter[i] & GREENS);
        translucentblues[i] = !!(filter[i] & BLUES);
    }
}

static void HSVtoRGB(vector_t *hsv, vector_t *rgb)
{
    float   h = hsv->x * 360.0f;
    float   s = hsv->y;
    float   v = hsv->z;

    if (s < CTOLERANCE)
    {
        rgb->x = v;
        rgb->y = v;
        rgb->z = v;
    }
    else
    {
        int     i;
        float   f;
        float   p;
        float   q;
        float   t;

        if (h >= 360.0f)
            h -= 360.0f;

        h /= 60.0f;
        i = (int)h;
        f = h - i;
        p = v * (1.0f - s);
        q = v * (1.0f - s * f);
        t = v * (1.0f - s * (1.0f - f));

        switch (i)
        {
            case 0:
                rgb->x = v;
                rgb->y = t;
                rgb->z = p;
                break;

            case 1:
                rgb->x = q;
                rgb->y = v;
                rgb->z = p;
                break;

            case 2:
                rgb->x = p;
                rgb->y = v;
                rgb->z = t;
                break;

            case 3:
                rgb->x = p;
                rgb->y = q;
                rgb->z = v;
                break;

            case 4:
                rgb->x = t;
                rgb->y = p;
                rgb->z = v;
                break;

            default:
                rgb->x = v;
                rgb->y = p;
                rgb->z = q;
                break;
        }
    }
}

static void RGBtoHSV(vector_t *rgb, vector_t *hsv)
{
    const float r = rgb->x;
    const float g = rgb->y;
    const float b = rgb->z;

    const float cmax = (r > g ? (r > b ? r : b) : (g > b ? g : b));
    const float cmin = (r < g ? (r < b ? r : b) : (g < b ? g : b));
    const float d = cmax - cmin;

    float       h = 0.0f;
    float       s = (cmax > CTOLERANCE ? d / cmax : 0.0f);
    float       v = cmax;

    if (s >= CTOLERANCE)
    {
        const float rc = (cmax - r) / d;
        const float gc = (cmax - g) / d;
        const float bc = (cmax - b) / d;

        if ((h = (r == cmax ? bc - gc : (g == cmax ? 2.0f + rc - bc : 4.0f + gc - rc)) * 60.0f) < 0.0f)
            h += 360.0f;
    }

    hsv->x = h / 360.0f;
    hsv->y = s;
    hsv->z = v;
}

vector_t I_GetHSV(const byte *rgb)
{
    vector_t    r = { rgb[0] / 255.0f, rgb[1] / 255.0f, rgb[2] / 255.0f };
    vector_t    hsv;

    RGBtoHSV(&r, &hsv);

    return hsv;
}

bool I_SameColor(const byte *doomcolor, const byte *color)
{
    const vector_t  a = I_GetHSV(doomcolor);
    const vector_t  b = I_GetHSV(color);
    float           huediff = fabsf(a.x - b.x);

    if (a.z < 0.2f)
        return (b.z < 0.45f);

    if (a.y < 0.2f)
        return (b.y < 0.4f && fabsf(a.z - b.z) <= 0.45f);

    if (huediff > 0.5f)
        huediff = 1.0f - huediff;

    return (b.y >= 0.2f && huediff <= 1.0f / 6.0f && fabsf(a.z - b.z) <= 0.45f);
}

byte I_GoldTranslation(byte *playpal, byte color)
{
    vector_t    rgb;
    vector_t    hsv;

    rgb.x = playpal[color * 3] / 255.0f;
    rgb.y = playpal[color * 3 + 1] / 255.0f;
    rgb.z = playpal[color * 3 + 2] / 255.0f;

    RGBtoHSV(&rgb, &hsv);

    hsv.x = (7.0f + 53.0f * hsv.z) / 360.0f;
    hsv.y = 1.0f - 0.4f * hsv.z;
    hsv.z = (hsv.z < 0.2f ? hsv.z : 0.2f) + 0.8f * hsv.z;

    HSVtoRGB(&hsv, &rgb);

    rgb.x *= 255.0f;
    rgb.y *= 255.0f;
    rgb.z *= 255.0f;

    return I_GetNearestColor(playpal, (int)rgb.x, (int)rgb.y, (int)rgb.z);
}
