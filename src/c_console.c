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

#if defined(_WIN32)
#include <Windows.h>
#endif

#include "SDL_mixer.h"

#include "am_map.h"
#include "c_cmds.h"
#include "c_console.h"
#include "c_obituary.h"
#include "d_main.h"
#include "d_deh.h"
#include "doomstat.h"
#include "g_game.h"
#include "hu_stuff.h"
#include "i_colors.h"
#include "i_controller.h"
#include "i_swap.h"
#include "i_system.h"
#include "i_timer.h"
#include "id24info.h"
#include "m_cheat.h"
#include "m_config.h"
#include "m_menu.h"
#include "m_misc.h"
#include "p_spec.h"
#include "s_sound.h"
#include "st_stuff.h"
#include "v_screenshots.h"
#include "v_video.h"
#include "version.h"
#include "w_wad.h"

console_t               *console = NULL;

bool                    consoleactive = false;
bool                    consoleoverlaymenu = false;
int                     consoleheight = 0;
int                     consoledragheight;
bool                    draggingconsoleedge;
int                     consoledirection = -1;
bool                    consolefullscreen;
static bool             consoleshrinktohalf;
bool                    consoleopenedbyconsolekey;
bool                    ignoreconsolekey;
uint64_t                consolekeydowntime;
static int              scrolloffset;
static bool             scrolloffsetheld;
static bool             scrollbarshadowheld;
static int              scrolloffsetheldhistory;
static int              scrolloffsetheldoffset;
static int              scrollspeed = TICRATE;
static bool             autoscrolling;
static bool             autoscrolltotop;
static int              autoscrollpos;
static bool             autoscrolltargeted;
static int              autoscrolltargetpos;
static uint64_t         autoscrolltime;

patch_t                 *consolefont[CONSOLEFONTSIZE];
patch_t                 *unknownchar;
patch_t                 *altunderscores;
patch_t                 *altbuddha;
patch_t                 *lsquote;
patch_t                 *ldquote;

static patch_t          *brand;
static patch_t          *endash;
static patch_t          *trademark;
static patch_t          *copyright;
static patch_t          *regomark;
static patch_t          *multiply;
static patch_t          *warning;
static patch_t          *fps;
static patch_t          *ampm[2];
static patch_t          *colorback;

patch_t                 *aliaslist;
patch_t                 *bindlist;
patch_t                 *cmdlist;
patch_t                 *cvarlist;
patch_t                 *maplist;
patch_t                 *mapstats;
patch_t                 *playerstats;
patch_t                 *thinglist;

static short            brandwidth;
static short            brandheight;
static short            spacewidth;
static short            altbuddhawidth;
static short            fpswidth;
static short            ampmwidth;
static short            colorbackwidth;

char                    consoleinput[255] = "";
int                     numconsolestrings = 0;
static int              numvisibleconsolerows = 0;
size_t                  consolestringsmax = 0;

static size_t           undolevels;
static undohistory_t    *undohistory;
static size_t           maxundolevels;

static bool             showcaret = true;
static uint64_t         caretwait;
int                     caretpos;
int                     selectstart;
int                     selectend;

bool                    gotoverlaytextcolors;
static int              overlaytextcolor;
static int              overlaytextshadowcolor;
static const byte       *overlaytexttinttab;

bool                    pathoverlay;

char                    consolecheat[255];
char                    consolecheatparm[3];
bool                    consoleparmsquoted;

static int              inputhistory = -1;
int                     outputhistory = -1;
static int              outputhistoryoffset;
static bool             topofconsole;
static bool             cheatsequence;
static bool             cheatmask[255];
bool                    dontrestoremousepointeronshow;
bool                    consoleignoreleftbutton;

static int              suckswidth;
static int              timerwidth;
static int              timewidth;
static int              maxnumberwidth;
static int              zerowidth;

static byte             *consoleautomapbevelcolor;
static byte             *consolebevelcolor1;
static byte             *consolebevelcolor2;
static int              consoleboldcolor;
static int              consolebolditalicscolor;
int                     consoleedgecolor1;
static int              consoleedgecolor2;
static int              consolecaretcolor;
static int              consoledividercolor;
static int              consoleinputcolor;
static int              consoleoutputcolor;
static int              consoleplayermessagecolor;
static int              consolescrollbarfacecolor;
static int              consolescrollbartrackcolor;
static int              consoleselectedinputbackgroundcolor;
static int              consoleselectedinputcolor;
static int              consolewarningboldcolor;
static int              consolewarningcolor;

static int              consolecolors[STRINGTYPES];
static int              consoleboldcolors[STRINGTYPES];

static bool             scrollbardrawn;
static int              scrollbarfacestart;
static int              scrollbarfaceend;
static int              scrollbartrackheight;
static int              scrollbarfaceheight;
static bool             dragconsolescrollbaractive;
static bool             dragconsolescrollbarmoved;
static int              dragconsolescrollbarpointeroffset;
static int64_t          dragconsolescrollstartposition;
static int64_t          dragconsolescrolltargetposition;
static bool             consolesoundmuted;

static byte             tempscreen2[MAXSCREENAREA];

static int              *historyrowstarts;
static int              *historyentryrows;
static bool             *historyentryvisible;
static size_t           historyindexcapacity;
static int              historyindexcount;
static int              historyindexdirtyfrom;
static int              historyfirstvisible;
static bool             historyindexvalid;
static int              historyindexwidth;
static int              historyindexwarninglevel;
static bool             historyindexdevparm;
static bool             historyindexobituaries;
static bool             historyindexdefaultplayername;
static bool             historyindexberserkactive;
static int              historyindexenglish;
static int              historyindexplayergender;
static char             historyindexplayername[CONSOLETEXTMAXLENGTH];
static char             historyindexkilled[CONSOLETEXTMAXLENGTH];
static char             historyindexgibbed[CONSOLETEXTMAXLENGTH];
static char             historyindexberserk[64];

uint64_t                fpsgraphlastupdate;
static byte             overlaycleanframe[MAXSCREENAREA];
static byte             overlaydrawnframe[MAXSCREENAREA];
static overlayrect_t    overlayrect;
static int              overlayframearea;
static int              overlayconsolearea;
static bool             overlayspresented;

static int C_GetCurrentTopRow(void);
static int C_EnsureHistoryIndex(void);

static bool C_GetInputColor(int *color, int *valueoffset)
{
    char        cmd[128];
    const char  *cmdstart = consoleinput;
    const char  *valuestart;
    char        *valueend;
    long        value;
    size_t      cmdlen;

    while (isspace((unsigned char)*cmdstart))
        cmdstart++;

    valuestart = cmdstart;

    while (*valuestart && !isspace((unsigned char)*valuestart))
        valuestart++;

    cmdlen = (size_t)(valuestart - cmdstart);

    if (!cmdlen || cmdlen >= sizeof(cmd))
        return false;

    memcpy(cmd, cmdstart, cmdlen);
    cmd[cmdlen] = '\0';

    while (isspace((unsigned char)*valuestart))
        valuestart++;

    value = strtol(valuestart, &valueend, 10);

    if (valueend == valuestart || value < 0 || value > 255)
        return false;

    while (isspace((unsigned char)*valueend))
        valueend++;

    if (*valueend)
        return false;

    for (int i = 0; *consolecmds[i].name; i++)
        if (consolecmds[i].type == CT_CVAR && (consolecmds[i].flags & CF_COLOR)
            && (M_StringCompare(cmd, consolecmds[i].name)
                || M_StringCompare(cmd, consolecmds[i].altspelling)
                || M_StringCompare(cmd, consolecmds[i].alternate)))
        {
            *color = (int)value;
            *valueoffset = (int)(valuestart - consoleinput);
            return true;
        }

    return false;
}

void C_InvalidateConsoleHistoryIndexFrom(const int index)
{
    const int   dirtyfrom = MAX(0, index);

    if (!historyindexvalid || dirtyfrom >= historyindexcount)
        return;

    if (historyindexdirtyfrom < 0 || dirtyfrom < historyindexdirtyfrom)
        historyindexdirtyfrom = dirtyfrom;
}

void C_CreateTimeStamp(const int index)
{
    const time_t    now = time(NULL);
    struct tm       *currenttime = localtime(&now);

    console[index].timestamp = *currenttime;
}

static bool IsEmptyConsoleMessage(const char *string)
{
    while (*string)
    {
        const unsigned char c = (unsigned char)*string++;

        if (c == BOLDONCHAR || c == BOLDOFFCHAR
            || c == ITALICSONCHAR || c == ITALICSOFFCHAR
            || c == MONOSPACEDONCHAR || c == MONOSPACEDOFFCHAR)
            continue;

        if (!isspace(c))
            return false;
    }

    return true;
}

static bool C_PointOnConsoleBranding(const int x, const int y)
{
    const int   brandx = SCREENWIDTH - MAXWIDESCREENDELTA - brandwidth + (vid_widescreen ? 19 : 44);
    const int   brandy = consoleheight - brandheight + 2;

    return (x >= brandx && x < SCREENWIDTH && y >= brandy && y < brandy + brandheight);
}

static void C_ScrollToBottom(void)
{
    outputhistory = -1;
    outputhistoryoffset = 0;
    scrolloffset = 0;
    scrolloffsetheld = false;
    scrollbarshadowheld = false;
    autoscrolling = false;
}

static void C_ScrollToNewOutput(void)
{
    autoscrolltotop = false;
    autoscrolltargeted = false;

    if (smoothtransitions && consoleactive && !dragconsolescrollbaractive)
    {
        const int   startpos = (autoscrolling ? autoscrollpos :
                        MAX(0, (C_GetCurrentTopRow() + 1) * CONSOLELINEHEIGHT - scrolloffset));

        if (!autoscrolling)
            autoscrolltime = I_GetTimeMS();

        C_ScrollToBottom();
        autoscrollpos = startpos;
        autoscrolling = true;
    }
    else
        C_ScrollToBottom();
}

static void C_StoreConsoleString(char *dest, const char *src, const size_t dest_size)
{
#if defined(_WIN32)
    char    codepage[8] = "";

    if (GetLocaleInfoA(LOCALE_USER_DEFAULT, LOCALE_IDEFAULTANSICODEPAGE, codepage, sizeof(codepage)) > 1)
    {
        const UINT  consolecodepage = (UINT)atoi(codepage);

        if (consolecodepage && consolecodepage != CP_UTF8)
        {
            WCHAR   wide[CONSOLETEXTMAXLENGTH];
            char    buffer[CONSOLETEXTMAXLENGTH];

            if (MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, src, -1, wide, arrlen(wide))
                && WideCharToMultiByte(consolecodepage, 0, wide, -1, buffer, (int)sizeof(buffer), NULL, NULL))
            {
                M_StringCopy(dest, buffer, dest_size);
                return;
            }
        }
    }
#endif

    M_StringCopy(dest, src, dest_size);
}

void C_Input(const char *string, ...)
{
    va_list args;
    char    buffer[CONSOLETEXTMAXLENGTH];

    if (togglingvanilla)
        return;

    va_start(args, string);
    M_vsnprintf(buffer, CONSOLETEXTMAXLENGTH - 1, string, args);
    va_end(args);

    if (numconsolestrings >= (int)consolestringsmax)
        console = I_Realloc(console, (consolestringsmax += CONSOLESTRINGSMAX) * sizeof(*console));

    C_StoreConsoleString(console[numconsolestrings].string, buffer, sizeof(console[0].string));
    console[numconsolestrings].indent = 0;
    memset(console[numconsolestrings].wrap, 0, sizeof(console[0].wrap));
    console[numconsolestrings].wrapwidth = 0;
    console[numconsolestrings++].stringtype = inputstring;
    inputhistory = -1;

    C_ScrollToNewOutput();

    consoleinput[0] = '\0';
    caretpos = 0;
    selectstart = 0;
    selectend = 0;
}

void C_Cheat(const char *string)
{
    char        buffer[CONSOLETEXTMAXLENGTH];
    const int   len = (int)strlen(string);

    for (int i = 0; i < len; i++)
        buffer[i] = '\x95';

    buffer[len] = '\0';

    if (numconsolestrings >= (int)consolestringsmax)
        console = I_Realloc(console, (consolestringsmax += CONSOLESTRINGSMAX) * sizeof(*console));

    M_StringCopy(console[numconsolestrings].string, buffer, sizeof(console[0].string));
    console[numconsolestrings].indent = 0;
    memset(console[numconsolestrings].wrap, 0, sizeof(console[0].wrap));
    console[numconsolestrings].wrapwidth = 0;
    console[numconsolestrings++].stringtype = cheatstring;
    inputhistory = -1;

    C_ScrollToNewOutput();

    consoleinput[0] = '\0';
    caretpos = 0;
    selectstart = 0;
    selectend = 0;
}

void C_IntegerCVAROutput(const char *cvar, const int value)
{
    char    *temp = commify(value);

    C_Input("%s %s", cvar, temp);
    free(temp);
}

void C_IntegerCVAROutputNoRepeat(const char *cvar, const int value)
{
    char    buffer[CONSOLETEXTMAXLENGTH];
    char    *temp = commify(value);

    M_snprintf(buffer, sizeof(buffer), "%s %s", cvar, temp);

    if (numconsolestrings && M_StringStartsWith(console[numconsolestrings - 1].string, cvar))
    {
        M_StringCopy(console[numconsolestrings - 1].string, buffer, sizeof(console[0].string));
        memset(console[numconsolestrings - 1].wrap, 0, sizeof(console[0].wrap));
        console[numconsolestrings - 1].wrapwidth = 0;

        C_InvalidateConsoleHistoryIndexFrom(numconsolestrings - 1);
    }
    else
        C_Input("%s", buffer);

    free(temp);
}

void C_PercentCVAROutput(const char *cvar, const int value)
{
    char    *temp = commify(value);

    C_Input("%s %s%%", cvar, temp);
    free(temp);
}

void C_StringCVAROutput(const char *cvar, const char *string)
{
    C_Input("%s %s", cvar, string);
}

void C_Output(const char *string, ...)
{
    va_list args;
    char    buffer[CONSOLETEXTMAXLENGTH];

    if (!*string || togglingvanilla)
        return;

    va_start(args, string);
    M_vsnprintf(buffer, CONSOLETEXTMAXLENGTH - 1, string, args);
    va_end(args);

    if (numconsolestrings >= (int)consolestringsmax)
        console = I_Realloc(console, (consolestringsmax += CONSOLESTRINGSMAX) * sizeof(*console));

    C_StoreConsoleString(console[numconsolestrings].string, buffer, sizeof(console[0].string));
    console[numconsolestrings].string[0] = toupper(console[numconsolestrings].string[0]);
    console[numconsolestrings].indent = 0;
    memset(console[numconsolestrings].wrap, 0, sizeof(console[0].wrap));
    console[numconsolestrings].wrapwidth = 0;
    console[numconsolestrings++].stringtype = outputstring;

    C_ScrollToNewOutput();
}

void C_TabbedOutput(const int tabs[MAXTABS], const char *string, ...)
{
    va_list args;
    char    buffer[CONSOLETEXTMAXLENGTH];

    va_start(args, string);
    M_vsnprintf(buffer, CONSOLETEXTMAXLENGTH - 1, string, args);
    va_end(args);

    if (numconsolestrings >= (int)consolestringsmax)
        console = I_Realloc(console, (consolestringsmax += CONSOLESTRINGSMAX) * sizeof(*console));

    C_StoreConsoleString(console[numconsolestrings].string, buffer, sizeof(console[0].string));
    console[numconsolestrings].stringtype = outputstring;
    memcpy(console[numconsolestrings].tabs, tabs, sizeof(console[0].tabs));
    console[numconsolestrings].indent = (tabs[2] ? tabs[2] : (tabs[1] ? tabs[1] : tabs[0])) - 10;
    console[numconsolestrings].wrapwidth = 0;
    memset(console[numconsolestrings++].wrap, 0, sizeof(console[0].wrap));

    C_ScrollToNewOutput();
}

void C_Header(const int tabs[MAXTABS], patch_t *header, const char *string)
{
    if (numconsolestrings >= (int)consolestringsmax)
        console = I_Realloc(console, (consolestringsmax += CONSOLESTRINGSMAX) * sizeof(*console));

    console[numconsolestrings].stringtype = headerstring;
    memcpy(console[numconsolestrings].tabs, tabs, sizeof(console[0].tabs));
    console[numconsolestrings].header = header;
    memset(console[numconsolestrings].wrap, 0, sizeof(console[0].wrap));
    console[numconsolestrings].wrapwidth = 0;
    C_StoreConsoleString(console[numconsolestrings++].string, string, sizeof(console[0].string));

    C_ScrollToNewOutput();
}

void C_Warning(const int warninglevel, const char *string, ...)
{
    va_list     args;
    char        buffer[CONSOLETEXTMAXLENGTH];
    const int   i = (numconsolestrings > 0 ? numconsolestrings - 1 : 0);

    va_start(args, string);
    M_vsnprintf(buffer, CONSOLETEXTMAXLENGTH - 1, string, args);
    va_end(args);

    if (numconsolestrings > 0 && console[i].stringtype == warningstring && M_StringCompare(console[i].string, buffer))
        console[i].count++;
    else
    {
        if (numconsolestrings >= (int)consolestringsmax)
            console = I_Realloc(console, (consolestringsmax += CONSOLESTRINGSMAX) * sizeof(*console));

        C_StoreConsoleString(console[numconsolestrings].string, buffer, sizeof(console[0].string));
        console[numconsolestrings].indent = WARNINGWIDTH + 2;
        memset(console[numconsolestrings].wrap, 0, sizeof(console[0].wrap));
        console[numconsolestrings].wrapwidth = 0;
        console[numconsolestrings].stringtype = warningstring;
        console[numconsolestrings].count = 1;
        console[numconsolestrings++].warninglevel = warninglevel;
    }

    C_ScrollToNewOutput();
}

static void C_AddPlayerMessage(char *buffer, const bool capitalize)
{
    const int   i = (numconsolestrings > 0 ? numconsolestrings - 1 : 0);

    if (numconsolestrings > 0 && console[i].stringtype == playermessagestring
        && M_StringCompare(console[i].string, buffer) && groupmessages)
    {
        C_CreateTimeStamp(i);
        console[i].count++;
    }
    else
    {
        if (numconsolestrings >= (int)consolestringsmax)
            console = I_Realloc(console, (consolestringsmax += CONSOLESTRINGSMAX) * sizeof(*console));

        M_StringReplaceAll(buffer, "\n", " ", false);

        if (IsEmptyConsoleMessage(buffer))
            return;

        C_StoreConsoleString(console[numconsolestrings].string, buffer, sizeof(console[0].string));
        console[numconsolestrings].stringtype = playermessagestring;
        C_CreateTimeStamp(numconsolestrings);

        if (capitalize)
            console[numconsolestrings].string[0] = toupper(console[numconsolestrings].string[0]);

        console[numconsolestrings].indent = 0;
        memset(console[numconsolestrings].wrap, 0, sizeof(console[0].wrap));
        console[numconsolestrings].wrapwidth = 0;
        console[numconsolestrings++].count = 1;
    }

    C_ScrollToNewOutput();
}

void C_PlayerMessage(const char *string, ...)
{
    va_list args;
    char    buffer[CONSOLETEXTMAXLENGTH];

    va_start(args, string);
    M_vsnprintf(buffer, CONSOLETEXTMAXLENGTH - 1, string, args);
    va_end(args);

    C_AddPlayerMessage(buffer, true);
}

void C_PlayerMessageAsIs(const char *string, ...)
{
    va_list args;
    char    buffer[CONSOLETEXTMAXLENGTH];

    va_start(args, string);
    M_vsnprintf(buffer, CONSOLETEXTMAXLENGTH - 1, string, args);
    va_end(args);

    C_AddPlayerMessage(buffer, false);
}

void C_PlayerWarning(const char *string, ...)
{
    va_list args;
    char    buffer[CONSOLETEXTMAXLENGTH];

    va_start(args, string);
    M_vsnprintf(buffer, CONSOLETEXTMAXLENGTH - 1, string, args);
    va_end(args);

    if (numconsolestrings >= (int)consolestringsmax)
        console = I_Realloc(console, (consolestringsmax += CONSOLESTRINGSMAX) * sizeof(*console));

    C_StoreConsoleString(console[numconsolestrings].string, buffer, sizeof(console[0].string));
    console[numconsolestrings].stringtype = playerwarningstring;
    C_CreateTimeStamp(numconsolestrings);
    console[numconsolestrings].string[0] = toupper(console[numconsolestrings].string[0]);
    console[numconsolestrings].indent = WARNINGWIDTH + 2;
    memset(console[numconsolestrings].wrap, 0, sizeof(console[0].wrap));
    console[numconsolestrings].wrapwidth = 0;
    console[numconsolestrings++].count = 1;

    C_ScrollToNewOutput();
}

char *C_GetPlayerName(void)
{
    return (isdefaultplayername() ? "you" : playername);
}

void C_ResetWrappedLines(void)
{
    C_InvalidateConsoleHistoryIndexFrom(0);

    for (int i = 0; i < numconsolestrings; i++)
    {
        memset(console[i].wrap, 0, sizeof(console[0].wrap));
        console[i].wrapwidth = 0;
    }
}

static void C_AddToUndoHistory(void)
{
    undohistory = I_Realloc(undohistory, (undolevels + 1) * sizeof(*undohistory));
    undohistory[undolevels].input = M_StringDuplicate(consoleinput);
    undohistory[undolevels].caretpos = caretpos;
    undohistory[undolevels].selectstart = selectstart;
    undohistory[undolevels].selectend = selectend;
    maxundolevels = ++undolevels;
}

void C_AddConsoleDivider(void)
{
    if (!numconsolestrings || console[numconsolestrings - 1].stringtype != dividerstring)
    {
        if (numconsolestrings >= (int)consolestringsmax)
            console = I_Realloc(console, (consolestringsmax += CONSOLESTRINGSMAX) * sizeof(*console));

        M_StringCopy(console[numconsolestrings].string, DIVIDERSTRING, sizeof(console[0].string));
        console[numconsolestrings++].stringtype = dividerstring;
    }
}

const kern_t altkern[] =
{
    { ' ',  ' ',  -1 }, { ' ',  'J',  -1 }, { ' ',  'T',  -1 }, { '!',  ' ',   2 },
    { '"',  '+',  -1 }, { '"',  ',',  -2 }, { '"',  '.',  -2 }, { '"',  '4',  -1 },
    { '"',  'a',  -1 }, { '"',  'c',  -1 }, { '"',  'd',  -1 }, { '"',  'e',  -1 },
    { '"',  'g',  -1 }, { '"',  'J',  -2 }, { '"',  'j',  -2 }, { '"',  'o',  -1 },
    { '"',  'q',  -1 }, { '"',  's',  -1 }, { '(',  '(',  -1 }, { '(',  '-',  -1 },
    { '(',  '4',  -1 }, { '(',  't',  -1 }, { ')',  ')',  -1 }, { '+',  'j',  -2 },
    { ',',  '-',  -1 }, { ',',  '4',  -1 }, { ',',  '7',  -1 }, { '.',  '"',  -1 },
    { '.',  '4',  -1 }, { '.',  '7',  -1 }, { '.',  '\\', -1 }, { '/',  '/',  -2 },
    { '/',  '4',  -1 }, { '/',  'a',  -1 }, { '/',  'c',  -1 }, { '/',  'd',  -1 },
    { '/',  'e',  -1 }, { '/',  'g',  -1 }, { '/',  'q',  -1 }, { '/',  's',  -1 },
    { '0',  ',',  -1 }, { '0',  '4',  -1 }, { '0',  ';',  -1 }, { '0',  'j',  -2 },
    { '1',  '"',  -1 }, { '1',  ',',  -1 }, { '1',  '\'', -1 }, { '1',  '\\', -1 },
    { '1',  'j',  -2 }, { '2',  ',',  -1 }, { '2',  '4',  -1 }, { '2',  'j',  -2 },
    { '3',  ',',  -1 }, { '3',  '4',  -1 }, { '3',  ';',  -1 }, { '3',  'j',  -2 },
    { '4',  '"',  -1 }, { '4',  ')',  -1 }, { '4',  ',',  -1 }, { '4',  '4',  -1 },
    { '4',  '7',  -1 }, { '4',  '\'', -1 }, { '4',  '\\', -1 }, { '4',  'j',  -2 },
    { '5',  ',',  -1 }, { '5',  '4',  -1 }, { '5',  ';',  -1 }, { '5',  'j',  -2 },
    { '6',  ',',  -1 }, { '6',  '4',  -1 }, { '6',  'j',  -2 }, { '7',  ',',  -2 },
    { '7',  '.',  -1 }, { '7',  '4',  -1 }, { '7',  ';',  -1 }, { '7',  'j',  -2 },
    { '8',  ',',  -1 }, { '8',  '4',  -1 }, { '8',  ';',  -1 }, { '8',  'j',  -2 },
    { '9',  ',',  -1 }, { '9',  '4',  -1 }, { '9',  ';',  -1 }, { '9',  'j',  -2 },
    { '?',  ' ',   2 }, { '\'', 'a',  -1 }, { '\'', 'c',  -1 }, { '\'', 'd',  -1 },
    { '\'', 'e',  -1 }, { '\'', 'g',  -1 }, { '\'', 'J',  -2 }, { '\'', 'j',  -2 },
    { '\'', 'o',  -1 }, { '\'', 's',  -1 }, { '\'', 't',  -1 }, { '\\', '\\', -2 },
    { '\\', 'T',  -1 }, { '\\', 't',  -1 }, { '\\', 'V',  -1 }, { '\\', 'v',  -1 },
    { '\t', '-',   1 }, { '\t', '4',  -1 }, { '_',  'f',  -1 }, { '_',  'T',  -1 },
    { '_',  't',  -1 }, { '_',  'V',  -1 }, { '_',  'v',  -1 }, { 'A',  'j',  -1 },
    { 'a',  '"',  -1 }, { 'a',  '\\', -1 }, { 'a',  'j',  -2 }, { 'B',  'j',  -1 },
    { 'b',  '"',  -1 }, { 'b',  ',',  -1 }, { 'b',  ';',  -1 }, { 'b',  '\\', -1 },
    { 'b',  'j',  -2 }, { 'C',  'j',  -1 }, { 'c',  '"',  -1 }, { 'c',  ',',  -1 },
    { 'c',  ';',  -1 }, { 'c',  '\\', -1 }, { 'c',  'j',  -2 }, { 'D',  'j',  -1 },
    { 'd',  'j',  -2 }, { 'E',  'j',  -1 }, { 'e',  '"',  -1 }, { 'e',  ')',  -1 },
    { 'e',  ',',  -1 }, { 'e',  ';',  -1 }, { 'e',  '\\', -1 }, { 'e',  '_',  -1 },
    { 'e',  'j',  -2 }, { 'F',  ' ',  -1 }, { 'f',  ' ',  -1 }, { 'F',  ',',  -1 },
    { 'f',  ',',  -1 }, { 'F',  '.',  -1 }, { 'f',  '.',  -1 }, { 'F',  ';',  -1 },
    { 'f',  ';',  -1 }, { 'f',  '_',  -1 }, { 'F',  '_',  -2 }, { 'F',  'a',  -1 },
    { 'f',  'a',  -1 }, { 'F',  'e',  -1 }, { 'f',  'f',  -1 }, { 'F',  'J',  -1 },
    { 'f',  'j',  -2 }, { 'F',  'o',  -1 }, { 'f',  't',  -1 }, { 'H',  'j',  -1 },
    { 'h',  '\\', -1 }, { 'h',  'j',  -2 }, { 'I',  'j',  -1 }, { 'i',  'j',  -2 },
    { 'K',  'j',  -1 }, { 'k',  'j',  -2 }, { 'L',  ' ',  -1 }, { 'L',  '"',  -1 },
    { 'L',  '-',  -1 }, { 'L',  '\'', -1 }, { 'L',  '\\', -1 }, { 'L',  'j',  -1 },
    { 'l',  'j',  -2 }, { 'L',  'Y',  -1 }, { 'M',  'j',  -1 }, { 'm',  '"',  -1 },
    { 'm',  '\\', -1 }, { 'm',  'j',  -2 }, { 'N',  'j',  -1 }, { 'n',  '"',  -1 },
    { 'n',  '\'', -1 }, { 'n',  '\\', -1 }, { 'n',  'j',  -2 }, { 'O',  'j',  -1 },
    { 'o',  '"',  -1 }, { 'o',  ',',  -1 }, { 'o',  ';',  -1 }, { 'o',  '\\', -1 },
    { 'o',  'j',  -2 }, { 'p',  '"',  -1 }, { 'P',  ',',  -1 }, { 'p',  ',',  -1 },
    { 'P',  '.',  -1 }, { 'P',  ';',  -1 }, { 'p',  ';',  -1 }, { 'p',  '\\', -1 },
    { 'P',  '_',  -1 }, { 'P',  'J',  -1 }, { 'P',  'j',  -1 }, { 'p',  'j',  -2 },
    { 'R',  'j',  -1 }, { 'r',  ' ',  -1 }, { 'r',  '"',  -1 }, { 'r',  ')',  -1 },
    { 'r',  ',',  -2 }, { 'r',  '.',  -2 }, { 'r',  '/',  -1 }, { 'r',  ';',  -1 },
    { 'r',  '\\', -1 }, { 'r',  '_',  -1 }, { 'r',  'a',  -1 }, { 'r',  'j',  -2 },
    { 'S',  'j',  -1 }, { 's',  ',',  -1 }, { 's',  ';',  -1 }, { 's',  'j',  -2 },
    { 'T',  ' ',  -1 }, { 'T',  ',',  -1 }, { 'T',  '.',  -1 }, { 'T',  ';',  -1 },
    { 'T',  'a',  -1 }, { 'T',  'e',  -1 }, { 'T',  'j',  -1 }, { 't',  'j',  -2 },
    { 'T',  'o',  -1 }, { 't',  't',  -1 }, { 'U',  'j',  -1 }, { 'u',  'j',  -2 },
    { 'V',  ',',  -1 }, { 'v',  ',',  -1 }, { 'V',  '.',  -1 }, { 'v',  '4',  -1 },
    { 'V',  ';',  -1 }, { 'v',  ';',  -1 }, { 'v',  '_',  -1 }, { 'V',  'a',  -1 },
    { 'V',  'j',  -1 }, { 'v',  'a',  -1 }, { 'v',  'j',  -2 }, { 'W',  'j',  -1 },
    { 'w',  'j',  -2 }, { 'X',  'j',  -1 }, { 'x',  '7',  -1 }, { 'x',  'j',  -2 },
    { 'Y',  ',',  -1 }, { 'Y',  '.',  -1 }, { 'Y',  ';',  -1 }, { 'Z',  'j',  -1 },
    { 'z',  'j',  -2 }, { '\0', '\0',  0 }
};

static bool IsQuoteFormattingChar(const char c)
{
    return (c == BOLDONCHAR || c == BOLDOFFCHAR || c == ITALICSONCHAR || c == ITALICSOFFCHAR
        || c == MONOSPACEDONCHAR || c == MONOSPACEDOFFCHAR);
}

static bool IsQuoteApostrophe(const char *text, const int len, const int i)
{
    return (text[i] == '\'' && i > 0 && i + 1 < len
        && isalnum((unsigned char)text[i - 1]) && isalnum((unsigned char)text[i + 1]));
}

static bool QuoteEnclosesCommand(const char *text, const int len, const int first, const int last)
{
    int start = first + 1;
    int end;
    int suffix = last + 1;
    int prefix = first - 1;

    while (suffix < len && (isspace((unsigned char)text[suffix]) || IsQuoteFormattingChar(text[suffix])))
        suffix++;

    if (suffix != len)
        return false;

    while (prefix >= 0 && (text[prefix] == ' ' || IsQuoteFormattingChar(text[prefix])))
        prefix--;

    end = prefix + 1;

    while (prefix >= 0 && (isalnum((unsigned char)text[prefix]) || text[prefix] == '_'))
        prefix--;

    for (int j = 0; *consolecmds[j].name && end > prefix + 1; j++)
        if (strlen(consolecmds[j].name) == end - prefix - 1
            && !strncasecmp(text + prefix + 1, consolecmds[j].name, end - prefix - 1)
            && !M_StringCompare(consolecmds[j].name, "bind") && !M_StringCompare(consolecmds[j].name, "alias"))
            return false;

    while (start < last && (isspace((unsigned char)text[start]) || IsQuoteFormattingChar(text[start])))
        start++;

    end = start;

    while (end < last && !isspace((unsigned char)text[end]) && !IsQuoteFormattingChar(text[end])
        && text[end] != ';')
        end++;

    if (end == start)
        return false;

    for (int j = 0; *consolecmds[j].name; j++)
    {
        const char *names[] = { consolecmds[j].name, consolecmds[j].altspelling, consolecmds[j].alternate };

        for (int k = 0; k < 3; k++)
            if (names[k] && strlen(names[k]) == end - start && !strncasecmp(text + start, names[k], end - start))
                return true;
    }

    return false;
}

int C_GetQuotePairing(const char *text, const int len, const int i)
{
    const char  quote = text[i];
    int         first = -1;
    int         last = -1;
    int         count = 0;
    int         ordinal = 0;
    int         start = i;
    int         end = i + 1;

    if (IsQuoteApostrophe(text, len, i))
        return 0;

    while (start > 0 && text[start - 1] != '\t' && text[start - 1] != '\n')
        start--;

    while (end < len && text[end] != '\t' && text[end] != '\n')
        end++;

    for (int j = start; j < end; j++)
        if (text[j] == quote && !IsQuoteApostrophe(text, len, j))
        {
            if (first < 0)
                first = j;

            last = j;
            count++;

            if (j == i)
                ordinal = count;
        }

    if (count < 2 || (count & 1))
        return -1;

    if (i == first)
    {
        int j = i - 1;

        while (j >= 0 && IsQuoteFormattingChar(text[j]))
            j--;

        return (j >= 0 && isalnum((unsigned char)text[j]) ? -1 : 1);
    }
    else if (i == last)
    {
        int j = last + 1;

        while (j < len && IsQuoteFormattingChar(text[j]))
            j++;

        return (j < len && isalnum((unsigned char)text[j]) ? -1 : 0);
    }

    if (QuoteEnclosesCommand(text, end, first, last))
        ordinal--;

    return (ordinal & 1);
}

int C_TextWidth(const char *text, const int tabs[MAXTABS], const bool formatting, const bool kerning)
{
    bool            italics = false;
    bool            monospaced = false;
    const int       len = (int)strlen(text);
    int             tab = -1;
    unsigned char   prevletter3 = '\0';
    unsigned char   prevletter2 = '\0';
    unsigned char   prevletter = '\0';
    bool            prevleftdquote = false;
    bool            prevleftsquote = false;
    int             width = 0;

    for (int i = 0; i < len; i++)
    {
        const unsigned char letter = text[i];
        const unsigned char nextletter = text[i + 1];

        if (letter == ITALICSONCHAR)
            italics = true;
        else if (letter == ITALICSOFFCHAR)
            italics = false;
        else if (letter == MONOSPACEDONCHAR)
            monospaced = true;
        else if (letter == MONOSPACEDOFFCHAR)
            monospaced = false;
        else if (letter == ' ' && formatting)
            width += (monospaced ? zerowidth : spacewidth);
        else if (letter == '\t')
        {
            if (tabs && tab + 1 < MAXTABS && tabs[tab + 1])
                width = (width > tabs[++tab] - 10 ? width + spacewidth : tabs[tab] - 10);
            else
                width += spacewidth;
        }
        else if (letter == '(' && i < len - 3 && tolower(text[i + 1]) == 't'
            && tolower(text[i + 2]) == 'm' && text[i + 3] == ')' && formatting)
        {
            width += LITTLESHORT(trademark->width);
            i += 3;
        }
        else if (letter == '(' && i < len - 3 && tolower(text[i + 1]) == 'a'
            && tolower(text[i + 2]) == 'm' && text[i + 3] == ')' && formatting)
        {
            width += ampmwidth;
            i += 3;
        }
        else if (letter == '(' && i < len - 3 && tolower(text[i + 1]) == 'p'
            && tolower(text[i + 2]) == 'm' && text[i + 3] == ')' && formatting)
        {
            width += ampmwidth;
            i += 3;
        }
        else if (letter == '(' && i < len - 2 && tolower(text[i + 1]) == 'c' && text[i + 2] == ')' && formatting)
        {
            width += LITTLESHORT(copyright->width);
            i += 2;
        }
        else if (letter == '(' && i < len - 2 && tolower(text[i + 1]) == 'r' && text[i + 2] == ')' && formatting)
        {
            width += LITTLESHORT(regomark->width);
            i += 2;
        }
        else if (letter == 'x' && isdigit(prevletter) && (i == len - 1 || isdigit(nextletter)))
            width += LITTLESHORT(multiply->width);
        else if (letter == '-' && (prevletter == ' ' || (prevletter == BOLDONCHAR && prevletter2 == ' '))
            && !isdigit(nextletter))
            width += LITTLESHORT(endash->width);
        else if (letter == '\n')
            break;
        else if (letter != BOLDONCHAR && letter != BOLDOFFCHAR)
        {
            int         adjust = 0;
            const int   c = letter - CONSOLEFONTSTART;
            patch_t     *patch = (c >= 0 && c < CONSOLEFONTSIZE ? consolefont[c] : unknownchar);

            if (letter == '\'')
            {
                const int   pairing = C_GetQuotePairing(text, len, i);
                bool        left = (prevletter == '\'' ? (prevleftsquote && nextletter != '\0' && nextletter != ' ') :
                                (prevletter == '\0' || (prevletter == ' ' && prevletter2 != '\'')
                                || prevletter == '\t' || prevletter == '(' || prevletter == '['
                                || prevletter == '{' || prevletter == '<' || prevletter == '"'
                                || ((prevletter == BOLDONCHAR || prevletter == ITALICSONCHAR)
                                    && prevletter2 != '.' && nextletter != '.')));

                if (pairing != -1)
                    left = (pairing == 1);

                prevleftsquote = left;

                if (left)
                {
                    patch = lsquote;

                    if (prevletter == '\0' && formatting)
                        adjust--;
                }
                else if (prevletter == 'I' && italics)
                    adjust++;
            }
            else if (letter == '"')
            {
                const int   pairing = C_GetQuotePairing(text, len, i);
                bool        left = (prevletter == '"' ? (prevleftdquote && nextletter != '\0' && nextletter != ' ') :
                                (prevletter == '\0' || (prevletter == ' ' && prevletter2 != '"')
                                || prevletter == '\t' || prevletter == '(' || prevletter == '['
                                || prevletter == '{' || prevletter == '<' || prevletter == '\''
                                || ((prevletter == BOLDONCHAR || prevletter == ITALICSONCHAR)
                                    && prevletter2 != '.' && nextletter != '.')));

                if (pairing != -1)
                    left = (pairing == 1);

                prevleftdquote = left;

                if (left)
                {
                    patch = ldquote;

                    if (prevletter == '\0' && formatting)
                        adjust--;
                }
            }

            if (kerning && !monospaced)
            {
                for (int j = 0; altkern[j].char1; j++)
                    if (prevletter == altkern[j].char1 && letter == altkern[j].char2)
                    {
                        adjust += altkern[j].adjust;
                        break;
                    }

                if (italics)
                {
                    if (letter == '-')
                        adjust++;
                    else if (letter == '\'' && prevletter != 'M')
                        adjust--;
                    else if (letter == 'v' && prevletter == '-')
                        adjust--;

                    if (prevletter == '/')
                        adjust--;
                    else if (prevletter == '\'')
                        adjust++;

                    if (letter == 'T' && prevletter == ITALICSONCHAR && prevletter2 == ' ')
                        adjust--;

                    if (prevletter == ITALICSONCHAR && prevletter2 == '\t')
                        adjust--;
                }
                else if ((letter == '-' || letter == '|' || letter == '[' || letter == ']' || letter == 215)
                    && prevletter == ITALICSOFFCHAR)
                    adjust++;
                else if (letter == '(' && prevletter == ' ')
                {
                    if (prevletter2 == '.' || ((prevletter2 == '"' || prevletter2 == '\'') && prevletter3 == '.'))
                        adjust--;
                    else if (prevletter2 == '!' || prevletter2 == '?'
                        || ((prevletter2 == '"' || prevletter2 == '\'') && (prevletter3 == '!' || prevletter3 == '?')))
                        adjust -= 2;
                }
                else if (prevletter == BOLDONCHAR
                    && (prevletter2 == '\t' || (prevletter2 == BOLDONCHAR && prevletter3 == '\t')))
                {
                    if (letter == '"' || letter == '\'' || letter == '(' || letter == '4')
                        adjust--;
                }
                else if (prevletter == BOLDOFFCHAR)
                {
                    if ((letter == ' ' || letter == ')' || letter == '.') && prevletter2 == 'r')
                        adjust--;
                    else if (letter == 'f' && prevletter2 == '[')
                        adjust--;
                    else if (letter == ',' && (prevletter2 == '"' || prevletter2 == '\'' || prevletter2 == 'r'))
                        adjust -= 2;
                    else if (letter == ',' && (prevletter2 == 'e' || prevletter2 == 'f'))
                        adjust--;
                    else if (letter == '.' && (prevletter2 == '"' || prevletter2 == 176))
                        adjust--;
                }
            }

            width += adjust;
            width += (monospaced && LITTLESHORT(patch->width) < zerowidth ? zerowidth : LITTLESHORT(patch->width));
        }

        prevletter3 = prevletter2;
        prevletter2 = prevletter;
        prevletter = letter;
    }

    return width;
}

static int C_OverlayWidth(const char *text, const bool monospaced)
{
    const int   len = (int)strlen(text);
    int         width = 0;

    for (int i = 0; i < len; i++)
    {
        const unsigned char letter = text[i];
        const int           glyph = letter - CONSOLEFONTSTART;

        if (letter == ' ')
            width += spacewidth;
        else if (glyph >= 0 && glyph < CONSOLEFONTSIZE)
            width += (monospaced && isdigit(letter) ? zerowidth : LITTLESHORT(consolefont[glyph]->width) - (letter == ','));
    }

    return width;
}

static bool C_IsVisibleConsoleString(const int index)
{
    const stringtype_t  stringtype = console[index].stringtype;

    if ((stringtype == obituarystring || stringtype == playerobituarystring) && obituaries)
        C_BuildObituaryString(index);

    if (stringtype != dividerstring && stringtype != headerstring
        && IsEmptyConsoleMessage(console[index].string))
        return false;

    return ((stringtype != warningstring || con_warninglevel >= console[index].warninglevel || devparm)
        && ((stringtype != obituarystring && stringtype != playerobituarystring) || obituaries));
}

static int C_GetWrapWidth(const int index, const int wrap)
{
    const stringtype_t  stringtype = console[index].stringtype;

    return (((wrap || stringtype == warningstring || stringtype == playerwarningstring
        || stringtype == playerobituarystring) ? MAX(0, CONSOLETEXTPIXELWIDTH - console[index].indent) :
        CONSOLETEXTPIXELWIDTH));
}

static int C_SkipWrapFormatting(const char *text, int pos)
{
    while (text[pos] >= BOLDONCHAR && text[pos] <= MONOSPACEDOFFCHAR)
        pos++;

    return pos;
}

static void C_GetWrapPositions(const int index, int wrappositions[CONSOLEWRAPS])
{
    const int   len = (int)strlen(console[index].string);
    const int   stringtype = console[index].stringtype;
    const int   *tabs = (!console[index].indent || stringtype == warningstring || stringtype == playerwarningstring
                    || stringtype == playerobituarystring ? NULL : console[index].tabs);

    memset(wrappositions, 0, sizeof(console[index].wrap));

    if (!len)
        return;

    if (console[index].wrapwidth == CONSOLETEXTPIXELWIDTH)
    {
        memcpy(wrappositions, console[index].wrap, sizeof(console[index].wrap));
        return;
    }

    for (int wrap = 0, start = 0; wrap < arrlen(console[index].wrap) && start < len; wrap++)
    {
        for (int i = len; i > start; i--)
        {
            const unsigned char breakchar = console[index].string[i];
            int                 width;

            if (!isbreak(breakchar))
                continue;

            if (i > 0 && console[index].string[i - 1] == ':' && (breakchar == '/' || breakchar == '\\'))
                continue;

            if (i > 1 && console[index].string[i - 1] == '/' && console[index].string[i - 2] == ':' && breakchar == '/')
                continue;

            if (breakchar == '/' || breakchar == '\\')
            {
                const char  next = console[index].string[C_SkipWrapFormatting(console[index].string, i + 1)];

                if (next == '.' || (breakchar == '\\' && next == ','))
                    continue;
            }

            console[index].string[i] = '\0';
            width = C_TextWidth(&console[index].string[start], (wrap ? NULL : tabs), true, true);
            console[index].string[i] = breakchar;

            if (width <= C_GetWrapWidth(index, wrap) + 10)
            {
                wrappositions[wrap] = i + (breakchar == '-' || breakchar == '/' || breakchar == '\\');

                while (wrappositions[wrap] < len && isspace((unsigned char)console[index].string[wrappositions[wrap]]))
                    wrappositions[wrap]++;

                start = wrappositions[wrap];
                break;
            }
        }

        if (!wrappositions[wrap] && start < len)
        {
            for (int i = start + 1; i < len; i++)
            {
                const char  prev = console[index].string[i];
                int         width;

                if (console[index].string[i - 1] == '\\')
                {
                    const int   next = C_SkipWrapFormatting(console[index].string, i);

                    if (console[index].string[next] == ',')
                    {
                        i = next;
                        continue;
                    }
                }

                console[index].string[i] = '\0';
                width = C_TextWidth(&console[index].string[start], (wrap ? NULL : tabs), true, true);
                console[index].string[i] = prev;

                if (width > C_GetWrapWidth(index, wrap))
                    break;

                wrappositions[wrap] = i;
            }

            if (wrappositions[wrap])
                start = wrappositions[wrap];
        }

        if (!wrappositions[wrap])
            break;
    }

    memcpy(console[index].wrap, wrappositions, sizeof(console[index].wrap));
    console[index].wrapwidth = CONSOLETEXTPIXELWIDTH;
}

static int C_GetConsoleDisplayRows(const int index)
{
    const int   len = (int)strlen(console[index].string);
    int         wraps[CONSOLEWRAPS];

    if (!len || IsEmptyConsoleMessage(console[index].string))
        return 0;

    C_GetWrapPositions(index, wraps);

    for (int i = 1, prev = 0; i <= arrlen(wraps); i++)
        if (wraps[i - 1] <= prev || wraps[i - 1] >= len)
            return i;
        else
            prev = wraps[i - 1];

    return (arrlen(wraps) + 1);
}

static int C_FindHistoryEntryForRow(const int row)
{
    int low = 0;
    int high = historyindexcount;

    while (low < high)
    {
        const int   middle = low + (high - low) / 2;
        const int   endrow = historyrowstarts[middle] + historyentryrows[middle];

        if (endrow <= row)
            low = middle + 1;
        else
            high = middle;
    }

    return low;
}

static int C_GetVisibleRowForHistoryPosition(const int arrayindex, const int offset)
{
    C_EnsureHistoryIndex();

    if (offset < 0)
        return -1;

    if (arrayindex >= 0 && arrayindex < historyindexcount && historyentryvisible[arrayindex])
        return (historyentryrows[arrayindex] > 0 ?
            historyrowstarts[arrayindex] + MIN(offset, historyentryrows[arrayindex] - 1) :
            historyrowstarts[arrayindex] - 1);

    return 0;
}

static void C_GetHistoryPositionForVisibleRow(int row, int *arrayindex, int *offset)
{
    int index;

    C_EnsureHistoryIndex();

    if ((row = MAX(-1, MIN(row, MAX(0, numvisibleconsolerows - 1)))) < 0)
    {
        if (historyfirstvisible < historyindexcount)
        {
            *arrayindex = historyfirstvisible;
            *offset = -1;
        }
        else
        {
            *arrayindex = 0;
            *offset = 0;
        }

        return;
    }

    if ((index = C_FindHistoryEntryForRow(row)) < historyindexcount)
    {
        *arrayindex = index;
        *offset = row - historyrowstarts[index];
    }
    else
    {
        *arrayindex = 1;
        *offset = 0;
    }
}

static int C_GetTopRowForDisplay(void)
{
    return MAX(0, numvisibleconsolerows - CONSOLELINES);
}

static int C_GetCurrentTopRow(void)
{
    return (outputhistory == -1 ? C_GetTopRowForDisplay() :
        C_GetVisibleRowForHistoryPosition(outputhistory, outputhistoryoffset));
}

static int C_GetScrollbarPixels(void)
{
    const int   range = SCREENHEIGHT / 2 - 4;

    return (13 * CONSOLELINEHEIGHT + 14 * CONSOLELINEHEIGHT
        * BETWEEN(0, consoleheight - CONSOLEHALFHEIGHT, range) / range);
}

static int C_GetScrollbarRows(void)
{
    static bool fromhalf;
    const int   halfheight = CONSOLEHALFHEIGHT;

    if (!consolefullscreen)
        fromhalf = (consoleheight >= halfheight);
    else if (consoleheight < halfheight)
        fromhalf = false;

    if (consolefullscreen && !fromhalf && !consoleshrinktohalf)
        return 27;

    return (13 + 14 * BETWEEN(0, consoleheight - halfheight, SCREENHEIGHT / 2 - 4) / (SCREENHEIGHT / 2 - 4));
}

static bool C_CanScrollOutput(void)
{
    return (numvisibleconsolerows >= C_GetScrollbarRows() - 1);
}

static void C_ScrollToTop(void)
{
    autoscrolling = false;
    C_GetHistoryPositionForVisibleRow(-1, &outputhistory, &outputhistoryoffset);
    scrolloffset = 0;
}

static void C_SetTopRow(const int row)
{
    autoscrolling = false;

    if (row > C_GetTopRowForDisplay())
        C_ScrollToBottom();
    else if (row < -1)
        C_ScrollToTop();
    else
        C_GetHistoryPositionForVisibleRow(row, &outputhistory, &outputhistoryoffset);
}

static void C_ScrollUpFromBottom(void)
{
    C_SetTopRow(C_GetTopRowForDisplay() - 1);
}

static void C_UpdateScrollOffset(const int oldtoprow)
{
    const int   newtoprow = C_GetCurrentTopRow();

    if (newtoprow < oldtoprow)
        scrolloffset = MAX(scrolloffset - CONSOLELINEHEIGHT, -CONSOLELINEHEIGHT);
    else if (newtoprow > oldtoprow)
        scrolloffset = MIN(scrolloffset + CONSOLELINEHEIGHT, CONSOLELINEHEIGHT);
}

static void C_ScrollOutputUp(void)
{
    const int   oldtoprow = C_GetCurrentTopRow();

    if (outputhistory == -1)
        C_ScrollUpFromBottom();
    else
        C_SetTopRow(oldtoprow - 1);

    C_UpdateScrollOffset(oldtoprow);
}

static void C_ScrollOutputDown(void)
{
    int oldtoprow;

    if (outputhistory == -1)
        return;

    oldtoprow = C_GetCurrentTopRow();
    C_SetTopRow(oldtoprow + 1);

    C_UpdateScrollOffset(oldtoprow);
}

static void C_ScrollOutput(const int scrolllines)
{
    if (!scrolllines)
        return;

    if (smoothtransitions && consoleactive && !dragconsolescrollbaractive)
    {
        const int   maxpos = (C_GetTopRowForDisplay() + 1) * CONSOLELINEHEIGHT;
        int         base;

        if (autoscrolling && autoscrolltargeted)
            base = autoscrolltargetpos;
        else
        {
            const int   pos = BETWEEN(0, (autoscrolling ? autoscrollpos :
                                (C_GetCurrentTopRow() + 1) * CONSOLELINEHEIGHT - scrolloffset), maxpos);

            base = (scrolllines < 0 ? pos / CONSOLELINEHEIGHT : (pos + CONSOLELINEHEIGHT - 1) / CONSOLELINEHEIGHT)
                * CONSOLELINEHEIGHT;

            if (!autoscrolling)
            {
                autoscrollpos = pos;
                autoscrolltime = I_GetTimeMS();
            }
        }

        autoscrolltargetpos = BETWEEN(0, base + scrolllines * CONSOLELINEHEIGHT, maxpos);
        autoscrolltargeted = true;
        autoscrolltotop = false;
        autoscrolling = true;
    }
    else if (scrolllines < 0)
    {
        for (int i = 0; i < -scrolllines && !topofconsole; i++)
            C_ScrollOutputUp();
    }
    else
    {
        for (int i = 0; i < scrolllines; i++)
            C_ScrollOutputDown();
    }
}

static void C_DrawScrollbar(const bool topanchored)
{
    const int   totalrows = MAX(1, numvisibleconsolerows + (numvisibleconsolerows > 0));
    const int   scrollbarpixels = C_GetScrollbarPixels();
    const int   totalpixels = totalrows * CONSOLELINEHEIGHT;
    const int   visiblepixels = MIN(scrollbarpixels, totalpixels);
    const int   scrollrange = MAX(0, totalrows - MIN(C_GetScrollbarRows(), totalrows));
    const int   scrollbarheight = MAX(0, consoleheight - 22 - CONSOLEOUTPUTGAP);
    const int   faceheight = MAX(CONSOLESCROLLBARMINHEIGHT, scrollbarheight * visiblepixels / totalpixels);
    const int   facetravel = MAX(0, scrollbarheight - faceheight);

    scrollbartrackheight = scrollbarheight;
    scrollbarfaceheight = faceheight;

    if (dragconsolescrollbaractive && scrollrange > 0)
    {
        const int64_t   dragmaxposition = (int64_t)scrollrange * CONSOLELINEHEIGHT;

        scrollbarfacestart = (int)(facetravel * dragconsolescrolltargetposition / dragmaxposition);
    }
    else
    {
        const int   maxposition = totalpixels - visiblepixels;
        const int   position = (outputhistory == -1 ? maxposition : MAX(0, (C_GetCurrentTopRow()
                        + (numvisibleconsolerows > 0)) * CONSOLELINEHEIGHT - scrolloffset
                        + (topanchored ? 0 : CONSOLELINES * CONSOLELINEHEIGHT - scrollbarpixels)));

        scrollbarfacestart = (maxposition > 0 ? (int)((int64_t)facetravel
            * BETWEEN(0, position, maxposition) / maxposition) : 0);
    }

    scrollbarfaceend = MIN(scrollbarfacestart + faceheight, scrollbarheight);

    if (visiblepixels == totalpixels || scrollbarheight <= 0)
        scrollbardrawn = false;
    else
    {
        const int   gripstart = (scrollbarfaceend - faceheight + faceheight / 2 - 2) * SCREENWIDTH;
        const int   gripmin = MAX(0, scrollbarfacestart * SCREENWIDTH);
        const int   gripend = gripstart + 6 * SCREENWIDTH;
        const int   trackend = scrollbarheight * SCREENWIDTH;
        const int   faceend = scrollbarfaceend * SCREENWIDTH;
        byte        *dot;

        // init scrollbar grip
        for (int y = gripstart; y < gripend; y += 2 * SCREENWIDTH)
            if (y >= gripmin)
                for (int x = CONSOLESCROLLBARX + 1; x < CONSOLESCROLLBARRIGHT - 1; x++)
                    tempscreen[y + x] = screens[0][y + x];

        // draw scrollbar track
        for (int y = 0; y <= trackend; y += SCREENWIDTH)
            for (int x = CONSOLESCROLLBARX - 1; x <= CONSOLESCROLLBARRIGHT; x++)
            {
                dot = *screens + y + x;

                if (y == trackend && (x == CONSOLESCROLLBARX - 1 || x == CONSOLESCROLLBARRIGHT))
                    continue;

                *dot = tinttab30[*dot + consolescrollbartrackcolor];
            }

        // draw scrollbar track highlight
        for (int y = 0; y < trackend; y += SCREENWIDTH)
            {
                dot = *screens + y + CONSOLESCROLLBARRIGHT;
                *dot = white5[*dot];
            }

        for (int x = CONSOLESCROLLBARX + 3; x <= CONSOLESCROLLBARRIGHT - 1; x++)
        {
            dot = *screens + trackend + x;
            *dot = white5[*dot];
        }

        // draw scrollbar track lowlight
        for (int y = 0; y < trackend; y += SCREENWIDTH)
        {
            dot = *screens + y + CONSOLESCROLLBARX - 1;
            *dot = black10[*dot];
        }

        // draw scrollbar face
        for (int y = gripmin; y < faceend; y += SCREENWIDTH)
            for (int x = CONSOLESCROLLBARX; x < CONSOLESCROLLBARRIGHT; x++)
            {
                if ((y == scrollbarfacestart * SCREENWIDTH && scrollbarfacestart > 0 || y == faceend - SCREENWIDTH)
                    && (x == CONSOLESCROLLBARX || x == CONSOLESCROLLBARRIGHT - 1))
                    continue;

                dot = *screens + y + x;
                *dot = tinttab40[*dot + consolescrollbarfacecolor];
            }

        // draw scrollbar grip
        for (int y = gripstart; y < gripend; y += 2 * SCREENWIDTH)
            if (y >= gripmin)
                for (int x = CONSOLESCROLLBARX + 1; x < CONSOLESCROLLBARRIGHT - 1; x++)
                    screens[0][y + x] = tempscreen[y + x];

        // draw scrollbar face highlight
        for (int y = scrollbarfacestart + 1; y < scrollbarfaceend - 1; y++)
        {
            dot = *screens + y * SCREENWIDTH + CONSOLESCROLLBARX;
            *dot = white5[*dot];
        }

        if (scrollbarfacestart > 0)
            for (int x = CONSOLESCROLLBARX + 1; x < CONSOLESCROLLBARRIGHT - 3; x++)
            {
                dot = *screens + scrollbarfacestart * SCREENWIDTH + x;
                *dot = white5[*dot];
            }

        // draw scrollbar face lowlight
        for (int y = scrollbarfacestart + 1; y < scrollbarfaceend - 1; y++)
        {
            dot = *screens + y * SCREENWIDTH + CONSOLESCROLLBARRIGHT - 1;
            *dot = black10[*dot];
        }

        for (int x = CONSOLESCROLLBARX + 3; x < CONSOLESCROLLBARRIGHT - 1; x++)
        {
            dot = *screens + (scrollbarfaceend - 1) * SCREENWIDTH + x;
            *dot = black10[*dot];
        }

        scrollbardrawn = true;
    }
}

void C_ClearConsole(void)
{
    C_InvalidateConsoleHistoryIndexFrom(0);

    numconsolestrings = 0;
    consolestringsmax = CONSOLESTRINGSMAX;
    console = I_Realloc(console, consolestringsmax * sizeof(*console));
    memset(console, 0, consolestringsmax * sizeof(*console));
    console[numconsolestrings].string[0] = '\0';
    console[numconsolestrings].indent = 0;
    memset(console[numconsolestrings].wrap, 0, sizeof(console[0].wrap));
    console[numconsolestrings].wrapwidth = 0;
    console[numconsolestrings++].stringtype = outputstring;
}

static void C_InitEdgeColors(void)
{
    if (chex)
    {
        consoleedgecolor1 = nearestcolors[CONSOLEEDGECOLORCHEX1] << 8;
        consoleedgecolor2 = nearestcolors[CONSOLEEDGECOLORCHEX2] << 8;
        return;
    }

    consoleedgecolor1 = FindBrightDominantColor(W_CacheLumpName("STTNUM0"));

    if (W_GetNumLumps("STTNUM0") >= 2
        && !(consoleedgecolor1 >= nearestcolors[LIGHTGRAY1] && consoleedgecolor1 <= nearestcolors[DARKGRAY4])
        && consoleedgecolor1 != nearestwhite)
    {
        consoleedgecolor2 = black25[consoleedgecolor1] << 8;
        consoleedgecolor1 <<= 8;
    }
    else
    {
        consoleedgecolor1 = FindBrightDominantColor(W_CacheLumpName("M_NGAME"));

        if (W_GetNumLumps("M_NGAME") >= 2
            && !(consoleedgecolor1 >= nearestcolors[LIGHTGRAY1] && consoleedgecolor1 <= nearestcolors[DARKGRAY4])
            && consoleedgecolor1 != nearestwhite)
        {
            consoleedgecolor2 = black25[consoleedgecolor1] << 8;
            consoleedgecolor1 <<= 8;
        }
        else
        {
            consoleedgecolor1 = nearestcolors[CONSOLEEDGECOLOR1] << 8;
            consoleedgecolor2 = nearestcolors[CONSOLEEDGECOLOR2] << 8;
        }
    }
}

void C_Init(void)
{
    char    *appdatafolder = M_GetAppDataFolder();
    char    consolefolder[MAX_PATH];
    char    buffer[9];

    C_InvalidateConsoleHistoryIndexFrom(0);

    M_snprintf(consolefolder, sizeof(consolefolder), "%s" DIR_SEPARATOR_S DOOMRETRO_CONSOLEFOLDER, appdatafolder);
    M_MakeDirectory(consolefolder);
    free(appdatafolder);

    for (int i = 0, j = CONSOLEFONTSTART; i < CONSOLEFONTSIZE; i++)
    {
        M_snprintf(buffer, sizeof(buffer), "DRFON%03i", j++);
        consolefont[i] = W_CacheLastLumpName(W_CheckNumForName(buffer) >= 0 ? buffer : "DRFON000");
    }

    consoleautomapbevelcolor = &tinttab50[nearestcolors[CONSOLEAUTOMAPBEVELCOLOR] << 8];
    consolebevelcolor1 = &tinttab50[nearestcolors[CONSOLEBEVELCOLOR] << 8];
    consolebevelcolor2 = &tinttab20[nearestcolors[CONSOLEBEVELCOLOR] << 8];
    consoleboldcolor = nearestcolors[CONSOLEBOLDCOLOR];
    consolebolditalicscolor = nearestcolors[CONSOLEBOLDITALICSCOLOR];
    consolecaretcolor = nearestcolors[CONSOLECARETCOLOR];
    consoledividercolor = nearestcolors[CONSOLEDIVIDERCOLOR] << 8;
    consoleinputcolor = nearestcolors[CONSOLEINPUTCOLOR];
    consoleoutputcolor = nearestcolors[CONSOLEOUTPUTCOLOR];
    consoleplayermessagecolor = (harmony ? 226 : nearestcolors[CONSOLEPLAYERMESSAGECOLOR]);
    consolescrollbarfacecolor = nearestcolors[CONSOLESCROLLBARFACECOLOR] << 8;
    consolescrollbartrackcolor = nearestcolors[CONSOLESCROLLBARTRACKCOLOR] << 8;
    consoleselectedinputbackgroundcolor = nearestcolors[CONSOLESELECTEDINPUTBACKGROUNDCOLOR];
    consoleselectedinputcolor = nearestcolors[CONSOLESELECTEDINPUTCOLOR];
    consolewarningboldcolor = nearestcolors[CONSOLEWARNINGBOLDCOLOR];
    consolewarningcolor = nearestcolors[CONSOLEWARNINGCOLOR];

    C_InitEdgeColors();

    consolecolors[inputstring] = consoleinputcolor;
    consolecolors[cheatstring] = consoleinputcolor;
    consolecolors[outputstring] = consoleoutputcolor;
    consolecolors[warningstring] = consolewarningcolor;
    consolecolors[playermessagestring] = consoleplayermessagecolor;
    consolecolors[playerwarningstring] = consolewarningcolor;

    consoleboldcolors[inputstring] = consoleboldcolor;
    consoleboldcolors[cheatstring] = consoleboldcolor;
    consoleboldcolors[outputstring] = consoleboldcolor;
    consoleboldcolors[warningstring] = consolewarningboldcolor;
    consoleboldcolors[playermessagestring] = consoleplayermessagecolor;
    consoleboldcolors[playerwarningstring] = consolewarningboldcolor;

    brand = W_CacheLastLumpName("DRBRAND");

    unknownchar = W_CacheLastLumpName("DRFON000");
    lsquote = consolefont[145 - CONSOLEFONTSTART];
    ldquote = consolefont[147 - CONSOLEFONTSTART];
    endash = consolefont[150 - CONSOLEFONTSTART];
    trademark = consolefont[153 - CONSOLEFONTSTART];
    copyright = consolefont[169 - CONSOLEFONTSTART];
    regomark = consolefont[174 - CONSOLEFONTSTART];
    multiply = consolefont[215 - CONSOLEFONTSTART];

    warning = W_CacheLastLumpName("DRFONWRN");
    altunderscores = W_CacheLastLumpName("DRFONUND");
    altbuddha = W_CacheLumpNameFromResourceWAD("DRBUDDH2");
    fps = W_CacheLastLumpName("DRFONFPS");
    ampm[0] = W_CacheLastLumpName("DRFONAM");
    ampm[1] = W_CacheLastLumpName("DRFONPM");
    colorback = W_CacheLastLumpName("DRCOLOR1");

    aliaslist = W_CacheLastLumpName("DRALSLST");
    bindlist = W_CacheLastLumpName("DRBNDLST");
    cmdlist = W_CacheLastLumpName("DRCMDLST");
    cvarlist = W_CacheLastLumpName("DRCVRLST");
    maplist = W_CacheLastLumpName("DRMAPLST");
    mapstats = W_CacheLastLumpName("DRMAPST");
    playerstats = W_CacheLastLumpName("DRPLYRST");
    thinglist = W_CacheLastLumpName("DRTHNLST");

    brandwidth = LITTLESHORT(brand->width);
    brandheight = LITTLESHORT(brand->height);
    spacewidth = LITTLESHORT(consolefont[' ' - CONSOLEFONTSTART]->width);
    zerowidth = LITTLESHORT(consolefont['0' - CONSOLEFONTSTART]->width);
    altbuddhawidth = LITTLESHORT(altbuddha->width);
    fpswidth = LITTLESHORT(fps->width);
    ampmwidth = LITTLESHORT(ampm[0]->width);
    colorbackwidth = LITTLESHORT(colorback->width);

    suckswidth = C_OverlayWidth(s_STSTR_SUCKS, false);
    timewidth = C_OverlayWidth("00:00.00", true);
    maxnumberwidth = C_OverlayWidth("-2,147,483,648", true);
}

void C_PlayConsoleSound(void)
{
    S_StartSound(viewplayer->mo, sfx_consol);
}

void C_ShowConsole(bool reset)
{
    const bool  wasopen = (consoleactive && consoledirection != -1);

    if (!wasopen)
        stat_consoleopened = SafeAdd(stat_consoleopened, 1);

    if (!menuactive && !messagetoprint)
        consoleoverlaymenu = false;

    pagetic = PAGETICS;

    D_RefreshConsoleSnapshot();

    if (!consoleactive
        && (joy_rumble_barrels || joy_rumble_damage || joy_rumble_fall || joy_rumble_pickup || joy_rumble_weapons))
    {
        restoredrumblestrength = idlechainsawrumblestrength;
        idlechainsawrumblestrength = 0;
        I_ControllerRumble(0, 0);
    }

    consoleactive = true;

    if (smoothtransitions)
    {
        consoleheight = MAX(1, consoleheight);
        consoledirection = 1;
    }
    else
    {
        consoleheight = CONSOLEHEIGHT;
        consoledirection = 0;
    }

    ST_UpdateBerserkEffect(!smoothtransitions);

    showcaret = true;
    caretwait = 0;

    if (reset)
    {
        consoleinput[0] = '\0';
        caretpos = 0;
        selectstart = 0;
        selectend = 0;
        undolevels = 0;
        inputhistory = -1;
        C_ScrollToBottom();
    }

    for (int i = 0; i < MAXMOUSEBUTTONS + 4; i++)
        mousebuttons[i] = false;

    if (gamestate == GS_LEVEL && (!automapactive || am_followmode) && !dontrestoremousepointeronshow)
        I_RestoreMousePointerPosition();

    dontrestoremousepointeronshow = false;

    if (keyboardalwaysrun == KEY_CAPSLOCK && alwaysrun && GetCapsLockState())
#if defined(_WIN32)
    {
        ToggleCapsLockState();
        nokeyevent = true;
    }
#elif defined(X11)
        SetCapsLockState(false);
#endif

    S_PauseSounds();
    S_LowerMusicVolume();
    SDL_StartTextInput();

    if (!wasopen && !consolesoundmuted)
        C_PlayConsoleSound();
}

void C_HideConsole(void)
{
    const bool  wasclosing = (consoledirection == -1);

    if (!consoleactive)
        return;

    if (keyboardalwaysrun == KEY_CAPSLOCK && alwaysrun && !GetCapsLockState())
#if defined(_WIN32)
    {
        ToggleCapsLockState();
        nokeyevent = true;
    }
#elif defined(X11)
        SetCapsLockState(true);
#endif

    consoleignoreleftbutton = false;

    SDL_StopTextInput();

    if (smoothtransitions && consoleheight)
        consoledirection = -1;
    else
    {
        consoleheight = 0;
        consoledirection = -1;
        consoleactive = false;
        consoleoverlaymenu = false;
    }

    ST_UpdateBerserkEffect(!smoothtransitions || !consoleheight);

    if (!automapactive || am_followmode)
        I_SaveMousePointerPosition();

    if (!menuactive)
        S_ResumeSounds();

    if (!wasclosing && !consolesoundmuted)
        C_PlayConsoleSound();

    if (menuactive || messagetoprint)
        S_LowerMusicVolume();
    else
        S_RestoreMusicVolume();
}

void C_HideConsoleAndMenu(void)
{
    C_HideConsole();
    M_CloseMenu();
}

void C_HideConsoleFast(void)
{
    if (!consoleactive)
        return;

    if (keyboardalwaysrun == KEY_CAPSLOCK && alwaysrun && !GetCapsLockState())
#if defined(_WIN32)
    {
        ToggleCapsLockState();
        nokeyevent = true;
    }
#elif defined(X11)
        SetCapsLockState(true);
#endif

    SDL_StopTextInput();

    consoledirection = -1;
    consoleheight = 0;
    consoleactive = false;
    consoleoverlaymenu = false;

    ST_UpdateBerserkEffect(true);

    I_SaveMousePointerPosition();

    if (!menuactive)
        S_ResumeSounds();

    if (menuactive || messagetoprint)
        S_LowerMusicVolume();
    else
        S_RestoreMusicVolume();
}

void C_BeginOpenConsoleDrag(void)
{
    dontrestoremousepointeronshow = true;
    consolesoundmuted = true;
    C_ShowConsole(false);
    consolesoundmuted = false;
    consoleheight = 0;
    consoledirection = 0;
}

void C_UpdateOpenConsoleDrag(const int height)
{
    consolefullscreen = true;
    consoledragheight = height;
    consoleheight = BETWEEN(0, height, SCREENHEIGHT - 5);
}

void C_EndOpenConsoleDrag(void)
{
    const bool  wasvisible = (consoleheight > 0);

    consolesoundmuted = true;
    C_HideConsole();
    consolesoundmuted = false;

    if (wasvisible)
        C_PlayConsoleSound();

    consolefullscreen = false;
    consoledirection = -1;
    consoleactive = false;
    ST_UpdateBerserkEffect(!smoothtransitions);
}

static void C_DrawBackground(const int backgroundheight);

void C_DrawConsoleEdge(int y)
{
    const int   color = (con_edgecolor == con_edgecolor_auto ? consoleedgecolor1 : nearestcolors[con_edgecolor] << 8);

    if (y > 0 && y <= CONSOLEEDGEY)
    {
        C_DrawBackground(y - CONSOLEEDGEY);
        return;
    }

    for (int yy = MAX(0, y); yy < MIN(y + 3, SCREENHEIGHT); yy++)
    {
        byte    *dest = &screens[0][yy * SCREENWIDTH];

        for (int x = 0; x < SCREENWIDTH; x++)
            dest[x] = tinttab60[color + dest[x]];
    }

    if (y >= 0 && y < SCREENHEIGHT)
        for (int i = y * SCREENWIDTH; i < (y + 1) * SCREENWIDTH; i++)
            screens[0][i] = tinttab15[(nearestwhite << 8) + screens[0][i]];

    for (int yy = MAX(0, y); yy < MIN(y + 3, SCREENHEIGHT); yy++)
    {
        const int   i = yy * SCREENWIDTH;

        screens[0][i] = consolebevelcolor1[screens[0][i + 1]];
        screens[0][i + SCREENWIDTH - 1] = consolebevelcolor1[screens[0][i + SCREENWIDTH - 2]];
    }

    if (y + 2 >= 0 && y + 2 < SCREENHEIGHT)
        for (int i = (y + 2) * SCREENWIDTH + 1; i < (y + 3) * SCREENWIDTH - 1; i++)
            screens[0][i] = consolebevelcolor1[screens[0][i]];

    for (int yy = MAX(y + 3, 0); yy < MIN(y + 7, SCREENHEIGHT); yy++)
    {
        byte    *dest = &screens[0][yy * SCREENWIDTH];

        for (int x = 0; x < SCREENWIDTH; x++)
            for (int pass = 0; pass < y + 7 - yy; pass++)
                dest[x] = colormaps[0][4 * 256 + dest[x]];
    }
}

#define BLURRADIUS      5
#define BLURSIGMA       2.0f
#define BLURHRADIUS     12
#define BLURHSIGMA      5.0f
#define BLURWINDOW      (BLURRADIUS * 2 + 1)
#define DITHERNOISE     4.0f
#define DITHERMAXERROR  24.0f
#define DITHERRESETMASK 7
#define LENSOFFSET(d)   ((d) < 18 ? (18 - (d)) * (18 - (d)) / 22 : 0)
#define LENSOFFSETF(d)  ((d) < 18.0f ? (18.0f - (d)) * (18.0f - (d)) / 22.0f : 0.0f)
#define BRANDRADIUS     19

static float            blurkernel[BLURRADIUS + 1];
static float            blurkernelh[BLURHRADIUS + 1];
static float            blurpalette[256][3];
static unsigned short   blurnearest[64 * 64 * 64];

static const int        brandedge[] = { 22, 19, 17, 16, 15, 14, 13, 12, 11, 10, 9, 8, 7, 6, 5, 3, 0, -18 };

static void C_InitBlur(void)
{
    static bool ready;
    float       sum = 0.0f;

    if (ready)
        return;

    ready = true;

    for (int i = 0; i <= BLURRADIUS; i++)
    {
        blurkernel[i] = expf(-(float)(i * i) / (2.0f * BLURSIGMA * BLURSIGMA));
        sum += blurkernel[i] * (i ? 2.0f : 1.0f);
    }

    for (int i = 0; i <= BLURRADIUS; i++)
        blurkernel[i] /= sum;

    sum = 0.0f;

    for (int i = 0; i <= BLURHRADIUS; i++)
    {
        blurkernelh[i] = expf(-(float)(i * i) / (2.0f * BLURHSIGMA * BLURHSIGMA));
        sum += blurkernelh[i] * (i ? 2.0f : 1.0f);
    }

    for (int i = 0; i <= BLURHRADIUS; i++)
        blurkernelh[i] /= sum;

    for (int i = 0; i < 256; i++)
        for (int c = 0; c < 3; c++)
            blurpalette[i][c] = PLAYPAL[i * 3 + c];

    memset(blurnearest, 0xFF, sizeof(blurnearest));
}

static byte C_NearestColor(const int r, const int g, const int b)
{
    const int   index = (((r >> 2) << 12) | ((g >> 2) << 6) | (b >> 2));

    if (blurnearest[index] == 0xFFFF)
        blurnearest[index] = (unsigned short)I_GetNearestColor(PLAYPAL, (byte)(((r >> 2) << 2) | 2),
            (byte)(((g >> 2) << 2) | 2), (byte)(((b >> 2) << 2) | 2));

    return (byte)blurnearest[index];
}

void C_DitherRow(const float *rgb, byte *dest, const int y, const byte *remap)
{
    static float        errors[2][(MAXWIDTH + 2) * 3];
    static float        *current = errors[0];
    static float        *next = errors[1];
    const bool          reverse = (y & 1);
    const int           dir = (reverse ? -1 : 1);
    const int           step = dir * 3;
    const int           startx = (reverse ? SCREENWIDTH - 1 : 0);
    const unsigned int  hashstep = (reverse ? 0u - 374761393u : 374761393u);
    unsigned int        positionhash = (unsigned int)startx * 374761393u + (unsigned int)y * 668265263u;
    const float         *src = rgb + startx * 3;
    byte                *out = dest + startx;
    float               *e = current + (startx + 1) * 3;
    float               *below = next + (startx + 1) * 3;
    float               *temp;

    if (!y)
        memset(current, 0, (SCREENWIDTH + 2) * 3 * sizeof(float));

    memset(next, 0, (SCREENWIDTH + 2) * 3 * sizeof(float));

    for (int remaining = SCREENWIDTH; remaining > 0;)
    {
        unsigned int    hash = positionhash;
        float           noise;
        bool            reset;
        float           v[3];
        byte            color;

        hash = (hash ^ (hash >> 13)) * 1274126177u;
        noise = ((float)((hash >> 16) & 255) - 127.5f) * (DITHERNOISE / 127.5f);
        reset = !((hash >> 24) & DITHERRESETMASK);

        for (int c = 0; c < 3; c++)
            v[c] = fminf(fmaxf(src[c] + (reset ? 0.0f : e[c]), 0.0f), 255.0f);

        color = C_NearestColor(BETWEEN(0, (int)(v[0] + noise), 255), BETWEEN(0, (int)(v[1] + noise), 255),
            BETWEEN(0, (int)(v[2] + noise), 255));

        if (remap)
            color = remap[color];

        *out = color;

        for (int c = 0; c < 3; c++)
        {
            const float err = BETWEENF(-DITHERMAXERROR, v[c] - blurpalette[color][c], DITHERMAXERROR);

            e[step + c] += err * (7.0f / 16.0f);
            below[-step + c] += err * (3.0f / 16.0f);
            below[c] += err * (5.0f / 16.0f);
            below[step + c] += err * (1.0f / 16.0f);
        }

        if (!--remaining)
            break;

        src += step;
        out += dir;
        e += step;
        below += step;
        positionhash += hashstep;
    }

    temp = current;
    current = next;
    next = temp;
}

static void C_BlurBackground(float *blurrgb, const int rows, const float *tint, const float tintamount,
    const float *hkernel, const int hradius)
{
    static float    blurwindow[BLURWINDOW][MAXWIDTH * 3];
    byte            line[MAXWIDTH + BLURHRADIUS * 2];
    int             computed = 0;

    for (int y = 0; y < rows; y++)
    {
        const int   last = MIN(y + BLURRADIUS, rows - 1);
        const float *center = blurwindow[y % BLURWINDOW];
        float       *row = &blurrgb[y * SCREENWIDTH * 3];

        for (; computed <= last; computed++)
        {
            const byte  *src = &screens[0][computed * SCREENWIDTH];
            float       *dest = blurwindow[computed % BLURWINDOW];

            for (int i = 0; i < hradius; i++)
            {
                line[i] = src[0];
                line[hradius + SCREENWIDTH + i] = src[SCREENWIDTH - 1];
            }

            memcpy(&line[hradius], src, SCREENWIDTH);

            for (int x = 0; x < SCREENWIDTH; x++)
            {
                const byte  *p = &line[x + hradius];
                float       r = blurpalette[*p][0] * hkernel[0];
                float       g = blurpalette[*p][1] * hkernel[0];
                float       b = blurpalette[*p][2] * hkernel[0];

                for (int k = 1; k <= hradius; k++)
                {
                    const float *c1 = blurpalette[p[-k]];
                    const float *c2 = blurpalette[p[k]];

                    r += (c1[0] + c2[0]) * hkernel[k];
                    g += (c1[1] + c2[1]) * hkernel[k];
                    b += (c1[2] + c2[2]) * hkernel[k];
                }

                dest[x * 3] = r;
                dest[x * 3 + 1] = g;
                dest[x * 3 + 2] = b;
            }
        }

        for (int i = 0; i < SCREENWIDTH * 3; i++)
            row[i] = center[i] * blurkernel[0];

        for (int k = 1; k <= BLURRADIUS; k++)
        {
            const float *above = blurwindow[MAX(y - k, 0) % BLURWINDOW];
            const float *below = blurwindow[MIN(y + k, rows - 1) % BLURWINDOW];

            for (int i = 0; i < SCREENWIDTH * 3; i++)
                row[i] += (above[i] + below[i]) * blurkernel[k];
        }

        if (tintamount)
            for (int i = 0; i < SCREENWIDTH * 3; i++)
                row[i] = row[i] * (1.0f - tintamount) + tint[i % 3] * tintamount;
    }
}

const float *C_BlurScreenGray(void)
{
    static byte     *cachedinput;
    static float    *blurrgb;
    static float    *blurgray;
    static int      cachedwidth;
    static int      cachedheight;
    static int      cachedarea;

    C_InitBlur();

    if (cachedarea < SCREENAREA)
    {
        cachedinput = I_Realloc(cachedinput, SCREENAREA);
        blurrgb = I_Realloc(blurrgb, SCREENAREA * 3 * sizeof(float));
        blurgray = I_Realloc(blurgray, SCREENAREA * sizeof(float));
        cachedarea = SCREENAREA;
        cachedwidth = 0;
    }

    if (cachedwidth != SCREENWIDTH || cachedheight != SCREENHEIGHT
        || memcmp(screens[0], cachedinput, SCREENAREA))
    {
        memcpy(cachedinput, screens[0], SCREENAREA);
        C_BlurBackground(blurrgb, SCREENHEIGHT, blurpalette[0], 0.0f, blurkernelh, BLURHRADIUS);

        for (int i = 0; i < SCREENAREA; i++)
        {
            const float *src = &blurrgb[i * 3];

            blurgray[i] = src[0] * 0.2126f + src[1] * 0.7152f + src[2] * 0.0722f;
        }

        cachedwidth = SCREENWIDTH;
        cachedheight = SCREENHEIGHT;
    }

    return blurgray;
}

static float C_BrandDistance(const int gx, const int gy, float *vx, float *vy)
{
    float   best = (float)(BRANDRADIUS * BRANDRADIUS);
    float   dist;

    if (gx < -18 || gy < -BRANDRADIUS || gy >= 17 || (gy >= 0 && gx >= brandedge[gy]))
        return 0.0f;

    for (int row = 0; row < 17; row++)
    {
        const float ax = (float)brandedge[row];
        const float ex = (float)(brandedge[row + 1] - brandedge[row]);
        const float t = fminf(fmaxf(((gx - ax) * ex + (gy - row)) / (ex * ex + 1.0f), 0.0f), 1.0f);
        const float dx = ax + t * ex - gx;
        const float dy = row + t - gy;
        const float d = dx * dx + dy * dy;

        if (d < best)
        {
            best = d;
            *vx = dx;
            *vy = dy;
        }
    }

    if (gy < 0)
    {
        const float dx = (float)MAX(0, brandedge[0] - gx);
        const float d = dx * dx + (float)(gy * gy);

        if (d < best)
        {
            best = d;
            *vx = dx;
            *vy = (float)-gy;
        }
    }

    dist = sqrtf(best);

    return (dist < 0.001f || dist >= BRANDRADIUS ? 0.0f : dist);
}

static void C_SampleBlur(const float *blurrgb, float fx, float fy, const int maxy, float *rgb)
{
    int         x0, y0, x1, y1;
    float       tx, ty;
    const float *p00, *p10, *p01, *p11;

    fx = fminf(fmaxf(fx, 0.0f), (float)(SCREENWIDTH - 1));
    fy = fminf(fmaxf(fy, 0.0f), (float)maxy);
    x0 = (int)fx;
    y0 = (int)fy;
    x1 = MIN(x0 + 1, SCREENWIDTH - 1);
    y1 = MIN(y0 + 1, maxy);
    tx = fx - x0;
    ty = fy - y0;
    p00 = &blurrgb[(y0 * SCREENWIDTH + x0) * 3];
    p10 = &blurrgb[(y0 * SCREENWIDTH + x1) * 3];
    p01 = &blurrgb[(y1 * SCREENWIDTH + x0) * 3];
    p11 = &blurrgb[(y1 * SCREENWIDTH + x1) * 3];

    for (int c = 0; c < 3; c++)
    {
        const float top = p00[c] + (p10[c] - p00[c]) * tx;
        const float bottom = p01[c] + (p11[c] - p01[c]) * tx;

        rgb[c] = top + (bottom - top) * ty;
    }
}

void C_BuildDither(byte *map)
{
    float           energy[1024];
    float           kernel[1024];
    unsigned int    ditherseed = 1;

    for (int i = 0; i < 1024; i++)
    {
        const int   dx = MIN(i & 31, 32 - (i & 31));
        const int   dy = MIN(i >> 5, 32 - (i >> 5));

        kernel[i] = expf(-(float)(dx * dx + dy * dy) / 4.5f);
        energy[i] = (float)(((ditherseed = 214013 * ditherseed + 2531011) >> 16) & 255) * 1e-6f;
    }

    for (int rank = 0; rank < 1024; rank++)
    {
        int best = 0;

        for (int i = 1; i < 1024; i++)
            if (energy[i] < energy[best])
                best = i;

        map[best] = (byte)(rank >> 6);
        energy[best] = 1e9f;

        for (int i = 0; i < 1024; i++)
            energy[i] += kernel[((((i >> 5) - (best >> 5)) & 31) << 5) | (((i & 31) - (best & 31)) & 31)];
    }
}

static void C_RenderGlassBackground(const int rows, const int brandx, const int brandtop,
    const int tintcolor, const bool inverted, const byte *dither)
{
    const int       height = rows * SCREENWIDTH;
    static float    *blurrgb;
    static int      blurrgbsize;
    static float    linergb[MAXWIDTH * 3];
    static byte     levels[MAXWIDTH];
    static int      lensx[MAXWIDTH];
    const float     tintamount = (inverted ? 0.6f : 0.5f);
    const int       glassrows = rows - 1;
    const int       white = nearestwhite << 8;
    const byte      *rim[6] = { &tinttab10[white], &tinttab10[white], &tinttab5[white], &tinttab5[white], &tinttab4[white], &tinttab4[white] };

    C_InitBlur();

    if (height * 3 > blurrgbsize)
    {
        blurrgbsize = height * 3;
        blurrgb = I_Realloc(blurrgb, blurrgbsize * sizeof(float));
    }

    C_BlurBackground(blurrgb, rows, blurpalette[tintcolor], tintamount, blurkernel, BLURRADIUS);

    for (int x = 0; x < SCREENWIDTH; x++)
        lensx[x] = (smoothtransitions ? LENSOFFSET(x) - LENSOFFSET(SCREENWIDTH - 1 - x) : 0);

    // apply liquid glass effect to background
    for (int row = 0; row < rows; row++)
    {
        byte    *dest = &screens[0][row * SCREENWIDTH];

        if (row >= glassrows)
        {
            const float *src = &blurrgb[row * SCREENWIDTH * 3];
            const float factor = (32 - 4) / 32.0f;

            for (int i = 0; i < SCREENWIDTH * 3; i++)
                linergb[i] = src[i] * factor;

            memset(levels, 6, SCREENWIDTH);
        }
        else
        {
            const int   fromedge = glassrows - 1 - row;
            const int   gradient = row * 12 / SCREENHEIGHT;
            const float factor = (32 - fminf(5 + gradient * 0.25f, 31.0f)) / 32.0f;

            for (int x = 0; x < SCREENWIDTH; x++)
            {
                float       ox = (float)lensx[x];
                float       oy = (smoothtransitions ? (float)LENSOFFSET(MAX(0, fromedge - 3)) : 0.0f);
                float       vx = 0.0f;
                float       vy = 0.0f;
                float       rimedge = 99.0f;
                const float dist = C_BrandDistance(x - brandx, row - brandtop, &vx, &vy);
                const byte  noise = dither[(x & 31) | ((row & 31) << 5)];
                const int   edge = MIN(MAX(x - 1, 0), SCREENWIDTH - x - 1) + 2;

                if (dist > 0.0f)
                {
                    const float edgedist = fmaxf(dist - 1.0f, 0.0f);
                    const float down = fmaxf(vy, 0.0f);

                    if (smoothtransitions)
                    {
                        const float lens = LENSOFFSETF(edgedist);
                        const float lens2 = lens * lens;
                        const float bottom2 = oy * oy;
                        const float total = lens2 * lens2 + bottom2 * bottom2;
                        const float weight = (total > 0.0f ? lens2 * lens2 / total : 0.0f);

                        ox -= weight * lens * vx / dist;
                        oy += weight * (lens * vy / dist - oy);
                    }

                    rimedge = edgedist + (2.0f * vx * vx + 3.0f * down * down) / (vx * vx + vy * vy);

                    C_SampleBlur(blurrgb, x + ox, row - oy, glassrows - 1, &linergb[x * 3]);
                }
                else
                {
                    const float *src = &blurrgb[(BETWEEN(0, row - (int)oy, glassrows - 1) * SCREENWIDTH
                        + BETWEEN(0, x + (int)ox, SCREENWIDTH - 1)) * 3];

                    for (int c = 0; c < 3; c++)
                        linergb[x * 3 + c] = src[c];
                }

                for (int c = 0; c < 3; c++)
                    linergb[x * 3 + c] *= factor;

                levels[x] = (byte)MAX(0, (int)floorf(fminf((float)MIN(edge, fromedge), rimedge)
                    + ((noise & 3) + 0.5f) / 4.0f) + (noise >> 2) - 1);
            }
        }

        C_DitherRow(linergb, dest, row, NULL);

        if (row < glassrows)
            for (int x = 0; x < SCREENWIDTH; x++)
                if (levels[x] < 6)
                    dest[x] = rim[levels[x]][dest[x]];
    }
}

static void C_RenderBackground(const int backgroundheight)
{
    const bool  inverted = ((viewplayer->fixedcolormap == INVERSECOLORMAP) != !r_textures);
    const int   rows = backgroundheight + 5;
    const int   height = rows * SCREENWIDTH;
    const int   tintcolor = (inverted ? nearestblack : nearestcolors[CONSOLEBACKCOLOR]);
    const int   brandx = SCREENWIDTH - MAXWIDESCREENDELTA - brandwidth + (vid_widescreen ? 19 : 44);
    const int   brandtop = backgroundheight - brandheight + 2;
    const int   white = nearestwhite << 8;
    static byte dither[1024];
    static bool ditherready;

    if (!ditherready)
    {
        C_BuildDither(dither);
        ditherready = true;
    }

    if (con_liquidglass)
        C_RenderGlassBackground(rows, brandx, brandtop, tintcolor, inverted, dither);
    else
    {
        const byte *tint = &(inverted ? tinttab80 : tinttab70)[tintcolor << 8];

        for (int i = 0; i < height; i++)
            screens[0][i] = tint[screens[0][i]];
    }

    // draw bottom edge
    if (con_edgecolor == con_edgecolor_auto)
    {
        V_DrawConsoleBrandingPatch(brandx, brandtop, brand, consoleedgecolor1, consoleedgecolor2,
            I_GetContrastingColor(consoleedgecolor1 >> 8));

        for (int i = height - 3 * SCREENWIDTH; i < height; i++)
            screens[0][i] = tinttab60[consoleedgecolor1 + screens[0][i]];
    }
    else
    {
        const int   color1 = nearestcolors[con_edgecolor] << 8;
        const int   color2 = black25[color1 >> 8] << 8;

        V_DrawConsoleBrandingPatch(brandx, brandtop, brand, color1, color2, I_GetContrastingColor(color1 >> 8));

        for (int i = height - 3 * SCREENWIDTH; i < height; i++)
            screens[0][i] = tinttab60[color1 + screens[0][i]];
    }

    for (int i = height - 3 * SCREENWIDTH; i < height - 3 * SCREENWIDTH + MIN(brandx, SCREENWIDTH); i++)
        screens[0][i] = tinttab20[white + screens[0][i]];

    // bevel left and right edges
    if (automapactive && am_backcolor == am_backcolor_default)
    {
        for (int i = 0; i < height - 3 * SCREENWIDTH; i += SCREENWIDTH)
            screens[0][i] = consoleautomapbevelcolor[screens[0][i + 1]];

        for (int i = MAX(0, height - 3 * SCREENWIDTH); i < height; i += SCREENWIDTH)
            screens[0][i] = consolebevelcolor1[screens[0][i + 1]];

        for (int i = 0; i < height - (brandheight + 3) * SCREENWIDTH; i += SCREENWIDTH)
            screens[0][i + SCREENWIDTH - 1] = consoleautomapbevelcolor[screens[0][i + SCREENWIDTH - 2]];

        for (int i = MAX(0, height - (brandheight + 3) * SCREENWIDTH); i < height; i += SCREENWIDTH)
            screens[0][i + SCREENWIDTH - 1] = consolebevelcolor1[screens[0][i + SCREENWIDTH - 2]];
    }
    else
        for (int i = 0; i < height; i += SCREENWIDTH)
        {
            screens[0][i] = consolebevelcolor1[screens[0][i + 1]];
            screens[0][i + SCREENWIDTH - 1] = consolebevelcolor1[screens[0][i + SCREENWIDTH - 2]];
        }

    // bevel bottom edge
    if (inverted)
        for (int i = height - SCREENWIDTH + 1; i < height - 1; i++)
            screens[0][i] = consolebevelcolor2[screens[0][i]];
    else
        for (int i = height - SCREENWIDTH + 1; i < height - 1; i++)
            screens[0][i] = consolebevelcolor1[screens[0][i]];

    // draw shadow
    for (int r = 0; r < 7 && height + (r + 1) * SCREENWIDTH <= SCREENAREA; r++)
    {
        byte        *dest = &screens[0][height + r * SCREENWIDTH];
        const int   darkness = 16 * 16 * (7 - r) * (7 - r) / (7 * 7);
        const int   y = (height / SCREENWIDTH + r) & 31;

        for (int x = 0; x < SCREENWIDTH; x++)
        {
            const int   shade = (darkness >> 4) + ((darkness & 15) > dither[(x & 31) | (y << 5)]);

            if (shade)
                dest[x] = colormaps[0][shade * 256 + dest[x]];
        }
    }
}

typedef struct
{
    int     consoleheight;
    int     screenwidth;
    int     screenheight;
    int     edgecolor;
    int     edgecolor1;
    int     edgecolor2;
    bool    inverted;
    bool    liquidglass;
    bool    smoothtransitions;
    bool    widescreen;
    bool    automapbevel;
} backgroundkey_t;

static void C_DrawBackground(const int backgroundheight)
{
    static byte             *cachedinput;
    static byte             *cachedoutput;
    static int              cachedarea;
    static int              cachedspan;
    static backgroundkey_t  cachedkey;
    static bool             cachevalid;
    backgroundkey_t         key;
    const int               span = MIN((backgroundheight + 5 + 7) * SCREENWIDTH, SCREENAREA);

    overlayconsolearea = span;

    memset(&key, 0, sizeof(key));
    key.consoleheight = backgroundheight;
    key.screenwidth = SCREENWIDTH;
    key.screenheight = SCREENHEIGHT;
    key.edgecolor = con_edgecolor;
    key.edgecolor1 = consoleedgecolor1;
    key.edgecolor2 = consoleedgecolor2;
    key.inverted = ((viewplayer->fixedcolormap == INVERSECOLORMAP) != !r_textures);
    key.liquidglass = con_liquidglass;
    key.smoothtransitions = smoothtransitions;
    key.widescreen = vid_widescreen;
    key.automapbevel = (automapactive && am_backcolor == am_backcolor_default);

    if (cachevalid && span == cachedspan && !memcmp(&key, &cachedkey, sizeof(key))
        && !memcmp(screens[0], cachedinput, span))
    {
        memcpy(screens[0], cachedoutput, span);
        return;
    }

    if (cachedarea < SCREENAREA)
    {
        cachedinput = I_Realloc(cachedinput, SCREENAREA);
        cachedoutput = I_Realloc(cachedoutput, SCREENAREA);
        cachedarea = SCREENAREA;
    }

    memcpy(cachedinput, screens[0], span);
    C_RenderBackground(backgroundheight);
    memcpy(cachedoutput, screens[0], span);
    cachedspan = span;
    cachedkey = key;
    cachevalid = true;
}

static int C_DrawConsoleText(int x, int y, const char *text, const int color1, const int color2,
    const int boldcolor, const byte *tinttab, const int tabs[MAXTABS], const bool formatting,
    const bool kerning, const int index, unsigned char prevletter, unsigned char prevletter2,
    const int inputoffset, void consoletextfunc(const int, const int, const patch_t *, const int,
    const int, const int, const bool, const byte *))
{
    bool                bold = false;
    bool                bolder = false;
    bool                italics = false;
    bool                monospaced = false;
    bool                nocolor = false;
    int                 tab = -1;
    const int           len = (int)strlen(text);
    int                 startx = x;
    unsigned char       prevletter3 = '\0';
    bool                prevleftdquote = false;
    bool                prevleftsquote = false;
    const stringtype_t  stringtype = (index >= 0 ? console[index].stringtype : inputstring);

    y -= CONSOLEHEIGHT - consoleheight;

    if (stringtype == warningstring
        || stringtype == playerwarningstring
        || stringtype == playerobituarystring)
    {
        V_DrawConsoleTextPatch(x - 1, y, warning, WARNINGWIDTH, color1, -1, false, tinttab);
        x += WARNINGWIDTH;
    }

    if (index >= 0 && M_StringCompare(text, s_STSTR_BUDDHA))
    {
        V_DrawConsoleTextPatch(x, y, altbuddha, altbuddhawidth, color1, color2, false, tinttab);
        return 0;
    }

    for (int i = 0; i < len; i++)
    {
        unsigned char   letter = text[i];
        unsigned char   nextletter = text[i + 1];

        if (cheatsequence && inputoffset >= 0 && cheatmask[inputoffset + i])
        {
            letter = '\x95';
            nextletter = (cheatmask[inputoffset + i + 1] ? '\x95' : nextletter);
        }

        if (letter == BOLDONCHAR)
        {
            if (bold)
                bolder = true;
            else
                bold = true;
        }
        else if (letter == BOLDOFFCHAR)
        {
            if (bolder)
                bolder = false;
            else
                bold = false;
        }
        else if (letter == ITALICSONCHAR)
            italics = true;
        else if (letter == ITALICSOFFCHAR)
            italics = false;
        else if (letter == MONOSPACEDONCHAR)
            monospaced = true;
        else if (letter == MONOSPACEDOFFCHAR)
            monospaced = false;
        else
        {
            patch_t *patch = NULL;

            if (letter == '{' && formatting)
            {
                int     j = i + 1;
                int     digitslen = 0;
                char    digits[5];
                bool    autocolor = false;

                if (i < len - 5 && !strncasecmp(&text[i + 1], "auto}", 5))
                {
                    autocolor = true;
                    M_StringCopy(digits, "auto", sizeof(digits));
                    digitslen = 4;
                    j += digitslen;
                }
                else if (i < len - 5 && !strncasecmp(&text[i + 1], "none}", 5))
                {
                    nocolor = true;
                    bold = true;
                    continue;
                }
                else
                    while (j < len && digitslen < 3 && isdigit(text[j]))
                        digits[digitslen++] = text[j++];

                if ((digitslen > 0 && j < len && text[j] == '}') || autocolor)
                {
                    int palindex;

                    digits[digitslen] = '\0';

                    palindex = (autocolor ? (consoleedgecolor1 >> 8) : atoi(digits));

                    if (palindex >= 0 && palindex <= 255)
                    {
                        const int   oldx = x;

                        V_DrawConsoleColorBackPatch(x, y, colorback, colorbackwidth, palindex);

                        x += (colorbackwidth - C_TextWidth(digits, NULL, false, false) - 1) / 2 + 1;

                        for (int k = 0; k < digitslen; k++)
                        {
                            letter = digits[k];

                            if ((patch = consolefont[letter - CONSOLEFONTSTART]))
                            {
                                const int   width = LITTLESHORT(patch->width);

                                consoletextfunc((x -= (letter == '4')), y, patch, width,
                                    I_GetContrastingColor(palindex),
                                    color2, false, tinttab60);

                                x += width;
                            }

                            prevletter3 = '\0';
                            prevletter2 = '\0';
                            prevletter = '\0';
                        }

                        i = j;
                        x = oldx + colorbackwidth;
                        continue;
                    }
                }
            }
            else if (letter == '}' && nocolor)
            {
                nocolor = false;
                bold = false;
                continue;
            }

            if (letter == ' ' && formatting)
                x += (monospaced ? zerowidth : spacewidth);
            else if (letter == '\t')
                x = (x > tabs[++tab] + CONSOLETEXTX - 10 ? x + spacewidth : tabs[tab] + CONSOLETEXTX - 10);
            else if (letter == '(' && i < len - 3 && tolower(text[i + 1]) == 't'
                && tolower(text[i + 2]) == 'm' && text[i + 3] == ')' && formatting)
            {
                patch = trademark;
                i += 3;
            }
            else if (letter == '(' && i < len - 3 && tolower(text[i + 1]) == 'a'
                && tolower(text[i + 2]) == 'm' && text[i + 3] == ')' && formatting)
            {
                patch = ampm[0];
                i += 3;
            }
            else if (letter == '(' && i < len - 3 && tolower(text[i + 1]) == 'p'
                && tolower(text[i + 2]) == 'm' && text[i + 3] == ')' && formatting)
            {
                patch = ampm[1];
                i += 3;
            }
            else if (letter == '(' && i < len - 2 && tolower(text[i + 1]) == 'c'
                && text[i + 2] == ')' && formatting)
            {
                patch = copyright;
                i += 2;
            }
            else if (letter == '(' && i < len - 2 && tolower(text[i + 1]) == 'r'
                && text[i + 2] == ')' && formatting)
            {
                patch = regomark;
                i += 2;
            }
            else if (letter == 'x' && isdigit(prevletter) && (i == len - 1 || isdigit(nextletter)))
                patch = multiply;
            else if (letter == '-' && (prevletter == ' ' || (prevletter == BOLDONCHAR && prevletter2 == ' '))
                && !isdigit(nextletter))
                patch = endash;
            else if (letter == '\n')
                break;
            else
            {
                const int   c = letter - CONSOLEFONTSTART;

                patch = (c >= 0 && c < CONSOLEFONTSIZE ? consolefont[c] : unknownchar);

                if (letter == '\'')
                {
                    const int   pairing = C_GetQuotePairing(text, len, i);
                    bool        left = (prevletter == '\'' ? (prevleftsquote && nextletter != '\0' && nextletter != ' ') :
                                    (prevletter == '\0' || (prevletter == ' ' && prevletter2 != '\'')
                                    || prevletter == '\t' || prevletter == '(' || prevletter == '['
                                    || prevletter == '{' || prevletter == '<' || prevletter == '"'
                                    || ((prevletter == BOLDONCHAR || prevletter == ITALICSONCHAR)
                                        && prevletter2 != '.' && nextletter != '.')));

                    if (pairing != -1)
                        left = (pairing == 1);

                    prevleftsquote = left;

                    if (left)
                    {
                        patch = lsquote;

                        if (prevletter == '\0' && formatting)
                            x--;
                    }
                    else if (prevletter == 'I' && italics)
                        x++;
                }
                else if (letter == '"')
                {
                    const int   pairing = C_GetQuotePairing(text, len, i);
                    bool        left = (prevletter == '"' ? (prevleftdquote && nextletter != '\0' && nextletter != ' ') :
                                    (prevletter == '\0' || (prevletter == ' ' && prevletter2 != '"')
                                    || prevletter == '\t' || prevletter == '(' || prevletter == '['
                                    || prevletter == '{' || prevletter == '<' || prevletter == '\''
                                    || ((prevletter == BOLDONCHAR || prevletter == ITALICSONCHAR)
                                        && prevletter2 != '.' && nextletter != '.')));

                    if (pairing != -1)
                        left = (pairing == 1);

                    prevleftdquote = left;

                    if (left)
                    {
                        patch = ldquote;

                        if (prevletter == '\0' && formatting)
                            x--;
                    }
                }
            }

            if (kerning && !monospaced)
            {
                for (int j = 0; altkern[j].char1; j++)
                    if (prevletter == altkern[j].char1 && letter == altkern[j].char2)
                    {
                        x += altkern[j].adjust;
                        break;
                    }

                if (italics)
                {
                    if (letter == '-')
                        x++;
                    else if (letter == '\'' && prevletter != 'M')
                        x--;
                    else if (letter == 'v' && prevletter == '-')
                        x--;

                    if (prevletter == '/')
                        x--;
                    else if (prevletter == '\'')
                        x++;

                    if (letter == 'T' && prevletter == ITALICSONCHAR && prevletter2 == ' ')
                        x--;

                    if (prevletter == ITALICSONCHAR && prevletter2 == '\t')
                        x--;
                }
                else if ((letter == '-' || letter == '|' || letter == '[' || letter == ']' || letter == 215)
                    && prevletter == ITALICSOFFCHAR)
                    x++;
                else if (letter == '(' && prevletter == ' ')
                {
                    if (prevletter2 == '.' || ((prevletter2 == '"' || prevletter2 == '\'') && prevletter3 == '.'))
                        x--;
                    else if (prevletter2 == '!' || prevletter2 == '?'
                        || ((prevletter2 == '"' || prevletter2 == '\'') && (prevletter3 == '!' || prevletter3 == '?')))
                        x -= 2;
                }
                else if (prevletter == BOLDONCHAR
                    && (prevletter2 == '\t' || (prevletter2 == BOLDONCHAR && prevletter3 == '\t')))
                {
                    if (letter == '"' || letter == '\'' || letter == '(' || letter == '4')
                        x--;
                }
                else if (prevletter == BOLDOFFCHAR)
                {
                    if ((letter == ' ' || letter == ')' || letter == '.') && prevletter2 == 'r')
                        x--;
                    else if (letter == 'f' && prevletter2 == '[')
                        x--;
                    else if (letter == ',' && (prevletter2 == '"' || prevletter2 == '\'' || prevletter2 == 'r'))
                        x -= 2;
                    else if (letter == ',' && (prevletter2 == 'e' || prevletter2 == 'f'))
                        x--;
                    else if (letter == '.' && (prevletter2 == '\"' || prevletter2 == 176))
                        x--;
                }
            }

            if (patch)
            {
                int width = LITTLESHORT(patch->width);

                consoletextfunc(x + (monospaced && width <= zerowidth ? (zerowidth - width) / 2 : 0)
                    - (monospaced && letter == '4'), y,
                    patch, width, (bold && italics ? (color1 == consolewarningcolor ? color1 :
                        consolebolditalicscolor) : (bold ? boldcolor : color1)),
                    color2, (italics && letter != '_' && letter != '-' && letter != '+' && letter != ','
                        && letter != '/' && patch != unknownchar), (bolder ? NULL : tinttab));
                x += (monospaced && width < zerowidth ? zerowidth : width) - (monospaced && letter == '4');
            }
        }

        prevletter3 = prevletter2;
        prevletter2 = prevletter;
        prevletter = letter;
    }

    return (x - startx);
}

int C_LayoutText(const int x, const char *text, const unsigned char prevletter,
    const unsigned char prevletter2, void drawglyph(const int, const int, const patch_t *, const int,
    const int, const int, const bool, const byte *))
{
    return C_DrawConsoleText(x, CONSOLEHEIGHT - consoleheight, text, 0, NOBACKGROUNDCOLOR,
        NOBOLDCOLOR, NULL, NULL, false, true, -1, prevletter, prevletter2, -1, drawglyph);
}

static void C_DrawOverlayText(byte *screen, const int screenwidth,
    int x, const int y, const char *text, const bool monospaced)
{
    const int   len = (int)strlen(text);

    for (int i = 0; i < len; i++)
    {
        const unsigned char letter = text[i];
        const int           glyph = letter - CONSOLEFONTSTART;

        if (letter == ' ')
            x += spacewidth;
        else if (glyph >= 0 && glyph < CONSOLEFONTSIZE)
        {
            patch_t     *patch = consolefont[glyph];
            const int   width = LITTLESHORT(patch->width);

            if (isdigit(letter) && monospaced)
            {
                V_DrawOverlayTextPatch(screen, screenwidth, x + (letter == '1') - (letter == '4'),
                    y, patch, width - 1, overlaytextcolor, overlaytextshadowcolor, overlaytexttinttab);
                x += zerowidth;
            }
            else
            {
                V_DrawOverlayTextPatch(screen, screenwidth, x - (letter == ','),
                    y, patch, width - 1, overlaytextcolor, overlaytextshadowcolor, overlaytexttinttab);
                x += (width - (letter == ','));
            }
        }
    }
}

static void C_DrawTimeStamp(int x, const int y, const int index, const int color)
{
    char        buffer[9];
    struct tm   timestamp = console[index].timestamp;

    if (timeformat == timeformat_standard)
    {
        const int   hour = timestamp.tm_hour;

        V_DrawConsoleTextPatch((x -= ampmwidth), y, ampm[hour >= 12], ampmwidth,
            color, NOBACKGROUNDCOLOR, false, tinttab33);

        M_snprintf(buffer, sizeof(buffer), "%i:%02i:%02i",
            (hour ? hour - 12 * (hour > 12) : 12), timestamp.tm_min, timestamp.tm_sec);
    }
    else
        M_snprintf(buffer, sizeof(buffer), "%02i:%02i:%02i",
            timestamp.tm_hour, timestamp.tm_min, timestamp.tm_sec);

    for (int i = (int)strlen(buffer) - 1; i >= 0; i--)
    {
        const char  ch = buffer[i];
        patch_t     *patch = consolefont[ch - CONSOLEFONTSTART];
        const int   width = LITTLESHORT(patch->width);

        x -= (ch == ':' ? width : zerowidth);

        V_DrawConsoleTextPatch(x + (ch == '1') - (ch == '4'), y, patch,
            width, color, NOBACKGROUNDCOLOR, false, tinttab33);
    }
}

const byte *C_GetOverlayTextTintTab(void)
{
    return (r_hud_translucency ? (automapactive && !menuactive ? tinttab70 : tinttab50) : NULL);
}

static void C_GetOverlayTextColors(void)
{
    if (gotoverlaytextcolors)
        return;

    if (((viewplayer->fixedcolormap == INVERSECOLORMAP) != !r_textures)
        && !automapactive && !menuactive && gamestate == GS_LEVEL
        && (viewplayer->fixedcolormap != INVERSECOLORMAP || I_IsColormapBright(&colormaps[0][INVERSECOLORMAP * 256])))
    {
        overlaytextcolor = nearestblack;
        overlaytextshadowcolor = (r_hud_translucency ? nearestdarkgray : -1);
    }
    else if (automapactive)
    {
        overlaytextcolor = nearestcolors[am_playerstatscolor];
        overlaytextshadowcolor = nearestdarkgray;
    }
    else
    {
        overlaytextcolor = nearestwhite;
        overlaytextshadowcolor = nearestdarkgray;
    }

    overlaytexttinttab = C_GetOverlayTextTintTab();

    gotoverlaytextcolors = true;
}

static int C_GetOverlayBorderColor(void)
{
    C_GetOverlayTextColors();

    return (overlaytextcolor == nearestblack ? nearestblack : nearestlightgray);
}

bool C_OverlayBorderHasShadow(void)
{
    return (r_hud_translucency && C_GetOverlayBorderColor() != overlaytextshadowcolor);
}

void C_DrawOverlayBorder(const int x, const int y, const int width, const int height, const int thickness)
{
    const int   color = C_GetOverlayBorderColor();
    const bool  inverted = (overlaytextcolor == nearestblack);
    const byte  *tinttab = (overlaytexttinttab && !inverted ? tinttab25 : overlaytexttinttab);
    const bool  shadow = C_OverlayBorderHasShadow();

    for (int col = 0; col < width; col++)
    {
        const bool  cutcorners = (r_detail != r_detail_low && (!col || col == width - 1));
        const bool  side = (col < thickness || col >= width - thickness);
        const int   bottom = height - 1 - cutcorners;

        for (int row = cutcorners; row <= bottom; row++)
        {
            byte    *dot = &screens[0][(y + row) * SCREENWIDTH + x + col];

            *dot = (tinttab ? tinttab[(color << 8) + *dot] : color);

            if (!side && row == thickness - 1)
                row = height - thickness - 1;
        }

        if (shadow)
        {
            byte    *dot = &screens[0][(y + bottom + 1) * SCREENWIDTH + x + col];

            *dot = black10[*dot];
        }
    }

    if (shadow)
    {
        const int   depth = (r_detail == r_detail_low ? 2 : 1);

        for (int inset = thickness; inset < thickness + depth; inset++)
        {
            const int   left = x + inset;
            const int   right = x + width - inset - 1;
            const int   top = y + inset;
            const int   bottom = y + height - inset - 1;

            for (int col = left; col <= right; col++)
            {
                byte    *dot = &screens[0][top * SCREENWIDTH + col];

                *dot = black25[*dot];
                dot = &screens[0][bottom * SCREENWIDTH + col];
                *dot = black25[*dot];
            }

            for (int row = top + 1; row < bottom; row++)
            {
                byte    *dot = &screens[0][row * SCREENWIDTH + left];

                *dot = black25[*dot];
                dot = &screens[0][row * SCREENWIDTH + right];
                *dot = black25[*dot];
            }
        }
    }
}

static overlayrect_t C_GetOverlayRect(void)
{
    const bool      fpsvisible = (vid_showfps && framespersecond);
    int             left;
    int             width = 0;
    int             height = 0;
    overlayrect_t   rect;

    if (fpsvisible)
    {
        width = maxnumberwidth + 3 + fpswidth;
        height = MAX(OVERLAYFPSGRAPHHEIGHT + 3 + OVERLAYLINEHEIGHT + 1,
            2 * OVERLAYFPSGRAPHHEIGHT + 8 + MAX(OVERLAYLINEHEIGHT, LITTLESHORT(fps->height)) + 1);
    }

    if (showclock)
    {
        const int   clockwidth = timewidth + (timeformat == timeformat_standard ? ampmwidth : 0);
        const int   clocky = (fpsvisible ? OVERLAYFPSGRAPHHEIGHT + 3 + OVERLAYLINEHEIGHT + OVERLAYSPACING : 0);
        const int   clockheight = MAX(OVERLAYLINEHEIGHT, LITTLESHORT(ampm[0]->height)) + 1;

        width = MAX(width, clockwidth);
        height = MAX(height, clocky + clockheight);
    }

    left = MAX(0, SCREENWIDTH - OVERLAYTEXTX - width - 3);

    rect.x = left;
    rect.y = OVERLAYTEXTY;
    rect.width = SCREENWIDTH - left;
    rect.height = MIN(SCREENHEIGHT - rect.y, height);

    return rect;
}

static void C_CopyOverlayArea(byte *dest, const overlayrect_t *rect)
{
    for (int y = rect->y; y < rect->y + rect->height; y++)
        memcpy(dest + y * SCREENWIDTH + rect->x, screens[0] + y * SCREENWIDTH + rect->x, rect->width);
}

static void C_BeginOverlayUpdate(void)
{
    const overlayrect_t updated = C_GetOverlayRect();
    const overlayrect_t previous = overlayrect;
    int                 left;
    int                 right;
    int                 top;
    int                 bottom;

    if (!overlayframearea)
    {
        overlayrect = updated;
        C_CopyOverlayArea(overlaycleanframe, &overlayrect);
        return;
    }

    left = MIN(previous.x, updated.x);
    right = MAX(previous.x + previous.width, updated.x + updated.width);
    top = MIN(previous.y, updated.y);
    bottom = MAX(previous.y + previous.height, updated.y + updated.height);

    if (left != previous.x || right != previous.x + previous.width
         || top != previous.y || bottom != previous.y + previous.height)
    {
        for (int y = top; y < bottom; y++)
            for (int x = left; x < right; x++)
                if (x < previous.x || x >= previous.x + previous.width
                    || y < previous.y || y >= previous.y + previous.height)
                {
                    const int i = y * SCREENWIDTH + x;

                    overlaycleanframe[i] = screens[0][i];
                }

        overlayrect.x = left;
        overlayrect.y = top;
        overlayrect.width = right - left;
        overlayrect.height = bottom - top;
    }
}

static void C_ApplyOverlayArea(const bool restore)
{
    for (int y = overlayrect.y; y < overlayrect.y + overlayrect.height; y++)
    {
        const int   row = y * SCREENWIDTH;
        const int   start = MAX(overlayrect.x, overlayconsolearea - row);
        const int   end = overlayrect.x + overlayrect.width;

        for (int x = start; x < end; x++)
        {
            const int   i = row + x;

            if (restore)
            {
                if (overlaycleanframe[i] != overlaydrawnframe[i] && screens[0][i] == overlaydrawnframe[i])
                    screens[0][i] = overlaycleanframe[i];
            }
            else if (overlaycleanframe[i] != overlaydrawnframe[i] && screens[0][i] == overlaycleanframe[i])
                screens[0][i] = overlaydrawnframe[i];
        }
    }
}

void C_RestoreOverlays(void)
{
    if ((overlayspresented = (overlayframearea == SCREENAREA)))
        C_ApplyOverlayArea(true);

    overlayframearea = 0;
}

void C_ReapplyOverlays(void)
{
    if (!overlayspresented || overlayframearea)
        return;

    C_ApplyOverlayArea(false);
    overlayframearea = SCREENAREA;
}

static void C_UpdateFPSOverlay(void)
{
    const int           x = SCREENWIDTH - fpswidth - OVERLAYTEXTX;
    const int           currentfps = framespersecond;
    static int          previousfps;
    static char         fpsbuffer[COMMIFY_BUFSIZE];
    static const char   *fpstext;
    static int          fpstextwidth;
    static int          *fpshistory;
    static int          fpshistorycapacity;
    static int          fpshistoryindex = 0;
    static int          fpshistorycount = 0;
    static int64_t      graphmin;
    static int64_t      graphmax;
    static unsigned int fpshistorygeneration;
    static unsigned int previousgraphgeneration;
    static int          previousgraphx = -1;
    static int          previousgraphwidth;
    static int          previousscreenwidth;
    static int          previousoverlaytextcolor = -1;
    static int64_t      previousgraphmin;
    static int64_t      previousgraphmax;
    uint64_t            now = I_GetTimeMS();
    int                 graphwidth;
    int                 graphx;
    int                 graphy = OVERLAYTEXTY + 1;
    int                 visiblecount;
    int                 firstpoint;

    C_GetOverlayTextColors();

    if (!fpstext || currentfps != previousfps)
    {
        fpstext = commifybuf(currentfps, fpsbuffer);
        fpstextwidth = C_OverlayWidth(fpstext, true);
        previousfps = currentfps;
    }

    graphwidth = fpstextwidth + 2 + fpswidth + (*fpstext != '1') + (*fpstext == '4');
    graphx = SCREENWIDTH - graphwidth - OVERLAYTEXTX;

    if (!fpshistory)
    {
        char        buffer[COMMIFY_BUFSIZE];
        const char  *temp = commifybuf(INT_MIN, buffer);

        fpshistorycapacity = C_OverlayWidth(temp, true) + 3 + fpswidth;
        fpshistory = I_Malloc((size_t)fpshistorycapacity * sizeof(*fpshistory));
    }

    if ((!fpshistorycount || now - fpsgraphlastupdate >= 1000) && (!dowipe || !melt) && !fpssamplepending)
    {
        const bool  firstsample = !fpshistorycount;
        int64_t     low = currentfps;
        int64_t     high = currentfps;

        if (firstsample)
        {
            fpshistory[fpshistoryindex] = 0;
            fpshistoryindex = (fpshistoryindex + 1) % fpshistorycapacity;
            fpshistorycount++;
        }

        fpshistory[fpshistoryindex] = currentfps;
        fpshistoryindex = (fpshistoryindex + 1) % fpshistorycapacity;
        fpshistorycount = MIN(fpshistorycount + 1, fpshistorycapacity);
        fpshistorygeneration++;
        fpsgraphlastupdate = now;

        visiblecount = MIN(fpshistorycount, graphwidth);

        for (int i = fpshistorycapacity - visiblecount; i < fpshistorycapacity; i++)
        {
            const int   value = fpshistory[(fpshistoryindex + i) % fpshistorycapacity];

            low = MIN64(low, value);
            high = MAX64(high, value);
        }

        if (high - low < OVERLAYFPSGRAPHHEIGHT - 1)
        {
            low = MAX64(0, low - (OVERLAYFPSGRAPHHEIGHT - 1 - (high - low)) / 2);
            high = low + OVERLAYFPSGRAPHHEIGHT - 1;
        }

        graphmin = (firstsample || low < graphmin ? low : graphmin + (low - graphmin + 3) / 4);
        graphmax = (firstsample || high > graphmax ? high : graphmax - (graphmax - high + 3) / 4);
    }

    visiblecount = MIN(fpshistorycount, graphwidth);
    firstpoint = graphwidth - visiblecount;

    for (int i = fpshistorycapacity - visiblecount; i < fpshistorycapacity; i++)
    {
        const int   value = fpshistory[(fpshistoryindex + i) % fpshistorycapacity];

        graphmin = MIN64(graphmin, value);
        graphmax = MAX64(graphmax, value);
    }

    if (graphx != previousgraphx || graphwidth != previousgraphwidth || SCREENWIDTH != previousscreenwidth
        || overlaytextcolor != previousoverlaytextcolor || fpshistorygeneration != previousgraphgeneration
        || graphmin != previousgraphmin || graphmax != previousgraphmax)
    {
        int prevpx = -1;
        int prevpy = -1;

        for (int yy = graphy; yy < graphy + OVERLAYFPSGRAPHHEIGHT + 1; yy++)
            for (int xx = graphx; xx < graphx + graphwidth; xx++)
                tempscreen2[yy * SCREENWIDTH + xx] = PINK1;

        for (int i = firstpoint; i < graphwidth; i++)
        {
            const int64_t   value = fpshistory[(fpshistoryindex + fpshistorycapacity - graphwidth + i) % fpshistorycapacity];
            const int       offset = (int)(((value - graphmin) * (OVERLAYFPSGRAPHHEIGHT - 1)
                                + (graphmax - graphmin) / 2) / (graphmax - graphmin));
            const int       px = graphx + i;
            const int       py = graphy + OVERLAYFPSGRAPHHEIGHT - 1 - offset;
            byte            *dest = &tempscreen2[py * SCREENWIDTH + px];

            *dest = overlaytextcolor;
            dest += SCREENWIDTH;

            if (*dest == PINK1)
                *dest = BLUE1;

            if (prevpx >= 0 && prevpy >= 0)
            {
                int dx = px - prevpx;
                int dy = py - prevpy;
                int sx = SIGN(dx);
                int sy = SIGN(dy);
                int err;
                int x0 = prevpx;
                int y0 = prevpy;
                int n;

                dx = ABS(dx);
                dy = ABS(dy);

                if (dx > dy)
                {
                    err = dx / 2;
                    n = dx;
                }
                else
                {
                    err = -dy / 2;
                    n = dy;
                }

                for (int j = 0; j < n; j++)
                {
                    int e2 = err;

                    dest = &tempscreen2[y0 * SCREENWIDTH + x0];
                    *dest = overlaytextcolor;
                    dest += SCREENWIDTH;

                    if (*dest == PINK1)
                        *dest = BLUE1;

                    if (e2 > -dx)
                    {
                        err -= dy;
                        x0 += sx;
                    }

                    if (e2 < dy)
                    {
                        err += dx;
                        y0 += sy;
                    }
                }
            }

            prevpx = px;
            prevpy = py;
        }

        previousgraphx = graphx;
        previousgraphwidth = graphwidth;
        previousscreenwidth = SCREENWIDTH;
        previousoverlaytextcolor = overlaytextcolor;
        previousgraphgeneration = fpshistorygeneration;
        previousgraphmin = graphmin;
        previousgraphmax = graphmax;
    }

    if (overlaytexttinttab)
    {
        for (int yy = graphy; yy < graphy + OVERLAYFPSGRAPHHEIGHT + 1; yy++)
            for (int xx = graphx; xx < graphx + graphwidth; xx++)
            {
                const int   i = yy * SCREENWIDTH + xx;
                const byte  dot = tempscreen2[i];

                if (dot == BLUE1)
                {
                    byte    *dest = &screens[0][i];

                    *dest = black10[*dest];
                }
                else if (dot != PINK1)
                {
                    byte    *dest = &screens[0][i];

                    *dest = overlaytexttinttab[(dot << 8) + *dest];
                }
            }
    }
    else
    {
        for (int yy = graphy; yy < graphy + OVERLAYFPSGRAPHHEIGHT + 1; yy++)
            for (int xx = graphx; xx < graphx + graphwidth; xx++)
            {
                const int   i = yy * SCREENWIDTH + xx;
                const byte  dot = tempscreen2[i];

                if (dot == BLUE1)
                {
                    if (overlaytextcolor != overlaytextshadowcolor && overlaytextshadowcolor != -1)
                        screens[0][i] = overlaytextshadowcolor;
                }
                else if (dot != PINK1)
                    screens[0][i] = dot;
            }
    }

    V_DrawOverlayTextPatch(screens[0], SCREENWIDTH, x, (graphy += OVERLAYFPSGRAPHHEIGHT + 2) + 3,
        fps, fpswidth, overlaytextcolor, overlaytextshadowcolor, overlaytexttinttab);
    C_DrawOverlayText(screens[0], SCREENWIDTH, x - fpstextwidth - 3, graphy, fpstext, true);
}

static void C_UpdateClockOverlay(void)
{
    static int      prevsec = -1;
    static int      prevformat = -1;
    static int      clockwidth;
    static char     buffer[16];
    static int      hour;
    const time_t    now = time(NULL);
    const struct tm *local = localtime(&now);
    int             x = SCREENWIDTH - OVERLAYTEXTX + 1;
    int             y = OVERLAYTEXTY;

    C_GetOverlayTextColors();

    if (vid_showfps && framespersecond)
        y += OVERLAYFPSGRAPHHEIGHT + 3 + OVERLAYLINEHEIGHT + OVERLAYSPACING;

    if (local && (local->tm_sec != prevsec || timeformat != prevformat))
    {
        prevsec = local->tm_sec;
        prevformat = timeformat;
        hour = local->tm_hour;

        if (timeformat == timeformat_standard)
            M_snprintf(buffer, sizeof(buffer), "%i:%02i:%02i",
                (hour ? hour - 12 * (hour > 12) : 12), local->tm_min, local->tm_sec);
        else
            M_snprintf(buffer, sizeof(buffer), "%02i:%02i:%02i", hour, local->tm_min, local->tm_sec);

        clockwidth = C_OverlayWidth(buffer, true);
    }

    if (timeformat == timeformat_standard)
        V_DrawOverlayTextPatch(screens[0], SCREENWIDTH, (x -= ampmwidth), y, ampm[hour >= 12],
            ampmwidth, overlaytextcolor, overlaytextshadowcolor, overlaytexttinttab);

    C_DrawOverlayText(screens[0], SCREENWIDTH, x - clockwidth, y, buffer, true);
}

void C_UpdateOverlays(void)
{
    if (takingcleancreenshot || splashscreen || (!showclock && !(vid_showfps && framespersecond)))
        return;

    overlayconsolearea = 0;
    C_BeginOverlayUpdate();

    if (showclock)
        C_UpdateClockOverlay();

    if (vid_showfps && framespersecond)
        C_UpdateFPSOverlay();

    C_CopyOverlayArea(overlaydrawnframe, &overlayrect);
    overlayframearea = SCREENAREA;
}

void C_UpdateTimerOverlay(void)
{
    static char buffer[16];
    static int  prevtime = -1;
    int         y = OVERLAYTEXTY + AM_MinimapOverlayOffset();

    C_GetOverlayTextColors();

    if (showclock)
        y += OVERLAYLINEHEIGHT + OVERLAYSPACING;

    if (vid_showfps && framespersecond)
        y += OVERLAYFPSGRAPHHEIGHT + 3 + OVERLAYLINEHEIGHT + OVERLAYSPACING;

    if (timeremaining != prevtime)
    {
        int         seconds = (prevtime = timeremaining) / TICRATE;
        const int   millseconds = (prevtime % TICRATE) * (1000 / TICRATE);
        const int   hours = seconds / 3600;
        const int   minutes = ((seconds %= 3600)) / 60;

        if (hours)
            M_snprintf(buffer, sizeof(buffer), "%i:%02i:%02i.%02i",
                hours, minutes, seconds % 60, millseconds / 10);
        else
            M_snprintf(buffer, sizeof(buffer), "%02i:%02i.%02i",
                minutes, seconds % 60, millseconds / 10);

        timerwidth = C_OverlayWidth(buffer, true);
    }

    C_DrawOverlayText(screens[0], SCREENWIDTH, SCREENWIDTH - timerwidth - OVERLAYTEXTX + 1, y, buffer, true);
}

void C_UpdatePlayerPositionOverlay(void)
{
    const int   x = SCREENWIDTH - OVERLAYTEXTX + 1;
    int         y = OVERLAYTEXTY + AM_MinimapOverlayOffset();
    static char angle[32];
    static char coordinates[32];

    C_GetOverlayTextColors();

    if (showclock)
        y += OVERLAYLINEHEIGHT + OVERLAYSPACING;

    if (vid_showfps && framespersecond)
        y += OVERLAYFPSGRAPHHEIGHT + 3 + OVERLAYLINEHEIGHT + OVERLAYSPACING;

    if (timer)
        y += OVERLAYLINEHEIGHT + OVERLAYSPACING;

    if (automapactive && !am_followmode)
    {
        const mpoint_t  center = am_frame.center;
        const int       xx = center.x >> MAPBITS;
        const int       yy = center.y >> MAPBITS;

        M_snprintf(angle, sizeof(angle), "%i\xB0", am_frame.angle);
        M_snprintf(coordinates, sizeof(coordinates), "(%i, %i, %i)", xx, yy,
            R_PointInSubsector(xx << FRACBITS, yy << FRACBITS)->sector->floorheight >> FRACBITS);
    }
    else
    {
        const int       an = (int)(viewangle * 90.0 / ANG90);
        const mobj_t    *mo = viewplayer->mo;
        fixed_t         z = MAX(mo->floorz, mo->z);

        if ((mo->flags2 & MF2_FEETARECLIPPED) && r_liquid_lowerview)
            z -= FOOTCLIPSIZE;

        M_snprintf(angle, sizeof(angle), "%i\xB0", (an == 360 ? 0 : an));
        M_snprintf(coordinates, sizeof(coordinates), "(%i, %i, %i)",
            viewx >> FRACBITS, viewy >> FRACBITS, z >> FRACBITS);
    }

    C_DrawOverlayText(screens[0], SCREENWIDTH, x - C_OverlayWidth(angle, true), y, angle, true);
    C_DrawOverlayText(screens[0], SCREENWIDTH, x - C_OverlayWidth(coordinates, true),
        y + OVERLAYLINEHEIGHT, coordinates, true);
}

void C_UpdatePathOverlay(void)
{
    static int  prevdistancetraveled = -1;
    static char distance[20];
    static int  width;

    C_GetOverlayTextColors();

    if (viewplayer->distancetraveled != prevdistancetraveled)
    {
        char    *temp = C_DistanceTraveled(viewplayer->distancetraveled, false);

        M_StringCopy(distance, temp, sizeof(distance));
        free(temp);

        width = C_OverlayWidth(distance, true);
    }

    if (*distance)
    {
        int x, y;

        if (mapwindow)
        {
            x = MAPWIDTH - MAPOVERLAYTEXTX + 1;
            y = MAPOVERLAYTEXTY;
        }
        else
        {
            x = MAPWIDTH - OVERLAYTEXTX + 1;
            y = OVERLAYTEXTY;

            if (showclock)
                y += OVERLAYLINEHEIGHT + OVERLAYSPACING;

            if (vid_showfps && framespersecond)
                y += OVERLAYFPSGRAPHHEIGHT + 3 + OVERLAYLINEHEIGHT + OVERLAYSPACING;

            if (timer)
                y += OVERLAYLINEHEIGHT + OVERLAYSPACING;

            if (viewplayer->cheats & CF_MYPOS)
                y += OVERLAYLINEHEIGHT * 2 + OVERLAYSPACING;
        }

        C_DrawOverlayText(mapscreen, MAPWIDTH, x - width, y, distance, true);

        pathoverlay = true;
    }
    else
        pathoverlay = false;
}

void C_UpdatePlayerStatsOverlay(void)
{
    int         x, y;
    static char buffer[16];
    static int  prevmaptime = -1;
    static int  width;

    C_GetOverlayTextColors();

    if (mapwindow)
    {
        x = MAPWIDTH - MAPOVERLAYTEXTX + 1;
        y = MAPOVERLAYTEXTY;
    }
    else
    {
        x = MAPWIDTH - OVERLAYTEXTX + 1;
        y = OVERLAYTEXTY;

        if (showclock)
            y += OVERLAYLINEHEIGHT + OVERLAYSPACING;

        if (vid_showfps && framespersecond)
            y += OVERLAYFPSGRAPHHEIGHT + 2 + OVERLAYLINEHEIGHT + OVERLAYSPACING;

        if (timer)
            y += OVERLAYLINEHEIGHT + OVERLAYSPACING;

        if (viewplayer->cheats & CF_MYPOS)
            y += OVERLAYLINEHEIGHT * 2 + OVERLAYSPACING;
    }

    if (pathoverlay)
        y += OVERLAYLINEHEIGHT + OVERLAYSPACING;

    if (maptime != prevmaptime)
    {
        int         seconds = (prevmaptime = maptime) / TICRATE;
        const int   millseconds = (prevmaptime % TICRATE) * (1000 / TICRATE);
        const int   hours = seconds / 3600;
        const int   minutes = ((seconds %= 3600)) / 60;

        if (hours)
        {
            if (sucktime && hours >= sucktime)
            {
                M_StringCopy(buffer, s_STSTR_SUCKS, sizeof(buffer));
                width = suckswidth;
            }
            else
            {
                M_snprintf(buffer, sizeof(buffer), "%i:%02i:%02i.%02i",
                    hours, minutes, seconds % 60, millseconds / 10);
                width = C_OverlayWidth(buffer, true);
            }
        }
        else
        {
            M_snprintf(buffer, sizeof(buffer), "%02i:%02i.%02i", minutes, seconds % 60, millseconds / 10);
            width = timewidth;
        }
    }

    C_DrawOverlayText(mapscreen, MAPWIDTH, x - width, y, buffer, true);
    y += OVERLAYLINEHEIGHT + OVERLAYSPACING;

    if (totalkills)
    {
        char    kills[32];
        char    *temp1 = commify(viewplayer->killcount);
        char    *temp2 = commify(totalkills);

        M_snprintf(kills, sizeof(kills), s_STSTR_KILLS, temp1, temp2);
        C_DrawOverlayText(mapscreen, MAPWIDTH, x - C_OverlayWidth(kills, false), y, kills, false);
        free(temp1);
        free(temp2);

        y += OVERLAYLINEHEIGHT;
    }

    if (totalitems)
    {
        char    items[32];
        char    *temp1 = commify(viewplayer->itemcount);
        char    *temp2 = commify(totalitems);

        M_snprintf(items, sizeof(items), s_STSTR_ITEMS, temp1, temp2);
        C_DrawOverlayText(mapscreen, MAPWIDTH, x - C_OverlayWidth(items, false), y, items, false);
        free(temp1);
        free(temp2);

        y += OVERLAYLINEHEIGHT;
    }

    if (totalsecrets)
    {
        char    secrets[32];
        char    *temp1 = commify((viewplayer->cheats & (CF_ALLMAP | CF_ALLMAP_THINGS)) ?
                    totalsecrets : viewplayer->secretcount);
        char    *temp2 = commify(totalsecrets);

        M_snprintf(secrets, sizeof(secrets), s_STSTR_SECRETS, temp1, temp2);
        C_DrawOverlayText(mapscreen, MAPWIDTH, x - C_OverlayWidth(secrets, false), y, secrets, false);
        free(temp1);
        free(temp2);
    }
}

static bool IsCheatSequence(char *string)
{
    const int   len = (int)strlen(string);

    if (M_StringStartsWith(string, cheat_clev_xy.sequence)
        && len == strlen(cheat_clev_xy.sequence) + cheat_clev_xy.parameter_chars
        && isdigit(string[len - 1])
        && isdigit(string[len - 2]))
    {
        static char lump[7];

        if (legacyofrust)
        {
            int ep = string[len - 2] - '0';
            int map = string[len - 1] - '0';

            if (ep <= 2 && map <= 7)
                map = (ep - 1) * 7 + map;
            else if (ep <= 2 && map == 8)
                map = 14 + ep;
            else
                map = ep * 10 + map;

            M_snprintf(lump, sizeof(lump), "MAP%02i", map);
        }
        else if (gamemode == commercial)
            M_snprintf(lump, sizeof(lump), "MAP%c%c", string[len - 2], string[len - 1]);
        else
            M_snprintf(lump, sizeof(lump), "E%cM%c", string[len - 2], string[len - 1]);

        return (W_CheckNumForName(lump) >= 0);
    }
    else if (M_StringStartsWith(string, cheat_mus_xy.sequence)
        && len == strlen(cheat_mus_xy.sequence) + cheat_mus_xy.parameter_chars
        && isdigit(string[len - 1])
        && isdigit(string[len - 2]))
        return (!nomusic && musicvolume);
    else if (gamestate != GS_LEVEL)
        return false;
    else if (M_StringCompare(string, cheat_god.sequence))
        return (gameskill != sk_nightmare);
    else if (M_StringCompare(string, cheat_ammonokey.sequence)
        || M_StringCompare(string, cheat_ammo.sequence)
        || M_StringCompare(string, cheat_choppers.sequence)
        || M_StringCompare(string, cheat_buddha.sequence))
        return (gameskill != sk_nightmare && viewplayer->health > 0);
    else if (M_StringCompare(string, cheat_noclip.sequence))
        return (gamemode != commercial && gameskill != sk_nightmare && viewplayer->health > 0);
    else if (M_StringCompare(string, cheat_commercial_noclip.sequence))
        return (gamemode == commercial && gameskill != sk_nightmare && viewplayer->health > 0);
    else if (M_StringCompare(string, cheat_mypos.sequence))
        return true;
    else if (M_StringCompare(string, cheat_amap.sequence))
        return (gameskill != sk_nightmare && AM_MapVisible());

    for (int i = 0; i < 6; i++)
        if (M_StringCompare(string, cheat_powerup[i].sequence))
            return (gameskill != sk_nightmare && viewplayer->health > 0);

    return false;
}

static void UpdateCheatMask(const char *input)
{
    static char command[255];
    int         start = 0;
    int         inputlen = (int)strlen(input);

    memset(cheatmask, false, sizeof(cheatmask));

    while (start < inputlen)
    {
        int         end;
        int         commandlen;

        if (input[start] == ';')
            start++;

        while (start < inputlen && isspace((unsigned char)input[start]))
            start++;

        end = start;

        while (end < inputlen && input[end] != ';')
            end++;

        if ((commandlen = end - start) > 0 && commandlen < (int)sizeof(command))
        {
            M_StringCopy(command, input + start, sizeof(command));
            command[commandlen] = '\0';

            if (IsCheatSequence(command))
                for (int i = start; i < end; i++)
                    cheatmask[i] = true;
        }

        start = end;
    }

    cheatsequence = false;

    for (int i = 0; i < inputlen; i++)
        if (cheatmask[i])
        {
            cheatsequence = true;
            break;
        }
}

static bool C_HistoryIndexSettingsChanged(void)
{
    const int   width = CONSOLETEXTPIXELWIDTH;
    const bool  defaultplayername = isdefaultplayername();
    const bool  berserkactive = (viewplayer && viewplayer->powers[pw_strength]);
    const char  *name = (playername ? playername : "");
    const char  *killed = (s_KILLED ? s_KILLED : "");
    const char  *gibbed = (s_GIBBED ? s_GIBBED : "");
    const bool  changed = (!historyindexvalid || width != historyindexwidth
                    || con_warninglevel != historyindexwarninglevel || devparm != historyindexdevparm
                    || obituaries != historyindexobituaries || defaultplayername != historyindexdefaultplayername
                    || berserkactive != historyindexberserkactive || english != historyindexenglish
                    || playergender != historyindexplayergender
                    || strcmp(name, historyindexplayername) || strcmp(killed, historyindexkilled)
                    || strcmp(gibbed, historyindexgibbed) || strcmp(berserk, historyindexberserk));

    if (changed)
    {
        historyindexwidth = width;
        historyindexwarninglevel = con_warninglevel;
        historyindexdevparm = devparm;
        historyindexobituaries = obituaries;
        historyindexdefaultplayername = defaultplayername;
        historyindexberserkactive = berserkactive;
        historyindexenglish = english;
        historyindexplayergender = playergender;
        M_StringCopy(historyindexplayername, name, sizeof(historyindexplayername));
        M_StringCopy(historyindexkilled, killed, sizeof(historyindexkilled));
        M_StringCopy(historyindexgibbed, gibbed, sizeof(historyindexgibbed));
        M_StringCopy(historyindexberserk, berserk, sizeof(historyindexberserk));
    }

    return changed;
}

static int C_EnsureHistoryIndex(void)
{
    int start;
    int row;

    if (C_HistoryIndexSettingsChanged())
        historyindexdirtyfrom = 0;

    if (numconsolestrings < historyindexcount)
        historyindexdirtyfrom = 0;

    if ((size_t)numconsolestrings > historyindexcapacity)
    {
        size_t  capacity = (historyindexcapacity ? historyindexcapacity : CONSOLESTRINGSMAX);

        while (capacity < (size_t)numconsolestrings)
            capacity *= 2;

        historyrowstarts = I_Realloc(historyrowstarts, capacity * sizeof(*historyrowstarts));
        historyentryrows = I_Realloc(historyentryrows, capacity * sizeof(*historyentryrows));
        historyentryvisible = I_Realloc(historyentryvisible, capacity * sizeof(*historyentryvisible));
        historyindexcapacity = capacity;
    }

    start = (historyindexdirtyfrom < 0 ? historyindexcount : MIN(historyindexdirtyfrom, historyindexcount));
    start = MIN(start, numconsolestrings);
    row = (start ? historyrowstarts[start - 1] + historyentryrows[start - 1] : 0);

    if (!start || historyfirstvisible >= start)
        historyfirstvisible = numconsolestrings;

    for (int i = start; i < numconsolestrings; i++)
    {
        const bool  visible = C_IsVisibleConsoleString(i);
        int         rows = 0;

        historyrowstarts[i] = row;
        historyentryvisible[i] = visible;

        if (visible)
        {
            if (historyfirstvisible == numconsolestrings)
                historyfirstvisible = i;

            rows = C_GetConsoleDisplayRows(i);
        }

        historyentryrows[i] = rows;
        row += rows;
    }

    historyindexcount = numconsolestrings;
    historyindexdirtyfrom = -1;
    historyindexvalid = true;
    numvisibleconsolerows = row;

    return row;
}

static int C_CountVisibleRows(void)
{
    return C_EnsureHistoryIndex();
}

static char *C_GetWrappedTextSegment(const int index, const int start, const int end)
{
    bool    bold = false;
    bool    bolder = false;
    bool    italics = false;
    bool    monospaced = false;
    char    prefix[5] = "";
    int     prefixlen = 0;
    char    *text = M_SubString(console[index].string, start, (size_t)(end - start));

    for (int i = 0; i < start; i++)
        if (console[index].string[i] == BOLDONCHAR)
        {
            if (bold)
                bolder = true;
            else
                bold = true;
        }
        else if (console[index].string[i] == BOLDOFFCHAR)
        {
            if (bolder)
                bolder = false;
            else
                bold = false;
        }
        else if (console[index].string[i] == ITALICSONCHAR)
            italics = true;
        else if (console[index].string[i] == ITALICSOFFCHAR)
            italics = false;
        else if (console[index].string[i] == MONOSPACEDONCHAR)
            monospaced = true;
        else if (console[index].string[i] == MONOSPACEDOFFCHAR)
            monospaced = false;

    if (bold)
        prefix[prefixlen++] = BOLDONCHAR;

    if (bolder)
        prefix[prefixlen++] = BOLDONCHAR;

    if (italics)
        prefix[prefixlen++] = ITALICSONCHAR;

    if (monospaced)
        prefix[prefixlen++] = MONOSPACEDONCHAR;

    if (prefixlen)
    {
        char    *temp;

        prefix[prefixlen] = '\0';
        temp = text;
        text = M_StringJoin(prefix, text, NULL);
        free(temp);
    }

    return text;
}

static void C_DrawConsoleStringParts(const int index, const int row, const int toprow,
    const int bottomrow, const int outputyoffset, const int notabs[MAXTABS])
{
    const stringtype_t  stringtype = console[index].stringtype;
    const int           len = (int)strlen(console[index].string);
    int                 wraps[CONSOLEWRAPS] = { 0 };
    int                 start = 0;

    if (!len)
        return;

    C_GetWrapPositions(index, wraps);

    for (int part = 0; part <= arrlen(wraps) && start < len; part++)
    {
        const int   end = (part < arrlen(wraps) && wraps[part] > start && wraps[part] < len ? wraps[part] : len);
        const int   currentrow = row + part;
        const int   y = CONSOLELINEHEIGHT * (currentrow - toprow) - CONSOLELINEHEIGHT / 2 + outputyoffset;

        if (currentrow > bottomrow)
            break;

        if (currentrow >= toprow - (scrolloffset > 0))
        {
            if (!part)
            {
                char    *temp1 = (end < len ? M_SubString(console[index].string, 0, end) :
                            M_StringDuplicate(console[index].string));

                if (stringtype == playermessagestring || stringtype == obituarystring)
                {
                    const int   count = console[index].count;

                    if (count > 1)
                    {
                        char    buffer[CONSOLETEXTMAXLENGTH];
                        char    *temp2 = commify(count);

                        M_snprintf(buffer, sizeof(buffer), "%s (%s)", temp1, temp2);
                        C_DrawConsoleText(CONSOLETEXTX, y, buffer, consoleplayermessagecolor, NOBACKGROUNDCOLOR,
                            consoleplayermessagecolor, tinttab66, notabs, true, true, index, '\0', '\0',
                            -1, &V_DrawConsoleTextPatch);
                        free(temp2);
                    }
                    else
                        C_DrawConsoleText(CONSOLETEXTX, y, temp1, consoleplayermessagecolor, NOBACKGROUNDCOLOR,
                            consoleplayermessagecolor, tinttab66, notabs, true, true, index, '\0', '\0',
                            -1, &V_DrawConsoleTextPatch);

                    if (con_timestamps)
                        C_DrawTimeStamp(SCREENWIDTH - CONSOLETEXTX - CONSOLESCROLLBARWIDTH - 7,
                            y - (CONSOLEHEIGHT - consoleheight), index, consoleplayermessagecolor);
                }
                else if (stringtype == outputstring)
                    C_DrawConsoleText(CONSOLETEXTX, y, temp1, consoleoutputcolor, NOBACKGROUNDCOLOR,
                        consoleboldcolor, tinttab66, console[index].tabs, true, true, index, '\0', '\0',
                        -1, &V_DrawConsoleTextPatch);
                else if (stringtype == inputstring || stringtype == cheatstring)
                    C_DrawConsoleText(CONSOLETEXTX, y, temp1, consoleinputcolor, NOBACKGROUNDCOLOR,
                        consoleboldcolor, tinttab75, notabs, true, true, index, '\0', '\0',
                        -1, &V_DrawConsoleTextPatch);
                else if (stringtype == warningstring)
                {
                    const int   count = console[index].count;

                    if (count > 1)
                    {
                        char    buffer[CONSOLETEXTMAXLENGTH];
                        char    *temp2 = commify(count);

                        M_snprintf(buffer, sizeof(buffer), "%s (%s)", temp1, temp2);
                        C_DrawConsoleText(CONSOLETEXTX, y, buffer, consolewarningcolor, NOBACKGROUNDCOLOR,
                            consolewarningboldcolor, tinttab66, notabs, true, true, index, '\0', '\0',
                            -1, &V_DrawConsoleTextPatch);
                        free(temp2);
                    }
                    else
                        C_DrawConsoleText(CONSOLETEXTX, y, temp1, consolewarningcolor, NOBACKGROUNDCOLOR,
                            consolewarningboldcolor, tinttab66, notabs, true, true, index, '\0', '\0',
                            -1, &V_DrawConsoleTextPatch);
                }
                else if (stringtype == playerwarningstring || stringtype == playerobituarystring)
                {
                    const int   count = console[index].count;

                    if (count > 1)
                    {
                        char    buffer[CONSOLETEXTMAXLENGTH];
                        char    *temp2 = commify(count);

                        M_snprintf(buffer, sizeof(buffer), "%s (%s)", temp1, temp2);
                        C_DrawConsoleText(CONSOLETEXTX, y, buffer, consolewarningcolor, NOBACKGROUNDCOLOR,
                            consolewarningboldcolor, tinttab66, notabs, true, true, index, '\0', '\0',
                            -1, &V_DrawConsoleTextPatch);
                        free(temp2);
                    }
                    else
                        C_DrawConsoleText(CONSOLETEXTX, y, temp1, consolewarningcolor, NOBACKGROUNDCOLOR,
                            consolewarningboldcolor, tinttab66, notabs, true, true, index, '\0', '\0',
                            -1, &V_DrawConsoleTextPatch);

                    if (con_timestamps)
                        C_DrawTimeStamp(SCREENWIDTH - CONSOLETEXTX - CONSOLESCROLLBARWIDTH - 7,
                            y - (CONSOLEHEIGHT - consoleheight), index, consolewarningboldcolor);
                }
                else if (con_edgecolor == con_edgecolor_auto)
                    V_DrawConsoleHeaderPatch(CONSOLETEXTX, y + 4 - (CONSOLEHEIGHT - consoleheight),
                        console[index].header, CONSOLEHEADERWIDTH, consoleedgecolor1,
                        I_GetContrastingColor(consoleedgecolor1 >> 8));
                else
                    V_DrawConsoleHeaderPatch(CONSOLETEXTX, y + 4 - (CONSOLEHEIGHT - consoleheight),
                        console[index].header, CONSOLEHEADERWIDTH, (nearestcolors[con_edgecolor] << 8),
                        I_GetContrastingColor(nearestcolors[con_edgecolor]));

                free(temp1);
            }
            else
            {
                char    *temp = C_GetWrappedTextSegment(index, start, end);

                C_DrawConsoleText(CONSOLETEXTX + console[index].indent, y, trimwhitespace(temp),
                    consolecolors[stringtype], NOBACKGROUNDCOLOR, consoleboldcolors[stringtype], tinttab66,
                    notabs, true, true, 0, '\0', '\0', -1, &V_DrawConsoleTextPatch);
                free(temp);
            }
        }

        start = end;
    }
}

void C_Drawer(void)
{
    int             i;
    int             x = CONSOLEINPUTX;
    int             len;
    int             toprow;
    int             bottomrow;
    int             drawbottomrow;
    int             outputyoffset;
    bool            showscrollbar = scrollbardrawn;
    bool            topanchored = false;
    static bool     consoletopanchored;
    static bool     consoleexpandingfromhalf;
    const bool      prevconsoleactive = consoleactive;
    static int      consoleanimdirection;
    static int      prevconsolelines;
    const uint64_t  tics = I_GetTimeMS();
    const int       notabs[MAXTABS] = { 0 };
    unsigned char   prevletter = '\0';
    unsigned char   prevletter2 = '\0';

    if (consoleopenedbyconsolekey && consoleactive && !consolefullscreen
        && consoledirection >= 0 && keydown && tics - consolekeydowntime >= CONSOLEFULLSCREENTHRESHOLD)
    {
        consolefullscreen = true;

        if (smoothtransitions)
            consoledirection = 1;
        else
            consoleheight = CONSOLEHEIGHT;
    }

    if (consoleshrinktohalf && consoleheight <= CONSOLEHALFHEIGHT)
    {
        consoleshrinktohalf = false;
        consolefullscreen = false;
    }

    do
    {
        scrollbardrawn = showscrollbar;
        numvisibleconsolerows = C_CountVisibleRows();
        showscrollbar = C_CanScrollOutput();
    } while (showscrollbar != scrollbardrawn);

    if (prevconsolelines && prevconsolelines != CONSOLELINES && outputhistory != -1 && !autoscrolling)
    {
        const int   currenttoprow = C_GetCurrentTopRow();
        const int   newtoprow = currenttoprow + prevconsolelines - CONSOLELINES;

        if (CONSOLELINES > prevconsolelines && consoledirection >= 0 && !consoleshrinktohalf
            && numvisibleconsolerows >= currenttoprow + CONSOLELINES)
            consoletopanchored = true;
        else
        {
            consoletopanchored = false;

            if (newtoprow >= C_GetTopRowForDisplay())
                C_ScrollToBottom();
            else
                C_SetTopRow(newtoprow);

            if (scrolloffsetheld || scrollbarshadowheld)
            {
                scrolloffsetheldhistory = outputhistory;
                scrolloffsetheldoffset = outputhistoryoffset;
            }
        }
    }
    else if (prevconsolelines != CONSOLELINES)
        consoletopanchored = false;

    prevconsolelines = CONSOLELINES;

    if (outputhistory != -1)
    {
        const int   currenttoprow = C_GetCurrentTopRow();

        if (currenttoprow < -1)
            C_ScrollToTop();
        else if (currenttoprow > C_GetTopRowForDisplay())
            C_ScrollToBottom();
    }

    if (!smoothtransitions)
        scrolloffset = 0;

    if (autoscrolling && (!smoothtransitions || !consoleactive) && !dragconsolescrollbaractive)
    {
        if (autoscrolltargeted)
            C_SetTopRow(autoscrolltargetpos / CONSOLELINEHEIGHT - 1);
        else if (autoscrolltotop)
            C_ScrollToTop();
        else
            C_ScrollToBottom();
    }

    if (!smoothtransitions || !consoleactive || dragconsolescrollbaractive)
        autoscrolling = false;

    // animate scrolling down to newly added output, or up to the top of the console
    if (autoscrolling)
    {
        const int   maxpos = (C_GetTopRowForDisplay() + 1) * CONSOLELINEHEIGHT;
        const int   target = (autoscrolltargeted ? BETWEEN(0, autoscrolltargetpos, maxpos) :
                        (autoscrolltotop ? 0 : maxpos));

        if (tics - autoscrolltime > 128)
            autoscrolltime = tics - 128;

        while (tics - autoscrolltime >= 16 && autoscrollpos != target)
        {
            if (autoscrollpos > target)
                autoscrollpos = MAX(target, autoscrollpos - MAX(2, (autoscrollpos - target) / 5));
            else
                autoscrollpos = MIN(target, autoscrollpos + MAX(2, (target - autoscrollpos) / 5));

            autoscrolltime += 16;
        }

        if (autoscrollpos == target)
        {
            if (autoscrolltargeted && target > 0 && target < maxpos)
            {
                C_SetTopRow(target / CONSOLELINEHEIGHT - 1);
                scrolloffset = 0;
            }
            else if (autoscrolltotop || (autoscrolltargeted && !target))
                C_ScrollToTop();
            else
                C_ScrollToBottom();
        }
        else
        {
            C_GetHistoryPositionForVisibleRow(autoscrollpos / CONSOLELINEHEIGHT - 1,
                &outputhistory, &outputhistoryoffset);
            scrolloffset = -(autoscrollpos % CONSOLELINEHEIGHT);
        }
    }

    toprow = C_GetCurrentTopRow();
    bottomrow = MIN(numvisibleconsolerows - 1, toprow + CONSOLELINES - 1);
    outputyoffset = CONSOLEINPUTY - 16 - CONSOLEOUTPUTGAP
        - (CONSOLELINEHEIGHT * (MAX(1, bottomrow - toprow + 1) - 1) - CONSOLELINEHEIGHT / 2 + 1)
        + scrolloffset;

    if (scrolloffsetheld && (autoscrolling || !scrolloffset || outputhistory != scrolloffsetheldhistory
        || outputhistoryoffset != scrolloffsetheldoffset))
        scrolloffsetheld = false;

    if (scrollbarshadowheld && (autoscrolling || outputhistory == -1 || outputhistory != scrolloffsetheldhistory
        || outputhistoryoffset != scrolloffsetheldoffset))
        scrollbarshadowheld = false;

    if (!dragconsolescrollbaractive && !autoscrolling && !scrolloffsetheld)
    {
        if (scrolloffset > 0)
            scrolloffset = MAX(0, scrolloffset - MAX(2, scrolloffset / 4));
        else if (scrolloffset < 0)
            scrolloffset = MIN(0, scrolloffset - MIN(-2, scrolloffset / 4));
    }

    cheatsequence = false;

    if (consoledirection != 1)
        consoleshrinktohalf = false;

    if (consoleshrinktohalf && !smoothtransitions)
    {
        consoleshrinktohalf = false;
        consolefullscreen = false;
        consoleheight = CONSOLEHEIGHT;
    }

    // adjust console height
    if (!smoothtransitions || !consoledirection)
        consoleanimdirection = 0;
    else
    {
        static int      consoleanimtarget;
        static int      consoleanimstartheight;
        static int      consoleanimlastheight;
        static int      consoleanimduration;
        static uint64_t consoleanimstarttime;
        const int       target = (consoledirection == 1 ?
                            (consoleshrinktohalf ? CONSOLEHALFHEIGHT : CONSOLEHEIGHT) : 0);
        float           elapsed;
        float           progress;
        float           eased;

        if (consoledirection != consoleanimdirection || target != consoleanimtarget
            || consoleheight != consoleanimlastheight)
        {
            const int   distance = ABS(target - consoleheight);

            consoleanimdirection = consoledirection;
            consoleanimtarget = target;
            consoleanimstartheight = consoleheight;
            consoleanimstarttime = tics;
            consoleanimduration = (consoledirection == 1 ? 250 + distance * 4 / 5 : 140 + distance * 3 / 5);
        }

        elapsed = (float)(tics - consoleanimstarttime) / consoleanimduration;
        progress = (elapsed < 1.0f ? elapsed : 1.0f);
        eased = (consoledirection == 1 ? 1.0f - (1.0f - progress) * (1.0f - progress) * (1.0f - progress) :
            progress * progress * progress);

        consoleheight = consoleanimstartheight
            + (int)((consoleanimtarget - consoleanimstartheight) * eased + (consoledirection == 1 ? 0.5f : -0.5f));

        consoleheight = (progress < 1.0f ? MAX(1, consoleheight) : consoleanimtarget);

        consoleanimlastheight = consoleheight;

        if (consoledirection == 1)
            consoleactive = true;
        else
        {
            consoleactive = (consoleheight * 2 > CONSOLEHEIGHT);

            if (!consoleheight)
                consoleoverlaymenu = false;
        }
    }

    if (vid_motionblur && consoleheight < CONSOLEHEIGHT)
        I_SetMotionBlur(0);

    if (consoletopanchored && consolefullscreen && !consoleshrinktohalf && consoleheight < CONSOLEHEIGHT
        && (consoledirection >= 0 || numvisibleconsolerows >= toprow + CONSOLELINES))
    {
        topanchored = true;
        bottomrow = MIN(numvisibleconsolerows - 1, toprow + CONSOLELINES - 1);
        outputyoffset = CONSOLEHALFHEIGHT - 16 - 16 - CONSOLEOUTPUTGAP
            - (CONSOLELINEHEIGHT * (MAX(1, MIN(numvisibleconsolerows - 1, toprow + 12) - toprow + 1) - 1)
            - CONSOLELINEHEIGHT / 2 + 1) + scrolloffset + CONSOLEHEIGHT - MAX(consoleheight, CONSOLEHALFHEIGHT);
    }
    else if (outputhistory != -1 && !consolefullscreen && consoleexpandingfromhalf && consoledirection >= 0
        && consoleheight > CONSOLEHALFHEIGHT)
    {
        topanchored = true;
        outputyoffset -= consoleheight - CONSOLEHALFHEIGHT;
    }

    if (consoleheight <= CONSOLEHALFHEIGHT)
        consoleexpandingfromhalf = true;
    else if (consoleheight >= SCREENHEIGHT - 5 || (consolefullscreen && consoleshrinktohalf))
        consoleexpandingfromhalf = false;

    if (prevconsoleactive && !consoleactive && !menuactive)
        S_ResumeSounds();

    // cancel any controller rumble
    if (!prevconsoleactive
        && (joy_rumble_barrels || joy_rumble_damage || joy_rumble_fall || joy_rumble_pickup || joy_rumble_weapons))
    {
        if (consoleactive)
        {
            restoredrumblestrength = idlechainsawrumblestrength;
            idlechainsawrumblestrength = 0;
        }
        else
            idlechainsawrumblestrength = restoredrumblestrength;

        I_ControllerRumble(idlechainsawrumblestrength, idlechainsawrumblestrength);
    }

    // cancel any screen shake
    I_UpdateBlitFunc(false);

    // draw background and bottom edge
    C_DrawBackground(consoleheight);

    // draw the scrollbar
    C_DrawScrollbar(topanchored);

    topofconsole = (toprow < 0);
    consoleoutputclipy = (scrolloffset || topanchored || scrollbarshadowheld
        || (outputhistory != -1 && dragconsolescrollbarmoved) ?
        CONSOLEINPUTY - (CONSOLEHEIGHT - consoleheight) - 1 - CONSOLEOUTPUTGAP : INT_MAX);
    drawbottomrow = bottomrow + (scrolloffset < 0);

    // draw console text
    for (i = C_FindHistoryEntryForRow(MAX(0, toprow - (scrolloffset > 0))); i < historyindexcount;
        i = C_FindHistoryEntryForRow(len + historyentryrows[i]))
    {
        const stringtype_t  stringtype = console[i].stringtype;

        if ((len = historyrowstarts[i]) > drawbottomrow)
            break;

        if (stringtype == dividerstring)
        {
            const int   y = CONSOLELINEHEIGHT * (len - toprow) - CONSOLELINEHEIGHT / 2 + 5 + outputyoffset;
            const int   clipy = consoleoutputclipy - 2;

            for (int row = 0; row < 3; row++)
            {
                const int   rowy = y + row - (CONSOLEHEIGHT - consoleheight);
                const int   yy = rowy * SCREENWIDTH;
                const byte  *tinttab = (rowy == clipy - 1 ? tinttab15 : tinttab40);

                if (rowy >= clipy || yy < 0)
                    continue;

                for (int xx = 0; xx < CONSOLEDIVIDERWIDTH; xx++)
                {
                    byte    *dest = &screens[0][yy + CONSOLETEXTX + xx];

                    *dest = tinttab[consoledividercolor + *dest];

                    if (!row || (row == 1 && !xx))
                        *dest = white5[*dest];
                    else if (row == 2 || xx == CONSOLEDIVIDERWIDTH - 1)
                        *dest = black10[*dest];

                    if (!rowy)
                        *dest = tinttab40[*dest];
                    else if (rowy == 1)
                        *dest = tinttab20[*dest];
                    else if (rowy == 2)
                        *dest = tinttab10[*dest];
                }
            }
        }
        else if (strlen(console[i].string))
            C_DrawConsoleStringParts(i, len, toprow, drawbottomrow, outputyoffset, notabs);
    }

    if (quitcmd)
    {
        consoleoutputclipy = INT_MAX;
        return;
    }

    consoleoutputclipy = INT_MAX;

    const int   inputlen = (int)strnlen(consoleinput, sizeof(consoleinput) - 1);
    const int   caret = BETWEEN(0, caretpos, inputlen);
    const int   selectionstart = BETWEEN(0, selectstart, caret);
    const int   selectionend = BETWEEN(caret, selectend, inputlen);
    int         inputcolor;
    int         coloroffset;
    const bool  colorswatch = (inputlen && selectionstart == selectionend
                    && C_GetInputColor(&inputcolor, &coloroffset));

    if (colorswatch)
    {
        char    prefix[sizeof(consoleinput)];
        char    swatch[8];

        memcpy(prefix, consoleinput, coloroffset);
        prefix[coloroffset] = '\0';
        UpdateCheatMask(consoleinput);

        x += C_DrawConsoleText(x, CONSOLEINPUTY, prefix, consoleinputcolor,
            NOBACKGROUNDCOLOR, NOBOLDCOLOR, NULL, notabs, false, true, 0, '\0', '\0',
            0, &V_DrawConsoleTextPatch);

        M_snprintf(swatch, sizeof(swatch), "{%i}", inputcolor);
        x += C_DrawConsoleText(x, CONSOLEINPUTY, swatch, consoleinputcolor,
            NOBACKGROUNDCOLOR, NOBOLDCOLOR, NULL, notabs, true, true, 0, '\0', '\0',
            -1, &V_DrawConsoleTextPatch);

        if (caret < coloroffset)
        {
            prefix[caret] = '\0';
            x = CONSOLEINPUTX + C_TextWidth(prefix, NULL, false, true);
        }
    }

    if (inputlen && !colorswatch)
    {
        char    partialinput[sizeof(consoleinput)];

        // draw input text to left of caret
        memcpy(partialinput, consoleinput, selectionstart);
        partialinput[selectionstart] = '\0';
        UpdateCheatMask(consoleinput);

        if (partialinput[0] != '\0')
        {
            len = selectionstart;

            x += C_DrawConsoleText(x, CONSOLEINPUTY, partialinput, consoleinputcolor,
                NOBACKGROUNDCOLOR, NOBOLDCOLOR, NULL, notabs, false, true, 0, '\0', '\0',
                0, &V_DrawConsoleTextPatch);

            if (len > 0)
                prevletter = partialinput[len - 1];

            if (len > 1)
                prevletter2 = partialinput[len - 2];
        }

        // draw any selected text to left of caret
        if (selectionstart < caret)
        {
            len = selectionend - selectionstart;
            memcpy(partialinput, consoleinput + selectionstart, len);
            partialinput[len] = '\0';

            if (partialinput[0] != '\0')
            {
                for (i = 1; i < CONSOLELINEHEIGHT - 1; i++)
                {
                    const int   yy = CONSOLEINPUTY + i - (CONSOLEHEIGHT - consoleheight);

                    if (yy >= 0)
                        screens[0][yy * SCREENWIDTH + x - 1] = consoleselectedinputbackgroundcolor;
                }

                x += C_DrawConsoleText(x, CONSOLEINPUTY, partialinput, consoleselectedinputcolor,
                    consoleselectedinputbackgroundcolor, NOBOLDCOLOR, NULL, notabs, false,
                    true, 0, prevletter, prevletter2, selectionstart, &V_DrawConsoleSelectedTextPatch);

                for (i = 1; i < CONSOLELINEHEIGHT - 1; i++)
                {
                    const int   yy = CONSOLEINPUTY + i - (CONSOLEHEIGHT - consoleheight);

                    if (yy >= 0)
                        screens[0][yy * SCREENWIDTH + x] = consoleselectedinputbackgroundcolor;
                }
            }
        }
    }

    // draw caret
    if (consoleheight && windowfocused && (!messagetoprint || consoleoverlaymenu))
    {
        if (caretwait < tics)
        {
            showcaret = !showcaret;
            caretwait = tics + CARETBLINKTIME;
        }

        if (showcaret)
        {
            const int   carety = CONSOLEINPUTY - (CONSOLEHEIGHT - consoleheight);
            const int   starty = MAX(carety, 0);
            const int   endy = MIN(carety + CONSOLELINEHEIGHT, SCREENHEIGHT);

            for (int yy = starty; yy < endy; yy++)
            {
                byte    *dest = &screens[0][yy * SCREENWIDTH + x];

                *dest = consolecaretcolor;
                *(dest + 1) = consolecaretcolor;
            }
        }
    }
    else
    {
        showcaret = false;
        caretwait = 0;
    }

    if (inputlen && !colorswatch)
    {
        x += 3;

        // draw any selected text to right of caret
        if (selectionend > caret)
        {
            char    partialinput[sizeof(consoleinput)];

            len = selectionend - selectionstart;
            memcpy(partialinput, consoleinput + selectionstart, len);
            partialinput[len] = '\0';

            if (partialinput[0] != '\0')
            {
                for (i = 1; i < CONSOLELINEHEIGHT - 1; i++)
                {
                    const int   yy = CONSOLEINPUTY + i - (CONSOLEHEIGHT - consoleheight);

                    if (yy >= 0)
                        screens[0][yy * SCREENWIDTH + x - 1] = consoleselectedinputbackgroundcolor;
                }

                x += C_DrawConsoleText(x, CONSOLEINPUTY, partialinput, consoleselectedinputcolor,
                    consoleselectedinputbackgroundcolor, NOBOLDCOLOR, NULL, notabs, false, true,
                    0, prevletter, prevletter2, selectionstart, &V_DrawConsoleSelectedTextPatch);

                for (i = 1; i < CONSOLELINEHEIGHT - 1; i++)
                {
                    const int   yy = CONSOLEINPUTY + i - (CONSOLEHEIGHT - consoleheight);

                    if (yy >= 0)
                        screens[0][yy * SCREENWIDTH + x] = consoleselectedinputbackgroundcolor;
                }
            }
        }

        // draw input text to right of caret
        if (selectionend < inputlen)
        {
            char    partialinput[sizeof(consoleinput)];

            len = inputlen - selectionend;
            memcpy(partialinput, consoleinput + selectionend, len);
            partialinput[len] = '\0';

            C_DrawConsoleText(x, CONSOLEINPUTY, partialinput, consoleinputcolor, NOBACKGROUNDCOLOR,
                NOBOLDCOLOR, NULL, notabs, false, true, 0, prevletter, prevletter2,
                selectionend, &V_DrawConsoleTextPatch);
        }
    }
}

void C_ExecuteInputString(const char *input)
{
    char    *string = M_StringDuplicate(input);
    bool    makesound = false;

    M_StripQuotes(string);

    for (char *cursor = string; cursor && *cursor; )
    {
        char    *next = NULL;
        char    *command = trimleadingwhitespace(cursor);
        bool    inquotes = false;

        for (char *p = cursor; *p; p++)
            if (*p == '"')
                inquotes = !inquotes;
            else if (*p == ';' && !inquotes)
            {
                *p = '\0';
                next = p + 1;
                break;
            }

        if (*command && !C_ExecuteInput(command))
            break;

        if (M_StringStartsWith(command, "toggle"))
            makesound = true;

        cursor = next;
    }

    if (makesound)
        S_StartSound(NULL, sfx_swtchn);

    free(string);
}

static bool C_ValidateInputCommand(const char *input)
{
    const int   length = (int)strlen(input);

    for (int i = 0; *consolecmds[i].name; i++)
    {
        char    cmd[128] = "";

        if (consolecmds[i].type == CT_CHEAT)
        {
            if (consolecmds[i].parameters)
            {
                if (length >= 2 && isdigit((int)input[length - 2]) && isdigit((int)input[length - 1]))
                {
                    char    cheatparm[3] = { input[length - 2], input[length - 1], '\0' };

                    M_StringCopy(cmd, input, sizeof(cmd));
                    cmd[length - 2] = '\0';

                    if (M_StringCompare(cmd, consolecmds[i].name)
                        && length == strlen(cmd) + 2
                        && consolecmds[i].func1(consolecmds[i].name, cheatparm))
                        return true;
                }
            }
            else if (M_StringCompare(input, consolecmds[i].name)
                && consolecmds[i].func1(consolecmds[i].name, ""))
                return true;
        }
        else
        {
            char    parms[255] = "";

            if (sscanf(input, "%127s %254[^\n]", cmd, parms) > 0)
            {
                char            *temp = M_StringDuplicate(parms);
                const size_t    parmslength = strlen(temp);
                bool            valid;

                if (!(parmslength == 2 && temp[0] == '"' && temp[1] == '"')
                    && !M_StringCompare(consolecmds[i].name, "print"))
                    M_StripQuotes(temp);

                valid = ((M_StringCompare(cmd, consolecmds[i].name)
                    || M_StringCompare(cmd, consolecmds[i].altspelling)
                    || M_StringCompare(cmd, consolecmds[i].alternate))
                    && consolecmds[i].func1(consolecmds[i].name, temp)
                    && (consolecmds[i].parameters || !*temp));

                free(temp);

                if (valid)
                    return true;
            }
        }
    }

    if (C_AliasExists(input))
        return true;

    for (int i = 0; *actions[i].action; i++)
        if (M_StringCompare(input, actions[i].action))
            return true;

    return false;
}

bool C_ValidateInput(const char *input)
{
    bool    result;

    validatinginput = true;
    result = C_ValidateInputCommand(input);
    validatinginput = false;
    return result;
}

bool C_ExecuteInput(char *input)
{
    const int   length = (int)strlen(input);

    D_RefreshConsoleSnapshot();

    for (int i = 0; *consolecmds[i].name; i++)
    {
        char    cmd[128] = "";

        if (consolecmds[i].type == CT_CHEAT)
        {
            if (consolecmds[i].parameters)
            {
                if (length >= 2 && length - 2 < (int)sizeof(cmd)
                    && isdigit((int)input[length - 2]) && isdigit((int)input[length - 1]))
                {
                    consolecheatparm[0] = input[length - 2];
                    consolecheatparm[1] = input[length - 1];
                    consolecheatparm[2] = '\0';

                    M_StringCopy(cmd, input, sizeof(cmd));
                    cmd[length - 2] = '\0';

                    if (M_StringCompare(cmd, consolecmds[i].name)
                        && length == strlen(cmd) + 2
                        && consolecmds[i].func1(consolecmds[i].name, consolecheatparm))
                    {
                        if (gamestate == GS_LEVEL)
                        {
                            event_t event = { ev_keyup, 0, 0, 0 };

                            M_StringCopy(consolecheat, cmd, sizeof(consolecheat));
                            ST_Responder(&event);
                            C_HideConsoleAndMenu();
                        }

                        return true;
                    }
                }
            }
            else if (M_StringCompare(input, consolecmds[i].name)
                && consolecmds[i].func1(consolecmds[i].name, ""))
            {
                event_t event = { ev_keyup, 0, 0, 0 };

                M_StringCopy(consolecheat, input, sizeof(consolecheat));
                ST_Responder(&event);
                C_HideConsoleAndMenu();
                return true;
            }
        }
        else
        {
            char    parms[255] = "";

            if (sscanf(input, "%127s %254[^\n]", cmd, parms) > 0)
            {
                char            *temp = M_StringDuplicate(parms);
                const size_t    parmslength = strlen(temp);

                consoleparmsquoted = (parmslength >= 2
                    && (temp[0] == '"' || temp[0] == '\x93') && (temp[parmslength - 1] == '"' || temp[parmslength - 1] == '\x94'));

                if (!(parmslength == 2 && temp[0] == '"' && temp[1] == '"')
                    && !M_StringCompare(consolecmds[i].name, "print"))
                    M_StripQuotes(temp);

                if ((M_StringCompare(cmd, consolecmds[i].name)
                    || M_StringCompare(cmd, consolecmds[i].altspelling)
                    || M_StringCompare(cmd, consolecmds[i].alternate))
                    && consolecmds[i].func1(consolecmds[i].name, temp)
                    && (consolecmds[i].parameters || !*temp))
                {
                    if (!executingalias && !resettingcvar && !togglingcvar && !parsingcfgfile)
                    {
                        if (temp[0] != '\0')
                            C_Input((input[length - 1] == '%' ? "%s %s%" : "%s %s"), cmd, parms);
                        else
                            C_Input("%s%s", cmd, (input[length - 1] == ' ' ? " " : ""));
                    }

                    consolecmds[i].func2(consolecmds[i].name, temp);
                    free(temp);

                    return true;
                }

                free(temp);
            }
        }
    }

    if (C_ExecuteAlias(input))
        return true;

    for (int i = 0; *actions[i].action; i++)
        if (M_StringCompare(input, actions[i].action))
        {
            C_Input("%s", input);

            if (actions[i].func)
            {
                if (consoleactive && actions[i].hideconsole)
                    C_HideConsoleFast();

                actions[i].func();
            }

            return true;
        }

    return false;
}

bool C_Responder(event_t *ev)
{
    int i;
    int len;

    if (ev->type == ev_keyup && (ev->data1 == keyboardconsole || ev->data1 == keyboardconsole2))
    {
        consoleopenedbyconsolekey = false;
        ignoreconsolekey = false;
        consolekeydowntime = 0;
    }

    if ((consoleheight < CONSOLEHEIGHT && consoledirection == -1)
        || (messagetoprint && !consoleoverlaymenu))
        return false;

    len = (int)strlen(consoleinput);

    if (ev->type == ev_keydown)
    {
        static char         currentinput[255];
        int                 key = ev->data1;
        SDL_Keymod          modstate = SDL_GetModState();

        if (key == keyboardconsole || key == keyboardconsole2)
        {
            if (consoleopenedbyconsolekey)
                return true;

            ignoreconsolekey = true;
            C_HideConsole();
            return true;
        }

        if ((key == keyboardscreenshot || key == keyboardscreenshot2)
            && (key == KEY_PRINTSCREEN || gamestate == GS_LEVEL || consoleoverlaymenu))
        {
            V_KeyboardScreenShot(key);
            return true;
        }

        // legacy clipboard shortcuts: CTRL+INSERT, SHIFT+INSERT and SHIFT+DELETE
        if (key == KEY_INSERT && (modstate & (KMOD_CTRL | KMOD_SHIFT)))
        {
            key = ((modstate & KMOD_CTRL) ? 'c' : 'v');
            modstate |= KMOD_CTRL;
        }
        else if (key == KEY_DELETE && (modstate & KMOD_SHIFT) && !(modstate & KMOD_CTRL))
        {
            key = 'x';
            modstate |= KMOD_CTRL;
        }

        switch (key)
        {
            case KEY_BACKSPACE:
                if (selectstart < selectend)
                {
                    // delete selected text
                    C_AddToUndoHistory();

                    for (i = selectend; i < len; i++)
                        consoleinput[selectstart + i - selectend] = consoleinput[i];

                    consoleinput[selectstart + i - selectend] = '\0';
                    caretpos = selectend = selectstart;
                    caretwait = I_GetTimeMS() + CARETBLINKTIME;
                    showcaret = true;
                    inputhistory = -1;
                }
                else if (caretpos > 0)
                {
                    int start = caretpos - 1;

                    // delete word left of caret if CTRL is held, otherwise character left of caret
                    if (modstate & KMOD_CTRL)
                    {
                        start = caretpos;

                        while (start > 0 && consoleinput[start - 1] == ' ')
                            start--;

                        while (start > 0 && consoleinput[start - 1] != ' ')
                            start--;
                    }

                    C_AddToUndoHistory();

                    for (i = caretpos; i <= len; i++)
                        consoleinput[start + i - caretpos] = consoleinput[i];

                    selectend = selectstart = caretpos = start;
                    caretwait = I_GetTimeMS() + CARETBLINKTIME;
                    showcaret = true;
                    inputhistory = -1;
                }

                break;

            case KEY_DELETE:
                if (selectstart < selectend)
                {
                    // delete selected text
                    C_AddToUndoHistory();

                    for (i = selectend; i < len; i++)
                        consoleinput[selectstart + i - selectend] = consoleinput[i];

                    consoleinput[selectstart + i - selectend] = '\0';
                    caretpos = selectend = selectstart;
                    caretwait = I_GetTimeMS() + CARETBLINKTIME;
                    showcaret = true;
                    inputhistory = -1;
                }
                else if (caretpos < len)
                {
                    int end = caretpos + 1;

                    // delete word right of caret if CTRL is held, otherwise character right of caret
                    if (modstate & KMOD_CTRL)
                    {
                        end = caretpos;

                        while (end < len && consoleinput[end] != ' ')
                            end++;

                        while (end < len && consoleinput[end] == ' ')
                            end++;
                    }

                    C_AddToUndoHistory();

                    for (i = end; i <= len; i++)
                        consoleinput[caretpos + i - end] = consoleinput[i];

                    caretwait = I_GetTimeMS() + CARETBLINKTIME;
                    showcaret = true;
                    inputhistory = -1;
                }

                break;

            case KEY_ENTER:
                // validate input
                if (consoleinput[0] != '\0')
                {
                    bool    result = false;

                    if (M_StringStartsWith(consoleinput, "bind ")
                        || M_StringStartsWith(consoleinput, "unbind ")
                        || M_StringStartsWith(consoleinput, "alias "))
                    {
                        if (C_ExecuteInput(consoleinput))
                            result = true;
                    }
                    else
                    {
                        char    *string = M_StringDuplicate(consoleinput);

                        for (char *cursor = string; cursor && *cursor; )
                        {
                            char    *next = strchr(cursor, ';');
                            char    *temp = trimleadingwhitespace(cursor);

                            if (next)
                                *next++ = '\0';

                            if (*temp && C_ExecuteInput(temp))
                                result = true;

                            cursor = next;
                        }

                        free(string);
                    }

                    if (result)
                    {
                        // clear input
                        consoleinput[0] = '\0';
                        caretpos = 0;
                        selectstart = 0;
                        selectend = 0;
                        caretwait = I_GetTimeMS() + CARETBLINKTIME;
                        showcaret = true;
                        undolevels = 0;
                        inputhistory = -1;

                        if (!autoscrolling)
                            C_ScrollToBottom();

                        if (quitcmd)
                        {
                            D_Display();
                            M_QuitResponse('y');
                        }
                    }
                }
                else
                    C_HideConsole();

                break;

            case KEY_LEFTARROW:
                // move caret left
                if (caretpos > 0)
                {
                    int pos = caretpos - 1;

                    // move left by a word if CTRL is held
                    if (modstate & KMOD_CTRL)
                    {
                        pos = caretpos;

                        while (pos > 0 && consoleinput[pos - 1] == ' ')
                            pos--;

                        while (pos > 0 && consoleinput[pos - 1] != ' ')
                            pos--;
                    }

                    if (modstate & KMOD_SHIFT)
                    {
                        caretpos = pos;
                        caretwait = I_GetTimeMS() + CARETBLINKTIME;
                        showcaret = true;

                        if (selectstart <= caretpos)
                            selectend = caretpos;
                        else
                            selectstart = caretpos;
                    }
                    else
                    {
                        if (selectstart < selectend)
                            caretpos = selectend = selectstart;
                        else
                            selectstart = selectend = caretpos = pos;

                        caretwait = I_GetTimeMS() + CARETBLINKTIME;
                        showcaret = true;
                    }
                }
                else if (!(modstate & KMOD_SHIFT))
                    caretpos = selectend = selectstart = 0;

                break;

            case KEY_RIGHTARROW:
                // move caret right
                if (caretpos < len)
                {
                    int pos = caretpos + 1;

                    // move right by a word if CTRL is held
                    if (modstate & KMOD_CTRL)
                    {
                        pos = caretpos;

                        while (pos < len && consoleinput[pos] != ' ')
                            pos++;

                        while (pos < len && consoleinput[pos] == ' ')
                            pos++;
                    }

                    if (modstate & KMOD_SHIFT)
                    {
                        caretwait = I_GetTimeMS() + CARETBLINKTIME;
                        showcaret = true;
                        caretpos = pos;

                        if (selectend >= caretpos)
                            selectstart = caretpos;
                        else
                            selectend = caretpos;
                    }
                    else
                    {
                        if (selectstart < selectend)
                            caretpos = selectstart = selectend;
                        else
                            selectstart = selectend = caretpos = pos;

                        caretwait = I_GetTimeMS() + CARETBLINKTIME;
                        showcaret = true;
                    }
                }
                else if (!(modstate & KMOD_SHIFT))
                    caretpos = selectend = selectstart = len;

                break;

            case KEY_HOME:
                if ((outputhistory != -1 || !caretpos) && (outputhistory || outputhistoryoffset)
                    && C_CanScrollOutput())
                {
                    if (smoothtransitions)
                    {
                        const int   startpos = (autoscrolling ? autoscrollpos :
                                        MAX(0, (C_GetCurrentTopRow() + 1) * CONSOLELINEHEIGHT - scrolloffset));

                        if (!autoscrolling)
                            autoscrolltime = I_GetTimeMS();

                        autoscrollpos = startpos;
                        autoscrolltotop = true;
                        autoscrolltargeted = false;
                        autoscrolling = true;
                    }
                    else
                        C_ScrollToTop();        // scroll to top
                }
                else if (caretpos > 0)
                {
                    // move caret to start
                    selectend = ((modstate & KMOD_SHIFT) ? caretpos : 0);
                    caretpos = selectstart = 0;
                    caretwait = I_GetTimeMS() + CARETBLINKTIME;
                    showcaret = true;
                }

                break;

            case KEY_END:
                if (caretpos < len)
                {
                    // move caret to end
                    selectstart = ((modstate & KMOD_SHIFT) ? caretpos : len);
                    caretpos = selectend = len;
                    caretwait = I_GetTimeMS() + CARETBLINKTIME;
                    showcaret = true;
                }
                else if ((outputhistory != -1 || (autoscrolling && autoscrolltotop)) && C_CanScrollOutput())
                    C_ScrollToNewOutput();      // scroll to bottom

                break;

            case KEY_TAB:
                // autocomplete
                if (!len || (caretpos > 0
                    && (caretpos == len || !isalnum((unsigned char)consoleinput[caretpos]))))
                {
                    char    buffer[255];
                    char    rest[255];
                    char    *tail = rest;
                    int     newcaret;

                    M_StringCopy(buffer, consoleinput, MIN((size_t)caretpos + 1, sizeof(buffer)));
                    M_StringCopy(rest, consoleinput + caretpos, sizeof(rest));

                    if (C_Autocomplete(buffer, sizeof(buffer), &newcaret, (modstate & KMOD_SHIFT)))
                    {
                        if (newcaret > 0 && buffer[newcaret - 1] == ' ' && *tail == ' ')
                            tail++;

                        if (newcaret + strlen(tail) < sizeof(consoleinput))
                        {
                            C_AddToUndoHistory();
                            M_StringCopy(consoleinput, buffer, sizeof(consoleinput));
                            M_StringCopy(consoleinput + newcaret, tail, sizeof(consoleinput) - newcaret);
                            caretpos = selectstart = selectend = newcaret;
                            caretwait = I_GetTimeMS() + CARETBLINKTIME;
                            showcaret = true;
                            return true;
                        }
                    }
                }

                break;

            case KEY_UPARROW:
                if ((modstate & KMOD_CTRL) && !topofconsole && C_CanScrollOutput() && scrollbardrawn)
                {
                    // scroll output up
                    scrollspeed = MIN(scrollspeed + 4, TICRATE * 8);
                    C_ScrollOutput(-scrollspeed / TICRATE);
                }
                else
                {
                    // previous input
                    if (inputhistory == -1)
                        M_StringCopy(currentinput, consoleinput, sizeof(currentinput));

                    for (i = (inputhistory == -1 ? numconsolestrings : inputhistory) - 1; i >= 0; i--)
                        if (console[i].stringtype == inputstring
                            && !M_StringCompare(consoleinput, console[i].string)
                            && C_TextWidth(console[i].string, NULL, false, true) <= CONSOLEINPUTPIXELWIDTH)
                        {
                            inputhistory = i;
                            M_StringCopy(consoleinput, console[i].string, sizeof(consoleinput));
                            caretpos = selectstart = selectend = (int)strlen(consoleinput);
                            caretwait = I_GetTimeMS() + CARETBLINKTIME;
                            showcaret = true;
                            break;
                        }
                }

                break;

            case KEY_DOWNARROW:
                if ((modstate & KMOD_CTRL) && outputhistory != -1 && scrollbardrawn)
                {
                    // scroll output down
                    scrollspeed = MIN(scrollspeed + 4, TICRATE * 8);
                    C_ScrollOutput(scrollspeed / TICRATE);
                }
                else
                {
                    // next input
                    if (inputhistory != -1)
                    {
                        for (i = inputhistory + 1; i < numconsolestrings; i++)
                            if (console[i].stringtype == inputstring
                                && !M_StringCompare(consoleinput, console[i].string)
                                && C_TextWidth(console[i].string, NULL, false, true) <= CONSOLEINPUTPIXELWIDTH)
                            {
                                inputhistory = i;
                                M_StringCopy(consoleinput, console[i].string, sizeof(consoleinput));
                                break;
                            }

                        if (i == numconsolestrings)
                        {
                            inputhistory = -1;
                            M_StringCopy(consoleinput, currentinput, sizeof(consoleinput));
                        }

                        caretpos = selectstart = selectend = (int)strlen(consoleinput);
                        caretwait = I_GetTimeMS() + CARETBLINKTIME;
                        showcaret = true;
                    }
                }

                break;

            case KEY_PAGEUP:
                // scroll output up
                if (!topofconsole && C_CanScrollOutput() && scrollbardrawn)
                {
                    scrollspeed = MIN(scrollspeed + 4, TICRATE * 8);
                    C_ScrollOutput(-scrollspeed / TICRATE);
                }

                break;

            case KEY_PAGEDOWN:
                // scroll output down
                if (outputhistory != -1 && scrollbardrawn)
                {
                    scrollspeed = MIN(scrollspeed + 4, TICRATE * 8);
                    C_ScrollOutput(scrollspeed / TICRATE);
                }

                break;

            case KEY_ESCAPE:
                // close console
                keydown = KEY_ESCAPE;
                C_HideConsole();
                break;

            case 'a':
                // select all text
                if (modstate & KMOD_CTRL)
                {
                    selectstart = 0;
                    selectend = caretpos = len;
                }

                break;

            case 'c':
                // copy selected text to clipboard
                if ((modstate & KMOD_CTRL) && selectstart < selectend)
                {
                    char    *temp = M_SubString(consoleinput, selectstart, (size_t)selectend - selectstart);

                    SDL_SetClipboardText(temp);
                    free(temp);
                }

                break;

            case 'v':
                // paste text from clipboard
                if (modstate & KMOD_CTRL)
                {
                    char    buffer[255];
                    char    *temp1 = M_SubString(consoleinput, 0, selectstart);
                    char    *temp2 = M_SubString(consoleinput, selectend, (size_t)len - selectend);
                    char    *clipboard = SDL_GetClipboardText();
                    char    *dest = clipboard;

                    for (const char *src = clipboard; *src; src++)
                        if ((unsigned char)*src >= CONSOLEFONTSTART && *src != 127)
                            *dest++ = *src;

                    *dest = '\0';

                    M_snprintf(buffer, sizeof(buffer), "%s%s%s", temp1, clipboard, temp2);
                    M_StringReplaceAll(buffer, "(null)", "", true);

                    if (C_TextWidth(buffer, NULL, false, true) <= CONSOLEINPUTPIXELWIDTH)
                    {
                        C_AddToUndoHistory();
                        M_StringCopy(consoleinput, buffer, sizeof(consoleinput));
                        selectstart += (int)strlen(clipboard);
                        selectend = caretpos = selectstart;
                    }

                    free(temp1);
                    free(temp2);
                    SDL_free(clipboard);
                }

                break;

            case 'x':
                // cut selected text to clipboard
                if ((modstate & KMOD_CTRL) && selectstart < selectend)
                {
                    char    *temp = M_SubString(consoleinput, selectstart, (size_t)selectend - selectstart);

                    C_AddToUndoHistory();
                    SDL_SetClipboardText(temp);
                    free(temp);

                    for (i = selectend; i < len; i++)
                        consoleinput[selectstart + i - selectend] = consoleinput[i];

                    consoleinput[selectstart + i - selectend] = '\0';
                    caretpos = selectend = selectstart;
                    caretwait = I_GetTimeMS() + CARETBLINKTIME;
                    showcaret = true;
                }

                break;

            case 'y':
            case 'z':
                if (modstate & KMOD_CTRL)
                {
                    // redo (CTRL+Y or CTRL+SHIFT+Z)
                    if (key == 'y' || (modstate & KMOD_SHIFT))
                    {
                        if (undolevels < maxundolevels)
                        {
                            M_StringCopy(consoleinput, undohistory[undolevels].input, sizeof(consoleinput));
                            caretpos = undohistory[undolevels].caretpos;
                            selectstart = undohistory[undolevels].selectstart;
                            selectend = undohistory[undolevels++].selectend;
                        }
                    }
                    // undo
                    else if (undolevels)
                    {
                        M_StringCopy(consoleinput, undohistory[--undolevels].input, sizeof(consoleinput));
                        caretpos = undohistory[undolevels].caretpos;
                        selectstart = undohistory[undolevels].selectstart;
                        selectend = undohistory[undolevels].selectend;
                    }
                }

                break;
        }
    }
    else if (ev->type == ev_keyup)
    {
        keydown = 0;
        scrollspeed = TICRATE;
        return false;
    }
    else if (ev->type == ev_textinput)
    {
        const unsigned char ch = (unsigned char)ev->data1;
        char                *temp = NULL;
        const bool          singlecommand = (M_StringStartsWith(consoleinput, "bind ")
                                    || M_StringStartsWith(consoleinput, "unbind ")
                                    || M_StringStartsWith(consoleinput, "alias "));

        if (ch == ';' && !singlecommand)
        {
            char    buffer[255];
            char    *temp1 = M_SubString(consoleinput, 0, selectstart);
            char    *temp2 = M_SubString(consoleinput, selectend, (size_t)len - selectend);
            int     pos = (int)strlen(temp1);

            while (pos > 0 && isspace((unsigned char)temp1[pos - 1]))
                temp1[--pos] = '\0';

            M_snprintf(buffer, sizeof(buffer), "%s; %s", temp1, temp2);

            if (C_TextWidth(buffer, NULL, false, true) <= CONSOLEINPUTPIXELWIDTH)
            {
                C_AddToUndoHistory();
                M_StringCopy(consoleinput, buffer, sizeof(consoleinput));
                caretpos = selectstart = selectend = pos + 2;
                caretwait = I_GetTimeMS() + CARETBLINKTIME;
                showcaret = true;
                inputhistory = -1;
            }

            free(temp1);
            free(temp2);
        }
        else if (ch >= CONSOLEFONTSTART
                && ch != keyboardconsole
                && ch != keyboardconsole2
                && C_TextWidth(consoleinput, NULL, false, true)
                    + (ch == ' ' ? spacewidth : LITTLESHORT(consolefont[ch - CONSOLEFONTSTART]->width))
                    - (selectstart < selectend ? C_TextWidth((temp = M_SubString(consoleinput, selectstart,
                    (size_t)selectend - selectstart)), NULL, false, true) : 0) <= CONSOLEINPUTPIXELWIDTH)
        {
            C_AddToUndoHistory();

            if (selectstart < selectend)
            {
                // replace selected text with a character
                consoleinput[selectstart] = ch;

                for (i = selectend; i < len; i++)
                    consoleinput[selectstart + i - selectend + 1] = consoleinput[i];

                consoleinput[selectstart + i - selectend + 1] = '\0';
                caretpos = selectstart + 1;
            }
            else
            {
                // insert a character
                consoleinput[len + 1] = '\0';

                for (i = len; i > caretpos; i--)
                    consoleinput[i] = consoleinput[i - 1];

                consoleinput[caretpos++] = ch;
            }

            selectstart = selectend = caretpos;
            caretwait = I_GetTimeMS() + CARETBLINKTIME;
            showcaret = true;
            inputhistory = -1;
        }

        free(temp);
    }
    else if (ev->type == ev_mouse)
    {
        static bool selectingwithmouse;
        static bool leftbuttondown;
        static bool doubleclickselection;
        static int  consoleedgedragstart;
        static int  consoleedgedragdirection;
        static bool consoleedgedragfullscreen;

        if ((ev->data1 & MOUSE_LEFTBUTTON) && (usingmouse || draggingconsoleedge) && !consoleignoreleftbutton)
        {
            const int   x = (ev->data2 - (vid_widescreen ? 0 : MAXWIDESCREENDELTA)) * 2;
            const int   y = ev->data3 * 2;
            const int   ysub = (ev->data5 ? ev->data5 : y * 16);
            const bool  newleftbuttonpress = !leftbuttondown;
            static int  mouseselectanchor;
            static int  consoleedgedragoffset;

            leftbuttondown = true;

            if (draggingconsoleedge)
            {
                const int   oldconsoleheight = consoleheight;

                C_UpdateOpenConsoleDrag(ysub / 16 - consoleedgedragoffset);

                if (consoleheight > oldconsoleheight)
                    consoleedgedragdirection = 1;
                else if (consoleheight < oldconsoleheight)
                    consoleedgedragdirection = -1;

                return true;
            }

            // dragging console scrollbar thumb
            if (dragconsolescrollbaractive && scrollbardrawn)
            {
                const int   totalrows = MAX(1, numvisibleconsolerows + (numvisibleconsolerows > 0));
                const int   visiblerows = MIN(C_GetScrollbarRows(), totalrows);
                const int   scrollrange = MAX(0, totalrows - visiblerows);
                const int   facetravel = MAX(0, scrollbartrackheight - scrollbarfaceheight);

                if (C_CanScrollOutput())
                {
                    const int64_t   maxposition = (int64_t)scrollrange * CONSOLELINEHEIGHT;
                    int64_t         targetposition = (facetravel > 0 ? dragconsolescrollstartposition
                                        + (int64_t)(ysub - dragconsolescrollbarpointeroffset) * maxposition
                                        / (facetravel * 16) : 0);
                    int             position;

                    targetposition = BETWEEN64(0, targetposition, maxposition);

                    if (targetposition != dragconsolescrolltargetposition)
                        dragconsolescrollbarmoved = true;

                    dragconsolescrolltargetposition = targetposition;

                    if ((position = (int)(targetposition / CONSOLELINEHEIGHT)) >= scrollrange)
                        C_ScrollToBottom();
                    else
                    {
                        C_GetHistoryPositionForVisibleRow(position - 1, &outputhistory, &outputhistoryoffset);
                        scrolloffset = -(int)(targetposition % CONSOLELINEHEIGHT);
                    }
                }

                return true;
            }

            if (doubleclickselection)
                return true;

            if (smoothtransitions && newleftbuttonpress
                && ((y >= consoleheight && y <= consoleheight + 4) || C_PointOnConsoleBranding(x, y)))
            {
                draggingconsoleedge = true;
                consoleedgedragstart = consoleheight;
                consoleedgedragfullscreen = consolefullscreen;
                consoleedgedragdirection = 0;
                consoleedgedragoffset = ysub / 16 - consoleheight;
                consoledirection = 0;
                return true;
            }

            if (selectingwithmouse && len && y >= CONSOLEINPUTY - 2 && y < CONSOLEINPUTY + CONSOLELINEHEIGHT)
            {
                for (i = 0; i < len; i++)
                {
                    char    *temp1 = M_SubString(consoleinput, 0, i);
                    char    *temp2 = M_SubString(consoleinput, i, 1);

                    if (x <= CONSOLEINPUTX + C_TextWidth(temp1, NULL, false, true)
                        + C_TextWidth(temp2, NULL, false, true) / 2)
                    {
                        free(temp1);
                        free(temp2);
                        break;
                    }

                    free(temp1);
                    free(temp2);
                }

                if ((caretpos = i) >= mouseselectanchor)
                {
                    selectstart = mouseselectanchor;
                    selectend = caretpos;
                }
                else
                {
                    selectstart = caretpos;
                    selectend = mouseselectanchor;
                }

                caretwait = I_GetTimeMS() + CARETBLINKTIME;
                showcaret = true;
                return true;
            }

            // hide console
            if (!consolefullscreen && y >= SCREENHEIGHT / 2 && (gamestate == GS_LEVEL || consoleoverlaymenu))
            {
                C_HideConsole();
                M_UpdateOpenConsoleEdge(y);
            }

            // move caret
            else if (len && y >= CONSOLEINPUTY - 2 && y < CONSOLEINPUTY + CONSOLELINEHEIGHT)
            {
                const uint64_t  clicktime = I_GetTimeMS();
                static int      inputclickcount;

                for (i = 0; i < len; i++)
                {
                    char    *temp1 = M_SubString(consoleinput, 0, i);
                    char    *temp2 = M_SubString(consoleinput, i, 1);

                    if (x <= CONSOLEINPUTX + C_TextWidth(temp1, NULL, false, true)
                        + C_TextWidth(temp2, NULL, false, true) / 2)
                    {
                        free(temp1);
                        free(temp2);
                        break;
                    }

                    free(temp1);
                    free(temp2);
                }

                if (newleftbuttonpress)
                {
                    static uint64_t lastinputclicktime;
                    static int      lastinputclickx;
                    static int      lastinputclicky;

                    if (lastinputclicktime
                        && clicktime - lastinputclicktime <= CONSOLEINPUTDOUBLECLICKTIME
                        && x >= lastinputclickx - CONSOLEINPUTDOUBLECLICKDISTANCE
                        && x <= lastinputclickx + CONSOLEINPUTDOUBLECLICKDISTANCE
                        && y >= lastinputclicky - CONSOLEINPUTDOUBLECLICKDISTANCE
                        && y <= lastinputclicky + CONSOLEINPUTDOUBLECLICKDISTANCE)
                        inputclickcount++;
                    else
                        inputclickcount = 1;

                    lastinputclicktime = clicktime;
                    lastinputclickx = x;
                    lastinputclicky = y;
                }

                if (newleftbuttonpress && inputclickcount >= 3)
                {
                    selectstart = 0;
                    caretpos = selectend = len;
                    caretwait = clicktime + CARETBLINKTIME;
                    showcaret = true;
                    selectingwithmouse = false;
                    doubleclickselection = true;
                    return true;
                }

                if (newleftbuttonpress && inputclickcount == 2)
                {
                    int wordstart = i;
                    int wordend = i;

                    if (wordstart == len && wordstart > 0)
                        wordstart = --wordend;

                    if (isspace((unsigned char)consoleinput[wordstart]))
                    {
                        while (wordstart > 0 && isspace((unsigned char)consoleinput[wordstart - 1]))
                            wordstart--;

                        while (wordend < len && isspace((unsigned char)consoleinput[wordend]))
                            wordend++;

                        if (wordend - wordstart >= 2)
                        {
                            selectstart = wordstart;
                            caretpos = selectend = wordend;
                        }
                        else
                            selectstart = caretpos = selectend = i;
                    }
                    else
                    {
                        if (!isalnum((unsigned char)consoleinput[wordstart])
                            && consoleinput[wordstart] != '_'
                            && wordstart > 0
                            && (isalnum((unsigned char)consoleinput[wordstart - 1]) || consoleinput[wordstart - 1] == '_'))
                        {
                            wordstart--;
                            wordend = wordstart;
                        }

                        if (isalnum((unsigned char)consoleinput[wordstart]) || consoleinput[wordstart] == '_')
                        {
                            while (wordstart > 0
                                && (isalnum((unsigned char)consoleinput[wordstart - 1]) || consoleinput[wordstart - 1] == '_'))
                                wordstart--;

                            while (wordend < len
                                && (isalnum((unsigned char)consoleinput[wordend]) || consoleinput[wordend] == '_'))
                                wordend++;

                            selectstart = wordstart;
                            caretpos = selectend = wordend;
                        }
                        else
                            selectstart = caretpos = selectend = i;
                    }

                    caretwait = clicktime + CARETBLINKTIME;
                    showcaret = true;
                    selectingwithmouse = false;
                    doubleclickselection = true;
                    return true;
                }

                if (caretpos != i)
                {
                    caretwait = I_GetTimeMS() + CARETBLINKTIME;
                    showcaret = true;
                }

                caretpos = i;
                mouseselectanchor = i;
                selectstart = i;
                selectend = i;
                selectingwithmouse = true;
            }
            else if (scrollbardrawn && x >= CONSOLESCROLLBARX - 1 && x <= CONSOLESCROLLBARX + CONSOLESCROLLBARWIDTH)
            {
                // click inside scrollbar: start dragging if on face
                if (y >= scrollbarfacestart && y <= scrollbarfaceend)
                {
                    const int   totalrows = MAX(1, numvisibleconsolerows + (numvisibleconsolerows > 0));
                    const int   visiblerows = MIN(C_GetScrollbarRows(), totalrows);
                    const int   scrollrange = MAX(0, totalrows - visiblerows);
                    const int   maxposition = scrollrange * CONSOLELINEHEIGHT;
                    const int   startposition = BETWEEN(0, (C_GetCurrentTopRow() + 1) * CONSOLELINEHEIGHT - scrolloffset,
                                    maxposition);

                    dragconsolescrollbaractive = true;
                    dragconsolescrollbarmoved = false;
                    autoscrolling = false;
                    dragconsolescrollbarpointeroffset = ysub;
                    dragconsolescrollstartposition = startposition;
                    dragconsolescrolltargetposition = startposition;

                    return true;
                }
                else
                {
                    // scroll output up
                    if (y < scrollbarfacestart)
                        C_ScrollOutput(-scrollspeed / TICRATE);

                    // scroll output down
                    else if (y > scrollbarfaceend && y <= scrollbartrackheight)
                        C_ScrollOutput(scrollspeed / TICRATE);
                }
            }
        }
        else
        {
            // left button released: stop mouse selection
            if (!(ev->data1 & MOUSE_LEFTBUTTON))
            {
                consoleignoreleftbutton = false;

                if (draggingconsoleedge)
                {
                    const int   halfheight = CONSOLEHALFHEIGHT;
                    const int   middlebandtop = halfheight - CONSOLEDRAGDELTA;

                    draggingconsoleedge = false;

                    if (consoleedgedragstart <= halfheight + CONSOLEDRAGDELTA)
                    {
                        if (consoleedgedragdirection < 0 || consoleheight <= middlebandtop)
                        {
                            C_HideConsole();
                            M_ShowConsoleEdgeOnClose(ev->data3);
                        }
                        else if (consoleedgedragdirection > 0)
                        {
                            consolefullscreen = true;
                            consoleheight = MAX(1, consoleheight);
                            consoledirection = 1;
                            showcaret = true;
                            caretwait = 0;
                            C_PlayConsoleSound();
                        }
                        else
                            consolefullscreen = consoleedgedragfullscreen;
                    }
                    else if (consoleedgedragdirection < 0)
                    {
                        if (consoleheight > SCREENHEIGHT / 2 && (gamestate != GS_TITLESCREEN || menuactive || messagetoprint))
                        {
                            consolefullscreen = true;
                            consoleshrinktohalf = true;
                            consoleheight = MAX(1, consoleheight);
                            consoledirection = 1;
                            showcaret = true;
                            caretwait = 0;
                            C_PlayConsoleSound();
                        }
                        else
                        {
                            C_HideConsole();
                            M_ShowConsoleEdgeOnClose(ev->data3);
                        }
                    }
                    else
                    {
                        consolefullscreen = true;
                        consoleheight = MAX(1, consoleheight);
                        consoledirection = 1;
                        showcaret = true;
                        caretwait = 0;

                        if (consoleedgedragdirection > 0)
                            C_PlayConsoleSound();
                    }
                }

                leftbuttondown = false;
                selectingwithmouse = false;

                if (dragconsolescrollbaractive && C_CanScrollOutput())
                {
                    const int       totalrows = MAX(1, numvisibleconsolerows + (numvisibleconsolerows > 0));
                    const int       visiblerows = MIN(CONSOLELINES, totalrows);
                    const int       scrollrange = MAX(0, totalrows - visiblerows);
                    const int       remainder = (int)(dragconsolescrolltargetposition % CONSOLELINEHEIGHT);
                    const int       position = MIN((int)(dragconsolescrolltargetposition / CONSOLELINEHEIGHT),
                                        scrollrange);

                    if (position >= scrollrange)
                        C_ScrollToBottom();
                    else
                    {
                        C_GetHistoryPositionForVisibleRow(position - 1, &outputhistory, &outputhistoryoffset);
                        scrolloffset = -remainder;
                        scrolloffsetheld = !!remainder;
                        scrollbarshadowheld = dragconsolescrollbarmoved;
                        scrolloffsetheldhistory = outputhistory;
                        scrolloffsetheldoffset = outputhistoryoffset;
                    }
                }

                dragconsolescrollbaractive = false;
                dragconsolescrollbarmoved = false;
                dragconsolescrolltargetposition = 0;
                doubleclickselection = false;
            }

            // hide console with right button
            if (ev->data1 & MOUSE_RIGHTBUTTON)
                C_HideConsole();
        }
    }
    else if (ev->type == ev_mousewheel && scrollbardrawn)
    {
        // scroll output up
        if (ev->data2 > 0)
        {
            if (!topofconsole && C_CanScrollOutput())
                C_ScrollOutput(-1);
        }

        // scroll output down
        else if (ev->data2 < 0)
        {
            if (outputhistory != -1)
                C_ScrollOutput(1);
        }
    }
    else if (ev->type == ev_controller)
    {
        // hide console
        if (((controllerbuttons & controllerconsole)
            || (controllerbuttons & CONTROLLER_B)) && controllerwait < I_GetTime())
        {
            controllerwait = I_GetTime() + 2;
            C_HideConsole();
        }

        // scroll output up
        else if ((controllerthumbLY < 0
            || controllerthumbRY < 0
            || (controllerbuttons & CONTROLLER_DPAD_UP)) && controllerwait < I_GetTime())
        {
            controllerwait = I_GetTime() + 2;

            if (!topofconsole && C_CanScrollOutput())
                C_ScrollOutput(-1);
        }

        // scroll output down
        else if ((controllerthumbLY > 0
            || controllerthumbRY > 0
            || (controllerbuttons & CONTROLLER_DPAD_DOWN)) && controllerwait < I_GetTime())
        {
            controllerwait = I_GetTime() + 2;

            if (outputhistory != -1)
                C_ScrollOutput(1);
        }
    }

    return true;
}

#if defined(_WIN32)
#if defined(_UCRT)
#define MINGWRUNTIME    "UCRT"
#else
#define MINGWRUNTIME    "MSVCRT"
#endif

void C_PrintCompileDate(void)
{
    char    shortmonthname[4] = "";
    int     minute, hour, day, year;

    if (sscanf(__DATE__, "%3s %2d %4d", shortmonthname, &day, &year) == 3
        && sscanf(__TIME__, "%02d:%02d:%*d", &hour, &minute) == 2)
    {
        const char  shortmonthnames[] = "JanFebMarAprMayJunJulAugSepOctNovDec";
        const int   month = (int)(strstr(shortmonthnames, shortmonthname) - shortmonthnames) / 3;

        if (timeformat == timeformat_military)
            C_Output("This %i-bit " ITALICS("%s") " app of " ITALICS("%s")
                " was built with love by %s at %i:%02i on %s, %s %i, %i somewhere in %s.",
                8 * (int)sizeof(intptr_t), WINDOWS, DOOMRETRO_NAMEANDVERSIONSTRING, DOOMRETRO_CREATOR,
                hour, minute, dayofweek(day, month + 1, year), monthnames[month], day, year, DOOMRETRO_HOMEOFCREATOR);
        else
            C_Output("This %i-bit " ITALICS("%s") " app of " ITALICS("%s")
                " was built with love by %s at %i:%02i%s on %s, %s %i, %i somewhere in %s.",
                8 * (int)sizeof(intptr_t), WINDOWS, DOOMRETRO_NAMEANDVERSIONSTRING, DOOMRETRO_CREATOR,
                (hour ? hour - 12 * (hour > 12) : 12), minute, (hour < 12 ? "(AM)" : "(PM)"),
                dayofweek(day, month + 1, year), monthnames[month], day, year, DOOMRETRO_HOMEOFCREATOR);
    }

#if defined(__INTEL_LLVM_COMPILER)
    C_Output("It was compiled using v%i.%i.%i of the " ITALICS("Intel C++ Compiler."),
        __INTEL_LLVM_COMPILER / 10000, (__INTEL_LLVM_COMPILER / 100) % 100, __INTEL_LLVM_COMPILER % 100);
#elif defined(__INTEL_COMPILER)
    C_Output("It was compiled using the " ITALICS("Intel C++ Compiler Classic."));
#elif defined(__clang__) && defined(__apple_build_version__)
    C_Output("It was compiled using Apple Clang v%i.%i.%i (build %i).",
        __clang_major__, __clang_minor__, __clang_patchlevel__, __apple_build_version__);
#elif defined(__clang__) && defined(__MINGW64_VERSION_MAJOR)
    C_Output("It was compiled using " ITALICS("Clang v%i.%i.%i") " and " ITALICS("MinGW-w64 v%i.%i") " (%s).",
        __clang_major__, __clang_minor__, __clang_patchlevel__,
        __MINGW64_VERSION_MAJOR, __MINGW64_VERSION_MINOR, MINGWRUNTIME);
#elif defined(__clang__)
    C_Output("It was compiled using " ITALICS("Clang v%i.%i.%i."),
        __clang_major__, __clang_minor__, __clang_patchlevel__);
#elif defined(__GNUC__) && defined(__MINGW64_VERSION_MAJOR)
    C_Output("It was compiled using " ITALICS("GCC v%i.%i.%i") " and " ITALICS("MinGW-w64 v%i.%i") " (%s).",
        __GNUC__, __GNUC_MINOR__, __GNUC_PATCHLEVEL__,
        __MINGW64_VERSION_MAJOR, __MINGW64_VERSION_MINOR, MINGWRUNTIME);
#elif defined(__GNUC__)
    C_Output("It was compiled using " ITALICS("GCC v%i.%i.%i."),
        __GNUC__, __GNUC_MINOR__, __GNUC_PATCHLEVEL__);
#elif defined(_MSC_FULL_VER) && defined(_MSC_BUILD)
    if (_MSC_BUILD)
        C_Output("It was compiled using v%i.%02i.%i.%i of the " ITALICS("Microsoft C/C++ Optimizing Compiler."),
            _MSC_FULL_VER / 10000000, (_MSC_FULL_VER % 10000000) / 100000, _MSC_FULL_VER % 100000, _MSC_BUILD);
    else
        C_Output("It was compiled using v%i.%02i.%i of the " ITALICS("Microsoft C/C++ Optimizing Compiler."),
            _MSC_FULL_VER / 10000000, (_MSC_FULL_VER % 10000000) / 100000, _MSC_FULL_VER % 100000);
#endif
}
#endif

void C_PrintSDLVersions(void)
{
    C_Output(ITALICS("%s") " is using v%i.%i.%i of the " ITALICS("SDL (Simple DirectMedia Layer)") " library.",
        DOOMRETRO_NAME, SDL_MAJOR_VERSION, SDL_MINOR_VERSION, SDL_PATCHLEVEL);

    C_Output("It is also using v%i.%i.%i of the " ITALICS("SDL_mixer") " library.",
        SDL_MIXER_MAJOR_VERSION, SDL_MIXER_MINOR_VERSION, SDL_MIXER_PATCHLEVEL);
}
