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

#include "c_console.h"
#include "doomstat.h"
#include "i_controller.h"
#include "m_config.h"
#include "m_menu.h"
#include "m_misc.h"

static SDL_GameController   *controller;
static bool                 controllerrumbles;

int                         controllerbuttons = 0;
short                       controllerthumbLX = 0;
short                       controllerthumbLY = 0;
short                       controllerthumbRX = 0;
short                       controllerthumbRY = 0;
bool                        controllertouchpaddown = false;
float                       controllertouchpaddx = 0.0f;
float                       controllertouchpaddy = 0.0f;
float                       controllergyroyaw = 0.0f;
float                       controllergyropitch = 0.0f;
float                       controllerhorizontalsensitivity;
float                       controllerverticalsensitivity;
short                       controllerleftdeadzone;
short                       controllerrightdeadzone;

int                         barrelrumbletics = 0;
int                         damagerumbletics = 0;
int                         pickuprumbletics = 0;
int                         weaponrumbletics = 0;
int                         idlechainsawrumblestrength;
int                         restoredrumblestrength;

char                        *selectbutton = "A";

static short                prevLX = 0;
static short                prevLY = 0;
static short                prevRX = 0;
static short                prevRY = 0;
static float                prevtouchpadx;
static float                prevtouchpady;
static bool                 gyroenabled;
static uint32_t             gyrotime;

static char *GetControllerName(void)
{
    const char  *name = SDL_GameControllerName(controller);

    if (name)
        return M_StringJoin("A controller called \"", name, "\" is connected.", NULL);
    else
        return "A controller is connected.";
}

#if SDL_VERSION_ATLEAST(2, 12, 0)
static char *GetControllerType(void)
{
    SDL_GameControllerType  type = SDL_GameControllerGetType(controller);

    if (type == SDL_CONTROLLER_TYPE_XBOX360)
        return "A " ITALICS("Microsoft Xbox 360") " controller is connected.";
    else if (type == SDL_CONTROLLER_TYPE_XBOXONE)
        return "A " ITALICS("Microsoft Xbox One") " controller is connected.";
    else if (type == SDL_CONTROLLER_TYPE_PS3)
    {
        selectbutton = "X";
        return "A " ITALICS("Sony PlayStation 3 DualShock") " controller is connected.";
    }
    else if (type == SDL_CONTROLLER_TYPE_PS4)
    {
        selectbutton = "X";
        return "A " ITALICS("Sony PlayStation 4 DualShock") " controller is connected.";
    }
    else if (type == SDL_CONTROLLER_TYPE_NINTENDO_SWITCH_PRO)
        return "A " ITALICS("Nintendo Switch Pro") " controller is connected.";
    else if (type == SDL_CONTROLLER_TYPE_VIRTUAL)
        return "A virtual controller is connected.";
    else if (type == SDL_CONTROLLER_TYPE_PS5)
    {
        selectbutton = "X";
        return "A " ITALICS("Sony PlayStation 5 DualSense") " controller is connected.";
    }
    else if (type == SDL_CONTROLLER_TYPE_AMAZON_LUNA)
        return "An " ITALICS("Amazon Luna") " controller is connected.";
    else if (type == SDL_CONTROLLER_TYPE_GOOGLE_STADIA)
        return "A " ITALICS("Google Stadia") " controller is connected.";
    else if (type == SDL_CONTROLLER_TYPE_NVIDIA_SHIELD)
        return "An " ITALICS("Nvidia Shield") " controller is connected.";
    else if (type == SDL_CONTROLLER_TYPE_NINTENDO_SWITCH_JOYCON_LEFT)
        return "A " ITALICS("Nintendo Switch's") " left joycon is connected.";
    else if (type == SDL_CONTROLLER_TYPE_NINTENDO_SWITCH_JOYCON_RIGHT)
        return "A " ITALICS("Nintendo Switch's") " right joycon is connected.";
    else if (type == SDL_CONTROLLER_TYPE_NINTENDO_SWITCH_JOYCON_PAIR)
        return "A " ITALICS("Nintendo Switch's") " left and right joycons are connected.";
    else
        return GetControllerName();
}
#endif

void I_InitController(void)
{
    if (controller)
        return;

#if defined(SDL_HINT_JOYSTICK_HIDAPI_PS4_RUMBLE)
    SDL_SetHintWithPriority(SDL_HINT_JOYSTICK_HIDAPI_PS4_RUMBLE, "1", SDL_HINT_OVERRIDE);
#endif

#if defined(SDL_HINT_JOYSTICK_HIDAPI_PS5_RUMBLE)
    SDL_SetHintWithPriority(SDL_HINT_JOYSTICK_HIDAPI_PS5_RUMBLE, "1", SDL_HINT_OVERRIDE);
#endif

    SDL_SetHintWithPriority(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1", SDL_HINT_OVERRIDE);

#if defined(_WIN32)
    SDL_SetHintWithPriority(SDL_HINT_JOYSTICK_RAWINPUT, "0", SDL_HINT_OVERRIDE);
#endif

    SDL_EventState(SDL_JOYAXISMOTION, SDL_IGNORE);
    SDL_EventState(SDL_JOYBALLMOTION, SDL_IGNORE);
    SDL_EventState(SDL_JOYHATMOTION, SDL_IGNORE);
    SDL_EventState(SDL_JOYBUTTONDOWN, SDL_IGNORE);
    SDL_EventState(SDL_JOYBUTTONUP, SDL_IGNORE);

#if SDL_VERSION_ATLEAST(2, 24, 0)
    SDL_EventState(SDL_JOYBATTERYUPDATED, SDL_IGNORE);
#endif

    SDL_EventState(SDL_CONTROLLERAXISMOTION, SDL_IGNORE);
    SDL_EventState(SDL_CONTROLLERBUTTONDOWN, SDL_IGNORE);
    SDL_EventState(SDL_CONTROLLERBUTTONUP, SDL_IGNORE);
    SDL_EventState(SDL_CONTROLLERDEVICEREMAPPED, SDL_IGNORE);
    SDL_EventState(SDL_CONTROLLERTOUCHPADDOWN, SDL_IGNORE);
    SDL_EventState(SDL_CONTROLLERTOUCHPADMOTION, SDL_IGNORE);
    SDL_EventState(SDL_CONTROLLERTOUCHPADUP, SDL_IGNORE);
    SDL_EventState(SDL_CONTROLLERSENSORUPDATE, SDL_IGNORE);

    for (int i = 0, numjoysticks = SDL_NumJoysticks(); i < numjoysticks; i++)
        if (SDL_IsGameController(i) && (controller = SDL_GameControllerOpen(i)))
        {
            const bool  rumble = (joy_rumble_barrels || joy_rumble_damage || joy_rumble_fall
                            || joy_rumble_pickup || joy_rumble_weapons);

#if SDL_VERSION_ATLEAST(2, 12, 0)
            C_Output(GetControllerType());
#else
            C_Output(GetControllerName());
#endif

#if SDL_VERSION_ATLEAST(2, 18, 0)
            if (SDL_GameControllerHasRumble(controller))
            {
                controllerrumbles = true;

                if (rumble)
                    C_Output("This controller will rumble in certain situations.");
            }
            else if (rumble)
                C_Warning(1, "This controller doesn't rumble!");
#else
            if (rumble)
                C_Warning(1, "This controller doesn't rumble!");
#endif

#if SDL_VERSION_ATLEAST(2, 14, 0)
            if (SDL_GameControllerHasLED(controller))
                C_Output("This controller has LEDs that will change color based on your health.");
#endif

#if SDL_VERSION_ATLEAST(2, 0, 14)
            if (SDL_GameControllerHasSensor(controller, SDL_SENSOR_GYRO))
                C_Output("This controller has a gyro that can be used to aim.");
            else if (joy_gyro)
                C_Warning(1, "This controller doesn't have a gyro!");
#endif

            I_SetControllerLeftDeadZone();
            I_SetControllerRightDeadZone();
            I_SetControllerHorizontalSensitivity();
            I_SetControllerVerticalSensitivity();

#if SDL_VERSION_ATLEAST(2, 14, 0)
            SDL_GameControllerSetLED(controller, 0, 255, 0);
#endif

            return;
        }
}

void I_ShutdownController(void)
{
    if (!controller)
        return;

    C_Warning(1, "The controller was disconnected!");

#if SDL_VERSION_ATLEAST(2, 14, 0)
    SDL_GameControllerSetLED(controller, 0, 0, 255);
#endif

    SDL_GameControllerClose(controller);

    M_CancelMenuInputPress(true);
    controller = NULL;
    controllerrumbles = false;
    usingcontroller = false;
    controllerbuttons = 0;
    controllerthumbLX = 0;
    controllerthumbLY = 0;
    controllerthumbRX = 0;
    controllerthumbRY = 0;
    prevLX = 0;
    prevLY = 0;
    prevRX = 0;
    prevRY = 0;
    controllertouchpaddown = false;
    controllertouchpaddx = 0.0f;
    controllertouchpaddy = 0.0f;
    prevtouchpadx = 0.0f;
    prevtouchpady = 0.0f;
    gyroenabled = false;
    controllergyroyaw = 0.0f;
    controllergyropitch = 0.0f;
}

void I_ShutdownControllerDevice(const int id)
{
    if (!controller)
        return;

    if (SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(controller)) == id)
        I_ShutdownController();
}

SDL_GameControllerType I_GetControllerType(void)
{
    return (controller ? SDL_GameControllerGetType(controller) : SDL_CONTROLLER_TYPE_UNKNOWN);
}

void I_ControllerRumble(const short low, const short high)
{
    if (!controllerrumbles || !usingcontroller)
        return;

    SDL_GameControllerRumble(controller, MIN(low, USHRT_MAX), MIN(high, USHRT_MAX), UINT_MAX);
}

void I_UpdateControllerLEDByHealth(int health)
{
#if SDL_VERSION_ATLEAST(2, 14, 0)
    if (!controller)
        return;

    if (health <= 0)
        SDL_GameControllerSetLED(controller, 64, 0, 0);
    else if (health <= 25)
        SDL_GameControllerSetLED(controller, 255, 0, 0);
    else if (health <= 50)
        SDL_GameControllerSetLED(controller, 255, 128, 0);
    else if (health <= 75)
        SDL_GameControllerSetLED(controller, 255, 255, 0);
    else
        SDL_GameControllerSetLED(controller, 0, 255, 0);
#endif
}

static void I_UpdateControllerGyro(void)
{
#if SDL_VERSION_ATLEAST(2, 0, 14)
    if (joy_gyro == gyroenabled || !SDL_GameControllerHasSensor(controller, SDL_SENSOR_GYRO))
        return;

    SDL_GameControllerSetSensorEnabled(controller, SDL_SENSOR_GYRO, (joy_gyro ? SDL_TRUE : SDL_FALSE));
    SDL_EventState(SDL_CONTROLLERSENSORUPDATE, (joy_gyro ? SDL_ENABLE : SDL_IGNORE));

    gyroenabled = joy_gyro;
    gyrotime = 0;
    controllergyroyaw = 0.0f;
    controllergyropitch = 0.0f;
#endif
}

void I_ReadControllerSensor(const SDL_ControllerSensorEvent *event)
{
#if SDL_VERSION_ATLEAST(2, 0, 14)
    float       x, y;
    float       speed;
    float       scale;
    uint32_t    interval;

    if (!gyroenabled
        || event->sensor != SDL_SENSOR_GYRO
        || event->which != SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(controller)))
        return;

    interval = (gyrotime ? MIN(event->timestamp - gyrotime, GYRO_MAX_INTERVAL) : 0);
    gyrotime = event->timestamp;

    x = event->data[0];
    y = event->data[1];
    speed = sqrtf(x * x + y * y);
    scale = interval / 1000.0f;

    if (speed < GYRO_TIGHTENING_THRESHOLD)
        scale *= speed / GYRO_TIGHTENING_THRESHOLD;

    controllergyroyaw += y * scale;
    controllergyropitch += x * scale;
#endif
}

void I_ReadController(void)
{
    if (controller)
    {
        short       LX, LY;
        short       RX, RY;
        static int  prevcontrollerbuttons;

        I_UpdateControllerGyro();

        if (joy_swapthumbsticks)
        {
            LX = SDL_GameControllerGetAxis(controller, SDL_CONTROLLER_AXIS_RIGHTX);
            LY = SDL_GameControllerGetAxis(controller, SDL_CONTROLLER_AXIS_RIGHTY);
            RX = SDL_GameControllerGetAxis(controller, SDL_CONTROLLER_AXIS_LEFTX);
            RY = SDL_GameControllerGetAxis(controller, SDL_CONTROLLER_AXIS_LEFTY);
        }
        else
        {
            LX = SDL_GameControllerGetAxis(controller, SDL_CONTROLLER_AXIS_LEFTX);
            LY = SDL_GameControllerGetAxis(controller, SDL_CONTROLLER_AXIS_LEFTY);
            RX = SDL_GameControllerGetAxis(controller, SDL_CONTROLLER_AXIS_RIGHTX);
            RY = SDL_GameControllerGetAxis(controller, SDL_CONTROLLER_AXIS_RIGHTY);
        }

        if (joy_analog)
        {
            float       magnitude;
            float       normalizedmagnitude;

            if ((magnitude = sqrtf((float)LX * LX + LY * LY)) > controllerleftdeadzone)
            {
                short   newLX, newLY;
                float   dirX, dirY;
                float   normalizedinput;
                float   outputmagnitude;

                if (magnitude > SDL_JOYSTICK_AXIS_MAX)
                    magnitude = SDL_JOYSTICK_AXIS_MAX;

                dirX = LX / magnitude;
                dirY = LY / magnitude;

                normalizedinput = (magnitude - controllerleftdeadzone)
                    / (SDL_JOYSTICK_AXIS_MAX - controllerleftdeadzone);

                if (normalizedinput < AIM_ACCELERATION_THRESHOLD)
                    normalizedmagnitude = powf(normalizedinput / AIM_ACCELERATION_THRESHOLD, 2.0f)
                        * AIM_ACCELERATION_THRESHOLD * LOW_SENSITIVITY_MULTIPLIER;
                else
                {
                    float   highzone = (normalizedinput - AIM_ACCELERATION_THRESHOLD)
                        / (1.0f - AIM_ACCELERATION_THRESHOLD);

                    normalizedmagnitude = AIM_ACCELERATION_THRESHOLD * LOW_SENSITIVITY_MULTIPLIER
                        + powf(highzone, 3.5f) * (1.0f - AIM_ACCELERATION_THRESHOLD) * HIGH_SENSITIVITY_MULTIPLIER;
                }

                outputmagnitude = normalizedmagnitude * SDL_JOYSTICK_AXIS_MAX;

                if (outputmagnitude > SDL_JOYSTICK_AXIS_MAX)
                    outputmagnitude = SDL_JOYSTICK_AXIS_MAX;

                newLX = (short)(dirX * outputmagnitude);
                newLY = (short)(dirY * outputmagnitude);

                controllerthumbLX = (short)(prevLX * 0.15f + newLX * 0.85f);
                controllerthumbLY = (short)(prevLY * 0.15f + newLY * 0.85f);

                prevLX = controllerthumbLX;
                prevLY = controllerthumbLY;
            }
            else
            {
                controllerthumbLX = 0;
                controllerthumbLY = 0;
                prevLX = 0;
                prevLY = 0;
            }

            if ((magnitude = sqrtf((float)RX * RX + RY * RY)) > controllerrightdeadzone)
            {
                short   newRX, newRY;
                float   dirX, dirY;
                float   normalizedinput;
                float   outputmagnitude;

                if (magnitude > SDL_JOYSTICK_AXIS_MAX)
                    magnitude = SDL_JOYSTICK_AXIS_MAX;

                dirX = RX / magnitude;
                dirY = RY / magnitude;

                normalizedinput = (magnitude - controllerrightdeadzone)
                    / (SDL_JOYSTICK_AXIS_MAX - controllerrightdeadzone);

                if (normalizedinput < AIM_ACCELERATION_THRESHOLD)
                    normalizedmagnitude = powf(normalizedinput / AIM_ACCELERATION_THRESHOLD, 2.0f)
                    * AIM_ACCELERATION_THRESHOLD * LOW_SENSITIVITY_MULTIPLIER;
                else
                {
                    float   highzone = (normalizedinput - AIM_ACCELERATION_THRESHOLD)
                        / (1.0f - AIM_ACCELERATION_THRESHOLD);

                    normalizedmagnitude = AIM_ACCELERATION_THRESHOLD * LOW_SENSITIVITY_MULTIPLIER
                        + powf(highzone, 4.0f) * (1.0f - AIM_ACCELERATION_THRESHOLD) * HIGH_SENSITIVITY_MULTIPLIER;
                }

                outputmagnitude = normalizedmagnitude * SDL_JOYSTICK_AXIS_MAX;

                if (outputmagnitude > SDL_JOYSTICK_AXIS_MAX)
                    outputmagnitude = SDL_JOYSTICK_AXIS_MAX;

                newRX = (short)(dirX * outputmagnitude);
                newRY = (short)(dirY * outputmagnitude);

                controllerthumbRX = (short)(prevRX * 0.15f + newRX * 0.85f);
                controllerthumbRY = (short)(prevRY * 0.15f + newRY * 0.85f);

                prevRX = controllerthumbRX;
                prevRY = controllerthumbRY;
            }
            else
            {
                controllerthumbRX = 0;
                controllerthumbRY = 0;
                prevRX = 0;
                prevRY = 0;
            }
        }
        else
        {
            controllerthumbLX = (ABS(LX) > controllerleftdeadzone ? SIGN(LX) * SDL_JOYSTICK_AXIS_MAX : 0);
            controllerthumbLY = (ABS(LY) > controllerleftdeadzone ? SIGN(LY) * SDL_JOYSTICK_AXIS_MAX : 0);
            controllerthumbRX = (ABS(RX) > controllerrightdeadzone ? SIGN(RX) * SDL_JOYSTICK_AXIS_MAX : 0);
            controllerthumbRY = (ABS(RY) > controllerrightdeadzone ? SIGN(RY) * SDL_JOYSTICK_AXIS_MAX : 0);
        }

        prevcontrollerbuttons = controllerbuttons;

        if (SDL_GameControllerGetAxis(controller, SDL_CONTROLLER_AXIS_TRIGGERLEFT) > CONTROLLER_TRIGGER_THRESHOLD)
        {
            controllerbuttons = CONTROLLER_LEFT_TRIGGER;
            usingcontroller = true;
        }
        else
            controllerbuttons = 0;

        if (SDL_GameControllerGetAxis(controller, SDL_CONTROLLER_AXIS_TRIGGERRIGHT) > CONTROLLER_TRIGGER_THRESHOLD)
        {
            controllerbuttons |= CONTROLLER_RIGHT_TRIGGER;
            usingcontroller = true;
        }

        for (int i = 0; i < SDL_CONTROLLER_BUTTON_MAX; i++)
            if (SDL_GameControllerGetButton(controller, i))
            {
                controllerbuttons |= (1 << i);
                usingcontroller = true;
            }

#if SDL_VERSION_ATLEAST(2, 14, 0)
        controllertouchpaddx = 0.0f;
        controllertouchpaddy = 0.0f;

        if (SDL_GameControllerGetNumTouchpads(controller) > 0)
        {
            Uint8   state = 0;
            float   x = 0.0f;
            float   y = 0.0f;
            float   pressure;

            if (!SDL_GameControllerGetTouchpadFinger(controller, 0, 0, &state, &x, &y, &pressure) && state)
            {
                if (controllertouchpaddown)
                {
                    controllertouchpaddx = x - prevtouchpadx;
                    controllertouchpaddy = y - prevtouchpady;
                }

                prevtouchpadx = x;
                prevtouchpady = y;
                controllertouchpaddown = true;

                if (controllertouchpaddx || controllertouchpaddy)
                    usingcontroller = true;
            }
            else
            {
                controllertouchpaddown = false;
                prevtouchpadx = 0.0f;
                prevtouchpady = 0.0f;
            }
        }
        else
#endif
        {
            controllertouchpaddown = false;
            controllertouchpaddx = 0.0f;
            controllertouchpaddy = 0.0f;
            prevtouchpadx = 0.0f;
            prevtouchpady = 0.0f;
        }

        if (controllerthumbLX
            || controllerthumbLY
            || controllerthumbRX
            || controllerthumbRY
            || controllerbuttons != prevcontrollerbuttons
            || (automapactive
                && ((controllerzoomin && (controllerbuttons & controllerzoomin))
                    || (controllerzoomout && (controllerbuttons & controllerzoomout)))))
        {
            event_t ev = { ev_controller, 0, 0, 0 };

            if (gamestate != GS_LEVEL && usingmouse)
            {
                I_SaveMousePointerPosition();
                usingmouse = false;
            }

            keydown = 0;
            usingcontroller = true;
            D_PostEvent(&ev);
        }

        if (controllerrumbles)
        {
            if (weaponrumbletics)
                weaponrumbletics--;

            if (damagerumbletics)
                damagerumbletics--;

            if (barrelrumbletics)
                barrelrumbletics--;

            if (pickuprumbletics)
                pickuprumbletics--;

            if (!weaponrumbletics
                && !damagerumbletics
                && !barrelrumbletics
                && !pickuprumbletics
                && !idlechainsawrumblestrength)
                SDL_GameControllerRumble(controller, 0, 0, 0);
        }

#if SDL_VERSION_ATLEAST(2, 14, 0)
        if (gamestate == GS_LEVEL)
        {
            if (viewplayer->health > 0 && viewplayer->health <= 25)
            {
                static int  ledpulse = 0;

                SDL_GameControllerSetLED(controller, 128 + (int)(127 * sinf(ledpulse++ * 0.1f)), 0, 0);
            }
        }
        else
            SDL_GameControllerSetLED(controller, 0, 255, 0);
#endif
    }
}

void I_StopControllerRumble(void)
{
    if (!controllerrumbles)
        return;

    SDL_GameControllerRumble(controller, 0, 0, 0);
}

void I_SetControllerHorizontalSensitivity(void)
{
    controllerhorizontalsensitivity = joy_sensitivity_horizontal / joy_sensitivity_horizontal_max;
}

void I_SetControllerVerticalSensitivity(void)
{
    controllerverticalsensitivity = joy_sensitivity_vertical / joy_sensitivity_vertical_max;
}

void I_SetControllerLeftDeadZone(void)
{
    controllerleftdeadzone = (short)(joy_deadzone_left * SDL_JOYSTICK_AXIS_MAX / 100.0f);
}

void I_SetControllerRightDeadZone(void)
{
    controllerrightdeadzone = (short)(joy_deadzone_right * SDL_JOYSTICK_AXIS_MAX / 100.0f);
}
