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

#define _USE_MATH_DEFINES

#include <ctype.h>
#include <math.h>

#include "am_map.h"
#include "c_cmds.h"
#include "c_console.h"
#include "d_deh.h"
#include "d_main.h"
#include "d_options.h"
#include "doomstat.h"
#include "g_game.h"
#include "hu_stuff.h"
#include "i_colors.h"
#include "i_controller.h"
#include "i_swap.h"
#include "i_system.h"
#include "i_timer.h"
#include "m_bbox.h"
#include "m_config.h"
#include "m_menu.h"
#include "m_misc.h"
#include "p_local.h"
#include "st_stuff.h"
#include "v_screenshots.h"
#include "v_video.h"

// Automap wall priorities
#define SECRETPRIORITY         10
#define WALLPRIORITY            9
#define DOORPRIORITY            8
#define CDWALLPRIORITY          7
#define FDWALLPRIORITY          6
#define TELEPORTERPRIORITY      5
#define TSWALLPRIORITY          4
#define ALLMAPWALLPRIORITY      3
#define ALLMAPCDWALLPRIORITY    2
#define ALLMAPFDWALLPRIORITY    1

static byte playercolor;
static byte thingcolor;
static byte bloodsplatcolor;
static byte corpsecolor;
static byte bluekeycolor;
static byte redkeycolor;
static byte yellowkeycolor;
static byte markcolor;
static byte backcolor;
static byte pathcolor;
static byte gridcolor;

static byte wallcolor;
static byte bluedoorcolor;
static byte reddoorcolor;
static byte yellowdoorcolor;
static byte secretcolor;
static byte allmapwallcolor;
static byte teleportercolor;
static byte fdwallcolor;
static byte allmapfdwallcolor;
static byte cdwallcolor;
static byte allmapcdwallcolor;
static byte tswallcolor;
static byte *am_crosshaircolor2;

typedef struct
{
    mpoint_t    a, b;
    byte        color;
    void        (*putdot)(int, int, const byte *);
    int         next;
} am_wallline_t;

static am_wallline_t    *walllines;
static int              maxwalllines;
static int              numwalllines;
static int              wallheads[SECRETPRIORITY + 1];
static int              walltails[SECRETPRIORITY + 1];

// scale on entry
// [BH] changed to initial zoom level of E1M1: Hangar so each map zoom level is consistent
#define INITSCALEMTOF           125114

#define MINIMAPHEIGHT           90
#define MINIMAPWIDTH            (MINIMAPHEIGHT * 6 / 5)
#define MINIMAPBORDER           2
#define MINIMAPSCALE            ((fixed_t)((int64_t)INITSCALEMTOF * FRACUNIT / (FRACUNIT * 7 / 10)))
#define MINIMAPMINSCALE         (MINIMAPSCALE / 4)
#define MINIMAPMAXSCALE         (MINIMAPSCALE * 2)

// minimum scale needed to use big dots for solid walls
#define USEHIGHBIGDOTS          (FRACUNIT * 3 / 2)
#define USELOWBIGDOTS           (USEHIGHBIGDOTS * 3)

// how much the automap moves window per tic in map coordinates
// moves 140 pixels in 1 second
#define F_PANINC                (8 << speedtoggle)

// how much zoom-in per tic
// goes to 2x in 1 second
#define M_ZOOMIN                (fixed_t)((uint64_t)FRACUNIT * (1.0 + F_PANINC / 100.0))

// how much zoom-out per tic
// pulls out to 0.5x in 1 second
#define M_ZOOMOUT               (fixed_t)((uint64_t)FRACUNIT / (1.0 + F_PANINC / 100.0))

#define PLAYERRADIUS            (16 * (1 << MAPBITS))
#define MODERNARROWPATHANCHOR   -29491
#define VANILLAARROWPATHANCHOR  -57275

#define MODERNPLAYERARROWLINES  4
#define VANILLAPLAYERARROWLINES 8
#define CHEATPLAYERARROWLINES   19

#define BLOODSPLATWIDTH         (((12 << FRACBITS) >> FRACTOMAPBITS) / 4)

#define MINBREADCRUMBDISTANCE   (FRACUNIT * 4)
#define PATHBLOCKSIZE           64

// translates between frame-buffer and map distances
#define FTOM(x)                 (fixed_t)((((int64_t)(x) << FRACBITS) * scale_ftom) >> FRACBITS)
#define MTOF(x)                 (fixed_t)((((int64_t)(x) * scale_mtof) >> FRACBITS) >> FRACBITS)

// translates between frame-buffer and map coordinates
#define CXMTOF(x)               MTOF((x) - m_x)
#define CYMTOF(y)               (MAPHEIGHT - MTOF((y) - m_y))

#define MTOFFRAC(x)             (fixed_t)(((int64_t)(x) * scale_mtof) >> FRACBITS)
#define CXMTOFFRAC(x)           MTOFFRAC((x) - m_x)
#define CYMTOFFRAC(y)           ((MAPHEIGHT << FRACBITS) - MTOFFRAC((y) - m_y))

enum
{
    CLIPLEFT   = 1,
    CLIPRIGHT  = 2,
    CLIPTOP    = 4,
    CLIPBOTTOM = 8
};

typedef struct
{
    mpoint_t    a;
    mpoint_t    b;
} mline_t;

typedef struct
{
    fixed_t     left;
    fixed_t     right;
    fixed_t     bottom;
    fixed_t     top;
} pathblock_t;

bool                automapactive;

static mpoint_t     m_paninc;       // how far the window pans each tic (map coords)
static fixed_t      mtof_zoommul;   // how far the window zooms in each tic (map coords)
static fixed_t      ftom_zoommul;   // how far the window zooms in each tic (fb coords)

// LL x,y where the window is on the map (map coords)
static fixed_t      m_x, m_y;

// width/height of window on map (map coords)
static fixed_t      m_w, m_h;

// based on level size
static fixed_t      min_x, min_y;
static fixed_t      max_x, max_y;

static fixed_t      min_scale_mtof; // used to tell when to stop zooming out
static fixed_t      max_scale_mtof; // used to tell when to stop zooming in

// old stuff for recovery later
static fixed_t      old_m_w, old_m_h;
static fixed_t      old_m_x, old_m_y;

// used by MTOF to scale from map-to-frame-buffer coords
static fixed_t      scale_mtof;

// used by FTOM to scale from frame-buffer-to-map coords (=1/scale_mtof)
static fixed_t      scale_ftom;

static fixed_t      minimapscale = MINIMAPSCALE;
static fixed_t      minimaprestorescale;
static mpoint_t     minimapcenter;
static bool         minimapcentervalid;

static fixed_t      panvel_x;
static fixed_t      panvel_y;
static int          pansign_x;
static int          pansign_y;

static bool         mousedragging;
static bool         touchpaddragging;
static fixed_t      mousepan_x;
static fixed_t      mousepan_y;

static float        controllerpan_x;
static float        controllerpan_y;

static float        zoomvelocity;
static int          zoomsign;

int                 lastlevel = -1;
int                 lastepisode = -1;

am_mark_t           *mark;
int                 nummarks;
int                 maxmarks;
static int          markpress;
static bool         editingmark;
static am_mark_t    pendingmark;
static int          markcaret;
static uint64_t     markcarettime;

mpoint_t            *breadcrumb;
int                 numbreadcrumbs;
int                 maxbreadcrumbs;

static pathblock_t  *pathblocks;
static int          numpathblocks;
static int          maxpathblocks;
static int          pathblocksbreadcrumbs = -1;
static byte         *pathcoverage;
static byte         *antialiasingtables[101];
static int          *pathpixels;
static int          maxpathpixels;
static int          numpathpixels;
static bool         collectingpath;

static int          gridwidth;
static int          gridheight;

static bool         bigstate;
static bool         movement;
static bool         speedtoggle;
static SDL_Keymod   modstate;

am_frame_t          am_frame;

static bool         isteleportline[NUMLINESPECIALS];

static void AM_Rotate(fixed_t *x, fixed_t *y, const angle_t angle);
static void AM_RotatePoint(mpoint_t *point);
static void AM_CorrectAspectRatio(mpoint_t *point);
static void AM_ChangeWindowScale(void);
static void AM_DoFollowPlayer(void);
static void (*putbigwalldot)(int, int, const byte *);
static void (*putbigdot)(int, int, const byte *);
static inline void PUTDOT(int x, int y, const byte *color);
static inline void PUTLOWDOT(int x, int y, const byte *color);
static inline void PUTBIGDOT(int x, int y, const byte *color);
static inline void PUTLOWBIGDOT(int x, int y, const byte *color);

static void AM_ActivateNewScale(void)
{
    m_x += m_w / 2;
    m_y += m_h / 2;
    m_w = FTOM(MAPWIDTH);
    m_h = FTOM(MAPHEIGHT);
    m_x -= m_w / 2;
    m_y -= m_h / 2;

    putbigwalldot = (r_detail == r_detail_low ?
        (am_thickwalls && scale_mtof >= USELOWBIGDOTS ? &PUTLOWBIGDOT : &PUTLOWDOT) :
        (am_thickwalls && scale_mtof >= USEHIGHBIGDOTS ? &PUTBIGDOT : &PUTDOT));
}

static void AM_SaveScaleAndLoc(void)
{
    old_m_x = m_x;
    old_m_y = m_y;
    old_m_w = m_w;
    old_m_h = m_h;
}

static void AM_RestoreScaleAndLoc(void)
{
    m_w = old_m_w;
    m_h = old_m_h;

    if (!am_followmode)
    {
        m_x = old_m_x;
        m_y = old_m_y;
    }

    // Change the scaling multipliers
    scale_mtof = FixedDiv(MAPWIDTH << FRACBITS, m_w);
    scale_ftom = FixedDiv(FRACUNIT, scale_mtof);

    putbigwalldot = (r_detail == r_detail_low ?
        (am_thickwalls && scale_mtof >= USELOWBIGDOTS ? &PUTLOWBIGDOT : &PUTLOWDOT) :
        (am_thickwalls && scale_mtof >= USEHIGHBIGDOTS ? &PUTBIGDOT : &PUTDOT));
}

//
// Determines bounding box of all vertexes, sets global variables controlling zoom range.
//
static void AM_FindMinMaxBoundaries(void)
{
    fixed_t a;
    fixed_t b;

    min_x = FIXED_MAX;
    min_y = FIXED_MAX;
    max_x = FIXED_MIN;
    max_y = FIXED_MIN;

    for (int i = 0; i < numvertexes; i++)
    {
        const fixed_t   x = vertexes[i].x;
        const fixed_t   y = vertexes[i].y;

        if (x < min_x)
            min_x = x;
        else if (x > max_x)
            max_x = x;

        if (y < min_y)
            min_y = y;
        else if (y > max_y)
            max_y = y;
    }

    a = FixedDiv(MAPWIDTH << FRACBITS, (max_x >>= FRACTOMAPBITS) - (min_x >>= FRACTOMAPBITS));
    b = FixedDiv(MAPHEIGHT << FRACBITS, (max_y >>= FRACTOMAPBITS) - (min_y >>= FRACTOMAPBITS));

    min_scale_mtof = MIN(scale_mtof, MIN(a, b));
    max_scale_mtof = FixedDiv(MAPHEIGHT << FRACBITS, PLAYERRADIUS * 3);
}

static void AM_ChangeWindowLoc(void)
{
    fixed_t         incx = m_paninc.x;
    fixed_t         incy = m_paninc.y;
    const fixed_t   width = m_w / 2;
    const fixed_t   height = m_h / 2;

    if (am_rotatemode)
        AM_Rotate(&incx, &incy, (viewangle - ANG90) >> ANGLETOFINESHIFT);

    if ((m_x += incx) + width < min_x)
        m_x = min_x - width;
    else if (m_x + width > max_x)
        m_x = max_x - width;

    if ((m_y += incy) + height < min_y)
        m_y = min_y - height;
    else if (m_y > max_y)
        m_y = max_y - height;
}

#define AM_OPTION_COLOR(color) \
    ((color##_options >= 0) ? color##_options : color)
#define AM_COLOR(color) \
    ((color##_options >= 0) ? color##_options : colors[color])

void AM_SetColors(void)
{
    const byte  *colors = (am_forcepalette ? nearestcolors : samecolors);

    wallcolor = AM_COLOR(am_wallcolor);
    bluedoorcolor = AM_COLOR(am_bluedoorcolor);
    reddoorcolor = AM_COLOR(am_reddoorcolor);
    yellowdoorcolor = AM_COLOR(am_yellowdoorcolor);

    if (AM_OPTION_COLOR(am_secretcolor) != am_secretcolor_none)
        secretcolor = AM_COLOR(am_secretcolor);

    allmapwallcolor = AM_COLOR(am_allmapwallcolor);
    cdwallcolor = AM_COLOR(am_cdwallcolor);
    allmapcdwallcolor = AM_COLOR(am_allmapcdwallcolor);
    fdwallcolor = AM_COLOR(am_fdwallcolor);
    allmapfdwallcolor = AM_COLOR(am_allmapfdwallcolor);
    teleportercolor = AM_COLOR(am_teleportercolor);
    tswallcolor = AM_COLOR(am_tswallcolor);
    playercolor = colors[am_playercolor];
    thingcolor = AM_COLOR(am_thingcolor);
    bloodsplatcolor = colors[am_bloodsplatcolor];
    corpsecolor = colors[am_corpsecolor];
    bluekeycolor = AM_COLOR(am_bluekeycolor);
    redkeycolor = AM_COLOR(am_redkeycolor);
    yellowkeycolor = AM_COLOR(am_yellowkeycolor);
    markcolor = colors[am_markcolor];
    backcolor = colors[am_backcolor];
    pathcolor = colors[am_pathcolor];
    gridcolor = AM_COLOR(am_gridcolor);

    for (mobjtype_t i = 0; i < nummobjtypes; i++)
        mobjinfo[i].automapcolor = thingcolor;

    mobjinfo[MT_MISC4].automapcolor = bluekeycolor;
    mobjinfo[MT_MISC5].automapcolor = redkeycolor;
    mobjinfo[MT_MISC6].automapcolor = yellowkeycolor;
    mobjinfo[MT_MISC7].automapcolor = yellowkeycolor;
    mobjinfo[MT_MISC8].automapcolor = redkeycolor;
    mobjinfo[MT_MISC9].automapcolor = bluekeycolor;

    am_crosshaircolor2 = &tinttab60[AM_COLOR(am_crosshaircolor) << 8];
}

void AM_GetGridSize(void)
{
    int width = -1;
    int height = -1;

    if (sscanf(am_gridsize, "%10dx%10d", &width, &height) == 2
        && width >= am_gridsize_width_min && width <= am_gridsize_width_max
        && height >= am_gridsize_height_min && height <= am_gridsize_height_max)
    {
        gridwidth = width << MAPBITS;
        gridheight = height << MAPBITS;
    }
    else
    {
        gridwidth = am_gridsize_width_default << MAPBITS;
        gridheight = am_gridsize_height_default << MAPBITS;
        am_gridsize = am_gridsize_default;
        M_SaveCVARs();
    }
}

static void AM_InitAntialiasingTables(void)
{
    for (int coverage = 0; coverage <= 100; coverage++)
        if (coverage >= 95)
            antialiasingtables[coverage] = NULL;
        else if (coverage >= 82)
            antialiasingtables[coverage] = tinttab5;
        else if (coverage >= 70)
            antialiasingtables[coverage] = tinttab10;
        else if (coverage >= 58)
            antialiasingtables[coverage] = tinttab20;
        else if (coverage >= 46)
            antialiasingtables[coverage] = tinttab30;
        else if (coverage >= 34)
            antialiasingtables[coverage] = tinttab40;
        else if (coverage >= 24)
            antialiasingtables[coverage] = tinttab50;
        else if (coverage >= 16)
            antialiasingtables[coverage] = tinttab60;
        else if (coverage >= 8)
            antialiasingtables[coverage] = tinttab70;
        else
            antialiasingtables[coverage] = tinttab80;
}

void AM_Init(void)
{
    AM_InitAntialiasingTables();
    AM_SetColors();
    AM_GetGridSize();
    AM_SetAutomapSize(r_screensize);

    isteleportline[W1_Teleport] = true;
    isteleportline[W1_ExitLevel] = true;
    isteleportline[WR_Teleport] = true;
    isteleportline[W1_ExitLevel_GoesToSecretLevel] = true;
    isteleportline[W1_Teleport_AlsoMonsters_Silent_SameAngle] = true;
    isteleportline[WR_Teleport_AlsoMonsters_Silent_SameAngle] = true;
    isteleportline[W1_TeleportToLineWithSameTag_Silent_SameAngle] = true;
    isteleportline[WR_TeleportToLineWithSameTag_Silent_SameAngle] = true;
    isteleportline[W1_TeleportToLineWithSameTag_Silent_ReversedAngle] = true;
    isteleportline[WR_TeleportToLineWithSameTag_Silent_ReversedAngle] = true;
}

void AM_SetAutomapSize(const int screensize)
{
    fixed_t     x = 0;
    fixed_t     y = 0;
    const bool  active = (automapactive || mapwindow);

    if (active)
    {
        x = m_x + m_w / 2;
        y = m_y + m_h / 2;
    }

    if (!mapwindow)
    {
        MAPWIDTH = SCREENWIDTH;
        MAPHEIGHT = SCREENHEIGHT - SBARHEIGHT * (screensize < r_screensize_max);
        MAPAREA = MAPWIDTH * MAPHEIGHT;
    }

    MAPBOTTOM = MAPWIDTH * (MAPHEIGHT - 1);

    m_w = FTOM(MAPWIDTH);
    m_h = FTOM(MAPHEIGHT);

    if (active)
    {
        if (am_followmode && viewplayer && viewplayer->mo)
            AM_DoFollowPlayer();
        else
        {
            m_x = x - m_w / 2;
            m_y = y - m_h / 2;
        }
    }
}

static void AM_InitVariables(const bool mainwindow)
{
    automapactive = mainwindow;

    m_paninc.x = 0;
    m_paninc.y = 0;
    ftom_zoommul = FRACUNIT;
    mtof_zoommul = FRACUNIT;

    zoomvelocity = 0.0f;
    zoomsign = 0;

    panvel_x = 0;
    panvel_y = 0;
    pansign_x = 0;
    pansign_y = 0;

    controllerpan_x = 0.0f;
    controllerpan_y = 0.0f;

    mousedragging = false;

    m_w = FTOM(MAPWIDTH);
    m_h = FTOM(MAPHEIGHT);
}

static void AM_LevelInit(void)
{
    am_followmode = am_followmode_default;
    bigstate = false;

    scale_mtof = FixedDiv(INITSCALEMTOF, FRACUNIT * 7 / 10);
    AM_FindMinMaxBoundaries();

    if (scale_mtof > max_scale_mtof)
        scale_mtof = min_scale_mtof;

    scale_ftom = FixedDiv(FRACUNIT, scale_mtof);

    // for saving and restoring
    old_m_x = m_x;
    old_m_y = m_y;
    old_m_w = m_w;
    old_m_h = m_h;
}

void AM_Stop(void)
{
    AM_CancelTextMark();
    automapactive = false;
    viewactive = true;
    HU_ClearMessages();
    D_FadeScreen(false);
}

void AM_InitPixelSize(void)
{
    if (r_detail == r_detail_high)
    {
        putbigdot = &PUTDOT;
        putbigwalldot = (am_thickwalls && scale_mtof >= USEHIGHBIGDOTS ? &PUTBIGDOT : &PUTDOT);
    }
    else
    {
        putbigdot = &PUTLOWDOT;
        putbigwalldot = (am_thickwalls && scale_mtof >= USELOWBIGDOTS ? &PUTLOWBIGDOT : &PUTLOWDOT);
    }
}

void AM_Start(const bool mainwindow)
{
    AM_CancelTextMark();

    if (lastlevel != gamemap || lastepisode != gameepisode || !mainwindow)
    {
        AM_LevelInit();
        lastlevel = gamemap;
        lastepisode = gameepisode;
    }

    stat_automapopened = SafeAdd(stat_automapopened, 1);

    if (viewplayer)
        viewplayer->automapopened++;

    AM_InitPixelSize();
    AM_InitVariables(mainwindow);
    HU_ClearMessages();
    D_FadeScreen(false);
}

//
// set the window scale to the maximum size
//
static void AM_MinOutWindowScale(void)
{
    scale_mtof = min_scale_mtof;
    scale_ftom = FixedDiv(FRACUNIT, scale_mtof);
    AM_ActivateNewScale();
}

//
// set the window scale to the minimum size
//
static void AM_MaxOutWindowScale(void)
{
    scale_mtof = max_scale_mtof;
    scale_ftom = FixedDiv(FRACUNIT, scale_mtof);
    AM_ActivateNewScale();
}

static bool AM_GetSpeedToggle(void)
{
    return ((gamekeydown[keyboardrun] || gamekeydown[keyboardrun2] || mousebuttons[mouserun]
        || (controllerbuttons & controllerrun)) ^ alwaysrun);
}

static void AM_ZoomMinimap(const bool in)
{
    minimapscale = (in ? MIN(MINIMAPMAXSCALE, minimapscale * 5 / 4) : MAX(MINIMAPMINSCALE, minimapscale * 4 / 5));
    minimaprestorescale = 0;
}

void AM_ToggleZoomOut(void)
{
    if (AM_MinimapVisible())
    {
        AM_ZoomMinimap(false);
        return;
    }

    speedtoggle = AM_GetSpeedToggle();
    mtof_zoommul = M_ZOOMOUT;
    ftom_zoommul = M_ZOOMIN;
}

void AM_ToggleZoomIn(void)
{
    if (AM_MinimapVisible())
    {
        AM_ZoomMinimap(true);
        return;
    }

    speedtoggle = AM_GetSpeedToggle();
    mtof_zoommul = M_ZOOMIN;
    ftom_zoommul = M_ZOOMOUT;
    bigstate = false;
}

void AM_ToggleFullzoom(void)
{
    if (AM_MinimapVisible())
    {
        if (minimaprestorescale)
        {
            minimapscale = minimaprestorescale;
            minimaprestorescale = 0;
        }
        else if (minimapscale != MINIMAPMINSCALE)
        {
            minimaprestorescale = minimapscale;
            minimapscale = MINIMAPMINSCALE;
        }

        return;
    }

    if (bigstate)
    {
        bigstate = false;
        AM_RestoreScaleAndLoc();
    }
    else if (scale_mtof != min_scale_mtof)
    {
        bigstate = true;
        AM_SaveScaleAndLoc();
        AM_MinOutWindowScale();
    }
}

void AM_GetZoom(fixed_t *scale, fixed_t *minimap, fixed_t *minimaprestore)
{
    *scale = (lastlevel == gamemap && lastepisode == gameepisode ? scale_mtof : 0);
    *minimap = minimapscale;
    *minimaprestore = minimaprestorescale;
}

void AM_SetZoom(const fixed_t scale, const fixed_t minimap, const fixed_t minimaprestore)
{
    minimapscale = BETWEEN(MINIMAPMINSCALE, minimap, MINIMAPMAXSCALE);
    minimaprestorescale = (minimaprestore ? BETWEEN(MINIMAPMINSCALE, minimaprestore, MINIMAPMAXSCALE) : 0);

    if (scale <= 0)
        return;

    if (lastlevel != gamemap || lastepisode != gameepisode)
    {
        AM_LevelInit();
        lastlevel = gamemap;
        lastepisode = gameepisode;
    }

    bigstate = false;
    scale_mtof = BETWEEN(min_scale_mtof, scale, max_scale_mtof);
    scale_ftom = FixedDiv(FRACUNIT, scale_mtof);
    AM_ActivateNewScale();
    AM_InitPixelSize();
}

void AM_ToggleFollowMode(const bool value)
{
    if ((am_followmode = value))
    {
        m_paninc.x = 0;
        m_paninc.y = 0;
        C_StringCVAROutput(stringize(am_followmode), "on");
        C_Output(s_AMSTR_FOLLOWON);
        HU_SetPlayerMessage(s_AMSTR_FOLLOWON, false, true);
    }
    else
    {
        C_StringCVAROutput(stringize(am_followmode), "off");
        C_Output(s_AMSTR_FOLLOWOFF);
        HU_SetPlayerMessage(s_AMSTR_FOLLOWOFF, false, true);
    }

    message_dontfuckwithme = true;
}

void AM_ToggleGrid(void)
{
    if ((am_grid = !am_grid))
    {
        C_StringCVAROutput(stringize(am_grid), "on");
        C_Output(s_AMSTR_GRIDON);
        HU_SetPlayerMessage(s_AMSTR_GRIDON, false, true);
    }
    else
    {
        C_StringCVAROutput(stringize(am_grid), "off");
        C_Output(s_AMSTR_GRIDOFF);
        HU_SetPlayerMessage(s_AMSTR_GRIDOFF, false, true);
    }

    message_dontfuckwithme = true;
    M_SaveCVARs();
}

static void AM_CommitMark(am_mark_t *newmark)
{
    char    message[128];

    if (nummarks >= maxmarks)
    {
        maxmarks = (maxmarks ? maxmarks * 2 : 16);
        mark = I_Realloc(mark, maxmarks * sizeof(*mark));
    }

    mark[nummarks++] = *newmark;

    if (*newmark->text)
    {
        if (M_IsIntegerString(newmark->text))
            M_snprintf(message, sizeof(message), s_AMSTR_MARKEDSPOT,
                newmark->text, newmark->x >> MAPBITS, newmark->y >> MAPBITS);
        else
        {
            char    text[AM_MARKTEXTSIZE + 3];

            M_snprintf(text, sizeof(text), "\"%s\"", newmark->text);
            M_snprintf(message, sizeof(message), s_AMSTR_MARKEDSPOT,
                text, newmark->x >> MAPBITS, newmark->y >> MAPBITS);
        }
    }
    else
    {
        char    *temp = commify(nummarks);

        M_snprintf(message, sizeof(message), s_AMSTR_MARKEDSPOT,
            temp, newmark->x >> MAPBITS, newmark->y >> MAPBITS);
        free(temp);
    }

    C_Output("%s", message);
    HU_SetPlayerMessage(message, false, true);
    message_dontfuckwithme = true;
}

void AM_CancelTextMark(void)
{
    if (editingmark)
    {
        editingmark = false;
        SDL_StopTextInput();
    }
}

static void AM_CapitalizeMarkText(char *text)
{
    for (; *text; text++)
        if (isalpha((unsigned char)*text))
        {
            *text = (char)toupper((unsigned char)*text);
            break;
        }
}

static bool AM_MarkTextFitsMinimap(const char *text);

static bool AM_SetPendingMarkText(char *text, const int caret)
{
    AM_CapitalizeMarkText(text);

    if (AM_MinimapVisible() && !AM_MarkTextFitsMinimap(text))
        return false;

    M_StringCopy(pendingmark.text, text, sizeof(pendingmark.text));
    markcaret = caret;
    return true;
}

static void AM_NormalizeMarkText(char *text)
{
    size_t  end = strlen(text);
    size_t  out = 0;

    while (end && isspace((unsigned char)text[end - 1]))
        end--;

    for (size_t i = 0; i < end; i++)
        if (text[i] != ' ' || (out && text[out - 1] != ' '))
            text[out++] = text[i];

    text[out] = '\0';
}

bool AM_TextMarkResponder(const event_t *ev)
{
    if (r_detail == r_detail_low || (!automapactive && !mapwindow && !AM_MinimapVisible()))
        AM_CancelTextMark();

    if (!editingmark)
        return false;

    if (ev->type == ev_keyup)
    {
        if (ev->data1 >= 0 && ev->data1 < NUMKEYS)
            gamekeydown[ev->data1] = false;
    }
    else if (ev->type == ev_textinput)
    {
        const unsigned char ch = (unsigned char)ev->data1;
        const size_t len = strlen(pendingmark.text);

        if (ch >= CONSOLEFONTSTART && (markcaret || !isspace(ch))
            && len < sizeof(pendingmark.text) - 1)
        {
            char    text[AM_MARKTEXTSIZE];

            memcpy(text, pendingmark.text, markcaret);
            text[markcaret] = (char)ch;
            memcpy(text + markcaret + 1, pendingmark.text + markcaret, len - markcaret + 1);

            if (AM_SetPendingMarkText(text, markcaret + 1))
                markcarettime = I_GetTimeMS();
        }
    }
    else if (ev->type == ev_keydown)
    {
        const size_t    len = strlen(pendingmark.text);

        switch (ev->data1)
        {
            case KEY_ENTER:
            {
                am_mark_t   newmark = pendingmark;

                AM_NormalizeMarkText(newmark.text);

                if (*newmark.text)
                {
                    AM_CommitMark(&newmark);
                    AM_CancelTextMark();
                }

                break;
            }

            case KEY_ESCAPE:
                AM_CancelTextMark();
                break;

            case KEY_BACKSPACE:
            case KEY_DELETE:
            {
                const int   index = markcaret - (ev->data1 == KEY_BACKSPACE);

                if (index >= 0 && (size_t)index < len)
                {
                    char    text[AM_MARKTEXTSIZE];
                    int     leading = 0;

                    memcpy(text, pendingmark.text, index);
                    memcpy(text + index, pendingmark.text + index + 1, len - index);

                    while (isspace((unsigned char)text[leading]))
                        leading++;

                    AM_SetPendingMarkText(text + leading, MAX(0, index - leading));
                }

                break;
            }

            case KEY_LEFTARROW:
                if (markcaret > 0)
                    markcaret--;

                break;

            case KEY_RIGHTARROW:
                if ((size_t)markcaret < len)
                    markcaret++;

                break;

            case KEY_HOME:
                markcaret = 0;
                break;

            case KEY_END:
                markcaret = (int)len;
                break;
        }

        markcarettime = I_GetTimeMS();
    }

    return true;
}

//
// adds a mark at the current location
//
static mpoint_t AM_MinimapCenter(void)
{
    if (am_followmode || !minimapcentervalid)
    {
        minimapcenter.x = viewx >> FRACTOMAPBITS;
        minimapcenter.y = viewy >> FRACTOMAPBITS;
        minimapcentervalid = true;
    }

    return minimapcenter;
}

void AM_AddMark(void)
{
    const mpoint_t  center = (AM_MinimapVisible() ? AM_MinimapCenter() : am_frame.center);
    am_mark_t       newmark = { center.x, center.y, "" };

    for (int i = 0; i < nummarks; i++)
        if (mark[i].x == newmark.x && mark[i].y == newmark.y)
            return;

    if (am_marktext && r_detail == r_detail_high)
    {
        pendingmark = newmark;
        M_snprintf(pendingmark.text, sizeof(pendingmark.text), "%i", nummarks + 1);

        if (AM_MinimapVisible() && !AM_MarkTextFitsMinimap(pendingmark.text))
            *pendingmark.text = '\0';

        markcaret = (int)strlen(pendingmark.text);
        markcarettime = I_GetTimeMS();
        editingmark = true;
        memset(gamekeydown, 0, sizeof(gamekeydown));
        memset(mousebuttons, 0, (MAXMOUSEBUTTONS + 4) * sizeof(*mousebuttons));
        m_paninc.x = 0;
        m_paninc.y = 0;
        panvel_x = 0;
        panvel_y = 0;
        pansign_x = 0;
        pansign_y = 0;
        mousedragging = false;
        touchpaddragging = false;
        zoomvelocity = 0.0f;
        zoomsign = 0;
        mtof_zoommul = FRACUNIT;
        ftom_zoommul = FRACUNIT;
        SDL_StartTextInput();
    }
    else
        AM_CommitMark(&newmark);
}

void AM_ClearMarks(void)
{
    if (nummarks)
    {
        if (++markpress == 5)
        {
            // clear all marks
            C_Output(s_AMSTR_MARKSCLEARED);
            HU_SetPlayerMessage(s_AMSTR_MARKSCLEARED, false, true);
            nummarks = 0;
            maxmarks = 0;
            free(mark);
            mark = NULL;
        }
        else if (markpress == 1)
        {
            am_mark_t   *oldmark = &mark[nummarks - 1];
            char        message[128];

            // clear one mark
            if (*oldmark->text)
            {
                if (M_IsIntegerString(oldmark->text))
                    M_snprintf(message, sizeof(message), s_AMSTR_MARKCLEARED,
                        oldmark->text, oldmark->x >> MAPBITS, oldmark->y >> MAPBITS);
                else
                {
                    char    text[AM_MARKTEXTSIZE + 3];

                    M_snprintf(text, sizeof(text), "\"%s\"", oldmark->text);
                    M_snprintf(message, sizeof(message), s_AMSTR_MARKCLEARED,
                        text, oldmark->x >> MAPBITS, oldmark->y >> MAPBITS);
                }
            }
            else
                M_snprintf(message, sizeof(message), s_AMSTR_MARKCLEARED,
                    nummarks, oldmark->x >> MAPBITS, oldmark->y >> MAPBITS);

            nummarks--;
            C_Output("%s", message);
            HU_SetPlayerMessage(message, false, true);
        }

        message_dontfuckwithme = true;
    }
}

static void AM_AddPathBlockPoint(pathblock_t *block, const fixed_t x, const fixed_t y)
{
    block->left = MIN(block->left, x);
    block->right = MAX(block->right, x);
    block->bottom = MIN(block->bottom, y);
    block->top = MAX(block->top, y);
}

static void AM_EnsurePathBlocks(void)
{
    if (pathblocksbreadcrumbs == numbreadcrumbs)
        return;

    const int   required = (numbreadcrumbs + PATHBLOCKSIZE - 1) / PATHBLOCKSIZE;

    if (required > maxpathblocks)
    {
        pathblocks = I_Realloc(pathblocks, (size_t)required * sizeof(*pathblocks));
        maxpathblocks = required;
    }

    for (int blockindex = 0; blockindex < required; blockindex++)
    {
        pathblock_t *block = &pathblocks[blockindex];
        const int   blockstart = blockindex * PATHBLOCKSIZE;
        const int   first = MAX(1, blockstart);
        const int   end = MIN(numbreadcrumbs, blockstart + PATHBLOCKSIZE);
        const int   initial = (first < end ? first - 1 : MIN(blockstart, numbreadcrumbs - 1));

        block->left = block->right = breadcrumb[initial].x;
        block->bottom = block->top = breadcrumb[initial].y;

        for (int i = first; i < end; i++)
            AM_AddPathBlockPoint(block, breadcrumb[i].x, breadcrumb[i].y);
    }

    numpathblocks = required;
    pathblocksbreadcrumbs = numbreadcrumbs;
}

void AM_ResetPathBounds(void)
{
    numpathblocks = 0;
    pathblocksbreadcrumbs = -1;
}

void AM_DropBreadCrumb(void)
{
    int index;
    int blockindex;

    if (numbreadcrumbs > 0)
    {
        const int64_t   dx = viewx - breadcrumb[numbreadcrumbs - 1].x;
        const int64_t   dy = viewy - breadcrumb[numbreadcrumbs - 1].y;

        if (dx * dx + dy * dy < (int64_t)MINBREADCRUMBDISTANCE * MINBREADCRUMBDISTANCE)
            return;
    }

    if (numbreadcrumbs >= maxbreadcrumbs)
    {
        const int   MAXBREADCRUMBS = INT_MAX / (int)sizeof(*breadcrumb);
        int         newmax = (maxbreadcrumbs ? maxbreadcrumbs * 2 : 16);

        if (maxbreadcrumbs > MAXBREADCRUMBS / 2)
            return;

        if (newmax > MAXBREADCRUMBS)
            newmax = MAXBREADCRUMBS;

        breadcrumb = I_Realloc(breadcrumb, newmax * sizeof(*breadcrumb));
        maxbreadcrumbs = newmax;
    }

    AM_EnsurePathBlocks();

    index = numbreadcrumbs;
    blockindex = index / PATHBLOCKSIZE;

    breadcrumb[index].x = viewx;
    breadcrumb[index].y = viewy;

    if (blockindex == numpathblocks)
    {
        if (numpathblocks >= maxpathblocks)
        {
            const int   newmax = (maxpathblocks ? maxpathblocks * 2 : 16);

            pathblocks = I_Realloc(pathblocks, (size_t)newmax * sizeof(*pathblocks));
            maxpathblocks = newmax;
        }

        pathblocks[blockindex].left = pathblocks[blockindex].right = (index ? breadcrumb[index - 1].x : viewx);
        pathblocks[blockindex].bottom = pathblocks[blockindex].top = (index ? breadcrumb[index - 1].y : viewy);
        numpathblocks++;
    }

    AM_AddPathBlockPoint(&pathblocks[blockindex], viewx, viewy);
    pathblocksbreadcrumbs = ++numbreadcrumbs;
}

void AM_TogglePath(const bool value)
{
    if ((am_path = value))
    {
        C_StringCVAROutput(stringize(am_path), "on");
        C_Output(s_AMSTR_PATHON);
        HU_SetPlayerMessage(s_AMSTR_PATHON, false, true);
    }
    else
    {
        C_StringCVAROutput(stringize(am_path), "off");
        C_Output(s_AMSTR_PATHOFF);
        HU_SetPlayerMessage(s_AMSTR_PATHOFF, false, true);
    }

    message_dontfuckwithme = true;
    M_SaveCVARs();
}

void AM_ToggleRotateMode(const bool value)
{
    if ((am_rotatemode = value))
    {
        C_StringCVAROutput(stringize(am_rotatemode), "on");
        C_Output(s_AMSTR_ROTATEON);
        HU_SetPlayerMessage(s_AMSTR_ROTATEON, false, true);
    }
    else
    {
        C_StringCVAROutput(stringize(am_rotatemode), "off");
        C_Output(s_AMSTR_ROTATEOFF);
        HU_SetPlayerMessage(s_AMSTR_ROTATEOFF, false, true);
    }

    message_dontfuckwithme = true;
    M_SaveCVARs();
}

static void AM_UpdatePanFromKeys(void)
{
    if (am_followmode)
    {
        pansign_x = 0;
        pansign_y = 0;
        return;
    }

    if (keystate(keyboardright) || keystate(keyboardright2)
        || keystate(keyboardstraferight) || keystate(keyboardstraferight2))
        pansign_x = 1;
    else if (keystate(keyboardleft) || keystate(keyboardleft2)
        || keystate(keyboardstrafeleft) || keystate(keyboardstrafeleft2))
        pansign_x = -1;
    else
        pansign_x = 0;

    if (keystate(keyboardforward) || keystate(keyboardforward2))
        pansign_y = 1;
    else if (keystate(keyboardback) || keystate(keyboardback2))
        pansign_y = -1;
    else
        pansign_y = 0;
}

static inline fixed_t AM_PixelsToMap(const int pixels)
{
    return (fixed_t)((int64_t)pixels * scale_ftom);
}

static mpoint_t AM_MouseMapOffset(const int mousex, const int mousey16)
{
    mpoint_t    result;

    result.x = AM_PixelsToMap(mousex) - m_w / 2;
    result.y = FixedMul((fixed_t)((MAPHEIGHT << FRACBITS)
        - (int64_t)mousey16 * (FRACUNIT / 16)), scale_ftom) - m_h / 2;

    if (am_correctaspectratio)
        result.y = result.y * 6 / 5;

    if (am_rotatemode)
    {
        const double    angle = (double)((ANG90 - viewangle) >> ANGLETOFINESHIFT) * (2.0 * M_PI) / FINEANGLES;
        const double    cosine = cos(angle);
        const double    sine = sin(angle);
        const double    x = result.x;
        const double    y = result.y;

        result.x = (fixed_t)llround(x * cosine + y * sine);
        result.y = (fixed_t)llround(-x * sine + y * cosine);
    }

    return result;
}

static void AM_ApplyKeyboardPan(void)
{
    const fixed_t   accel = AM_PixelsToMap(MAX(1, F_PANINC / 2));
    const fixed_t   maxvel = AM_PixelsToMap(F_PANINC * 3);

    if (pansign_x > 0)
        panvel_x = MIN(panvel_x + accel, maxvel);
    else if (pansign_x < 0)
        panvel_x = MAX(panvel_x - accel, -maxvel);
    else
        panvel_x = FixedMul(panvel_x, (fixed_t)(FRACUNIT * 0.75f));

    if (pansign_y > 0)
        panvel_y = MIN(panvel_y + accel, maxvel);
    else if (pansign_y < 0)
        panvel_y = MAX(panvel_y - accel, -maxvel);
    else
        panvel_y = FixedMul(panvel_y, (fixed_t)(FRACUNIT * 0.75f));

    if (ABS(panvel_x) < AM_PixelsToMap(1))
        panvel_x = 0;

    if (ABS(panvel_y) < AM_PixelsToMap(1))
        panvel_y = 0;

    m_paninc.x = panvel_x;
    m_paninc.y = panvel_y;
}

static void AM_UpdateTouchpadPan(void)
{
    if (controllertouchpaddown && !am_followmode && !mapwindow)
    {
        int dx = (int)llround((double)controllertouchpaddx * MAPWIDTH);
        int dy = (int)llround((double)controllertouchpaddy * MAPHEIGHT);

        if (dx || dy || touchpaddragging)
        {
            if (am_correctaspectratio)
                dy = dy * 6 / 5;

            m_paninc.x = AM_PixelsToMap(dx) / 2;
            m_paninc.y = -AM_PixelsToMap(dy) / 2;

            panvel_x = 0;
            panvel_y = 0;
            pansign_x = 0;
            pansign_y = 0;

            movement = false;
            touchpaddragging = true;
        }
    }
    else if (touchpaddragging)
    {
        m_paninc.x = 0;
        m_paninc.y = 0;
        panvel_x = 0;
        panvel_y = 0;

        touchpaddragging = false;
    }
}

static void AM_ApplyControllerPan(void)
{
    const fixed_t   maxvel = AM_PixelsToMap(F_PANINC * 3);
    const float     smooth = 0.35f;
    const fixed_t   target_x = (fixed_t)llround((double)maxvel * controllerpan_x);
    const fixed_t   target_y = (fixed_t)llround((double)maxvel * controllerpan_y);

    panvel_x += (fixed_t)llround((double)(target_x - panvel_x) * smooth);
    panvel_y += (fixed_t)llround((double)(target_y - panvel_y) * smooth);

    if (ABS(panvel_x) < AM_PixelsToMap(1))
        panvel_x = 0;

    if (ABS(panvel_y) < AM_PixelsToMap(1))
        panvel_y = 0;

    m_paninc.x = panvel_x;
    m_paninc.y = panvel_y;
}

static void AM_AddZoomImpulse(const int direction)
{
    zoomsign = SIGN(direction);
    zoomvelocity += (AM_GetSpeedToggle() ? 1.25f : 0.85f);

    if (zoomvelocity > 6.0f)
        zoomvelocity = 6.0f;
}

static void AM_ApplyZoom(void)
{
    float expv;

    if (!zoomsign || zoomvelocity <= 0.001f)
        return;

    expv = (zoomsign > 0 ? 0.050f : -0.050f) * zoomvelocity;
    mtof_zoommul = (fixed_t)llround((double)FRACUNIT * expf(expv));
    ftom_zoommul = (fixed_t)llround((double)FRACUNIT / expf(expv));

    AM_ChangeWindowScale();
    mtof_zoommul = FRACUNIT;
    ftom_zoommul = FRACUNIT;

    zoomvelocity *= 0.80f;

    if (zoomvelocity < 0.01f)
    {
        zoomvelocity = 0.0f;
        zoomsign = 0;
    }
}

//
// Handle events (user inputs) in automap mode
//
static bool AM_MinimapControl(const controltype_t type, const int control)
{
    if (IsControlBound(type, control, false))
        return false;

    for (const action_t *action = actions; *action->action; action++)
        if (action->automaponly && action->func)
        {
            const int *first = (type == keyboardcontrol ? action->keyboard1 :
                                type == mousecontrol ? action->mouse1 : action->controller1);
            const int *second = (type == keyboardcontrol ? action->keyboard2 :
                                 type == controllercontrol ? action->controller2 : NULL);

            if ((first && control == *first) || (second && control == *second))
            {
                if (type != keyboardcontrol || keydown != control || M_StringCompare(action->action, "+clearmark"))
                    action->func();

                if (type == keyboardcontrol)
                    keydown = control;

                return true;
            }
        }

    if (type == mousecontrol && (control == MOUSE_WHEELUP || control == MOUSE_WHEELDOWN))
        AM_ZoomMinimap(control == MOUSE_WHEELUP);

    return false;
}

static bool AM_MinimapResponder(const event_t *ev, const int pressed)
{
    switch (ev->type)
    {
        case ev_keydown:
            if (ev->data1 > 0 && ev->data1 < NUMKEYS && ev->data1 != KEY_PAUSE
                && (viewplayer->playerstate != PST_DEAD || (ev->data1 != KEY_SPACE && ev->data1 != KEY_ENTER)))
                return AM_MinimapControl(keyboardcontrol, ev->data1);

            break;

        case ev_keyup:
            if (ev->data1 == keyboardclearmark || ev->data1 == keyboardclearmark2)
                markpress = 0;

            break;

        case ev_mouse:
            for (int i = 0; i < MAXMOUSEBUTTONS; i++)
                if ((ev->data1 & (1 << i)) && !mousebuttons[i])
                    AM_MinimapControl(mousecontrol, i);

            break;

        case ev_mousewheel:
            if (ev->data2)
                AM_MinimapControl(mousecontrol, (ev->data2 > 0 ? MOUSE_WHEELUP : MOUSE_WHEELDOWN));

            if (ev->data1)
                AM_MinimapControl(mousecontrol, (ev->data1 > 0 ? MOUSE_WHEELRIGHT : MOUSE_WHEELLEFT));

            break;

        case ev_controller:
            for (unsigned int button = 1; button && button <= (unsigned int)pressed; button <<= 1)
                if (pressed & button)
                    AM_MinimapControl(controllercontrol, (int)button);

            break;

        default:
            break;
    }

    return false;
}

bool AM_Responder(const event_t *ev)
{
    static int  previousbuttons;
    const int   pressed = (controllerbuttons & ~previousbuttons);
    bool        result = false;

    if (ev->type == ev_controller)
        previousbuttons = controllerbuttons;

    am_frame.angle = 0;
    modstate = SDL_GetModState();

    if (AM_MinimapVisible() && !consoleactive)
    {
        if (AM_MinimapResponder(ev, pressed))
            return true;

        if (mapwindow)
            return false;
    }

    if (!menuactive && !paused)
    {
        static bool backbuttondown;

        if (!(controllerbuttons & controllerautomap))
            backbuttondown = false;

        if (!automapactive && !mapwindow)
        {
            if ((ev->type == ev_keydown
                && (ev->data1 == keyboardautomap
                    || ev->data1 == keyboardautomap2)
                && keydown != keyboardautomap
                && (!keyboardautomap2 || keydown != keyboardautomap2)
                && !(modstate & KMOD_ALT))
                || (ev->type == ev_mouse
                    && mouseautomap >= 0
                    && (ev->data1 & mouseautomap))
                || (ev->type == ev_controller
                    && (controllerbuttons & controllerautomap)
                    && !backbuttondown))
            {
                keydown = ev->data1;
                backbuttondown = true;
                AM_Start(true);
                viewactive = false;
                result = true;
            }
        }
        else
        {
            int key;

            if (ev->type == ev_keydown)
            {
                result = true;
                key = ev->data1;

                // pan right
                if (key == keyboardright
                    || key == keyboardright2
                    || key == keyboardstraferight
                    || key == keyboardstraferight2)
                {
                    keydown = key;

                    if (am_followmode)
                    {
                        m_paninc.x = 0;
                        result = false;
                    }
                    else
                    {
                        speedtoggle = AM_GetSpeedToggle();
                        pansign_x = 1;
                    }
                }

                // pan left
                else if (key == keyboardleft
                    || key == keyboardleft2
                    || key == keyboardstrafeleft
                    || key == keyboardstrafeleft2)
                {
                    keydown = key;

                    if (am_followmode)
                    {
                        m_paninc.x = 0;
                        result = false;
                    }
                    else
                    {
                        speedtoggle = AM_GetSpeedToggle();
                        pansign_x = -1;
                    }
                }

                // pan up
                else if (key == keyboardforward || key == keyboardforward2)
                {
                    keydown = key;

                    if (am_followmode)
                    {
                        m_paninc.y = 0;
                        result = false;
                    }
                    else
                    {
                        speedtoggle = AM_GetSpeedToggle();
                        pansign_y = 1;
                    }
                }

                // pan down
                else if (key == keyboardback || key == keyboardback2)
                {
                    keydown = key;

                    if (am_followmode)
                    {
                        m_paninc.y = 0;
                        result = false;
                    }
                    else
                    {
                        speedtoggle = AM_GetSpeedToggle();
                        pansign_y = -1;
                    }
                }

                // zoom out
                else if ((key == keyboardzoomout && !movement
                    && (!mapwindow || keyboardzoomout != '-'))
                    || (key == keyboardzoomout2 && !movement
                        && (!mapwindow || keyboardzoomout2 != '-')))
                {
                    keydown = key;
                    speedtoggle = AM_GetSpeedToggle();
                    AM_AddZoomImpulse(-1);
                }

                // zoom in
                else if ((key == keyboardzoomin && !movement
                    && (!mapwindow || keyboardzoomin != '='))
                    || (key == keyboardzoomin2 && !movement
                        && (!mapwindow || keyboardzoomin2 != '=')))
                {
                    keydown = key;
                    speedtoggle = AM_GetSpeedToggle();
                    AM_AddZoomImpulse(1);
                    bigstate = false;
                }

                // leave automap
                else if ((key == keyboardautomap || key == keyboardautomap2) && !(modstate & KMOD_ALT)
                    && keydown != keyboardautomap && (!keyboardautomap2 || keydown != keyboardautomap2) && !mapwindow)
                {
                    keydown = key;
                    AM_Stop();
                }

                // toggle maximum zoom
                else if ((key == keyboardfullzoom || key == keyboardfullzoom2) && !idclev && !idmus)
                {
                    if (keydown != keyboardfullzoom && (!keyboardfullzoom2 || keydown != keyboardfullzoom2))
                    {
                        keydown = key;
                        AM_ToggleFullzoom();
                    }
                }

                // toggle follow mode
                else if (key == keyboardfollowmode || key == keyboardfollowmode2)
                {
                    if (keydown != keyboardfollowmode && (!keyboardfollowmode2 || keydown != keyboardfollowmode2))
                    {
                        keydown = key;
                        AM_ToggleFollowMode(!am_followmode);
                    }
                }

                // toggle grid
                else if (key == keyboardgrid || key == keyboardgrid2)
                {
                    if (keydown != keyboardgrid && (!keyboardgrid2 || keydown != keyboardgrid2))
                    {
                        keydown = key;
                        AM_ToggleGrid();
                    }
                }

                // mark spot
                else if (key == keyboardmark || key == keyboardmark2)
                {
                    if (keydown != keyboardmark && (!keyboardmark2 || keydown != keyboardmark2))
                    {
                        keydown = key;
                        AM_AddMark();
                    }
                }

                // clear mark(s)
                else if (key == keyboardclearmark || key == keyboardclearmark2)
                    AM_ClearMarks();

                // toggle path
                else if (key == keyboardpath || key == keyboardpath2)
                {
                    if (keydown != keyboardpath && (!keyboardpath2 || keydown != keyboardpath2))
                    {
                        keydown = key;
                        AM_TogglePath(!am_path);
                    }
                }

                // toggle rotate mode
                else if (key == keyboardrotatemode || key == keyboardrotatemode2)
                {
                    if (keydown != keyboardrotatemode && (!keyboardrotatemode2 || keydown != keyboardrotatemode2))
                    {
                        keydown = key;
                        AM_ToggleRotateMode(!am_rotatemode);
                    }
                }
                else
                    result = false;
            }
            else if (ev->type == ev_keyup)
            {
                key = ev->data1;

                if (key == keyboardclearmark || key == keyboardclearmark2)
                    markpress = 0;

                if ((key == keyboardzoomout || key == keyboardzoomout2
                    || key == keyboardzoomin || key == keyboardzoomin2) && !movement)
                {
                    mtof_zoommul = FRACUNIT;
                    ftom_zoommul = FRACUNIT;
                }
                else if (key == keyboardfollowmode || key == keyboardfollowmode2)
                {
                    int key2 = 0;

                    if (keystate(keyboardleft))
                        key2 = keyboardleft;
                    else if (keystate(keyboardleft2))
                        key2 = keyboardleft2;
                    else if (keystate(keyboardstrafeleft))
                        key2 = keyboardstrafeleft;
                    else if (keystate(keyboardstrafeleft2))
                        key2 = keyboardstrafeleft2;
                    else if (keystate(keyboardright))
                        key2 = keyboardright;
                    else if (keystate(keyboardright2))
                        key2 = keyboardright2;
                    else if (keystate(keyboardstraferight))
                        key2 = keyboardstraferight;
                    else if (keystate(keyboardstraferight2))
                        key2 = keyboardstraferight2;
                    else if (keystate(keyboardforward))
                        key2 = keyboardforward;
                    else if (keystate(keyboardforward2))
                        key2 = keyboardforward2;
                    else if (keystate(keyboardback))
                        key2 = keyboardback;
                    else if (keystate(keyboardback2))
                        key2 = keyboardback2;

                    if (key2)
                    {
                        event_t temp = { ev_keydown, key2, 0, 0 };

                        D_PostEvent(&temp);
                    }
                }
                else if (!am_followmode)
                {
                    if (key == keyboardleft
                        || key == keyboardleft2
                        || key == keyboardstrafeleft
                        || key == keyboardstrafeleft2
                        || key == keyboardright
                        || key == keyboardright2
                        || key == keyboardstraferight
                        || key == keyboardstraferight2
                        || key == keyboardforward
                        || key == keyboardforward2
                        || key == keyboardback
                        || key == keyboardback2)
                    {
                        speedtoggle = AM_GetSpeedToggle();
                        AM_UpdatePanFromKeys();
                    }
                }
            }
            else if (ev->type == ev_mouse && mousewait < I_GetTime())
            {
                if (am_mousepanning && m_pointer && !am_followmode
                    && !mapwindow && !consoleactive)
                {
                    const bool  lmb = !!(ev->data1 & MOUSE_LEFTBUTTON);

                    if (lmb)
                    {
                        const int       mousex = ev->data4;
                        const int       mousey16 = ev->data5;
                        const mpoint_t  offset = AM_MouseMapOffset(mousex, mousey16);

                        if (!mousedragging)
                        {
                            if (mousey16 >= MAPHEIGHT * 16)
                                return false;

                            mousepan_x = m_x + m_w / 2 + offset.x;
                            mousepan_y = m_y + m_h / 2 + offset.y;
                            mousedragging = true;
                        }

                        m_x = mousepan_x - offset.x - m_w / 2;
                        m_y = mousepan_y - offset.y - m_h / 2;

                        if (m_x + m_w / 2 < min_x)
                            m_x = min_x - m_w / 2;
                        else if (m_x + m_w / 2 > max_x)
                            m_x = max_x - m_w / 2;

                        if (m_y + m_h / 2 < min_y)
                            m_y = min_y - m_h / 2;
                        else if (m_y > max_y)
                            m_y = max_y - m_h / 2;

                        m_paninc.x = 0;
                        m_paninc.y = 0;

                        panvel_x = 0;
                        panvel_y = 0;
                        pansign_x = 0;
                        pansign_y = 0;

                        movement = false;
                    }
                    else if (mousedragging)
                    {
                        m_paninc.x = 0;
                        m_paninc.y = 0;
                        panvel_x = 0;
                        panvel_y = 0;

                        mousedragging = false;
                    }
                }

                if (mouseclearmark >= 0 && (ev->data1 & mouseclearmark))
                {
                    mousewait = I_GetTime() + 8;
                    AM_ClearMarks();
                }

                if (mousefollowmode >= 0 && (ev->data1 & mousefollowmode))
                {
                    mousewait = I_GetTime() + 8;
                    AM_ToggleFollowMode(!am_followmode);
                }

                if (mousegrid >= 0 && (ev->data1 & mousegrid))
                {
                    mousewait = I_GetTime() + 8;
                    AM_ToggleGrid();
                }

                if (mousemark >= 0 && (ev->data1 & mousemark))
                {
                    mousewait = I_GetTime() + 8;
                    AM_AddMark();

                    if (editingmark)
                        return true;
                }

                if (mousefullzoom >= 0 && (ev->data1 & mousefullzoom))
                {
                    mousewait = I_GetTime() + 8;
                    AM_ToggleFullzoom();
                }

                if (mousepath >= 0 && (ev->data1 & mousepath))
                {
                    mousewait = I_GetTime() + 8;
                    AM_TogglePath(!am_path);
                }

                if (mouserotatemode >= 0 && (ev->data1 & mouserotatemode))
                {
                    mousewait = I_GetTime() + 8;
                    AM_ToggleRotateMode(!am_rotatemode);
                }

                if (mousezoomin >= 0 && (ev->data1 & mousezoomin))
                {
                    mousewait = I_GetTime() + 8;
                    AM_ToggleZoomIn();
                }

                if (mousezoomout >= 0 && (ev->data1 & mousezoomout))
                {
                    mousewait = I_GetTime() + 8;
                    AM_ToggleZoomOut();
                }
            }
            else if (ev->type == ev_mousewheel && !mapwindow)
            {
                // zoom in
                if (ev->data2 > 0)
                {
                    speedtoggle = AM_GetSpeedToggle();
                    AM_AddZoomImpulse(1);
                    bigstate = false;
                }

                // zoom out
                else if (ev->data2 < 0)
                {
                    speedtoggle = AM_GetSpeedToggle();
                    AM_AddZoomImpulse(-1);
                }
            }
            else if (ev->type == ev_controller && controllerwait < I_GetTime())
            {
                if ((controllerbuttons & controllerautomap) && !backbuttondown)
                {
                    controllerwait = I_GetTime() + 8;
                    backbuttondown = true;
                    AM_Stop();
                }

                // zoom out
                else if ((controllerbuttons & controllerzoomout)
                    && !(controllerbuttons & controllerzoomin))
                {
                    speedtoggle = AM_GetSpeedToggle();
                    AM_AddZoomImpulse(-1);
                }

                // zoom in
                else if ((controllerbuttons & controllerzoomin)
                    && !(controllerbuttons & controllerzoomout))
                {
                    speedtoggle = AM_GetSpeedToggle();
                    AM_AddZoomImpulse(1);
                    bigstate = false;
                }

                // toggle maximum zoom
                else if ((controllerbuttons & controllerfullzoom) && !idclev && !idmus)
                {
                    AM_ToggleFullzoom();
                    controllerwait = I_GetTime() + 12;
                }

                // toggle follow mode
                else if (controllerbuttons & controllerfollowmode)
                {
                    AM_ToggleFollowMode(!am_followmode);
                    controllerwait = I_GetTime() + 12;
                }

                // toggle grid
                else if (controllerbuttons & controllergrid)
                {
                    AM_ToggleGrid();
                    controllerwait = I_GetTime() + 12;
                }

                // mark spot
                else if (controllerbuttons & controllermark)
                {
                    AM_AddMark();
                    controllerwait = I_GetTime() + 12;

                    if (editingmark)
                        return true;
                }

                // clear mark(s)
                else if (controllerbuttons & controllerclearmark)
                {
                    AM_ClearMarks();
                    controllerwait = I_GetTime() + 12;
                }

                // toggle path
                else if (controllerbuttons & controllerpath)
                {
                    AM_TogglePath(!am_path);
                    controllerwait = I_GetTime() + 12;
                }

                // toggle rotate mode
                else if (controllerbuttons & controllerrotatemode)
                {
                    AM_ToggleRotateMode(!am_rotatemode);
                    controllerwait = I_GetTime() + 12;
                }

                if (!am_followmode)
                {
                    controllerpan_x = ((float)controllerthumbLX / SHRT_MAX) * 1.2f;
                    controllerpan_y = (-(float)controllerthumbLY / SHRT_MAX) * 1.2f;
                    controllerpan_x = BETWEENF(-1.0f, controllerpan_x, 1.0f);
                    controllerpan_y = BETWEENF(-1.0f, controllerpan_y, 1.0f);
                    movement = (controllerpan_x != 0.0f || controllerpan_y != 0.0f);
                    speedtoggle = AM_GetSpeedToggle();
                }
            }

            if ((viewplayer->cheats & CF_MYPOS) && !am_followmode && (m_paninc.x || m_paninc.y))
            {
                double  x = m_paninc.x;
                double  y = m_paninc.y;

                if ((m_x == min_x - m_w / 2 && x < 0.0) || (m_x == max_x - m_w / 2 && x > 0.0))
                    x = 0.0;

                if ((m_y == min_y - m_h / 2 && y < 0.0) || (m_y == max_y - m_h / 2 && y > 0.0))
                    y = 0.0;

                if ((am_frame.angle = (int)(atan2(y, x) * 180.0 / M_PI)) < 0)
                    am_frame.angle += 360;
            }
        }
    }

    return result;
}

//
// Rotation in 2D.
// Used to rotate player arrow line character.
//
static void AM_Rotate(fixed_t *x, fixed_t *y, const angle_t angle)
{
    const double    radians = (double)angle * (2.0 * M_PI) / FINEANGLES;
    const double    cosine = cos(radians);
    const double    sine = sin(radians);
    const double    xx = (double)*x;
    const double    yy = (double)*y;

    *x = (fixed_t)llround(xx * cosine - yy * sine);
    *y = (fixed_t)llround(xx * sine + yy * cosine);
}

static void AM_RotatePoint(mpoint_t *point)
{
    const double    dx = (double)(point->x - am_frame.center.x);
    const double    dy = (double)(point->y - am_frame.center.y);
    const double    cosine = am_frame.cos;
    const double    sine = am_frame.sin;

    point->x = am_frame.center.x + (fixed_t)llround(dx * cosine - dy * sine);
    point->y = am_frame.center.y + (fixed_t)llround(dx * sine + dy * cosine);
}

static void AM_CorrectAspectRatio(mpoint_t *point)
{
    point->y = am_frame.center.y + (point->y - am_frame.center.y) * 5 / 6;
}

//
// Zooming
//
static void AM_ChangeWindowScale(void)
{
    // Change the scaling multipliers
    scale_mtof = FixedMul(scale_mtof, mtof_zoommul);
    scale_ftom = FixedDiv(FRACUNIT, scale_mtof);

    if (scale_mtof < min_scale_mtof)
        AM_MinOutWindowScale();
    else if (scale_mtof > max_scale_mtof)
        AM_MaxOutWindowScale();
    else
        AM_ActivateNewScale();
}

static void AM_DoFollowPlayer(void)
{
    const mobj_t    *mo = viewplayer->mo;

    m_x = (mo->x >> FRACTOMAPBITS) - m_w / 2;
    m_y = (mo->y >> FRACTOMAPBITS) - m_h / 2;
}

//
// Updates on Game Tic
//
void AM_Ticker(void)
{
    if (r_detail == r_detail_low)
        AM_CancelTextMark();

    if (!automapactive && !mapwindow)
        return;

    if (am_followmode)
    {
        AM_DoFollowPlayer();

        if (editingmark && !AM_MinimapVisible())
        {
            pendingmark.x = m_x + m_w / 2;
            pendingmark.y = m_y + m_h / 2;
        }
    }

    if (!consoleactive && !paused && !editingmark)
        AM_ApplyZoom();

    // Change the zoom if necessary
    if (ftom_zoommul != FRACUNIT && !editingmark)
        AM_ChangeWindowScale();

    // Change (x,y) location
    if (!consoleactive && !paused && !editingmark)
    {
        AM_UpdateTouchpadPan();

        if (!mousedragging && !touchpaddragging)
        {
            if (movement)
                AM_ApplyControllerPan();
            else
                AM_ApplyKeyboardPan();
        }

        if (m_paninc.x || m_paninc.y)
        {
            AM_ChangeWindowLoc();

            if (mousedragging || touchpaddragging)
            {
                m_paninc.x = 0;
                m_paninc.y = 0;
            }
        }
    }

    movement = false;
}

//
// Clear automap frame buffer.
//
void AM_ClearFB(void)
{
    memset(mapscreen, backcolor, MAPAREA);
}

//
// Automap clipping of lines.
//
// Based on Cohen-Sutherland clipping algorithm but with a slightly faster reject and precalculated
// slopes. If the speed is needed, use a hash algorithm to handle the common cases.
static bool AM_ClipMline(int *x0, int *y0, int *x1, int *y1)
{
    unsigned int    outcode1 = 0;
    unsigned int    outcode2 = 0;

    *x0 = CXMTOF(*x0);
    *x1 = CXMTOF(*x1);
    *y0 = CYMTOF(*y0);
    *y1 = CYMTOF(*y1);

    if (!((*x0 - *x1) | (*y0 - *y1)))
        return false;

    if ((unsigned int)(*x0) < (unsigned int)MAPWIDTH
        && (unsigned int)(*x1) < (unsigned int)MAPWIDTH
        && (unsigned int)(*y0) < (unsigned int)MAPHEIGHT
        && (unsigned int)(*y1) < (unsigned int)MAPHEIGHT)
        return true;

    if (*x0 < -1)
        outcode1 = CLIPLEFT;
    else if (*x0 >= MAPWIDTH)
        outcode1 = CLIPRIGHT;

    if (*x1 < -1)
        outcode2 = CLIPLEFT;
    else if (*x1 >= MAPWIDTH)
        outcode2 = CLIPRIGHT;

    if (outcode1 & outcode2)
        return false;

    if (*y0 < -1)
        outcode1 |= CLIPTOP;
    else if (*y0 >= MAPHEIGHT)
        outcode1 |= CLIPBOTTOM;

    if (*y1 < -1)
        outcode2 |= CLIPTOP;
    else if (*y1 >= MAPHEIGHT)
        outcode2 |= CLIPBOTTOM;

    return !(outcode1 & outcode2);
}

static bool AM_ClipMlineFrac(fixed_t *x0, fixed_t *y0, fixed_t *x1, fixed_t *y1)
{
    unsigned int    outcode1 = 0;
    unsigned int    outcode2 = 0;
    int             ix0, iy0;
    int             ix1, iy1;

    *x0 = CXMTOFFRAC(*x0);
    *x1 = CXMTOFFRAC(*x1);
    *y0 = CYMTOFFRAC(*y0);
    *y1 = CYMTOFFRAC(*y1);

    ix0 = *x0 >> FRACBITS;
    iy0 = *y0 >> FRACBITS;
    ix1 = *x1 >> FRACBITS;
    iy1 = *y1 >> FRACBITS;

    if ((unsigned int)ix0 < (unsigned int)MAPWIDTH
        && (unsigned int)ix1 < (unsigned int)MAPWIDTH
        && (unsigned int)iy0 < (unsigned int)MAPHEIGHT
        && (unsigned int)iy1 < (unsigned int)MAPHEIGHT)
        return true;

    if (ix0 < -1)
        outcode1 = CLIPLEFT;
    else if (ix0 >= MAPWIDTH)
        outcode1 = CLIPRIGHT;

    if (ix1 < -1)
        outcode2 = CLIPLEFT;
    else if (ix1 >= MAPWIDTH)
        outcode2 = CLIPRIGHT;

    if (outcode1 & outcode2)
        return false;

    if (iy0 < -1)
        outcode1 |= CLIPTOP;
    else if (iy0 >= MAPHEIGHT)
        outcode1 |= CLIPBOTTOM;

    if (iy1 < -1)
        outcode2 |= CLIPTOP;
    else if (iy1 >= MAPHEIGHT)
        outcode2 |= CLIPBOTTOM;

    return !(outcode1 & outcode2);
}

static inline void PUTDOT(int x, int y, const byte *color)
{
    if (x >= 0 && x < MAPWIDTH && y >= 0 && y < MAPAREA)
        mapscreen[y + x] = *color;
}

static inline int LOWDOTY(const int y)
{
    return ((y >= 0 ? y / MAPWIDTH : -((-y + MAPWIDTH - 1) / MAPWIDTH)) & ~1) * MAPWIDTH;
}

static inline void PUTLOWDOT(int x, int y, const byte *color)
{
    PUTBIGDOT((x & ~1), LOWDOTY(y), color);
}

static inline void PUTBIGDOT(int x, int y, const byte *color)
{
    if (x >= 0)
    {
        PUTDOT(x, y, color);

        if (y < MAPBOTTOM)
        {
            PUTDOT(x, y + MAPWIDTH, color);

            if (++x < MAPWIDTH)
            {
                PUTDOT(x, y, color);
                PUTDOT(x, y + MAPWIDTH, color);
            }
        }
        else if (++x < MAPWIDTH)
            PUTDOT(x, y, color);
    }
    else if (++x < MAPWIDTH)
    {
        PUTDOT(x, y, color);

        if (y < MAPBOTTOM)
            PUTDOT(x, y + MAPWIDTH, color);
    }
}

static inline void PUTLOWBIGDOT(int x, int y, const byte *color)
{
    const int   lowx = (x & ~1);
    const int   lowy = LOWDOTY(y);

    PUTBIGDOT(lowx, lowy, color);
    PUTBIGDOT(lowx + 2, lowy, color);
    PUTBIGDOT(lowx, lowy + MAPWIDTH * 2, color);
    PUTBIGDOT(lowx + 2, lowy + MAPWIDTH * 2, color);
}

static inline void AM_PutAntialiasedDot(const int x, const int y, const byte *color,
    const int coverage, const bool thick, const bool translucent)
{
    const int   pixelsize = (r_detail == r_detail_low ? 2 : 1);
    const int   dotsize = pixelsize * (thick ? 2 : 1);
    const int   dotx = x * pixelsize;
    const int   doty = y * pixelsize;

    if (coverage <= 0)
        return;

    for (int row = 0; row < dotsize; row++)
        for (int col = 0; col < dotsize; col++)
        {
            const int   px = dotx + col;
            const int   py = doty + row;

            if (px >= 0 && px < MAPWIDTH && py >= 0 && py < MAPHEIGHT)
            {
                const int   index = py * MAPWIDTH + px;
                byte        *dot = mapscreen + index;
                byte        *table;
                byte        foreground;

                if (collectingpath)
                {
                    if (!pathcoverage[index])
                        pathpixels[numpathpixels++] = index;

                    pathcoverage[index] = MAX(pathcoverage[index], coverage);
                    continue;
                }

                foreground = (translucent ? tinttab50[(*dot << 8) + *color] : *color);

                if ((table = antialiasingtables[coverage]))
                    *dot = table[(*dot << 8) + foreground];
                else
                    *dot = foreground;
            }
        }
}

static inline int AM_WuCoverage(const fixed_t intensity)
{
    return BETWEEN(0, (int)(((int64_t)intensity * 255 + (FRACUNIT >> 1)) >> FRACBITS) * 100 / 255, 100);
}

static void AM_DrawWuEndpoint(const int x, const fixed_t y, const fixed_t xgap, const bool steep,
    const byte *color, const bool thick, const bool translucent)
{
    const int       ypxl = (y >> FRACBITS);
    const fixed_t   fpart = (y & FRACMASK);
    const fixed_t   rfpart = FRACUNIT - fpart;

    if (steep)
    {
        AM_PutAntialiasedDot(ypxl, x, color, AM_WuCoverage(FixedMul(rfpart, xgap)), thick, translucent);
        AM_PutAntialiasedDot(ypxl + 1, x, color, AM_WuCoverage(FixedMul(fpart, xgap)), thick, translucent);
    }
    else
    {
        AM_PutAntialiasedDot(x, ypxl, color, AM_WuCoverage(FixedMul(rfpart, xgap)), thick, translucent);
        AM_PutAntialiasedDot(x, ypxl + 1, color, AM_WuCoverage(FixedMul(fpart, xgap)), thick, translucent);
    }
}

static inline byte AM_BlendWallPixel(const byte background, const byte foreground, const int level,
    const byte *const tables[])
{
    if (level == 20)
        return foreground;

    return (level < 10 ? tables[level][(foreground << 8) + background] :
        tables[20 - level][(background << 8) + foreground]);
}

static void AM_DrawAntialiasedThickWall(const fixed_t x0, const fixed_t y0, const fixed_t x1,
    const fixed_t y1, const bool steep, const byte color)
{
    const byte      *tables[] = { NULL, tinttab5, tinttab10, tinttab15, tinttab20,
                        tinttab25, tinttab30, tinttab33, tinttab40, tinttab45, tinttab50 };
    const int       size = (r_detail == r_detail_low ? 2 : 1);
    const int       width = ((steep ? MAPHEIGHT : MAPWIDTH) + size - 1) / size;
    const int       height = ((steep ? MAPWIDTH : MAPHEIGHT) + size - 1) / size;
    const fixed_t   gradient = (fixed_t)(((int64_t)y1 - y0) * FRACUNIT / ((int64_t)x1 - x0));
    const fixed_t   halfwidth = (fixed_t)(sqrt((double)FRACUNIT * FRACUNIT + (double)gradient * gradient)
                                * 1.25 + 0.5);
    const int64_t   start = (int64_t)x0 + FRACUNIT / 2;
    const int64_t   end = (int64_t)x1 + FRACUNIT + FRACUNIT / 2;
    const int       first = MAX(0, (int)(start >> FRACBITS));
    const int       last = MIN(width, (int)((end + FRACMASK) >> FRACBITS));

    for (int x = first; x < last; x++)
    {
        const int64_t   column = (int64_t)x * FRACUNIT;
        const int64_t   left = MAX64(column, start);
        const int64_t   right = MIN64(column + FRACUNIT, end);
        const fixed_t   span = (fixed_t)(right - left);
        const int64_t   center = (int64_t)y0 + FRACUNIT
                            + (((left + span / 2 - x0 - FRACUNIT) * gradient) >> FRACBITS);
        const fixed_t   offset = FixedMul(ABS(gradient), span / 4);
        const int64_t   top = center - offset - halfwidth;
        const int64_t   bottom = center - offset + halfwidth;
        const int       firstrow = MAX(0, (int)(top >> FRACBITS));
        const int       lastrow = MIN(height, (int)((bottom + 2 * offset + FRACMASK) >> FRACBITS));

        for (int y = firstrow; y < lastrow; y++)
        {
            const int64_t   rowtop = (int64_t)y * FRACUNIT;
            const int64_t   rowbottom = rowtop + FRACUNIT;
            const int64_t   cover1 = MAX64(0, MIN64(rowbottom, bottom) - MAX64(rowtop, top));
            const int64_t   cover2 = MAX64(0, MIN64(rowbottom, bottom + 2 * offset) - MAX64(rowtop, top + 2 * offset));
            const fixed_t   coverage = FixedMul((fixed_t)((cover1 + cover2) / 2), span);
            const int       level = (coverage * 20 + FRACUNIT / 2) >> FRACBITS;

            if (level)
            {
                const int   px = (steep ? y : x) * size;
                const int   py = (steep ? x : y) * size;

                for (int row = py; row < MIN(py + size, MAPHEIGHT); row++)
                    for (int col = px; col < MIN(px + size, MAPWIDTH); col++)
                    {
                        byte    *dot = &mapscreen[row * MAPWIDTH + col];

                        *dot = AM_BlendWallPixel(*dot, color, level, tables);
                    }
            }
        }
    }
}

static void AM_DrawWuLine(fixed_t x0, fixed_t y0, fixed_t x1, fixed_t y1, const byte *color,
    const bool thick, const bool joinstart, const bool joinend, const bool translucent)
{
    if (AM_ClipMlineFrac(&x0, &y0, &x1, &y1))
    {
        bool    steep;
        bool    swapped;
        bool    fullstart, fullend;
        fixed_t gradient;
        fixed_t dx, dy;
        fixed_t xend;
        fixed_t yend1, yend2;
        fixed_t fpart;
        fixed_t rfpart;
        fixed_t intery;
        int     xpxl1;
        int     xpxl2;

        if (r_detail == r_detail_low)
        {
            x0 /= 2;
            y0 /= 2;
            x1 /= 2;
            y1 /= 2;
        }

        if (x0 == x1 && y0 == y1)
        {
            if (!joinstart)
                AM_PutAntialiasedDot(x0 >> FRACBITS, y0 >> FRACBITS, color, 100, thick, translucent);

            return;
        }

        if ((steep = (ABS64((int64_t)y1 - y0) > ABS64((int64_t)x1 - x0))))
        {
            SWAP(x0, y0);
            SWAP(x1, y1);
        }

        if ((swapped = (x0 > x1)))
        {
            SWAP(x0, x1);
            SWAP(y0, y1);
        }

        if (thick)
        {
            AM_DrawAntialiasedThickWall(x0, y0, x1, y1, steep, *color);
            return;
        }

        fullstart = (swapped ? joinend : joinstart);
        fullend = (swapped ? joinstart : joinend);

        dx = x1 - x0;
        dy = y1 - y0;
        gradient = (!dx ? FRACUNIT : (fixed_t)(((int64_t)dy << FRACBITS) / dx));

        // first endpoint
        xend = ((x0 + (FRACUNIT >> 1)) & ~FRACMASK);
        yend1 = y0 + FixedMul(gradient, xend - x0);
        xpxl1 = (xend >> FRACBITS);
        intery = yend1 + gradient;

        // second endpoint
        xend = ((x1 + (FRACUNIT >> 1)) & ~FRACMASK);
        yend2 = y1 + FixedMul(gradient, xend - x1);
        xpxl2 = (xend >> FRACBITS);

        if (xpxl1 == xpxl2)
        {
            const fixed_t   startgap = (fullstart ? FRACUNIT : FRACUNIT - ((x0 + (FRACUNIT >> 1)) & FRACMASK));
            const fixed_t   endgap = (fullend ? FRACUNIT : ((x1 + (FRACUNIT >> 1)) & FRACMASK));

            AM_DrawWuEndpoint(xpxl1, yend1, MAX(0, startgap + endgap - FRACUNIT),
                steep, color, thick, translucent);
            return;
        }

        AM_DrawWuEndpoint(xpxl1, yend1, (fullstart ? FRACUNIT :
            FRACUNIT - ((x0 + (FRACUNIT >> 1)) & FRACMASK)), steep, color, thick, translucent);

        AM_DrawWuEndpoint(xpxl2, yend2, (fullend ? FRACUNIT :
            ((x1 + (FRACUNIT >> 1)) & FRACMASK)), steep, color, thick, translucent);

        if (steep)
        {
            for (int x = xpxl1 + 1; x < xpxl2; x++)
            {
                const int   y = intery >> FRACBITS;

                fpart = (intery & FRACMASK);
                rfpart = FRACUNIT - fpart;

                AM_PutAntialiasedDot(y, x, color, AM_WuCoverage(rfpart), thick, translucent);
                AM_PutAntialiasedDot(y + 1, x, color, AM_WuCoverage(fpart), thick, translucent);
                intery += gradient;
            }
        }
        else
        {
            for (int x = xpxl1 + 1; x < xpxl2; x++)
            {
                const int   y = intery >> FRACBITS;

                fpart = (intery & FRACMASK);
                rfpart = FRACUNIT - fpart;

                AM_PutAntialiasedDot(x, y, color, AM_WuCoverage(rfpart), thick, translucent);
                AM_PutAntialiasedDot(x, y + 1, color, AM_WuCoverage(fpart), thick, translucent);
                intery += gradient;
            }
        }
    }
}

static inline void PUTTRANSLUCENTDOT(int x, int y, const byte *color)
{
    const int   size = (r_detail == r_detail_low ? 2 : 1);

    if (size == 2)
    {
        x &= ~1;
        y = LOWDOTY(y);
    }

    for (int row = 0; row < size; row++)
        for (int col = 0; col < size; col++)
        {
            const int   dotx = x + col;
            const int   doty = y + row * MAPWIDTH;

            if (dotx >= 0 && dotx < MAPWIDTH && doty >= 0 && doty < MAPAREA)
            {
                byte    *dot = mapscreen + doty + dotx;

                if (*dot != tinttab50[*color])
                    *dot = tinttab50[(*dot << 8) + *color];
            }
        }
}

//
// Classic Bresenham w/ whatever optimizations needed for speed
//
static void AM_DrawFline(int x0, int y0, int x1, int y1, const byte *color,
    void (*putdot)(int, int, const byte *))
{
    if (am_antialiasing)
    {
        AM_DrawWuLine(x0, y0, x1, y1, color, (putdot == PUTBIGDOT || putdot == PUTLOWBIGDOT),
            false, false, (putdot == PUTTRANSLUCENTDOT));
        return;
    }

    if (AM_ClipMline(&x0, &y0, &x1, &y1))
    {
        int dx = x1 - x0;
        int dy = y1 - y0;

        if (!dy)
        {
            // horizontal line
            const int   sx = SIGN(dx);

            x0 = BETWEEN(-1, x0, MAPWIDTH - 1);
            x1 = BETWEEN(-1, x1, MAPWIDTH - 1);

            putdot(x0, (y0 *= MAPWIDTH), color);

            while (x0 != x1)
                putdot((x0 += sx), y0, color);
        }
        else if (!dx)
        {
            // vertical line
            const int   sy = SIGN(dy) * MAPWIDTH;

            y0 = BETWEEN(-MAPWIDTH, y0 * MAPWIDTH, MAPBOTTOM);
            y1 = BETWEEN(-MAPWIDTH, y1 * MAPWIDTH, MAPBOTTOM);

            putdot(x0, y0, color);

            while (y0 != y1)
                putdot(x0, (y0 += sy), color);
        }
        else
        {
            const int   sx = SIGN(dx);
            const int   sy = SIGN(dy) * MAPWIDTH;

            putdot(x0, (y0 *= MAPWIDTH), color);

            if ((dx = ABS(dx)) > (dy = ABS(dy)))
            {
                // x-major line
                int error = (dy <<= 1) - dx;

                dx <<= 1;

                while (x0 != x1)
                {
                    const int   mask = ~(error >> 31);

                    putdot((x0 += sx), (y0 += (sy & mask)), color);
                    error += dy - (dx & mask);
                }
            }
            else if (dx < dy)
            {
                // y-major line
                int error = (dx <<= 1) - dy;

                dy <<= 1;
                y1 *= MAPWIDTH;

                while (y0 != y1)
                {
                    const int   mask = ~(error >> 31);

                    putdot((x0 += (sx & mask)), (y0 += sy), color);
                    error += dx - (dy & mask);
                }
            }
            else
                // diagonal line
                while (x0 != x1)
                    putdot((x0 += sx), (y0 += sy), color);
        }
    }
}

//
// Draws flat (floor/ceiling tile) aligned grid lines.
//
static void AM_DrawGrid(void)
{
    const fixed_t   minlen = (fixed_t)sqrt((double)m_w * m_w + (double)m_h * m_h);
    fixed_t         startx = m_x - (minlen - m_w) / 2;
    fixed_t         starty = m_y - (minlen - m_h) / 2;
    fixed_t         endx = startx + minlen;
    fixed_t         endy = starty + minlen;

    if (am_rotatemode)
    {
        startx -= m_h / 2;
        starty -= m_w / 2;
        endx += m_h / 2;
        endy += m_w / 2;
    }

    // Draw vertical gridlines
    for (fixed_t x = startx - ((startx - (bmaporgx >> FRACTOMAPBITS)) % gridwidth); x < endx; x += gridwidth)
    {
        mpoint_t    a = { x, starty };
        mpoint_t    b = { x, endy };

        if (am_rotatemode)
        {
            AM_RotatePoint(&a);
            AM_RotatePoint(&b);
        }

        if (am_correctaspectratio)
        {
            AM_CorrectAspectRatio(&a);
            AM_CorrectAspectRatio(&b);
        }

        AM_DrawFline(a.x, a.y, b.x, b.y, &gridcolor, putbigdot);
    }

    // Draw horizontal gridlines
    for (fixed_t y = starty - ((starty - (bmaporgy >> FRACTOMAPBITS)) % gridheight); y < endy; y += gridheight)
    {
        mpoint_t    a = { startx, y };
        mpoint_t    b = { endx,   y };

        if (am_rotatemode)
        {
            AM_RotatePoint(&a);
            AM_RotatePoint(&b);
        }

        if (am_correctaspectratio)
        {
            AM_CorrectAspectRatio(&a);
            AM_CorrectAspectRatio(&b);
        }

        AM_DrawFline(a.x, a.y, b.x, b.y, &gridcolor, putbigdot);
    }
}

static bool AM_DoorColor(unsigned short special, byte *color)
{
    if (special >= GenLockedBase && special < GenDoorBase)
    {
        if (!(special = ((special - GenLockedBase) & LockedKey) >> LockedKeyShift) || special == AllKeys)
            return false;
        else if (!(special = (special - 1) % 3))
            *color = reddoorcolor;
        else if (special == 1)
            *color = bluedoorcolor;
        else
            *color = yellowdoorcolor;

        return true;
    }

    switch (special)
    {
        case DR_Door_Red_OpenWaitClose:
        case D1_Door_Red_OpenStay:
        case SR_Door_Red_OpenStay_Fast:
        case S1_Door_Red_OpenStay_Fast:
            *color = reddoorcolor;
            return true;

        case DR_Door_Blue_OpenWaitClose:
        case D1_Door_Blue_OpenStay:
        case SR_Door_Blue_OpenStay_Fast:
        case S1_Door_Blue_OpenStay_Fast:
            *color = bluedoorcolor;
            return true;

        case DR_Door_Yellow_OpenWaitClose:
        case D1_Door_Yellow_OpenStay:
        case SR_Door_Yellow_OpenStay_Fast:
        case S1_Door_Yellow_OpenStay_Fast:
            *color = yellowdoorcolor;
            return true;

        default:
            return false;
    }
}

static void AM_QueueWallLine(const mpoint_t a, const mpoint_t b, const byte color,
    void (*putdot)(int, int, const byte *), const int priority)
{
    am_wallline_t   *wall = &walllines[numwalllines];

    wall->a = a;
    wall->b = b;
    wall->color = color;
    wall->putdot = putdot;
    wall->next = -1;

    if (wallheads[priority] < 0)
        wallheads[priority] = numwalllines;
    else
        walllines[walltails[priority]].next = numwalllines;

    walltails[priority] = numwalllines++;
}

static void AM_DrawWalls(void)
{
    for (int i = 0; i < numlines; i++)
    {
        const line_t            *line = &lines[i];
        const unsigned short    flags = line->flags;

        if ((flags & ML_MAPPED) && !(flags & ML_DONTDRAW))
        {
            const fixed_t   *lbbox = line->bbox;
            const fixed_t   *ambbox = am_frame.bbox;

            if (lbbox[BOXLEFT] <= ambbox[BOXRIGHT]
                && lbbox[BOXRIGHT] >= ambbox[BOXLEFT]
                && lbbox[BOXBOTTOM] <= ambbox[BOXTOP]
                && lbbox[BOXTOP] >= ambbox[BOXBOTTOM])
            {
                mpoint_t                a = { line->v1->x >> FRACTOMAPBITS, line->v1->y >> FRACTOMAPBITS };
                mpoint_t                b = { line->v2->x >> FRACTOMAPBITS, line->v2->y >> FRACTOMAPBITS };
                const unsigned short    special = line->special;
                byte                    doorcolor;
                const sector_t          *front = line->frontsector;
                const sector_t          *back = line->backsector;

                if (am_rotatemode)
                {
                    AM_RotatePoint(&a);
                    AM_RotatePoint(&b);
                }

                if (am_correctaspectratio)
                {
                    AM_CorrectAspectRatio(&a);
                    AM_CorrectAspectRatio(&b);
                }

                if (AM_OPTION_COLOR(am_secretcolor) != am_secretcolor_none
                    && (front->secretdiscovered || (back && back->secretdiscovered)))
                    AM_QueueWallLine(a, b, secretcolor, (!back ? putbigwalldot : putbigdot), SECRETPRIORITY);
                else if (special && AM_DoorColor(special, &doorcolor))
                    AM_QueueWallLine(a, b, doorcolor, putbigdot, DOORPRIORITY);
                else if (!back || (flags & ML_SECRET))
                    AM_QueueWallLine(a, b, wallcolor, putbigwalldot, WALLPRIORITY);
                else if (isteleportline[special] && back->ceilingheight != back->floorheight
                    && ((flags & ML_TELEPORTTRIGGERED) || isteleport[back->floorpic]) && !(flags & ML_SECRET))
                    AM_QueueWallLine(a, b, teleportercolor, putbigdot, TELEPORTERPRIORITY);
                else if (back->floorheight != front->floorheight)
                    AM_QueueWallLine(a, b, fdwallcolor, putbigdot, FDWALLPRIORITY);
                else if (back->ceilingheight != front->ceilingheight)
                    AM_QueueWallLine(a, b, cdwallcolor, putbigdot, CDWALLPRIORITY);
            }
        }
    }
}

static void AM_DrawWalls_AllMap(void)
{
    for (int i = 0; i < numlines; i++)
    {
        const line_t            *line = &lines[i];
        const unsigned short    flags = line->flags;

        if (!(flags & ML_DONTDRAW))
        {
            const fixed_t   *lbbox = line->bbox;
            const fixed_t   *ambbox = am_frame.bbox;

            if (lbbox[BOXLEFT] <= ambbox[BOXRIGHT]
                && lbbox[BOXRIGHT] >= ambbox[BOXLEFT]
                && lbbox[BOXBOTTOM] <= ambbox[BOXTOP]
                && lbbox[BOXTOP] >= ambbox[BOXBOTTOM])
            {
                mpoint_t                a = { line->v1->x >> FRACTOMAPBITS, line->v1->y >> FRACTOMAPBITS };
                mpoint_t                b = { line->v2->x >> FRACTOMAPBITS, line->v2->y >> FRACTOMAPBITS };
                const unsigned short    special = line->special;
                byte                    doorcolor;
                const sector_t          *front = line->frontsector;
                const sector_t          *back = line->backsector;

                if (am_rotatemode)
                {
                    AM_RotatePoint(&a);
                    AM_RotatePoint(&b);
                }

                if (am_correctaspectratio)
                {
                    AM_CorrectAspectRatio(&a);
                    AM_CorrectAspectRatio(&b);
                }

                if (AM_OPTION_COLOR(am_secretcolor) != am_secretcolor_none
                    && ((front && front->secretdiscovered) || (back && back->secretdiscovered)))
                    AM_QueueWallLine(a, b, secretcolor, (!back ? putbigwalldot : putbigdot), SECRETPRIORITY);
                else if (special && AM_DoorColor(special, &doorcolor))
                    AM_QueueWallLine(a, b, ((flags & ML_MAPPED) ? doorcolor : allmapcdwallcolor),
                        putbigdot, ((flags & ML_MAPPED) ? DOORPRIORITY : ALLMAPCDWALLPRIORITY));
                else
                {
                    if (!back || (flags & ML_SECRET))
                        AM_QueueWallLine(a, b, ((flags & ML_MAPPED) ? wallcolor : allmapwallcolor),
                            putbigwalldot, ((flags & ML_MAPPED) ? WALLPRIORITY : ALLMAPWALLPRIORITY));
                    else if (isteleportline[special]
                        && ((flags & ML_TELEPORTTRIGGERED) || isteleport[back->floorpic]))
                        AM_QueueWallLine(a, b, ((flags & ML_MAPPED) ? teleportercolor : allmapfdwallcolor),
                            putbigdot, ((flags & ML_MAPPED) ? TELEPORTERPRIORITY : ALLMAPFDWALLPRIORITY));
                    else if (back->floorheight != front->floorheight)
                        AM_QueueWallLine(a, b, ((flags & ML_MAPPED) ? fdwallcolor : allmapfdwallcolor),
                            putbigdot, ((flags & ML_MAPPED) ? FDWALLPRIORITY : ALLMAPFDWALLPRIORITY));
                    else if (back->ceilingheight != front->ceilingheight)
                        AM_QueueWallLine(a, b, ((flags & ML_MAPPED) ? cdwallcolor : allmapcdwallcolor),
                            putbigdot, ((flags & ML_MAPPED) ? CDWALLPRIORITY : ALLMAPCDWALLPRIORITY));
                }
            }
        }
    }
}

static void AM_DrawWalls_Cheating(void)
{
    const bool  secretcolor2 = (AM_OPTION_COLOR(am_secretcolor) != am_secretcolor_none
                    && iddttics % 20 < 9);

    for (int i = 0; i < numlines; i++)
    {
        const line_t    *line = &lines[i];
        const fixed_t   *lbbox = line->bbox;
        const fixed_t   *ambbox = am_frame.bbox;

        if (lbbox[BOXLEFT] <= ambbox[BOXRIGHT]
            && lbbox[BOXRIGHT] >= ambbox[BOXLEFT]
            && lbbox[BOXBOTTOM] <= ambbox[BOXTOP]
            && lbbox[BOXTOP] >= ambbox[BOXBOTTOM])
        {
            mpoint_t                a = { line->v1->x >> FRACTOMAPBITS, line->v1->y >> FRACTOMAPBITS };
            mpoint_t                b = { line->v2->x >> FRACTOMAPBITS, line->v2->y >> FRACTOMAPBITS };
            const unsigned short    special = line->special;
            byte                    doorcolor;
            const sector_t          *front = line->frontsector;
            const sector_t          *back = line->backsector;
            const unsigned short    flags = line->flags;

            if (am_rotatemode)
            {
                AM_RotatePoint(&a);
                AM_RotatePoint(&b);
            }

            if (am_correctaspectratio)
            {
                AM_CorrectAspectRatio(&a);
                AM_CorrectAspectRatio(&b);
            }

            if ((front->secretdiscovered || (back && back->secretdiscovered))
                && AM_OPTION_COLOR(am_secretcolor) != am_secretcolor_none)
                AM_QueueWallLine(a, b, secretcolor, (!back ? putbigwalldot : putbigdot), SECRETPRIORITY);
            else if (!front->secretdiscovered && (!back || !back->secretdiscovered)
                && (front->special == Secret || (front->special & SECRET_MASK)
                || (back && (back->special == Secret || (back->special & SECRET_MASK)))) && secretcolor2)
                AM_QueueWallLine(a, b, secretcolor,
                    (!back || (flags & ML_SECRET) || front->floorheight == front->ceilingheight ?
                    putbigwalldot : putbigdot), SECRETPRIORITY);
            else if (special && AM_DoorColor(special, &doorcolor))
                AM_QueueWallLine(a, b, doorcolor, putbigdot, DOORPRIORITY);
            else if (!back || (flags & ML_SECRET))
                AM_QueueWallLine(a, b, wallcolor, putbigwalldot, WALLPRIORITY);
            else if (isteleportline[special] || isteleport[back->floorpic])
                AM_QueueWallLine(a, b, teleportercolor, putbigdot, TELEPORTERPRIORITY);
            else if (back->floorheight != front->floorheight)
                AM_QueueWallLine(a, b, fdwallcolor, putbigdot, FDWALLPRIORITY);
            else if (back->ceilingheight != front->ceilingheight)
                AM_QueueWallLine(a, b, cdwallcolor, putbigdot, CDWALLPRIORITY);
            else
                AM_QueueWallLine(a, b, tswallcolor, putbigdot, TSWALLPRIORITY);
        }
    }
}

static void AM_DrawWallLayers(void)
{
    if (numlines > maxwalllines)
    {
        walllines = I_Realloc(walllines, (size_t)numlines * sizeof(*walllines));
        maxwalllines = numlines;
    }

    for (int layer = 0; layer <= SECRETPRIORITY; layer++)
        wallheads[layer] = -1;

    numwalllines = 0;

    if (viewplayer->cheats & (CF_ALLMAP | CF_ALLMAP_THINGS))
        AM_DrawWalls_Cheating();
    else if (viewplayer->powers[pw_allmap])
        AM_DrawWalls_AllMap();
    else
        AM_DrawWalls();

    for (int layer = 0; layer <= SECRETPRIORITY; layer++)
        for (int i = wallheads[layer]; i >= 0; i = walllines[i].next)
        {
            const am_wallline_t  *wall = &walllines[i];

            AM_DrawFline(wall->a.x, wall->a.y, wall->b.x, wall->b.y,
                &wall->color, wall->putdot);
        }
}

static void AM_DrawPlayerArrow(const mline_t *lineguy, const int lineguylines, const angle_t angle,
    const fixed_t x, const fixed_t y, const int offset, void (*putdot)(int, int, const byte *))
{
    for (int i = 0; i < lineguylines; i++)
    {
        const mline_t   line = lineguy[i];
        int             x1 = line.a.x - offset;
        int             y1 = line.a.y;
        int             x2 = line.b.x - offset;
        int             y2 = line.b.y;

        AM_Rotate(&x1, &y1, angle);
        AM_Rotate(&x2, &y2, angle);

        if (am_correctaspectratio)
        {
            y1 = y1 * 5 / 6;
            y2 = y2 * 5 / 6;
        }

        AM_DrawFline(x + x1, y + y1, x + x2, y + y2, &playercolor, putdot);
    }
}

static void AM_DrawThingTriangle(const mline_t *lineguy, const int lineguylines,
    const fixed_t scale, const angle_t angle, const fixed_t x, const fixed_t y,
    const byte color, void (*putdot)(int, int, const byte *))
{
    for (int i = 0; i < lineguylines; i++)
    {
        const mline_t   line = lineguy[i];
        fixed_t         x1 = FixedMul(line.a.x, scale);
        fixed_t         y1 = FixedMul(line.a.y, scale);
        fixed_t         x2 = FixedMul(line.b.x, scale);
        fixed_t         y2 = FixedMul(line.b.y, scale);

        AM_Rotate(&x1, &y1, angle);
        AM_Rotate(&x2, &y2, angle);

        if (am_correctaspectratio)
        {
            y1 = y1 * 5 / 6;
            y2 = y2 * 5 / 6;
        }

        AM_DrawFline(x + x1, y + y1, x + x2, y + y2, &color, putdot);
    }
}

static void AM_DrawPlayer(void)
{
    static const mline_t modernplayerarrow[MODERNPLAYERARROWLINES] =
    {
        { {  84260,                      0 }, { -73728,                  62447 } },
        { { -73728,                  62447 }, { MODERNARROWPATHANCHOR,       0 } },
        { { MODERNARROWPATHANCHOR,       0 }, { -73728,                 -62447 } },
        { { -73728,                 -62447 }, {  84260,                      0 } }
    };

    static const mline_t vanillaplayerarrow[VANILLAPLAYERARROWLINES] =
    {
        { { VANILLAARROWPATHANCHOR,      0 }, { -39652,                      0 } }, //  -
        { { -39652,                      0 }, {  74898,                      0 } }, //  -------
        { {  74898,                      0 }, {  39652,                  17623 } }, //  ------>
        { {  74898,                      0 }, {  39652,                 -17623 } },
        { { VANILLAARROWPATHANCHOR,      0 }, { -74898,                  17623 } }, // >------>
        { { VANILLAARROWPATHANCHOR,      0 }, { -74898,                 -17623 } },
        { { -39652,                      0 }, { VANILLAARROWPATHANCHOR,  17623 } }, // >>----->
        { { -39652,                      0 }, { VANILLAARROWPATHANCHOR, -17623 } }
    };

    static const mline_t cheatplayerarrow[CHEATPLAYERARROWLINES] =
    {
        { { VANILLAARROWPATHANCHOR,      0 }, { -39652,                      0 } }, //  -
        { { -39652,                      0 }, { -30840,                      0 } }, //  --
        { { -30840,                      0 }, {  -7343,                      0 } }, //  ---
        { {  -7343,                      0 }, {  74898,                      0 } }, //  -------
        { {  74898,                      0 }, {  39652,                  11748 } }, //  ------>
        { {  74898,                      0 }, {  39652,                 -11748 } },
        { { VANILLAARROWPATHANCHOR,      0 }, { -74898,                  11748 } }, // >------>
        { { VANILLAARROWPATHANCHOR,      0 }, { -74898,                 -11748 } },
        { { -39652,                      0 }, { VANILLAARROWPATHANCHOR,  11748 } }, // >>----->
        { { -39652,                      0 }, { VANILLAARROWPATHANCHOR, -11748 } },
        { { -30840,                      0 }, { -30840,                 -11748 } }, // >>-d--->
        { { -30840,                 -11748 }, { -19091,                 -11748 } },
        { { -19091,                 -11748 }, { -19091,                  17623 } },
        { {  -7343,                      0 }, {  -7343,                 -11748 } }, // >>-dd-->
        { {  -7343,                 -11748 }, {   4405,                 -11748 } },
        { {   4405,                 -11748 }, {   4405,                  17623 } },
        { {  16154,                  17623 }, {  16154,                 -10070 } }, // >>-ddt->
        { {  16154,                 -10070 }, {  18357,                 -12273 } },
        { {  18357,                 -12273 }, {  23203,                 -10070 } }
    };

    const mobj_t    *mo = viewplayer->mo;
    const int       invisibility = viewplayer->powers[pw_invisibility];
    mpoint_t        point = { mo->x >> FRACTOMAPBITS, mo->y >> FRACTOMAPBITS };
    angle_t         angle = ANG90 >> ANGLETOFINESHIFT;

    void (*putdot)(int, int, const byte *) = (invisibility
        && (invisibility > STARTFLASHING || (invisibility & FLASHONTIC)) ? &PUTTRANSLUCENTDOT : putbigdot);

    if (am_rotatemode)
        AM_RotatePoint(&point);
    else
        angle = viewangle >> ANGLETOFINESHIFT;

    if (am_correctaspectratio)
        AM_CorrectAspectRatio(&point);

    if (am_playerarrow == am_playerarrow_vanilla)
    {
        const int   offset = (am_path ? VANILLAARROWPATHANCHOR : 0);

        if (viewplayer->cheats & (CF_ALLMAP | CF_ALLMAP_THINGS))
            AM_DrawPlayerArrow(cheatplayerarrow, CHEATPLAYERARROWLINES, angle, point.x, point.y,
                offset, putdot);
        else
            AM_DrawPlayerArrow(vanillaplayerarrow, VANILLAPLAYERARROWLINES, angle, point.x, point.y,
                offset, putdot);
    }
    else
        AM_DrawPlayerArrow(modernplayerarrow, MODERNPLAYERARROWLINES, angle, point.x, point.y,
            MODERNARROWPATHANCHOR, putdot);
}

#define THINGTRIANGLELINES  3

const mline_t thingtriangle[THINGTRIANGLELINES] =
{
    { { -32768, -45875 }, {  65536,      0 } },
    { {  65536,      0 }, { -32768,  45875 } },
    { { -32768,  45875 }, { -32768, -45875 } }
};

static void AM_DrawThings(void)
{
    const angle_t   angleoffset = (am_rotatemode ? viewangle - ANG90 : 0);

    for (int i = 0; i < numsectors; i++)
        for (mobj_t *thing = sectors[i].thinglist; thing; thing = thing->snext)
            if ((!thing->player || thing->player->mo != thing)
                && !(thing->flags2 & MF2_DONTMAP) && thing->interpolate)
            {
                angle_t     angle;
                mpoint_t    point = { 0, 0 };
                const int   flags = thing->flags;
                int         fx, fy;
                int         width;

                if (consoleactive || paused || (viewplayer->cheats & CF_FREEZE))
                {
                    angle = thing->angle;
                    point.x = thing->x >> FRACTOMAPBITS;
                    point.y = thing->y >> FRACTOMAPBITS;
                }
                else
                {
                    angle = R_InterpolateAngle(thing->oldangle, thing->angle);
                    point.x = (thing->oldx + FixedMul(thing->x - thing->oldx, fractionaltic)) >> FRACTOMAPBITS;
                    point.y = (thing->oldy + FixedMul(thing->y - thing->oldy, fractionaltic)) >> FRACTOMAPBITS;
                }

                if (am_rotatemode)
                    AM_RotatePoint(&point);

                if (am_correctaspectratio)
                    AM_CorrectAspectRatio(&point);

                if (!(flags & MF_SHOOTABLE) && !(flags & MF_CORPSE))
                    width = (12 << FRACBITS) >> FRACTOMAPBITS;
                else
                {
                    const short sprite = sprites[thing->sprite].spriteframes[0].lump[0];

                    width = (BETWEEN(65 << FRACBITS, MIN(spritewidth[sprite], spriteheight[sprite]),
                        80 << FRACBITS) >> FRACTOMAPBITS) / 3;
                }

                if ((fx = CXMTOF(point.x)) >= -width && fx <= MAPWIDTH + width
                    && (fy = CYMTOF(point.y)) >= -width && fy <= MAPHEIGHT + width)
                    AM_DrawThingTriangle(thingtriangle, THINGTRIANGLELINES, width,
                        (angle - angleoffset) >> ANGLETOFINESHIFT, point.x, point.y,
                        ((flags & MF_CORPSE) ? corpsecolor : mobjinfo[thing->type].automapcolor),
                        ((flags & MF_FUZZ) ? PUTTRANSLUCENTDOT : putbigdot));
            }
}

static void AM_DrawBloodSplats(void)
{
    const angle_t   angleoffset = (am_rotatemode ? viewangle - ANG90 : 0);

    for (int i = 0; i < numsectors; i++)
        for (bloodsplat_t *splat = sectors[i].splatlist; splat; splat = splat->next)
        {
            mpoint_t    point = { splat->x >> FRACTOMAPBITS, splat->y >> FRACTOMAPBITS };
            int         fx, fy;

            if (am_rotatemode)
                AM_RotatePoint(&point);

            if (am_correctaspectratio)
                AM_CorrectAspectRatio(&point);

            if ((fx = CXMTOF(point.x)) >= -BLOODSPLATWIDTH && fx <= MAPWIDTH + BLOODSPLATWIDTH
                && (fy = CYMTOF(point.y)) >= -BLOODSPLATWIDTH && fy <= MAPHEIGHT + BLOODSPLATWIDTH)
                AM_DrawThingTriangle(thingtriangle, THINGTRIANGLELINES, BLOODSPLATWIDTH,
                    (splat->angle - angleoffset) >> ANGLETOFINESHIFT, point.x, point.y,
                    bloodsplatcolor, putbigdot);
        }
}

#define MARKWIDTH       10
#define MARKHEIGHT      14
#define MARKCARETWIDTH  2

const char *marknums[] =
{
    "0000000000002222220002211112200211111120021122112002112211200211221120"
    "0211221120021122112002112211200211111120022111122000222222000000000000",
    "0000000000000222200000221120000021112000002111200000221120000002112000"
    "0002112000000211200000221122000021111200002111120000222222000000000000",
    "0000000000002222220002211112200211111120021122112002222211200002211120"
    "0022111220022111220002111222200211111120021111112002222222200000000000",
    "0000000000002222220002211112200211111120021122112002222211200002111220"
    "0002111120022222112002112211200211111120022111122000222222000000000000",
    "0000000000000022222000002111200002211120000211112000221111200021121120"
    "0221121120021111111002111111100222221120000002112000000222200000000000",
    "0000000000022222222002111111200211111120021122222002112222000211111220"
    "0211111120022222112002112211200211111120022111122000222222000000000000",
    "0000000000002222220002211112200211111120021122112002112222200211111220"
    "0211111120021122112002112211200211111120022111122000222222000000000000",
    "0000000000022222222002111111200211111120022222112000002112200002211200"
    "0002112200002211200000211220000021120000002112000000222200000000000000",
    "0000000000002222220002211112200211111120021122112002112211200221111220"
    "0211111120021122112002112211200211111120022111122000222222000000000000",
    "0000000000002222220002211112200211111120021122112002112211200211111120"
    "0221111120022222112002112211200211111120022111122000222222000000000000"
};

const char *bigmarknums[] =
{
    "2222222222222222222222111111222211111122221122112222112211222211221122"
    "2211221122221122112222112211222211111122221111112222222222222222222222",
    "0022222200002222220022221122002222112200221111220022111122002222112200"
    "2222112200222211222222221122222211111122221111112222222222222222222222",
    "2222222222222222222222111111222211111122222222112222222211222211111122"
    "2211111122221122222222112222222211111122221111112222222222222222222222",
    "2222222222222222222222111111222211111122222222112222222211220022111122"
    "0022111122222222112222222211222211111122221111112222222222222222222222",
    "2222222222222222222222112211222211221122221122112222112211222211111122"
    "2211111122222222112222222211220000221122000022112200002222220000222222",
    "2222222222222222222222111111222211111122221122222222112222222211111122"
    "2211111122222222112222222211222211111122221111112222222222222222222222",
    "2222222222222222222222111111222211111122221122222222112222222211111122"
    "2211111122221122112222112211222211111122221111112222222222222222222222",
    "2222222222222222222222111111222211111122222222112222222211222222112222"
    "2222112222221122220022112222002211220000221122000022222200002222220000",
    "2222222222222222222222111111222211111122221122112222112211222211111122"
    "2211111122221122112222112211222211111122221111112222222222222222222222",
    "2222222222222222222222111111222211111122221122112222112211222211111122"
    "2211111122222222112222222211222211111122221111112222222222222222222222"
};

static void AM_MarkPosition(const am_mark_t *textmark, int *x, int *y, fixed_t *fracx, fixed_t *fracy)
{
    mpoint_t    point = { textmark->x, textmark->y };

    if (am_rotatemode)
        AM_RotatePoint(&point);

    if (am_correctaspectratio)
        AM_CorrectAspectRatio(&point);

    if (am_antialiasing && r_detail != r_detail_low)
    {
        const fixed_t   fx = CXMTOFFRAC(point.x);
        const fixed_t   fy = CYMTOFFRAC(point.y);

        *x = fx >> FRACBITS;
        *y = fy >> FRACBITS;
        *fracx = fx & FRACMASK;
        *fracy = fy & FRACMASK;
    }
    else
    {
        *x = CXMTOF(point.x);
        *y = CYMTOF(point.y);
        *fracx = *fracy = 0;
    }
}

static byte AM_BlendMarkPixel(const byte background, const byte foreground, const fixed_t coverage)
{
    const int   level = (int)(((int64_t)coverage * 10 + FRACUNIT / 2) >> FRACBITS);
    const byte  *tables[] = { NULL, tinttab90, tinttab80, tinttab70, tinttab60,
                    tinttab50, tinttab40, tinttab30, tinttab20, tinttab10, NULL };

    if (!level)
        return background;

    return (level == 10 ? foreground : tables[level][(background << 8) + foreground]);
}

static bool AM_DrawMarkBitmap(const char *bitmap, const int width, const int height,
    const int x, const int y, const fixed_t fracx, const fixed_t fracy)
{
    const fixed_t weights[] =
    {
        FixedMul(FRACUNIT - fracx, FRACUNIT - fracy),
        FixedMul(fracx, FRACUNIT - fracy),
        FixedMul(FRACUNIT - fracx, fracy),
        FixedMul(fracx, fracy)
    };

    const int   startx = MAX(0, -x);
    const int   starty = MAX(0, -y);
    const int   endx = MIN(width + !!fracx, MAPWIDTH - x);
    const int   endy = MIN(height + !!fracy, MAPHEIGHT - y);
    bool        visible = false;

    for (int row = starty; row < endy; row++)
        for (int col = startx; col < endx; col++)
        {
            fixed_t coverage = 0;
            fixed_t shadow = 0;

            // Combine coverage before blending so adjacent glyph pixels remain solid.
            for (int i = 0; i < 4; i++)
            {
                const int   sx = col - (i & 1);
                const int   sy = row - (i >> 1);

                if (weights[i] && (unsigned int)sx < (unsigned int)width
                    && (unsigned int)sy < (unsigned int)height)
                {
                    const char  pixel = bitmap[(size_t)sy * width + sx];

                    if (pixel == '1')
                        coverage += weights[i];
                    else if (pixel == '2')
                        shadow += weights[i];
                }
            }

            if (coverage || shadow)
            {
                byte    *dest = &mapscreen[(y + row) * MAPWIDTH + x + col];

                if (shadow && coverage < FRACUNIT)
                    *dest = AM_BlendMarkPixel(*dest, tinttab40[*dest],
                        FixedDiv(shadow, FRACUNIT - coverage));

                *dest = AM_BlendMarkPixel(*dest, markcolor, coverage);
                visible = true;
            }
        }

    return visible;
}

static bool AM_DrawNumberedMark(const int i, const char *nums[])
{
    int     number = i + 1;
    int     temp = number;
    int     digits = 1;
    int     x, y;
    fixed_t fracx, fracy;
    bool    visible = false;

    AM_MarkPosition(&mark[i], &x, &y, &fracx, &fracy);
    x -= MARKWIDTH / 2 - 1;
    y -= MARKHEIGHT / 2 + 1;

    while ((temp /= 10))
        digits++;

    x += (digits - 1) * MARKWIDTH / 2;
    x -= (number % 10 == 1);
    x -= (number / 10 == 1);

    do
    {
        const int   digit = number % 10;

        x += (i > 0 && digit == 1);

        if (r_detail == r_detail_low)
        {
            x += (x & 1);
            y += (y & 1);
        }

        visible |= AM_DrawMarkBitmap(nums[digit], MARKWIDTH, MARKHEIGHT, x, y, fracx, fracy);

        x -= MARKWIDTH - 2;

        if (r_detail == r_detail_low)
            x--;
    } while ((number /= 10) > 0);

    return visible;
}

static void AM_DrawMarks(const char *nums[])
{
    for (int i = 0; i < nummarks; i++)
        if (!*mark[i].text)
            AM_DrawNumberedMark(i, nums);
}

static struct
{
    char    *pixels;
    int     left, right, height;
    int     width;
} markbitmap;

static void AM_LayoutMarkGlyph(const int x, const int y, const patch_t *patch, const int width,
    const int color, const int background, const bool italics, const byte *tinttab)
{
    if (!markbitmap.pixels)
    {
        markbitmap.left = MIN(markbitmap.left, x);
        markbitmap.right = MAX(markbitmap.right, x + width);
        markbitmap.height = MAX(markbitmap.height, y + LITTLESHORT(patch->height));
        return;
    }

    for (int col = 0; col < width; col++)
    {
        const column_t *column = (const column_t *)((const byte *)patch + LITTLELONG(patch->columnoffset[col]));

        while (column->topdelta != 0xFF)
        {
            const byte  *source = (const byte *)column + 3;
            const int   bx = x - markbitmap.left + col;

            for (int row = 0; row < column->length; row++)
            {
                const int   by = y + column->topdelta + row + 1;

                if (source[row] && (unsigned int)bx < (unsigned int)markbitmap.width
                    && (unsigned int)by < (unsigned int)markbitmap.height)
                    markbitmap.pixels[(size_t)by * markbitmap.width + bx] = '1';
            }

            column = (const column_t *)((const byte *)column + column->length + 4);
        }
    }
}

static int AM_LayoutMarkText(const char *text, const int caret, int *caretx)
{
    if (caret >= 0)
    {
        char    prefix[AM_MARKTEXTSIZE];

        memcpy(prefix, text, caret);
        prefix[caret] = '\0';
        *caretx = C_LayoutText(0, prefix, '\0', '\0', AM_LayoutMarkGlyph);

        if (text[caret])
        {
            const int   suffixx = *caretx + MARKCARETWIDTH + 1;

            return suffixx + C_LayoutText(suffixx, text + caret,
                (caret ? text[caret - 1] : '\0'),
                (caret > 1 ? text[caret - 2] : '\0'), AM_LayoutMarkGlyph);
        }

        return *caretx;
    }

    return C_LayoutText(0, text, '\0', '\0', AM_LayoutMarkGlyph);
}

static int AM_MeasureMarkText(const char *text, const int caret, int *caretx)
{
    markbitmap.pixels = NULL;
    markbitmap.left = markbitmap.right = 0;
    markbitmap.height = CONSOLELINEHEIGHT;

    const int   advance = AM_LayoutMarkText(text, caret, caretx);

    if (caret >= 0)
    {
        markbitmap.left = MIN(markbitmap.left, *caretx);
        markbitmap.right = MAX(markbitmap.right, *caretx + MARKCARETWIDTH);
    }

    if (markbitmap.right > markbitmap.left)
    {
        markbitmap.left--;
        markbitmap.right++;
        markbitmap.height += 2;
    }

    markbitmap.width = markbitmap.right - markbitmap.left;
    return advance;
}

static bool AM_MarkTextFitsMinimap(const char *text)
{
    const int   len = (int)strlen(text);

    for (int caret = 0; caret <= len; caret++)
    {
        int caretx;

        AM_MeasureMarkText(text, caret, &caretx);

        if (markbitmap.width > MINIMAPWIDTH)
            return false;
    }

    return true;
}

static void AM_OutlineMarkBitmap(char *bitmap, const int width, const int height)
{
    for (int row = 1; row < height - 1; row++)
        for (int col = 1; col < width - 1; col++)
            if (bitmap[(size_t)row * width + col] == '1')
                for (int dy = -1; dy <= 1; dy++)
                    for (int dx = -1; dx <= 1; dx++)
                    {
                        char    *pixel = &bitmap[(size_t)(row + dy) * width + col + dx];

                        if (*pixel == '0')
                            *pixel = '2';
                    }
}

static bool AM_DrawTextMark(const am_mark_t *textmark, const int caret, const bool fitwidth)
{
    static char     *bitmap;
    static size_t   bitmapcapacity;
    const bool      showcaret = (caret >= 0 && !(((I_GetTimeMS() - markcarettime) / CARETBLINKTIME) % 2));
    int             caretx = 0;
    int             x, y;
    const int       advance = AM_MeasureMarkText(textmark->text, caret, &caretx);
    const size_t    bitmapsize = (size_t)markbitmap.width * markbitmap.height;
    fixed_t         fracx, fracy;

    if (!markbitmap.width)
        return false;

    if (bitmapsize > bitmapcapacity)
        bitmap = I_Realloc(bitmap, (bitmapcapacity = bitmapsize));

    memset(bitmap, '0', bitmapsize);

    markbitmap.pixels = bitmap;

    AM_LayoutMarkText(textmark->text, caret, &caretx);

    if (showcaret)
        for (int row = 0; row < CONSOLELINEHEIGHT; row++)
            for (int col = 0; col < MARKCARETWIDTH; col++)
                bitmap[(size_t)(row + 1) * markbitmap.width + caretx - markbitmap.left + col] = '1';

    AM_OutlineMarkBitmap(bitmap, markbitmap.width, markbitmap.height);
    AM_MarkPosition(textmark, &x, &y, &fracx, &fracy);

    x += markbitmap.left - advance / 2;
    y -= CONSOLELINEHEIGHT / 2 + 1;

    if (fitwidth)
    {
        const int   maxx = MAX(0, MAPWIDTH - markbitmap.width);

        if (x < 0 || x >= maxx)
        {
            x = MAX(0, MIN(x, maxx));
            fracx = 0;
        }
    }

    return AM_DrawMarkBitmap(bitmap, markbitmap.width, markbitmap.height, x, y, fracx, fracy);
}

static void AM_DrawTextMarks(void)
{
    for (int i = 0; i < nummarks; i++)
        if (*mark[i].text)
            AM_DrawTextMark(&mark[i], -1, false);
}

const int lengths[] =
{
    500,
    2000,
    5000,
    INT_MAX
};

static void AM_DrawPathLine(const mpoint_t start, const mpoint_t end, const bool joinstart, const bool joinend)
{
    if (am_antialiasing)
        AM_DrawWuLine(start.x, start.y, end.x, end.y, &pathcolor, false, joinstart, joinend, false);
    else
        AM_DrawFline(start.x, start.y, end.x, end.y, &pathcolor, putbigdot);
}

static void AM_DrawPath(void)
{
    const int   first = MAX(1, numbreadcrumbs - lengths[am_pathlength]);
    const int   firstblock = first / PATHBLOCKSIZE;
    const int   numblocks = (numbreadcrumbs + PATHBLOCKSIZE - 1) / PATHBLOCKSIZE;
    mpoint_t    player = { viewx >> FRACTOMAPBITS, viewy >> FRACTOMAPBITS };
    mpoint_t    end = { breadcrumb[numbreadcrumbs - 1].x >> FRACTOMAPBITS,
                        breadcrumb[numbreadcrumbs - 1].y >> FRACTOMAPBITS };
    bool        joined = false;

    AM_EnsurePathBlocks();

    if (am_antialiasing)
    {
        if (MAPAREA > maxpathpixels)
        {
            pathcoverage = I_Realloc(pathcoverage, (size_t)MAPAREA * sizeof(*pathcoverage));
            pathpixels = I_Realloc(pathpixels, (size_t)MAPAREA * sizeof(*pathpixels));
            memset(pathcoverage, 0, (size_t)MAPAREA * sizeof(*pathcoverage));
            maxpathpixels = MAPAREA;
        }

        collectingpath = true;
    }

    for (int blockindex = firstblock; blockindex < numblocks; blockindex++)
    {
        const pathblock_t   *block = &pathblocks[blockindex];
        const int           blockstart = blockindex * PATHBLOCKSIZE;
        const int           blockend = MIN(numbreadcrumbs, blockstart + PATHBLOCKSIZE);

        if (block->right < am_frame.bbox[BOXLEFT] || block->left > am_frame.bbox[BOXRIGHT]
            || block->top < am_frame.bbox[BOXBOTTOM] || block->bottom > am_frame.bbox[BOXTOP])
        {
            joined = false;
            continue;
        }

        for (int i = MAX(first, MAX(1, blockstart)); i < blockend; i++)
        {
            mpoint_t    start = { breadcrumb[i - 1].x >> FRACTOMAPBITS, breadcrumb[i - 1].y >> FRACTOMAPBITS };

            end.x = breadcrumb[i].x >> FRACTOMAPBITS;
            end.y = breadcrumb[i].y >> FRACTOMAPBITS;

            if (ABS(start.x - end.x) > 4 * FRACUNIT || ABS(start.y - end.y) > 4 * FRACUNIT)
            {
                joined = false;
                continue;
            }

            if (am_rotatemode)
            {
                AM_RotatePoint(&start);
                AM_RotatePoint(&end);
            }

            if (am_correctaspectratio)
            {
                AM_CorrectAspectRatio(&start);
                AM_CorrectAspectRatio(&end);
            }

            AM_DrawPathLine(start, end, joined, true);
            joined = true;
        }
    }

    if (numbreadcrumbs > 1)
    {
        end.x = breadcrumb[numbreadcrumbs - 1].x >> FRACTOMAPBITS;
        end.y = breadcrumb[numbreadcrumbs - 1].y >> FRACTOMAPBITS;

        if (am_rotatemode)
        {
            AM_RotatePoint(&end);
            AM_RotatePoint(&player);
        }

        if (am_correctaspectratio)
        {
            AM_CorrectAspectRatio(&end);
            AM_CorrectAspectRatio(&player);
        }

        if (ABS(end.x - player.x) <= 4 * FRACUNIT && ABS(end.y - player.y) <= 4 * FRACUNIT)
            AM_DrawPathLine(end, player, joined, false);
    }

    collectingpath = false;

    for (int i = 0; i < numpathpixels; i++)
    {
        const int   index = pathpixels[i];
        byte        *dot = mapscreen + index;
        byte        *table = antialiasingtables[pathcoverage[index]];

        *dot = (table ? table[(*dot << 8) + pathcolor] : pathcolor);
        pathcoverage[index] = 0;
    }

    numpathpixels = 0;
}

#define CENTERX (WIDESCREENDELTA + VANILLAWIDTH / 2)
#define CENTERY ((VANILLAHEIGHT - VANILLASBARHEIGHT * (r_screensize < r_screensize_max)) / 2)

static void AM_DrawScaledPixel(const int x, const int y, byte *color)
{
    byte    *dest = &screens[0][(y * 2 - 1) * MAPWIDTH + x * 2 - 1];

    *dest = *(*dest + color);
    dest++;
    *dest = *(*dest + color);
    dest += MAPWIDTH;
    *dest = *(*dest + color);
    dest--;
    *dest = *(*dest + color);
}

static void AM_DrawScaledPixel2(const int x, const int y, byte color)
{
    byte    *dest = &screens[0][(y * 2 - 1) * MAPWIDTH + x * 2 - 1];

    *dest = color;
    dest++;
    *dest = color;
    dest += MAPWIDTH;
    *dest = color;
    dest--;
    *dest = color;
}

static void AM_DrawCrosshair(void)
{
    if (r_hud_translucency)
    {
        if (r_detail == r_detail_low)
        {
            AM_DrawScaledPixel(CENTERX - 2, CENTERY, am_crosshaircolor2);
            AM_DrawScaledPixel(CENTERX - 1, CENTERY, am_crosshaircolor2);
            AM_DrawScaledPixel(CENTERX, CENTERY, am_crosshaircolor2);
            AM_DrawScaledPixel(CENTERX + 1, CENTERY, am_crosshaircolor2);
            AM_DrawScaledPixel(CENTERX + 2, CENTERY, am_crosshaircolor2);
            AM_DrawScaledPixel(CENTERX, CENTERY - 2, am_crosshaircolor2);
            AM_DrawScaledPixel(CENTERX, CENTERY - 1, am_crosshaircolor2);
            AM_DrawScaledPixel(CENTERX, CENTERY + 1, am_crosshaircolor2);
            AM_DrawScaledPixel(CENTERX, CENTERY + 2, am_crosshaircolor2);
        }
        else
        {
            byte    *dot = &mapscreen[(MAPHEIGHT - 3) * MAPWIDTH / 2 - MAPWIDTH];

            *dot = *(*dot + am_crosshaircolor2);
            dot += MAPWIDTH;
            *dot = *(*dot + am_crosshaircolor2);
            dot += MAPWIDTH;
            *dot = *(*dot + am_crosshaircolor2);
            dot += (size_t)MAPWIDTH - 3;
            *dot = *(*dot + am_crosshaircolor2);
            dot++;
            *dot = *(*dot + am_crosshaircolor2);
            dot++;
            *dot = *(*dot + am_crosshaircolor2);
            dot++;
            *dot = *(*dot + am_crosshaircolor2);
            dot++;
            *dot = *(*dot + am_crosshaircolor2);
            dot++;
            *dot = *(*dot + am_crosshaircolor2);
            dot++;
            *dot = *(*dot + am_crosshaircolor2);
            dot += (size_t)MAPWIDTH - 3;
            *dot = *(*dot + am_crosshaircolor2);
            dot += MAPWIDTH;
            *dot = *(*dot + am_crosshaircolor2);
            dot += MAPWIDTH;
            *dot = *(*dot + am_crosshaircolor2);
        }
    }
    else
    {
        if (r_detail == r_detail_low)
        {
            AM_DrawScaledPixel2(CENTERX - 2, CENTERY, AM_OPTION_COLOR(am_crosshaircolor));
            AM_DrawScaledPixel2(CENTERX - 1, CENTERY, AM_OPTION_COLOR(am_crosshaircolor));
            AM_DrawScaledPixel2(CENTERX, CENTERY, AM_OPTION_COLOR(am_crosshaircolor));
            AM_DrawScaledPixel2(CENTERX + 1, CENTERY, AM_OPTION_COLOR(am_crosshaircolor));
            AM_DrawScaledPixel2(CENTERX + 2, CENTERY, AM_OPTION_COLOR(am_crosshaircolor));
            AM_DrawScaledPixel2(CENTERX, CENTERY - 2, AM_OPTION_COLOR(am_crosshaircolor));
            AM_DrawScaledPixel2(CENTERX, CENTERY - 1, AM_OPTION_COLOR(am_crosshaircolor));
            AM_DrawScaledPixel2(CENTERX, CENTERY + 1, AM_OPTION_COLOR(am_crosshaircolor));
            AM_DrawScaledPixel2(CENTERX, CENTERY + 2, AM_OPTION_COLOR(am_crosshaircolor));
        }
        else
        {
            byte    *dot = &mapscreen[(MAPHEIGHT - 3) * MAPWIDTH / 2 - MAPWIDTH];

            *dot = AM_OPTION_COLOR(am_crosshaircolor);
            dot += MAPWIDTH;
            *dot = AM_OPTION_COLOR(am_crosshaircolor);
            dot += MAPWIDTH;
            *dot = AM_OPTION_COLOR(am_crosshaircolor);
            dot += (size_t)MAPWIDTH - 3;
            *dot++ = AM_OPTION_COLOR(am_crosshaircolor);
            *dot++ = AM_OPTION_COLOR(am_crosshaircolor);
            *dot++ = AM_OPTION_COLOR(am_crosshaircolor);
            *dot++ = AM_OPTION_COLOR(am_crosshaircolor);
            *dot++ = AM_OPTION_COLOR(am_crosshaircolor);
            *dot++ = AM_OPTION_COLOR(am_crosshaircolor);
            *dot = AM_OPTION_COLOR(am_crosshaircolor);
            dot += (size_t)MAPWIDTH - 3;
            *dot = AM_OPTION_COLOR(am_crosshaircolor);
            dot += MAPWIDTH;
            *dot = AM_OPTION_COLOR(am_crosshaircolor);
            dot += MAPWIDTH;
            *dot = AM_OPTION_COLOR(am_crosshaircolor);
        }
    }
}

static void AM_DarkenEdges(void)
{
    const bool  bottomedge = (mapwindow || r_screensize == r_screensize_max);

    for (int x = 0; x < MAPWIDTH; x++)
    {
        mapscreen[x] = black25[mapscreen[x]];

        if (bottomedge)
            mapscreen[MAPBOTTOM + x] = black25[mapscreen[MAPBOTTOM + x]];
    }

    for (int y = 1; y < MAPHEIGHT - 1; y++)
    {
        byte    *row = &mapscreen[y * MAPWIDTH];

        row[0] = black25[row[0]];
        row[MAPWIDTH - 1] = black25[row[MAPWIDTH - 1]];
    }
}

static void AM_StatusBarShadow(void)
{
    for (int i = 24 * 256, y = 1; y < 7; i -= 4 * 256, y++)
    {
        const byte  *colormap = &colormaps[0][i];

        for (int x = 0; x < MAPWIDTH; x++)
        {
            byte    *dot = &mapscreen[MAPAREA - y * MAPWIDTH + x];

            *dot = *(*dot + colormap);
        }
    }
}

static void AM_BigStatusBarShadow(void)
{
    for (int i = 24 * 256, y = 2; y < 8; i -= 8 * 256, y += 2)
    {
        const byte  *colormap = &colormaps[0][i];

        for (int x = 0; x < MAPWIDTH * 2; x++)
        {
            byte    *dot = &mapscreen[MAPAREA - y * MAPWIDTH + x];

            *dot = *(*dot + colormap);
        }
    }
}

static fixed_t AM_ShiftToMapFracSaturated(const fixed_t value)
{
    const int64_t   shifted = (int64_t)value << FRACTOMAPBITS;

    if (shifted > FIXED_MAX)
        return FIXED_MAX;
    if (shifted < FIXED_MIN)
        return FIXED_MIN;

    return (fixed_t)shifted;
}

static void AM_SetFrameVariables(void)
{
    const fixed_t   dx = m_w / 2;
    const fixed_t   dy = m_h / 2;
    const fixed_t   x = m_x + dx;
    const fixed_t   y = m_y + dy;
    const double    ry = (am_correctaspectratio ? (double)dy * 6 / 5 : (double)dy);
    const fixed_t   r = (fixed_t)sqrt((double)dx * dx + ry * ry) + FTOM(4);

    am_frame.center.x = x;
    am_frame.center.y = y;

    am_frame.bbox[BOXLEFT] = AM_ShiftToMapFracSaturated(x - r);
    am_frame.bbox[BOXRIGHT] = AM_ShiftToMapFracSaturated(x + r);
    am_frame.bbox[BOXBOTTOM] = AM_ShiftToMapFracSaturated(y - r);
    am_frame.bbox[BOXTOP] = AM_ShiftToMapFracSaturated(y + r);

    if (am_rotatemode)
    {
        const double    angle = (double)((ANG90 - viewangle) >> ANGLETOFINESHIFT) * (2.0 * M_PI) / FINEANGLES;

        am_frame.sin = sin(angle);
        am_frame.cos = cos(angle);
    }
}

static void AM_DrawMap(void)
{
    if (am_grid)
        AM_DrawGrid();

    if ((viewplayer->cheats & CF_ALLMAP_THINGS)
        && am_bloodsplatcolor != am_backcolor && r_blood != r_blood_none && r_bloodsplats_max)
        AM_DrawBloodSplats();

    AM_DrawWallLayers();

    if (am_path && numbreadcrumbs > 0)
        AM_DrawPath();

    if (viewplayer->cheats & CF_ALLMAP_THINGS)
        AM_DrawThings();
}

void AM_Drawer(void)
{
    AM_SetFrameVariables();
    AM_ClearFB();

    skippsprinterp = 1;
    AM_DrawMap();

    if (!editingmark || !am_followmode)
        AM_DrawPlayer();

    if (r_detail == r_detail_low)
    {
        if (nummarks)
            AM_DrawMarks(bigmarknums);

        if (r_screensize < r_screensize_max && am_backcolor == nearestblack && !vanilla)
            AM_BigStatusBarShadow();
    }
    else
    {
        if (nummarks)
            AM_DrawMarks(marknums);

        AM_DrawTextMarks();

        if (editingmark)
            AM_DrawTextMark(&pendingmark, markcaret, false);

        if (r_screensize < r_screensize_max && am_backcolor == nearestblack && !vanilla)
            AM_StatusBarShadow();
    }

    if (!am_followmode && !takingcleancreenshot && !editingmark)
        AM_DrawCrosshair();

    if (am_antialiasing)
        AM_DarkenEdges();
}

bool AM_MinimapVisible(void)
{
    return (am_minimap && gamestate == GS_LEVEL && !automapactive && !menuactive
        && !paused && !takingcleancreenshot);
}

bool AM_MinimapEditingMark(void)
{
    return (editingmark && AM_MinimapVisible());
}

bool AM_MapVisible(void)
{
    return (automapactive || mapwindow || AM_MinimapVisible());
}

void AM_ResetMinimap(void)
{
    AM_CancelTextMark();
    minimapcentervalid = false;
    minimapscale = MINIMAPSCALE;
    minimaprestorescale = 0;
}

int AM_MinimapOverlayOffset(void)
{
    return (AM_MinimapVisible() ? MINIMAPHEIGHT + OVERLAYSPACING : 0);
}

static void AM_DrawMinimapMarkIndicator(const am_mark_t *point, const int originx, const int originy,
    const byte *tinttab, const bool shadow)
{
    const int   size = 3;
    const int   offset = MINIMAPBORDER + 1;
    const int   halfwidth = MAPWIDTH / 2 + offset + size / 2;
    const int   halfheight = MAPHEIGHT / 2 + offset + size / 2;
    int         x, y;
    int         dx, dy;
    int         stepx = 0, stepy = 0;
    fixed_t     fracx, fracy;

    AM_MarkPosition(point, &x, &y, &fracx, &fracy);

    if (x >= 0 && x < MAPWIDTH && y >= 0 && y < MAPHEIGHT)
        return;

    dx = x - MAPWIDTH / 2;
    dy = y - MAPHEIGHT / 2;

    if ((int64_t)ABS(dx) * halfheight >= (int64_t)ABS(dy) * halfwidth)
    {
        stepx = SIGN(dx);
        x = (stepx < 0 ? -offset - size / 2 : MAPWIDTH + offset);
        y = BETWEEN(-MINIMAPBORDER + size, MAPHEIGHT / 2 + (int)((int64_t)dy * halfwidth / ABS(dx)),
            MAPHEIGHT + MINIMAPBORDER - size - 1);
    }
    else
    {
        stepy = SIGN(dy);
        x = BETWEEN(-MINIMAPBORDER + size, MAPWIDTH / 2 + (int)((int64_t)dx * halfheight / ABS(dy)),
            MAPWIDTH + MINIMAPBORDER - size - 1);
        y = (stepy < 0 ? -offset - size / 2 : MAPHEIGHT + offset);
    }

    for (int depth = 0; depth < size; depth++)
        for (int across = -(size - depth - 1); across <= size - depth - 1; across++)
        {
            const int   px = x + depth * stepx - across * stepy;
            const int   py = y + depth * stepy + across * stepx;
            const int   sx = originx + px;
            const int   sy = originy + py;
            const int   nextdepth = depth + stepy;

            if (shadow
                && !(nextdepth >= 0 && nextdepth < size && ABS(across + stepx) <= size - nextdepth - 1)
                && (unsigned int)sx < (unsigned int)SCREENWIDTH
                && (unsigned int)(sy + 1) < (unsigned int)SCREENHEIGHT)
            {
                byte    *dot = &screens[0][(sy + 1) * SCREENWIDTH + sx];

                *dot = black10[*dot];
            }
        }

    for (int depth = 0; depth < size; depth++)
        for (int across = -(size - depth - 1); across <= size - depth - 1; across++)
        {
            const int   sx = originx + x + depth * stepx - across * stepy;
            const int   sy = originy + y + depth * stepy + across * stepx;

            if ((unsigned int)sx < (unsigned int)SCREENWIDTH
                && (unsigned int)sy < (unsigned int)SCREENHEIGHT)
            {
                byte    *dot = &screens[0][sy * SCREENWIDTH + sx];

                *dot = (tinttab ? tinttab[(markcolor << 8) + *dot] : markcolor);
            }
        }
}

void AM_DrawMinimap(void)
{
    static byte     minimapscreen[MINIMAPWIDTH * MINIMAPHEIGHT];
    const int       width = MINIMAPWIDTH;
    const int       height = MINIMAPHEIGHT;
    const int       x = SCREENWIDTH - OVERLAYTEXTX - width;
    const int       y = OVERLAYTEXTY + (vid_showfps && framespersecond ?
                        OVERLAYFPSGRAPHHEIGHT + 3 + OVERLAYLINEHEIGHT + OVERLAYSPACING : 0)
                        + (showclock ? OVERLAYLINEHEIGHT + OVERLAYSPACING : 0);
    const char      **nums = (r_detail == r_detail_low ? bigmarknums : marknums);
    const byte      *tinttab = (r_hud_translucency ? tinttab70 : NULL);
    const mpoint_t  center = AM_MinimapCenter();
    const byte      *indicatortinttab = C_GetOverlayTextTintTab();
    const bool      indicatorshadow = C_OverlayBorderHasShadow();

    const struct
    {
        int         width, height;
        int         area;
        int         bottom;
        byte        *screen;
        fixed_t     x, y;
        fixed_t     w, h;
        fixed_t     mtof;
        fixed_t     ftom;
        am_frame_t  frame;
        void        (*walldot)(int, int, const byte *);
        void        (*dot)(int, int, const byte *);
    } saved = {
        MAPWIDTH, MAPHEIGHT,
        MAPAREA, MAPBOTTOM,
        mapscreen,
        m_x, m_y,
        m_w, m_h,
        scale_mtof,
        scale_ftom,
        am_frame,
        putbigwalldot,
        putbigdot
    };

    if (!AM_MinimapVisible())
        return;

    MAPWIDTH = width;
    MAPHEIGHT = height;
    MAPAREA = width * height;
    MAPBOTTOM = MAPAREA - width;
    mapscreen = minimapscreen;
    scale_mtof = minimapscale;
    scale_ftom = FixedDiv(FRACUNIT, scale_mtof);
    m_w = FTOM(width);
    m_h = FTOM(height);

    m_x = center.x - m_w / 2;
    m_y = center.y - m_h / 2;

    AM_InitPixelSize();
    AM_SetFrameVariables();
    AM_ClearFB();
    AM_DrawMap();
    AM_DrawPlayer();

    for (int i = 0; i < nummarks; i++)
        if (!*mark[i].text && !AM_DrawNumberedMark(i, nums))
            AM_DrawMinimapMarkIndicator(&mark[i], x, y, indicatortinttab, indicatorshadow);

    for (int i = 0; i < nummarks; i++)
        if (*mark[i].text && !AM_DrawTextMark(&mark[i], -1, false))
            AM_DrawMinimapMarkIndicator(&mark[i], x, y, indicatortinttab, indicatorshadow);

    if (editingmark)
        AM_DrawTextMark(&pendingmark, markcaret, true);

    if (tinttab)
    {
        for (int row = 0; row < height; row++)
        {
            byte        *dest = screens[0] + (y + row) * SCREENWIDTH + x;
            const byte  *source = minimapscreen + row * width;

            for (int col = 0; col < width; col++)
                dest[col] = tinttab[(source[col] << 8) + dest[col]];
        }
    }
    else
    {
        for (int row = 0; row < height; row++)
        {
            byte        *dest = screens[0] + (y + row) * SCREENWIDTH + x;
            const byte  *source = minimapscreen + row * width;

            memcpy(dest, source, (size_t)width);
        }
    }

    C_DrawOverlayBorder(x - MINIMAPBORDER, y - MINIMAPBORDER,
        width + MINIMAPBORDER * 2, height + MINIMAPBORDER * 2, MINIMAPBORDER);

    MAPWIDTH = saved.width;
    MAPHEIGHT = saved.height;
    MAPAREA = saved.area;
    MAPBOTTOM = saved.bottom;
    mapscreen = saved.screen;
    m_x = saved.x;
    m_y = saved.y;
    m_w = saved.w;
    m_h = saved.h;
    scale_mtof = saved.mtof;
    scale_ftom = saved.ftom;
    am_frame = saved.frame;
    putbigwalldot = saved.walldot;
    putbigdot = saved.dot;
}
