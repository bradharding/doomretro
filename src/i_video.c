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

#include <math.h>

#if defined(X11)
#include <X11/Xlib.h>
#include <X11/XKBlib.h>
#endif

#include "am_map.h"
#include "c_cmds.h"
#include "c_console.h"
#include "d_deh.h"
#include "d_main.h"
#include "doomkeys.h"
#include "doomstat.h"
#include "g_game.h"
#include "hu_stuff.h"
#include "i_colors.h"
#include "i_system.h"
#include "i_timer.h"
#include "m_cheat.h"
#include "m_config.h"
#include "m_menu.h"
#include "m_misc.h"
#include "m_random.h"
#include "s_sound.h"
#include "st_stuff.h"
#include "v_screenshots.h"
#include "v_video.h"
#include "version.h"
#include "w_wad.h"

#if defined(_WIN32)
void I_InitWindows(void);
#endif

int                 SCREENWIDTH;
int                 SCREENHEIGHT = VANILLAHEIGHT * 2;
int                 SCREENAREA;
int                 WIDESCREENDELTA;
int                 MAXWIDESCREENDELTA;
double              WIDEFOVDELTA;

static int          WIDESCREENWIDTH;

bool                nowidescreen = false;
bool                vid_widescreen_copy;
char                *vid_scalefilter_copy;

int                 MAPWIDTH;
int                 MAPHEIGHT = VANILLAHEIGHT * 2;
int                 MAPAREA;
int                 MAPBOTTOM;

static bool         manuallypositioning;

SDL_Window          *window = NULL;
static unsigned int windowid;
static SDL_Renderer *renderer = NULL;
static SDL_Texture  *texture;
static SDL_Texture  *texture_upscaled;
static SDL_Surface  *surface;
static SDL_Surface  *buffer;
static bool         directtextureupload;
static SDL_Palette  *palette;
SDL_Color           palettecolors[256];
byte                *PLAYPAL;

byte                *mapscreen;
SDL_Window          *mapwindow = NULL;
static SDL_Renderer *maprenderer;
static SDL_Texture  *maptexture;
static SDL_Texture  *maptexture_upscaled;
static SDL_Surface  *mapsurface;
static SDL_Surface  *mapbuffer;
static bool         directmaptextureupload;
static SDL_Palette  *mappalette;

static bool         nearestlinear;
static int          upscaledwidth;
static int          upscaledheight;

static bool         software;

bool                animatingpillarboxes = false;
bool                keepwidescreenduringanim = false;
static bool         drawpillarboxes = false;
static int          leftpillarwidth = 0;
static int          rightpillarxoffset = 0;
static bool         expandingpillarboxes = false;
static uint64_t     pillarboxanimstart = 0;
static int          pillarboxanimfrom = 0;
static int          pillarboxanimto = 0;
static bool         needsmoderestart = false;

static int          displayindex;
static int          numdisplays;
static SDL_Rect     displays[vid_display_max];

static int          mousepointerx;
static int          mousepointery;
int                 currentmousepointerx;

// Bit mask of mouse button state
static unsigned int mousebuttonstate;

static const int buttons[MAXMOUSEBUTTONS + 1] =
{
    0x0000, 0x0001, 0x0004, 0x0002, 0x0008, 0x0010, 0x0020, 0x0040, 0x0080
};

// Fullscreen width and height
static int          screenwidth;
static int          screenheight;

// Window width and height
int                 windowwidth;
int                 windowheight;

int                 windowx;
int                 windowy;

static int          displaywidth;
static int          displayheight;

bool                usingcontroller = false;
bool                usingmouse = false;
bool                windowfocused = true;

int                 keydown = 0;
int                 keydown2 = 0;
bool                nokeyevent = false;

static bool         keys[NUMKEYS];
static bool         processingevents;
static bool         pendinggraphicsrestart;
static bool         pendingrecreatewindow;

static byte         gammatable[GAMMALEVELS][256];

const float gammalevels[GAMMALEVELS] =
{
    // Darker
    0.50f, 0.55f, 0.60f, 0.65f, 0.70f, 0.75f, 0.80f, 0.85f, 0.90f, 0.95f,

    // No gamma correction
    1.0f,

    // Lighter
    1.10f, 1.20f, 1.30f, 1.40f, 1.50f, 1.60f, 1.70f, 1.80f, 1.90f, 2.0f
};

int                 gammaindex;

static SDL_Rect     src_rect;
static SDL_Rect     dest_rect;
static SDL_Rect     map_rect;

int                 framespersecond = 0;
int                 refreshrate;

static bool         capslock;
static bool         startupcapslock;
static bool         startupcapslockset;

int                 windowborderwidth = 0;
int                 windowborderheight = 0;

const int           translatekey[] = SCANCODE_TO_KEYS_ARRAY;

static void I_GetScreenDimensions(void);

bool MouseShouldBeGrabbed(void)
{
    // if the window doesn't have focus, never grab it
    if (!windowfocused)
        return false;

    // if not fullscreen, only grab the mouse when not playing a game
    if (!vid_fullscreen)
        return (gamestate == GS_LEVEL && !menuactive && !consoleactive
            && !(messagetoprint && messagebuttonsactive) && (!automapactive || am_followmode));

    // grab the mouse when on the splash screen
    if (splashscreen)
        return true;

    return ((gamestate == GS_LEVEL && !menuactive && !consoleactive
        && !(messagetoprint && messagebuttonsactive) && (!automapactive || am_followmode))
        || !m_pointer || !usingmouse || usingcontroller);
}

static inline void SetShowCursor(const bool show)
{
    SDL_PumpEvents();
    SDL_ShowCursor(show);
    SDL_SetRelativeMouseMode(!show);
    SDL_GetRelativeMouseState(NULL, NULL);
}

bool keystate(const int key)
{
    const uint8_t   *state = SDL_GetKeyboardState(NULL);

    return state[SDL_GetScancodeFromKey(key)];
}

#if defined(_WIN32)
void ToggleCapsLockState(void)
{
    keybd_event(VK_CAPITAL, 0x45, 0, (uintptr_t)0);
    keybd_event(VK_CAPITAL, 0x45, KEYEVENTF_KEYUP, (uintptr_t)0);
}
#elif defined(X11)
void SetCapsLockState(bool enabled)
{
    Display *display = XOpenDisplay(0);

    XkbLockModifiers(display, XkbUseCoreKbd, 2, enabled * 2);
    XFlush(display);
    XCloseDisplay(display);
}
#endif

bool GetCapsLockState(void)
{
#if defined(_WIN32)
    return (GetKeyState(VK_CAPITAL) & 0xFFFF);
#else
    return (SDL_GetModState() & KMOD_CAPS);
#endif
}

#if defined(_WIN32)
static HWND transitionfadeoverlay;
static ATOM transitionfadeclass;
static int  transitioncursorhidecount;
static bool transitionhidecursor;

static LRESULT CALLBACK I_TransitionFadeWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    if (msg == WM_PAINT)
    {
        PAINTSTRUCT ps;
        HDC         dc = BeginPaint(hwnd, &ps);

        FillRect(dc, &ps.rcPaint, (HBRUSH)GetStockObject(BLACK_BRUSH));
        EndPaint(hwnd, &ps);
        return 0;
    }
    else if (msg == WM_ERASEBKGND)
        return true;
    else if (msg == WM_SETCURSOR && transitionhidecursor)
    {
        SetCursor(NULL);
        return true;
    }

    return DefWindowProc(hwnd, msg, wParam, lParam);
}

static void I_PumpTransitionFadeMessages(void)
{
    MSG msg;

    while (transitionfadeoverlay && PeekMessage(&msg, transitionfadeoverlay, 0, 0, PM_REMOVE))
    {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }
}

static bool I_CreateTransitionFadeOverlay(BYTE alpha)
{
    const int       x = GetSystemMetrics(SM_XVIRTUALSCREEN);
    const int       y = GetSystemMetrics(SM_YVIRTUALSCREEN);
    const int       width = GetSystemMetrics(SM_CXVIRTUALSCREEN);
    const int       height = GetSystemMetrics(SM_CYVIRTUALSCREEN);
    const HINSTANCE instance = GetModuleHandle(NULL);

    if (!vid_fullscreen || !vid_borderlesswindow || !smoothtransitions)
        return false;

    if (!width || !height)
        return false;

    if (!transitionfadeclass)
    {
        WNDCLASS    wc = { 0 };

        wc.hInstance = instance;
        wc.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH);
        wc.hCursor = LoadCursor(NULL, IDC_ARROW);
        wc.lpfnWndProc = I_TransitionFadeWndProc;
        wc.lpszClassName = DOOMRETRO_NAME;

        if (!(transitionfadeclass = RegisterClass(&wc)))
            return false;
    }

    if (!transitionfadeoverlay)
        transitionfadeoverlay = CreateWindowEx((WS_EX_LAYERED | WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE),
            DOOMRETRO_NAME, NULL, WS_POPUP, x, y, width, height, NULL, NULL, instance, NULL);

    if (!transitionfadeoverlay)
        return false;

    SetLayeredWindowAttributes(transitionfadeoverlay, 0, alpha, LWA_ALPHA);
    ShowWindow(transitionfadeoverlay, SW_SHOWNOACTIVATE);
    RedrawWindow(transitionfadeoverlay, NULL, NULL, (RDW_ERASE | RDW_INVALIDATE | RDW_UPDATENOW));

    return true;
}

static void I_FadeTransitionOverlay(BYTE from, BYTE to)
{
    static const int    duration = 350;
    static const int    interval = 16;
    const int           steps = MAX(1, duration / interval);

    if (!I_CreateTransitionFadeOverlay(from))
        return;

    for (int i = 0; i <= steps; i++)
    {
        SetLayeredWindowAttributes(transitionfadeoverlay, 0, (BYTE)(from + (to - from) * i / steps),
            LWA_ALPHA);
        I_PumpTransitionFadeMessages();

        if (i < steps)
            Sleep(interval);
    }
}

static void I_BeginStartupFade(void)
{
    transitionhidecursor = true;
    I_FadeTransitionOverlay(0, 255);
}

void I_BeginFadeToDesktop(void)
{
    if (!smoothtransitions || transitioncursorhidecount)
        return;

    transitionhidecursor = (SDL_ShowCursor(SDL_QUERY) == SDL_DISABLE);

    if (!I_CreateTransitionFadeOverlay(255) || !transitionhidecursor)
        return;

    do
        transitioncursorhidecount++;
    while (ShowCursor(FALSE) >= 0);
}

static void I_EndStartupFade(void)
{
    if (transitionfadeoverlay)
    {
        DestroyWindow(transitionfadeoverlay);
        transitionfadeoverlay = NULL;
    }
}

void I_FadeToDesktop(void)
{
    if (transitionfadeoverlay)
    {
        if (smoothtransitions)
            I_FadeTransitionOverlay(255, 0);

        I_EndStartupFade();
    }

    while (transitioncursorhidecount)
    {
        ShowCursor(TRUE);
        transitioncursorhidecount--;
    }
}
#endif

void I_ShutdownKeyboard(void)
{
#if defined(_WIN32)
    if (keyboardalwaysrun == KEY_CAPSLOCK && startupcapslockset && GetCapsLockState() != startupcapslock)
        ToggleCapsLockState();
#elif defined(X11)
    if (keyboardalwaysrun == KEY_CAPSLOCK && startupcapslockset)
        SetCapsLockState(startupcapslock);
#endif
}

bool    altdown = false;
bool    waspaused = false;

static const SDL_Scancode keypad[] =
{
    SDL_SCANCODE_KP_1,  SDL_SCANCODE_DOWN, SDL_SCANCODE_KP_3, SDL_SCANCODE_LEFT, SDL_SCANCODE_KP_5,
    SDL_SCANCODE_RIGHT, SDL_SCANCODE_KP_7, SDL_SCANCODE_UP,   SDL_SCANCODE_KP_9, SDL_SCANCODE_KP_0
};

static void I_GetEvent(void)
{
    SDL_Event   SDLEvent;
    SDL_Event   *Event = &SDLEvent;

    memset(&SDLEvent, 0, sizeof(SDLEvent));

    processingevents = true;
    SDL_PumpEvents();

    while (SDL_PollEvent(Event))
    {
        event_t     ev = { 0 };

#if !defined(_WIN32)
        static bool enterdown;
#endif

        switch (Event->type)
        {
            case SDL_KEYDOWN:
            {
                const SDL_Scancode  scancode = Event->key.keysym.scancode;

                if (nokeyevent)
                {
                    nokeyevent = false;
                    break;
                }

                if (scancode >= SDL_SCANCODE_KP_1 && scancode <= SDL_SCANCODE_KP_0
                    && !SDL_IsTextInputActive())
                    ev.data1 = translatekey[keypad[scancode - SDL_SCANCODE_KP_1]];
                else if (scancode >= SDL_SCANCODE_A && scancode <= SDL_SCANCODE_RALT)
                    ev.data1 = translatekey[scancode];

                ev.data2 = Event->key.keysym.sym;

                if (ev.data2 < SDLK_SPACE || ev.data2 > SDLK_z)
                    ev.data2 = 0;

                altdown = (Event->key.keysym.mod & KMOD_ALT);

                if (ev.data1)
                {
                    ev.type = ev_keydown;

                    if (altdown && ev.data1 == KEY_F4)
                        M_QuitResponse('y');

                    if (!isdigit(ev.data2))
                    {
                        idclev = false;
                        idmus = false;
                    }

                    if (idbehold && keys[ev.data2])
                    {
                        idbehold = false;
                        HU_ClearMessages();
                        C_Cheat(cheat_powerup[6].sequence);
                        C_Output(s_STSTR_BEHOLD);
                    }

#if !defined(_WIN32)
                    // Handle ALT+ENTER on non-Windows systems
                    if (altdown && ev.data1 == KEY_ENTER && !enterdown)
                    {
                        enterdown = true;
                        I_ToggleFullscreen(true);
                        processingevents = false;

                        return;
                    }
#endif

                    D_PostEvent(&ev);

                    if (gamestate != GS_LEVEL)
                        I_SaveMousePointerPosition();

                    usingmouse = false;
                    usingcontroller = false;
                }

                break;
            }

            case SDL_KEYUP:
            {
                const SDL_Scancode  scancode = Event->key.keysym.scancode;

                if (scancode >= SDL_SCANCODE_KP_1 && scancode <= SDL_SCANCODE_KP_0
                    && !SDL_IsTextInputActive())
                    ev.data1 = translatekey[keypad[scancode - SDL_SCANCODE_KP_1]];
                else if (scancode >= SDL_SCANCODE_A && scancode <= SDL_SCANCODE_RALT)
                    ev.data1 = translatekey[scancode];

                altdown = (Event->key.keysym.mod & KMOD_ALT);
                keydown = 0;
                keydown2 = 0;

#if !defined(_WIN32)
                // Handle ALT+ENTER on non-Windows systems
                if (ev.data1 == KEY_ENTER)
                    enterdown = false;
#endif

                if (ev.data1)
                {
                    ev.type = ev_keyup;
                    D_PostEvent(&ev);
                }

                break;
            }

            case SDL_MOUSEBUTTONDOWN:
            {
                const int   button = buttons[Event->button.button];

                idclev = false;
                idmus = false;

                if (idbehold)
                {
                    HU_ClearMessages();
                    idbehold = false;
                    C_Cheat(cheat_powerup[6].sequence);
                    C_Output(s_STSTR_BEHOLD);
                }

                mousebuttonstate |= button;

                if ((menuactive || consoleactive) && button == MOUSE_RIGHTBUTTON
                    && !draggingconsole && !draggingconsoleedge)
                    usingmouse = false;

                break;
            }

            case SDL_MOUSEBUTTONUP:
                keydown = 0;
                mousebuttonstate &= ~buttons[Event->button.button];
                break;

            case SDL_MOUSEWHEEL:
                keydown = 0;
                ev.type = ev_mousewheel;

                if (Event->wheel.direction == SDL_MOUSEWHEEL_FLIPPED)
                {
                    ev.data1 = -Event->wheel.x;
                    ev.data2 = -Event->wheel.y;
                }
                else
                {
                    ev.data1 = Event->wheel.x;
                    ev.data2 = Event->wheel.y;
                }

                if (menuactive || consoleactive)
                    usingmouse = false;

                D_PostEvent(&ev);
                break;

            case SDL_TEXTINPUT:
            {
                char    *text = (char *)SDL_iconv_utf8_ucs4(Event->text.text);

                if (text && text[0])
                    ev.data1 = text[0];
                else if (Event->text.text[0])
                    ev.data1 = Event->text.text[strlen(Event->text.text) - 1];

                ev.type = ev_textinput;
                D_PostEvent(&ev);

                if (text)
                    SDL_free(text);

                break;
            }

            case SDL_CONTROLLERDEVICEADDED:
                I_InitController();
                break;

#if SDL_VERSION_ATLEAST(2, 0, 14)
            case SDL_CONTROLLERSENSORUPDATE:
                I_ReadControllerSensor(&Event->csensor);
                break;
#endif

            case SDL_CONTROLLERDEVICEREMOVED:
                I_ShutdownControllerDevice(Event->cdevice.which);
                break;

            case SDL_QUIT:
                if (!quitting && !splashscreen)
                {
                    keydown = 0;
                    AM_CancelTextMark();
                    C_HideConsoleFast();

                    if (paused)
                    {
                        paused = false;
                        waspaused = true;
                    }

                    M_OpenMainMenu();
                    S_StartSound(NULL, sfx_swtchn);
                    M_QuitDOOM(0);
                }

                break;

            case SDL_WINDOWEVENT:
                if (Event->window.windowID == windowid)
                {
                    switch (Event->window.event)
                    {
                        case SDL_WINDOWEVENT_FOCUS_GAINED:
                            if (!windowfocused)
                            {
                                windowfocused = true;
                                paused = false;
                                S_ResumeMusic();

                                if (!mapwindow)
                                    S_StartSound(NULL, sfx_swtchx);

                                I_InitKeyboard();
                                M_ReopenAutomap();
                            }

                            break;

                        case SDL_WINDOWEVENT_FOCUS_LOST:
                        case SDL_WINDOWEVENT_MINIMIZED:
                            windowfocused = false;
                            M_CancelMenuInputPress(false);
                            V_ClearKeyboardScreenShots();

                            if (!s_musicinbackground)
                                S_PauseMusic();

                            if (gamestate == GS_LEVEL && !menuactive && !consoleactive && !paused)
                                sendpause = true;
                            else if (!mapwindow)
                                S_StartSound(NULL, sfx_swtchn);

                            I_ShutdownKeyboard();
                            break;

                        case SDL_WINDOWEVENT_EXPOSED:
                            SDL_SetPaletteColors(palette, palettecolors, 0, 256);
                            break;

                        case SDL_WINDOWEVENT_SIZE_CHANGED:
                            if (!vid_fullscreen)
                            {
                                char    *temp1 = commify((windowwidth = Event->window.data1));
                                char    *temp2 = commify((windowheight = Event->window.data2));
                                char    size[16];

                                M_snprintf(size, sizeof(size), "%sx%s", temp1, temp2);
                                M_SetStringCVAR(&vid_windowsize, size);
                                M_SaveCVARs();

                                displaywidth = windowwidth;
                                displayheight = windowheight;

                                free(temp1);
                                free(temp2);

                                I_RestartGraphics(false);
                            }

                            break;

                        case SDL_WINDOWEVENT_MOVED:
                            if (!vid_fullscreen && !manuallypositioning)
                            {
                                char    pos[16];

                                windowx = Event->window.data1;
                                windowy = Event->window.data2;
                                M_snprintf(pos, sizeof(pos), "(%i,%i)", windowx, windowy);
                                M_SetStringCVAR(&vid_windowpos, pos);
                                vid_display = SDL_GetWindowDisplayIndex(window) + 1;
                                M_SaveCVARs();
                            }

                            manuallypositioning = false;
                            break;
                    }
                }

                break;
        }
    }

    processingevents = false;
}

void I_SaveMousePointerPosition(void)
{
    SDL_GetMouseState(&mousepointerx, &mousepointery);
}

void I_RestoreMousePointerPosition(void)
{
    SDL_WarpMouseInWindow(window, mousepointerx, mousepointery);
}

static void SmoothMouse(int *x, int *y)
{
    const fixed_t   adjustment = FixedDiv(fractionaltic, FRACUNIT + fractionaltic);
    static int      xx, yy;

    *x += xx;
    xx = FixedMul(*x, adjustment);
    *x -= xx;

    *y += yy;
    yy = FixedMul(*y, adjustment);
    *y -= yy;
}

static int AccelerateMouse(int value)
{
    return (value < -10 ? value * 2 + 10 : (value < 10 ? value : value * 2 - 10));
}

int I_GetMenuMouseX(void)
{
    int x;

    SDL_PumpEvents();
    SDL_GetMouseState(&x, NULL);

    return (vid_widescreen ? (x - dest_rect.x) * SCREENWIDTH / dest_rect.w / 2 :
        x * WIDESCREENWIDTH / displaywidth / 2);
}

int I_GetMenuMouseY(void)
{
    int y;

    SDL_PumpEvents();
    SDL_GetMouseState(NULL, &y);

    return (vid_widescreen ? (y - dest_rect.y) * SCREENHEIGHT / dest_rect.h / 2 :
        y * SCREENHEIGHT / displayheight / 2);
}

static void I_ReadMouse(void)
{
    int                 x, y;
    static unsigned int prevmousebuttonstate;
    static bool         ignorerightbutton;

    SDL_GetRelativeMouseState(&x, &y);

    if (!(mousebuttonstate & MOUSE_RIGHTBUTTON))
        ignorerightbutton = false;
    else if (draggingconsole || draggingconsoleedge)
        ignorerightbutton = true;

    if (x || y || mousebuttonstate != prevmousebuttonstate || (mousebuttonstate && (menuactive || consoleactive)))
    {
        event_t ev = { ev_mouse, (mousebuttonstate & ~(ignorerightbutton ? MOUSE_RIGHTBUTTON : 0)), 0, 0 };

        if ((menuactive || consoleactive
            || (messagetoprint && messagebuttonsactive)
            || gamestate == GS_TITLESCREEN || gamestate == GS_INTERMISSION || gamestate == GS_FINALE)
            && !splashscreen && m_pointer)
        {
            if (x || y)
            {
                usingmouse = true;
                usingcontroller = false;
            }

            SDL_GetMouseState(&x, &y);
            currentmousepointerx = x;

            if (vid_widescreen)
            {
                ev.data2 = (x - dest_rect.x) * SCREENWIDTH / dest_rect.w / 2;
                ev.data3 = (y - dest_rect.y) * SCREENHEIGHT / dest_rect.h / 2;
                ev.data5 = (y - dest_rect.y) * SCREENHEIGHT * 16 / dest_rect.h;
            }
            else
            {
                ev.data2 = x * WIDESCREENWIDTH / displaywidth / 2;
                ev.data3 = y * SCREENHEIGHT / displayheight / 2;
                ev.data5 = y * SCREENHEIGHT * 16 / displayheight;
            }
        }
        else
        {
            if (automapactive && !am_followmode)
            {
                usingmouse = true;
                usingcontroller = false;
                ev.data2 = x;
                ev.data3 = y;

                SDL_GetMouseState(&x, &y);

                if (vid_widescreen)
                {
                    ev.data4 = (x - dest_rect.x) * SCREENWIDTH / dest_rect.w;
                    ev.data5 = (y - dest_rect.y) * SCREENHEIGHT * 16 / dest_rect.h;
                }
                else
                {
                    ev.data4 = x * WIDESCREENWIDTH / displaywidth;
                    ev.data5 = y * SCREENHEIGHT * 16 / displayheight;
                }
            }
            else
            {
                if (m_smoothing)
                    SmoothMouse(&x, &y);

                if (m_acceleration)
                {
                    ev.data2 = AccelerateMouse(x);
                    ev.data3 = AccelerateMouse(y);
                }
                else
                {
                    ev.data2 = x;
                    ev.data3 = y;
                }
            }
        }

        prevmousebuttonstate = mousebuttonstate;
        D_PostEvent(&ev);
    }
}

//
// I_StartTic
//
void I_StartTic(void)
{
    I_GetEvent();

    if (pendinggraphicsrestart)
    {
        const bool  recreatewindow = pendingrecreatewindow;

        pendinggraphicsrestart = false;
        pendingrecreatewindow = false;
        I_RestartGraphics(recreatewindow);
    }

    I_ReadMouse();
    I_ReadController();
}

static inline void UpdateGrab(void)
{
    bool        grab = MouseShouldBeGrabbed();
    static bool currentlygrabbed;

    if (grab != currentlygrabbed)
    {
        SetShowCursor(!grab);
        currentlygrabbed = grab;
    }
}

static void GetUpscaledTextureSize(int width, int height)
{
    if (width * ACTUALHEIGHT < height * SCREENWIDTH)
        height = width * ACTUALHEIGHT / SCREENWIDTH;
    else
        width = height * SCREENWIDTH / ACTUALHEIGHT;

    upscaledwidth = (width + SCREENWIDTH - 1) / SCREENWIDTH;
    upscaledheight = (height + SCREENHEIGHT - 1) / SCREENHEIGHT;
}

void (*blitfunc)(void);
void (*mapblitfunc)(void);

static void (*clearfunc)(void);
static void nullfunc(void) {}

uint64_t    performancecounter;
uint64_t    performancefrequency;
uint64_t    starttime;
int         framecount;
bool        fpssamplepending;

void I_ResetFPSCounter(void)
{
    starttime = SDL_GetPerformanceCounter();
    framespersecond = 0;
    framecount = -1;
    fpssamplepending = false;
}

static inline void CalculateFPS(void)
{
    const uint64_t  currenttime = SDL_GetPerformanceCounter();
    const uint64_t  elapsed = currenttime - starttime;

    if (dowipe && melt)
        return;

    framecount++;

    if (elapsed >= performancefrequency)
    {
        framespersecond = (int)((framecount * performancefrequency + (elapsed / 2)) / elapsed);
        framecount = 0;
        starttime = currenttime;
        fpssamplepending = false;
    }
}

void I_ResumeFPSCounter(void)
{
    starttime = SDL_GetPerformanceCounter();
    framecount = -1;
    fpssamplepending = true;
}

void I_CapFPS(const int cap)
{
    const uint64_t  targettime = 1000000 / cap;
    static int      previouscap;
    static uint64_t startingtime;
    static uint64_t fraction;
    static uint64_t sleepmargin = 200;
    uint64_t        currenttime = I_GetTimeUS();
    uint64_t        deadline;

    if (cap != previouscap)
    {
        previouscap = cap;
        startingtime = currenttime;
        fraction = 0;
        return;
    }

    deadline = startingtime + targettime;
    fraction += 1000000 % cap;
    deadline += fraction / cap;
    fraction %= cap;

    while (currenttime < deadline)
    {
        const uint64_t  remainingtime = deadline - currenttime;

        if (remainingtime >= sleepmargin + 1000)
        {
            const int       sleeptime = (int)((remainingtime - sleepmargin) / 1000);
            const uint64_t  before = currenttime;
            uint64_t        overshoot;

            I_Sleep(sleeptime);
            currenttime = I_GetTimeUS();
            overshoot = currenttime - before;
            overshoot = (overshoot > (uint64_t)sleeptime * 1000 ? overshoot - (uint64_t)sleeptime * 1000 : 0);

            sleepmargin = MIN64(2000, (sleepmargin * 7 + MIN64(overshoot, 2000) + 200) / 8);
        }
        else
            currenttime = I_GetTimeUS();
    }

    startingtime = (currenttime - deadline < targettime ? deadline : currenttime);
}

static inline void I_DrawPillarboxes(void)
{
    if (animatingpillarboxes)
    {
        const uint64_t  elapsed = I_GetTimeMS() - pillarboxanimstart;
        int             currentwidth;

        if (elapsed < PILLARBOXANIMTIME)
            currentwidth = pillarboxanimfrom + (int)((pillarboxanimto - pillarboxanimfrom)
                * ((float)elapsed / PILLARBOXANIMTIME));
        else
        {
            animatingpillarboxes = false;
            needsmoderestart = true;
            leftpillarwidth = pillarboxanimto;
            currentwidth = leftpillarwidth;
        }

        if (currentwidth > 0)
        {
            const int   rightoffset = SCREENWIDTH - currentwidth;

            for (int y = 0; y < SCREENAREA; y += SCREENWIDTH)
            {
                byte    *row = screens[0] + y;

                memset(row, nearestblack, currentwidth);
                memset(row + rightoffset, nearestblack, currentwidth);
            }

            if (menuactive && !helpscreen)
                V_DrawMenuBorderPatch(currentwidth, 0, menuborder);
        }
    }
}

static bool I_CanUploadDirectly(SDL_Renderer *sdlrenderer)
{
    SDL_RendererInfo    info;

    if (SDL_GetRendererInfo(sdlrenderer, &info) < 0)
        I_SDLError("SDL_GetRendererInfo", -1);

    return (M_StringCompare(info.name, "direct3d") || M_StringCompare(info.name, "direct3d11"));
}

#if defined(_WIN32)
static void I_WindowResizeBlit_Indirect(void)
{
    if (vid_showfps)
        CalculateFPS();

    SDL_LowerBlit(surface, &src_rect, buffer, &src_rect);
    SDL_UpdateTexture(texture, NULL, buffer->pixels, buffer->pitch);
    SDL_RenderClear(renderer);

    if (nearestlinear)
    {
        SDL_SetRenderTarget(renderer, texture_upscaled);
        SDL_RenderCopy(renderer, texture, NULL, NULL);
        SDL_SetRenderTarget(renderer, NULL);
        SDL_RenderCopy(renderer, texture_upscaled, NULL, NULL);
    }
    else
        SDL_RenderCopy(renderer, texture, NULL, NULL);

    SDL_RenderPresent(renderer);
}

static void I_WindowResizeBlit_Direct(void)
{
    SDL_Surface *locked;

    if (vid_showfps)
        CalculateFPS();

    SDL_LockTextureToSurface(texture, NULL, &locked);
    SDL_LowerBlit(surface, &src_rect, locked, &src_rect);
    SDL_UnlockTexture(texture);
    SDL_RenderClear(renderer);

    if (nearestlinear)
    {
        SDL_SetRenderTarget(renderer, texture_upscaled);
        SDL_RenderCopy(renderer, texture, NULL, NULL);
        SDL_SetRenderTarget(renderer, NULL);
        SDL_RenderCopy(renderer, texture_upscaled, NULL, NULL);
    }
    else
        SDL_RenderCopy(renderer, texture, NULL, NULL);

    SDL_RenderPresent(renderer);
}

void (*I_WindowResizeBlit)(void) = I_WindowResizeBlit_Indirect;
#endif

static void I_ClearRenderer(void)
{
    SDL_RenderClear(renderer);
}

static void I_Blit(void)
{
    UpdateGrab();
    I_DrawPillarboxes();

    SDL_LowerBlit(surface, &src_rect, buffer, &src_rect);
    SDL_UpdateTexture(texture, NULL, buffer->pixels, buffer->pitch);
    clearfunc();
    SDL_RenderCopy(renderer, texture, NULL, &dest_rect);
}

static void I_Blit_Direct(void)
{
    SDL_Surface *locked;

    UpdateGrab();
    I_DrawPillarboxes();

    SDL_LockTextureToSurface(texture, NULL, &locked);
    SDL_LowerBlit(surface, &src_rect, locked, &src_rect);
    SDL_UnlockTexture(texture);
    clearfunc();
    SDL_RenderCopy(renderer, texture, NULL, &dest_rect);
}

static void I_Blit_NearestLinear(void)
{
    UpdateGrab();
    I_DrawPillarboxes();

    SDL_LowerBlit(surface, &src_rect, buffer, &src_rect);
    SDL_UpdateTexture(texture, NULL, buffer->pixels, buffer->pitch);
    clearfunc();
    SDL_SetRenderTarget(renderer, texture_upscaled);
    SDL_RenderCopy(renderer, texture, NULL, NULL);
    SDL_SetRenderTarget(renderer, NULL);
    SDL_RenderCopy(renderer, texture_upscaled, NULL, &dest_rect);
}

static void I_Blit_NearestLinear_Direct(void)
{
    SDL_Surface *locked;

    UpdateGrab();
    I_DrawPillarboxes();

    SDL_LockTextureToSurface(texture, NULL, &locked);
    SDL_LowerBlit(surface, &src_rect, locked, &src_rect);
    SDL_UnlockTexture(texture);
    clearfunc();
    SDL_SetRenderTarget(renderer, texture_upscaled);
    SDL_RenderCopy(renderer, texture, NULL, NULL);
    SDL_SetRenderTarget(renderer, NULL);
    SDL_RenderCopy(renderer, texture_upscaled, NULL, &dest_rect);
}

static void I_Blit_ShowFPS(void)
{
    UpdateGrab();
    I_DrawPillarboxes();
    CalculateFPS();

    SDL_LowerBlit(surface, &src_rect, buffer, &src_rect);
    SDL_UpdateTexture(texture, NULL, buffer->pixels, buffer->pitch);
    clearfunc();
    SDL_RenderCopy(renderer, texture, NULL, &dest_rect);
}

static void I_Blit_ShowFPS_Direct(void)
{
    SDL_Surface *locked;

    UpdateGrab();
    I_DrawPillarboxes();
    CalculateFPS();

    SDL_LockTextureToSurface(texture, NULL, &locked);
    SDL_LowerBlit(surface, &src_rect, locked, &src_rect);
    SDL_UnlockTexture(texture);
    clearfunc();
    SDL_RenderCopy(renderer, texture, NULL, &dest_rect);
}

static void I_Blit_NearestLinear_ShowFPS(void)
{
    UpdateGrab();
    I_DrawPillarboxes();
    CalculateFPS();

    SDL_LowerBlit(surface, &src_rect, buffer, &src_rect);
    SDL_UpdateTexture(texture, NULL, buffer->pixels, buffer->pitch);
    clearfunc();
    SDL_SetRenderTarget(renderer, texture_upscaled);
    SDL_RenderCopy(renderer, texture, NULL, NULL);
    SDL_SetRenderTarget(renderer, NULL);
    SDL_RenderCopy(renderer, texture_upscaled, NULL, &dest_rect);
}

static void I_Blit_NearestLinear_ShowFPS_Direct(void)
{
    SDL_Surface *locked;

    UpdateGrab();
    I_DrawPillarboxes();
    CalculateFPS();

    SDL_LockTextureToSurface(texture, NULL, &locked);
    SDL_LowerBlit(surface, &src_rect, locked, &src_rect);
    SDL_UnlockTexture(texture);
    clearfunc();
    SDL_SetRenderTarget(renderer, texture_upscaled);
    SDL_RenderCopy(renderer, texture, NULL, NULL);
    SDL_SetRenderTarget(renderer, NULL);
    SDL_RenderCopy(renderer, texture_upscaled, NULL, &dest_rect);
}

static void I_Blit_NearestLinear_Splash_Indirect(void)
{
    SDL_LowerBlit(surface, &src_rect, buffer, &src_rect);
    SDL_UpdateTexture(texture, NULL, buffer->pixels, buffer->pitch);
    clearfunc();
    SDL_SetRenderTarget(renderer, texture_upscaled);
    SDL_RenderCopy(renderer, texture, NULL, NULL);
    SDL_SetRenderTarget(renderer, NULL);
    SDL_RenderCopy(renderer, texture_upscaled, NULL, &dest_rect);
    SDL_RenderPresent(renderer);
}

static void I_Blit_NearestLinear_Splash_Direct(void)
{
    SDL_Surface *locked;

    SDL_LockTextureToSurface(texture, NULL, &locked);
    SDL_LowerBlit(surface, &src_rect, locked, &src_rect);
    SDL_UnlockTexture(texture);
    clearfunc();
    SDL_SetRenderTarget(renderer, texture_upscaled);
    SDL_RenderCopy(renderer, texture, NULL, NULL);
    SDL_SetRenderTarget(renderer, NULL);
    SDL_RenderCopy(renderer, texture_upscaled, NULL, &dest_rect);
    SDL_RenderPresent(renderer);
}

void (*I_Blit_NearestLinear_Splash)(void) = I_Blit_NearestLinear_Splash_Indirect;

static void I_Blit_Shake(void)
{
    const int   x = dest_rect.x;
    const int   y = dest_rect.y;

    UpdateGrab();
    I_DrawPillarboxes();

    SDL_LowerBlit(surface, &src_rect, buffer, &src_rect);
    SDL_UpdateTexture(texture, NULL, buffer->pixels, buffer->pitch);
    SDL_RenderClear(renderer);

    dest_rect.x += M_BigRandomInt(-2, 2);
    dest_rect.y += M_BigRandomInt(-2, 2);

    SDL_RenderCopy(renderer, texture, NULL, &dest_rect);

    dest_rect.x = x;
    dest_rect.y = y;
}

static void I_Blit_Shake_Direct(void)
{
    const int   x = dest_rect.x;
    const int   y = dest_rect.y;
    SDL_Surface *locked;

    UpdateGrab();
    I_DrawPillarboxes();

    SDL_LockTextureToSurface(texture, NULL, &locked);
    SDL_LowerBlit(surface, &src_rect, locked, &src_rect);
    SDL_UnlockTexture(texture);
    SDL_RenderClear(renderer);

    dest_rect.x += M_BigRandomInt(-2, 2);
    dest_rect.y += M_BigRandomInt(-2, 2);

    SDL_RenderCopy(renderer, texture, NULL, &dest_rect);

    dest_rect.x = x;
    dest_rect.y = y;
}

static void I_Blit_NearestLinear_Shake(void)
{
    const int   x = dest_rect.x;
    const int   y = dest_rect.y;

    UpdateGrab();
    I_DrawPillarboxes();

    SDL_LowerBlit(surface, &src_rect, buffer, &src_rect);
    SDL_UpdateTexture(texture, NULL, buffer->pixels, buffer->pitch);
    SDL_RenderClear(renderer);
    SDL_SetRenderTarget(renderer, texture_upscaled);
    SDL_RenderCopy(renderer, texture, NULL, NULL);
    SDL_SetRenderTarget(renderer, NULL);

    dest_rect.x += M_BigRandomInt(-2, 2);
    dest_rect.y += M_BigRandomInt(-2, 2);

    SDL_RenderCopy(renderer, texture_upscaled, NULL, &dest_rect);

    dest_rect.x = x;
    dest_rect.y = y;
}

static void I_Blit_NearestLinear_Shake_Direct(void)
{
    const int   x = dest_rect.x;
    const int   y = dest_rect.y;
    SDL_Surface *locked;

    UpdateGrab();
    I_DrawPillarboxes();

    SDL_LockTextureToSurface(texture, NULL, &locked);
    SDL_LowerBlit(surface, &src_rect, locked, &src_rect);
    SDL_UnlockTexture(texture);
    SDL_RenderClear(renderer);
    SDL_SetRenderTarget(renderer, texture_upscaled);
    SDL_RenderCopy(renderer, texture, NULL, NULL);
    SDL_SetRenderTarget(renderer, NULL);

    dest_rect.x += M_BigRandomInt(-2, 2);
    dest_rect.y += M_BigRandomInt(-2, 2);

    SDL_RenderCopy(renderer, texture_upscaled, NULL, &dest_rect);

    dest_rect.x = x;
    dest_rect.y = y;
}

static void I_Blit_ShowFPS_Shake(void)
{
    const int   x = dest_rect.x;
    const int   y = dest_rect.y;

    UpdateGrab();
    I_DrawPillarboxes();
    CalculateFPS();

    SDL_LowerBlit(surface, &src_rect, buffer, &src_rect);
    SDL_UpdateTexture(texture, NULL, buffer->pixels, buffer->pitch);
    SDL_RenderClear(renderer);

    dest_rect.x += M_BigRandomInt(-2, 2);
    dest_rect.y += M_BigRandomInt(-2, 2);

    SDL_RenderCopy(renderer, texture, NULL, &dest_rect);

    dest_rect.x = x;
    dest_rect.y = y;
}

static void I_Blit_ShowFPS_Shake_Direct(void)
{
    const int   x = dest_rect.x;
    const int   y = dest_rect.y;
    SDL_Surface *locked;

    UpdateGrab();
    I_DrawPillarboxes();
    CalculateFPS();

    SDL_LockTextureToSurface(texture, NULL, &locked);
    SDL_LowerBlit(surface, &src_rect, locked, &src_rect);
    SDL_UnlockTexture(texture);
    SDL_RenderClear(renderer);

    dest_rect.x += M_BigRandomInt(-2, 2);
    dest_rect.y += M_BigRandomInt(-2, 2);

    SDL_RenderCopy(renderer, texture, NULL, &dest_rect);

    dest_rect.x = x;
    dest_rect.y = y;
}

static void I_Blit_NearestLinear_ShowFPS_Shake(void)
{
    const int   x = dest_rect.x;
    const int   y = dest_rect.y;

    UpdateGrab();
    I_DrawPillarboxes();
    CalculateFPS();

    SDL_LowerBlit(surface, &src_rect, buffer, &src_rect);
    SDL_UpdateTexture(texture, NULL, buffer->pixels, buffer->pitch);
    SDL_RenderClear(renderer);
    SDL_SetRenderTarget(renderer, texture_upscaled);
    SDL_RenderCopy(renderer, texture, NULL, NULL);
    SDL_SetRenderTarget(renderer, NULL);

    dest_rect.x += M_BigRandomInt(-2, 2);
    dest_rect.y += M_BigRandomInt(-2, 2);

    SDL_RenderCopy(renderer, texture_upscaled, NULL, &dest_rect);

    dest_rect.x = x;
    dest_rect.y = y;
}

static void I_Blit_NearestLinear_ShowFPS_Shake_Direct(void)
{
    const int   x = dest_rect.x;
    const int   y = dest_rect.y;
    SDL_Surface *locked;

    UpdateGrab();
    I_DrawPillarboxes();
    CalculateFPS();

    SDL_LockTextureToSurface(texture, NULL, &locked);
    SDL_LowerBlit(surface, &src_rect, locked, &src_rect);
    SDL_UnlockTexture(texture);
    SDL_RenderClear(renderer);
    SDL_SetRenderTarget(renderer, texture_upscaled);
    SDL_RenderCopy(renderer, texture, NULL, NULL);
    SDL_SetRenderTarget(renderer, NULL);

    dest_rect.x += M_BigRandomInt(-2, 2);
    dest_rect.y += M_BigRandomInt(-2, 2);

    SDL_RenderCopy(renderer, texture_upscaled, NULL, &dest_rect);

    dest_rect.x = x;
    dest_rect.y = y;
}

static void I_Blit_Automap(void)
{
    SDL_LowerBlit(mapsurface, &map_rect, mapbuffer, &map_rect);
    SDL_UpdateTexture(maptexture, NULL, mapbuffer->pixels, mapbuffer->pitch);
    SDL_RenderClear(maprenderer);
    SDL_RenderCopy(maprenderer, maptexture, NULL, NULL);
    SDL_RenderPresent(maprenderer);
}

static void I_Blit_Automap_Direct(void)
{
    SDL_Surface *locked;

    SDL_LockTextureToSurface(maptexture, NULL, &locked);
    SDL_LowerBlit(mapsurface, &map_rect, locked, &map_rect);
    SDL_UnlockTexture(maptexture);
    SDL_RenderClear(maprenderer);
    SDL_RenderCopy(maprenderer, maptexture, NULL, NULL);
    SDL_RenderPresent(maprenderer);
}

static void I_Blit_Automap_NearestLinear(void)
{
    SDL_LowerBlit(mapsurface, &map_rect, mapbuffer, &map_rect);
    SDL_UpdateTexture(maptexture, NULL, mapbuffer->pixels, mapbuffer->pitch);
    SDL_RenderClear(maprenderer);
    SDL_SetRenderTarget(maprenderer, maptexture_upscaled);
    SDL_RenderCopy(maprenderer, maptexture, NULL, NULL);
    SDL_SetRenderTarget(maprenderer, NULL);
    SDL_RenderCopy(maprenderer, maptexture_upscaled, NULL, NULL);
    SDL_RenderPresent(maprenderer);
}

static void I_Blit_Automap_NearestLinear_Direct(void)
{
    SDL_Surface *locked;

    SDL_LockTextureToSurface(maptexture, NULL, &locked);
    SDL_LowerBlit(mapsurface, &map_rect, locked, &map_rect);
    SDL_UnlockTexture(maptexture);
    SDL_RenderClear(maprenderer);
    SDL_SetRenderTarget(maprenderer, maptexture_upscaled);
    SDL_RenderCopy(maprenderer, maptexture, NULL, NULL);
    SDL_SetRenderTarget(maprenderer, NULL);
    SDL_RenderCopy(maprenderer, maptexture_upscaled, NULL, NULL);
    SDL_RenderPresent(maprenderer);
}

void I_RenderPresent(void)
{
    SDL_RenderPresent(renderer);
}

void I_UpdateBlitFunc(const bool shaking)
{
    if (nearestlinear && (displayheight % VANILLAHEIGHT))
    {
        if (directtextureupload)
        {
            if (shaking && !software)
                blitfunc = (vid_showfps ? &I_Blit_NearestLinear_ShowFPS_Shake_Direct : &I_Blit_NearestLinear_Shake_Direct);
            else
                blitfunc = (vid_showfps && !splashscreen ? &I_Blit_NearestLinear_ShowFPS_Direct : &I_Blit_NearestLinear_Direct);
        }
        else
        {
            if (shaking && !software)
                blitfunc = (vid_showfps ? &I_Blit_NearestLinear_ShowFPS_Shake : &I_Blit_NearestLinear_Shake);
            else
                blitfunc = (vid_showfps && !splashscreen ? &I_Blit_NearestLinear_ShowFPS : &I_Blit_NearestLinear);
        }

        mapblitfunc = (mapwindow ? (directmaptextureupload ?
            &I_Blit_Automap_NearestLinear_Direct : &I_Blit_Automap_NearestLinear) : &nullfunc);
    }
    else
    {
        if (directtextureupload)
        {
            if (shaking && !software)
                blitfunc = (vid_showfps ? &I_Blit_ShowFPS_Shake_Direct : &I_Blit_Shake_Direct);
            else
                blitfunc = (vid_showfps && !splashscreen ? &I_Blit_ShowFPS_Direct : &I_Blit_Direct);
        }
        else
        {
            if (shaking && !software)
                blitfunc = (vid_showfps ? &I_Blit_ShowFPS_Shake : &I_Blit_Shake);
            else
                blitfunc = (vid_showfps && !splashscreen ? &I_Blit_ShowFPS : &I_Blit);
        }

        mapblitfunc = (mapwindow ? (directmaptextureupload ? &I_Blit_Automap_Direct : &I_Blit_Automap) : &nullfunc);
    }
}

void I_StartPillarboxAnimation(bool expanding)
{
    int width;
    int height;
    int targetpillarwidth;

    if (!smoothtransitions)
    {
        vid_widescreen = !expanding;
        I_RestartGraphics(false);
        C_StringCVAROutput(stringize(vid_widescreen), (vid_widescreen ? "on" : "off"));
        M_SaveCVARs();
        return;
    }

    if (vid_fullscreen)
    {
        width = displays[displayindex].w;
        height = displays[displayindex].h;
    }
    else
    {
        GetWindowSize();
        width = windowwidth;
        height = windowheight;
    }

    targetpillarwidth = (BETWEEN(NONWIDEWIDTH, ((width * ACTUALHEIGHT / height + 1) & ~3), MAXWIDTH)
        - NONWIDEWIDTH) / 2;
    keepwidescreenduringanim = true;
    animatingpillarboxes = true;
    pillarboxanimstart = I_GetTimeMS();

    if (expanding)
    {
        vid_widescreen = true;

        I_RestartGraphics(false);

        pillarboxanimfrom = 0;
        pillarboxanimto = targetpillarwidth;
        expandingpillarboxes = true;
    }
    else
    {
        vid_widescreen = true;

        I_RestartGraphics(false);

        pillarboxanimfrom = targetpillarwidth;
        pillarboxanimto = 0;
        expandingpillarboxes = false;

        if (!leftpillarwidth)
            leftpillarwidth = targetpillarwidth;
    }
}

int I_GetOverlayTextX(void)
{
    const int   nonwide = 14;
    const int   wide = MAXWIDESCREENDELTA - 18;

    if (animatingpillarboxes)
    {
        const uint64_t  elapsed = I_GetTimeMS() - pillarboxanimstart;
        const int       currentwidth = (elapsed < PILLARBOXANIMTIME ? pillarboxanimfrom
                            + (int)((pillarboxanimto - pillarboxanimfrom) * ((float)elapsed / PILLARBOXANIMTIME)) :
                            pillarboxanimto);

        return MAX(currentwidth + nonwide, wide);
    }

    return (vid_widescreen ? wide : nonwide);
}

bool I_GetWidescreenTarget(void)
{
    return (keepwidescreenduringanim ? !expandingpillarboxes : vid_widescreen);
}

void I_CompletePillarboxTransition(void)
{
    if (needsmoderestart)
    {
        static byte     *preservedscreen = NULL;
        const int       oldscreenwidth = SCREENWIDTH;
        const int       oldscreenarea = SCREENAREA;

        needsmoderestart = false;
        keepwidescreenduringanim = false;

        if (!preservedscreen)
            preservedscreen = malloc(MAXSCREENAREA);

        if (preservedscreen)
            memcpy(preservedscreen, screens[0], oldscreenarea);

        if (expandingpillarboxes)
        {
            vid_widescreen = false;
            I_RestartGraphics(false);

            if (preservedscreen)
            {
                const int   xoffset = (oldscreenwidth - NONWIDEWIDTH) / 2;

                for (int y = 0; y < SCREENHEIGHT; y++)
                    memcpy(screens[0] + y * SCREENWIDTH, preservedscreen + y * oldscreenwidth + xoffset,
                        SCREENWIDTH);

                blitfunc();
            }

            C_StringCVAROutput(stringize(vid_widescreen), "off");
            M_SaveCVARs();
        }
        else
        {
            C_StringCVAROutput(stringize(vid_widescreen), "on");
            M_SaveCVARs();
        }
    }
}

static byte     *gammalevel;
static float    red;
static float    green;
static float    blue;
static bool     intensity;
static float    saturation;
static float    contrast;
float           brightness;

void I_UpdateColors(void)
{
    gammalevel = gammatable[gammaindex];
    red = 255.0f * vid_red / 100.0f;
    green = 255.0f * vid_green / 100.0f;
    blue = 255.0f * vid_blue / 100.0f;
    intensity = (vid_red || vid_green || vid_blue);
    saturation = (vid_saturation + 100.0f) / 100.0f;
    contrast = (259.0f * (vid_contrast + 255.0f)) / (255.0f * (259.0f - vid_contrast));
    brightness = (vid_brightness + 110.0f) / 110.0f;

    I_SetPalette(&PLAYPAL[st_palette * 768]);

    if (!vid_pillarboxes)
        SDL_SetRenderDrawColor(renderer, 0, 0, 0, SDL_ALPHA_OPAQUE);
}

//
// I_SetPalette
//
void I_SetPalette(const byte *playpal)
{
    for (int i = 0; i < 256; i++)
    {
        // gamma correction
        byte    r = gammalevel[playpal[0]];
        byte    g = gammalevel[playpal[1]];
        byte    b = gammalevel[playpal[2]];

        // red/green/blue intensity
        if (intensity)
        {
            r = BETWEEN(0, (int)(r + red), 255);
            g = BETWEEN(0, (int)(g + green), 255);
            b = BETWEEN(0, (int)(b + blue), 255);
        }

        // saturation
        if (vid_saturation)
        {
            const float p = r * 0.299f + g * 0.587f + b * 0.114f;

            r = BETWEEN(0, (int)(p + (r - p) * saturation), 255);
            g = BETWEEN(0, (int)(p + (g - p) * saturation), 255);
            b = BETWEEN(0, (int)(p + (b - p) * saturation), 255);
        }

        // contrast and brightness
        if (brightness != 1.0f || contrast != 1.0f)
        {
            r = BETWEEN(0, (int)((128 + (r - 128) * contrast) * brightness), 255);
            g = BETWEEN(0, (int)((128 + (g - 128) * contrast) * brightness), 255);
            b = BETWEEN(0, (int)((128 + (b - 128) * contrast) * brightness), 255);
        }

        if (vanilla)
        {
            // Zero out the bottom two bits of each channel - the PC VGA
            // controller only supports 6 bits of accuracy.
            palettecolors[i].r = (r & ~3);
            palettecolors[i].g = (g & ~3);
            palettecolors[i].b = (b & ~3);
        }
        else
        {
            palettecolors[i].r = r;
            palettecolors[i].g = g;
            palettecolors[i].b = b;
        }

        palettecolors[i].a = 0xFF;

        playpal += 3;
    }

    SDL_SetPaletteColors(palette, palettecolors, 0, 256);

    if (vid_pillarboxes)
        SDL_SetRenderDrawColor(renderer, palettecolors[BLACK].r, palettecolors[BLACK].g,
            palettecolors[BLACK].b, SDL_ALPHA_OPAQUE);
}

void I_SetExternalAutomapPalette(void)
{
    if (mapwindow)
    {
        SDL_SetPaletteColors(mappalette, palettecolors, 0, 256);
        mapblitfunc();
    }
}

static void GetDisplays(void)
{
    if ((numdisplays = MIN(SDL_GetNumVideoDisplays(), vid_display_max)) <= 0)
        I_SDLError("SDL_GetNumVideoDisplays", -1);

    for (int i = 0; i < numdisplays; i++)
        if (SDL_GetDisplayBounds(i, &displays[i]) < 0)
            I_SDLError("SDL_GetDisplayBounds", -1);

    if ((double)displays[displayindex].w / displays[displayindex].h <= NONWIDEASPECTRATIO)
    {
        nowidescreen = true;
        vid_widescreen = false;
    }
}

bool I_CreateExternalAutomap(void)
{
    const char  *displayname;
    uint32_t    rmask;
    uint32_t    gmask;
    uint32_t    bmask;
    uint32_t    amask;
    uint32_t    pixelformat;
    int         bpp = 0;

    mapscreen = *screens;
    mapblitfunc = &nullfunc;

    if (!am_external)
        return false;

    GetDisplays();

    if (am_display == displayindex + 1)
    {
        if (!togglingvanilla)
            C_Warning(1, "The external automap can't be shown on display %i.", am_display);

        return false;
    }
    else if (am_display > numdisplays)
    {
        if (!togglingvanilla)
        {
            if (numdisplays == 1)
                C_Warning(1, "The external automap can't be shown on display %i. There is only 1 display.",
                    am_display);
            else
                C_Warning(1, "The external automap can't be shown on display %i. There are only %i displays.",
                    am_display, numdisplays);
        }

        return false;
    }

    SDL_SetHintWithPriority(SDL_HINT_VIDEO_MINIMIZE_ON_FOCUS_LOSS, "0", SDL_HINT_OVERRIDE);

    if (!(mapwindow = SDL_CreateWindow("Automap", SDL_WINDOWPOS_UNDEFINED_DISPLAY(am_display - 1),
        SDL_WINDOWPOS_UNDEFINED_DISPLAY(am_display - 1), 0, 0,
        (SDL_WINDOW_FULLSCREEN_DESKTOP | SDL_WINDOW_SKIP_TASKBAR))))
        I_SDLError("SDL_CreateWindow", -3);

    MAPHEIGHT = VANILLAHEIGHT * 2;
    MAPWIDTH = MIN(((displays[am_display - 1].w * ACTUALHEIGHT / displays[am_display - 1].h + 1) & ~3), MAXWIDTH);
    MAPAREA = MAPWIDTH * MAPHEIGHT;

    if (!(maprenderer = SDL_CreateRenderer(mapwindow, -1, SDL_RENDERER_TARGETTEXTURE)))
        I_SDLError("SDL_CreateRenderer", -1);

    if (SDL_RenderSetLogicalSize(maprenderer, MAPWIDTH, ACTUALHEIGHT) < 0)
        I_SDLError("SDL_RenderSetLogicalSize", -1);

    if (!(mapsurface = SDL_CreateRGBSurface(0, MAPWIDTH, MAPHEIGHT, 8, 0, 0, 0, 0)))
        I_SDLError("SDL_CreateRGBSurface", -1);

    if ((pixelformat = SDL_GetWindowPixelFormat(mapwindow)) == SDL_PIXELFORMAT_UNKNOWN)
        I_SDLError("SDL_GetWindowPixelFormat", -1);

    if (!SDL_PixelFormatEnumToMasks(pixelformat, &bpp, &rmask, &gmask, &bmask, &amask))
        I_SDLError("SDL_PixelFormatEnumToMasks", -1);

    if (!(mapbuffer = SDL_CreateRGBSurface(0, MAPWIDTH, MAPHEIGHT, bpp, rmask, gmask, bmask, amask)))
        I_SDLError("SDL_CreateRGBSurface", -1);

    directmaptextureupload = I_CanUploadDirectly(maprenderer);

    SDL_FillRect(mapbuffer, NULL, BLACK);

    if (nearestlinear)
        SDL_SetHintWithPriority(SDL_HINT_RENDER_SCALE_QUALITY, vid_scalefilter_nearest, SDL_HINT_OVERRIDE);

    if (!(maptexture = SDL_CreateTexture(maprenderer, pixelformat, SDL_TEXTUREACCESS_STREAMING,
        MAPWIDTH, MAPHEIGHT)))
        I_SDLError("SDL_CreateTexture", -2);

    if (nearestlinear)
    {
        SDL_SetHintWithPriority(SDL_HINT_RENDER_SCALE_QUALITY, vid_scalefilter_linear, SDL_HINT_OVERRIDE);

        if (!(maptexture_upscaled = SDL_CreateTexture(maprenderer, pixelformat,
            SDL_TEXTUREACCESS_TARGET, upscaledwidth * MAPWIDTH, upscaledheight * MAPHEIGHT)))
            I_SDLError("SDL_CreateTexture", -2);

        mapblitfunc = (directmaptextureupload ? &I_Blit_Automap_NearestLinear_Direct : &I_Blit_Automap_NearestLinear);
    }
    else
        mapblitfunc = (directmaptextureupload ? &I_Blit_Automap_Direct : &I_Blit_Automap);

    if (!(mappalette = SDL_AllocPalette(256)))
        I_SDLError("SDL_AllocPalette", -1);

    if (SDL_SetSurfacePalette(mapsurface, mappalette) < 0)
        I_SDLError("SDL_SetSurfacePalette", -1);

    if (SDL_SetPaletteColors(mappalette, palettecolors, 0, 256) < 0)
        I_SDLError("SDL_SetPaletteColors", -1);

    mapscreen = mapsurface->pixels;
    memset(mapscreen, nearestblack, MAPAREA);

    map_rect.w = MAPWIDTH;
    map_rect.h = MAPHEIGHT;

    if ((displayname = SDL_GetDisplayName(am_display - 1)))
        C_Output("\"%s\" (display %i of %i) is being used for the external automap.",
            displayname, am_display, numdisplays);
    else
        C_Output("Display %i of %i is being used for the external automap.",
            am_display, numdisplays);

    SDL_RaiseWindow(window);

    return true;
}

void I_DestroyExternalAutomap(void)
{
    SDL_DestroyWindow(mapwindow);
    mapwindow = NULL;
    mapblitfunc = &nullfunc;
}

void GetWindowPosition(void)
{
    int x = 0;
    int y = 0;

    if (M_StringCompare(vid_windowpos, vid_windowpos_centered)
        || M_StringCompare(vid_windowpos, vid_windowpos_centred))
    {
        windowx = 0;
        windowy = 0;
    }
    else if (sscanf(vid_windowpos, "(%10d,%10d)", &x, &y) != 2)
    {
        windowx = 0;
        windowy = 0;
        vid_windowpos = vid_windowpos_centered;
        M_SaveCVARs();
    }
    else
    {
        windowx = BETWEEN(displays[displayindex].x, x,
            displays[displayindex].x + displays[displayindex].w - 50);
        windowy = BETWEEN(displays[displayindex].y, y,
            displays[displayindex].y + displays[displayindex].h - 50);
    }
}

bool ParseWindowSize(const char *size, int *width, int *height)
{
    char    string1[11] = "";
    char    string2[11] = "";
    char    *temp1;
    char    *temp2;
    int     length = 0;

    if (sscanf(size, "%10[0-9,]%*1[xX]%10[0-9,]%n", string1, string2, &length) != 2 || size[length])
        return false;

    temp1 = uncommify(string1);
    temp2 = uncommify(string2);
    *width = strtol(temp1, NULL, 10);
    *height = strtol(temp2, NULL, 10);
    free(temp1);
    free(temp2);

    return (*width > 0 && *width <= MAXWINDOWDIMENSION && *height > 0 && *height <= MAXWINDOWDIMENSION);
}

void GetWindowSize(void)
{
    int width;
    int height;

    if (ParseWindowSize(vid_windowsize, &width, &height))
    {
        windowwidth = width;
        windowheight = height;
    }
    else
    {
        windowheight = SCREENHEIGHT + windowborderheight;
        windowwidth = SCREENHEIGHT * 16 / 10 + windowborderwidth;
        vid_windowsize = vid_windowsize_default;
        M_SaveCVARs();
    }
}

static bool ValidScreenMode(const int width, const int height)
{
    const int   modes = SDL_GetNumDisplayModes(displayindex);

    if (modes <= 0)
        I_SDLError("SDL_GetNumDisplayModes", -3);

    for (int i = 0; i < modes; i++)
    {
        SDL_DisplayMode mode;

        if (SDL_GetDisplayMode(displayindex, i, &mode) < 0)
            I_SDLError("SDL_GetDisplayMode", -1);

        if (width == mode.w && height == mode.h)
            return true;
    }

    return false;
}

void GetScreenResolution(void)
{
    if (M_StringCompare(vid_screenresolution, vid_screenresolution_desktop))
    {
        screenwidth = 0;
        screenheight = 0;
    }
    else
    {
        int width;
        int height;

        if (sscanf(vid_screenresolution, "%10dx%10d", &width, &height) != 2
            || !ValidScreenMode(width, height))
        {
            screenwidth = 0;
            screenheight = 0;
            vid_screenresolution = vid_screenresolution_desktop;
            M_SaveCVARs();
        }
        else
        {
            screenwidth = width;
            screenheight = height;
        }
    }
}

static char *getaspectratio(int width, int height)
{
    const int   hcf = gcd(width, height);
    static char ratio[10];

    width /= hcf;
    height /= hcf;

    if (width == 8)
    {
        width = 16;
        height *= 2;
    }

    M_snprintf(ratio, sizeof(ratio), "%i:%i", width, height);
    return ratio;
}

static void PositionOnCurrentDisplay(void)
{
    manuallypositioning = true;

    if (windowx || windowy)
        SDL_SetWindowPosition(window, windowx, windowy);
    else
        SDL_SetWindowPosition(window,
            displays[displayindex].x + (displays[displayindex].w - windowwidth) / 2,
            displays[displayindex].y + (displays[displayindex].h - windowheight) / 2);
}

void I_SetMotionBlur(const int percent)
{
    if (percent)
    {
        SDL_SetSurfaceAlphaMod(surface, SDL_ALPHA_OPAQUE - 128 * percent / 100);
        SDL_SetSurfaceBlendMode(surface, SDL_BLENDMODE_BLEND);
    }
    else
    {
        SDL_SetSurfaceAlphaMod(surface, SDL_ALPHA_OPAQUE);
        SDL_SetSurfaceBlendMode(surface, SDL_BLENDMODE_NONE);
    }
}

static void SetVideoMode(const bool createwindow, const bool output, const bool centerwindow)
{
    int                 rendererflags = SDL_RENDERER_TARGETTEXTURE;
    int                 windowflags = SDL_WINDOW_RESIZABLE;
    int                 width, height;
    SDL_RendererInfo    rendererinfo;
    const char          *displayname = SDL_GetDisplayName(displayindex);
    const bool          instead = (displayindex != vid_display - 1);
    uint32_t            rmask;
    uint32_t            gmask;
    uint32_t            bmask;
    uint32_t            amask;
    uint32_t            pixelformat;
    int                 bpp = 0;

    if (instead && (output || createwindow))
        C_Warning(1, "Display %i wasn't found.", vid_display);

    if (output)
    {
        if (numdisplays == 1)
        {
            if (displayname)
                C_Output("\"%s\" is being used%s.",
                    displayname, (instead ? " instead" : ""));
        }
        else
        {
            if (displayname)
                C_Output("\"%s\" (display %i of %i) is being used%s.",
                    displayname, displayindex + 1, numdisplays, (instead ? " instead" : ""));
            else
                C_Output("Display %i of %i is being used%s.",
                    displayindex + 1, numdisplays, (instead ? " instead" : ""));
        }
    }

    if (nowidescreen && output)
    {
        consolecmds[C_GetIndex(stringize(vid_widescreen))].flags |= CF_READONLY;
        C_Warning(1, "The aspect ratio of display %i is too low to show "
            ITALICS(DOOMRETRO_NAME) " in widescreen.", displayindex + 1);
    }

    if (vid_vsync || vid_motionblur)
        rendererflags |= SDL_RENDERER_PRESENTVSYNC;

    if (M_StringCompare(vid_scalefilter, vid_scalefilter_nearest_linear))
        nearestlinear = true;
    else
    {
        nearestlinear = false;

        if (!M_StringCompare(vid_scalefilter, vid_scalefilter_linear)
            && !M_StringCompare(vid_scalefilter, vid_scalefilter_nearest))
        {
            vid_scalefilter = vid_scalefilter_default;
            M_SaveCVARs();
        }

        SDL_SetHintWithPriority(SDL_HINT_RENDER_SCALE_QUALITY, vid_scalefilter, SDL_HINT_OVERRIDE);
    }

#if defined(_WIN64)
    SDL_SetHintWithPriority(SDL_HINT_RENDER_DRIVER,
        (M_StringCompare(vid_scaleapi, vid_scaleapi_direct3d) ? "direct3d11" : vid_scaleapi),
        SDL_HINT_OVERRIDE);
#else
    SDL_SetHintWithPriority(SDL_HINT_RENDER_DRIVER, vid_scaleapi, SDL_HINT_OVERRIDE);
#endif

    software = M_StringCompare(vid_scaleapi, vid_scaleapi_software);

    if (M_StringStartsWith(vid_scaleapi, "opengl"))
        windowflags |= SDL_WINDOW_OPENGL;

    GetWindowPosition();
    GetScreenResolution();

    if (vid_fullscreen)
    {
        if (!screenwidth && !screenheight)
        {
            width = displays[displayindex].w;
            height = displays[displayindex].h;

            if (!width || !height)
                I_Error("Graphics couldn't be %s.",
                    (english == english_american ? "initialized" : "initialised"));

            if (createwindow)
                if (!(window = SDL_CreateWindow(DOOMRETRO_NAME, SDL_WINDOWPOS_UNDEFINED_DISPLAY(displayindex),
                    SDL_WINDOWPOS_UNDEFINED_DISPLAY(displayindex), width, height,
                    (windowflags | (vid_borderlesswindow ? SDL_WINDOW_FULLSCREEN_DESKTOP : SDL_WINDOW_FULLSCREEN)))))
                    I_SDLError("SDL_CreateWindow", -3);

            if (output)
            {
                char    *temp1 = commify(width);
                char    *temp2 = commify(height);

                C_Output("The native desktop resolution of %sx%s with an aspect ratio of %s is being used.",
                    temp1, temp2, getaspectratio(width, height));

                free(temp1);
                free(temp2);
            }
        }
        else
        {
            width = screenwidth;
            height = screenheight;

            if (createwindow)
                if (!(window = SDL_CreateWindow(DOOMRETRO_NAME,
                    SDL_WINDOWPOS_UNDEFINED_DISPLAY(displayindex),
                    SDL_WINDOWPOS_UNDEFINED_DISPLAY(displayindex), width, height,
                    (windowflags | (vid_borderlesswindow ? SDL_WINDOW_FULLSCREEN_DESKTOP : SDL_WINDOW_FULLSCREEN)))))
                    I_SDLError("SDL_CreateWindow", -3);

            if (output)
            {
                char    *temp1 = commify(width);
                char    *temp2 = commify(height);

                C_Output("A resolution of %sx%s with an aspect ratio of %s is being used.",
                    temp1, temp2, getaspectratio(width, height));

                free(temp1);
                free(temp2);
            }
        }

        windowwidth = width;
        windowheight = height;
    }
    else
    {
        width = windowwidth;
        height = windowheight;

        if (centerwindow || (!windowx && !windowy))
        {
            if (createwindow)
                if (!(window = SDL_CreateWindow(DOOMRETRO_NAME, SDL_WINDOWPOS_CENTERED_DISPLAY(displayindex),
                    SDL_WINDOWPOS_CENTERED_DISPLAY(displayindex), width, height, windowflags)))
                    I_SDLError("SDL_CreateWindow", -2);

            if (output)
            {
                char    *temp1 = commify(width);
                char    *temp2 = commify(height);

                C_Output("A %sx%s resizable window is %s on the screen.",
                    temp1, temp2, (english == english_american ? vid_windowpos_centered : vid_windowpos_centred));

                free(temp1);
                free(temp2);
            }
        }
        else
        {
            if (createwindow)
                if (!(window = SDL_CreateWindow(DOOMRETRO_NAME, windowx, windowy, width, height, windowflags)))
                    I_SDLError("SDL_CreateWindow", -1);

            if (output)
            {
                char    *temp1 = commify(width);
                char    *temp2 = commify(height);

                C_Output("A %sx%s resizable window is at (%i, %i).", temp1, temp2, windowx, windowy);

                free(temp1);
                free(temp2);
            }
        }
    }

    GetUpscaledTextureSize(width, height);

    windowid = SDL_GetWindowID(window);

    SDL_GetWindowSize(window, &displaywidth, &displayheight);

    if (createwindow && !(renderer = SDL_CreateRenderer(window, -1, rendererflags)) && !software)
    {
        if ((renderer = SDL_CreateRenderer(window, -1, (SDL_RENDERER_SOFTWARE | SDL_RENDERER_TARGETTEXTURE))))
        {
            C_Warning(1, "Scaling can't be done using " BOLD("%s")
                " and is being done in software instead.", vid_scaleapi);
        }
    }

    if (splashscreen)
    {
        if (SDL_RenderSetLogicalSize(renderer, SPLASHWIDTH, SPLASHACTUALHEIGHT) < 0)
            I_SDLError("SDL_RenderSetLogicalSize", -1);
    }
    else if (vid_widescreen || drawpillarboxes)
    {
        if (SDL_RenderSetLogicalSize(renderer, 0, 0) < 0)
            I_SDLError("SDL_RenderSetLogicalSize", -1);
    }
    else if (SDL_RenderSetLogicalSize(renderer, SCREENWIDTH, ACTUALHEIGHT) < 0)
        I_SDLError("SDL_RenderSetLogicalSize", -1);

    if (output)
    {
        int     outputscreenwidth = SCREENWIDTH;
        int     outputscreenheight = SCREENHEIGHT;
        int     outputupscaledwidth = upscaledwidth;
        int     outputupscaledheight = upscaledheight;
        bool    outputnearestlinear = nearestlinear;
        bool    outputlinearfilter = M_StringCompare(vid_scalefilter, vid_scalefilter_linear);
        char    *temp1;
        char    *temp2;
        char    *temp3;
        char    *temp4;

        if (splashscreen)
        {
            int outputwidth = width;
            int outputheight = height;

            outputscreenheight = VANILLAHEIGHT * 2;
            outputnearestlinear = M_StringCompare(vid_scalefilter_copy, vid_scalefilter_nearest_linear);
            outputlinearfilter = M_StringCompare(vid_scalefilter_copy, vid_scalefilter_linear);

            if (vid_widescreen_copy)
            {
                if (vid_aspectratio != vid_aspectratio_auto)
                {
                    if (vid_aspectratio == vid_aspectratio_16_9)
                    {
                        if ((outputheight = width * 9 / 16) > height)
                        {
                            outputwidth = height * 16 / 9;
                            outputheight = height;
                        }
                    }
                    else if (vid_aspectratio == vid_aspectratio_16_10)
                    {
                        if ((outputheight = width * 10 / 16) > height)
                        {
                            outputwidth = height * 16 / 10;
                            outputheight = height;
                        }
                    }
                    else if (vid_aspectratio == vid_aspectratio_21_9)
                    {
                        if ((outputheight = width * 9 / 21) > height)
                        {
                            outputwidth = height * 21 / 9;
                            outputheight = height;
                        }
                    }
                    else if (vid_aspectratio == vid_aspectratio_32_9)
                    {
                        if ((outputheight = width * 9 / 32) > height)
                        {
                            outputwidth = height * 32 / 9;
                            outputheight = height;
                        }
                    }
                }

                outputscreenwidth = BETWEEN(NONWIDEWIDTH,
                    ((outputwidth * ACTUALHEIGHT / outputheight + 1) & ~3), MAXWIDTH);
            }
            else
                outputscreenwidth = NONWIDEWIDTH;

            if (outputnearestlinear)
            {
                outputwidth = width;
                outputheight = height;

                if (outputwidth * ACTUALHEIGHT < outputheight * outputscreenwidth)
                    outputheight = outputwidth * ACTUALHEIGHT / outputscreenwidth;
                else
                    outputwidth = outputheight * outputscreenwidth / ACTUALHEIGHT;

                outputupscaledwidth = (outputwidth + outputscreenwidth - 1) / outputscreenwidth;
                outputupscaledheight = (outputheight + outputscreenheight - 1) / outputscreenheight;
            }
        }

        temp1 = commify(outputscreenwidth);
        temp2 = commify(outputscreenheight);
        temp3 = commify(width);
        temp4 = commify(height);

        C_Output("A software renderer is used to render every frame.");

        if (outputnearestlinear)
        {
            char    *temp5 = commify((int64_t)outputupscaledwidth * outputscreenwidth);
            char    *temp6 = commify((int64_t)outputupscaledheight * outputscreenheight);

            C_Output("Every frame is scaled up from %sx%s to %sx%s using nearest-%s interpolation "
                "and then back down to %sx%s using linear filtering.", temp1, temp2, temp5, temp6,
                (english == english_american ? "neighbor" : "neighbour"), temp3, temp4);

            free(temp5);
            free(temp6);
        }
        else if (outputlinearfilter && !software)
            C_Output("Every frame is scaled up from %sx%s to %sx%s using linear filtering.",
                temp1, temp2, temp3, temp4);
        else
            C_Output("Every frame is scaled up from %sx%s to %sx%s using nearest-%s interpolation.",
                temp1, temp2, temp3, temp4, (english == english_american ? "neighbor" : "neighbour"));

        free(temp1);
        free(temp2);
        free(temp3);
        free(temp4);
    }

    if (!SDL_GetRendererInfo(renderer, &rendererinfo))
    {
        if (M_StringCompare(rendererinfo.name, vid_scaleapi_opengl))
        {
            int major;
            int minor;

            SDL_GL_GetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, &major);
            SDL_GL_GetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, &minor);

            if (major * 10 + minor < 21)
            {
                C_Warning(1, ITALICS(DOOMRETRO_NAME) " requires at least " ITALICS("OpenGL v2.1."));

#if defined(_WIN32)
                vid_scaleapi = vid_scaleapi_direct3d;
                C_StringCVAROutput(stringize(vid_scaleapi), vid_scaleapi);
                M_SaveCVARs();

#if defined(_WIN64)
                SDL_SetHintWithPriority(SDL_HINT_RENDER_DRIVER, "direct3d11", SDL_HINT_OVERRIDE);

                if (output)
                    C_Output("This scaling is now done using hardware acceleration with "
                        ITALICS("Direct3D 11."));
#else
                SDL_SetHintWithPriority(SDL_HINT_RENDER_DRIVER, vid_scaleapi, SDL_HINT_OVERRIDE);

                if (output)
                    C_Output("This scaling is now done using hardware acceleration with "
                        ITALICS("Direct3D 9."));
#endif
#endif
            }
            else
            {
                if (output)
                    C_Output("This scaling is done using hardware acceleration with "
                        ITALICS("OpenGL v%i.%i."),
                        major, minor);

                if (!M_StringCompare(vid_scaleapi, vid_scaleapi_opengl))
                {
                    vid_scaleapi = vid_scaleapi_opengl;
                    M_SaveCVARs();
                }
            }
        }
#if defined(_WIN32)
        else if (M_StringCompare(rendererinfo.name, "direct3d11"))
        {
#if defined(_WIN64)
            if (output)
                C_Output("This scaling is done using hardware acceleration with "
                    ITALICS("Direct3D 11."));
#else
            if (output)
                C_Output("This scaling is done using hardware acceleration with "
                    ITALICS("Direct3D 9."));
#endif

            if (!M_StringCompare(vid_scaleapi, vid_scaleapi_direct3d))
            {
                vid_scaleapi = vid_scaleapi_direct3d;
                M_SaveCVARs();
            }
        }
#else
        else if (M_StringCompare(rendererinfo.name, vid_scaleapi_opengles))
        {
            if (output)
                C_Output("This scaling is done using hardware acceleration with "
                    ITALICS("OpenGL ES."));
        }
        else if (M_StringCompare(rendererinfo.name, vid_scaleapi_opengles2))
        {
            if (output)
                C_Output("This scaling is done using hardware acceleration with "
                    ITALICS("OpenGL ES 2."));
        }
#endif
        else if (M_StringCompare(rendererinfo.name, vid_scaleapi_software))
        {
            software = true;
            nearestlinear = false;

            SDL_SetHintWithPriority(SDL_HINT_RENDER_SCALE_QUALITY, vid_scalefilter_nearest, SDL_HINT_OVERRIDE);

            if (output)
                C_Output("This scaling is also done in software.");

            if (output && (M_StringCompare(vid_scalefilter, vid_scalefilter_linear)
                || M_StringCompare(vid_scalefilter, vid_scalefilter_nearest_linear)))
                C_Warning(1, "Linear filtering can't be used in software.");
        }

        refreshrate = 0;

        if (rendererinfo.flags & SDL_RENDERER_PRESENTVSYNC)
        {
            SDL_DisplayMode displaymode;

            if (!SDL_GetWindowDisplayMode(window, &displaymode))
            {
                refreshrate = displaymode.refresh_rate;

#if !defined (__APPLE__)
                if (vid_vsync == vid_vsync_adaptive && M_StringStartsWith(vid_scaleapi, "opengl"))
                    if (SDL_GL_SetSwapInterval(-1) < 0)
                        C_Warning(1, "Adaptive VSync isn't supported.");
#endif

                if (refreshrate < vid_capfps || !vid_capfps)
                {
                    if (output)
                        C_Output("The framerate is synced with the display's refresh rate of %iHz.",
                            refreshrate);
                }
                else
                {
                    if (output)
                    {
                        char    *temp = commify(vid_capfps);

                        C_Output("The framerate is capped at %s FPS.", temp);
                        free(temp);
                    }
                }
            }
        }
        else
        {
            if (output)
            {
                if (vid_vsync)
                {
                    if (M_StringCompare(rendererinfo.name, vid_scaleapi_software))
                        C_Warning(1, "The framerate can't be synced with the "
                            "display's refresh rate in software.");
                    else
                        C_Warning(1, "The framerate can't be synced with the "
                            "display's refresh rate using this graphics card.");
                }

                if (vid_capfps)
                {
                    char    *temp = commify(vid_capfps);

                    C_Output("The framerate is capped at %s FPS.", temp);
                    free(temp);
                }
                else
                    C_Output("The framerate is uncapped.");
            }
        }
    }

    if (output)
    {
        wadfile_t   *playpalwad = lumpinfo[W_CheckNumForName("PLAYPAL")]->wadfile;

        if (D_IsResourceWAD(playpalwad->path))
            C_Output("The 256-%s palette from the " BOLD("PLAYPAL") " lump in the IWAD "
                BOLD("%s") " is being used.", (english == english_american ? "color" : "colour"),
                lumpinfo[W_GetLastNumForName("PLAYPAL")]->wadfile->path);
        else
            C_Output("The 256-%s palette from the " BOLD("PLAYPAL") " lump in the %s " BOLD("%s")
                " is being used.", (english == english_american ? "color" : "colour"),
                (playpalwad->type == IWAD ? "IWAD" : "PWAD"), playpalwad->path);

        if (gammaindex == 10)
            C_Output("There is no gamma correction.");
        else
        {
            char    temp[16];

            C_Output("The gamma correction level is %s.", I_FormatGamma(r_gamma, temp, sizeof(temp)));
        }
    }

    if (!(surface = SDL_CreateRGBSurface(0, SCREENWIDTH, SCREENHEIGHT, 8, 0, 0, 0, 0)))
        I_SDLError("SDL_CreateRGBSurface", -1);

    screens[0] = surface->pixels;

    if ((pixelformat = SDL_GetWindowPixelFormat(window)) == SDL_PIXELFORMAT_UNKNOWN)
        I_SDLError("SDL_GetWindowPixelFormat", -1);

    if (!SDL_PixelFormatEnumToMasks(pixelformat, &bpp, &rmask, &gmask, &bmask, &amask))
        I_SDLError("SDL_PixelFormatEnumToMasks", -1);

    if (!(buffer = SDL_CreateRGBSurface(0, SCREENWIDTH, SCREENHEIGHT, bpp, rmask, gmask, bmask, amask)))
        I_SDLError("SDL_CreateRGBSurface", -1);

    directtextureupload = (!vid_motionblur && I_CanUploadDirectly(renderer));
    I_Blit_NearestLinear_Splash = (directtextureupload ?
        &I_Blit_NearestLinear_Splash_Direct : &I_Blit_NearestLinear_Splash_Indirect);

#if defined(_WIN32)
    I_WindowResizeBlit = (directtextureupload ? &I_WindowResizeBlit_Direct : &I_WindowResizeBlit_Indirect);
#endif

    if (nearestlinear)
        SDL_SetHintWithPriority(SDL_HINT_RENDER_SCALE_QUALITY, vid_scalefilter_nearest, SDL_HINT_OVERRIDE);

    if (!(texture = SDL_CreateTexture(renderer, pixelformat, SDL_TEXTUREACCESS_STREAMING, SCREENWIDTH, SCREENHEIGHT)))
        I_SDLError("SDL_CreateTexture", -1);

    if (nearestlinear)
    {
        SDL_SetHintWithPriority(SDL_HINT_RENDER_SCALE_QUALITY, vid_scalefilter_linear, SDL_HINT_OVERRIDE);

        if (!(texture_upscaled = SDL_CreateTexture(renderer, pixelformat, SDL_TEXTUREACCESS_TARGET,
            upscaledwidth * SCREENWIDTH, upscaledheight * SCREENHEIGHT)))
            I_SDLError("SDL_CreateTexture", -2);
    }

    if (!(palette = SDL_AllocPalette(256)))
        I_SDLError("SDL_AllocPalette", -1);

    if (SDL_SetSurfacePalette(surface, palette) < 0)
        I_SDLError("SDL_SetSurfacePalette", -1);

    I_UpdateColors();

    src_rect.w = SCREENWIDTH;
    src_rect.h = SCREENHEIGHT;
}

static void I_GetScreenDimensions(void)
{
    int width;
    int height;

    displayindex = (vid_display > 0 && vid_display <= numdisplays ? vid_display - 1 : vid_display_default - 1);

    if (vid_fullscreen)
    {
        width = displays[displayindex].w;
        height = displays[displayindex].h;
    }
    else
    {
        GetWindowSize();

        if (windowheight > displays[displayindex].h)
        {
            windowheight = displays[displayindex].h - windowborderheight;
            windowwidth = windowheight * 4 / 3;
            M_SaveCVARs();
        }

        width = windowwidth;
        height = windowheight;
    }

    SCREENHEIGHT = (splashscreen ? SPLASHHEIGHT : VANILLAHEIGHT * 2);

    drawpillarboxes = false;

    if (splashscreen)
    {
        dest_rect.w = SPLASHWIDTH;
        dest_rect.h = SPLASHACTUALHEIGHT;
        dest_rect.x = 0;
        dest_rect.y = 0;

        SCREENWIDTH = SPLASHWIDTH;
        WIDESCREENWIDTH = BETWEEN(NONWIDEWIDTH, ((width * ACTUALHEIGHT / height + 1) & ~3), MAXWIDTH);
        WIDEFOVDELTA = 0.1;
        WIDESCREENDELTA = 0;
        MAXWIDESCREENDELTA = 53;

        leftpillarwidth = 0;
        rightpillarxoffset = 0;
    }
    else if (vid_widescreen || keepwidescreenduringanim)
    {
        dest_rect.w = width;

        if (vid_aspectratio == vid_aspectratio_auto)
        {
            dest_rect.h = height;
            dest_rect.x = 0;
            dest_rect.y = 0;
        }
        else
        {
            if (vid_aspectratio == vid_aspectratio_16_9)
            {
                if ((dest_rect.h = width * 9 / 16) > height)
                {
                    dest_rect.w = height * 16 / 9;
                    dest_rect.h = height;
                }
            }
            else if (vid_aspectratio == vid_aspectratio_16_10)
            {
                if ((dest_rect.h = width * 10 / 16) > height)
                {
                    dest_rect.w = height * 16 / 10;
                    dest_rect.h = height;
                }
            }
            else if (vid_aspectratio == vid_aspectratio_21_9)
            {
                if ((dest_rect.h = width * 9 / 21) > height)
                {
                    dest_rect.w = height * 21 / 9;
                    dest_rect.h = height;
                }
            }
            else if (vid_aspectratio == vid_aspectratio_32_9)
            {
                if ((dest_rect.h = width * 9 / 32) > height)
                {
                    dest_rect.w = height * 32 / 9;
                    dest_rect.h = height;
                }
            }

            dest_rect.x = (width - dest_rect.w) / 2;
            dest_rect.y = (height - dest_rect.h) / 2;
        }

        SCREENWIDTH = BETWEEN(NONWIDEWIDTH, ((dest_rect.w * ACTUALHEIGHT / dest_rect.h + 1) & ~3), MAXWIDTH);
        WIDESCREENWIDTH = SCREENWIDTH;

        // r_fov * 0.82 is vertical FOV for 4:3 aspect ratio
        WIDEFOVDELTA = atan(dest_rect.w / (dest_rect.h / tan(r_fov * 0.82 * M_PI / 360.0))) * 360.0 / M_PI - r_fov;

        if (WIDEFOVDELTA > MAXWIDEFOVDELTA)
            WIDEFOVDELTA = MAXWIDEFOVDELTA;

        WIDESCREENDELTA = SCREENWIDTH / 4 - VANILLAWIDTH / 2;
        MAXWIDESCREENDELTA = MAX(53, WIDESCREENDELTA);

        if (keepwidescreenduringanim)
        {
            leftpillarwidth = (SCREENWIDTH - NONWIDEWIDTH) / 2;
            rightpillarxoffset = leftpillarwidth + NONWIDEWIDTH;
        }
        else
        {
            leftpillarwidth = 0;
            rightpillarxoffset = 0;
        }
    }
    else
    {
        dest_rect.w = NONWIDEWIDTH;
        dest_rect.h = ACTUALHEIGHT;
        dest_rect.x = 0;
        dest_rect.y = 0;

        SCREENWIDTH = NONWIDEWIDTH;
        WIDESCREENWIDTH = BETWEEN(NONWIDEWIDTH, ((width * ACTUALHEIGHT / height + 1) & ~3), MAXWIDTH);
        WIDEFOVDELTA = 0.1;
        WIDESCREENDELTA = 0;
        MAXWIDESCREENDELTA = 53;

        leftpillarwidth = 0;
        rightpillarxoffset = 0;
    }

    SCREENAREA = SCREENWIDTH * SCREENHEIGHT;

    clearfunc = (dest_rect.x == 0 && dest_rect.y == 0 && dest_rect.w == width && dest_rect.h == height ?
        nullfunc : I_ClearRenderer);

    GetPixelSize();
}

void I_RestartGraphics(const bool recreatewindow)
{
    bool    textinputactive = false;

    if (recreatewindow && processingevents)
    {
        pendinggraphicsrestart = true;
        pendingrecreatewindow = true;
        return;
    }

    if (recreatewindow && SDL_IsTextInputActive())
    {
        textinputactive = true;
        SDL_StopTextInput();
    }

    const int olddisplay = (recreatewindow ? SDL_GetWindowDisplayIndex(window) : displayindex);

    I_GetScreenDimensions();

    const bool changedisplay = (recreatewindow && olddisplay != displayindex);

    if (changedisplay && mapwindow && am_display == displayindex + 1)
    {
        I_DestroyExternalAutomap();
        C_Warning(1, "The external automap can't be shown on display %i.", am_display);
    }

    if (recreatewindow)
        SDL_DestroyWindow(window);

    SetVideoMode(recreatewindow, false, changedisplay && !vid_fullscreen);

#if defined(_WIN32)
    if (recreatewindow)
        I_InitWindows();
#endif

    if (changedisplay && !mapwindow && am_external && am_display == olddisplay + 1
        && I_CreateExternalAutomap() && gamestate == GS_LEVEL)
        AM_Start(false);

    I_UpdateBlitFunc(false);

    AM_SetAutomapSize(r_screensize);

    if (!mapwindow)
        mapscreen = *screens;

    M_SetWindowCaption();

    C_ResetWrappedLines();

    setsizeneeded = true;

    if (textinputactive)
        SDL_StartTextInput();

    if (r_playerweapon)
        skippsprinterp = 2;
}

void I_ToggleFullscreen(const bool output)
{
    if (SDL_SetWindowFullscreen(window,
        (vid_fullscreen ? 0 : (vid_borderlesswindow ? SDL_WINDOW_FULLSCREEN_DESKTOP : SDL_WINDOW_FULLSCREEN))) < 0)
    {
        menuactive = false;
        C_ShowConsole(false);
        C_Warning(0, "Unable to switch to %s.", (vid_fullscreen ? "a window" : "fullscreen"));
        return;
    }

    vid_fullscreen = !vid_fullscreen;
    I_RestartGraphics(vid_fullscreen && !vid_borderlesswindow);
    S_StartSound(NULL, sfx_stnmov);
    M_SaveCVARs();

    if (nearestlinear)
        I_UpdateBlitFunc(viewplayer && viewplayer->damagecount);

    if (vid_fullscreen)
    {
        if (output)
            C_StringCVAROutput(stringize(vid_fullscreen), "on");
    }
    else
    {
        if (output)
            C_StringCVAROutput(stringize(vid_fullscreen), "off");

        SDL_SetWindowSize(window, windowwidth, windowheight);

        displaywidth = windowwidth;
        displayheight = windowheight;

        PositionOnCurrentDisplay();
    }
}

static void I_InitPaletteTables(void)
{
    for (int i = 0; i < GAMMALEVELS; i++)
        for (int j = 0; j < 256; j++)
            gammatable[i][j] = (byte)(powf(j / 255.0f, 1.0f / gammalevels[i]) * 255.0f + 0.5f);
}

void I_SetGamma(const float value)
{
    for (gammaindex = 0; gammaindex < GAMMALEVELS && gammalevels[gammaindex] != value; gammaindex++);

    if (gammaindex == GAMMALEVELS)
        for (gammaindex = 0; gammalevels[gammaindex] != r_gamma_default; gammaindex++);
}

// Formats a gamma level to two decimal places, except for whole numbers (e.g. 0.90, 1.10 and 2.0).
const char *I_FormatGamma(const float value, char *buffer, const int size)
{
    size_t  len;

    if (value == 1.0f)
        return "off";

    M_snprintf(buffer, size, "%.2f", value);
    len = strlen(buffer);

    if (len >= 2 && buffer[len - 1] == '0' && buffer[len - 2] == '0')
        buffer[len - 1] = '\0';

    return buffer;
}

void I_InitKeyboard(void)
{
    if (keyboardalwaysrun == KEY_CAPSLOCK)
    {
        capslock = GetCapsLockState();

        if (!startupcapslockset)
        {
            startupcapslock = capslock;
            startupcapslockset = true;
        }

#if defined(_WIN32)
        if (alwaysrun != capslock)
            ToggleCapsLockState();
#elif defined(X11)
        if (alwaysrun && !capslock)
            SetCapsLockState(true);
        else if (!alwaysrun && capslock)
            SetCapsLockState(false);
#endif
    }
}

void I_InitGraphics(void)
{
    SDL_version linked = { 0 };

    SDL_GetVersion(&linked);

    if (linked.major != SDL_MAJOR_VERSION
        || linked.minor != SDL_MINOR_VERSION
        || linked.patch != SDL_PATCHLEVEL)
        C_Warning(0, "The wrong version of " BOLD(SDL_FILENAME) " was found. " ITALICS(DOOMRETRO_NAME)
            " was built using v%i.%i.%i of the " ITALICS("SDL (Simple DirectMedia Layer)") " library.",
            SDL_MAJOR_VERSION, SDL_MINOR_VERSION, SDL_PATCHLEVEL);

    performancecounter = SDL_GetPerformanceCounter();
    performancefrequency = SDL_GetPerformanceFrequency();
    I_ResetFPSCounter();

    for (int i = 0; i < NUMKEYS; i++)
        keys[i] = true;

    keys['v'] = keys['V'] = false;
    keys['s'] = keys['S'] = false;
    keys['i'] = keys['I'] = false;
    keys['r'] = keys['R'] = false;
    keys['a'] = keys['A'] = false;
    keys['l'] = keys['L'] = false;

    PLAYPAL = (harmony ? W_CacheLastLumpName("PLAYPAL") : W_CacheLumpName("PLAYPAL"));
    I_InitTintTables(PLAYPAL);
    I_InitColors(PLAYPAL);

    I_InitPaletteTables();
    I_SetGamma(r_gamma);

#if !defined(_WIN32)
    if (*vid_driver)
        SDL_setenv("SDL_VIDEODRIVER", vid_driver, true);
#endif

    GetDisplays();

#if defined(_DEBUG)
    vid_fullscreen = false;
#endif

    vid_scalefilter_copy = M_StringDuplicate(vid_scalefilter);
    vid_scalefilter = vid_scalefilter_linear;

    vid_widescreen_copy = vid_widescreen;
    vid_widescreen = false;

    I_GetScreenDimensions();

#if defined(_WIN32)
    SDL_SetHintWithPriority(SDL_HINT_VIDEO_MINIMIZE_ON_FOCUS_LOSS, "1", SDL_HINT_OVERRIDE);
#endif

    SDL_SetHintWithPriority(SDL_HINT_RENDER_BATCHING, "0", SDL_HINT_OVERRIDE);
    SDL_SetHintWithPriority(SDL_HINT_MOUSE_RELATIVE_MODE_CENTER, "0", SDL_HINT_OVERRIDE);
    SDL_SetHintWithPriority(SDL_HINT_MOUSE_RELATIVE_MODE_WARP, "0", SDL_HINT_OVERRIDE);
    SDL_SetHintWithPriority(SDL_HINT_MOUSE_RELATIVE_SCALING, "0", SDL_HINT_OVERRIDE);
    SDL_SetHintWithPriority(SDL_HINT_IME_INTERNAL_EDITING, "0", SDL_HINT_OVERRIDE);

    if (vid_fullscreen)
        SDL_ShowCursor(SDL_DISABLE);

#if defined(_WIN32)
    I_BeginStartupFade();
#endif

    SetVideoMode(true, true, false);

    I_CreateExternalAutomap();

    if (vid_fullscreen)
        SetShowCursor(false);

    SDL_EventState(SDL_MOUSEMOTION, SDL_IGNORE);

#if defined(_WIN32)
    I_InitWindows();
#endif

    SDL_SetWindowTitle(window, DOOMRETRO_NAME);

    I_UpdateBlitFunc(false);

    SDL_SetRenderDrawColor(renderer, 0, 0, 0, SDL_ALPHA_OPAQUE);
    SDL_RenderClear(renderer);
    SDL_RenderPresent(renderer);

#if defined(_WIN32)
    I_EndStartupFade();
#endif

    if (mapwindow)
    {
        SDL_SetRenderDrawColor(maprenderer, 0, 0, 0, SDL_ALPHA_OPAQUE);
        SDL_RenderClear(maprenderer);
        SDL_RenderPresent(maprenderer);
    }

    SDL_StopTextInput();
}
