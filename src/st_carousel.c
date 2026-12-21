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

#include "c_console.h"
#include "d_deh.h"
#include "d_items.h"
#include "d_main.h"
#include "d_options.h"
#include "d_player.h"
#include "doomdef.h"
#include "doomtype.h"
#include "doomstat.h"
#include "i_colors.h"
#include "i_swap.h"
#include "i_timer.h"
#include "m_array.h"
#include "m_config.h"
#include "m_misc.h"
#include "p_local.h"
#include "r_defs.h"
#include "v_screenshots.h"
#include "v_video.h"
#include "w_wad.h"

#define ST_CAROUSEL_COLOR   nearestcolors[RED1]

typedef struct
{
    weapontype_t    weapon;
    bool            selected;
    bool            available;
} weaponicon_t;

byte                carouselcolor;
byte                carouselbordercolor;
byte                carouselhighlightedbordercolor;
static byte         carouselunavailablebordercolor;

static weaponicon_t *weaponicons;
static weapontype_t carouselweapons[NUMWEAPONS];
static patch_t      *pickuppatches[NUMWEAPONS];
static patch_t      *carouselpatches[NUMWEAPONS][2];
static int          pickupxoffset[NUMWEAPONS];
static int          pickupyoffset[NUMWEAPONS];
static int          pickupcompressedheight[NUMWEAPONS];
static byte         pickuptint[256];
static byte         pickupdarktint[256];
static byte         resourcepickuptint[256];
static byte         resourcepickupdarktint[256];
static bool         pickupusesresourcepalette[NUMWEAPONS];
static int          selectedindex = 0;
static int          tallestcompressedheight;
static bool         usingcarouselicons;

static int          lastindex = -1;
static uint64_t     lasttime;
static int          distance;

static int          duration;
static int          fade;
static bool         hadweapons[NUMWEAPONS];

static void ST_SetCarouselTintColors(int tintcolor)
{
    const bool  special = (tintcolor == ST_CAROUSEL_COLOR);
    const byte  darktintcolor = (special ? black75[tintcolor] : black40[tintcolor]);

    for (int i = 0; i < 256; i++)
        if (special)
        {
            pickuptint[i] = tinttab60[(darkgrays25[i] << 8) + tintcolor];
            pickupdarktint[i] = tinttab60[(black75[darkgrays25[i]] << 8) + darktintcolor];
        }
        else
        {
            pickuptint[i] = tinttab33[(grays[i] << 8) + tintcolor];
            pickupdarktint[i] = tinttab33[(darkgrays40[i] << 8) + darktintcolor];
        }

    for (int i = 0; i < 256; i++)
    {
        const byte  color = nearestcolors[i];

        resourcepickuptint[i] = pickuptint[color];
        resourcepickupdarktint[i] = pickupdarktint[color];
    }
}

static void ST_SetCarouselBorderColors(int tintcolor)
{
    if (weaponcarouselhighlightcolor_options >= 0)
        carouselhighlightedbordercolor = weaponcarouselhighlightcolor_options;
    else if (weaponcarouselhighlightcolor != weaponcarouselhighlightcolor_auto)
        carouselhighlightedbordercolor = weaponcarouselhighlightcolor;
    else if (tintcolor == ST_CAROUSEL_COLOR)
        carouselhighlightedbordercolor = I_GetNearestColor(PLAYPAL, 128, 96, 0);
    else
        carouselhighlightedbordercolor = white5[tintcolor];

    if (weaponcarouselbordercolor_options >= 0)
    {
        carouselbordercolor = weaponcarouselbordercolor_options;
        carouselunavailablebordercolor = black10[carouselbordercolor << 8];
    }
    else if (weaponcarouselbordercolor != weaponcarouselbordercolor_auto)
    {
        carouselbordercolor = weaponcarouselbordercolor;
        carouselunavailablebordercolor = black10[carouselbordercolor << 8];
    }
    else
    {
        carouselbordercolor = black25[tintcolor << 8];
        carouselunavailablebordercolor = black10[tintcolor << 8];
    }
}

void ST_SetCarouselColors(void)
{
    if (weaponcarouselcolor_options >= 0)
        carouselcolor = weaponcarouselcolor_options;
    else if (weaponcarouselcolor != weaponcarouselcolor_auto)
        carouselcolor = weaponcarouselcolor;
    else
    {
        carouselcolor = FindBrightDominantColor(W_CacheLumpName("STCFN065"));

        if (W_GetNumLumps("STCFN065") == 1 || carouselcolor == nearestwhite)
            carouselcolor = (W_GetNumLumps("STTNUM0") == 1 ? ST_CAROUSEL_COLOR :
                FindBrightDominantColor(W_CacheLumpName("STTNUM0")));
    }

    ST_SetCarouselTintColors(carouselcolor);
    ST_SetCarouselBorderColors(carouselcolor);
}

static void ST_SetCarouselOrder(void)
{
    if (id24dehacked)
        for (int i = 0; i < NUMWEAPONS; i++)
        {
            int j = i;

            for (; j > 0 && P_WeaponBefore(i, carouselweapons[j - 1]); j--)
                carouselweapons[j] = carouselweapons[j - 1];

            carouselweapons[j] = (weapontype_t)i;
        }
    else
    {
        weapontype_t    weapon = wp_fist;

        for (int i = 0; i < NUMWEAPONS; i++)
        {
            carouselweapons[i] = weapon;
            weapon = weaponinfo[weapon].nextweapon;
        }
    }
}

void ST_InitCarousel(void)
{
    ST_SetCarouselOrder();

    for (int i = 0; i < NUMWEAPONS; i++)
    {
        carouselpatches[i][0] = NULL;
        carouselpatches[i][1] = NULL;
        pickuppatches[i] = NULL;
        pickupusesresourcepalette[i] = false;
    }

    usingcarouselicons = false;

    for (int i = 0; i < NUMWEAPONS; i++)
        if (weaponinfo[i].carouselicon)
            for (int selected = 0; selected <= 1; selected++)
            {
                char    lump[9];

                M_snprintf(lump, sizeof(lump), "%s%d", weaponinfo[i].carouselicon, selected);

                if (W_CheckNumForName(lump) >= 0)
                {
                    carouselpatches[i][selected] = W_CacheLumpName(lump);

                    if (i < NUMBASEWEAPONS)
                        usingcarouselicons = true;
                }
                else
                {
                    M_snprintf(lump, sizeof(lump), "SMUNKN%d", selected);

                    if (W_CheckNumForName(lump) >= 0)
                        carouselpatches[i][selected] = W_CacheLumpName(lump);
                }
            }

    ST_SetCarouselColors();

    if (usingcarouselicons)
        return;

    for (int i = 0; i < NUMWEAPONS; i++)
    {
        carouselpatches[i][0] = NULL;
        carouselpatches[i][1] = NULL;
    }

    tallestcompressedheight = 0;

    for (int i = 0; i < NUMWEAPONS; i++)
        if (W_CheckNumForName(weaponinfo[i].carouselpickupicon) >= 0)
        {
            int   width, height;

            pickuppatches[i] = W_CacheLumpName(weaponinfo[i].carouselpickupicon);

            width = LITTLESHORT(pickuppatches[i]->width);
            height = LITTLESHORT(pickuppatches[i]->height);

            pickupxoffset[i] = (64 - (width - (width - 1) / 4)) / 2 - 32;
            pickupcompressedheight[i] = height - (height - 1) / 4;
            tallestcompressedheight = MAX(tallestcompressedheight, pickupcompressedheight[i]);
        }

    for (int i = 0; i < NUMWEAPONS; i++)
        if (pickuppatches[i])
        {
            wadfile_t   *wadfile = lumpinfo[W_GetNumForName(weaponinfo[i].carouselpickupicon)]->wadfile;

            pickupusesresourcepalette[i] = ((i == wp_fist || i == wp_pistol) && D_IsResourceWAD(wadfile->path));
            pickupyoffset[i] = (tallestcompressedheight - pickupcompressedheight[i]) / 2 - 8;

            if (pickupusesresourcepalette[i] || wadfile->type == IWAD)
                pickupyoffset[i] += weaponinfo[i].carouselyoffset;
            else
                pickupyoffset[i] -= 4;
        }
}

void ST_SyncCarouselWeapons(void)
{
    for (int i = 0; i < NUMWEAPONS; i++)
        hadweapons[i] = (viewplayer && viewplayer->weaponowned[i]);
}

void ST_ResetCarousel(void)
{
    lastindex = -1;
    lasttime = 0;
    distance = 0;
    duration = 0;
    fade = 0;
    selectedindex = 0;

    ST_SyncCarouselWeapons();
}

static void BuildWeaponIcons(void)
{
    const weapontype_t  selectedweapon = (viewplayer->pendingweapon == wp_nochange ?
                            viewplayer->readyweapon : viewplayer->pendingweapon);

    array_clear(weaponicons);

    selectedindex = 0;

    for (int i = 0; i < NUMWEAPONS; i++)
    {
        const weapontype_t  weapon = carouselweapons[i];

        if (viewplayer->weaponowned[weapon])
        {
            const weaponicon_t  icon = { weapon, (selectedweapon == weapon), P_WeaponSelectable(weapon) };

            if (lastindex == -1 && weapon == viewplayer->readyweapon)
                lastindex = array_size(weaponicons);

            if (icon.selected)
                selectedindex = array_size(weaponicons);

            array_push(weaponicons, icon);
        }
    }
}

void ST_UpdateCarousel(void)
{
    if (!weaponcarousel || menuactive || paused
        || viewplayer->playerstate == PST_DEAD || !viewplayer->mo || viewplayer->mo->health <= 0)
        ST_ResetCarousel();
    else
    {
        bool    weaponpickedup = false;

        for (int i = 0; i < NUMWEAPONS; i++)
        {
            if (!hadweapons[i] && viewplayer->weaponowned[i])
                weaponpickedup = true;

            hadweapons[i] = viewplayer->weaponowned[i];
        }

        BuildWeaponIcons();

        if (lastindex == -1)
            lastindex = selectedindex;

        if (weaponpickedup)
        {
            lastindex = selectedindex;
            lasttime = I_GetTimeMS();
            duration = TICRATE;
            fade = (smoothtransitions ? 0 : 4);
        }
        else if (lastindex != selectedindex)
        {
            distance = selectedindex - lastindex;

            if (array_size(weaponicons) > 1)
            {
                const int   weaponcount = array_size(weaponicons);

                if (distance > weaponcount / 2)
                    distance -= weaponcount;
                else if (distance < -weaponcount / 2)
                    distance += weaponcount;
            }

            distance = 64 * MAX(-2, MIN(distance, 2));
            lastindex = selectedindex;
            lasttime = I_GetTimeMS();
            duration = TICRATE;
            fade = (smoothtransitions ? 0 : 4);
        }
        else if (duration > 0)
        {
            if (viewplayer->pendingweapon == wp_nochange)
                duration--;

            if (smoothtransitions)
            {
                if (fade < 4)
                    fade++;

                if (!duration)
                    duration = -4;
            }
        }
        else if (duration < 0)
        {
            fade--;
            duration++;
        }
    }
}

static void CarouselDrawIcon(int x, int y, weaponicon_t icon)
{
    const weapontype_t  weapon = icon.weapon;
    const bool          selected = icon.selected;
    const bool          available = icon.available;
    const byte          *fadetint = (fade == 1 ? tinttab25 : (fade == 2 ? tinttab50 :
                            (fade == 3 ? tinttab75 : tinttab80)));
    const byte          *unavailabletint = (fade == 1 ? tinttab20 : (fade == 2 ? tinttab25 : tinttab30));
    patch_t             *patch = carouselpatches[weapon][selected];

    if (patch)
    {
        if (r_hud_translucency)
            V_DrawDropShadowPatch(x, y, 0, patch,
                (available ? (fade == 1 ? black10 : (fade == 2 ? black25 : black40)) : black10));

        if (fade > 0)
        {
            if (!r_hud_translucency && fade == 4)
            {
                if (available)
                    V_DrawPatch(x, y, 0, patch);
                else
                    V_DrawTintedPatch(x, y, 0, patch, black75);
            }
            else
                V_DrawTranslucentPatch(x, y, 0, patch, (available ? fadetint : unavailabletint));
        }
    }
    else if ((patch = pickuppatches[weapon]))
    {
        const byte  border = (selected ? carouselhighlightedbordercolor :
                        (available ? carouselbordercolor : carouselunavailablebordercolor));
        const byte  *tint = (pickupusesresourcepalette[weapon] ? resourcepickuptint : pickuptint);
        const byte  *darktint = (pickupusesresourcepalette[weapon] ? resourcepickupdarktint : pickupdarktint);
        int         left, top, right, bottom;

        x += pickupxoffset[weapon];
        y += pickupyoffset[weapon];

        left = (((x - 1) + WIDESCREENDELTA) * DX) >> FRACBITS;
        top = ((y - 1) * DY) >> FRACBITS;
        right = (((x + LITTLESHORT(patch->width) + 2 + WIDESCREENDELTA) * DX) >> FRACBITS) + 4;
        bottom = (((y + LITTLESHORT(patch->height) + 2) * DY) >> FRACBITS) + 4;

        for (int yy = top; yy < bottom; yy++)
            memcpy(&screens[3][yy * SCREENWIDTH + left], &screens[0][yy * SCREENWIDTH + left], right - left);

        if (r_hud_translucency)
            V_DrawSmallDropShadowPatch(x, y, 3, patch,
                (available ? (fade == 1 ? black10 : (fade == 2 ? black25 : black40)) : black10));

        V_DrawSmallColoredPatch(x - 1, y - 1, 3, patch, border);
        V_DrawSmallColoredPatch(x, y - 1, 3, patch, border);
        V_DrawSmallColoredPatch(x + 1, y - 1, 3, patch, border);
        V_DrawSmallColoredPatch(x - 1, y, 3, patch, border);
        V_DrawSmallColoredPatch(x + 1, y, 3, patch, border);
        V_DrawSmallColoredPatch(x - 1, y + 1, 3, patch, border);
        V_DrawSmallColoredPatch(x, y + 1, 3, patch, border);
        V_DrawSmallColoredPatch(x + 1, y + 1, 3, patch, border);

        V_DrawSmallTintedPatch(x, y, 3, patch,
            (available || r_hud_translucency ? tint : darktint));

        for (int yy = top; yy < bottom; yy++)
            for (int xx = left; xx < right; xx++)
            {
                const int   i = yy * SCREENWIDTH + xx;
                const byte  srccolor = screens[3][i];

                if (r_hud_translucency)
                    screens[0][i] = ((available && fade == 4) ? srccolor :
                        (available ? fadetint : unavailabletint)[(srccolor << 8) + screens[0][i]]);
                else
                    screens[0][i] = srccolor;
            }
    }
}

void ST_DrawCarousel(int x, int y)
{
    int offset = x;
    int weaponcount;

    if (takingcleancreenshot)
        return;

    if (!weaponcarousel || !duration || fade <= 0 || !(weaponcount = array_size(weaponicons)))
        return;

    if (smoothtransitions && distance)
    {
        const uint64_t  delta = I_GetTimeMS() - lasttime;

        if (delta < 125)
        {
            const float fx = 1.0f - delta / 125.0f;

            offset += lroundf(distance * fx * fx);
        }
    }

    CarouselDrawIcon(offset, y, weaponicons[selectedindex]);

    if (weaponcount < 3)
    {
        for (int i = selectedindex + 1, j = 1; i < weaponcount; i++, j++)
            CarouselDrawIcon(offset + j * 64, y, weaponicons[i]);

        for (int i = selectedindex - 1, j = 1; i >= 0; i--, j++)
            CarouselDrawIcon(offset - j * 64, y, weaponicons[i]);
    }
    else
    {
        const int   direction = (distance >= 0 ? -1 : 1);
        const int   firstcount = (weaponcount == 3 ? 1 : 2);
        const int   secondcount = (weaponcount == 4 ? 1 : firstcount);

        for (int i = 1; i <= firstcount; i++)
            CarouselDrawIcon(offset + direction * i * 64, y,
                weaponicons[((selectedindex + direction * i) % weaponcount + weaponcount) % weaponcount]);

        for (int i = 1; i <= secondcount; i++)
            CarouselDrawIcon(offset - direction * i * 64, y,
                weaponicons[((selectedindex - direction * i) % weaponcount + weaponcount) % weaponcount]);
    }
}
