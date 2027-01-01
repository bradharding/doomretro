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

#include "c_cmds.h"
#include "doomstat.h"
#include "hu_stuff.h"
#include "i_colors.h"
#include "i_controller.h"
#include "i_video.h"
#include "m_controls.h"
#include "m_help.h"
#include "m_misc.h"
#include "v_data.h"
#include "v_video.h"

static const byte   heading[] = {   4,  80,  81,  83,  85,  87,  89,  91,  92,  95,  97,  98, 100, 102, 104, 106 };
static const byte   brown[]   = { 213, 213,  59,  61,  63,  64,  65,  66,  68,  69,  71,  72,  73,  74,  76, 237 };
static const byte   green[]   = { 112, 113, 114, 115, 115, 116, 117, 118, 119, 120, 120, 121, 122, 123, 123, 124 };
static const byte   orange[]  = { 217, 217, 218, 220, 220, 220, 223, 232, 166, 166, 166, 167, 167, 239, 239, 239 };

static int M_HelpText(int x, int y, const char *text, const byte *translation, int origin, int rowwidth)
{
    const int   available = HELPWIDTH - origin;
    const int   width = MAX(available, rowwidth);
    const char  *start = text;

    while (*text)
    {
        const int   c = toupper((unsigned char)*text++);
        const char  *glyph;
        int         stride;

        if (c == '~')
            glyph = tilde;
        else if (c >= 1 && c <= 3)
            glyph = playstationbuttons[c - 1];
        else if (c >= HU_FONTSTART && c <= HU_FONTEND)
            glyph = smallcharset[c - HU_FONTSTART];
        else
        {
            x += 3;
            continue;
        }

        stride = (int)strlen(glyph) / 10;

        if (c == '.' && text - 1 > start && text[-2] == '/')
            x--;

        if (translation)
            for (int col = 0; col < stride - 1; col++)
            {
                const int   left = origin * 2 + (x + col - origin) * 2 * available / width;
                const int   right = origin * 2 + (x + col + 1 - origin) * 2 * available / width;

                for (int row = 0; row < 10; row++)
                {
                    const byte  src = glyph[row * stride + col];

                    if (src >= RED1 && src <= BROWN2)
                        for (int xx = left; xx < right; xx++)
                        {
                            byte    *dot = *screens + (y + row - 1) * 2 * SCREENWIDTH + (WIDESCREENDELTA + 2) * 2 + xx;

                            dot[0] = dot[SCREENWIDTH] = nearestcolors[translation[src - RED1]];
                            dot += SCREENWIDTH * 2 + 2;
                            dot[0] = black40[dot[0]];
                            dot[SCREENWIDTH] = black40[dot[SCREENWIDTH]];
                        }
                }
            }

        x += stride - 2;

        if (c == ',' || c == '1' || c == '/' || c == '+')
            x++;

        if (c == '+' && *text != '/')
            x++;
    }

    return x;
}

static int M_HelpWidth(const char *text)
{
    return M_HelpText(0, 0, text, NULL, 0, 0);
}

static const action_t *M_HelpAction(const char *name)
{
    const action_t  *action = actions;

    while (*action->action && strcmp(action->action, name))
        action++;

    return action;
}

static const char *M_ControlName(controltype_t type, int value, bool compact)
{
    if (type == keyboardcontrol)
    {
        if (value == KEY_ESCAPE)
            return "ESC";
        else if (value == '`')
            return "~";
        else if (value == '=')
            return "+";
        else if (value == KEY_UPARROW)
            return (compact ? "UP" : "UP ARROW");
        else if (value == KEY_DOWNARROW)
            return (compact ? "DOWN" : "DOWN ARROW");
        else if (value == KEY_LEFTARROW)
            return (compact ? "LEFT" : "LEFT ARROW");
        else if (value == KEY_RIGHTARROW)
            return (compact ? "RIGHT" : "RIGHT ARROW");
    }
    else if (type == mousecontrol)
    {
        if (value == 0)
            return (compact ? "M1" : "LEFT MOUSE BUTTON");
        else if (value == 1)
            return (compact ? "M2" : "RIGHT MOUSE BUTTON");
        else if (value == 2)
            return (compact ? "M3" : "MIDDLE MOUSE BUTTON");
    }
    else
    {
        const SDL_GameControllerType    controllertype = I_GetControllerType();
        const bool                      playstation = (controllertype == SDL_CONTROLLER_TYPE_PS3
                                            || controllertype == SDL_CONTROLLER_TYPE_PS4
                                            || controllertype == SDL_CONTROLLER_TYPE_PS5);

        if (value == CONTROLLER_A)
            return (playstation ? (compact ? "X" : "X BUTTON") : (compact ? "A" : "A BUTTON"));
        else if (value == CONTROLLER_B)
            return (playstation ? (compact ? HELPCIRCLE : HELPCIRCLE " BUTTON") : (compact ? "B" : "B BUTTON"));
        else if (value == CONTROLLER_X)
            return (playstation ? (compact ? HELPSQUARE : HELPSQUARE " BUTTON") : (compact ? "X" : "X BUTTON"));
        else if (value == CONTROLLER_Y)
            return (playstation ? (compact ? HELPTRIANGLE : HELPTRIANGLE " BUTTON") : (compact ? "Y" : "Y BUTTON"));
        else if (value == CONTROLLER_START)
        {
            if (controllertype == SDL_CONTROLLER_TYPE_PS4 || controllertype == SDL_CONTROLLER_TYPE_PS5)
                return (compact ? "OPTIONS" : "OPTIONS BUTTON");
            else if (controllertype == SDL_CONTROLLER_TYPE_XBOXONE)
                return (compact ? "MENU" : "MENU BUTTON");
            else
                return (compact ? "START" : "START BUTTON");
        }
        else if (value == CONTROLLER_BACK)
        {
            if (controllertype == SDL_CONTROLLER_TYPE_PS3)
                return (compact ? "SELECT" : "SELECT BUTTON");
            else if (controllertype == SDL_CONTROLLER_TYPE_PS4)
                return (compact ? "SHARE" : "SHARE BUTTON");
            else if (controllertype == SDL_CONTROLLER_TYPE_PS5)
                return (compact ? "CREATE" : "CREATE BUTTON");
            else if (controllertype == SDL_CONTROLLER_TYPE_XBOXONE)
                return (compact ? "VIEW" : "VIEW BUTTON");
            else
                return (compact ? "BACK" : "BACK BUTTON");
        }
        else if (value == CONTROLLER_LEFT_THUMB)
            return (compact ? "LS" : "LEFT THUMBSTICK");
        else if (value == CONTROLLER_RIGHT_THUMB)
            return (compact ? "RS" : "RIGHT THUMBSTICK");
        else if (value == CONTROLLER_LEFT_SHOULDER)
            return (compact ? "LB" : "LEFT SHOULDER");
        else if (value == CONTROLLER_RIGHT_SHOULDER)
            return (compact ? "RB" : "RIGHT SHOULDER");
        else if (value == CONTROLLER_LEFT_TRIGGER)
            return (compact ? "LT" : "LEFT TRIGGER");
        else if (value == CONTROLLER_RIGHT_TRIGGER)
            return (compact ? "RT" : "RIGHT TRIGGER");
    }

    for (const control_t *control = controls; control->type; control++)
        if (control->type == type && control->value == value)
            return control->control;

    return "NONE";
}

static void M_AddBinding(char *text, const char *binding)
{
    const int   len = (int)strlen(text);

    M_snprintf(text + len, BINDLEN - len, "%s%s", (len ? ", " : ""), binding);
}

static void M_AddControls(char *text, controltype_t type, const int *first, const int *second, bool compact)
{
    const int   empty = (type == mousecontrol ? -1 : 0);
    const int   a = (first ? *first : empty);
    const int   b = (second ? *second : empty);

    if (a == empty && b == empty)
        return;

    if (!second)
        M_AddBinding(text, M_ControlName(type, a, compact));
    else if (type == mousecontrol && a == MOUSE_WHEELUP && b == MOUSE_WHEELDOWN)
        M_AddBinding(text, (compact ? "WHEEL" : "MOUSEWHEEL"));
    else if (!compact && type == controllercontrol && a == CONTROLLER_LEFT_SHOULDER && b == CONTROLLER_RIGHT_SHOULDER)
        M_AddBinding(text, "LEFT/RIGHT SHOULDER");
    else
    {
        char    pair[64];

        M_snprintf(pair, sizeof(pair), "%s/%s", M_ControlName(type, a, compact), M_ControlName(type, b, compact));
        M_AddBinding(text, pair);
    }
}

static void M_HelpBindings(char *text, const helpitem_t *item, bool compact)
{
    const action_t  *a;
    const action_t  *b;

    if (*item->key != '+')
    {
        M_StringCopy(text, item->key, BINDLEN);
        return;
    }

    a = M_HelpAction(item->key);
    b = (item->pair ? M_HelpAction(item->pair) : NULL);
    *text = '\0';

    M_AddControls(text, keyboardcontrol, a->keyboard1, (b ? b->keyboard1 : NULL), compact);
    M_AddControls(text, keyboardcontrol, a->keyboard2, (b ? b->keyboard2 : NULL), compact);
    M_AddControls(text, mousecontrol, a->mouse1, (b ? b->mouse1 : NULL), compact);

    if (usingcontroller)
    {
        M_AddControls(text, controllercontrol, a->controller1, (b ? b->controller1 : NULL), compact);
        M_AddControls(text, controllercontrol, a->controller2, (b ? b->controller2 : NULL), compact);
    }
}

static void M_DrawHelpRow(const helprow_t *row, const byte *color)
{
    char        bindings[4][BINDLEN];
    int         keywidth[4];
    int         widths[4];
    const int   y = row->y;
    const bool  functionkeys = (y >= 37 && y <= 61);
    const char  *separator = " = ";
    int         count = 0;
    int         total;
    int         extra;
    int         x = 0;

    while (count < arrlen(row->items) && row->items[count].key)
        count++;

    for (int compact = 0; compact <= 1; compact++)
    {
        total = 0;

        for (int i = 0; i < count; i++)
        {
            const helpitem_t    *item = &row->items[i];

            M_HelpBindings(bindings[i], item, compact);

            if (!*bindings[i])
                M_StringCopy(bindings[i], "UNBOUND", BINDLEN);

            keywidth[i] = M_HelpWidth(bindings[i]);

            if (functionkeys && !i)
                keywidth[i] = 13;
            else if (keywidth[i] < 7 && *bindings[i] != '~')
                keywidth[i] = 7;

            widths[i] = keywidth[i] + M_HelpWidth(separator) + M_HelpWidth(item->label);
            total += widths[i];
        }

        if (total + (count - 1) * 4 <= HELPWIDTH + 10)
            break;
    }

    extra = (count > 1 ? MAX((count - 1) * 4, HELPWIDTH - total) : 0);
    total += extra;

    for (int i = 0; i < count; i++)
    {
        int start = x + (i ? (extra * i + (count - 1) / 2) / (count - 1) : 0);

        if (functionkeys && i == 1)
            start = MAX(x + 4, MIN((total - widths[i]) / 2 + 1, total - widths[2] - widths[i] - 4));

        M_HelpText(start, y, bindings[i], brown, 0, total);
        start = M_HelpText(start + keywidth[i], y, separator, color, 0, total);
        M_HelpText(start, y, row->items[i].label, color, 0, total);
        x += widths[i];
    }
}

static void M_DrawMovement(const byte *color)
{
    static const helpitem_t items[] =
    {
        { "+forward",    "FORWARD/BACK",    "+back"        },
        { "+left",       "TURN LEFT/RIGHT", "+right"       },
        { "+run",        "RUN",             NULL           },
        { "+alwaysrun",  "ALWAYS RUN",      NULL           },
        { "+strafeleft", "STRAFE",          "+straferight" },
        { "+fire",       "FIRE",            NULL           },
        { "+use",        "USE",             NULL           }
    };

    const helpitem_t strafe =
    {
        "+strafe", NULL, NULL
    };

    for (int i = 0; i < arrlen(items); i++)
    {
        const int   y = 139 + i * 8 + (i >= 5 ? 3 : 0);
        const int   end = M_HelpText(0, y, items[i].label, brown, 0, 0);
        int         x = 115;
        char        text[BINDLEN];

        if (i >= 5)
            x = M_HelpText(end, y, " = ", color, 0, 0);
        else
            for (int dot = 109; dot >= end + 2; dot -= 5)
                M_HelpText(dot, y, ".", color, 0, 0);

        for (int compact = 0; compact <= 1; compact++)
        {
            const bool  left = (i == 1 ? joy_swapthumbsticks : !joy_swapthumbsticks);
            const char  *stick = (left ? (compact ? "L STICK" : "LEFT THUMBSTICK") :
                            (compact ? "R STICK" : "RIGHT THUMBSTICK"));

            M_HelpBindings(text, &items[i], compact);

            if ((i == 0 || i == 1) && usingcontroller)
                M_AddBinding(text, (joy_thumbsticks == 1 ? "THUMBSTICK" : stick));
            else if (i == 4)
            {
                char    modifier[BINDLEN];

                M_HelpBindings(modifier, &strafe, compact);

                if (*modifier)
                {
                    char    keys[BINDLEN];

                    M_StringCopy(keys, text, sizeof(keys));
                    M_snprintf(text, sizeof(text), "%s+%s", modifier,
                        (keyboardleft == KEY_LEFTARROW && keyboardright == KEY_RIGHTARROW ? "ARROW" : "TURN"));

                    if (*keys)
                        M_AddBinding(text, keys);
                }

                if (joy_thumbsticks == 2 && usingcontroller)
                    M_AddBinding(text, stick);
            }

            if (x + M_HelpWidth(text) <= HELPWIDTH)
                break;
        }

        if (!*text)
            M_StringCopy(text, "UNBOUND", sizeof(text));

        M_HelpText(x, y, text, color, x, M_HelpWidth(text));
    }
}

void M_DrawHelpText(void)
{
    const helprow_t rows[] =
    {
        {
            3,
            {
                { "+menu",    "MENU"    },
                { "+automap", "AUTOMAP" }
            }
        },
        {
            11,
            {
                { "PAUSE",       "PAUSE GAME" },
                { "+screenshot", "SCREENSHOT" }
            }
        },
        {
            19,
            {
                { "ALT+ENTER", "FULLSCREEN/WINDOW" },
                { "+console",  "CONSOLE"           }
            }
        },
        {
            37,
            {
                { "F1", "HELP"           },
                { "F5", "GRAPHIC DETAIL" },
                { "F9", "QUICKLOAD"      }
            }
        },
        {
            45,
            {
                { "F2",  "SAVE GAME" },
                { "F6",  "QUICKSAVE" },
                { "F10", "QUIT GAME" }
            }
        },
        {
            53,
            {
                { "F3",  "LOAD GAME"   },
                { "F7",  "END GAME"    },
                { "F11", "GAMMA LEVEL" }
            }
        },
        {
            61,
            {
                { "F4",      "SOUND VOLUME"             },
                { "F8",      "MESSAGES"                 },
                { "+sizeup", "SCREEN SIZE", "+sizedown" }
            }
        },
        {
            79,
            {
                { "+followmode", "FOLLOW MODE"            },
                { "+rotatemode", "ROTATE MODE"            },
                { "+path",       "PATH"                   },
                { "+zoomin",     "ZOOM",       "+zoomout" }
            }
        },
        {
            87,
            {
                { "+grid",      "GRID"          },
                { "+mark",      "ADD MARK"      },
                { "+clearmark", "CLEAR MARK(S)" },
                { "+fullzoom",  "FULL ZOOM"     }
            }
        },
        {
            105,
            {
                { "+weapon1", "FISTS/CHAINSAW"                                  },
                { "+weapon2", "PISTOL"                                          },
                { "+weapon3", (gamemode == commercial ? "SHOTGUNS" : "SHOTGUN") },
                { "+weapon4", "CHAINGUN"                                        }
            }
        },
        {
            113,
            {
                { "+weapon5",                                  "ROCKET LAUNCHER"                               },
                { (gamemode == shareware ? NULL : "+weapon6"), (legacyofrust ? "INCINERATOR" : "PLASMA RIFLE") },
                { "+weapon7",                                  (legacyofrust ? "CALAMITY BLADE" : "BFG-9000")  }
            }
        },
        {
            121,
            {
                { "+prevweapon", "PREV/NEXT WEAPON", "+nextweapon" }
            }
        }
    };

    const byte  *color = (gamemode == commercial ? orange : green);

    M_HelpText(0, 29, "FUNCTION KEYS", heading, 0, 0);
    M_HelpText(0, 71, "AUTOMAP", heading, 0, 0);
    M_HelpText(0, 97, "WEAPONS", heading, 0, 0);
    M_HelpText(0, 131, "MOVEMENT", heading, 0, 0);

    for (int i = 0; i < arrlen(rows); i++)
        M_DrawHelpRow(&rows[i], color);

    M_DrawMovement(color);
}
