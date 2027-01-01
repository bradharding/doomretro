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

#include "am_map.h"
#include "c_cmds.h"
#include "c_console.h"
#include "d_deh.h"
#include "d_iwad.h"
#include "d_main.h"
#include "doomstat.h"
#include "dstrings.h"
#include "g_game.h"
#include "hu_stuff.h"
#include "i_colors.h"
#include "i_controller.h"
#include "i_swap.h"
#include "i_system.h"
#include "i_timer.h"
#include "i_video.h"
#include "m_config.h"
#include "m_font.h"
#include "m_help.h"
#include "m_menu.h"
#include "m_misc.h"
#include "m_random.h"
#include "p_local.h"
#include "p_saveg.h"
#include "p_setup.h"
#include "s_sound.h"
#include "st_lib.h"
#include "st_stuff.h"
#include "v_data.h"
#include "v_screenshots.h"
#include "v_video.h"
#include "version.h"
#include "w_wad.h"

// -1 = no quicksave slot picked!
int                     quicksaveslot;

// true = message to be printed
bool                    messagetoprint = false;

// ...and here is the message string!
static char             *messagestring;

static int              messagelastmenuactive;

// timed message = no input from user
static bool             messageneedsinput;

static bool             quitmessagebuttons;
static int              quitmessagebuttonhover = -1;
static int              previousquitmessagebuttonhover = -1;
static bool             quitmessagebuttonhighlightfading;
static int              quitmessagebuttonhighlightfade = 100;
static int              quitmessagebuttoncount;
static int              quitmessagebuttonx[2];
static int              quitmessagebuttony;
static int              quitmessagebuttonwidth[2];
static char             *quitmessagebuttontext[2];
static int              quitmessagebuttonkey[2];
static int              pressedmessagebutton = -1;
static bool             pressedmessagebuttoninside;
bool                    messagebuttonsactive;
static bool             messagebuttonsusedosprompt;
static bool             messagebuttonswaitforrelease;
static bool             menuitemactivatedwithmouse;
static bool             menuitemactivatedonrelease;
static menu_t           *pressedmenu;
static int              pressedmenuitem = -1;
static bool             pressedmenuiteminside;
static bool             pendingactivation;
static bool             pendingactivationdrawn;
static bool             pendingactivationfiring;
static bool             pendingactivationwithmouse;
static bool             pendingactivationmessage;
static event_t          pendingactivationevent;
static int              pendingactivationkey;
static menu_t           *pendingactivationmenu;
static int              pendingactivationitem;
static uint64_t         pendingactivationtic;
static menu_t           *pressedslider;
static int              pressedslideritem;
static int              sliderinput;
static int              slidercontrol;
static menu_t           *draggedslidermenu;
static int              draggedslideritem;
static bool             draggedsliderchanged;
static int              pressinput;
static int              presscontrol;
static int              presskey;
static bool             pressmessage;
static bool             presscancelled;
static menupressfade_t  menuitempressfade;
static menupressfade_t  menusliderpressfade;
static menupressfade_t  messagebuttonpressfade;
static char             quitmessage[160];
static char             quitmessagestring[320];

// we are going to be entering a savegame string
static bool             savestringenter;
static int              savecharindex;                      // which char we're editing
static int              savepointerx = -1;

// old save description before edit
static char             saveoldstring[SAVESTRINGSIZE];

bool                    helpscreen = false;
bool                    palettescreen = false;
bool                    menuactive;
bool                    savegames;
bool                    quitting;

static bool             menucloseheld;
static uint64_t         menuclosekeydowntime;

bool                    reopenautomap = false;

char                    savegamestrings[SAVESLOTCOUNT][SAVESTRINGSIZE];

static short            itemon;                             // menu item skull is on
static short            skullanimcounter = SKULLANIMCOUNT;  // skull animation counter
static short            whichskull;                         // which skull to draw
static short            previousitem = -1;
static menu_t           *previousmenu;
static int              menuhighlightfade = 100;

int                     menuitemfadecount = 0;
static byte             menuelemsnapshot[MAXSCREENAREA];
static byte             menubgsnapshot[MAXSCREENAREA];
static byte             menublurscreen[MAXSCREENAREA];

static bool             showcaret;
static short            caretwait = CARETANIMCOUNT;
int                     caretcolor;
static int              caretbordercolor;

int                     menublurtic = -1;
static uint64_t         menublurtime;
static int              functionkey;
static int              openconsoleedgewait = -1;
static int              openconsoleedgey = -CONSOLEEDGEHEIGHT;
static uint64_t         openconsoleedgeanimtic;
static bool             showconsoleedgeonclose;
bool                    draggingconsole;

// current menudef
menu_t                  *currentmenu;

int                     menuspindirection;
int                     menuspinspeed;
static angle_t          playerangle;
static int              playerpitch;
static fixed_t          playerviewz;

patch_t                 *menuborder;
static short            titleheight;
static bool             useresourcetitle;

int                     *maptoepisode;

static void (*messageroutine)(int);

//
// PROTOTYPES
//
static void M_NewGame(int choice);
static void M_Episode(int choice);
static void M_Expansion(int choice);
static void M_ChooseSkill(int choice);
static void M_LoadGame(int choice);
static void M_SaveGame(int choice);
static void M_Options(int choice);
void M_EndGame(int choice);
static void M_Console(int choice);

static void M_ChangeMessages(int choice);
static void M_ChangeSensitivity(int choice);
static void M_SfxVol(int choice);
static void M_MusicVol(int choice);
static void M_ChangeDetail(int choice);
static void M_SizeDisplay(int choice);
static float M_ScreenSizeSliderDot(void);
static void M_Sound(int choice);

static void M_LoadSelect(int choice);
static void M_SaveSelect(int choice);
static void M_ReadSaveStrings(void);
static void M_StartOKButtonMessage(char *string, bool mousebuttons);
static void M_QuickSave(void);
static void M_QuickLoad(void);

static void M_DrawMainMenu(void);
static void M_DrawHelp(void);
static void M_DrawPalette(void);
static void M_DrawNewGame(void);
static void M_DrawEpisode(void);
static void M_DrawExpansion(void);
static void M_DrawOptions(void);
static void M_DrawSound(void);
static void M_DrawLoad(void);
static void M_DrawSave(void);

static void M_DrawSaveLoadBorder(int x, int y, bool highlight);
static bool M_IsPlayingGame(void);
static void M_UpdateGameMissionFromExpansion(void);
static void M_SetupNextMenu(menu_t *menudef);
static void M_BuildMessageButtonPrompt(void);
static void M_DrawSlider(int x, int y, int width, int shadowwidth,
    float dot, float factor, int offset, bool highlight);
static void M_WriteText(int x, int y, const char *string,
    bool highlight, bool shadow, unsigned char prevletter);
static void M_ResetHighlightFade(void);
static void M_StartHighlightFade(int olditem);
static bool M_IsHighlightedMenuItem(const menu_t *menu, int index, int selecteditem);
static int M_GetMenuItemHighlightFade(const menu_t *menu, int index);
static void M_ResetMessageButtonHighlightFade(void);
static void M_StartMessageButtonHighlightFade(int oldhover);
static int M_GetMessageButtonHighlightFade(int index);

//
// DOOM MENU
//

enum
{
    new_game,
    options,
    load_game,
    save_game,
    quit_doom,
    main_end
};

static menuitem_t MainMenu[] =
{
    { 1, "M_NGAME",  &M_NewGame,  &s_M_NEWGAME  },
    { 1, "M_OPTION", &M_Options,  &s_M_OPTIONS  },
    { 1, "M_LOADG",  &M_LoadGame, &s_M_LOADGAME },
    { 1, "M_SAVEG",  &M_SaveGame, &s_M_SAVEGAME },
    { 1, "M_QUITG",  &M_QuitDOOM, &s_M_QUITGAME }
};

menu_t MainDef =
{
    5,
    NULL,
    MainMenu,
    &M_DrawMainMenu,
    98, 77,
    new_game
};

//
// EPISODE SELECT
//

enum
{
    ep1,
    ep2,
    ep3,
    ep4,
    ep5,
    ep6,
    ep7,
    ep8,
    ep9,
    ep10,
    ep_end
};

static menuitem_t EpisodeMenu[] =
{
    { 1, "M_EPI1",  &M_Episode, &s_M_EPISODE1  },
    { 1, "M_EPI2",  &M_Episode, &s_M_EPISODE2  },
    { 1, "M_EPI3",  &M_Episode, &s_M_EPISODE3  },
    { 1, "M_EPI4",  &M_Episode, &s_M_EPISODE4  },
    { 1, "M_EPI5",  &M_Episode, &s_M_EPISODE5  },

    // Some extra empty episodes for extensibility through UMAPINFO
    { 1, "M_EPI6",  &M_Episode, &s_M_EPISODE6  },
    { 1, "M_EPI7",  &M_Episode, &s_M_EPISODE7  },
    { 1, "M_EPI8",  &M_Episode, &s_M_EPISODE8  },
    { 1, "M_EPI9",  &M_Episode, &s_M_EPISODE9  },
    { 1, "M_EPI10", &M_Episode, &s_M_EPISODE10 }
};

menu_t EpiDef =
{
    ep_end,
    &MainDef,
    EpisodeMenu,
    &M_DrawEpisode,
    41, 69,
    ep1
};

//
// EXPANSION SELECT
//

enum
{
    ex1,
    ex2,
    ex3,
    ex_end
};

static menuitem_t ExpansionMenu[] =
{
    { 1, "M_EPI1", &M_Expansion, &s_M_EXPANSION1 },
    { 1, "M_EPI2", &M_Expansion, &s_M_EXPANSION2 },
    { 1, "M_EPI3", &M_Expansion, &s_M_EXPANSION3 }
};

menu_t ExpDef =
{
    ex_end,
    &MainDef,
    ExpansionMenu,
    &M_DrawExpansion,
    41, 69,
    ex1
};

//
// NEW GAME
//

enum
{
    killthings,
    toorough,
    hurtme,
    violence,
    nightmare,
    newg_end
};

static menuitem_t NewGameMenu[] =
{
    { 1, "M_JKILL", &M_ChooseSkill, &s_M_SKILLLEVEL1 },
    { 1, "M_ROUGH", &M_ChooseSkill, &s_M_SKILLLEVEL2 },
    { 1, "M_HURT",  &M_ChooseSkill, &s_M_SKILLLEVEL3 },
    { 1, "M_ULTRA", &M_ChooseSkill, &s_M_SKILLLEVEL4 },
    { 1, "M_NMARE", &M_ChooseSkill, &s_M_SKILLLEVEL5 }
};

menu_t NewDef =
{
    newg_end,
    &EpiDef,
    NewGameMenu,
    &M_DrawNewGame,
    45, 69,
    hurtme
};

//
// OPTIONS MENU
//

enum
{
    endgame,
    msgs,
    detail,
    scrnsize,
    option_empty1,
    mousesens,
    option_empty2,
    soundvol,
    consol,
    opt_end
};

static menuitem_t OptionsMenu[] =
{
    {  1, "M_ENDGAM", &M_EndGame,           &s_M_ENDGAME          },
    {  1, "M_MESSG",  &M_ChangeMessages,    &s_M_MESSAGES         },
    {  1, "M_DETAIL", &M_ChangeDetail,      &s_M_GRAPHICDETAIL    },
    {  2, "M_SCRNSZ", &M_SizeDisplay,       &s_M_SCREENSIZE       },
    { -1, "",         NULL,                 NULL                  },
    {  2, "M_MSENS",  &M_ChangeSensitivity, &s_M_MOUSESENSITIVITY },
    { -1, "",         NULL,                 NULL                  },
    {  1, "M_SVOL",   &M_Sound,             &s_M_SOUNDVOLUME      },
    {  1, "M_CONSOL", &M_Console,           &s_M_CONSOLE          }
};

menu_t OptionsDef =
{
    opt_end,
    &MainDef,
    OptionsMenu,
    &M_DrawOptions,
    52, 25,
    endgame
};

enum
{
    help_empty,
    help_end
};

static menu_t HelpDef =
{
    help_end,
    &HelpDef,
    NULL,
    &M_DrawHelp,
    330, 175,
    help_empty
};

enum
{
    palette_empty,
    palette_end
};

static menu_t PaletteDef =
{
    palette_end,
    &PaletteDef,
    NULL,
    &M_DrawPalette,
    330, 175,
    palette_empty
};

//
// SOUND VOLUME MENU
//

enum
{
    sfx_vol,
    sound_empty1,
    music_vol,
    sound_empty2,
    sound_end
};

static menuitem_t SoundMenu[] =
{
    {  2, "M_SFXVOL", &M_SfxVol,   &s_M_SFXVOLUME   },
    { -1, "",         NULL,        NULL             },
    {  2, "M_MUSVOL", &M_MusicVol, &s_M_MUSICVOLUME },
    { -1, "",         NULL,        NULL             }
};

menu_t SoundDef =
{
    sound_end,
    &OptionsDef,
    SoundMenu,
    &M_DrawSound,
    89, 64,
    sfx_vol
};

//
// LOAD GAME MENU
//

enum
{
    loadautosave = AUTOSAVESLOT,
    load1,
    load2,
    load3,
    load4,
    load5,
    load6,
    load7,
    load8,
    load_end = SAVESLOTCOUNT
};

static menuitem_t LoadGameMenu[] =
{
    { 1, "", &M_LoadSelect, NULL },
    { 1, "", &M_LoadSelect, NULL },
    { 1, "", &M_LoadSelect, NULL },
    { 1, "", &M_LoadSelect, NULL },
    { 1, "", &M_LoadSelect, NULL },
    { 1, "", &M_LoadSelect, NULL },
    { 1, "", &M_LoadSelect, NULL },
    { 1, "", &M_LoadSelect, NULL },
    { 1, "", &M_LoadSelect, NULL }
};

menu_t LoadDef =
{
    load_end,
    &MainDef,
    LoadGameMenu,
    &M_DrawLoad,
    67, 20,
    loadautosave
};

//
// SAVE GAME MENU
//

static menuitem_t SaveGameMenu[] =
{
    { 0, "", &M_SaveSelect, NULL },
    { 1, "", &M_SaveSelect, NULL },
    { 1, "", &M_SaveSelect, NULL },
    { 1, "", &M_SaveSelect, NULL },
    { 1, "", &M_SaveSelect, NULL },
    { 1, "", &M_SaveSelect, NULL },
    { 1, "", &M_SaveSelect, NULL },
    { 1, "", &M_SaveSelect, NULL },
    { 1, "", &M_SaveSelect, NULL }
};

menu_t SaveDef =
{
    load_end,
    &MainDef,
    SaveGameMenu,
    &M_DrawSave,
    67, 20,
    load1
};

static void M_ResetHighlightFade(void)
{
    previousitem = -1;
    previousmenu = NULL;
    menuhighlightfade = 100;
    memset(&menuitempressfade, 0, sizeof(menuitempressfade));
    memset(&menusliderpressfade, 0, sizeof(menusliderpressfade));

    V_SetMenuHighlightFade(100);
}

static void M_ResetMessageButtonHighlightFade(void)
{
    previousquitmessagebuttonhover = -1;
    quitmessagebuttonhighlightfading = false;
    quitmessagebuttonhighlightfade = 100;
}

static void M_StartHighlightFade(int olditem)
{
    if (!smoothtransitions)
    {
        M_ResetHighlightFade();
        return;
    }

    if (olditem == itemon)
        return;

    if (M_IsHighlightedMenuItem(currentmenu, olditem, itemon)
        && M_IsHighlightedMenuItem(currentmenu, itemon, olditem))
        return;

    previousitem = olditem;
    previousmenu = currentmenu;
    menuhighlightfade = 0;
}

static void M_StartMessageButtonHighlightFade(int oldhover)
{
    if (!smoothtransitions)
    {
        M_ResetMessageButtonHighlightFade();
        return;
    }

    if (oldhover == quitmessagebuttonhover)
        return;

    previousquitmessagebuttonhover = oldhover;
    quitmessagebuttonhighlightfading = true;
    quitmessagebuttonhighlightfade = 0;
}

static void M_TickMessageButtonHighlightFade(void)
{
    if (!quitmessagebuttonhighlightfading)
        return;

    quitmessagebuttonhighlightfade = MIN(quitmessagebuttonhighlightfade + MENUHIGHLIGHTFADESTEP, 100);

    if (quitmessagebuttonhighlightfade >= 100)
    {
        previousquitmessagebuttonhover = -1;
        quitmessagebuttonhighlightfading = false;
    }
}

static bool M_IsHighlightedMenuItem(const menu_t *menu, int index, int selecteditem)
{
    if (selecteditem < 0)
        return false;

    if (menu == &OptionsDef)
    {
        if ((selecteditem == scrnsize || selecteditem == option_empty1)
            && (index == scrnsize || index == option_empty1))
            return true;

        if ((selecteditem == mousesens || selecteditem == option_empty2)
            && (index == mousesens || index == option_empty2))
            return true;
    }
    else if (menu == &SoundDef)
    {
        if ((selecteditem == sfx_vol || selecteditem == sound_empty1)
            && (index == sfx_vol || index == sound_empty1))
            return true;

        if ((selecteditem == music_vol || selecteditem == sound_empty2)
            && (index == music_vol || index == sound_empty2))
            return true;
    }

    return (selecteditem == index);
}

static int M_GetMenuItemHighlightFade(const menu_t *menu, int index)
{
    int fade = 0;

    if (!smoothtransitions)
        return (M_IsHighlightedMenuItem(menu, index, itemon) ? 100 : 0);

    if (M_IsHighlightedMenuItem(menu, index, itemon))
        fade = (previousmenu == menu && previousitem != -1 ? menuhighlightfade : 100);

    if (previousmenu == menu && previousitem != -1 && M_IsHighlightedMenuItem(menu, index, previousitem))
        fade = MAX(fade, 100 - menuhighlightfade);

    return fade;
}

static void M_UpdatePressFade(menupressfade_t *fade, int item, int elapsed)
{
    if (!smoothtransitions)
        fade->amount = (item >= 0 ? MENUPRESSFADETIME : 0);
    else
    {
        fade->amount = BETWEEN(0, fade->amount + (fade->held ? elapsed : -elapsed), MENUPRESSFADETIME);

        if (item >= 0)
        {
            if (fade->item != item)
                fade->amount = 0;

            fade->amount = MAX(fade->amount, MENUPRESSFADETIME / 5);
        }
    }

    if (item >= 0)
        fade->item = item;

    fade->held = (item >= 0);
}

static void M_UpdateMenuPressFades(void)
{
    static const menu_t *fademenu;
    const bool          enabled = (menuhighlight && !vanilla && windowfocused && !consoleactive
                            && !(consoleoverlaymenu && consoleheight));
    const menu_t        *menu = (enabled && menuactive && !messagetoprint ? currentmenu : NULL);
    const bool          buttons = (enabled && messagetoprint && quitmessagebuttons);

    if (menu != fademenu)
    {
        fademenu = menu;
        memset(&menuitempressfade, 0, sizeof(menuitempressfade));
        memset(&menusliderpressfade, 0, sizeof(menusliderpressfade));
    }

    if (!buttons)
        memset(&messagebuttonpressfade, 0, sizeof(messagebuttonpressfade));

    if (menu || buttons)
    {
        static uint64_t lasttime;
        const uint64_t  now = I_GetTimeMS();
        const uint64_t  delta = now - lasttime;
        const int       elapsed = (delta > MENUPRESSFADETIME ? MENUPRESSFADETIME : (int)delta);

        lasttime = now;

        if (menu)
        {
            M_UpdatePressFade(&menuitempressfade,
                (pressedmenu == menu && pressedmenuiteminside ? pressedmenuitem : -1), elapsed);
            M_UpdatePressFade(&menusliderpressfade, (pressedslider == menu ? pressedslideritem : -1), elapsed);
        }
        else
            M_UpdatePressFade(&messagebuttonpressfade, (pressedmessagebuttoninside ? pressedmessagebutton : -1), elapsed);
    }
}

static void M_SetMenuItemHighlight(const menu_t *menu, int index, int fade)
{
    const int   itempress = (menuitempressfade.item == index ? menuitempressfade.amount : 0);
    const int   sliderpress = (M_IsHighlightedMenuItem(menu, index, menusliderpressfade.item) ?
                    menusliderpressfade.amount : 0);

    V_SetMenuHighlightFade(fade);
    V_SetMenuPressFade(MAX(itempress, sliderpress) * 100 / MENUPRESSFADETIME);
}

static int M_GetMessageButtonHighlightFade(int index)
{
    int fade = 0;

    if (!smoothtransitions)
        return (quitmessagebuttonhover == index ? 100 : 0);

    if (quitmessagebuttonhover == index)
        fade = (quitmessagebuttonhighlightfading ? quitmessagebuttonhighlightfade : 100);

    if (previousquitmessagebuttonhover == index)
        fade = MAX(fade, 100 - quitmessagebuttonhighlightfade);

    return fade;
}

static void M_DrawMenuBorder(void)
{
    for (int x = 0; x < SCREENWIDTH; x++)
    {
        byte    *dot = *screens + x;

        *dot = black40[*dot];
        dot += SCREENAREA - SCREENWIDTH;
        *dot = black40[*dot];
    }

    if (vid_widescreen || nowidescreen)
    {
        for (int y = 0; y < SCREENAREA; y += SCREENWIDTH)
            for (int x = 0; x < 10; x++)
                screens[0][y + x] = screens[0][y + SCREENWIDTH - x - 1] = nearestblack;

        V_DrawMenuBorderPatch(10, 0, menuborder);
    }
    else
        V_DrawMenuBorderPatch(0, 0, menuborder);
}

static void M_StartMenuElementFade(void)
{
    if (!smoothtransitions || fadecount > 0)
        return;

    memcpy(menuelemsnapshot, screens[0], SCREENAREA);
    memcpy(menubgsnapshot, menublurscreen, SCREENAREA);

    menuitemfadecount = MENUELEMFADECOUNT;
}

//
// M_DrawMenuBackground
//
void M_DrawMenuBackground(void)
{
    const uint64_t  time = I_GetTimeMS();

    if (automapactive && !messagetoprint)
    {
        automapactive = false;
        reopenautomap = true;
        viewactive = true;
        return;
    }

    if (menublurtic == -1)
        menublurtime = 0;

    if (time != menublurtime || animatingpillarboxes || keepwidescreenduringanim)
    {
        const float         *blurgray = C_BlurScreenGray();
        static float        linergb[MAXWIDTH * 3];
        static unsigned int noiseseed = 1;

        for (int y = 0; y < SCREENHEIGHT; y++)
        {
            const float *src = &blurgray[y * SCREENWIDTH];
            float       boost = 0.0f;

            if ((y % 2) == 1)
            {
                const int   roll = M_BigRandom() % 100;

                boost = (roll < 8 ? 0.0f : (roll < 11 ? 0.05f : 0.025f));
            }

            for (int x = 0; x < SCREENWIDTH; x++)
            {
                float   gray = src[x];
                float   noise;

                noiseseed ^= (noiseseed << 13);
                noiseseed ^= (noiseseed >> 17);
                noiseseed ^= (noiseseed << 5);
                noise = ((float)(noiseseed & 255) - 127.5f) * (10.0f / 127.5f);
                gray = fminf(fmaxf((gray + (255.0f - gray) * boost) * 0.75f + noise, 0.0f), 255.0f);

                linergb[x * 3] = gray;
                linergb[x * 3 + 1] = gray;
                linergb[x * 3 + 2] = gray;
            }

            C_DitherRow(linergb, &menublurscreen[y * SCREENWIDTH], y, grays);
        }

        if (!animatingpillarboxes && !keepwidescreenduringanim)
        {
            menublurtic = 0;
            menublurtime = time;
        }
    }

    memcpy(screens[0], menublurscreen, SCREENAREA);

    if ((!consoleactive || consoleoverlaymenu) && (vid_fullscreen || !vid_widescreen))
        M_DrawMenuBorder();

    if (mapwindow)
        memset(mapscreen, nearestblack, MAPAREA);

    C_UpdateOverlays();
}

static byte blues[] =
{
    245, 245, 245, 242, 197, 245, 245, 245, 245, 244, 245, 245, 245, 243, 244, 244,
    200, 201, 201, 202, 203, 203, 204, 204, 205, 206, 206, 206, 207, 207, 207, 207,
    241, 242, 242, 243, 243, 244, 244, 244, 245, 245, 245, 245, 245, 245, 245, 245,
    197, 198, 198, 199, 199, 199, 200, 200, 200, 201, 202, 202, 203, 203, 204, 204,
    205, 206, 206, 206, 207, 207, 207, 207, 241, 242, 242, 243, 243, 244, 245, 245,
    197, 198, 198, 199, 199, 200, 200, 201, 201, 202, 202, 203, 203, 204, 204, 205,
    205, 206, 206, 207, 207, 207, 207, 241, 241, 242, 243, 243, 244, 244, 245, 245,
    200, 201, 202, 203, 204, 205, 206, 207, 207, 241, 242, 243, 244, 245, 245, 245,
    202, 203, 204, 204, 205, 205, 206, 206, 207, 207, 207, 207, 241, 241, 242, 243,
    205, 206, 207, 207, 241, 242, 243, 244, 206, 207, 207, 207, 241, 242, 243, 243,
    197, 199, 202, 204, 206, 207, 241, 243, 197, 198, 200, 201, 203, 205, 206, 207,
    242, 242, 243, 243, 243, 244, 244, 244, 244, 245, 245, 245, 245, 245, 245, 245,
    198, 200, 202, 203, 205, 207, 242, 244, 245, 245, 245, 245, 245, 245, 245, 245,
    197, 197, 198, 199, 201, 201, 203, 204, 205, 205, 206, 206, 207, 207, 207, 207,
    197, 197, 197, 197, 197, 198, 198, 198, 241, 241, 242, 243, 243, 244, 245, 245,
    245, 245, 245, 245, 245, 245, 245, 245, 202, 199, 202, 207, 241, 243, 244, 245
};

//
// M_DrawHelpBackground
//
static void M_DrawHelpBackground(void)
{
    bool    bluepillarboxes = false;
    int     pillarwidth = 0;

    if (automapactive)
    {
        automapactive = false;
        reopenautomap = true;
        viewactive = true;
        return;
    }

    if (gamestate != GS_LEVEL)
    {
        V_DrawPagePatch(0, titlelump);

        if (SCREENWIDTH != NONWIDEWIDTH && LITTLESHORT(titlelump->width) <= VANILLAWIDTH)
        {
            bluepillarboxes = true;
            pillarwidth = (SCREENWIDTH - NONWIDEWIDTH) / 2;
        }
    }

    M_BigSeed(411);

    for (int y = 0; y < SCREENAREA; y += 2 * SCREENWIDTH)
    {
        byte    *row0 = *screens + y;
        byte    *row1 = row0 + SCREENWIDTH;

        for (int x = 0; x < SCREENWIDTH - 1; x += 2)
        {
            byte        *dot1 = row0 + x;
            const byte  *dot2 = dot1 + 1;
            const byte  *dot3 = dot2 + SCREENWIDTH;
            const byte  *dot4 = dot3 - 1;
            const bool  pillarbox = (bluepillarboxes && (x < pillarwidth || x >= SCREENWIDTH - pillarwidth));
            const byte  color = colormaps[0][(pillarbox ? 0 : M_BigRandomInt(0, 3)) * 256
                            + blues[tinttab50[(tinttab50[(*dot1 << 8) + *dot2] << 8)
                            + tinttab50[(*dot3 << 8) + *dot4]]]];

            dot1[0] = color;
            dot1[1] = color;
            row1[x] = color;
            row1[x + 1] = color;
        }
    }

    M_BigSeed((unsigned int)time(NULL));

    if (mapwindow)
        memset(mapscreen, nearestblack, MAPAREA);
}

static const int chartoi[] =
{
    -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1,  0, -1, -1,
    -1, -1, -1,  1, -1, -1, -1, -1,  2,  3,  4, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1,  5, -1, -1, -1, -1,  6, -1,  7,  8,  9, 10, 11, 12, 13,
    14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31,
    32, -1, -1, -1, -1, -1, -1, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43,
    44, 45, 46, 47, 48, 49, 50, 51, 52, 53, 54, 55, 56, 57, 58
};

static struct
{
    char    char1;
    char    char2;
    int     adjust;
} bigkern[] = {
    { ' ',  't',  -1 }, { ' ',  'V',  -2 }, { ' ',  'y',  -2 }, { '-',  'V',  -2 },
    { 'f',  'e',  -1 }, { 'f',  'f',  -1 }, { 'f',  'o',  -1 }, { 'l',  ' ',  -1 },
    { 'l',  'e',  -1 }, { 'l',  'o',  -1 }, { 'L',  'S',  -1 }, { 'l',  't',  -1 },
    { 'o',  'a',  -1 }, { 'O',  'A',  -1 }, { 'o',  't',  -1 }, { 'p',  'a',  -2 },
    { 'P',  'a',  -3 }, { 't',  'a',  -1 }, { 't',  'e',  -1 }, { 't',  'o',  -1 },
    { 'v',  'e',  -1 }, { 'V',  'o',  -2 }, { 'y',  ' ',  -1 }, { 'y',  ',',  -3 },
    { 'y',  '.',  -2 }, { 'y',  'o',  -1 }, { '\0', '\0',  0 }
};

//
// M_DrawString
//  draw a string on screen
//
void M_DrawString(int x, int y, char *string, bool highlight, bool shadow)
{
    if (!M_DrawFON2String(x, y, string, highlight, shadow))
    {
        char        prev = '\0';
        const int   len = (int)strlen(string);
        static bool shadowmap[(VANILLAHEIGHT + 20) * VANILLAWIDTH];

        memset(shadowmap, 0, sizeof(shadowmap));

        for (int i = 0, j = -1; i < len; i++)
        {
            if (string[i] < 123)
                j = chartoi[(int)string[i]];

            for (int k = 0; bigkern[k].char1; k++)
                if (prev == bigkern[k].char1 && string[i] == bigkern[k].char2)
                {
                    x += bigkern[k].adjust;
                    break;
                }

            if (j == -1)
                x += SPACEWIDTH;
            else
            {
                const int   width = (int)strlen(redcharset[j]) / 18;

                for (int y1 = 0; y1 < 18; y1++)
                    for (int x1 = 0; x1 < width; x1++)
                    {
                        const unsigned char dot = redcharset[j][y1 * width + x1];

                        if (dot == (unsigned char)'\xC8' || dot == PINK1)
                        {
                            const int   px = x + x1;
                            const int   py = y + y1;
                            const int   key = py * VANILLAWIDTH + px;

                            if (key >= 0 && key < (VANILLAHEIGHT + 20) * VANILLAWIDTH && !shadowmap[key])
                            {
                                shadowmap[key] = true;
                                V_DrawPixel(px, py, PINK1, highlight, shadow);
                            }
                        }
                        else
                            V_DrawPixel(x + x1, y + y1, (int)dot, highlight, shadow);
                    }

                x += width - 2;
            }

            prev = string[i];
        }
    }
}

//
// M_BigStringWidth
//  return width of string in pixels
//
static int M_BigStringWidth(char *string)
{
    int width = M_GetFON2PixelWidth(string);

    if (!width)
    {
        char        prev = '\0';
        const int   len = (int)strlen(string);

        for (int i = 0; i < len; i++)
        {
            const int   j = chartoi[(int)string[i]];

            for (int k = 0; bigkern[k].char1; k++)
                if (prev == bigkern[k].char1 && string[i] == bigkern[k].char2)
                    width += bigkern[k].adjust;

            width += (j == -1 ? SPACEWIDTH : (int)strlen(redcharset[j]) / 18 - 2);
            prev = string[i];
        }
    }

    return width;
}

//
// M_DrawCenteredString
//  draw a string centered horizontally on screen
//
void M_DrawCenteredString(int y, char *string)
{
    M_DrawString((VANILLAWIDTH - M_BigStringWidth(string) - 1) / 2, y, string, false, true);
}

//
// M_SplitString
//  split string of words into two lines
//
static void M_SplitString(char *string)
{
    const int   len = (int)strlen(string);

    for (int i = len / 2 - 1; i < len; i++)
        if (string[i] == ' ')
        {
            string[i] = '\n';
            break;
        }
}

//
// M_DrawPatchWithShadow
//  draw patch with shadow on screen
//
static void M_DrawPatchWithShadow(int x, int y, patch_t *patch, bool highlight)
{
    if (!patch)
        return;

    if (LITTLESHORT(patch->height) < VANILLAHEIGHT)
        V_DrawMenuPatch(x, y, patch, highlight, SCREENWIDTH);
    else
        V_DrawPagePatch(0, patch);
}

//
// M_DrawCenteredPatchWithShadow
//  draw patch with shadow horizontally centered on screen
//
static void M_DrawCenteredPatchWithShadow(int y, patch_t *patch)
{
    if (!patch)
        return;

    if (LITTLESHORT(patch->height) < VANILLAHEIGHT)
        V_DrawMenuPatch((VANILLAWIDTH - LITTLESHORT(patch->width)) / 2 + LITTLESHORT(patch->leftoffset),
            y, patch, false, SCREENWIDTH);
    else
        V_DrawPagePatch(0, patch);
}

//
// M_ReadSaveStrings
//  read the strings from the savegame files
//
static void M_ReadSaveStrings(void)
{
    savegames = false;

    for (int i = 0; i < load_end; i++)
    {
        FILE    *handle = P_OpenSaveGame(P_SaveGameFile(i));

        if (!handle)
        {
            M_StringCopy(savegamestrings[i], s_EMPTYSTRING, sizeof(savegamestrings[0]));
            LoadGameMenu[i].status = 0;
            continue;
        }

        if (fread(&savegamestrings[i], 1, SAVESTRINGSIZE, handle))
        {
            savegamestrings[i][SAVESTRINGSIZE - 1] = '\0';

            if (*savegamestrings[i])
            {
                savegames = true;
                LoadGameMenu[i].status = 1;
            }
            else
            {
                M_StringCopy(savegamestrings[i], s_EMPTYSTRING, sizeof(savegamestrings[0]));
                LoadGameMenu[i].status = 0;
            }
        }
        else
        {
            M_StringCopy(savegamestrings[i], s_EMPTYSTRING, sizeof(savegamestrings[0]));
            LoadGameMenu[i].status = 0;
        }

        fclose(handle);
    }

    if (LoadGameMenu[AUTOSAVESLOT].status)
        savegames = true;
}

static byte saveg_read8(FILE *file)
{
    byte    result = 0;

    if (fread(&result, 1, 1, file) < 1)
        return 0;

    return result;
}

//
// M_CheckSaveGame
//
static bool M_CheckSaveGame(int *ep, int *map, int slot)
{
    FILE    *file = P_OpenSaveGame(P_SaveGameFile(slot));
    int     mission;

    if (!file)
        return false;

    for (int i = 0; i < SAVESTRINGSIZE + VERSIONSIZE + 1; i++)
        saveg_read8(file);

    *ep = saveg_read8(file);
    *map = saveg_read8(file);
    mission = saveg_read8(file);

    fclose(file);

    // switch expansions if necessary
    if (mission == doom2)
    {
        if (gamemission == doom2)
            return true;

        if (gamemission == pack_nerve || gamemission == pack_masterlevels)
        {
            ExpDef.laston = ex1;
            expansion = 1;
            gamemission = doom2;

            M_SaveCVARs();

            return true;
        }
        else
            return false;
    }

    if (mission == pack_nerve)
    {
        if (gamemission == pack_nerve)
            return true;

        if (gamemission == doom2 && nerve)
        {
            ExpDef.laston = ex2;
            expansion = 2;
            gamemission = pack_nerve;

            M_SaveCVARs();

            return true;
        }
        else
            return false;
    }

    if (mission == pack_masterlevels)
    {
        if (gamemission == pack_masterlevels)
            return true;

        if (gamemission == doom2 && masterlevels)
        {
            ExpDef.laston = (nerve ? ex3 : ex2);
            expansion = (nerve ? 3 : 2);
            gamemission = pack_masterlevels;

            M_SaveCVARs();

            return true;
        }
        else
            return false;
    }

    if (mission != gamemission)
        return false;

    if (*ep > 1 && gamemode == shareware)
        return false;

    if (*ep > 3 && gamemode == registered)
        return false;

    return true;
}

int M_CountSaveGames(void)
{
    int count = 0;

    for (int i = 0; i < load_end; i++)
    {
        int ep;
        int map;

        if (M_CheckSaveGame(&ep, &map, i))
            count++;
    }

    return count;
}

static int M_SaveMenuSlotY(int slot)
{
    return (LoadDef.y + slot * LINEHEIGHT + OFFSET + (slot > AUTOSAVESLOT ? AUTOSAVEGAP : 0));
}

//
// Draw border for the savegame description
//
static void M_DrawSaveLoadBorder(int x, int y, bool highlight)
{
    if (M_LSCNTR)
    {
        x += 3;
        M_DrawPatchWithShadow(x, y + 11, W_CacheLumpName("M_LSLEFT"), highlight);
        x += 8;

        for (int i = 0; i < 24; i++)
        {
            M_DrawPatchWithShadow(x, y + 11, W_CacheLumpName("M_LSCNTR"), highlight);
            x += 8;
        }

        M_DrawPatchWithShadow(x, y + 11, W_CacheLumpName("M_LSRGHT"), highlight);
    }
    else
    {
        for (int yy = 0; yy < 16; yy++)
            for (int xx = 0; xx < 8; xx++)
                V_DrawPixel(x + xx, y + yy, lsleft[yy * 8 + xx], highlight, true);

        x += 8;

        for (int i = 0; i < 24; i++)
        {
            for (int yy = 0; yy < 16; yy++)
                for (int xx = 0; xx < 8; xx++)
                    V_DrawPixel(x + xx, y + yy, lscntr[yy * 8 + xx], highlight, true);

            x += 8;
        }

        for (int yy = 0; yy < 16; yy++)
            for (int xx = 0; xx < 9; xx++)
                V_DrawPixel(x + xx, y + yy, lsrght[yy * 9 + xx], highlight, true);
    }
}

//
// M_LoadGame
//
static void M_FitSaveString(char *string)
{
    M_TruncateWithEllipsis(string, SAVESTRINGSIZE, string, SAVESTRINGPIXELWIDTH, true);
}

static void M_DrawLoad(void)
{
    M_DrawMenuBackground();
    V_SetMenuHighlightFade(100);

    if (M_LGTTL)
        M_DrawCenteredPatchWithShadow(OFFSET - 5, W_CacheLumpName("M_LGTTL"));
    else if (M_LOADG)
        M_DrawCenteredPatchWithShadow(OFFSET - 5, W_CacheLumpName("M_LOADG"));
    else
    {
        char    *temp = uppercase(s_M_LOADGAME);

        M_DrawCenteredString(OFFSET - 5, temp);
        free(temp);
    }

    for (int i = 0; i < load_end; i++)
    {
        const int   y = M_SaveMenuSlotY(i);
        const int   fade = M_GetMenuItemHighlightFade(&LoadDef, i);

        M_SetMenuItemHighlight(&LoadDef, i, fade);
        M_DrawSaveLoadBorder(LoadDef.x - 11, y - 4, (fade > 0));

        currentmenu->menuitems[i].x = LoadDef.x - 11 + MAXWIDESCREENDELTA;
        currentmenu->menuitems[i].y = y - 4;
        currentmenu->menuitems[i].width = 209;
        currentmenu->menuitems[i].height = LITTLESHORT(((patch_t *)W_CacheLumpName("M_LSLEFT"))->height) + 1;

        M_FitSaveString(savegamestrings[i]);

        M_WriteText(LoadDef.x - 2 + (M_StringCompare(savegamestrings[i], s_EMPTYSTRING)
            && s_EMPTYSTRING[0] == '-' && s_EMPTYSTRING[1] == '\0') * 6, y,
            savegamestrings[i], (fade > 0), false, '\0');
        V_SetMenuHighlightFade(100);
    }
}

//
// User wants to load this game
//
static void M_LoadSelect(int choice)
{
    int ep;
    int map;

    if (M_CheckSaveGame(&ep, &map, choice))
    {
        char    name[SAVESTRINGSIZE];

        M_StringCopy(name, P_SaveGameFile(choice), sizeof(name));
        S_StartSound(NULL, sfx_pistol);

        functionkey = 0;

        if (choice != AUTOSAVESLOT)
            quicksaveslot = choice;

        savegameslot = choice;

        G_LoadGame(name);
    }
    else
    {
        C_ShowConsole(false);
        C_Warning(0, "This savegame requires a different WAD.");
    }

    M_CloseMenu();
}

//
// Selected from DOOM menu
//
static void M_LoadGame(int choice)
{
    M_ReadSaveStrings();

    if (!savegames)
        return;

    if (LoadDef.laston >= load_end)
        LoadDef.laston = load_end - 1;

    if (LoadDef.laston != AUTOSAVESLOT && M_StringCompare(savegamestrings[LoadDef.laston], s_EMPTYSTRING))
        LoadDef.laston = AUTOSAVESLOT;

    M_SetupNextMenu(&LoadDef);
}

static void M_SetCaretPos(int pointerx)
{
    const int   len = (int)strlen(savegamestrings[itemon]);
    int         x = LoadDef.x - 2 + MAXWIDESCREENDELTA;

    for (savecharindex = 0; savecharindex < len; savecharindex++)
    {
        const int   width = M_CharacterWidth(savegamestrings[itemon][savecharindex],
                        (!savecharindex ? '\0' : savegamestrings[itemon][savecharindex - 1]));

        if (pointerx < (x += width / 2))
            break;

        x += (width - width / 2);
    }
}

//
// M_SaveGame
//
static void M_DrawSave(void)
{
    M_DrawMenuBackground();
    V_SetMenuHighlightFade(100);

    // draw menu subtitle
    if (M_SGTTL)
        M_DrawCenteredPatchWithShadow(OFFSET - 5, W_CacheLumpName("M_SGTTL"));
    else if (M_SAVEG)
        M_DrawCenteredPatchWithShadow(OFFSET - 5, W_CacheLumpName("M_SAVEG"));
    else
    {
        char    *temp = uppercase(s_M_SAVEGAME);

        M_DrawCenteredString(OFFSET - 5, temp);
        free(temp);
    }

    // draw each save game slot
    for (int i = 0; i < load_end; i++)
    {
        const int   y = M_SaveMenuSlotY(i);
        const int   fade = M_GetMenuItemHighlightFade(&SaveDef, i);

        M_SetMenuItemHighlight(&SaveDef, i, fade);
        M_DrawSaveLoadBorder(LoadDef.x - 11, y - 4, (fade > 0));

        currentmenu->menuitems[i].x = LoadDef.x - 11 + MAXWIDESCREENDELTA;
        currentmenu->menuitems[i].y = y - 4;
        currentmenu->menuitems[i].width = 209;
        currentmenu->menuitems[i].height = LITTLESHORT(((patch_t *)W_CacheLumpName("M_LSLEFT"))->height) + 1;

        M_FitSaveString(savegamestrings[i]);

        // draw save game description
        if (savestringenter && i == itemon)
        {
            char        left[256] = "";
            char        right[256] = "";
            int         x = LoadDef.x - 2;
            const bool  narrow = (caretcolor == caretbordercolor);
            const int   len = (int)strlen(savegamestrings[i]);

            savecharindex = MIN(savecharindex, len);

            // draw text to left of text caret
            for (int j = 0; j < savecharindex; j++)
                left[j] = savegamestrings[i][j];

            left[savecharindex] = '\0';
            M_WriteText(x, y, left, true, false, '\0');
            x += M_StringWidth(left) - 1;

            // draw text caret
            if (showcaret || !windowfocused)
            {
                byte        *dot = *screens + ((y - 1) * SCREENWIDTH + x + WIDESCREENDELTA) * 2;
                const int   height = (LITTLESHORT(hu_font[0]->height) * 2 + 4) * SCREENWIDTH;
                const byte  bordercolor = V_GetMenuHighlightColor(caretbordercolor, true);
                const byte  centercolor = V_GetMenuHighlightColor(caretcolor, true);

                if (narrow)
                    dot += 2;

                for (int j = 0; j < height; j += SCREENWIDTH)
                    if (narrow)
                    {
                        *(dot + j) = centercolor;
                        *(dot + j + 1) = centercolor;
                        *(dot + j + 2) = centercolor;
                        *(dot + j + 3) = centercolor;
                    }
                    else if (j < SCREENWIDTH * 2 || j >= height - SCREENWIDTH * 2)
                    {
                        *(dot + j) = bordercolor;
                        *(dot + j + 1) = bordercolor;
                        *(dot + j + 2) = bordercolor;
                        *(dot + j + 3) = bordercolor;
                        *(dot + j + 4) = bordercolor;
                        *(dot + j + 5) = bordercolor;
                    }
                    else
                    {
                        *(dot + j) = bordercolor;
                        *(dot + j + 1) = bordercolor;
                        *(dot + j + 2) = centercolor;
                        *(dot + j + 3) = centercolor;
                        *(dot + j + 4) = bordercolor;
                        *(dot + j + 5) = bordercolor;
                    }
            }

            // draw text to right of text caret
            for (int j = 0; j < len - savecharindex; j++)
                right[j] = savegamestrings[i][j + savecharindex];

            right[len - savecharindex] = '\0';
            M_WriteText(x + (narrow ? 3 : 2), y, right, true, false,
                (savecharindex >= 1 ? left[savecharindex - 1] : '\0'));
        }
        else
            M_WriteText(LoadDef.x - 2 + (M_StringCompare(savegamestrings[i], s_EMPTYSTRING)
                && s_EMPTYSTRING[0] == '-' && s_EMPTYSTRING[1] == '\0') * 6, y,
                savegamestrings[i], (fade > 0), false, '\0');

        V_SetMenuHighlightFade(100);
    }
}

//
// M_Responder calls this when user is finished
//
static void M_DoSave(int slot)
{
    M_CloseMenu();
    G_SaveGame(slot, savegamestrings[slot], "");

    functionkey = 0;

    if (slot != AUTOSAVESLOT)
        quicksaveslot = slot;
}

//
// User wants to save. Start string input for M_Responder
//
static bool M_SaveGameDescriptionMatchesMap(const char *description, const int ep, const int map)
{
    char    savedmapnum[sizeof(mapnum)];
    char    savedmaptitle[sizeof(maptitle)];
    char    savedmapnumandtitle[sizeof(mapnumandtitle)];
    char    savedautomaptitle[sizeof(automaptitle)];
    bool    match;

    M_StringCopy(savedmapnum, mapnum, sizeof(savedmapnum));
    M_StringCopy(savedmaptitle, maptitle, sizeof(savedmaptitle));
    M_StringCopy(savedmapnumandtitle, mapnumandtitle, sizeof(savedmapnumandtitle));
    M_StringCopy(savedautomaptitle, automaptitle, sizeof(savedautomaptitle));

    P_MapName(ep, map);
    match = M_StringCompare(description, maptitle);

    M_StringCopy(mapnum, savedmapnum, sizeof(mapnum));
    M_StringCopy(maptitle, savedmaptitle, sizeof(maptitle));
    M_StringCopy(mapnumandtitle, savedmapnumandtitle, sizeof(mapnumandtitle));
    M_StringCopy(automaptitle, savedautomaptitle, sizeof(automaptitle));

    return match;
}

char *M_BuildAutosaveName(char *buffer, size_t size)
{
    M_snprintf(buffer, (int)size, AUTOSAVEPREFIX "%s", maptitle);
    return buffer;
}

void M_UpdateSaveGameName(int i)
{
    bool        match = false;
    const int   len = (int)strlen(savegamestrings[i]);

    if (i == AUTOSAVESLOT)
    {
        M_BuildAutosaveName(savegamestrings[i], sizeof(savegamestrings[i]));
        return;
    }

    if (M_StringCompare(savegamestrings[i], s_EMPTYSTRING))
        match = true;
    else if (gamemission == doom && len == 4
        && savegamestrings[i][0] == 'E' && isdigit((int)savegamestrings[i][1])
        && savegamestrings[i][2] == 'M' && isdigit((int)savegamestrings[i][3])
        && W_CheckNumForName(savegamestrings[i]) >= 0)
        match = true;
    else if (gamemission != doom && len == 5
        && savegamestrings[i][0] == 'M' && savegamestrings[i][1] == 'A' && savegamestrings[i][2] == 'P'
        && isdigit((int)savegamestrings[i][3]) && isdigit((int)savegamestrings[i][4])
        && W_CheckNumForName(savegamestrings[i]) >= 0)
        match = true;

    if (!match)
    {
        if (len >= 4 && savegamestrings[i][len - 1] == '.' && savegamestrings[i][len - 2] == '.'
            && savegamestrings[i][len - 3] == '.' && savegamestrings[i][len - 4] != '.')
            match = true;
        else
        {
            int ep;
            int map;

            if (M_CheckSaveGame(&ep, &map, i))
            {
                if ((gamemission == doom && map == 10 && M_StringCompare(savegamestrings[i], s_HUSTR_E1M4B))
                    || (gamemission == doom && map == 11 && M_StringCompare(savegamestrings[i], s_HUSTR_E1M8B))
                    || M_SaveGameDescriptionMatchesMap(savegamestrings[i], ep, map))
                    match = true;
            }
        }
    }

    if (match)
        M_StringCopy(savegamestrings[i], maptitle, sizeof(savegamestrings[0]));
}

static void M_SaveSelect(int choice)
{
    // we are going to be intercepting all chars
    SDL_StartTextInput();
    savestringenter = true;
    itemon = choice;
    M_StringCopy(saveoldstring, savegamestrings[itemon], sizeof(saveoldstring));
    M_UpdateSaveGameName(itemon);

    if (savepointerx >= 0 && M_StringCompare(saveoldstring, savegamestrings[itemon]))
        M_SetCaretPos(savepointerx);
    else
        savecharindex = (int)strlen(savegamestrings[itemon]);

    savepointerx = -1;
    showcaret = true;
    caretwait = CARETANIMCOUNT;
}

//
// Selected from DOOM menu
//
static void M_SaveGame(int choice)
{
    M_SetupNextMenu(&SaveDef);
    M_ReadSaveStrings();

    if (SaveDef.laston <= AUTOSAVESLOT)
        SaveDef.laston = load1;
}

//
// M_QuickSave
//
static void M_QuickSave(void)
{
    if (quicksaveslot < 0)
    {
        if (functionkey == KEY_F6)
        {
            functionkey = 0;
            M_CloseMenu();
            S_StartSound(NULL, sfx_swtchx);
            D_FadeScreen(false);
        }
        else
        {
            functionkey = KEY_F6;
            M_OpenMainMenu();
            M_ReadSaveStrings();
            M_SetupNextMenu(&SaveDef);
            S_StartSound(NULL, sfx_swtchn);
        }

        return;
    }

    M_UpdateSaveGameName(quicksaveslot);
    M_DoSave(quicksaveslot);
}

//
// M_QuickLoad
//
static void M_QuickLoadResponse(int key)
{
    messagetoprint = false;

    if (key == 'y')
    {
        M_LoadSelect(quicksaveslot);
        S_StartSound(NULL, sfx_swtchx);
    }
    else
    {
        functionkey = 0;
        M_CloseMenu();
    }
}

static void M_QuickLoad(void)
{
    static char loadstring[160];

    S_StartSound(NULL, sfx_swtchn);

    if (quicksaveslot < 0)
    {
        functionkey = 0;

        if (savegames)
            M_LoadGame(0);

        return;
    }

    M_snprintf(loadstring, sizeof(loadstring), s_QLPROMPT, savegamestrings[quicksaveslot]);
    M_SplitString(loadstring);

    if (M_StringEndsWith(loadstring, s_PRESSYN))
    {
        int len = (int)(strlen(loadstring) - strlen(s_PRESSYN));

        loadstring[len] = '\0';

        while (len > 0 && (loadstring[len - 1] == ' ' || loadstring[len - 1] == '\n'))
            loadstring[--len] = '\0';
    }

    M_StartButtonMessage(loadstring, &M_QuickLoadResponse, false);
}

static void M_DeleteSaveGameResponse(int key)
{
    if (key == 'y')
    {
        static char buffer[1024];
        char        *description;

        M_StringCopy(buffer, P_SaveGameFile(itemon), sizeof(buffer));
        description = titlecase(savegamestrings[itemon]);
        description = (M_StringStartsWith(description, AUTOSAVEPREFIX) ? description + 11 : description);

        if (remove(buffer))
        {
            C_Warning(0, "\"%s\" couldn't be deleted.", description);
            M_CloseMenu();
            C_ShowConsole(false);
            D_FadeScreen(false);
            free(description);
            return;
        }

        M_snprintf(buffer, sizeof(buffer), s_GGDELETED, description);
        C_Output("%s", buffer);
        HU_SetPlayerMessage(buffer, false, false);
        message_dontfuckwithme = true;
        M_ReadSaveStrings();
        free(description);

        if (itemon == quicksaveslot)
            quicksaveslot = -1;

        if (savegames)
        {
            int previtem = itemon;
            int nextitem = itemon;

            while (M_StringCompare(savegamestrings[previtem], s_EMPTYSTRING))
                previtem = (previtem == load1 ? load8 : previtem - 1);

            while (M_StringCompare(savegamestrings[nextitem], s_EMPTYSTRING))
                nextitem = (nextitem == load8 ? load1 : nextitem + 1);

            itemon = (itemon - previtem < nextitem - itemon ? previtem : nextitem);
        }
        else
        {
            M_SetupNextMenu(&MainDef);
            MainDef.laston = itemon = new_game;
            SaveDef.laston = load1;
        }
    }
}

static void M_DeleteSaveGame(void)
{
    static char line1[160];
    const char  *description = (M_StringStartsWith(savegamestrings[itemon], AUTOSAVEPREFIX) ?
                    savegamestrings[itemon] + 11 : savegamestrings[itemon]);

    M_snprintf(line1, sizeof(line1), s_DELPROMPT, description);
    M_SplitString(line1);
    M_StartButtonMessage(line1, &M_DeleteSaveGameResponse, false);
}

//
// M_DrawHelp
//
static void M_DrawHelp(void)
{
    char    lumpname[9] = "HELP1";
    int     lump = -1;

    if (gamemode == shareware)
        M_StringCopy(lumpname, "HELP3", sizeof(lumpname));
    else if (gamemode == commercial)
        M_StringCopy(lumpname, (legacyofrust ? "HELP4" : "HELP"), sizeof(lumpname));

    if (REKKR && W_CheckNumForName("HELP1W") >= 0)
    {
        V_DrawPagePatch(0, W_CacheLumpNum(W_GetLastNumForNameFromNonResourceWAD("HELP1W")));

        if (mapwindow)
            memset(mapscreen, nearestblack, MAPAREA);
    }
    else if (chex || FREEDOOM || hacx || harmony || REKKRSA)
    {
        V_DrawPagePatch(0, W_CacheLumpNum(W_GetLastNumForNameFromNonResourceWAD(gamemode == commercial ?
            "HELP" : "HELP1")));

        if (mapwindow)
            memset(mapscreen, nearestblack, MAPAREA);
    }
    else if (autosigil || (lump = W_CheckNumForName(lumpname)) < 0 || lumpinfo[lump]->wadfile->type == IWAD
        || D_IsResourceWAD(lumpinfo[lump]->wadfile->path))
    {
        if (gamestate == GS_LEVEL)
        {
            viewplayer->fixedcolormap = 0;
            viewplayer->mo->angle = playerangle;
        }

        M_DrawHelpBackground();
        M_DrawHelpText();
    }
    else
    {
        V_DrawPagePatch(0, W_CacheLumpName(lumpname));

        if (mapwindow)
            memset(mapscreen, nearestblack, MAPAREA);
    }

    C_UpdateOverlays();
}

//
// M_DrawPalette
//
static void M_DrawPalette(void)
{
    patch_t     *DRCOLOR2 = W_CacheLastLumpName("DRCOLOR2");
    const short width = LITTLESHORT(DRCOLOR2->width);
    const short height = LITTLESHORT(DRCOLOR2->height);
    const int   x = (SCREENWIDTH - width * 16 - 2 * 15) / 2 + 1;
    const int   y = (SCREENHEIGHT - height * 16 - 15) / 2 + 4;

    M_DrawMenuBackground();

    for (int yy = 0; yy < 16; yy++)
        for (int xx = 0; xx < 16; xx++)
        {
            const int  color = yy * 16 + xx;
            char       digits[4];
            int        totalwidth = 0;
            int        numx = x + xx * (width + 2);
            int        numy = y + yy * (height + 1);

            V_DrawColorBackPatch(numx, numy, DRCOLOR2, width, height, color);

            M_snprintf(digits, sizeof(digits), "%i", color);

            for (char *p = digits; *p; p++)
                totalwidth += LITTLESHORT(consolefont[*p - CONSOLEFONTSTART]->width) - (*p == '4');

            numx += (width - totalwidth - 2) / 2 + 1;
            numy += (height - LITTLESHORT(consolefont[0]->height) - 2) / 2 + 1;

            for (char *p = digits; *p; p++)
            {
                patch_t     *num = consolefont[*p - CONSOLEFONTSTART];
                const short numwidth = LITTLESHORT(num->width);

                V_DrawConsoleTextPatch((numx -= (*p == '4')), numy, num, numwidth,
                    I_GetContrastingColor(color), -1, false, tinttab60);
                numx += numwidth;
            }
        }

    C_UpdateOverlays();
}

//
// Change SFX and Music volumes
//
static void M_DrawSound(void)
{
    float   dot;
    int     fade;

    M_DrawMenuBackground();
    V_SetMenuHighlightFade(100);

    if (M_SVOL)
    {
        M_DrawCenteredPatchWithShadow(38 + OFFSET, W_CacheLumpName("M_SVOL"));
        SoundDef.x = (chex ? 68 : 80);
        SoundDef.y = 64;
    }
    else
    {
        char    *temp = uppercase(s_M_SOUNDVOLUME);

        M_DrawCenteredString(38 + OFFSET, temp);
        free(temp);
    }

    dot = (float)(sfxvolume * !nosfx);
    SoundMenu[sound_empty1].sliderx = MAXWIDESCREENDELTA + SoundDef.x - 1 + 6 + (int)(dot * 4.0f) + 2;
    SoundMenu[sound_empty1].width = 16 * 8 + 12;
    fade = M_GetMenuItemHighlightFade(&SoundDef, sfx_vol);
    M_SetMenuItemHighlight(&SoundDef, sfx_vol, fade);
    M_DrawSlider(SoundDef.x - 1, SoundDef.y + 16 * (sfx_vol + 1) + OFFSET + !hacx,
        16, 15, dot, 4.0f, 6, (fade > 0));

    dot = (float)(musicvolume * !nomusic);
    SoundMenu[sound_empty2].sliderx = MAXWIDESCREENDELTA + SoundDef.x - 1 + 6 + (int)(dot * 4.0f) + 2;
    SoundMenu[sound_empty2].width = 16 * 8 + 12;
    fade = M_GetMenuItemHighlightFade(&SoundDef, music_vol);
    M_SetMenuItemHighlight(&SoundDef, music_vol, fade);
    M_DrawSlider(SoundDef.x - 1, SoundDef.y + 16 * (music_vol + 1) + OFFSET + !hacx,
        16, 15, dot, 4.0f, 6, (fade > 0));

    V_SetMenuHighlightFade(100);
}

static void M_Sound(int choice)
{
    M_SetupNextMenu(&SoundDef);
}

static void M_SfxVol(int choice)
{
    if (nosfx)
        return;

    if (!choice)
    {
        if (sfxvolume > 0)
        {
            S_SetSfxVolume(--sfxvolume * (MIX_MAX_VOLUME - 1) / 31);
            S_StartSound(NULL, sfx_stnmov);
            s_sfxvolume = sfxvolume * 100 / 31;
            C_PercentCVAROutput(stringize(s_sfxvolume), s_sfxvolume);
            M_SaveCVARs();
        }
    }
    else
    {
        if (sfxvolume < 31)
        {
            S_SetSfxVolume(++sfxvolume * (MIX_MAX_VOLUME - 1) / 31);
            S_StartSound(NULL, sfx_stnmov);
            s_sfxvolume = sfxvolume * 100 / 31;
            C_PercentCVAROutput(stringize(s_sfxvolume), s_sfxvolume);
            M_SaveCVARs();
        }
    }
}

static void M_MusicVol(int choice)
{
    if (nomusic)
        return;

    if (!choice)
    {
        if (musicvolume > 0)
        {
            musicvolume--;
            S_LowerMusicVolume();
            S_StartSound(NULL, sfx_stnmov);
            s_musicvolume = musicvolume * 100 / 31;
            C_PercentCVAROutput(stringize(s_musicvolume), s_musicvolume);
            M_SaveCVARs();
        }
    }
    else
    {
        if (musicvolume < 31)
        {
            musicvolume++;
            S_LowerMusicVolume();
            S_StartSound(NULL, sfx_stnmov);
            s_musicvolume = musicvolume * 100 / 31;
            C_PercentCVAROutput(stringize(s_musicvolume), s_musicvolume);
            M_SaveCVARs();
        }
    }
}

//
// M_DrawMainMenu
//
static void M_DrawMainMenu(void)
{
    M_DrawMenuBackground();

    if (useresourcetitle)
    {
        patch_t *patch = W_CacheLumpNameFromResourceWAD("M_DOOM");

        V_DrawMenuPatch((VANILLAWIDTH - LITTLESHORT(patch->width)) / 2 - 1, 11 + OFFSET, patch, false, SCREENWIDTH);
    }
    else if (FREEDOOM || chex || hacx || harmony || REKKRSA || autosigil)
    {
        M_DrawPatchWithShadow(94, 2 + OFFSET, W_CacheLastLumpName("M_DOOM"), false);
        MainDef.x = 97;
        MainDef.y = 72;
    }
    else if (M_DOOM)
    {
        if (titleheight == VANILLAHEIGHT)
            V_DrawPatch(94, 2, 0, W_CacheLumpName("M_DOOM"));
        else if (masterlevels)
            M_DrawCenteredPatchWithShadow(2 + OFFSET, W_CacheLumpName("M_DOOM"));
        else
            M_DrawPatchWithShadow(94, 2 + OFFSET, W_CacheLumpName("M_DOOM"), false);

        MainDef.x = 97;
        MainDef.y = (legacyofrust ? 76 : 72);
    }
    else
    {
        patch_t *patch = (gamemission == doom ? W_CacheLumpName("M_DOOM") : W_CacheLastLumpName("M_DOOM"));

        V_DrawMenuPatch((VANILLAWIDTH - LITTLESHORT(patch->width)) / 2 - 1, 11 + OFFSET, patch, false, SCREENWIDTH);
    }
}

//
// M_Episode
//
static int      epi;
bool            customepisodes = false;
static short    episodemenumap[] = { 1, 1, 1, 1, -1, -1, -1, -1, -1, -1 };
static short    episodemenuepisode[] = { 1, 2, 3, 4, -1, -1, -1, -1, -1, -1 };
int             maxmaptoepisode = 0;

void M_AddEpisode(int map, const int ep, const char *lumpname, const char *string)
{
    int   mapindex;

    if (map <= 0 || ep <= 0)
        return;

    mapindex = (gamemode == commercial ? map : ep * 10 + map);

    if (mapindex >= maxmaptoepisode)
    {
        const int   oldmaxmaptoepisode = maxmaptoepisode;

        maxmaptoepisode = mapindex + 100;
        maptoepisode = I_Realloc(maptoepisode, maxmaptoepisode * sizeof(*maptoepisode));

        memset(maptoepisode + oldmaxmaptoepisode, 0,
            (maxmaptoepisode - oldmaxmaptoepisode) * sizeof(*maptoepisode));
    }

    if (gamemode == commercial)
    {
        static int  episodecount = 0;
        static int  prevmap;

        if (map != prevmap)
        {
            episodecount++;
            prevmap = map;
        }

        maptoepisode[mapindex] = episodecount;

        for (int i = mapindex - 1; i >= 0; i--)
            if (!maptoepisode[i])
                maptoepisode[i] = episodecount - 1;
            else
                break;

        for (int i = mapindex + 1; i < maxmaptoepisode; i++)
            if (maptoepisode[i] < episodecount)
                maptoepisode[i] = episodecount;

        map -= (ep - 1) * 10;
    }
    else
    {
        maptoepisode[mapindex] = ep;

        for (int i = mapindex - 1; i >= 0; i--)
            if (!maptoepisode[i])
                maptoepisode[i] = ep - 1;
            else
                break;
    }

    if (!customepisodes)
    {
        customepisodes = true;

        if (gamemode == commercial)
            EpiDef.numitems = 0;
        else if (EpiDef.numitems > 4)
            EpiDef.numitems = 4;
    }

    if (!*lumpname && !*string)
        EpiDef.numitems = 0;
    else
    {
        if (EpiDef.numitems >= 10)
            return;

        for (int i = 0; i < EpiDef.numitems; i++)
            if (episodemenuepisode[i] == ep && episodemenumap[i] == map)
                return;

        episodemenuepisode[EpiDef.numitems] = ep;
        episodemenumap[EpiDef.numitems] = map;
        M_StringCopy(EpisodeMenu[EpiDef.numitems].name, lumpname, sizeof(EpisodeMenu[0].name));
        *EpisodeMenu[EpiDef.numitems].text = M_StringDuplicate(string);
        *episodes[EpiDef.numitems++] = M_StringDuplicate(string);
    }

    NewDef.prevmenu = (EpiDef.numitems > 1 ? &EpiDef : (nerve || masterlevels ? &ExpDef : &MainDef));
}

void M_UpdateSelectedEpisode(void)
{
    if (gamemode == commercial)
        EpiDef.laston = episode - 1;
    else
        EpiDef.laston = MIN(episode, (gamemode == retail ? (sigil ? (sigil2 ? 6 : 5) : 4) :
            (gamemode == shareware || chex ? 1 : 3))) - 1;

    if (menuactive && currentmenu == &EpiDef)
        itemon = EpiDef.laston;
}

static void M_DrawEpisode(void)
{
    M_DrawMenuBackground();

    if (EpiDef.numitems >= 7 || (EpiDef.numitems == 6 && !sigil && !sigil2))
    {
        EpiDef.y = 63 - (EpiDef.numitems - 4) * (LINEHEIGHT / 2);

        if (M_EPISOD)
        {
            M_DrawCenteredPatchWithShadow(EpiDef.y - 5, W_CacheLumpName("M_EPISOD"));
            EpiDef.x = 48;
        }
        else
            M_DrawCenteredString(EpiDef.y - 5, s_M_WHICHEPISODE);
    }
    else
    {
        if (M_NEWG)
        {
            M_DrawCenteredPatchWithShadow(14 + OFFSET, W_CacheLumpName("M_NEWG"));
            EpiDef.x = 48;
            EpiDef.y = 63;
        }
        else if (M_NGAME)
        {
            M_DrawCenteredPatchWithShadow(14 + OFFSET, W_CacheLumpName("M_NGAME"));
            EpiDef.x = 48;
            EpiDef.y = 63;
        }
        else
        {
            char    *temp = uppercase(s_M_NEWGAME);

            M_DrawCenteredString(19 + OFFSET, temp);
            free(temp);
        }

        if (M_EPISOD)
        {
            M_DrawCenteredPatchWithShadow(38 + OFFSET, W_CacheLumpName("M_EPISOD"));
            EpiDef.x = 48;
            EpiDef.y = 63;
        }
        else
            M_DrawCenteredString(44 + OFFSET, s_M_WHICHEPISODE);
    }
}

void M_SetWindowCaption(void)
{
    static char caption[512];

    if (gamestate == GS_LEVEL)
    {
        if (gamemode == commercial)
        {
            if (customepisodes)
            {
                const int   ep = (gamemap < maxmaptoepisode ? maptoepisode[gamemap] : 0);
                const char  *epname = NULL;

                if (ep > 0 && ep < MAXEPISODES && episodes[ep - 1])
                    epname = *episodes[ep - 1];

                if (epname)
                    M_snprintf(caption, sizeof(caption), "%s \xC2\xB7 %s \xC2\xB7 %s \xC2\xB7 %s",
                        mapnumandtitle, epname, gamedescription, DOOMRETRO_NAME);
                else
                    M_snprintf(caption, sizeof(caption), "%s \xC2\xB7 %s \xC2\xB7 %s",
                        mapnumandtitle, gamedescription, DOOMRETRO_NAME);
            }
            else if ((gamemission == doom2 && !nerve) || gamemission == pack_plut
                || gamemission == pack_tnt || customgamedescription || M_StringEndsWith(gamedescription, ".wad"))
                M_snprintf(caption, sizeof(caption), "%s \xC2\xB7 %s \xC2\xB7 %s",
                    mapnumandtitle, gamedescription, DOOMRETRO_NAME);
            else
                M_snprintf(caption, sizeof(caption), "%s \xC2\xB7 %s: %s \xC2\xB7 %s",
                    mapnumandtitle, gamedescription, *expansions[(gamemission == pack_nerve ? ex2 :
                        (gamemission == pack_masterlevels ? ex3 : ex1))],
                    DOOMRETRO_NAME);
        }
        else
        {
            const int   ep = gameepisode;
            const char  *epname = NULL;

            if ((!chex || customepisodes) && ep > 0 && ep < MAXEPISODES && episodes[ep - 1])
                epname = *episodes[ep - 1];

            if (epname && *epname)
                M_snprintf(caption, sizeof(caption), "%s \xC2\xB7 %s \xC2\xB7 %s \xC2\xB7 %s",
                    mapnumandtitle, epname, gamedescription, DOOMRETRO_NAME);
            else
                M_snprintf(caption, sizeof(caption), "%s \xC2\xB7 %s \xC2\xB7 %s",
                    mapnumandtitle, gamedescription, DOOMRETRO_NAME);
        }
    }
    else
        M_snprintf(caption, sizeof(caption), "%s \xC2\xB7 %s", gamedescription, DOOMRETRO_NAME);

    SDL_SetWindowTitle(window, caption);
}

void M_UpdateSelectedExpansion(void)
{
    ExpDef.laston = ((expansion >= 1 && expansion <= ExpDef.numitems) ? expansion - 1 : 0);

    if (gamestate != GS_LEVEL && gamestate != GS_INTERMISSION && gamestate != GS_FINALE)
        gamemission = D_GetGameMissionForExpansion();

    if (menuactive && currentmenu == &ExpDef)
        itemon = ExpDef.laston;
}

static void M_DrawExpansion(void)
{
    M_DrawMenuBackground();

    if (M_NEWG)
    {
        M_DrawCenteredPatchWithShadow(14 + OFFSET, W_CacheLumpName("M_NEWG"));
        EpiDef.x = 48;
        EpiDef.y = 63;
    }
    else if (M_NGAME)
    {
        M_DrawCenteredPatchWithShadow(14 + OFFSET, W_CacheLumpName("M_NGAME"));
        EpiDef.x = 48;
        EpiDef.y = 63;
    }
    else
    {
        char    *temp = uppercase(s_M_NEWGAME);

        M_DrawCenteredString(19 + OFFSET, temp);
        free(temp);
    }

    if (M_EPISOD)
    {
        M_DrawCenteredPatchWithShadow(38 + OFFSET, W_CacheLumpName("M_EPISOD"));
        EpiDef.x = 48;
        EpiDef.y = 63;
    }
    else
        M_DrawCenteredString(44 + OFFSET, s_M_WHICHEXPANSION);
}

static void M_VerifyNightmare(int key)
{
    messagetoprint = false;

    if (key != 'y')
        M_SetupNextMenu(&NewDef);
    else
    {
        HU_DrawDisk();
        quicksaveslot = -1;
        M_CloseMenu();
        viewplayer->cheats = 0;

        if (gamemode == commercial && !customepisodes)
            M_UpdateGameMissionFromExpansion();

        G_DeferredInitNew((skill_t)nightmare, (gamemode == commercial && !customepisodes ? expansion : epi + 1), 1);
    }
}

static void M_ChooseSkill(int choice)
{
    if (choice == nightmare && gameskill != sk_nightmare && !nomonsters)
    {
        M_StartButtonMessage(s_NIGHTMARE, &M_VerifyNightmare, false);
        return;
    }

    HU_DrawDisk();
    S_StartSound(NULL, sfx_pistol);
    quicksaveslot = -1;
    M_CloseMenu();
    viewplayer->cheats = 0;

    if (gamemode == commercial && !customepisodes)
        M_UpdateGameMissionFromExpansion();

    if (KDIKDIZD)
        G_DeferredInitNew((skill_t)choice, 1, 13);
    else if (customepisodes)
        G_DeferredInitNew((skill_t)choice, episodemenuepisode[epi], episodemenumap[epi]);
    else
        G_DeferredInitNew((skill_t)choice, (gamemode == commercial ? expansion : epi + 1), 1);
}

static void M_Episode(int choice)
{
    if (!customepisodes)
    {
        if (gamemode == shareware && choice)
        {
            M_StartOKButtonMessage(s_SWSTRING, menuitemactivatedwithmouse);
            menuitemactivatedwithmouse = false;

            M_SetupNextMenu(&EpiDef);
            return;
        }
    }

    epi = choice;
    M_SetupNextMenu(&NewDef);
}

static void M_Expansion(int choice)
{
    expansion = choice + 1;

    if (!M_IsPlayingGame())
        M_UpdateGameMissionFromExpansion();

    D_SetSaveGameFolder(false);
    M_ReadSaveStrings();
    M_SetupNextMenu(&NewDef);
}

static bool M_IsPlayingGame(void)
{
    return (gamestate == GS_LEVEL || gamestate == GS_INTERMISSION || gamestate == GS_FINALE);
}

static void M_UpdateGameMissionFromExpansion(void)
{
    gamemission = D_GetGameMissionForExpansion();
}

//
// M_NewGame
//
void M_UpdateSelectedSkillLevel(void)
{
    NewDef.laston = skilllevel - 1;

    if (menuactive && currentmenu == &NewDef)
        itemon = NewDef.laston;
}

static void M_DrawNewGame(void)
{
    M_DrawMenuBackground();

    if (M_NEWG)
    {
        M_DrawCenteredPatchWithShadow(14 + OFFSET, W_CacheLumpName("M_NEWG"));
        NewDef.x = (chex ? 98 : 48);
        NewDef.y = 63;
    }
    else if (M_NGAME)
    {
        M_DrawCenteredPatchWithShadow(14 + OFFSET, W_CacheLumpName("M_NGAME"));
        NewDef.x = (chex ? 98 : 48);
        NewDef.y = 63;
    }
    else
    {
        char    *temp = uppercase(s_M_NEWGAME);

        M_DrawCenteredString(19 + OFFSET, temp);
        free(temp);
    }

    if (M_SKILL)
    {
        M_DrawCenteredPatchWithShadow(38 + OFFSET, W_CacheLumpName("M_SKILL"));
        NewDef.x = (chex ? 98 : 48);
        NewDef.y = 63;
    }
    else
        M_DrawCenteredString(44 + OFFSET, s_M_CHOOSESKILLLEVEL);
}

static void M_NewGame(int choice)
{
    M_SetupNextMenu(chex ? &NewDef : ((gamemode == commercial && !customepisodes) || EpiDef.numitems <= 1 ?
        (nerve || masterlevels ? &ExpDef : &NewDef) : &EpiDef));
}

//
// M_Options
//
static void M_DrawOptions(void)
{
    float   dot;
    int     fade;

    M_DrawMenuBackground();

    if (M_OPTTTL)
    {
        M_DrawCenteredPatchWithShadow(OptionsDef.y - 7, W_CacheLumpName("M_OPTTTL"));
        OptionsDef.x = (chex ? 69 : 60);
    }
    else
    {
        char    *temp = uppercase(s_M_OPTIONS);

        M_DrawCenteredString(OFFSET, temp);
        free(temp);
    }

    if (messages)
    {
        fade = M_GetMenuItemHighlightFade(&OptionsDef, msgs);
        M_SetMenuItemHighlight(&OptionsDef, msgs, fade);

        if (M_MSGON)
        {
            short   width = LITTLESHORT(((patch_t *)W_CacheLumpName(OptionsMenu[msgs].name))->width);
            patch_t *patch = W_CacheLumpName("M_MSGON");

            patch->leftoffset = 0;

            if (FREEDOOM)
                patch->topoffset = 0;

            M_DrawPatchWithShadow(OptionsDef.x + (REKKR ? width - 11 : width + 6),
                OptionsDef.y + 16 * msgs + (REKKR ? OFFSET + 2 : OFFSET),
                patch, (fade > 0));
        }
        else
            M_DrawString(OptionsDef.x + M_BigStringWidth(*currentmenu->menuitems[msgs].text)
                + M_BigStringWidth(" "), OptionsDef.y + 16 * msgs + OFFSET,
                s_M_ON, (fade > 0), true);
    }
    else
    {
        fade = M_GetMenuItemHighlightFade(&OptionsDef, msgs);
        M_SetMenuItemHighlight(&OptionsDef, msgs, fade);

        if (M_MSGOFF)
        {
            short   width = LITTLESHORT(((patch_t *)W_CacheLumpName(OptionsMenu[msgs].name))->width);
            patch_t *patch = W_CacheLumpName("M_MSGOFF");

            patch->leftoffset = 0;

            if (FREEDOOM)
                patch->topoffset = 0;

            M_DrawPatchWithShadow(OptionsDef.x + (REKKR ? width - 11 : width + 6),
                OptionsDef.y + 16 * msgs + (REKKR ? OFFSET + 2 : OFFSET),
                patch, (fade > 0));
        }
        else
            M_DrawString(OptionsDef.x + M_BigStringWidth(*currentmenu->menuitems[msgs].text)
                + M_BigStringWidth(" "), OptionsDef.y + 16 * msgs + OFFSET,
                s_M_OFF, (fade > 0), true);
    }

    if (r_detail == r_detail_low)
    {
        fade = M_GetMenuItemHighlightFade(&OptionsDef, detail);
        M_SetMenuItemHighlight(&OptionsDef, detail, fade);

        if (M_GDLOW)
        {
            short   width = LITTLESHORT(((patch_t *)W_CacheLumpName(OptionsMenu[detail].name))->width);
            patch_t *patch = W_CacheLumpName("M_GDLOW");

            patch->leftoffset = 0;

            if (FREEDOOM)
                patch->topoffset = 0;

            M_DrawPatchWithShadow(OptionsDef.x + (REKKR ? width - 13 : width + 6),
                OptionsDef.y + 16 * detail + (REKKR ? OFFSET + 2 : OFFSET),
                patch, (fade > 0));
        }
        else
            M_DrawString(OptionsDef.x + M_BigStringWidth(*currentmenu->menuitems[detail].text)
                + M_BigStringWidth(" "), OptionsDef.y + 16 * detail + OFFSET,
                s_M_LOW, (fade > 0), true);
    }
    else
    {
        fade = M_GetMenuItemHighlightFade(&OptionsDef, detail);
        M_SetMenuItemHighlight(&OptionsDef, detail, fade);

        if (M_GDHIGH)
        {
            short   width = LITTLESHORT(((patch_t *)W_CacheLumpName(OptionsMenu[detail].name))->width);
            patch_t *patch = W_CacheLumpName("M_GDHIGH");

            patch->leftoffset = 0;

            if (FREEDOOM)
                patch->topoffset = 0;

            M_DrawPatchWithShadow(OptionsDef.x + (REKKR ? width - 13 : width + 6),
                OptionsDef.y + 16 * detail + (REKKR ? OFFSET + 2 : OFFSET),
                patch, (fade > 0));
        }
        else
            M_DrawString(OptionsDef.x + M_BigStringWidth(*currentmenu->menuitems[detail].text)
                + M_BigStringWidth(" "), OptionsDef.y + 16 * detail + OFFSET,
                s_M_HIGH, (fade > 0), true);
    }

    dot = M_ScreenSizeSliderDot();
    OptionsMenu[option_empty1].sliderx = MAXWIDESCREENDELTA
        + OptionsDef.x - 1 + 8 + (int)(dot * 6.54f) + 2;
    OptionsMenu[option_empty1].width = 16 * 8 + 12;
    fade = M_GetMenuItemHighlightFade(&OptionsDef, scrnsize);
    M_SetMenuItemHighlight(&OptionsDef, scrnsize, fade);
    M_DrawSlider(OptionsDef.x - 1, OptionsDef.y + 16 * (scrnsize + 1) + OFFSET + !hacx,
        9, 15, dot, 6.54f, 8, (fade > 0));

    if (usingcontroller && (!M_MSENS || DBIGFONT))
    {
        dot = roundf(joy_sensitivity_horizontal) / joy_sensitivity_horizontal_max * 8.0f;
        OptionsMenu[option_empty2].sliderx = MAXWIDESCREENDELTA
            + OptionsDef.x - 1 + 8 + (int)(dot * 8.0f) + 2;
        OptionsMenu[option_empty2].width = 16 * 8 + 12;
        fade = M_GetMenuItemHighlightFade(&OptionsDef, mousesens);
        M_SetMenuItemHighlight(&OptionsDef, mousesens, fade);
        M_DrawSlider(OptionsDef.x - 1, OptionsDef.y + 16 * (mousesens + 1) + OFFSET + !hacx,
            9, 15, dot, 8.0f, 8, (fade > 0));
    }
    else
    {
        dot = roundf(m_sensitivity_horizontal) / m_sensitivity_horizontal_max * 8.0f;
        OptionsMenu[option_empty2].sliderx = MAXWIDESCREENDELTA
            + OptionsDef.x - 1 + 8 + (int)(dot * 8.0f) + 2;
        OptionsMenu[option_empty2].width = 16 * 8 + 12;
        fade = M_GetMenuItemHighlightFade(&OptionsDef, mousesens);
        M_SetMenuItemHighlight(&OptionsDef, mousesens, fade);
        M_DrawSlider(OptionsDef.x - 1, OptionsDef.y + 16 * (mousesens + 1) + OFFSET + !hacx,
            9, 15, dot, 8.0f, 8, (fade > 0));
    }

    V_SetMenuHighlightFade(100);
}

static void M_Options(int choice)
{
    if (!OptionsDef.change)
        OptionsDef.laston = (gamestate == GS_LEVEL || gamestate == GS_INTERMISSION ? endgame : msgs);

    M_SetupNextMenu(&OptionsDef);
}

//
// Toggle messages on/off
//
static void M_ChangeMessages(int choice)
{
    messages = !messages;
    C_StringCVAROutput(stringize(messages), (messages ? "on" : "off"));

    if (secretmessages != messages)
    {
        secretmessages = messages;
        C_StringCVAROutput(stringize(secretmessages), (secretmessages ? "on" : "off"));
    }

    if (!menuactive)
    {
        if (messages)
        {
            C_Output(s_MSGON);
            HU_SetPlayerMessage(s_MSGON, false, false);
        }
        else
        {
            C_Output(s_MSGOFF);
            HU_SetPlayerMessage(s_MSGOFF, false, false);
        }

        message_dontfuckwithme = true;
    }
    else
        C_Output(messages ? s_MSGON : s_MSGOFF);

    M_SaveCVARs();
}

//
// M_EndGame
//
static bool endinggame;
static bool endgamefromconsole;

static void M_EndGameResponse(int key)
{
    const bool  fromconsole = endgamefromconsole;

    endgamefromconsole = false;
    messagetoprint = false;

    if (consoleactive)
        SDL_StartTextInput();

    if (key != 'y')
    {
        if (fromconsole)
        {
            M_CloseMenu();
            C_ShowConsole(false);
            consoleheight = CONSOLEHEIGHT;
        }
        else if (functionkey == KEY_F7)
            M_CloseMenu();
        else
            M_SetupNextMenu(&OptionsDef);

        return;
    }

    if (menuactive)
        currentmenu->laston = itemon;

    S_StopMusic();
    C_HideConsoleFast();
    M_CloseMenu();
    viewactive = false;
    automapactive = false;
    maptime = 0;
    S_StartSound(NULL, sfx_swtchx);
    MainDef.laston = 0;
    st_palette = 0;
    endinggame = true;

    if (gamemission == pack_nerve || gamemission == pack_masterlevels)
        gamemission = doom2;

    if (!numconsolestrings || !M_StringCompare(console[numconsolestrings - 1].string, "endgame"))
        C_Input("endgame");

    C_AddConsoleDivider();
    D_StartTitle(1);
}

void M_EndGame(int choice)
{
    if (gamestate != GS_LEVEL && gamestate != GS_INTERMISSION)
        return;

    endgamefromconsole = consoleactive;

    if (endgamefromconsole)
    {
        C_HideConsoleFast();
        M_OpenMainMenu();
    }

    M_StringCopy(quitmessage, s_ENDGAME, sizeof(quitmessage));

    if (M_StringEndsWith(quitmessage, s_PRESSYN))
    {
        int len = (int)(strlen(quitmessage) - strlen(s_PRESSYN));

        quitmessage[len] = '\0';

        while (len > 0 && (quitmessage[len - 1] == ' ' || quitmessage[len - 1] == '\n'))
            quitmessage[--len] = '\0';
    }

    M_StartButtonMessage(quitmessage, &M_EndGameResponse, false);

    if (!M_StringEndsWith(s_ENDGAME, s_PRESSYN))
    {
        SDL_StopTextInput();
        S_StartSound(NULL, sfx_swtchn);
    }
}

static void M_Console(int choice)
{
    consoleoverlaymenu = true;
    consolefullscreen = true;
    dontrestoremousepointeronshow = true;
    C_ShowConsole(true);
    consoleignoreleftbutton = (menuitemactivatedwithmouse && !menuitemactivatedonrelease);
    D_FadeScreen(false);
    S_StartSound(NULL, sfx_pistol);
}

//
// M_QuitDOOM
//
static const int quitsounds[8] =
{
    sfx_pldeth,
    sfx_dmpain,
    sfx_popain,
    sfx_slop,
    sfx_telept,
    sfx_posit1,
    sfx_posit3,
    sfx_sgtatk
};

static const int quitsounds2[8] =
{
    sfx_vilact,
    sfx_getpow,
    sfx_boscub,
    sfx_slop,
    sfx_skeswg,
    sfx_kntdth,
    sfx_bspact,
    sfx_sgtatk
};

void M_QuitResponse(int key)
{
    if (key != 'y')
    {
        messagetoprint = false;
        quitting = false;

        if (waspaused)
        {
            waspaused = false;
            paused = true;
        }

        if (functionkey == KEY_F10)
            M_CloseMenu();
        else
            M_SetupNextMenu(&MainDef);

        return;
    }

    S_StopSounds();

    if (!nosfx && sfxvolume > 0)
    {
        if (gamemode == commercial)
            S_StartSound(NULL, quitsounds2[M_Random() & 7]);
        else
            S_StartSound(NULL, quitsounds[M_Random() & 7]);
    }

    if (quitting)
    {
        messagetoprint = true;
        messagestring = (usingmouse ? quitmessage : quitmessagestring);
        messagebuttonsactive = usingmouse;
        quitmessagebuttons = usingmouse;
        quitmessagebuttonhover = 0;
    }

    I_Quit(true);
}

void M_QuitDOOM(int choice)
{
    quitting = true;

    if (deh_strlookup[p_QUITMSG].assigned == 2)
        M_StringCopy(quitmessage, s_QUITMSG, sizeof(quitmessage));
    else
    {
        static int  msg = -1;

        msg = M_RandomIntNoRepeat(0, NUM_QUITMESSAGES - 1, msg);

        if (devparm)
            M_StringCopy(quitmessage, *devendmsg[msg], sizeof(quitmessage));
        else if (gamemission == doom)
            M_snprintf(quitmessage, sizeof(quitmessage), *endmsg[msg], WINDOWS);
        else
            M_snprintf(quitmessage, sizeof(quitmessage), *endmsg[NUM_QUITMESSAGES + msg], WINDOWS);
    }

    M_StartButtonMessage(quitmessage, &M_QuitResponse, true);
}

static void M_SliderSound(void)
{
    static uint64_t wait;

    if (wait < I_GetTime())
    {
        wait = I_GetTime() + 7;
        S_StartSound(NULL, sfx_stnmov);
    }
}

static void M_ChangeSensitivity(int choice)
{
    if (usingcontroller && (!M_MSENS || DBIGFONT))
    {
        if (!choice)
        {
            if (joy_sensitivity_horizontal > joy_sensitivity_horizontal_min)
            {
                if ((int)(joy_sensitivity_horizontal = roundf(joy_sensitivity_horizontal)) & 1)
                    joy_sensitivity_horizontal++;

                joy_sensitivity_horizontal -= 2.0f;
                I_SetControllerHorizontalSensitivity();
                C_IntegerCVAROutputNoRepeat(stringize(joy_sensitivity_horizontal),
                    (int)joy_sensitivity_horizontal);
                M_SliderSound();
                M_SaveCVARs();
            }
        }
        else
        {
            if (joy_sensitivity_horizontal < joy_sensitivity_horizontal_max)
            {
                if ((int)(joy_sensitivity_horizontal = roundf(joy_sensitivity_horizontal)) & 1)
                    joy_sensitivity_horizontal--;

                joy_sensitivity_horizontal += 2.0f;
                I_SetControllerHorizontalSensitivity();
                C_IntegerCVAROutputNoRepeat(stringize(joy_sensitivity_horizontal),
                    (int)joy_sensitivity_horizontal);
                M_SliderSound();
                M_SaveCVARs();
            }
        }
    }
    else
    {
        if (!choice)
        {
            if (m_sensitivity_horizontal > m_sensitivity_horizontal_min)
            {
                if ((int)(m_sensitivity_horizontal = roundf(m_sensitivity_horizontal)) & 1)
                    m_sensitivity_horizontal++;

                m_sensitivity_horizontal -= 2.0f;
                C_IntegerCVAROutputNoRepeat(stringize(m_sensitivity_horizontal), (int)m_sensitivity_horizontal);
                M_SliderSound();
                M_SaveCVARs();
            }
        }
        else
        {
            if (m_sensitivity_horizontal < m_sensitivity_horizontal_max)
            {
                if ((int)(m_sensitivity_horizontal = roundf(m_sensitivity_horizontal)) & 1)
                    m_sensitivity_horizontal--;

                m_sensitivity_horizontal += 2.0f;
                C_IntegerCVAROutputNoRepeat(stringize(m_sensitivity_horizontal), (int)m_sensitivity_horizontal);
                M_SliderSound();
                M_SaveCVARs();
            }
        }
    }
}

static void M_ChangeDetail(int choice)
{
    r_detail = !r_detail;
    C_StringCVAROutput(stringize(r_detail), (r_detail == r_detail_low ? "low" : "high"));

    if (!menuactive)
    {
        if (r_detail == r_detail_low)
        {
            C_Output(s_DETAILLO);
            HU_SetPlayerMessage(s_DETAILLO, false, false);
        }
        else
        {
            C_Output(s_DETAILHI);
            HU_SetPlayerMessage(s_DETAILHI, false, false);
        }

        message_dontfuckwithme = true;
    }
    else
        C_Output(r_detail == r_detail_low ? s_DETAILLO : s_DETAILHI);

    M_SaveCVARs();
    STLib_Init();
    R_InitColumnFunctions();
    AM_InitPixelSize();
}

static bool M_HandleScreenSizeControl(int choice)
{
    if (automapactive)
        return false;

    if (consoleactive || paused || splashscreen || fadecount || animatingpillarboxes)
        return true;

    if (viewactive && !menuactive)
        M_SizeDisplay(choice);
    else if (!choice && vid_widescreen)
    {
        I_StartPillarboxAnimation(true);
        S_StartSound(NULL, sfx_stnmov);

        if (r_screensize == r_screensize_max)
        {
            r_screensize = r_screensize_default;
            C_IntegerCVAROutput(stringize(r_screensize), r_screensize);

            if (r_hud)
            {
                r_hud = false;
                C_StringCVAROutput(stringize(r_hud), "off");
            }

            if (gamestate != GS_LEVEL || !menuactive)
                R_SetViewSize(r_screensize);
        }

        pagetic = PAGETICS;
    }
    else if (choice && !vid_widescreen && !nowidescreen)
    {
        I_StartPillarboxAnimation(false);
        S_StartSound(NULL, sfx_stnmov);

        if (r_screensize < r_screensize_default)
        {
            r_screensize = r_screensize_default;
            C_IntegerCVAROutput(stringize(r_screensize), r_screensize);

            if (gamestate != GS_LEVEL || !menuactive)
                R_SetViewSize(r_screensize);
        }

        pagetic = PAGETICS;
    }

    return false;
}

static void M_SizeDisplay(int choice)
{
    if (keepwidescreenduringanim)
        return;

    if (!choice)
    {
        if (r_screensize == r_screensize_max && !r_hud)
        {
            r_hud = true;
            C_StringCVAROutput(stringize(r_hud), "on");
            S_StartSound(NULL, sfx_stnmov);
            M_SaveCVARs();
        }
        else if (r_screensize == r_screensize_max - 1 && vid_widescreen)
        {
            I_StartPillarboxAnimation(true);
            S_StartSound(NULL, sfx_stnmov);
        }
        else if (r_screensize > r_screensize_min)
        {
            const int   oldscreensize = r_screensize;

            C_IntegerCVAROutputNoRepeat(stringize(r_screensize), --r_screensize);
            ST_SetScreenSize(oldscreensize, r_screensize, (!(menuactive && viewactive)
                && oldscreensize == r_screensize_max && r_screensize == r_screensize_max - 1),
                (menuactive && viewactive));

            if (!(menuactive && viewactive))
                R_SetViewSize(r_screensize);

            AM_SetAutomapSize(automapactive ? r_screensize_max : r_screensize);
            I_RestartGraphics(false);

            if (r_screensize == r_screensize_max - 1)
            {
                r_hud = false;
                C_StringCVAROutput(stringize(r_hud), "off");
            }

            S_StartSound(NULL, sfx_stnmov);
            M_SaveCVARs();
        }
        else
            return;
    }
    else
    {
        if (r_screensize == r_screensize_max && r_hud)
        {
            r_hud = false;
            C_StringCVAROutput(stringize(r_hud), "off");
            message_counter = MIN(message_counter, 4);
            S_StartSound(NULL, sfx_stnmov);
            M_SaveCVARs();
        }
        else if (r_screensize == r_screensize_max - 1 && !vid_widescreen && !nowidescreen)
        {
            I_StartPillarboxAnimation(false);
            S_StartSound(NULL, sfx_stnmov);
        }
        else if (r_screensize < r_screensize_max)
        {
            const int   oldscreensize = r_screensize;

            C_IntegerCVAROutputNoRepeat(stringize(r_screensize), ++r_screensize);
            ST_SetScreenSize(oldscreensize, r_screensize, (!(menuactive && viewactive)
                && oldscreensize == r_screensize_max - 1 && r_screensize == r_screensize_max),
                (menuactive && viewactive));

            if (!(menuactive && viewactive))
                R_SetViewSize(r_screensize);

            AM_SetAutomapSize(automapactive ? r_screensize_max : r_screensize);
            I_RestartGraphics(false);

            if (r_screensize == r_screensize_max)
            {
                r_hud = true;
                C_StringCVAROutput(stringize(r_hud), "on");
            }

            S_StartSound(NULL, sfx_stnmov);
            M_SaveCVARs();
        }
        else
            return;
    }

    M_SaveCVARs();

    menublurtic = -1;

    if (r_playerweapon)
        skippsprinterp = 1;
}

//
// Menu Functions
//
static void M_DrawSlider(int x, int y, int width, int shadowwidth, float dot, float factor, int offset,
    bool highlight)
{
    int xx = x;

    V_SetMenuSliderHighlight(true);

    if (chex || hacx)
    {
        xx--;
        y -= 2;
    }

    M_DrawPatchWithShadow(xx, y, W_CacheLumpName("M_THERML"), highlight);
    xx += 8;

    for (int i = 0; i < width; i++)
    {
        V_DrawMenuPatch(xx, y, W_CacheLumpName("M_THERMM"), highlight, shadowwidth);
        xx += 8;
    }

    M_DrawPatchWithShadow(xx, y, W_CacheLumpName("M_THERMR"), highlight);
    V_DrawMenuPatch(x + offset + (int)(dot * factor), y, W_CacheLumpName("M_THERMO"), highlight, 0);

    V_SetMenuSliderHighlight(false);
}

void M_StartMessage(char *string, void (*routine)(int), bool input)
{
    if (automapactive)
    {
        AM_Stop();
        reopenautomap = true;
    }

    messagelastmenuactive = menuactive;
    messagetoprint = true;
    messagestring = string;
    messageroutine = routine;
    messageneedsinput = input;
    messagebuttonsactive = false;
    quitmessagebuttons = false;
    quitmessagebuttonhover = -1;
    pressedmessagebutton = -1;
    M_ResetMessageButtonHighlightFade();
    memset(&messagebuttonpressfade, 0, sizeof(messagebuttonpressfade));
    quitmessagebuttoncount = 0;
    messagebuttonswaitforrelease = false;

    I_SetPalette(PLAYPAL);
    I_UpdateBlitFunc(false);

    if (menuactive && smoothtransitions && !togglingvanilla)
    {
        fadecount = 0;
        menuitemfadecount = 0;
        M_StartMenuElementFade();
    }
    else
        D_FadeScreen(false);
}

void M_StartButtonMessage(char *string, void (*routine)(int), bool usedosprompt)
{
    M_StringCopy(quitmessage, string, sizeof(quitmessage));
    messagebuttonsusedosprompt = usedosprompt;

    quitmessagebuttoncount = 2;

    if (usingmouse)
        M_StringCopy(quitmessagestring, quitmessage, sizeof(quitmessagestring));
    else
        M_BuildMessageButtonPrompt();

    M_StartMessage(quitmessagestring, routine, true);
    messagestring = (usingmouse ? quitmessage : quitmessagestring);
    quitmessagebuttoncount = 2;
    quitmessagebuttontext[0] = "YES";
    quitmessagebuttontext[1] = "NO";
    quitmessagebuttonkey[0] = 'y';
    quitmessagebuttonkey[1] = 'n';
    messagebuttonsactive = true;
    quitmessagebuttons = usingmouse;
    quitmessagebuttonhover = -1;
}

static void M_StartOKButtonMessage(char *string, bool usemousebuttons)
{
    M_StringCopy(quitmessage, string, sizeof(quitmessage));
    messagebuttonsusedosprompt = false;
    quitmessagebuttoncount = 1;

    if (M_StringEndsWith(quitmessage, s_PRESSKEY))
    {
        int len = (int)(strlen(quitmessage) - strlen(s_PRESSKEY));

        quitmessage[len] = '\0';

        while (len > 0 && (quitmessage[len - 1] == ' ' || quitmessage[len - 1] == '\n'))
            quitmessage[--len] = '\0';
    }

    M_snprintf(quitmessagestring, sizeof(quitmessagestring), "%s\n\n%s", quitmessage, s_PRESSKEY);

    M_StartMessage(quitmessagestring, NULL, true);
    quitmessagebuttoncount = 1;
    quitmessagebuttontext[0] = "OK";
    quitmessagebuttonkey[0] = KEY_ENTER;
    messagebuttonsactive = true;
    quitmessagebuttons = usemousebuttons;
    messagebuttonswaitforrelease = (usemousebuttons && !menuitemactivatedonrelease);
    quitmessagebuttonhover = -1;

    if (usemousebuttons)
    {
        messagestring = quitmessage;
        keydown = 0;
    }
}

//
// Find character width
//
int M_CharacterWidth(unsigned char ch, unsigned char prevletter)
{
    const int   c = toupper(ch) - HU_FONTSTART;

    if (c < 0 || c >= HU_FONTSIZE)
        return (prevletter == '.' || prevletter == '!' || prevletter == '?' ? 5 : 3);
    else
        return (STCFNxxx ? LITTLESHORT(hu_font[c]->width) : (int)strlen(smallcharset[c]) / 10 - 1);
}

//
// Find string width
//
int M_StringWidth(const char *string)
{
    const int   len = (int)strlen(string);
    int         width;

    if (!len)
        return 0;

    width = M_CharacterWidth(string[0], '\0');

    for (int i = 1; i < len; i++)
    {
        width += M_CharacterWidth(string[i], string[i - 1]);

        for (int k = 0; kern[k].char1; k++)
            if (string[i - 1] == kern[k].char1 && string[i] == kern[k].char2)
            {
                width += kern[k].adjust;
                break;
            }
    }

    return width;
}

static int M_QuitMessageButtonHeight(void)
{
    return (LITTLESHORT(hu_font[0]->height) + 7);
}

static int M_StringHeight(const char *string)
{
    const int   len = (int)strlen(string);
    int         height = 0;
    int         start = 0;

    while (string[start] != '\0')
    {
        bool    foundnewline = false;

        for (int i = 0; i < len - start; i++)
            if (string[start + i] == '\n')
            {
                height += (i ? LITTLESHORT(hu_font[0]->height) + 2 : 3);
                start += i + 1;
                foundnewline = true;
                break;
            }

        if (!foundnewline)
        {
            height += ((int)strlen(string + start) ? LITTLESHORT(hu_font[0]->height) + 2 : 3);
            break;
        }
    }

    return MAX(height - 2, 0);
}

static int M_MessageTopY(void)
{
    int height = M_StringHeight(messagestring);

    if (quitmessagebuttons)
        height += LITTLESHORT(hu_font[0]->height) + 5;

    return ((VANILLAHEIGHT - height) / 2);
}

static void M_BuildMessageButtonPrompt(void)
{
    static char line2[160];

    if (quitmessagebuttoncount == 1)
        M_StringCopy(line2, s_PRESSKEY, sizeof(line2));
    else if (messagebuttonsusedosprompt)
    {
        if (usingcontroller)
            M_snprintf(line2, sizeof(line2), s_DOSA, selectbutton, DESKTOP);
        else
            M_snprintf(line2, sizeof(line2), s_DOSY, DESKTOP);
    }
    else
        M_snprintf(line2, sizeof(line2), (usingcontroller ? s_PRESSA : s_PRESSYN), selectbutton);

    M_snprintf(quitmessagestring, sizeof(quitmessagestring), "%s\n\n%s", quitmessage, line2);
}

static void M_UpdateQuitMessageButtons(void)
{
    const int         padding = 6;
    const int         gap = 12;
    int               totalwidth = 0;
    int               x;

    for (int i = 0; i < quitmessagebuttoncount; i++)
    {
        quitmessagebuttonwidth[i] = M_StringWidth(quitmessagebuttontext[i]) + padding * 2;
        totalwidth += quitmessagebuttonwidth[i];
    }

    if (quitmessagebuttoncount > 1)
        totalwidth += gap * (quitmessagebuttoncount - 1);

    quitmessagebuttony = M_MessageTopY() + M_StringHeight(quitmessage) + 1;
    x = (VANILLAWIDTH - totalwidth) / 2;

    for (int i = 0; i < quitmessagebuttoncount; i++)
    {
        quitmessagebuttonx[i] = x;
        x += quitmessagebuttonwidth[i] + gap;
    }
}

static int M_QuitMessageButtonAt(int x, int y)
{
    M_UpdateQuitMessageButtons();

    if (y >= quitmessagebuttony && y < quitmessagebuttony + M_QuitMessageButtonHeight())
    {
        for (int i = 0; i < quitmessagebuttoncount; i++)
            if (x >= quitmessagebuttonx[i] + MAXWIDESCREENDELTA
                && x < quitmessagebuttonx[i] + MAXWIDESCREENDELTA + quitmessagebuttonwidth[i])
                return i;
    }

    return -1;
}

void M_UpdateQuitMessageHover(void)
{
    const int   oldhover = quitmessagebuttonhover;

    if (!quitmessagebuttons || !usingmouse || !m_pointer)
        return;

    quitmessagebuttonhover = M_QuitMessageButtonAt(I_GetMenuMouseX(), I_GetMenuMouseY());
    M_StartMessageButtonHighlightFade(oldhover);
    M_TickMessageButtonHighlightFade();
}

static int M_DrawMessage(int y)
{
    char    string[255];
    int     start = 0;

    while (messagestring[start] != '\0')
    {
        const int   len = (int)strlen(messagestring + start);
        bool        foundnewline = false;

        for (int i = 0; i < len; i++)
            if (messagestring[start + i] == '\n')
            {
                M_StringCopy(string, messagestring + start, sizeof(string));

                if (i < sizeof(string))
                    string[i] = '\0';

                foundnewline = true;
                start += i + 1;
                break;
            }

        if (!foundnewline)
        {
            M_StringCopy(string, messagestring + start, sizeof(string));
            start += (int)strlen(string);
        }

        if (*string)
        {
            M_WriteText((VANILLAWIDTH - M_StringWidth(string)) / 2, y, string, false, true, '\0');
            y += LITTLESHORT(hu_font[0]->height) + 2;
        }
        else
            y += 3;
    }

    return y;
}

static void M_DrawQuitMessageButtons(void)
{
    M_UpdateQuitMessageButtons();

    for (int i = 0; i < quitmessagebuttoncount; i++)
    {
        const int   fade = M_GetMessageButtonHighlightFade(i);

        V_SetMenuHighlightFade(fade);

        if (messagebuttonpressfade.item == i)
            V_SetMenuPressFade(messagebuttonpressfade.amount * 100 / MENUPRESSFADETIME);

        M_WriteText(quitmessagebuttonx[i] + 6, quitmessagebuttony + 4,
            quitmessagebuttontext[i], (fade > 0), true, '\0');
    }

    V_SetMenuHighlightFade(100);
}

//
// Write a char
//
static void M_DrawSmallGlyph(int x, int y, int i, bool highlight, bool shadow, bool glyphshadow)
{
    const int   width = (int)strlen(smallcharset[i]) / 10;

    for (int y1 = 0; y1 < 10; y1++)
        for (int x1 = 0; x1 < width; x1++)
        {
            const byte  color = (byte)smallcharset[i][y1 * width + x1];

            if (glyphshadow && color && color != 32 && color != PINK1)
                V_DrawPixel(x + x1 + 1, y + y1 + 1, PINK1, false, shadow);

            V_DrawPixel(x + x1, y + y1, color, highlight, shadow && !glyphshadow);
        }
}

void M_DrawSmallChar(int x, int y, int i, bool highlight, bool shadow)
{
    M_DrawSmallGlyph(x, y, i, highlight, shadow, false);
}

//
// Write a string
//
static void M_WriteSmallText(int x, int y, const char *string, bool highlight, bool shadow,
    unsigned char prevletter, bool glyphshadow)
{
    int     width;
    char    letter;
    int     cx = x;
    int     cy = y;

    while (true)
    {
        int c = (unsigned char)*string++;

        if (!c)
            break;

        if (c == '\n')
        {
            cx = x;
            cy += 12;
            prevletter = '\0';
            continue;
        }

        letter = toupper(c);
        c = letter - HU_FONTSTART;

        if (c < 0 || c >= HU_FONTSIZE)
        {
            cx += (prevletter == '.' || prevletter == '!' || prevletter == '?' ? 5 : 3);
            prevletter = letter;
            continue;
        }

        if (STCFNxxx)
        {
            width = LITTLESHORT(hu_font[c]->width);

            if (cx + width > VANILLAWIDTH)
                break;

            if (shadow)
                M_DrawPatchWithShadow(cx, cy, hu_font[c], highlight);
            else
                V_DrawPatch(cx, cy, 0, hu_font[c]);
        }
        else
        {
            if (prevletter == '\0' || prevletter == ' ')
            {
                if (letter == '"')
                    c = 64;
                else if (letter == '\'')
                    c = 65;
            }

            for (int k = 0; kern[k].char1; k++)
                if (prevletter == kern[k].char1 && letter == kern[k].char2)
                {
                    cx += kern[k].adjust;
                    break;
                }

            width = (int)strlen(smallcharset[c]) / 10 - 1;

            if (cx + width > VANILLAWIDTH)
                break;

            M_DrawSmallGlyph(cx, cy - 1, c, highlight, shadow, glyphshadow);
        }

        prevletter = letter;
        cx += width;
    }
}

static void M_WriteText(int x, int y, const char *string, bool highlight, bool shadow,
    unsigned char prevletter)
{
    M_WriteSmallText(x, y, string, highlight, shadow, prevletter, false);
}

void M_DrawCenteredSmallString(int y, const char *string)
{
    M_WriteSmallText((VANILLAWIDTH - M_StringWidth(string)) / 2 + 1, y, string, false, true, '\0', true);
}

static void M_ShowHelp(int choice)
{
    functionkey = KEY_F1;
    helpscreen = true;
    M_OpenMainMenu();
    currentmenu = &HelpDef;
    itemon = 0;
    S_StartSound(NULL, sfx_swtchn);

    if (gamestate == GS_LEVEL)
        R_SetViewSize(r_screensize_max);
}

void M_ShowPalette(void)
{
    functionkey = KEY_F1;
    helpscreen = true;
    palettescreen = true;
    C_HideConsoleFast();
    D_FadeScreen(false);
    M_OpenMainMenu();
    currentmenu = &PaletteDef;
    itemon = 0;
    S_StartSound(NULL, sfx_swtchn);

    if (gamestate == GS_LEVEL)
        R_SetViewSize(r_screensize_max);
}

static void M_ChangeGamma(bool shift)
{
    static uint64_t gammawait;

    if (gammawait < I_GetTime())
    {
        if (shift)
        {
            if (--gammaindex < 0)
                gammaindex = GAMMALEVELS - 1;
        }
        else
        {
            if (++gammaindex > GAMMALEVELS - 1)
                gammaindex = 0;
        }

        r_gamma = gammalevels[gammaindex];
        I_UpdateColors();

        {
            char    buffer[16];

            C_StringCVAROutput(stringize(r_gamma), I_FormatGamma(r_gamma, buffer, sizeof(buffer)));
        }

        gammawait = I_GetTime() + 4;
        S_StartSound(NULL, sfx_stnmov);
    }

    if (r_gamma == 1.0f)
    {
        C_Output(s_GAMMAOFF);
        HU_SetPlayerMessage(s_GAMMAOFF, false, false);
    }
    else
    {
        static char buffer[128];
        const char  *specifier = strstr(s_GAMMALVL, "%.2f");

        if (specifier)
        {
            char    value[16];

            M_snprintf(buffer, sizeof(buffer), "%.*s%s%s", (int)(specifier - s_GAMMALVL), s_GAMMALVL,
                I_FormatGamma(r_gamma, value, sizeof(value)), specifier + 4);
        }
        else
            M_snprintf(buffer, sizeof(buffer), s_GAMMALVL, r_gamma);

        C_Output(buffer);
        HU_SetPlayerMessage(buffer, false, false);
    }

    message_dontfuckwithme = true;
    I_SetPalette(&PLAYPAL[st_palette * 768]);
    M_SaveCVARs();
}

//
// M_Responder
//
uint64_t    controllerwait = 0;
uint64_t    mousewait = 0;
bool        controllerpress = false;

static bool M_IsAutomapMousePanning(void)
{
    return (gamestate == GS_LEVEL && automapactive && !am_followmode && am_mousepanning && m_pointer
        && !mapwindow && !menuactive);
}

static bool M_CanOpenConsoleWithMouseDrag(void)
{
    return (smoothtransitions && m_pointer && usingmouse && !usingcontroller && !consoleheight
        && !messagetoprint && (gamestate != GS_LEVEL || menuactive || M_IsAutomapMousePanning()));
}

void M_UpdateOpenConsoleEdge(int y)
{
    openconsoleedgewait = (smoothtransitions && m_pointer && usingmouse && !usingcontroller
        && !messagetoprint && (gamestate != GS_LEVEL || menuactive || M_IsAutomapMousePanning()) ? y : -1);
}

static bool M_CanDrawOpenConsoleEdge(void)
{
    return (M_CanOpenConsoleWithMouseDrag() && openconsoleedgewait >= 0
        && openconsoleedgewait <= CONSOLEEDGEHOTSPOTHEIGHT);
}

void M_ShowConsoleEdgeOnClose(const int y)
{
    M_UpdateOpenConsoleEdge(y);
    showconsoleedgeonclose = true;
}

bool M_IsConsoleEdgeShown(void)
{
    return (M_CanDrawOpenConsoleEdge() || openconsoleedgey > -CONSOLEEDGEHEIGHT);
}

static void M_OpenConsole(bool nomouserestore)
{
    consoleoverlaymenu = (menuactive || messagetoprint);

    if (nomouserestore)
        dontrestoremousepointeronshow = true;

    C_ShowConsole(false);
}

void M_CancelMenuInputPress(bool controlleronly)
{
    if (!controlleronly || sliderinput == ev_controller)
        pressedslider = NULL;

    if (!pressinput || (controlleronly && pressinput != ev_controller))
        return;

    pressinput = 0;
    pressedmenu = NULL;
    pressedmessagebutton = -1;

    if (pressmessage && messagetoprint && quitmessagebuttons && !usingmouse)
    {
        M_BuildMessageButtonPrompt();
        messagestring = quitmessagestring;
        quitmessagebuttons = false;
    }
}

static bool M_SliderControllerHeld(void)
{
    return (slidercontrol == KEY_LEFTARROW ? (controllerbuttons & CONTROLLER_DPAD_LEFT)
        || controllerthumbLX < -CONTROLLER_THUMB_THRESHOLD || controllerthumbRX < -CONTROLLER_THUMB_THRESHOLD :
        (controllerbuttons & CONTROLLER_DPAD_RIGHT) || controllerthumbLX > CONTROLLER_THUMB_THRESHOLD
        || controllerthumbRX > CONTROLLER_THUMB_THRESHOLD);
}

static float M_ScreenSizeSliderDot(void)
{
    return (float)(r_screensize + (r_screensize < r_screensize_max - 1 ? 0 :
        (r_screensize == r_screensize_max - 1 ? I_GetWidescreenTarget() : 1 + !r_hud)));
}

static void M_DragSlider(int x)
{
    if (draggedslidermenu == &SoundDef)
    {
        const int   left = MAXWIDESCREENDELTA + SoundDef.x + 10;
        const int   volume = BETWEEN(0, (x - left + 2) / 4, 31);

        if (draggedslideritem == sfx_vol)
        {
            if (nosfx || volume == sfxvolume)
                return;

            sfxvolume = volume;
            S_SetSfxVolume(sfxvolume * (MIX_MAX_VOLUME - 1) / 31);
            s_sfxvolume = sfxvolume * 100 / 31;
            C_PercentCVAROutput(stringize(s_sfxvolume), s_sfxvolume);
        }
        else
        {
            if (nomusic || volume == musicvolume)
                return;

            musicvolume = volume;
            S_LowerMusicVolume();
            s_musicvolume = musicvolume * 100 / 31;
            C_PercentCVAROutput(stringize(s_musicvolume), s_musicvolume);
        }

        M_SliderSound();
        draggedsliderchanged = true;
    }
    else
    {
        const int   left = MAXWIDESCREENDELTA + OptionsDef.x + 12;

        if (draggedslideritem == scrnsize)
        {
            while (true)
            {
                const float dot = M_ScreenSizeSliderDot();
                const int   distance = x - (left + (int)(dot * 6.54f));

                if (ABS(distance) <= 3)
                    break;

                M_SizeDisplay(distance > 0);

                if (M_ScreenSizeSliderDot() == dot)
                    break;
            }
        }
        else
        {
            const float sensitivity = (float)BETWEEN((int)m_sensitivity_horizontal_min,
                            (int)roundf((x - left) * m_sensitivity_horizontal_max / 128.0f) * 2,
                            (int)m_sensitivity_horizontal_max);

            if (sensitivity == m_sensitivity_horizontal)
                return;

            m_sensitivity_horizontal = sensitivity;
            C_IntegerCVAROutputNoRepeat(stringize(m_sensitivity_horizontal), (int)m_sensitivity_horizontal);
            M_SliderSound();
            draggedsliderchanged = true;
        }
    }
}

static void M_EndSliderDrag(void)
{
    if (draggedsliderchanged)
        M_SaveCVARs();

    draggedslidermenu = NULL;
    draggedsliderchanged = false;
}

static void M_UpdateSliderDrag(bool buttonheld, int x)
{
    if (!draggedslidermenu)
        return;

    if (!buttonheld || !windowfocused || !menuactive || currentmenu != draggedslidermenu
        || messagetoprint || consoleactive)
        M_EndSliderDrag();
    else
        M_DragSlider(x);
}

static void M_DeferMenuItemActivation(const event_t *ev, const int key, const bool withmouse)
{
    pendingactivation = true;
    pendingactivationdrawn = false;
    pendingactivationwithmouse = withmouse;
    pendingactivationmessage = messagetoprint;
    pendingactivationevent = *ev;
    pendingactivationkey = key;
    pendingactivationmenu = currentmenu;
    pendingactivationitem = itemon;
    pendingactivationtic = I_GetTime() + 1;
}

static bool M_HandleInput(event_t *ev)
{
    int             key = -1;
    bool            newmenupress = false;
    static bool     discardmenupress;
    static uint64_t keywait;

    menuitemactivatedonrelease = false;

    if (pendingactivationfiring)
    {
        menuitemactivatedonrelease = true;
        menuitemactivatedwithmouse = pendingactivationwithmouse;
        key = pendingactivationkey;
        goto handlekey;
    }

    if (pendingactivation)
        return true;

    if (pressedslider)
    {
        const bool  released = ((sliderinput == ev_mouse && ev->type == ev_mouse && !(ev->data1 & MOUSE_LEFTBUTTON))
                        || (sliderinput == ev_keydown && ev->type == ev_keyup && ev->data1 == slidercontrol)
                        || (sliderinput == ev_controller && ev->type == ev_controller && !M_SliderControllerHeld()));

        if (!menuhighlight || vanilla || !windowfocused || !menuactive || messagetoprint || consoleactive
            || currentmenu != pressedslider || released
            || (sliderinput == ev_keydown && ev->type == ev_keydown && ev->data1 != slidercontrol)
            || (sliderinput != ev_mouse && ev->type == ev_mousewheel)
            || (sliderinput != ev_mouse && !M_IsHighlightedMenuItem(currentmenu, itemon, pressedslideritem)))
            pressedslider = NULL;
    }

    if (pressinput)
    {
        const bool  released = (pressinput == ev_keydown ? ev->type == ev_keyup && ev->data1 == presscontrol :
                        ev->type == ev_controller && !(controllerbuttons & presscontrol));

        if (!menuhighlight || vanilla || !windowfocused || consoleactive || (consoleoverlaymenu && consoleheight)
            || (pressmessage ? !messagetoprint || !quitmessagebuttons || pressedmessagebutton == -1 :
                !menuactive || messagetoprint || pressedmenu != currentmenu || pressedmenuitem != itemon))
            presscancelled = true;

        if (presscancelled)
        {
            pressedmenu = NULL;
            pressedmessagebutton = -1;

            if (pressmessage && messagetoprint && quitmessagebuttons && !usingmouse)
            {
                M_BuildMessageButtonPrompt();
                messagestring = quitmessagestring;
                quitmessagebuttons = false;
            }
        }

        if (released)
        {
            pressinput = 0;

            if (presscancelled)
                return true;

            pressedmenu = NULL;
            pressedmessagebutton = -1;
            M_DeferMenuItemActivation(ev, presskey, menuitemactivatedwithmouse);
            return true;
        }

        if ((pressinput == ev_keydown && ev->type == ev_keydown && ev->data1 == presscontrol)
            || (pressinput == ev_controller && ev->type == ev_controller) || ev->type == ev_mouse)
            return true;

        if (ev->type == ev_keydown || ev->type == ev_mousewheel)
        {
            presscancelled = true;
            pressedmenu = NULL;
            pressedmessagebutton = -1;

            if (pressmessage && messagetoprint && quitmessagebuttons && !usingmouse)
            {
                M_BuildMessageButtonPrompt();
                messagestring = quitmessagestring;
                quitmessagebuttons = false;
            }
        }
    }

    if ((!menuhighlight || vanilla) && (pressedmenu || pressedmessagebutton != -1))
    {
        discardmenupress = true;
        pressedmenu = NULL;
        pressedmessagebutton = -1;
    }

    if (ev->type == ev_keydown || ev->type == ev_controller || ev->type == ev_mousewheel)
    {
        pressedmenu = NULL;
        pressedmessagebutton = -1;
    }

    if (ev->type == ev_keyup && ev->data1 == KEY_ESCAPE)
        menucloseheld = false;

    if (idclevtics)
        return false;

    if (consoleoverlaymenu && consoleheight && (consoledirection || consoleactive) && !draggingconsole)
        return false;

    if (ev->type != ev_mouse)
        menuitemactivatedwithmouse = false;

    if (ev->type == ev_controller)
    {
        if ((menuactive || (menuhighlight && !vanilla && messagetoprint && messagebuttonsactive)) && controllerwait < I_GetTime())
        {
            if (controllerbuttons & controllerscreenshot)
            {
                controllerwait = I_GetTime() + 2;
                usingcontroller = true;
                V_ScreenShot();
                V_ScreenShotSound();
                V_FlashScreen();
                return false;
            }

            if (controllerbuttons & controllersizedown)
            {
                controllerwait = I_GetTime() + 2;
                usingcontroller = true;
                return M_HandleScreenSizeControl(0);
            }

            if (controllerbuttons & controllersizeup)
            {
                controllerwait = I_GetTime() + 2;
                usingcontroller = true;
                return M_HandleScreenSizeControl(1);
            }

            // activate menu item
            if ((controllerbuttons & CONTROLLER_A)
                || (controllerbuttons & CONTROLLER_RIGHT_TRIGGER))
            {
                key = (messagetoprint && messageneedsinput ? 'y' : KEY_ENTER);
                controllerwait = I_GetTime()
                    + (uint64_t)2 * !(currentmenu == &OptionsDef && itemon == mousesens);
                usingcontroller = true;
            }

            // previous/exit menu
            else if (controllerbuttons & CONTROLLER_B)
            {
                key = (messagetoprint && messageneedsinput ? 'n' : KEY_BACKSPACE);
                controllerwait = I_GetTime() + 2;
                controllerpress = true;
                usingcontroller = true;
            }

            // exit menu
            else if ((controllerbuttons & controllermenu) && keyboardmenu)
            {
                key = keyboardmenu;
                currentmenu = &MainDef;
                itemon = MainDef.laston;
                controllerwait = I_GetTime() + 2;
                usingcontroller = true;
            }

            else if (!messagetoprint)
            {
                // select previous menu item
                if (controllerthumbLY < -CONTROLLER_THUMB_THRESHOLD
                    || controllerthumbRY < -CONTROLLER_THUMB_THRESHOLD
                    || (controllerbuttons & CONTROLLER_DPAD_UP))
                {
                    key = KEY_UPARROW;
                    keywait = 0;
                    controllerwait = I_GetTime() + 6;
                    usingcontroller = true;
                }

                // select next menu item
                else if (controllerthumbLY > CONTROLLER_THUMB_THRESHOLD
                    || controllerthumbRY > CONTROLLER_THUMB_THRESHOLD
                    || (controllerbuttons & CONTROLLER_DPAD_DOWN))
                {
                    key = KEY_DOWNARROW;
                    keywait = 0;
                    controllerwait = I_GetTime() + 6;
                    usingcontroller = true;
                }

                // decrease slider
                else if ((controllerthumbLX < -CONTROLLER_THUMB_THRESHOLD
                    || controllerthumbRX < -CONTROLLER_THUMB_THRESHOLD
                    || (controllerbuttons & CONTROLLER_DPAD_LEFT))
                    && !savestringenter)
                {
                    key = KEY_LEFTARROW;
                    controllerwait = I_GetTime()
                        + (uint64_t)6 * !(currentmenu == &OptionsDef && itemon == mousesens);
                    usingcontroller = true;
                }

                // increase slider
                else if ((controllerthumbLX > CONTROLLER_THUMB_THRESHOLD
                    || controllerthumbRX > CONTROLLER_THUMB_THRESHOLD
                    || (controllerbuttons & CONTROLLER_DPAD_RIGHT))
                    && !savestringenter)
                {
                    key = KEY_RIGHTARROW;
                    controllerwait = I_GetTime()
                        + (uint64_t)6 * !(currentmenu == &OptionsDef && itemon == mousesens);
                    usingcontroller = true;
                }
            }
        }
        else
        {
            // open menu
            if ((controllerbuttons & controllermenu) && controllerwait < I_GetTime() && keyboardmenu)
            {
                key = keyboardmenu;
                controllerwait = I_GetTime() + 2;
                usingcontroller = true;
            }

            // open console
            else if ((controllerbuttons & controllerconsole) && controllerwait < I_GetTime() && !messagetoprint)
            {
                controllerwait = I_GetTime() + 2;
                usingcontroller = true;
                C_ShowConsole(false);
                return false;
            }

            // screenshot
            else if ((controllerbuttons & controllerscreenshot) && controllerwait < I_GetTime())
            {
                controllerwait = I_GetTime() + 2;
                usingcontroller = true;
                V_ScreenShot();
                V_ScreenShotSound();
                V_FlashScreen();
                return false;
            }

            // screen size down
            else if ((controllerbuttons & controllersizedown) && controllerwait < I_GetTime())
            {
                controllerwait = I_GetTime() + 2;
                usingcontroller = true;
                return M_HandleScreenSizeControl(0);
            }

            // screen size up
            else if ((controllerbuttons & controllersizeup) && controllerwait < I_GetTime())
            {
                controllerwait = I_GetTime() + 2;
                usingcontroller = true;
                return M_HandleScreenSizeControl(1);
            }

        }
    }
    else if (ev->type == ev_mouse)
    {
        static bool     leftbuttondown;
        static int      consoleopendragdirection;
        static int      consoleopendragpagetic;
        static int      consoleopendragstarty;
        const bool      leftbutton = !!(ev->data1 & MOUSE_LEFTBUTTON);
        const bool      newleftbuttonpress = (leftbutton && !leftbuttondown);
        const int       mousey = ((gamestate == GS_LEVEL && automapactive && !am_followmode && !menuactive
                            && !consoleactive && !(messagetoprint && messagebuttonsactive)) ? ev->data5 / 32 : ev->data3);
        const int       mousey16 = (ev->data5 ? ev->data5 : mousey * 32);

        M_UpdateOpenConsoleEdge(mousey);

        if (discardmenupress)
        {
            leftbuttondown = leftbutton;

            if (!leftbutton)
                discardmenupress = false;

            return true;
        }

        if (draggingconsole)
        {
            pagetic = consoleopendragpagetic;

            if (!leftbutton)
            {
                const bool  inbottomhalf = (consoleheight > SCREENHEIGHT / 2);
                const bool  movingup = (consoleopendragdirection < 0);
                const bool  allowhalf = (gamestate != GS_TITLESCREEN || menuactive || messagetoprint);

                draggingconsole = false;

                if (movingup && !inbottomhalf)
                {
                    C_EndOpenConsoleDrag();
                    showconsoleedgeonclose = true;
                }
                else
                {
                    consolefullscreen = (!allowhalf || (inbottomhalf && !movingup));
                    M_OpenConsole(true);
                    C_PlayConsoleSound();
                }
            }
            else
            {
                const int   oldconsoleheight = consoleheight;

                C_UpdateOpenConsoleDrag(mousey16 / 16 - consoleopendragstarty - CONSOLEEDGEY);

                if (consoleheight > oldconsoleheight)
                    consoleopendragdirection = 1;
                else if (consoleheight < oldconsoleheight)
                    consoleopendragdirection = -1;
            }

            leftbuttondown = leftbutton;
            return true;
        }

        if (newleftbuttonpress && M_CanOpenConsoleWithMouseDrag() && mousey16 / 16 < CONSOLEDRAGZONE
            && !splashscreen && !keydown && !savestringenter)
        {
            draggingconsole = true;
            consoleopendragdirection = 0;
            consoleopendragpagetic = pagetic;
            consoleopendragstarty = MAX(0, mousey16 / 16);
            consoleoverlaymenu = (menuactive || messagetoprint);
            C_BeginOpenConsoleDrag();
            C_UpdateOpenConsoleDrag(-CONSOLEEDGEY);
            leftbuttondown = true;
            return true;
        }

        leftbuttondown = leftbutton;
        newmenupress = newleftbuttonpress;

        if (newleftbuttonpress || !leftbutton)
            M_EndSliderDrag();

        if (newleftbuttonpress && m_pointer && menuactive && !messagetoprint
            && !consoleactive && (currentmenu == &OptionsDef || currentmenu == &SoundDef))
            for (int i = 0; i < currentmenu->numitems; i++)
            {
                const menuitem_t *menuitem = &currentmenu->menuitems[i];

                if (menuitem->status == -1 && i > 0 && currentmenu->menuitems[i - 1].status == 2
                    && ev->data2 >= menuitem->x && ev->data2 < menuitem->x + menuitem->width
                    && ev->data3 >= menuitem->y && ev->data3 < menuitem->y + menuitem->height)
                {
                    draggedslidermenu = currentmenu;
                    draggedslideritem = i - 1;

                    if (menuhighlight && !vanilla)
                    {
                        pressedslider = currentmenu;
                        pressedslideritem = i - 1;
                        sliderinput = ev_mouse;
                    }

                    break;
                }
            }

        if (draggedslidermenu && currentmenu == draggedslidermenu)
        {
            const int   old = itemon;

            itemon = draggedslideritem + 1;

            if (itemon != old)
                M_StartHighlightFade(old);

            usingmouse = true;
            usingcontroller = false;
            M_UpdateSliderDrag(true, ev->data2);
            return true;
        }

        if (pressedmenu)
        {
            if (!windowfocused || !menuactive || messagetoprint || consoleactive || currentmenu != pressedmenu
                || itemon != pressedmenuitem)
            {
                pressedmenu = NULL;
                return true;
            }
            else
            {
                const menuitem_t    *menuitem = &pressedmenu->menuitems[pressedmenuitem];

                pressedmenuiteminside = (ev->data2 >= menuitem->x && ev->data2 < menuitem->x + menuitem->width
                    && ev->data3 >= menuitem->y && ev->data3 < menuitem->y + menuitem->height);

                if (leftbutton)
                    return true;

                pressedmenu = NULL;

                if (!pressedmenuiteminside)
                    return true;

                if (currentmenu == &SaveDef)
                    savepointerx = ev->data2;

                mousewait = I_GetTime() + 8;
                M_DeferMenuItemActivation(ev, KEY_ENTER, true);
                return true;
            }
        }

        if (messagebuttonswaitforrelease && !(ev->data1 & MOUSE_LEFTBUTTON))
            messagebuttonswaitforrelease = false;

        if (messagetoprint && messagebuttonsactive && m_pointer)
        {
            if (ev->data1 || ev->data2 || ev->data3)
            {
                usingmouse = true;
                usingcontroller = false;
            }

            if (!quitmessagebuttons)
            {
                messagestring = quitmessage;
                quitmessagebuttons = true;
                quitmessagebuttonhover = -1;
                M_ResetMessageButtonHighlightFade();
            }

            const int   oldhover = quitmessagebuttonhover;

            quitmessagebuttonhover = M_QuitMessageButtonAt(ev->data2, ev->data3);
            M_StartMessageButtonHighlightFade(oldhover);

            if (pressedmessagebutton != -1)
            {
                pressedmessagebuttoninside = (quitmessagebuttonhover == pressedmessagebutton);

                if (leftbutton)
                    return true;

                if (pressedmessagebuttoninside)
                {
                    const int   buttonkey = quitmessagebuttonkey[pressedmessagebutton];

                    pressedmessagebutton = -1;
                    mousewait = I_GetTime() + 8;
                    M_DeferMenuItemActivation(ev, buttonkey, menuitemactivatedwithmouse);
                    return true;
                }

                pressedmessagebutton = -1;
                return true;
            }

            if (menuhighlight && !vanilla)
            {
                if (newleftbuttonpress && mousewait < I_GetTime() && !messagebuttonswaitforrelease
                    && !savestringenter && quitmessagebuttonhover != -1)
                {
                    pressedmessagebutton = quitmessagebuttonhover;
                    pressedmessagebuttoninside = true;
                    return true;
                }

                if (leftbutton)
                    return true;
            }
            else if (leftbutton && mousewait < I_GetTime() && !messagebuttonswaitforrelease
                && !savestringenter && quitmessagebuttonhover != -1)
            {
                key = quitmessagebuttonkey[quitmessagebuttonhover];
                mousewait = I_GetTime() + 8;
            }
        }

        if (menuactive)
        {
            if (m_pointer)
            {
                if (ev->data1 || ev->data2 || ev->data3)
                {
                    usingmouse = true;
                    usingcontroller = false;
                }

                if (messagetoprint && mousewait < I_GetTime())
                {
                    if (mousesizedown != -1 && (ev->data1 & mousesizedown))
                    {
                        mousewait = I_GetTime() + 8;
                        usingcontroller = false;
                        return M_HandleScreenSizeControl(0);
                    }

                    if (mousesizeup != -1 && (ev->data1 & mousesizeup))
                    {
                        mousewait = I_GetTime() + 8;
                        usingcontroller = false;
                        return M_HandleScreenSizeControl(1);
                    }
                }

                // activate menu item
                if (ev->data1 & MOUSE_LEFTBUTTON)
                {
                    if (messagetoprint && quitmessagebuttons)
                    {
                        const int   button = M_QuitMessageButtonAt(ev->data2, ev->data3);

                        if (button != -1 && mousewait < I_GetTime()
                            && !savestringenter && !messagebuttonswaitforrelease)
                        {
                            key = quitmessagebuttonkey[button];
                            mousewait = I_GetTime() + 8;
                        }
                    }
                    else if (messagetoprint || helpscreen || !usingmouse)
                    {
                        if (mousewait < I_GetTime() && !savestringenter)
                        {
                            key = KEY_ENTER;
                            mousewait = I_GetTime() + 8;
                        }
                    }
                    else
                    {
                        const menuitem_t    *menuitem = &currentmenu->menuitems[itemon];

                        if (ev->data2 >= menuitem->x && ev->data2 < menuitem->x + menuitem->width
                            && ev->data3 >= menuitem->y && ev->data3 < menuitem->y + menuitem->height)
                        {
                            if (currentmenu == &OptionsDef)
                            {
                                if (itemon == scrnsize || itemon == mousesens)
                                    key = -1;
                                else if (itemon == option_empty1)
                                    key = (ev->data2 < OptionsMenu[itemon].sliderx ? KEY_LEFTARROW :
                                        (ev->data2 > OptionsMenu[itemon].sliderx + 6 ? KEY_RIGHTARROW : -1));
                                else if (itemon == option_empty2)
                                    key = (ev->data2 < OptionsMenu[itemon].sliderx ? KEY_LEFTARROW :
                                        (ev->data2 > OptionsMenu[itemon].sliderx + 4 ? KEY_RIGHTARROW : -1));
                                else if (mousewait < I_GetTime())
                                {
                                    menuitemactivatedwithmouse = true;
                                    key = KEY_ENTER;
                                    mousewait = I_GetTime() + 8;
                                }
                            }
                            else if (currentmenu == &SoundDef)
                            {
                                if (itemon == sfx_vol || itemon == music_vol)
                                    key = -1;
                                else if (itemon == sound_empty1 || itemon == sound_empty2)
                                    key = (ev->data2 < SoundMenu[itemon].sliderx ? KEY_LEFTARROW :
                                        (ev->data2 > SoundMenu[itemon].sliderx + 6 ? KEY_RIGHTARROW : -1));
                                else if (mousewait < I_GetTime())
                                {
                                    menuitemactivatedwithmouse = true;
                                    key = KEY_ENTER;
                                    mousewait = I_GetTime() + 8;
                                }
                            }
                            else if (mousewait < I_GetTime())
                            {
                                if (savestringenter)
                                {
                                    const int   oldsavecharindex = savecharindex;

                                    M_SetCaretPos(ev->data2);

                                    if (savecharindex != oldsavecharindex)
                                    {
                                        caretwait = CARETANIMCOUNT;
                                        showcaret = true;
                                    }
                                }
                                else
                                {
                                    if (currentmenu == &SaveDef)
                                        savepointerx = ev->data2;

                                    menuitemactivatedwithmouse = true;
                                    key = KEY_ENTER;
                                    mousewait = I_GetTime() + 8;
                                }
                            }
                        }
                        else if (savestringenter)
                        {
                            SDL_StopTextInput();
                            savestringenter = false;
                            caretwait = 0;
                            showcaret = true;
                            M_StringCopy(savegamestrings[itemon], saveoldstring, sizeof(savegamestrings[0]));
                            S_StartSound(NULL, sfx_swtchx);
                        }
                    }

                    usingcontroller = false;
                }

                // previous menu
                else if ((ev->data1 & MOUSE_RIGHTBUTTON) && mousewait < I_GetTime())
                {
                    key = KEY_ESCAPE;
                    mousewait = I_GetTime() + 8;
                    usingcontroller = false;
                }

                // select menu item
                if ((ev->data2 || ev->data3) && mousewait < I_GetTime()
                    && !messagetoprint && !savestringenter && !helpscreen)
                    for (int i = 0; i < currentmenu->numitems; i++)
                    {
                        const menuitem_t    *menuitem = &currentmenu->menuitems[i];

                        if (ev->data2 >= menuitem->x && ev->data2 < menuitem->x + menuitem->width
                            && ev->data3 >= menuitem->y && ev->data3 < menuitem->y + menuitem->height)
                        {
                            if (currentmenu == &MainDef)
                            {
                                if ((i == load_game && !savegames)
                                    || (i == save_game && (gamestate != GS_LEVEL || viewplayer->health <= 0)))
                                    continue;
                            }
                            else if (currentmenu == &EpiDef)
                            {
                                if (i == ep5 && !sigil && sigil2)
                                    continue;
                            }
                            else if (currentmenu == &ExpDef)
                            {
                                if (!M_IsPlayingGame())
                                    M_UpdateGameMissionFromExpansion();
                            }
                            else if (currentmenu == &SaveDef)
                            {
                                if (i == AUTOSAVESLOT)
                                    continue;

                                LoadDef.laston = itemon;
                            }
                            else if (currentmenu == &LoadDef)
                            {
                                if (M_StringCompare(savegamestrings[i], s_EMPTYSTRING))
                                    continue;
                            }
                            else if (currentmenu == &OptionsDef)
                            {
                                const int   old = itemon;

                                if (i == endgame && gamestate != GS_LEVEL)
                                {
                                    usingcontroller = false;
                                    break;
                                }
                                else if (i == option_empty1 || i == option_empty2)
                                {
                                    if (itemon != i && itemon != i - 1)
                                        S_StartSound(NULL, sfx_pstop);
                                }
                                else if (i == scrnsize || i == mousesens)
                                {
                                    if (itemon != i && itemon != i + 1)
                                        S_StartSound(NULL, sfx_pstop);
                                }
                                else if (itemon != i)
                                    S_StartSound(NULL, sfx_pstop);

                                itemon = i;
                                M_StartHighlightFade(old);
                                usingcontroller = false;
                                break;
                            }
                            else if (currentmenu == &SoundDef)
                            {
                                if (i == sound_empty1 || i == sound_empty2)
                                {
                                    if (itemon != i && itemon != i - 1)
                                        S_StartSound(NULL, sfx_pstop);
                                }
                                else if (i == sfx_vol || i == music_vol)
                                {
                                    if (itemon != i && itemon != i + 1)
                                        S_StartSound(NULL, sfx_pstop);
                                }
                                else if (itemon != i)
                                    S_StartSound(NULL, sfx_pstop);

                                const int   old = itemon;

                                itemon = i;
                                M_StartHighlightFade(old);
                                usingcontroller = false;
                                break;
                            }

                            if (itemon != i)
                                S_StartSound(NULL, sfx_pstop);

                            const int   old = itemon;

                            itemon = i;
                            M_StartHighlightFade(old);
                            usingcontroller = false;

                            if (currentmenu == &EpiDef)
                            {
                                episode = itemon + 1;
                                M_SaveCVARs();
                                C_IntegerCVAROutputNoRepeat(stringize(episode), episode);
                            }
                            else if (currentmenu == &ExpDef)
                            {
                                expansion = itemon + 1;

                                if (!M_IsPlayingGame())
                                    M_UpdateGameMissionFromExpansion();

                                M_SaveCVARs();
                                C_IntegerCVAROutputNoRepeat(stringize(expansion), expansion);
                            }
                            else if (currentmenu == &NewDef)
                            {
                                skilllevel = itemon + 1;
                                M_SaveCVARs();
                                C_IntegerCVAROutputNoRepeat(stringize(skilllevel), skilllevel);
                            }

                            break;
                        }
                    }
            }
            else
            {
                // activate menu item
                if ((ev->data1 & MOUSE_LEFTBUTTON) && mousewait < I_GetTime())
                {
                    if (messagetoprint && quitmessagebuttons)
                    {
                        if (!messagebuttonswaitforrelease)
                            key = (quitmessagebuttoncount == 1 ? quitmessagebuttonkey[0] : -1);
                    }
                    else
                    {
                        menuitemactivatedwithmouse = true;
                        key = KEY_ENTER;
                    }

                    mousewait = I_GetTime() + 8;
                    usingcontroller = false;
                }

                // previous menu
                else if ((ev->data1 & MOUSE_RIGHTBUTTON) && mousewait < I_GetTime())
                {
                    key = KEY_ESCAPE;
                    mousewait = I_GetTime() + 8;
                    usingcontroller = false;
                }

                // menu
                else if ((ev->data1 & mousemenu) && keyboardmenu)
                {
                    key = keyboardmenu;
                    mousewait = I_GetTime() + 8;
                    usingcontroller = false;
                }

                // console
                else if ((ev->data1 & mouseconsole) && keyboardconsole)
                {
                    key = keyboardconsole;
                    mousewait = I_GetTime() + 8;
                    usingcontroller = false;
                }
            }
        }

        // screenshot
        if (mousescreenshot != -1 && (ev->data1 & mousescreenshot) && mousewait < I_GetTime())
        {
            mousewait = I_GetTime() + 5;
            usingcontroller = false;
            V_ScreenShot();
            V_ScreenShotSound();
            V_FlashScreen();
            return false;
        }
        else if (key == -1 && mousesizedown != -1 && (ev->data1 & mousesizedown) && mousewait < I_GetTime())
        {
            mousewait = I_GetTime() + 8;
            usingcontroller = false;
            return M_HandleScreenSizeControl(0);
        }
        else if (key == -1 && mousesizeup != -1 && (ev->data1 & mousesizeup) && mousewait < I_GetTime())
        {
            mousewait = I_GetTime() + 8;
            usingcontroller = false;
            return M_HandleScreenSizeControl(1);
        }
    }
    else if (ev->type == ev_mousewheel && mousewait < I_GetTime())
    {
        if (!messagetoprint)
        {
            // select previous menu item
            if (ev->data2 > 0)
            {
                key = KEY_UPARROW;
                mousewait = I_GetTime() + 3;
                usingcontroller = false;
            }

            // select next menu item
            else if (ev->data2 < 0)
            {
                key = KEY_DOWNARROW;
                mousewait = I_GetTime() + 3;
                usingcontroller = false;
            }
        }
    }
    else if (ev->type == ev_keydown)
    {
        key = ev->data1;
        usingcontroller = false;

        if (messagetoprint && quitmessagebuttons)
        {
            usingmouse = false;
            M_BuildMessageButtonPrompt();

            messagestring = quitmessagestring;
            quitmessagebuttons = false;
            quitmessagebuttonhover = -1;
            M_ResetMessageButtonHighlightFade();
        }
    }
    else if (ev->type == ev_keyup)
    {
        if (ev->data1 == keyboardconsole || ev->data1 == keyboardconsole2)
        {
            if (consoleopenedbyconsolekey)
            {
                consoleopenedbyconsolekey = false;
                consolekeydowntime = 0;
                return true;
            }

            if (ignoreconsolekey)
            {
                ignoreconsolekey = false;
                consolekeydowntime = 0;
                return true;
            }

            if (!paused && !splashscreen && !savestringenter && !messagetoprint)
            {
                if (consoleheight < CONSOLEHEIGHT && consoledirection == -1 && !dowipe)
                {
                    consolefullscreen = (gamestate == GS_TITLESCREEN && !menuactive);
                    consoleopenedbyconsolekey = true;
                    consolekeydowntime = I_GetTimeMS();

                    if (menuactive || messagetoprint)
                        M_OpenConsole(false);
                    else
                        C_ShowConsole(false);
                }
                else
                    C_HideConsole();
            }

            return true;
        }

        return false;
    }

    if (menuhighlight && !vanilla && menuactive && !messagetoprint && !consoleactive && !savestringenter
        && (ev->type == ev_keydown || ev->type == ev_controller)
        && (key == KEY_LEFTARROW || key == KEY_RIGHTARROW)
        && (currentmenu == &OptionsDef || currentmenu == &SoundDef))
    {
        const int   slider = (currentmenu->menuitems[itemon].status == -1 ? itemon - 1 : itemon);

        if (slider >= 0 && currentmenu->menuitems[slider].status == 2)
        {
            pressedslider = currentmenu;
            pressedslideritem = slider;
            sliderinput = ev->type;
            slidercontrol = key;
        }
    }

    if (menuhighlight && !vanilla && ev->type == ev_mouse && newmenupress && m_pointer && menuactive && !messagetoprint
        && !helpscreen && !savestringenter && menuitemactivatedwithmouse && key == KEY_ENTER
        && keywait < I_GetTime() && !keydown && currentmenu->menuitems[itemon].routine
        && currentmenu->menuitems[itemon].status)
    {
        pressedmenu = currentmenu;
        pressedmenuitem = itemon;
        pressedmenuiteminside = true;
        return true;
    }

    if (menuhighlight && !vanilla && !pressinput && !keydown && windowfocused && !consoleactive
        && !savestringenter && (ev->type == ev_keydown || ev->type == ev_controller)
        && key != keyboardconsole && key != keyboardconsole2
        && key != keyboardscreenshot && key != keyboardscreenshot2
        && key != keyboardsizedown && key != keyboardsizedown2
        && key != keyboardsizeup && key != keyboardsizeup2
        && key != keyboardmenu && key != keyboardmenu2)
    {
        int button = -1;

        if (messagetoprint && messagebuttonsactive && quitmessagebuttons)
        {
            for (int i = 0; i < quitmessagebuttoncount; i++)
                if (key == quitmessagebuttonkey[i] || (key == KEY_ENTER && !i)
                    || (key == 'y' && quitmessagebuttoncount == 1)
                    || (key == KEY_BACKSPACE && i == quitmessagebuttoncount - 1))
                {
                    button = i;
                    break;
                }
        }

        if (button != -1 || (key == KEY_ENTER && menuactive && !messagetoprint && !helpscreen
            && keywait < I_GetTime() && currentmenu->menuitems[itemon].routine
            && currentmenu->menuitems[itemon].status))
        {
            pressinput = ev->type;
            presscontrol = (ev->type == ev_keydown ? ev->data1 :
                (key == KEY_BACKSPACE || key == 'n' ? CONTROLLER_B :
                    (controllerbuttons & CONTROLLER_A ? CONTROLLER_A : CONTROLLER_RIGHT_TRIGGER)));
            presskey = key;
            pressmessage = (button != -1);
            presscancelled = false;

            if (pressmessage)
            {
                usingmouse = false;
                messagestring = quitmessage;
                quitmessagebuttons = true;
                quitmessagebuttonhover = -1;
                pressedmessagebutton = button;
                pressedmessagebuttoninside = true;
                M_ResetMessageButtonHighlightFade();
            }
            else
            {
                pressedmenu = currentmenu;
                pressedmenuitem = itemon;
                pressedmenuiteminside = true;
            }

            return true;
        }
    }

handlekey:
    // Console
    if (key && (key == keyboardconsole || key == keyboardconsole2)
        && !paused && !splashscreen && !keydown && !savestringenter)
    {
        keydown = key;

        if (ignoreconsolekey || messagetoprint)
            return true;

        consolekeydowntime = I_GetTimeMS();

        if (consoleheight < CONSOLEHEIGHT && consoledirection == -1 && !dowipe)
        {
            consolefullscreen = (gamestate == GS_TITLESCREEN && !menuactive && !messagetoprint);
            consoleopenedbyconsolekey = true;
            consolekeydowntime = I_GetTimeMS();

            if (menuactive || messagetoprint)
                M_OpenConsole(false);
            else
                C_ShowConsole(false);
        }
        else
        {
            consoleopenedbyconsolekey = false;
            ignoreconsolekey = true;
            C_HideConsole();
        }

        return true;
    }

    // Save Game string input
    if (savestringenter)
    {
        if (ev->type == ev_textinput)
        {
            const int   ch = toupper(ev->data1);

            if (ch >= ' ' && ch <= '_' && M_StringWidth(savegamestrings[itemon])
                + M_CharacterWidth(ch, '\0') <= SAVESTRINGPIXELWIDTH)
            {
                const int   len = (int)strlen(savegamestrings[itemon]);

                savegamestrings[itemon][len + 1] = '\0';

                for (int i = len; i > savecharindex; i--)
                    savegamestrings[itemon][i] = savegamestrings[itemon][i - 1];

                savegamestrings[itemon][savecharindex++] = ch;
                caretwait = CARETANIMCOUNT;
                showcaret = true;

                return true;
            }

            return false;
        }

        if (key == keyboardscreenshot || key == keyboardscreenshot2)
        {
            V_KeyboardScreenShot(key);
            return false;
        }

        switch (key)
        {
            // delete character left of caret
            case KEY_BACKSPACE:
                keydown = key;

                if (savecharindex > 0)
                {
                    const int   len = (int)strlen(savegamestrings[itemon]);

                    for (int j = savecharindex - 1; j < len; j++)
                        savegamestrings[itemon][j] = savegamestrings[itemon][j + 1];

                    savecharindex--;
                    caretwait = CARETANIMCOUNT;
                    showcaret = true;
                }

                break;

            // delete character right of caret
            case KEY_DELETE:
            {
                const int   len = (int)strlen(savegamestrings[itemon]);

                keydown = key;

                if (savecharindex < len)
                {
                    for (int j = savecharindex; j < len; j++)
                        savegamestrings[itemon][j] = savegamestrings[itemon][j + 1];

                    caretwait = CARETANIMCOUNT;
                    showcaret = true;
                }

                break;
            }

            // cancel
            case KEY_ESCAPE:
                if (!keydown)
                {
                    keydown = key;
                    SDL_StopTextInput();
                    savestringenter = false;
                    caretwait = 0;
                    showcaret = true;
                    M_StringCopy(savegamestrings[itemon], saveoldstring, sizeof(savegamestrings[0]));
                    S_StartSound(NULL, sfx_swtchx);
                }

                break;

            // confirm
            case KEY_ENTER:
                if (!keydown)
                {
                    const int   len = (int)strlen(savegamestrings[itemon]);
                    bool        allspaces = true;

                    keydown = key;

                    for (int i = 0; i < len; i++)
                        if (savegamestrings[itemon][i] != ' ')
                            allspaces = false;

                    if (savegamestrings[itemon][0] && !allspaces)
                    {
                        SDL_StopTextInput();
                        M_UpdateSaveGameName(itemon);
                        savestringenter = false;
                        caretwait = CARETANIMCOUNT;
                        showcaret = true;
                        M_DoSave(itemon);
                        D_FadeScreen(false);

                        if (itemon != AUTOSAVESLOT && savegame != itemon)
                        {
                            savegame = itemon;
                            M_SaveCVARs();
                            C_IntegerCVAROutputNoRepeat(stringize(savegame), savegame);
                        }
                    }
                }

                break;

            // move caret left
            case KEY_LEFTARROW:
                if (savecharindex > 0)
                {
                    savecharindex--;
                    caretwait = CARETANIMCOUNT;
                    showcaret = true;
                }

                break;

            // move caret right
            case KEY_RIGHTARROW:
                if (savecharindex < (int)strlen(savegamestrings[itemon]))
                {
                    savecharindex++;
                    caretwait = CARETANIMCOUNT;
                    showcaret = true;
                }

                break;

            // move caret to start
            case KEY_HOME:
                if (savecharindex > 0)
                {
                    savecharindex = 0;
                    caretwait = CARETANIMCOUNT;
                    showcaret = true;
                }

                break;

            // move caret to end
            case KEY_END:
            {
                const int   len = (int)strlen(savegamestrings[itemon]);

                if (savecharindex < len)
                {
                    savecharindex = len;
                    caretwait = CARETANIMCOUNT;
                    showcaret = true;
                }

                break;
            }
        }

        return true;
    }

    // Take care of any messages that need input
    if (messagetoprint && !keydown)
    {
        const bool  restoreautomap = reopenautomap;
        int         ch;

        if (key < 0)
            return true;

        if ((key == keyboardscreenshot || key == keyboardscreenshot2)
            && (key == KEY_PRINTSCREEN || gamestate == GS_LEVEL)
            && !consoleoverlaymenu)
        {
            V_KeyboardScreenShot(key);
            return false;
        }

        if (key == keyboardsizedown || key == keyboardsizedown2)
        {
            keydown = key;
            return M_HandleScreenSizeControl(0);
        }

        if (key == keyboardsizeup || key == keyboardsizeup2)
        {
            keydown = key;
            return M_HandleScreenSizeControl(1);
        }

        ch = (key == KEY_ENTER ? 'y' : tolower(key));

        if (messageneedsinput && key != keyboardmenu && key != keyboardmenu2 && ch != 'y' && ch != 'n'
            && key != KEY_BACKSPACE && !(SDL_GetModState() & (KMOD_ALT | KMOD_CTRL)) && key != functionkey)
            return false;

        keydown = (menuitemactivatedonrelease ? 0 : key);
        menuactive = messagelastmenuactive;
        messagetoprint = false;
        reopenautomap = false;
        quitmessagebuttons = false;
        quitmessagebuttonhover = -1;
        pressedmessagebutton = -1;

        if (messageroutine)
            messageroutine(ch);

        if (gamestate == GS_LEVEL && gameaction == ga_nothing && !endinggame && !quitting)
        {
            reopenautomap |= restoreautomap;
            M_ReopenAutomap();
        }

        functionkey = 0;

        if (endinggame)
            endinggame = false;
        else
        {
            S_StartSound(NULL, (currentmenu == &HelpDef ? sfx_pistol : sfx_swtchx));

            if (!menuactive || !smoothtransitions || togglingvanilla)
                D_FadeScreen(false);
            else if (!menuitemfadecount && !fadecount)
                M_StartMenuElementFade();
        }

        return true;
    }

    if (key == KEY_ENTER && !menuactive && !savestringenter && !helpscreen
        && *prevmessage && viewplayer->health > 0 && !consoleactive && messages
        && (r_hud || r_screensize < r_screensize_max) && !keydown2
        && !IsControlBound(keyboardcontrol, KEY_ENTER, false))
    {
        keydown2 = key;

        if (message_on)
            message_counter = 4;
        else
            HU_RecallPlayerMessage();
    }
    else if (key && (key == keyboardsizedown || key == keyboardsizedown2))
    {
        keydown = key;
        return M_HandleScreenSizeControl(0);
    }
    else if (key && (key == keyboardsizeup || key == keyboardsizeup2))
    {
        keydown = key;
        return M_HandleScreenSizeControl(1);
    }
    else if ((!menuactive || functionkey) && !paused && !splashscreen)
    {
        // Save
        if (key == KEY_F2 && (!functionkey || functionkey == KEY_F2) && (viewactive || automapactive)
            && !keydown && viewplayer->health > 0)
        {
            keydown = key;

            if (functionkey == KEY_F2)
            {
                functionkey = 0;
                currentmenu->laston = itemon;
                M_CloseMenu();
                S_StartSound(NULL, sfx_swtchx);
                D_FadeScreen(false);
            }
            else
            {
                functionkey = KEY_F2;
                C_HideConsoleFast();
                M_OpenMainMenu();
                itemon = currentmenu->laston;
                S_StartSound(NULL, sfx_swtchn);
                M_SaveGame(0);
            }

            return true;
        }

        // Load
        else if (key == KEY_F3 && (!functionkey || functionkey == KEY_F3) && savegames && !keydown)
        {
            keydown = key;

            if (functionkey == KEY_F3)
            {
                functionkey = 0;
                currentmenu->laston = itemon;
                M_CloseMenu();
                S_StartSound(NULL, sfx_swtchx);
                D_FadeScreen(false);
            }
            else
            {
                functionkey = KEY_F3;
                C_HideConsoleFast();
                M_OpenMainMenu();
                itemon = currentmenu->laston;
                S_StartSound(NULL, sfx_swtchn);
                M_LoadGame(0);
            }

            return true;
        }

        // Sound Volume
        else if (key == KEY_F4 && (!functionkey || functionkey == KEY_F4) && !keydown)
        {
            keydown = key;

            if (functionkey == KEY_F4)
            {
                functionkey = 0;
                currentmenu->laston = itemon;
                M_CloseMenu();
                S_StartSound(NULL, sfx_swtchx);
                D_FadeScreen(false);
            }
            else
            {
                functionkey = KEY_F4;
                C_HideConsoleFast();
                M_OpenMainMenu();
                currentmenu = &SoundDef;
                itemon = currentmenu->laston;
                S_StartSound(NULL, sfx_swtchn);
            }

            return true;
        }

        // Quicksave
        else if (key == KEY_F6 && (!functionkey || functionkey == KEY_F6) && (viewactive || automapactive)
            && !keydown && viewplayer->health > 0)
        {
            keydown = key;

            if (quicksaveslot >= 0)
                functionkey = KEY_F6;

            C_HideConsoleFast();
            M_QuickSave();
            return true;
        }

        // End game
        else if (key == KEY_F7 && !functionkey && (viewactive || automapactive) && !keydown)
        {
            keydown = key;
            functionkey = KEY_F7;
            C_HideConsoleFast();
            M_OpenMainMenu();
            S_StartSound(NULL, sfx_swtchn);
            M_EndGame(0);
            return true;
        }

        // Toggle messages
        else if (key == KEY_F8 && !functionkey && (viewactive || automapactive) && !keydown)
        {
            keydown = key;
            functionkey = KEY_F8;
            M_ChangeMessages(0);
            functionkey = 0;
            S_StartSound(NULL, sfx_swtchn);
            return false;
        }

        // Quickload
        else if (key == KEY_F9 && !functionkey && (viewactive || automapactive) && savegames && !keydown)
        {
            keydown = key;
            functionkey = KEY_F9;
            C_HideConsoleFast();
            M_OpenMainMenu();
            M_QuickLoad();
            return true;
        }

        // Quit DOOM Retro
        else if (key == KEY_F10 && !keydown)
        {
            keydown = key;
            functionkey = KEY_F10;
            C_HideConsoleFast();
            M_OpenMainMenu();
            S_StartSound(NULL, sfx_swtchn);
            M_QuitDOOM(0);
            return true;
        }
    }

    // Help key
    if (key == KEY_F1 && (!functionkey || functionkey == KEY_F1) && !keydown && !splashscreen
        && !(menuactive && currentmenu == &PaletteDef) && !consoleactive)
    {
        keydown = key;

        if (helpscreen)
        {
            functionkey = 0;
            M_CloseMenu();
            S_StartSound(NULL, sfx_swtchx);
            D_FadeScreen(false);
            R_SetViewSize(r_screensize);
        }
        else
        {
            C_HideConsoleFast();
            D_FadeScreen(false);
            M_ShowHelp(0);
        }

        return false;
    }

    // Toggle graphic detail
    if (key == KEY_F5 && !functionkey && gamestate == GS_LEVEL && !menuactive && !keydown)
    {
        keydown = key;
        functionkey = KEY_F5;
        M_ChangeDetail(0);
        functionkey = 0;
        S_StartSound(NULL, sfx_swtchn);
        return false;
    }

    // gamma toggle
    if (key == KEY_F11)
    {
        M_ChangeGamma(SDL_GetModState() & KMOD_SHIFT);
        return false;
    }

    // screenshot
    if ((key == keyboardscreenshot || key == keyboardscreenshot2)
        && (key == KEY_PRINTSCREEN || gamestate == GS_LEVEL)
        && !consoleactive)
    {
        V_KeyboardScreenShot(key);
        return false;
    }

    // Pop-up menu?
    if (!menuactive)
    {
        if ((key == keyboardmenu || key == keyboardmenu2) && !keydown && !splashscreen && !consoleactive)
        {
            keydown = key;

            if (paused)
            {
                paused = false;
                S_ResumeMusic();
                S_StartSound(NULL, sfx_swtchx);
                I_SetPalette(&PLAYPAL[st_palette * 768]);
            }
            else
            {
                M_OpenMainMenu();
                S_StartSound(NULL, sfx_swtchn);
            }
        }

        return false;
    }

    if (!paused)
    {
        if (key == KEY_DOWNARROW && keywait < I_GetTime() && !helpscreen)
        {
            const int   old = itemon;

            // Move down to next item
            if (currentmenu == &LoadDef)
            {
                do
                {
                    if (++itemon > currentmenu->numitems - 1)
                        itemon = 0;
                } while (M_StringCompare(savegamestrings[itemon], s_EMPTYSTRING));

                if (itemon != old)
                    S_StartSound(NULL,  sfx_pstop);

                SaveDef.laston = (itemon == AUTOSAVESLOT ? load1 : itemon);
            }
            else
            {
                do
                {
                    if (++itemon > currentmenu->numitems - 1)
                        itemon = 0;

                    if (currentmenu == &MainDef)
                    {
                        if (itemon == load_game && !savegames)
                            itemon++;

                        if (itemon == save_game && (gamestate != GS_LEVEL || viewplayer->health <= 0))
                            itemon++;
                    }
                    else if (currentmenu == &EpiDef)
                    {
                        if (itemon == ep5 && !sigil && sigil2)
                            itemon++;

                        episode = itemon + 1;
                        M_SaveCVARs();
                        C_IntegerCVAROutputNoRepeat(stringize(episode), episode);
                    }
                    else if (currentmenu == &ExpDef)
                    {
                        expansion = itemon + 1;

                        if (!M_IsPlayingGame())
                            M_UpdateGameMissionFromExpansion();

                        M_SaveCVARs();
                        C_IntegerCVAROutputNoRepeat(stringize(expansion), expansion);
                    }
                    else if (currentmenu == &NewDef)
                    {
                        skilllevel = itemon + 1;
                        M_SaveCVARs();
                        C_IntegerCVAROutputNoRepeat(stringize(skilllevel), skilllevel);
                    }
                    else if (currentmenu == &OptionsDef && itemon == endgame
                        && gamestate != GS_LEVEL && gamestate != GS_INTERMISSION)
                        itemon++;
                    else if (currentmenu == &SaveDef && itemon == AUTOSAVESLOT)
                        itemon++;

                    if (currentmenu->menuitems[itemon].status != -1)
                        S_StartSound(NULL, sfx_pstop);
                } while (currentmenu->menuitems[itemon].status == -1);
            }

            currentmenu->change = true;

            M_StartHighlightFade(old);

            if (currentmenu == &ExpDef)
            {
                if (!M_IsPlayingGame())
                    M_UpdateGameMissionFromExpansion();
            }
            else if (currentmenu == &SaveDef)
                LoadDef.laston = (itemon == AUTOSAVESLOT ? load1 : itemon);

            keywait = I_GetTime() + 2;
            return false;
        }
        else if (key == KEY_UPARROW && keywait < I_GetTime() && !helpscreen)
        {
            const int   old = itemon;

            // Move back up to previous item
            if (currentmenu == &LoadDef)
            {
                do
                {
                    if (!itemon--)
                        itemon = currentmenu->numitems - 1;
                } while (M_StringCompare(savegamestrings[itemon], s_EMPTYSTRING));

                if (itemon != old)
                    S_StartSound(NULL, sfx_pstop);

                SaveDef.laston = (itemon == AUTOSAVESLOT ? load1 : itemon);
            }
            else
            {
                do
                {
                    if (!itemon--)
                        itemon = currentmenu->numitems - 1;

                    if (currentmenu == &MainDef)
                    {
                        if (itemon == save_game && (gamestate != GS_LEVEL || viewplayer->health <= 0))
                            itemon--;

                        if (itemon == load_game && !savegames)
                            itemon--;
                    }
                    else if (currentmenu == &EpiDef)
                    {
                        if (itemon == ep5 && !sigil && sigil2)
                            itemon--;

                        episode = itemon + 1;
                        M_SaveCVARs();
                        C_IntegerCVAROutputNoRepeat(stringize(episode), episode);
                    }
                    else if (currentmenu == &ExpDef)
                    {
                        expansion = itemon + 1;

                        if (!M_IsPlayingGame())
                            M_UpdateGameMissionFromExpansion();

                        M_SaveCVARs();
                        C_IntegerCVAROutputNoRepeat(stringize(expansion), expansion);
                    }
                    else if (currentmenu == &NewDef)
                    {
                        skilllevel = itemon + 1;
                        M_SaveCVARs();
                        C_IntegerCVAROutputNoRepeat(stringize(skilllevel), skilllevel);
                    }
                    else if (currentmenu == &OptionsDef && itemon == endgame
                        && gamestate != GS_LEVEL && gamestate != GS_INTERMISSION)
                        itemon = currentmenu->numitems - 1;
                    else if (currentmenu == &SaveDef && itemon == AUTOSAVESLOT)
                        itemon = currentmenu->numitems - 1;

                    if (currentmenu->menuitems[itemon].status != -1)
                        S_StartSound(NULL, sfx_pstop);
                } while (currentmenu->menuitems[itemon].status == -1);
            }

            currentmenu->change = true;

            M_StartHighlightFade(old);

            if (currentmenu == &ExpDef)
            {
                if (!M_IsPlayingGame())
                    M_UpdateGameMissionFromExpansion();
            }
            else if (currentmenu == &SaveDef)
                LoadDef.laston = (itemon == AUTOSAVESLOT ? load1 : itemon);

            keywait = I_GetTime() + 2;
            return false;
        }

        else if (key == KEY_LEFTARROW && !helpscreen)
        {
            // Slide slider left
            if (currentmenu->menuitems[itemon].status == 2 && currentmenu->menuitems[itemon].routine)
                currentmenu->menuitems[itemon].routine(0);
            else if (currentmenu->menuitems[itemon].status == -1 && currentmenu->menuitems[itemon - 1].routine)
                currentmenu->menuitems[itemon - 1].routine(0);

            return false;
        }

        else if (key == KEY_RIGHTARROW && !helpscreen)
        {
            // Slide slider right
            if (currentmenu->menuitems[itemon].status == 2 && currentmenu->menuitems[itemon].routine)
                currentmenu->menuitems[itemon].routine(1);
            else if (currentmenu->menuitems[itemon].status == -1 && currentmenu->menuitems[itemon - 1].routine)
                currentmenu->menuitems[itemon - 1].routine(1);

            return false;
        }

        else if (key == KEY_ENTER && keywait < I_GetTime() && !keydown)
        {
            // Activate menu item
            keydown = (menuitemactivatedonrelease ? 0 : key);

            if (ev->type == ev_keydown && currentmenu == &MainDef && itemon == quit_doom)
                usingmouse = false;

            if (helpscreen)
            {
                functionkey = 0;
                M_CloseMenu();
                S_StartSound(NULL, sfx_swtchx);
                D_FadeScreen(false);
                R_SetViewSize(r_screensize);
                return true;
            }

            if (currentmenu == &EpiDef)
            {
                episode = itemon + 1;
                M_SaveCVARs();
                C_IntegerCVAROutputNoRepeat(stringize(episode), episode);
            }
            else if (currentmenu == &ExpDef)
            {
                expansion = itemon + 1;
                M_SaveCVARs();
                C_IntegerCVAROutputNoRepeat(stringize(expansion), expansion);
            }
            else if (currentmenu == &NewDef)
            {
                skilllevel = itemon + 1;
                M_SaveCVARs();
                C_IntegerCVAROutputNoRepeat(stringize(skilllevel), skilllevel);
            }
            else if (currentmenu == &LoadDef && itemon != AUTOSAVESLOT && savegame != itemon)
            {
                savegame = itemon;
                M_SaveCVARs();
                C_IntegerCVAROutputNoRepeat(stringize(savegame), savegame);
            }

            if (currentmenu->menuitems[itemon].routine && currentmenu->menuitems[itemon].status)
            {
                if (gamemode != shareware || currentmenu != &EpiDef)
                    currentmenu->laston = itemon;

                if (currentmenu->menuitems[itemon].status == 2)
                    currentmenu->menuitems[itemon].routine(1);
                else
                {
                    if (gamestate != GS_LEVEL && gamestate != GS_INTERMISSION
                        && ((currentmenu == &MainDef && itemon == save_game)
                            || (currentmenu == &OptionsDef && itemon == endgame)))
                        return true;

                    if (currentmenu != &LoadDef)
                    {
                        if (currentmenu != &NewDef || itemon == nightmare)
                            S_StartSound(NULL, sfx_pistol);
                    }

                    currentmenu->menuitems[itemon].routine(itemon);
                }
            }

            keywait = I_GetTime() + 5;
            return (currentmenu == &LoadDef || currentmenu == &SaveDef || currentmenu == &NewDef);
        }

        else if ((key == keyboardmenu || key == keyboardmenu2 || key == KEY_BACKSPACE) && !keydown)
        {
            // Deactivate menu or go back to previous menu
            keydown = key;

            if (ev->type == ev_keydown && key == KEY_ESCAPE)
            {
                menucloseheld = true;
                menuclosekeydowntime = I_GetTimeMS();
            }

            if (gamemode != shareware || currentmenu != &EpiDef)
                currentmenu->laston = itemon;

            if (currentmenu->prevmenu && !functionkey)
            {
                M_StartMenuElementFade();
                currentmenu = currentmenu->prevmenu;
                itemon = currentmenu->laston;
                M_ResetHighlightFade();
                S_StartSound(NULL, sfx_swtchn);
            }
            else
            {
                functionkey = 0;
                M_CloseMenu();
                S_StartSound(NULL, sfx_swtchx);
                controllerbuttons = 0;
                ev->data1 = 0;
                firstevent = true;
                D_FadeScreen(false);
            }

            if (helpscreen)
                R_SetViewSize(r_screensize);

            return true;
        }

        else if (key == KEY_DELETE && !keydown && (currentmenu == &LoadDef || currentmenu == &SaveDef))
        {
            // Delete a savegame
            keydown = key;

            if (LoadGameMenu[itemon].status)
            {
                M_DeleteSaveGame();
                M_ReadSaveStrings();

                if (itemon != AUTOSAVESLOT && savegame != itemon)
                {
                    savegame = itemon;
                    M_SaveCVARs();
                    C_IntegerCVAROutputNoRepeat(stringize(savegame), savegame);
                }

                if (!savegames)
                {
                    currentmenu = &MainDef;
                    itemon = new_game;
                }

                S_StartSound(NULL, sfx_swtchn);
                return true;
            }

            return false;
        }

        // Keyboard shortcut?
        else if (key && !(SDL_GetModState() & (KMOD_ALT | KMOD_CTRL)) && !helpscreen)
        {
            for (int i = itemon + 1; i < currentmenu->numitems; i++)
                if (((currentmenu == &LoadDef || currentmenu == &SaveDef)
                        && (key == '1' + i || toupper(savegamestrings[i][0]) == toupper(key)))
                    || (currentmenu->menuitems[i].text
                        && toupper(*currentmenu->menuitems[i].text[0]) == toupper(key)))
                {
                    if (currentmenu == &MainDef)
                    {
                        if ((i == load_game && !savegames) || (i == save_game
                            && (gamestate != GS_LEVEL || viewplayer->health <= 0)))
                            continue;
                    }
                    else if (currentmenu == &EpiDef)
                    {
                        if (i == ep5 && !sigil && sigil2)
                            continue;
                    }
                    else if (currentmenu == &OptionsDef && i == endgame
                        && gamestate != GS_LEVEL && gamestate != GS_INTERMISSION)
                        return true;
                    else if (currentmenu == &LoadDef && M_StringCompare(savegamestrings[i], s_EMPTYSTRING))
                        return true;
                    else if (currentmenu == &SaveDef && i == AUTOSAVESLOT)
                        continue;

                    if (itemon != i)
                        S_StartSound(NULL, sfx_pstop);

                    itemon = i;
                    currentmenu->change = true;

                    if (currentmenu == &EpiDef)
                    {
                        episode = itemon + 1;
                        M_SaveCVARs();
                        C_IntegerCVAROutputNoRepeat(stringize(episode), episode);
                    }
                    else if (currentmenu == &ExpDef)
                    {
                        expansion = itemon + 1;

                        if (!M_IsPlayingGame())
                            M_UpdateGameMissionFromExpansion();

                        M_SaveCVARs();
                        C_IntegerCVAROutputNoRepeat(stringize(expansion), expansion);
                    }
                    else if (currentmenu == &NewDef)
                    {
                        skilllevel = itemon + 1;
                        M_SaveCVARs();
                        C_IntegerCVAROutputNoRepeat(stringize(skilllevel), skilllevel);
                    }
                    else if (currentmenu == &SaveDef)
                        LoadDef.laston = (itemon == AUTOSAVESLOT ? load1 : itemon);
                    else if (currentmenu == &LoadDef)
                        SaveDef.laston = (itemon == AUTOSAVESLOT ? load1 : itemon);

                    return false;
                }

            for (int i = 0; i <= itemon; i++)
                if (((currentmenu == &LoadDef || currentmenu == &SaveDef)
                        && (key == '1' + i || toupper(savegamestrings[i][0]) == toupper(key)))
                    || (currentmenu->menuitems[i].text
                        && toupper(*currentmenu->menuitems[i].text[0]) == toupper(key)))
                {
                    if (currentmenu == &MainDef)
                    {
                        if ((i == load_game && !savegames) || (i == save_game
                            && (gamestate != GS_LEVEL || viewplayer->health <= 0)))
                            continue;
                    }
                    else if (currentmenu == &EpiDef)
                    {
                        if (i == ep5 && !sigil && sigil2)
                            continue;
                    }
                    else if (currentmenu == &OptionsDef && i == endgame
                        && gamestate != GS_LEVEL && gamestate != GS_INTERMISSION)
                        return true;
                    else if (currentmenu == &LoadDef && M_StringCompare(savegamestrings[i], s_EMPTYSTRING))
                        return true;
                    else if (currentmenu == &SaveDef && i == AUTOSAVESLOT)
                        continue;

                    if (itemon != i)
                        S_StartSound(NULL, sfx_pstop);

                    itemon = i;
                    currentmenu->change = true;

                    if (currentmenu == &EpiDef)
                    {
                        episode = itemon + 1;
                        M_SaveCVARs();
                        C_IntegerCVAROutputNoRepeat(stringize(episode), episode);
                    }
                    else if (currentmenu == &ExpDef)
                    {
                        expansion = itemon + 1;

                        if (!M_IsPlayingGame())
                            M_UpdateGameMissionFromExpansion();

                        M_SaveCVARs();
                        C_IntegerCVAROutputNoRepeat(stringize(expansion), expansion);
                    }
                    else if (currentmenu == &NewDef)
                    {
                        skilllevel = itemon + 1;
                        M_SaveCVARs();
                        C_IntegerCVAROutputNoRepeat(stringize(skilllevel), skilllevel);
                    }
                    else if (currentmenu == &SaveDef)
                        LoadDef.laston = (itemon == AUTOSAVESLOT ? load1 : itemon);
                    else if (currentmenu == &LoadDef)
                        SaveDef.laston = (itemon == AUTOSAVESLOT ? load1 : itemon);

                    return false;
                }
        }
    }

    return false;
}

bool M_Responder(event_t *ev)
{
    bool    handled;

    if (helpscreen && (ev->type == ev_mousewheel
        || (ev->type == ev_mouse && (ev->data1 || ev->data2 || ev->data3))))
        usingcontroller = false;

    handled = M_HandleInput(ev);

    M_UpdateMenuPressFades();
    return handled;
}

//
// M_OpenMainMenu
//
void M_OpenMainMenu(void)
{
    // intro might call this repeatedly
    if (menuactive)
        return;

    menuactive = true;
    currentmenu = &MainDef;
    itemon = currentmenu->laston;

    if (joy_rumble_barrels || joy_rumble_damage || joy_rumble_fall || joy_rumble_pickup || joy_rumble_weapons)
    {
        restoredrumblestrength = idlechainsawrumblestrength;
        idlechainsawrumblestrength = 0;
        I_StopControllerRumble();
    }

    if (gamestate == GS_LEVEL)
    {
        viewplayer->fixedcolormap = 0;
        I_UpdateBlitFunc(false);

        if (vid_motionblur)
            I_SetMotionBlur(0);

        S_PauseSounds();

        if (menuspin)
        {
            playerangle = viewplayer->mo->angle;
            playerviewz = viewplayer->viewz;
            menuspinspeed = (smoothtransitions ? 0 : 512);

            playerpitch = viewplayer->pitch;
            viewplayer->pitch = MENUPITCH;
        }

        R_SetViewSize(r_screensize_max);

        if (menuspin)
            viewplayer->viewz = viewplayer->mo->floorz + MENUVIEWHEIGHT;

        I_RestoreMousePointerPosition();
    }

    S_LowerMusicVolume();
    D_FadeScreen(false);
    M_ResetHighlightFade();
}

//
// M_DrawNightmare
//
static void M_DrawNightmare(bool highlight)
{
    for (int y = 0; y < 20; y++)
        for (int x = 0; x < 124; x++)
            V_DrawPixel(NewDef.x + x, NewDef.y + OFFSET + 16 * nightmare + y,
                (int)nmare[y * 124 + x], highlight, true);

    currentmenu->menuitems[nightmare].x = NewDef.x + MAXWIDESCREENDELTA;
    currentmenu->menuitems[nightmare].y = NewDef.y + OFFSET + 16 * nightmare;
    currentmenu->menuitems[nightmare].width = 124;
    currentmenu->menuitems[nightmare].height = 20;
}

//
// M_DrawMenuElementFade
//
static void M_DrawMenuElementFade(void)
{
    const byte *tinttabsout[MENUELEMFADECOUNT + 1] =
    {
        NULL,
        tinttab80, tinttab70, tinttab60, tinttab50,
        tinttab40, tinttab30, tinttab20, tinttab10
    };

    const byte *tinttabsin[MENUELEMFADECOUNT + 1] =
    {
        NULL,
        tinttab20, tinttab30, tinttab40, tinttab50,
        tinttab60, tinttab70, tinttab80, tinttab90
    };

    const byte  *tinttabout = tinttabsout[menuitemfadecount];
    const byte  *tinttabin = tinttabsin[menuitemfadecount];
    const bool  drawoverlays = ((showclock || (vid_showfps && framespersecond)) && !takingcleancreenshot);

    if (drawoverlays)
        C_RestoreOverlays();

    for (int i = 0; i < SCREENAREA; i++)
        if (menuelemsnapshot[i] != menubgsnapshot[i])
            screens[0][i] = tinttabout[(screens[0][i] << 8) + menuelemsnapshot[i]];
        else if (screens[0][i] != menublurscreen[i])
            screens[0][i] = tinttabin[(menublurscreen[i] << 8) + screens[0][i]];

    if (drawoverlays)
        C_UpdateOverlays();
}

//
// M_Drawer
// Called after the view has been rendered,
// but before it has been blitted.
//
void M_Drawer(void)
{
    static short    x, y;
    static int      prevconsoleheight;
    bool            drawopenconsolehint;
    int             targetopenconsoleedgey = (M_CanDrawOpenConsoleEdge() ? 0 : -CONSOLEEDGEHEIGHT);
    const uint64_t  tics = I_GetTime();
    const bool      pendingskill = (pendingactivation && !pendingactivationmessage
                        && pendingactivationmenu == &NewDef && currentmenu == &NewDef);

    if (!windowfocused || !menuactive || messagetoprint || consoleactive)
        pressedmenu = NULL;

    if (pendingactivation && !pendingskill)
        pendingactivationdrawn = true;

    if (!menuhighlight || vanilla || !windowfocused || !menuactive || messagetoprint || consoleactive
        || currentmenu != pressedslider || (sliderinput == ev_controller && !M_SliderControllerHeld()))
        pressedslider = NULL;

    if (draggedslidermenu && !(draggedslidermenu == &OptionsDef && draggedslideritem == scrnsize))
        M_UpdateSliderDrag(true, I_GetMenuMouseX());

    if (!windowfocused || !messagetoprint || !quitmessagebuttons || consoleactive)
        pressedmessagebutton = -1;

    M_UpdateMenuPressFades();

    if (prevconsoleheight > 0 && !consoleheight && !consoledirection && M_CanDrawOpenConsoleEdge())
    {
        if (openconsoleedgey < 0)
            openconsoleedgey = CONSOLEEDGEY;

        openconsoleedgeanimtic = tics;
    }

    prevconsoleheight = consoleheight;

    if (showconsoleedgeonclose)
    {
        if (!consoleheight)
        {
            showconsoleedgeonclose = false;

            if (M_CanDrawOpenConsoleEdge())
            {
                if (openconsoleedgey < 0)
                    openconsoleedgey = CONSOLEEDGEY;

                openconsoleedgeanimtic = tics;
            }
        }
        else if (consoledirection > 0)
            showconsoleedgeonclose = false;
    }

    if ((draggingconsole || draggingconsoleedge) && !consoleheight)
    {
        targetopenconsoleedgey = BETWEEN(0, consoledragheight + CONSOLEEDGEY, CONSOLEEDGEY);
        openconsoleedgey = targetopenconsoleedgey;
    }

    if (openconsoleedgey != targetopenconsoleedgey)
    {
        if (!openconsoleedgeanimtic)
            openconsoleedgeanimtic = tics;

        if (tics > openconsoleedgeanimtic)
        {
            const int   step = MIN(ABS(targetopenconsoleedgey - openconsoleedgey),
                            (int)(tics - openconsoleedgeanimtic));

            if (step > 0)
            {
                openconsoleedgey += (targetopenconsoleedgey > openconsoleedgey ? step : -step);
                openconsoleedgeanimtic += step;
            }
        }
    }
    else
        openconsoleedgeanimtic = tics;

    drawopenconsolehint = (openconsoleedgey > -CONSOLEEDGEHEIGHT);

    if (consoleheight && !consoledirection && !(consoleoverlaymenu && menuactive))
        return;

    // Center string and print it.
    if (messagetoprint)
    {
        M_DrawMenuBackground();
        V_BeginMenuElements();
        M_DrawMessage(M_MessageTopY());

        if (quitmessagebuttons)
            M_DrawQuitMessageButtons();

        V_EndMenuElements(true);

        if (menuitemfadecount > 0 && smoothtransitions)
            M_DrawMenuElementFade();

        if (drawopenconsolehint)
            C_DrawConsoleEdge(openconsoleedgey);

        return;
    }

    if (!menuactive)
    {
        if (drawopenconsolehint)
            C_DrawConsoleEdge(openconsoleedgey);

        helpscreen = false;
        palettescreen = false;
        return;
    }

    V_BeginMenuElements();

    if (currentmenu->routine)
        currentmenu->routine(); // call draw routine

    // DRAW MENU
    x = currentmenu->x;
    y = currentmenu->y;

    if (currentmenu != &HelpDef && currentmenu != &PaletteDef)
    {
        // DRAW SKULL
        const char  *skullname[] = { "M_SKULL1", "M_SKULL2" };
        patch_t     *skullpatch = W_CacheLumpName(skullname[whichskull]);

        if (currentmenu == &LoadDef || currentmenu == &SaveDef)
        {
            if (currentmenu == &LoadDef)
            {
                const int   old = itemon;

                while (itemon != AUTOSAVESLOT && M_StringCompare(savegamestrings[itemon], s_EMPTYSTRING))
                    itemon = (itemon == load1 ? currentmenu->numitems - 1 : itemon - 1);

                if (itemon != old)
                    LoadDef.laston = itemon;
            }

            if (M_SKULL1)
                M_DrawPatchWithShadow(x - 43, M_SaveMenuSlotY(itemon) - (chex ? 7 : 8), skullpatch, true);
            else
                M_DrawPatchWithShadow(x - 37, M_SaveMenuSlotY(itemon) - 7, skullpatch, true);
        }
        else
        {
            const int   max = currentmenu->numitems;
            int         item = itemon;
            int         widest = 0;
            int         yy;

            if (currentmenu == &OptionsDef)
            {
                if (item == endgame && gamestate != GS_LEVEL && gamestate != GS_INTERMISSION)
                    item++;
                else if (item == option_empty1 || item == option_empty2)
                    item--;
            }
            else if (currentmenu == &SoundDef && (item == sound_empty1 || item == sound_empty2))
                item--;

            if (M_SKULL1)
            {
                yy = y + item * (LINEHEIGHT - 1) - (chex || REKKR ? 4 : 5);

                if (currentmenu != &MainDef || titleheight < VANILLAHEIGHT)
                    yy += OFFSET;

                M_DrawPatchWithShadow((REKKR && currentmenu == &EpiDef ? x : x - 30), yy, skullpatch, true);
            }
            else
            {
                yy = y + item * (LINEHEIGHT - 1) - 3;

                if (currentmenu != &MainDef || titleheight < VANILLAHEIGHT)
                    yy += OFFSET;

                M_DrawPatchWithShadow(x - 26, yy, skullpatch, true);
            }

            for (int i = 0; i < max; i++)
            {
                const int   fade = M_GetMenuItemHighlightFade(currentmenu, i);
                const bool  highlight = (fade > 0);

                M_SetMenuItemHighlight(currentmenu, i, fade);

                if (currentmenu->menuitems[i].routine)
                {
                    const char  *name = currentmenu->menuitems[i].name;
                    char        **text = currentmenu->menuitems[i].text;

                    if (M_StringCompare(name, "M_NMARE"))
                    {
                        if (M_NMARE)
                        {
                            patch_t *patch = W_CacheLumpName(name);

                            M_DrawPatchWithShadow(x, y + OFFSET, patch, highlight);
                            currentmenu->menuitems[i].x = x - LITTLESHORT(patch->leftoffset) + MAXWIDESCREENDELTA;
                            currentmenu->menuitems[i].y = y - LITTLESHORT(patch->topoffset) + OFFSET;
                            widest = MAX(widest, LITTLESHORT(patch->width));
                            currentmenu->menuitems[i].height = LITTLESHORT(patch->height);
                        }
                        else
                        {
                            M_DrawNightmare(highlight);
                            widest = MAX(widest, currentmenu->menuitems[nightmare].width);
                        }
                    }
                    else if (M_StringCompare(name, "M_MSENS") && (!M_MSENS || DBIGFONT) && usingcontroller)
                    {
                        M_DrawString(x, y + OFFSET, s_M_CONTROLLERSENSITIVITY, highlight, true);
                        widest = MAX(widest, M_BigStringWidth(s_M_CONTROLLERSENSITIVITY));

                        currentmenu->menuitems[i].x = x + MAXWIDESCREENDELTA;
                        currentmenu->menuitems[i].y = y + OFFSET;
                        currentmenu->menuitems[i].height = LINEHEIGHT - 1;
                    }
                    else if (M_StringCompare(name, "M_EPI6") && sigil2)
                    {
                        patch_t *patch = W_CacheLastLumpName(name);

                        M_DrawPatchWithShadow(x, y + OFFSET, patch, highlight);
                        currentmenu->menuitems[i].x = x - LITTLESHORT(patch->leftoffset) + MAXWIDESCREENDELTA;
                        currentmenu->menuitems[i].y = y - LITTLESHORT(patch->topoffset) + OFFSET;
                        widest = MAX(widest, LITTLESHORT(patch->width));
                        currentmenu->menuitems[i].height = LITTLESHORT(patch->height);
                    }
                    else if ((W_CheckNumForName(name) < 0 && **text) || (M_StringCompare(name, "M_EPI5") && sigil2))
                    {
                        int width = M_BigStringWidth(*text);

                        M_DrawString(x, y + OFFSET, *text, highlight, true);
                        currentmenu->menuitems[i].x = x + MAXWIDESCREENDELTA;
                        currentmenu->menuitems[i].y = y + OFFSET;

                        if (currentmenu == &OptionsDef)
                        {
                            if (i == msgs)
                            {
                                width += SPACEWIDTH;

                                if (M_MSGON)
                                {
                                    const patch_t   *on = W_CacheLumpName("M_MSGON");
                                    const patch_t   *off = W_CacheLumpName("M_MSGOFF");

                                    width += LITTLESHORT(MAX(on->width, off->width));
                                }
                                else
                                    width += MAX(M_BigStringWidth(s_M_ON), M_BigStringWidth(s_M_OFF));
                            }
                            else if (i == detail)
                            {
                                width += SPACEWIDTH;

                                if (M_GDLOW)
                                {
                                    const patch_t   *high = W_CacheLumpName("M_GDHIGH");
                                    const patch_t   *low = W_CacheLumpName("M_GDLOW");

                                    width += LITTLESHORT(MAX(high->width, low->width));
                                }
                                else
                                    width += MAX(M_BigStringWidth(s_M_HIGH), M_BigStringWidth(s_M_LOW));
                            }
                            else
                                width = M_BigStringWidth(*text);
                        }

                        widest = MAX(widest, width);
                        currentmenu->menuitems[i].height = LINEHEIGHT - 1;
                    }
                    else if (W_GetNumLumps(name) > 1 || lumpinfo[W_GetNumForName(name)]->wadfile->type == PWAD)
                    {
                        patch_t *patch = W_CacheLumpName(name);
                        int     width = LITTLESHORT(patch->width);

                        if (eviternity)
                            patch->leftoffset = 0;

                        if (FREEDOOM)
                            patch->topoffset = 0;

                        M_DrawPatchWithShadow(x, y + OFFSET, patch, highlight);
                        currentmenu->menuitems[i].x = x + MAXWIDESCREENDELTA;
                        currentmenu->menuitems[i].y = y + OFFSET;

                        if (currentmenu == &OptionsDef)
                        {
                            if (i == msgs)
                            {
                                width += SPACEWIDTH;

                                if (M_MSGON)
                                {
                                    const patch_t   *on = W_CacheLumpName("M_MSGON");
                                    const patch_t   *off = W_CacheLumpName("M_MSGOFF");

                                    width += LITTLESHORT(MAX(on->width, off->width));

                                    if (REKKR)
                                        width -= 26;
                                }
                                else
                                    width += MAX(M_BigStringWidth(s_M_ON), M_BigStringWidth(s_M_OFF));
                            }
                            else if (i == detail)
                            {
                                width += SPACEWIDTH;

                                if (M_GDLOW)
                                {
                                    const patch_t   *high = W_CacheLumpName("M_GDHIGH");
                                    const patch_t   *low = W_CacheLumpName("M_GDLOW");

                                    width += LITTLESHORT(MAX(high->width, low->width));

                                    if (REKKR)
                                        width -= 26;
                                }
                                else
                                    width += MAX(M_BigStringWidth(s_M_HIGH), M_BigStringWidth(s_M_LOW));
                            }
                            else
                                width = M_BigStringWidth(*text);
                        }

                        widest = MAX(widest, width);
                        currentmenu->menuitems[i].height = LITTLESHORT(patch->height);
                    }
                    else if (**text)
                    {
                        int width = M_BigStringWidth(*text) + 1;

                        yy = y;

                        if (currentmenu != &MainDef || titleheight < VANILLAHEIGHT)
                            yy += OFFSET;

                        M_DrawString(x, yy, *text, highlight, true);
                        currentmenu->menuitems[i].x = x + MAXWIDESCREENDELTA;
                        currentmenu->menuitems[i].y = yy;

                        if (currentmenu == &OptionsDef)
                        {
                            if (i == msgs)
                            {
                                width += SPACEWIDTH;

                                if (M_MSGON)
                                {
                                    const patch_t   *on = W_CacheLumpName("M_MSGON");
                                    const patch_t   *off = W_CacheLumpName("M_MSGOFF");

                                    width += LITTLESHORT(MAX(on->width, off->width));
                                }
                                else
                                    width += MAX(M_BigStringWidth(s_M_ON), M_BigStringWidth(s_M_OFF));
                            }
                            else if (i == detail)
                            {
                                width += SPACEWIDTH;

                                if (M_GDLOW)
                                {
                                    const patch_t   *high = W_CacheLumpName("M_GDHIGH");
                                    const patch_t   *low = W_CacheLumpName("M_GDLOW");

                                    width += LITTLESHORT(MAX(high->width, low->width));
                                }
                                else
                                    width += MAX(M_BigStringWidth(s_M_HIGH), M_BigStringWidth(s_M_LOW));
                            }
                            else
                                width = M_BigStringWidth(*text);
                        }

                        widest = MAX(widest, width);
                        currentmenu->menuitems[i].height = LINEHEIGHT - 1;
                    }
                }
                else if (currentmenu->menuitems[i].status == -1)
                {
                    currentmenu->menuitems[i].x = x + MAXWIDESCREENDELTA;
                    currentmenu->menuitems[i].y = y + OFFSET;
                    currentmenu->menuitems[i].height = LINEHEIGHT - 1;
                }

                y += LINEHEIGHT - 1;
                V_SetMenuHighlightFade(100);
            }

            for (int i = 0; i < max; i++)
                currentmenu->menuitems[i].width = widest;
        }
    }

    V_EndMenuElements(true);

    if (menuitemfadecount > 0 && smoothtransitions)
        M_DrawMenuElementFade();
    else if (pendingskill && !menuitempressfade.amount && !fadecount)
        pendingactivationdrawn = true;

    if (drawopenconsolehint)
        C_DrawConsoleEdge(openconsoleedgey);
}

void M_ReopenAutomap(void)
{
    if (reopenautomap && gamestate == GS_LEVEL && !menuactive && !messagetoprint && !paused)
    {
        reopenautomap = false;

        if (!automapactive)
        {
            AM_Start(true);
            viewactive = false;
        }
    }
}

//
// M_CloseMenu
//
void M_CloseMenu(void)
{
    menucloseheld = false;
    pressedmenu = NULL;
    pressedslider = NULL;

    if (!menuactive)
        return;

    pendingactivation = false;
    menuactive = false;
    menublurtic = -1;
    menuitemfadecount = 0;
    menuspindirection = ((M_BigRandom() & 1) ? 1 : -1);

    if (joy_rumble_damage || joy_rumble_barrels || joy_rumble_weapons)
    {
        idlechainsawrumblestrength = restoredrumblestrength;
        I_ControllerRumble(idlechainsawrumblestrength, idlechainsawrumblestrength);
    }

    if (gamestate == GS_LEVEL)
    {
        if (menuspin)
        {
            viewplayer->mo->angle = playerangle;
            viewplayer->pitch = playerpitch;
            viewplayer->viewz = playerviewz;
        }

        if (!helpscreen)
        {
            ST_SetScreenSize(r_screensize, r_screensize, false, true);
            R_SetViewSize(r_screensize);
        }

        AM_SetAutomapSize(r_screensize);
        M_ReopenAutomap();
    }

    S_RestoreMusicVolume();

    if (!consoleactive)
        S_ResumeSounds();

    I_SaveMousePointerPosition();
    usingmouse = false;
}

//
// M_SetupNextMenu
//
static void M_SetupNextMenu(menu_t *menudef)
{
    pressedmenu = NULL;
    pressedslider = NULL;
    M_StartMenuElementFade();
    currentmenu = menudef;
    itemon = currentmenu->laston;
    whichskull = 0;
    M_ResetHighlightFade();
}

//
// M_Ticker
//
void M_Ticker(void)
{
    if (pendingactivation)
    {
        if (!windowfocused || consoleactive
            || (pendingactivationmessage ? !messagetoprint || !messagebuttonsactive :
                !menuactive || messagetoprint || currentmenu != pendingactivationmenu
                || itemon != pendingactivationitem))
            pendingactivation = false;
        else if (pendingactivationdrawn && I_GetTime() >= pendingactivationtic)
        {
            event_t ev = pendingactivationevent;

            pendingactivation = false;
            pendingactivationfiring = true;
            M_Responder(&ev);
            pendingactivationfiring = false;
        }
    }

    if (!menuactive)
        return;

    if (menucloseheld)
    {
        if (!windowfocused || consoleactive || (consoleoverlaymenu && consoleheight)
            || messagetoprint || savestringenter || paused || keydown != KEY_ESCAPE)
            menucloseheld = false;
        else if (I_GetTimeMS() - menuclosekeydowntime >= MENUCLOSEHOLDTHRESHOLD)
        {
            if (gamemode != shareware || currentmenu != &EpiDef)
                currentmenu->laston = itemon;

            functionkey = 0;
            M_CloseMenu();
            S_StartSound(NULL, sfx_swtchx);
            controllerbuttons = 0;
            firstevent = true;
            D_FadeScreen(false);

            if (helpscreen)
                R_SetViewSize(r_screensize);
        }
    }

    if (windowfocused)
    {
        M_TickMessageButtonHighlightFade();

        if (previousitem != -1)
        {
            menuhighlightfade = MIN(menuhighlightfade + MENUHIGHLIGHTFADESTEP, 100);

            if (menuhighlightfade >= 100)
                previousitem = -1;
        }

        if (menuitemfadecount > 0)
            menuitemfadecount--;

        if (savestringenter)
        {
            if (skullanimcounter > 0)
                skullanimcounter--;
            else
                whichskull = 0;

            if (--caretwait <= 0)
            {
                caretwait = CARETANIMCOUNT;
                showcaret = !showcaret;
            }
        }
        else if (consoleoverlaymenu && consoleheight)
        {
            if (skullanimcounter > 0)
                skullanimcounter--;
            else
                whichskull = 0;
        }
        else if (--skullanimcounter <= 0)
        {
            whichskull ^= 1;
            skullanimcounter = SKULLANIMCOUNT;
        }
    }
}

//
// M_Init
//
void M_Init(void)
{
    patch_t *fontpatch;

    M_BigSeed((unsigned int)time(NULL));

    currentmenu = &MainDef;
    menuactive = false;
    itemon = currentmenu->laston;
    previousmenu = NULL;
    skullanimcounter = SKULLANIMCOUNT;
    caretwait = CARETANIMCOUNT;
    messagetoprint = false;
    messagestring = NULL;
    messagelastmenuactive = false;
    quicksaveslot = -1;
    menuspindirection = ((M_BigRandom() & 1) ? 1 : -1);
    menuborder = W_CacheLastLumpName("DRBORDER");
    useresourcetitle = W_NoPWADsLoaded();
    titleheight = LITTLESHORT(((patch_t *)(useresourcetitle ? W_CacheLumpNameFromResourceWAD("M_DOOM") :
        W_CacheLumpName("M_DOOM")))->height);

    fontpatch = W_CacheLumpName("STCFN065");
    caretcolor = tinttab15[FindBrightDominantColor(fontpatch)];
    caretbordercolor = tinttab15[FindDarkDominantColor(fontpatch)];

    if (autostart)
    {
        episode = startepisode;
        skilllevel = startskill + 1;
    }

    if (gamemode != shareware)
        EpiDef.laston = episode - 1;

    M_StringCopy(ExpansionMenu[ex1].name, "M_EPI1", sizeof(ExpansionMenu[ex1].name));
    ExpansionMenu[ex1].text = &s_M_EXPANSION1;

    if (nerve)
    {
        M_StringCopy(ExpansionMenu[ex2].name, "M_EPI2", sizeof(ExpansionMenu[ex2].name));
        ExpansionMenu[ex2].text = &s_M_EXPANSION2;
    }
    else
    {
        M_StringCopy(ExpansionMenu[ex2].name, "M_EPI3", sizeof(ExpansionMenu[ex2].name));
        ExpansionMenu[ex2].text = &s_M_EXPANSION3;
    }

    M_StringCopy(ExpansionMenu[ex3].name, "M_EPI3", sizeof(ExpansionMenu[ex3].name));
    ExpansionMenu[ex3].text = &s_M_EXPANSION3;

    ExpDef.laston = expansion - 1;
    NewDef.laston = skilllevel - 1;
    SaveDef.laston = LoadDef.laston = savegame;

    if (SaveDef.laston <= AUTOSAVESLOT)
        SaveDef.laston = LoadDef.laston = load1;
    else if (SaveDef.laston >= load_end)
        SaveDef.laston = LoadDef.laston = load_end - 1;

    if (!*savegamestrings[SaveDef.laston])
        while (SaveDef.laston > AUTOSAVESLOT && !*savegamestrings[SaveDef.laston])
            SaveDef.laston--;

    if (SaveDef.laston <= AUTOSAVESLOT)
        SaveDef.laston = load1;

    OptionsDef.laston = msgs;

    if (W_CheckNumForName("M_CONSOL") < 0 && W_GetNumLumps("M_SVOL") > 1 && M_OPTTTL && !DBIGFONT)
    {
        OptionsDef.numitems--;
        OptionsDef.y = 37;
    }

    M_ReadSaveStrings();

    if (chex)
    {
        MainDef.x += 20;
        NewDef.prevmenu = &MainDef;
    }
    else if (gamemode == commercial)
    {
        ExpDef.numitems = (masterlevels ? (nerve ? 3 : 2) : (nerve ? 2 : 1));
        NewDef.prevmenu = (nerve || masterlevels ? &ExpDef : &MainDef);
    }
    else if (gamemode == registered)
        EpiDef.numitems = 3;
    else if (gamemode == retail && sigil2)
        EpiDef.numitems = 6;
    else if (gamemode == retail && sigil)
        EpiDef.numitems = 5;
    else
        EpiDef.numitems = 4;

    if (EpiDef.laston >= EpiDef.numitems)
    {
        EpiDef.laston = 0;
        episode = 1;
        M_SaveCVARs();
    }
    else if (EpiDef.laston == ep5 && !sigil && sigil2)
    {
        EpiDef.laston = 5;
        episode = 6;
        M_SaveCVARs();
    }

    if (ExpDef.laston >= ExpDef.numitems)
    {
        ExpDef.laston = 0;
        expansion = 1;
        M_SaveCVARs();
    }

    if (M_StringCompare(s_EMPTYSTRING, "null data"))
        s_EMPTYSTRING = "-";

    if (DBIGFONT)
    {
        int         lump = W_CheckNumForName("DBIGFONT");
        wadfile_t   *wadfile = lumpinfo[lump]->wadfile;

        if (M_LoadFON2(W_CacheLumpNum(lump), W_LumpLength(lump)))
            C_Output("The " BOLD("DBIGFONT") " lump in the %s " BOLD("%s") " is being used in the menu.",
                (wadfile->type == IWAD ? "IWAD" : "PWAD"), wadfile->path);
    }
}
