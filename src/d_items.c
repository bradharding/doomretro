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
#include <string.h>

#include "d_items.h"
#include "i_system.h"
#include "info.h"
#include "m_fixed.h"
#include "sounds.h"
#include "states.h"

static weaponinfo_t builtinweapons[NUMWEAPONS] =
{
    // fists
    {
        /* name               */ "fists",
        /* weaponsprite       */ 0,
        /* ammosprite         */ 0,
        /* ammotype           */ am_noammo,
        /* ammoname           */ "",
        /* ammoplural         */ "",
        /* ammopershot        */ 1,
        /* upstate            */ S_PUNCHUP,
        /* downstate          */ S_PUNCHDOWN,
        /* readystate         */ S_PUNCH,
        /* atkstate           */ S_PUNCH1,
        /* flashstate         */ S_NULL,
        /* recoil             */ 0,
        /* lowrumble          */ 37500,
        /* highrumble         */ 37500,
        /* tics               */ 10,
        /* prevweapon         */ wp_id24calamityblade,
        /* nextweapon         */ wp_chainsaw,
        /* sound              */ sfx_none,
        /* flags              */ (WPF_FLEEMELEE | WPF_AUTOSWITCHFROM | WPF_NOAUTOSWITCHTO),
        /* key                */ '1',
        /* carouselicon       */ "SMFIST",
        /* carouselpickupicon */ "DRHUDWP0",
        /* carouselyoffset    */ -3,
        /* carouselorder      */ 0
    },

    // pistol
    {
        /* name               */ "pistol",
        /* weaponsprite       */ 0,
        /* ammosprite         */ SPR_CLIP,
        /* ammotype           */ am_clip,
        /* ammoname           */ "bullet",
        /* ammoplural         */ "bullets",
        /* ammopershot        */ 1,
        /* upstate            */ S_PISTOLUP,
        /* downstate          */ S_PISTOLDOWN,
        /* readystate         */ S_PISTOL,
        /* atkstate           */ S_PISTOL1,
        /* flashstate         */ S_PISTOLFLASH,
        /* recoil             */ 4,
        /* lowrumble          */ 35000,
        /* highrumble         */ 35000,
        /* tics               */ 8,
        /* prevweapon         */ wp_chainsaw,
        /* nextweapon         */ wp_shotgun,
        /* sound              */ sfx_pistol,
        /* flags              */ WPF_AUTOSWITCHFROM,
        /* key                */ '2',
        /* carouselicon       */ "SMPISG",
        /* carouselpickupicon */ "DRHUDWP1",
        /* carouselyoffset    */ 0,
        /* carouselorder      */ 2
    },

    // shotgun
    {
        /* name               */ original_mobjinfo[MT_SHOTGUN].name1,
        /* weaponsprite       */ SPR_SHOT,
        /* ammosprite         */ SPR_SHEL,
        /* ammotype           */ am_shell,
        /* ammoname           */ "shell",
        /* ammoplural         */ "shells",
        /* ammopershot        */ 1,
        /* upstate            */ S_SGUNUP,
        /* downstate          */ S_SGUNDOWN,
        /* readystate         */ S_SGUN,
        /* atkstate           */ S_SGUN1,
        /* flashstate         */ S_SGUNFLASH1,
        /* recoil             */ 8,
        /* lowrumble          */ 45000,
        /* highrumble         */ 45000,
        /* tics               */ 14,
        /* prevweapon         */ wp_pistol,
        /* nextweapon         */ wp_supershotgun,
        /* sound              */ sfx_shotgn,
        /* flags              */ WPF_NOFLAG,
        /* key                */ '3',
        /* carouselicon       */ "SMSHOT",
        /* carouselpickupicon */ "SHOTA0",
        /* carouselyoffset    */ 0,
        /* carouselorder      */ 3
    },

    // chaingun
    {
        /* name               */ original_mobjinfo[MT_CHAINGUN].name1,
        /* weaponsprite       */ SPR_MGUN,
        /* ammosprite         */ SPR_CLIP,
        /* ammotype           */ am_clip,
        /* ammoname           */ "bullet",
        /* ammoplural         */ "bullets",
        /* ammopershot        */ 1,
        /* upstate            */ S_CHAINUP,
        /* downstate          */ S_CHAINDOWN,
        /* readystate         */ S_CHAIN,
        /* atkstate           */ S_CHAIN1,
        /* flashstate         */ S_CHAINFLASH1,
        /* recoil             */ 4,
        /* lowrumble          */ 35000,
        /* highrumble         */ 35000,
        /* tics               */ 8,
        /* prevweapon         */ wp_supershotgun,
        /* nextweapon         */ wp_missile,
        /* sound              */ sfx_pistol,
        /* flags              */ WPF_NOFLAG,
        /* key                */ '4',
        /* carouselicon       */ "SMMGUN",
        /* carouselpickupicon */ "MGUNA0",
        /* carouselyoffset    */ 0,
        /* carouselorder      */ 5
    },

    // rocket launcher
    {
        /* name               */ original_mobjinfo[MT_MISC27].name1,
        /* weaponsprite       */ SPR_LAUN,
        /* ammosprite         */ SPR_ROCK,
        /* ammotype           */ am_misl,
        /* ammoname           */ "rocket",
        /* ammoplural         */ "rockets",
        /* ammopershot        */ 1,
        /* upstate            */ S_MISSILEUP,
        /* downstate          */ S_MISSILEDOWN,
        /* readystate         */ S_MISSILE,
        /* atkstate           */ S_MISSILE1,
        /* flashstate         */ S_MISSILEFLASH1,
        /* recoil             */ 16,
        /* lowrumble          */ 60000,
        /* highrumble         */ 60000,
        /* tics               */ 20,
        /* prevweapon         */ wp_chaingun,
        /* nextweapon         */ wp_plasma,
        /* sound              */ sfx_rlaunc,
        /* flags              */ WPF_NOAUTOFIRE,
        /* key                */ '5',
        /* carouselicon       */ "SMLAUN",
        /* carouselpickupicon */ "LAUNA0",
        /* carouselyoffset    */ 0,
        /* carouselorder      */ 6
    },

    // plasma rifle
    {
        /* name               */ original_mobjinfo[MT_MISC28].name1,
        /* weaponsprite       */ SPR_PLAS,
        /* ammosprite         */ SPR_CELL,
        /* ammotype           */ am_cell,
        /* ammoname           */ "cell",
        /* ammoplural         */ "cells",
        /* ammopershot        */ 1,
        /* upstate            */ S_PLASMAUP,
        /* downstate          */ S_PLASMADOWN,
        /* readystate         */ S_PLASMA,
        /* atkstate           */ S_PLASMA1,
        /* flashstate         */ S_PLASMAFLASH1,
        /* recoil             */ 4,
        /* lowrumble          */ 50000,
        /* highrumble         */ 50000,
        /* tics               */ 10,
        /* prevweapon         */ wp_missile,
        /* nextweapon         */ wp_bfg,
        /* sound              */ sfx_plasma,
        /* flags              */ WPF_NOFLAG,
        /* key                */ '6',
        /* carouselicon       */ "SMPLAS",
        /* carouselpickupicon */ "PLASA0",
        /* carouselyoffset    */ 0,
        /* carouselorder      */ 7
    },

    // BFG-9000
    {
        /* name               */ original_mobjinfo[MT_MISC25].name1,
        /* weaponsprite       */ SPR_BFUG,
        /* ammosprite         */ SPR_CELL,
        /* ammotype           */ am_cell,
        /* ammoname           */ "cell",
        /* ammoplural         */ "cells",
        /* ammopershot        */ BFGCELLS,
        /* upstate            */ S_BFGUP,
        /* downstate          */ S_BFGDOWN,
        /* readystate         */ S_BFG,
        /* atkstate           */ S_BFG1,
        /* flashstate         */ S_BFGFLASH1,
        /* recoil             */ 16,
        /* lowrumble          */ 50000,
        /* highrumble         */ 50000,
        /* tics               */ 30,
        /* prevweapon         */ wp_plasma,
        /* nextweapon         */ wp_id24incinerator,
        /* sound              */ sfx_bfg,
        /* flags              */ WPF_NOAUTOFIRE,
        /* key                */ '7',
        /* carouselicon       */ "SMBFGG",
        /* carouselpickupicon */ "BFUGA0",
        /* carouselyoffset    */ -7,
        /* carouselorder      */ 8
    },

    // chainsaw
    {
        /* name               */ original_mobjinfo[MT_MISC26].name1,
        /* weaponsprite       */ SPR_CSAW,
        /* ammosprite         */ 0,
        /* ammotype           */ am_noammo,
        /* ammoname           */ "",
        /* ammoplural         */ "",
        /* ammopershot        */ 1,
        /* upstate            */ S_SAWUP,
        /* downstate          */ S_SAWDOWN,
        /* readystate         */ S_SAW,
        /* atkstate           */ S_SAW1,
        /* flashstate         */ S_NULL,
        /* recoil             */ -2,
        /* lowrumble          */ 50000,
        /* highrumble         */ 50000,
        /* tics               */ 10,
        /* prevweapon         */ wp_fist,
        /* nextweapon         */ wp_pistol,
        /* sound              */ sfx_none,
        /* flags              */ (WPF_NOTHRUST | WPF_FLEEMELEE | WPF_NOAUTOSWITCHTO),
        /* key                */ '1',
        /* carouselicon       */ "SMCSAW",
        /* carouselpickupicon */ "CSAWA0",
        /* carouselyoffset    */ -3,
        /* carouselorder      */ 1
    },

    // super shotgun
    {
        /* name               */ original_mobjinfo[MT_SUPERSHOTGUN].name1,
        /* weaponsprite       */ SPR_SGN2,
        /* ammosprite         */ SPR_SHEL,
        /* ammotype           */ am_shell,
        /* ammoname           */ "shell",
        /* ammoplural         */ "shells",
        /* ammopershot        */ 2,
        /* upstate            */ S_DSGUNUP,
        /* downstate          */ S_DSGUNDOWN,
        /* readystate         */ S_DSGUN,
        /* atkstate           */ S_DSGUN1,
        /* flashstate         */ S_DSGUNFLASH1,
        /* recoil             */ 16,
        /* lowrumble          */ 60000,
        /* highrumble         */ 60000,
        /* tics               */ 14,
        /* prevweapon         */ wp_shotgun,
        /* nextweapon         */ wp_chaingun,
        /* sound              */ sfx_dshtgn,
        /* flags              */ WPF_NOFLAG,
        /* key                */ '3',
        /* carouselicon       */ "SMSGN2",
        /* carouselpickupicon */ "SGN2A0",
        /* carouselyoffset    */ 0,
        /* carouselorder      */ 4
    },

    // ID24 incinerator
    {
        /* name               */ "incinerator",
        /* weaponsprite       */ 0,
        /* ammosprite         */ 0,
        /* ammotype           */ am_fuel,
        /* ammoname           */ "fuel",
        /* ammoplural         */ "fuel",
        /* ammopershot        */ 1,
        /* upstate            */ S_NULL,
        /* downstate          */ S_NULL,
        /* readystate         */ S_NULL,
        /* atkstate           */ S_NULL,
        /* flashstate         */ S_NULL,
        /* recoil             */ 4,
        /* lowrumble          */ 50000,
        /* highrumble         */ 50000,
        /* tics               */ 10,
        /* prevweapon         */ wp_bfg,
        /* nextweapon         */ wp_id24calamityblade,
        /* sound              */ sfx_none,
        /* flags              */ WPF_NOFLAG,
        /* key                */ '8',
        /* carouselicon       */ "SMFLAM",
        /* carouselpickupicon */ "INCNA0",
        /* carouselyoffset    */ 0,
        /* carouselorder      */ 9
    },

    // ID24 calamity blade
    {
        /* name               */ "calamity blade",
        /* weaponsprite       */ 0,
        /* ammosprite         */ 0,
        /* ammotype           */ am_fuel,
        /* ammoname           */ "fuel",
        /* ammoplural         */ "fuel",
        /* ammopershot        */ 10,
        /* upstate            */ S_NULL,
        /* downstate          */ S_NULL,
        /* readystate         */ S_NULL,
        /* atkstate           */ S_NULL,
        /* flashstate         */ S_NULL,
        /* recoil             */ 16,
        /* lowrumble          */ 50000,
        /* highrumble         */ 50000,
        /* tics               */ 30,
        /* prevweapon         */ wp_id24incinerator,
        /* nextweapon         */ wp_fist,
        /* sound              */ sfx_none,
        /* flags              */ WPF_NOAUTOFIRE,
        /* key                */ '9',
        /* carouselicon       */ "SMHEAT",
        /* carouselpickupicon */ "CBLDA0",
        /* carouselyoffset    */ -7,
        /* carouselorder      */ 10
    }
};

static ammoinfo_t   builtinammo[NUMAMMO];
static int          builtinmaxammo[NUMAMMO] = { 200, 50, 300, 50, 150 };
static int          builtinclipammo[NUMAMMO] = { 10, 4, 20, 1, 10 };

weaponinfo_t        *weaponinfo = builtinweapons;
ammoinfo_t          *ammoinfo = builtinammo;
int                 *maxammo = builtinmaxammo;
int                 *clipammo = builtinclipammo;
int                 numweapons = NUMWEAPONS;
int                 numammo = NUMAMMO;

static int          weaponcapacity = NUMWEAPONS;
static int          ammocapacity = NUMAMMO;

static void *D_GrowItems(void *items, const void *builtins, size_t size, int count, int capacity)
{
    if (items == builtins)
    {
        void    *grown = I_Malloc(capacity * size);

        memcpy(grown, items, count * size);
        return grown;
    }

    return I_Realloc(items, capacity * size);
}

static void D_SetWeaponDefaults(weaponinfo_t *weapon)
{
    weapon->allowswitchweapon = wp_nochange;
    weapon->noswitchweapon = wp_nochange;
    weapon->allowswitchitem = -1;
    weapon->noswitchitem = -1;
}

void D_EnsureWeaponInfoCapacity(const int index)
{
    if (index >= weaponcapacity)
    {
        weaponcapacity = MAX(index + 1, weaponcapacity * 2);
        weaponinfo = D_GrowItems(weaponinfo, builtinweapons, sizeof(*weaponinfo), numweapons, weaponcapacity);
    }

    while (numweapons <= index)
    {
        weaponinfo_t    *weapon = &weaponinfo[numweapons++];

        memset(weapon, 0, sizeof(*weapon));

        weapon->name = "custom weapon";
        weapon->ammotype = am_noammo;
        weapon->carouselicon = "SMUNKN";
        weapon->carouselorder = -1;
        weapon->slot = -1;
        weapon->slotpriority = -1;
        weapon->switchpriority = -1;

        D_SetWeaponDefaults(weapon);
    }
}

static void D_SetAmmoDefaults(ammoinfo_t *ammo)
{
    memset(ammo, 0, sizeof(*ammo));

    ammo->skill[0] = 2 * FRACUNIT;
    ammo->skill[1] = FRACUNIT;
    ammo->skill[2] = FRACUNIT;
    ammo->skill[3] = FRACUNIT;
    ammo->skill[4] = 2 * FRACUNIT;
}

void D_EnsureAmmoInfoCapacity(const int index)
{
    if (index >= ammocapacity)
    {
        ammocapacity = MAX(index + 1, ammocapacity * 2);
        ammoinfo = D_GrowItems(ammoinfo, builtinammo, sizeof(*ammoinfo), numammo, ammocapacity);
        maxammo = D_GrowItems(maxammo, builtinmaxammo, sizeof(*maxammo), numammo, ammocapacity);
        clipammo = D_GrowItems(clipammo, builtinclipammo, sizeof(*clipammo), numammo, ammocapacity);
    }

    while (numammo <= index)
    {
        D_SetAmmoDefaults(&ammoinfo[numammo]);
        maxammo[numammo] = clipammo[numammo] = 0;
        numammo++;
    }
}

void D_SetLegacyAmmoAmounts(const ammotype_t type)
{
    ammoinfo_t  *ammo = &ammoinfo[type];
    const int   clip = clipammo[type];

    ammo->upgradedmax = MIN(maxammo[type], INT_MAX / 2) * 2;
    ammo->amounts[0][0] = clip;
    ammo->amounts[0][1] = MIN(clip, INT_MAX / 5) * 5;
    ammo->amounts[0][2] = MIN(clip, INT_MAX / 2) * 2;
    ammo->amounts[0][3] = clip;

    for (int i = 0; i < 4; i++)
        ammo->amounts[1][i] = ammo->amounts[0][i] / 2;

    ammo->deathmatchweapon = ammo->amounts[0][1];
}

void D_InitItemInfo(void)
{
    static const int    slots[NUMWEAPONS] = { 1, 2, 3, 4, 5, 6, 7, 1, 3, 8, 9 };
    static const int    priorities[NUMWEAPONS] = { 0, 6, 7, 8, 4, 10, 2, 5, 9, 11, 3 };

    for (int i = 0; i < NUMWEAPONS; i++)
    {
        D_SetWeaponDefaults(&weaponinfo[i]);
        weaponinfo[i].slot = slots[i];
        weaponinfo[i].slotpriority = (i == wp_chainsaw || i == wp_supershotgun);
        weaponinfo[i].switchpriority = priorities[i];
    }

    weaponinfo[wp_fist].initialowned = true;
    weaponinfo[wp_fist].noswitchweapon = wp_chainsaw;
    weaponinfo[wp_fist].allowswitchitem = 18;   // berserk
    weaponinfo[wp_pistol].initialowned = true;
    weaponinfo[wp_pistol].initialraised = true;

    for (int i = 0; i < NUMAMMO; i++)
    {
        D_SetAmmoDefaults(&ammoinfo[i]);
        D_SetLegacyAmmoAmounts(i);
    }

    ammoinfo[am_clip].initial = 50;
}

char *powerups[NUMPOWERS] =
{
    "",
    original_mobjinfo[MT_INV].name1,     // invincibility
    original_mobjinfo[MT_MISC13].name1,  // berserk
    original_mobjinfo[MT_INS].name1,     // partial invisibility
    original_mobjinfo[MT_MISC14].name1,  // radiation shielding suit
    original_mobjinfo[MT_MISC15].name1,  // computer area map
    original_mobjinfo[MT_MISC16].name1   // light amplification visor
};
