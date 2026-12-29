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

#include <time.h>

#include "c_obituary.h"
#include "d_event.h"
#include "doomdef.h"
#include "doomtype.h"
#include "hu_lib.h"
#include "r_defs.h"

#define CONSOLESTRINGSMAX                   1024

#define CONSOLEFONTSTART                    32
#define CONSOLEFONTEND                      255
#define CONSOLEFONTSIZE                     (CONSOLEFONTEND - CONSOLEFONTSTART + 1)

#define CONSOLEAUTOMAPBEVELCOLOR            6
#define CONSOLEBACKCOLOR                    1
#define CONSOLEBEVELCOLOR                   0
#define CONSOLEBOLDCOLOR                    80
#define CONSOLEBOLDITALICSCOLOR             93
#define CONSOLEEDGECOLOR1                   176
#define CONSOLEEDGECOLOR2                   182
#define CONSOLEEDGECOLORCHEX1               114
#define CONSOLEEDGECOLORCHEX2               120
#define CONSOLECARETCOLOR                   4
#define CONSOLEDIVIDERCOLOR                 100
#define CONSOLEINPUTCOLOR                   4
#define CONSOLEOUTPUTCOLOR                  88
#define CONSOLEPLAYERMESSAGECOLOR           161
#define CONSOLESCROLLBARFACECOLOR           96
#define CONSOLESCROLLBARTRACKCOLOR          100
#define CONSOLESELECTEDINPUTBACKGROUNDCOLOR 100
#define CONSOLESELECTEDINPUTCOLOR           4
#define CONSOLEWARNINGBOLDCOLOR             176
#define CONSOLEWARNINGCOLOR                 180

#define NOBOLDCOLOR                         -1
#define NOBACKGROUNDCOLOR                   -1

#define CONSOLEDOWNSIZE                     28

#define CONSOLEDRAGZONE                     4
#define CONSOLEDRAGDELTA                    4
#define CONSOLEEDGEHEIGHT                   7
#define CONSOLEEDGEY                        2
#define CONSOLEEDGEHOTSPOTHEIGHT            10
#define CONSOLEFULLSCREENTHRESHOLD          500

#define CONSOLEHALFHEIGHT                   (SCREENHEIGHT / 2 - 1)
#define CONSOLEHEIGHT                       (consolefullscreen ? SCREENHEIGHT - 5 : CONSOLEHALFHEIGHT)

#define CONSOLELINES                        (consolefullscreen ? 27 : 13)
#define CONSOLETEXTX                        (vid_widescreen ? MAX(MAXWIDESCREENDELTA - 18, 10) : 10)
#define CONSOLETEXTMAXLENGTH                1024
#define CONSOLELINEHEIGHT                   14
#define CONSOLEWRAPS                        32
#define CONSOLEOUTPUTGAP                    3

#define CONSOLESCROLLBARWIDTH               5
#define CONSOLESCROLLBARMINHEIGHT           15
#define CONSOLESCROLLBARX                   (SCREENWIDTH - CONSOLETEXTX - CONSOLESCROLLBARWIDTH)
#define CONSOLESCROLLBARRIGHT               (CONSOLESCROLLBARX + CONSOLESCROLLBARWIDTH)

#define CONSOLETEXTPIXELWIDTH               (SCREENWIDTH - CONSOLETEXTX * 2 - (scrollbardrawn ? CONSOLESCROLLBARWIDTH + 18 : 10))
#define CONSOLEDIVIDERWIDTH                 (CONSOLETEXTPIXELWIDTH + 10)
#define CONSOLEHEADERWIDTH                  (CONSOLETEXTPIXELWIDTH + 10)

#define CONSOLEINPUTX                       CONSOLETEXTX
#define CONSOLEINPUTY                       (CONSOLEHEIGHT - 16)

#define CONSOLEINPUTPIXELWIDTH              (SCREENWIDTH - CONSOLETEXTX * 2 - brandwidth - 2)
#define CONSOLEINPUTDOUBLECLICKTIME         500
#define CONSOLEINPUTDOUBLECLICKDISTANCE     8

#define OVERLAYTEXTX                        I_GetOverlayTextX()
#define OVERLAYTEXTY                        17
#define OVERLAYLINEHEIGHT                   14
#define OVERLAYSPACING                      7
#define OVERLAYFPSGRAPHWIDTH                44
#define OVERLAYFPSGRAPHHEIGHT               8

#define MAPOVERLAYTEXTX                     18
#define MAPOVERLAYTEXTY                     18

#define WARNINGWIDTH                        13

#define EMPTYVALUE                          "\"\""

#define stringize(text)                     #text

#define BOLDON                              "\x1A"
#define BOLDONCHAR                          '\x1A'
#define BOLDOFF                             "\x1B"
#define BOLDOFFCHAR                         '\x1B'
#define ITALICSON                           "\x1C"
#define ITALICSONCHAR                       '\x1C'
#define ITALICSOFF                          "\x1D"
#define ITALICSOFFCHAR                      '\x1D'
#define MONOSPACEDON                        "\x1E"
#define MONOSPACEDONCHAR                    '\x1E'
#define MONOSPACEDOFF                       "\x1F"
#define MONOSPACEDOFFCHAR                   '\x1F'

#define BOLD(text)                          BOLDON text BOLDOFF
#define NOBOLD(text)                        BOLDOFF text BOLDON
#define BOLDER(text)                        BOLDON BOLDON text BOLDOFF BOLDOFF
#define ITALICS(text)                       ITALICSON text ITALICSOFF
#define BOLDITALICS(text)                   ITALICS(BOLD(text))
#define MONOSPACED(text)                    MONOSPACEDON text MONOSPACEDOFF

#if defined(_WIN32)
#define SDL_FILENAME                        "SDL2.dll"
#define SDL_MIXER_FILENAME                  "SDL2_mixer.dll"
#elif defined(__APPLE__)
#define SDL_FILENAME                        "SDL2"
#define SDL_MIXER_FILENAME                  "SDL2_mixer"
#else
#define SDL_FILENAME                        "SDL2.so"
#define SDL_MIXER_FILENAME                  "SDL2_mixer.so"
#endif

#define MAXTABS                             10

#define BINDLISTHEADER                      "CONTROL\t+ACTION/COMMAND(S)"
#define ALIASLISTHEADER                     "ALIAS\tCOMMAND(S)"
#define CMDLISTHEADER                       "CCMD\tDESCRIPTION"
#define CVARLISTHEADER                      "CVAR\tVALUE\tDESCRIPTION"
#define MAPLISTHEADER                       "\tMAP\tTITLE\tAUTHOR\tWAD"
#define MAPSTATSHEADER                      "STAT\tVALUE"
#define PLAYERSTATSHEADER                   "STAT\tCURRENT MAP\tTOTAL"
#define THINGLISTHEADER                     "\tTYPE\tDESCRIPTION\tPOSITION\tANGLE"

typedef enum
{
    inputstring,
    cheatstring,
    outputstring,
    dividerstring,
    warningstring,
    playerwarningstring,
    playermessagestring,
    headerstring,
    obituarystring,
    playerobituarystring,
    STRINGTYPES
} stringtype_t;

typedef struct
{
    char            string[1024];
    int             count;
    stringtype_t    stringtype;
    int             wrap[CONSOLEWRAPS];
    int             wrapwidth;
    int             indent;
    patch_t         *header;
    int             tabs[MAXTABS];
    struct tm       timestamp;
    obituaryinfo_t  obituary;
    int             warninglevel;
} console_t;

typedef struct
{
    char            *input;
    int             caretpos;
    int             selectstart;
    int             selectend;
} undohistory_t;

typedef struct
{
    const char      char1;
    const char      char2;
    const int       adjust;
} kern_t;

typedef struct
{
    int             x, y;
    int             width;
    int             height;
} overlayrect_t;

extern patch_t          *consolefont[CONSOLEFONTSIZE];
extern patch_t          *lsquote;
extern patch_t          *ldquote;
extern patch_t          *unknownchar;
extern patch_t          *altunderscores;
extern patch_t          *altbuddha;

extern patch_t          *aliaslist;
extern patch_t          *bindlist;
extern patch_t          *cmdlist;
extern patch_t          *cvarlist;
extern patch_t          *maplist;
extern patch_t          *mapstats;
extern patch_t          *playerstats;
extern patch_t          *thinglist;

extern console_t        *console;

extern bool             consoleactive;
extern bool             consoleoverlaymenu;
extern int              consoleheight;
extern int              consoledragheight;
extern bool             draggingconsoleedge;
extern int              consoledirection;
extern bool             consolefullscreen;
extern bool             consoleopenedbyconsolekey;
extern bool             ignoreconsolekey;
extern uint64_t         consolekeydowntime;
extern int              consoleedgecolor1;

extern char             consoleinput[255];
extern int              numconsolestrings;
extern size_t           consolestringsmax;

extern int              caretpos;
extern int              selectstart;
extern int              selectend;

extern bool             pathoverlay;

extern char             consolecheat[255];
extern char             consolecheatparm[3];
extern bool             consoleparmsquoted;
extern int              outputhistory;

extern bool             dontrestoremousepointeronshow;
extern bool             consoleignoreleftbutton;

extern bool             gotoverlaytextcolors;

extern const kern_t     kern[];
extern const kern_t     altkern[];

extern uint64_t         fpsgraphlastupdate;

bool C_Autocomplete(char *input, const size_t size, int *caret, const bool reverse);
void C_BuildDither(byte *map);
void C_CreateTimeStamp(const int index);
void C_Input(const char *string, ...);
void C_Cheat(const char *string);
void C_IntegerCVAROutput(const char *cvar, const int value);
void C_IntegerCVAROutputNoRepeat(const char *cvar, const int value);
void C_PercentCVAROutput(const char *cvar, const int value);
void C_StringCVAROutput(const char *cvar, const char *string);
void C_Output(const char *string, ...);
void C_TabbedOutput(const int tabs[MAXTABS], const char *string, ...);
void C_Header(const int tabs[MAXTABS], patch_t *header, const char *string);
void C_Warning(const int warninglevel, const char *string, ...);
void C_PlayerMessage(const char *string, ...);
void C_PlayerMessageAsIs(const char *string, ...);
void C_PlayerWarning(const char *string, ...);
char *C_GetPlayerName(void);
void C_InvalidateConsoleHistoryIndexFrom(int index);
void C_ResetWrappedLines(void);
void C_AddConsoleDivider(void);
void C_ClearConsole(void);
void C_Init(void);
void C_PlayConsoleSound(void);
void C_ShowConsole(bool reset);
void C_HideConsole(void);
void C_HideConsoleAndMenu(void);
void C_HideConsoleFast(void);
void C_BeginOpenConsoleDrag(void);
void C_UpdateOpenConsoleDrag(const int height);
void C_EndOpenConsoleDrag(void);
void C_DrawConsoleEdge(int y);
void C_Drawer(void);
void C_ExecuteInputString(const char *input);
bool C_ExecuteInput(char *input);
bool C_ValidateInput(const char *input);
bool C_Responder(event_t *ev);
void C_PrintSDLVersions(void);
const byte *C_GetOverlayTextTintTab(void);
bool C_OverlayBorderHasShadow(void);
void C_DrawOverlayBorder(const int x, const int y, const int width, const int height, const int thickness);
void C_ResumeFPSGraph(void);
void C_UpdateOverlays(void);
void C_RestoreOverlays(void);
void C_ReapplyOverlays(void);
void C_UpdateTimerOverlay(void);
void C_UpdatePathOverlay(void);
void C_UpdatePlayerStatsOverlay(void);
void C_UpdatePlayerPositionOverlay(void);
const float *C_BlurScreenGray(void);
void C_DitherRow(const float *rgb, byte *dest, const int y, const byte *remap);
int C_GetQuotePairing(const char *text, const int len, const int i);
int C_TextWidth(const char *text, const int tabs[MAXTABS], const bool formatting, const bool kerning);
int C_LayoutText(const int x, const char *text, const unsigned char prevletter,
    const unsigned char prevletter2, void drawglyph(const int, const int, const patch_t *, const int,
    const int, const int, const bool, const byte *));

#if defined(_WIN32)
void C_PrintCompileDate(void);
#endif
