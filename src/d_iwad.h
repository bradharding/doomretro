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

#include "doomdef.h"
#include "w_file.h"

extern char screenshotfolder[MAX_PATH];

char *D_FindWADByName(char *filename);
char *D_TryFindWADByName(char *filename);
char *D_FindIWAD(void);
char *D_GetScreenshotFolder(void);
void D_SetSaveGameFolder(bool output);
gamemode_t D_GetIWADGameMode(const wadfile_t *iwad);
void D_AutoloadForIWAD(wadfile_t *iwad, gamemode_t mode);
void D_AutoloadForPWAD(char *filename);
void D_AddAutoloadSubfolder(const char *folder);
void D_OutputAutoloadFolders(void);
void D_SetAutoloadFolder(gamemission_t iwadmission);
void D_SetScreenshotsFolder(void);
void D_IdentifyVersion(void);
void D_SetGameDescription(void);
void D_IdentifyIWADByName(char *name);
void D_InitWADfolder(void);
