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

#if defined(_WIN32)
#include <Windows.h>
#endif

#include "SDL.h"

#include "doomtype.h"

// Screen width and height.
#define VANILLAWIDTH        320
#define VANILLAHEIGHT       200

#define ACTUALVANILLAHEIGHT (VANILLAHEIGHT * 6 / 5)
#define ACTUALHEIGHT        (ACTUALVANILLAHEIGHT * 2)

#define VANILLASBARHEIGHT   32
#define SBARHEIGHT          (VANILLASBARHEIGHT * 2)

#define WIDEVANILLAWIDTH    (ACTUALVANILLAHEIGHT * 16 / 9)

#define NONWIDEWIDTH        (VANILLAWIDTH * 2)
#define SPLASHWIDTH         1712
#define SPLASHHEIGHT        (VANILLAHEIGHT * 4)
#define SPLASHACTUALHEIGHT  (SPLASHHEIGHT * 6 / 5)
#define NONWIDEASPECTRATIO  (4.0 / 3.0)

#define MAXWIDTH            (NONWIDEWIDTH * 6)
#define MAXHEIGHT           ((VANILLAHEIGHT + 1) * 4)
#define MAXSCREENAREA       (MAXWIDTH * MAXHEIGHT)

#define MAXWIDEFOVDELTA     32.0

#define MAXMOUSEBUTTONS     8

#define MAXWINDOWDIMENSION  16384

#define GAMMALEVELS         21

#define PILLARBOXANIMTIME   250

bool MouseShouldBeGrabbed(void);
void I_InitKeyboard(void);
void I_ShutdownKeyboard(void);
bool GetCapsLockState(void);

#if defined(_WIN32)
void ToggleCapsLockState(void);
void I_BeginFadeToDesktop(void);
void I_FadeToDesktop(void);
#elif defined(X11)
void SetCapsLockState(bool enabled);
#endif

// Called by D_DoomLoop,
// called before processing each tic in a frame.
// Quick synchronous operations are performed here.
// Can call D_PostEvent.
void I_StartTic(void);

// Called by D_DoomMain,
// determines the hardware configuration
// and sets up the video mode
void I_InitGraphics(void);
void I_RestartGraphics(const bool recreatewindow);
void I_CapFPS(const int cap);
void I_ResetFPSCounter(void);
void I_ResumeFPSCounter(void);

void I_SaveMousePointerPosition(void);
void I_RestoreMousePointerPosition(void);

void GetWindowPosition(void);
bool ParseWindowSize(const char *size, int *width, int *height);
void GetWindowSize(void);
int I_GetMenuMouseX(void);
int I_GetMenuMouseY(void);
void GetScreenResolution(void);

// Takes full 8 bit values.
void I_SetPalette(const byte *playpal);
void I_SetExternalAutomapPalette(void);

void I_UpdateBlitFunc(const bool shaking);
void I_StartPillarboxAnimation(bool expanding);
void I_CompletePillarboxTransition(void);
bool I_GetWidescreenTarget(void);
int I_GetOverlayTextX(void);
bool I_CreateExternalAutomap(void);
void I_DestroyExternalAutomap(void);

void I_ToggleFullscreen(const bool output);
void I_UpdateColors(void);
void I_SetMotionBlur(const int percent);

void I_SetGamma(const float value);
const char *I_FormatGamma(const float value, char *buffer, const int size);

bool keystate(const int key);

#if defined(_WIN32)
extern void (*I_WindowResizeBlit)(void);
#endif

extern void (*I_Blit_NearestLinear_Splash)(void);

extern void (*blitfunc)(void);
extern void (*mapblitfunc)(void);
void I_RenderPresent(void);

extern int          SCREENWIDTH;
extern int          SCREENHEIGHT;
extern int          SCREENAREA;
extern int          WIDESCREENDELTA;
extern int          MAXWIDESCREENDELTA;
extern double       WIDEFOVDELTA;

extern bool         nowidescreen;
extern bool         vid_widescreen_copy;
extern char         *vid_scalefilter_copy;

extern int          shakedamage;

extern int          MAPWIDTH;
extern int          MAPHEIGHT;
extern int          MAPAREA;
extern int          MAPBOTTOM;

extern bool         sendpause;
extern bool         waspaused;

extern int          keydown;
extern int          keydown2;

extern bool         nokeyevent;

extern int          gammaindex;
extern const float  gammalevels[GAMMALEVELS];
extern float        brightness;

extern int          windowx;
extern int          windowy;
extern int          windowheight;
extern int          windowwidth;
extern int          windowborderwidth;
extern int          windowborderheight;

extern bool         usingcontroller;
extern bool         usingmouse;
extern bool         windowfocused;
extern int          currentmousepointerx;

extern SDL_Window   *window;

extern SDL_Window   *mapwindow;
extern byte         *mapscreen;
extern SDL_Color    palettecolors[256];

extern bool         animatingpillarboxes;
extern bool         keepwidescreenduringanim;
extern byte         *PLAYPAL;

extern bool         altdown;

extern int          framespersecond;
extern int          refreshrate;
extern bool         fpssamplepending;
extern uint64_t     starttime;
extern uint64_t     performancecounter;
extern uint64_t     performancefrequency;
extern int          framecount;
