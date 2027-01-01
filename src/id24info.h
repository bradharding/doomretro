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

#pragma once

#include "doomtype.h"

#define ID24_SHOCKTROOPER_HEAD_OFFSET 12

// set when id24res.wad has been found and loaded
extern bool id24res;
extern int  id24firstmobj;
extern int  id24nummobjs;

extern int  id24fuelcantype;
extern int  id24fueltanktype;
extern int  id24calamitybladetype;
extern int  id24incineratortype;
extern int  id24officelamptype;

extern int  id24incineratorprojectiletype;
extern int  id24calamitybladeprojectiletype;
extern int  id24calamitybladeflashsprite;

void ID24_Init(void);
bool ID24_IsPlaceable(const int type);
int  ID24_StatType(const int type);
const char *ID24_StatPlural(const int type);
int  ID24_State(const int offset);
bool ID24_IsState(int state);

bool ID24_Active(void);
void ID24_Activate(void);
