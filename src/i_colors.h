/*
==============================================================================

                                 DOOM Retro
           The classic, refined DOOM source port. For Windows PC.

==============================================================================

    Copyright © 1993-2026 by id Software LLC, a ZeniMax Media company.
    Copyright © 2013-2026 by Brad Harding <mailto:brad@doomretro.com>.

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

#pragma once

#include "doomtype.h"
#include "m_config.h"
#include "r_defs.h"

#define BLACK           0
#define BLUE1         198
#define BLUE2         201
#define BLUE3         203
#define BROWN1         47
#define BROWN2        191
#define DARKBLUE      244
#define DARKGRAY1     102
#define DARKGRAY2     106
#define DARKGRAY3     109
#define DARKGRAY4     111
#define GRAY1          92
#define GRAY2          93
#define GRAY3          96
#define GREEN1        112
#define GREEN2        114
#define GREEN3        118
#define GREEN4        125
#define LIGHTGRAY1     80
#define LIGHTGRAY2     82
#define LIGHTGRAY3     86
#define PINK1         251
#define PINK2         252
#define RED1          176
#define RED2          180
#define WHITE           4
#define WHITE2         80
#define YELLOW1       160
#define YELLOW2       161
#define YELLOW3       231

#define CTOLERANCE 0.0001

typedef struct
{
    float   x, y, z;
} vector_t;

extern byte *tinttab4;
extern byte *tinttab5;
extern byte *tinttab6;
extern byte *tinttab10;
extern byte *tinttab15;
extern byte *tinttab20;
extern byte *tinttab25;
extern byte *tinttab30;
extern byte *tinttab33;
extern byte *tinttab40;
extern byte *tinttab45;
extern byte *tinttab50;
extern byte *tinttab60;
extern byte *tinttab66;
extern byte *tinttab70;
extern byte *tinttab75;
extern byte *tinttab80;
extern byte *tinttab90;

extern byte *tranmap;
extern byte *tinttabadditive;
extern byte *tinttabsubtractive;
extern byte *tinttabsplashadditive;
extern byte *tinttabred;
extern byte *tinttabredwhite1;
extern byte *tinttabredwhite2;
extern byte *tinttabgreen;
extern byte *tinttabblue;
extern byte *tinttabred33;
extern byte *tinttabredwhite50;
extern byte *tinttabgreen33;
extern byte *tinttabblue25;

extern byte translucentreds[256];
extern byte translucentredwhites1[256];
extern byte translucentredwhites2[256];
extern byte translucentgreens[256];
extern byte translucentblues[256];

extern byte nearestcolors[256];
extern byte samecolors[256];

extern byte nearestblack;
extern byte nearestdarkblue;
extern byte nearestdarkgray;
extern byte nearestgold;
extern byte nearestgreen;
extern byte nearestlightgray;
extern byte nearestred;
extern byte nearestwhite;
extern byte nearestwhite2;

extern byte *black5;
extern byte *black10;
extern byte *black25;
extern byte *black40;
extern byte *black75;
extern byte *gold4;
extern byte *gold10;
extern byte *gold11;
extern byte *white5;
extern byte *white10;
extern byte *white25;
extern byte *white33;
extern byte *white75;

void I_InitTintTables(byte *palette);
int I_GetNearestColor(byte *palette, const byte red, const byte green, const byte blue);
byte I_GetContrastingColor(byte backgroundcolor);
bool I_IsColormapBright(const byte *colormap);
void I_InitColors(byte *palette);

int FindBrightDominantColor(patch_t *patch);
int FindDarkDominantColor(patch_t *patch);
int FindDominantEdgeColor(patch_t *patch);

vector_t I_GetHSV(const byte *rgb);
bool I_SameColor(const byte *doomcolor, const byte *color);
byte I_GoldTranslation(byte *playpal, byte color);
