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

#include <errno.h>
#include <string.h>

#if defined(_WIN32)
#include <Windows.h>
#endif

#include "c_cmds.h"
#include "c_console.h"
#include "d_iwad.h"
#include "d_main.h"
#include "doomstat.h"
#include "g_game.h"
#include "m_argv.h"
#include "m_config.h"
#include "m_misc.h"
#include "z_zone.h"
#include "version.h"

bool        alwaysrun = alwaysrun_default;
int         am_allmapcdwallcolor = am_allmapcdwallcolor_default;
int         am_allmapfdwallcolor = am_allmapfdwallcolor_default;
int         am_allmapwallcolor = am_allmapwallcolor_default;
bool        am_antialiasing = am_antialiasing_default;
int         am_backcolor = am_backcolor_default;
int         am_bloodsplatcolor = am_bloodsplatcolor_default;
int         am_bluedoorcolor = am_bluedoorcolor_default;
int         am_bluekeycolor = am_bluekeycolor_default;
int         am_cdwallcolor = am_cdwallcolor_default;
int         am_corpsecolor = am_corpsecolor_default;
bool        am_correctaspectratio = am_correctaspectratio_default;
int         am_crosshaircolor = am_crosshaircolor_default;
int         am_display = am_display_default;
bool        am_dynamic = am_dynamic_default;
bool        am_external = am_external_default;
int         am_fdwallcolor = am_fdwallcolor_default;
bool        am_followmode = am_followmode_default;
bool        am_forcepalette = am_forcepalette_default;
bool        am_grid = am_grid_default;
int         am_gridcolor = am_gridcolor_default;
char        *am_gridsize = am_gridsize_default;
int         am_markcolor = am_markcolor_default;
bool        am_marktext = am_marktext_default;
bool        am_minimap = am_minimap_default;
bool        am_mousepanning = am_mousepanning_default;
bool        am_path = am_path_default;
int         am_pathcolor = am_pathcolor_default;
int         am_pathlength = am_pathlength_default;
int         am_playerarrow = am_playerarrow_default;
int         am_playercolor = am_playercolor_default;
bool        am_playerstats = am_playerstats_default;
int         am_playerstatscolor = am_playerstatscolor_default;
int         am_reddoorcolor = am_reddoorcolor_default;
int         am_redkeycolor = am_redkeycolor_default;
bool        am_rotatemode = am_rotatemode_default;
int         am_secretcolor = am_secretcolor_default;
int         am_teleportercolor = am_teleportercolor_default;
bool        am_thickwalls = am_thickwalls_default;
int         am_thingcolor = am_thingcolor_default;
int         am_tswallcolor = am_tswallcolor_default;
int         am_wallcolor = am_wallcolor_default;
int         am_yellowdoorcolor = am_yellowdoorcolor_default;
int         am_yellowkeycolor = am_yellowkeycolor_default;
bool        animatednumbers = animatednumbers_default;
bool        author = author_default;
bool        autoaim = autoaim_default;
bool        autofire = autofire_default;
bool        autoload = autoload_default;
bool        autosave = autosave_default;
bool        autoswitch = autoswitch_default;
bool        autotilt = autotilt_default;
bool        autouse = autouse_default;
bool        centerweapon = centerweapon_default;
bool        cleanscreenshots = cleanscreenshots_default;
bool        colorednumbers = colorednumbers_default;
bool        compresssavegames = compresssavegames_default;
bool        compressscreenshots = compressscreenshots_default;
int         con_edgecolor = con_edgecolor_default;
bool        con_liquidglass = con_liquidglass_default;
bool        con_timestamps = con_timestamps_default;
int         con_warninglevel = con_warninglevel_default;
int         crosshair = crosshair_default;
int         crosshaircolor = crosshaircolor_default;
bool        discordpresence = discordpresence_default;
int         english = english_default;
int         episode = episode_default;
int         expansion = expansion_default;
int         facebackcolor = facebackcolor_default;
bool        flashkeys = flashkeys_default;
bool        freelook = freelook_default;
bool        groupmessages = groupmessages_default;
bool        infighting = infighting_default;
bool        infiniteheight = infiniteheight_default;
bool        joy_analog = joy_analog_default;
bool        joy_autoaim_horizontal = joy_autoaim_horizontal_default;
float       joy_deadzone_left = joy_deadzone_left_default;
float       joy_deadzone_right = joy_deadzone_right_default;
bool        joy_gyro = joy_gyro_default;
int         joy_gyro_sensitivity = joy_gyro_sensitivity_default;
bool        joy_invertyaxis = joy_invertyaxis_default;
int         joy_rumble_barrels = joy_rumble_barrels_default;
int         joy_rumble_damage = joy_rumble_damage_default;
bool        joy_rumble_fall = joy_rumble_fall_default;
bool        joy_rumble_pickup = joy_rumble_pickup_default;
int         joy_rumble_weapons = joy_rumble_weapons_default;
float       joy_sensitivity_horizontal = joy_sensitivity_horizontal_default;
float       joy_sensitivity_vertical = joy_sensitivity_vertical_default;
bool        joy_swapthumbsticks = joy_swapthumbsticks_default;
int         joy_thumbsticks = joy_thumbsticks_default;
bool        m_acceleration = m_acceleration_default;
bool        m_doubleclick_use = m_doubleclick_use_default;
bool        m_invertyaxis = m_invertyaxis_default;
bool        m_novertical = m_novertical_default;
bool        m_pointer = m_pointer_default;
float       m_sensitivity_horizontal = m_sensitivity_horizontal_default;
float       m_sensitivity_vertical = m_sensitivity_vertical_default;
bool        m_smoothing = m_smoothing_default;
bool        melt = melt_default;
bool        menuhighlight = menuhighlight_default;
bool        menushadow = menushadow_default;
bool        menuspin = menuspin_default;
bool        messages = messages_default;
bool        milestones = milestones_default;
int         movebob = movebob_default;
bool        negativehealth = negativehealth_default;
bool        obituaries = obituaries_default;
int         playergender = playergender_default;
char        *playername = playername_default;
bool        r_antialiasing = r_antialiasing_default;
int         r_berserkeffect = r_berserkeffect_default;
int         r_blood = r_blood_default;
bool        r_blood_gibs = r_blood_gibs_default;
bool        r_blood_melee = r_blood_melee_default;
int         r_bloodsplats_max = r_bloodsplats_max_default;
int         r_bloodsplats_total;
bool        r_bloodsplats_translucency = r_bloodsplats_translucency_default;
int         r_bloodsplats_visible;
bool        r_brightmaps = r_brightmaps_default;
bool        r_corpses_color = r_corpses_color_default;
bool        r_corpses_gib = r_corpses_gib_default;
bool        r_corpses_mirrored = r_corpses_mirrored_default;
bool        r_corpses_moreblood = r_corpses_moreblood_default;
bool        r_corpses_nudge = r_corpses_nudge_default;
bool        r_corpses_slide = r_corpses_slide_default;
bool        r_corpses_smearblood = r_corpses_smearblood_default;
bool        r_damageeffect = r_damageeffect_default;
int         r_detail = r_detail_default;
bool        r_diskicon = r_diskicon_default;
bool        r_ditheredlighting = r_ditheredlighting_default;
bool        r_easingsectors = r_easingsectors_default;
int         r_extralighting = r_extralighting_default;
int         r_fakecontrast = r_fakecontrast_default;
bool        r_fixmaperrors = r_fixmaperrors_default;
bool        r_fixspriteoffsets = r_fixspriteoffsets_default;
bool        r_floatbob = r_floatbob_default;
int         r_fov = r_fov_default;
float       r_gamma = r_gamma_default;
bool        r_graduallighting = r_graduallighting_default;
bool        r_homindicator = r_homindicator_default;
bool        r_hud = r_hud_default;
bool        r_hud_altfont = r_hud_altfont_default;
bool        r_hud_ammobars = r_hud_ammobars_default;
int         r_hud_style = r_hud_style_default;
bool        r_hud_translucency = r_hud_translucency_default;
int         r_invulnerabilityeffect = r_invulnerabilityeffect_default;
bool        r_liquid_bob = r_liquid_bob_default;
bool        r_liquid_bobsprites = r_liquid_bobsprites_default;
bool        r_liquid_clipsprites = r_liquid_clipsprites_default;
bool        r_liquid_current = r_liquid_current_default;
bool        r_liquid_lowerview = r_liquid_lowerview_default;
bool        r_liquid_rocksprites = r_liquid_rocksprites_default;
bool        r_liquid_swirl = r_liquid_swirl_default;
char        *r_lowpixelsize = r_lowpixelsize_default;
bool        r_mirroredweapons = r_mirroredweapons_default;
bool        r_percolumnlighting = r_percolumnlighting_default;
bool        r_pickupeffect = r_pickupeffect_default;
bool        r_playerweapon = r_playerweapon_default;
bool        r_playerweapon_translucency = r_playerweapon_translucency_default;
bool        r_radiallighting = r_radiallighting_default;
bool        r_radsuiteffect = r_radsuiteffect_default;
bool        r_randomstartframes = r_randomstartframes_default;
bool        r_rockettrails = r_rockettrails_default;
bool        r_rockettrails_translucency = r_rockettrails_translucency_default;
int         r_screensize = r_screensize_default;
bool        r_shadows = r_shadows_default;
bool        r_shadows_soft = r_shadows_soft_default;
bool        r_shadows_translucency = r_shadows_translucency_default;
bool        r_shake_barrels = r_shake_barrels_default;
bool        r_shake_berserk = r_shake_berserk_default;
bool        r_shake_damage = r_shake_damage_default;
int         r_skyprojection = r_skyprojection_default;
bool        r_sprites_tilt = r_sprites_tilt_default;
bool        r_sprites_translucency = r_sprites_translucency_default;
bool        r_teleportzoom = r_teleportzoom_default;
int         r_voxelangles = r_voxelangles_default;
int         r_voxels = r_voxels_default;
bool        r_textures = r_textures_default;
bool        r_textures_translucency = r_textures_translucency_default;
int         s_channels = s_channels_default;
bool        s_fullsfx = s_fullsfx_default;
bool        s_lowermenumusic = s_lowermenumusic_default;
bool        s_musicinbackground = s_musicinbackground_default;
int         s_musicvolume = s_musicvolume_default;
bool        s_randommusic = s_randommusic_default;
bool        s_randompitch = s_randompitch_default;
bool        s_remix = s_remix_default;
int         s_sfxvolume = s_sfxvolume_default;
bool        s_stereo = s_stereo_default;
int         savegame = savegame_default;
bool        secretmessages = secretmessages_default;
bool        showclock = showclock_default;
int         skilllevel = skilllevel_default;
bool        smoothtransitions = smoothtransitions_default;
bool        snapcrosshair = snapcrosshair_default;
int         stillbob = stillbob_default;
int         sucktime = sucktime_default;
int         timeformat = timeformat_default;
bool        tossdrop = tossdrop_default;
int         turbo = turbo_default;
int         units = units_default;
char        *version = version_default;
int         vid_aspectratio = vid_aspectratio_default;
int         vid_blue = vid_blue_default;
bool        vid_borderlesswindow = vid_borderlesswindow_default;
int         vid_brightness = vid_brightness_default;
int         vid_capfps = vid_capfps_default;
int         vid_contrast = vid_contrast_default;
int         vid_display = vid_display_default;
#if !defined(_WIN32)
char        *vid_driver = vid_driver_default;
#endif
bool        vid_fullscreen = vid_fullscreen_default;
int         vid_green = vid_green_default;
int         vid_motionblur = vid_motionblur_default;
bool        vid_pillarboxes = vid_pillarboxes_default;
int         vid_red = vid_red_default;
int         vid_saturation = vid_saturation_default;
char        *vid_scaleapi = vid_scaleapi_default;
char        *vid_scalefilter = vid_scalefilter_default;
char        *vid_screenresolution = vid_screenresolution_default;
bool        vid_showfps = vid_showfps_default;
int         vid_vsync = vid_vsync_default;
bool        vid_widescreen = vid_widescreen_default;
char        *vid_windowpos = vid_windowpos_default;
char        *vid_windowsize = vid_windowsize_default;
#if defined(_WIN32)
char        *wad = NULL;
#endif
char        *wadfolder = wadfolder_default;
int         weaponbob = weaponbob_default;
bool        weaponbounce = weaponbounce_default;
bool        weaponcarousel = weaponcarousel_default;
int         weaponcarouselbordercolor = weaponcarouselbordercolor_default;
int         weaponcarouselcolor = weaponcarouselcolor_default;
int         weaponcarouselhighlightcolor = weaponcarouselhighlightcolor_default;
bool        weaponrecoil = weaponrecoil_default;
bool        weapontilt = weapontilt_default;

uint64_t    stat_automapopened = 0;
uint64_t    stat_barrelsexploded = 0;
uint64_t    stat_cheatsentered = 0;
uint64_t    stat_consoleopened = 0;
uint64_t    stat_damageinflicted = 0;
uint64_t    stat_damagereceived = 0;
uint64_t    stat_deaths = 0;
uint64_t    stat_distancetraveled = 0;
uint64_t    stat_firstrun = 0;
uint64_t    stat_gamesloaded = 0;
uint64_t    stat_gamessaved = 0;
uint64_t    stat_itemspickedup = 0;
uint64_t    stat_itemspickedup_ammo[NUMAMMO] = { 0 };
uint64_t    stat_itemspickedup_ammo_fuel = 0;
uint64_t    stat_itemspickedup_armor = 0;
uint64_t    stat_itemspickedup_health = 0;
uint64_t    stat_itemspickedup_keys = 0;
uint64_t    stat_itemspickedup_powerups = 0;
uint64_t    stat_mapsfinished = 0;
uint64_t    stat_mapsstarted = 0;
uint64_t    stat_monstersgibbed = 0;
uint64_t    stat_monsterskilled_total = 0;
uint64_t    stat_monsterskilled_infighting = 0;
uint64_t    stat_monsterskilled[NUMMOBJTYPES] = { 0 };
uint64_t    stat_monstersrespawned = 0;
uint64_t    stat_monstersresurrected = 0;
uint64_t    stat_monsterstelefragged = 0;
uint64_t    stat_runs = 0;
uint64_t    stat_secretsfound = 0;
uint64_t    stat_shotsfired[NUMWEAPONS] = { 0 };
uint64_t    stat_shotsfired_incinerator = 0;
uint64_t    stat_shotsfired_calamityblade = 0;
uint64_t    stat_shotssuccessful[NUMWEAPONS] = { 0 };
uint64_t    stat_shotssuccessful_incinerator = 0;
uint64_t    stat_shotssuccessful_calamityblade = 0;
uint64_t    stat_skilllevel_imtooyoungtodie = 0;
uint64_t    stat_skilllevel_heynottoorough = 0;
uint64_t    stat_skilllevel_hurtmeplenty = 0;
uint64_t    stat_skilllevel_ultraviolence = 0;
uint64_t    stat_skilllevel_nightmare = 0;
uint64_t    stat_suicides = 0;
uint64_t    stat_timeplayed = 0;

static bool cvarsloaded;
static int  widestcvar;

#define COMMENT(text)                                   { text "\n", "",     NULL,  DEFAULT_OTHER,         0     }
#define BLANKLINE                                       { "",        "",     NULL,  DEFAULT_OTHER,         0     }
#define CVAR_BOOL(name1, name2, cvar, alias)            { #name1,    #name2, &cvar, DEFAULT_BOOL,          alias }
#define CVAR_INT(name1, name2, cvar, alias)             { #name1,    #name2, &cvar, DEFAULT_INT32,         alias }
#define CVAR_INT_PERCENT(name1, name2, cvar, alias)     { #name1,    #name2, &cvar, DEFAULT_INT32_PERCENT, alias }
#define CVAR_FLOAT(name1, name2, cvar, alias)           { #name1,    #name2, &cvar, DEFAULT_FLOAT,         alias }
#define CVAR_FLOAT_PERCENT(name1, name2, cvar, alias)   { #name1,    #name2, &cvar, DEFAULT_FLOAT_PERCENT, alias }
#define CVAR_STRING(name1, name2, cvar, alias)          { #name1,    #name2, &cvar, DEFAULT_STRING,        alias }
#define CVAR_OTHER(name1, name2, cvar, alias)           { #name1,    #name2, &cvar, DEFAULT_OTHER,         alias }
#define STAT_INT_UNSIGNED(name1, name2, cvar, alias)    { #name1,    #name2, &cvar, DEFAULT_UINT64,        alias }

static default_t cvars[] =
{
    COMMENT("; CVARs" ),
    CVAR_BOOL         (alwaysrun,                        alwaysrun,                             alwaysrun,                             BOOLVALUEALIAS         ),
    CVAR_INT          (am_allmapcdwallcolor,             am_allmapcdwallcolour,                 am_allmapcdwallcolor,                  0                      ),
    CVAR_INT          (am_allmapfdwallcolor,             am_allmapfdwallcolour,                 am_allmapfdwallcolor,                  0                      ),
    CVAR_INT          (am_allmapwallcolor,               am_allmapwallcolour,                   am_allmapwallcolor,                    0                      ),
    CVAR_BOOL         (am_antialiasing,                  am_antialiasing,                       am_antialiasing,                       BOOLVALUEALIAS         ),
    CVAR_INT          (am_backcolor,                     am_backcolour,                         am_backcolor,                          0                      ),
    CVAR_INT          (am_bloodsplatcolor,               am_bloodsplatcolour,                   am_bloodsplatcolor,                    0                      ),
    CVAR_INT          (am_bluedoorcolor,                 am_bluedoorcolour,                     am_bluedoorcolor,                      0                      ),
    CVAR_INT          (am_bluekeycolor,                  am_bluekeycolour,                      am_bluekeycolor,                       0                      ),
    CVAR_INT          (am_cdwallcolor,                   am_cdwallcolour,                       am_cdwallcolor,                        0                      ),
    CVAR_INT          (am_corpsecolor,                   am_corpsecolour,                       am_corpsecolor,                        0                      ),
    CVAR_BOOL         (am_correctaspectratio,            am_correctaspectratio,                 am_correctaspectratio,                 BOOLVALUEALIAS         ),
    CVAR_INT          (am_crosshaircolor,                am_crosshaircolour,                    am_crosshaircolor,                     0                      ),
    CVAR_INT          (am_display,                       am_display,                            am_display,                            0                      ),
    CVAR_BOOL         (am_dynamic,                       am_dynamic,                            am_dynamic,                            BOOLVALUEALIAS         ),
    CVAR_BOOL         (am_external,                      am_external,                           am_external,                           BOOLVALUEALIAS         ),
    CVAR_INT          (am_fdwallcolor,                   am_fdwallcolour,                       am_fdwallcolor,                        0                      ),
    CVAR_BOOL         (am_forcepalette,                  am_forcepalette,                       am_forcepalette,                       BOOLVALUEALIAS         ),
    CVAR_BOOL         (am_grid,                          am_grid,                               am_grid,                               BOOLVALUEALIAS         ),
    CVAR_INT          (am_gridcolor,                     am_gridcolour,                         am_gridcolor,                          0                      ),
    CVAR_OTHER        (am_gridsize,                      am_gridsize,                           am_gridsize,                           0                      ),
    CVAR_INT          (am_markcolor,                     am_markcolour,                         am_markcolor,                          0                      ),
    CVAR_BOOL         (am_marktext,                      am_marktext,                           am_marktext,                           BOOLVALUEALIAS         ),
    CVAR_BOOL         (am_minimap,                       am_minimap,                            am_minimap,                            BOOLVALUEALIAS         ),
    CVAR_BOOL         (am_mousepanning,                  am_mousepanning,                       am_mousepanning,                       BOOLVALUEALIAS         ),
    CVAR_BOOL         (am_path,                          am_path,                               am_path,                               BOOLVALUEALIAS         ),
    CVAR_INT          (am_pathcolor,                     am_pathcolour,                         am_pathcolor,                          0                      ),
    CVAR_INT          (am_pathlength,                    am_pathlength,                         am_pathlength,                         PATHLENGTHVALUEALIAS   ),
    CVAR_INT          (am_playerarrow,                   am_playerarrow,                        am_playerarrow,                        PLAYERARROWVALUEALIAS  ),
    CVAR_INT          (am_playercolor,                   am_playercolour,                       am_playercolor,                        0                      ),
    CVAR_BOOL         (am_playerstats,                   am_playerstats,                        am_playerstats,                        BOOLVALUEALIAS         ),
    CVAR_INT          (am_playerstatscolor,              am_playerstatscolour,                  am_playerstatscolor,                   0                      ),
    CVAR_INT          (am_reddoorcolor,                  am_reddoorcolour,                      am_reddoorcolor,                       0                      ),
    CVAR_INT          (am_redkeycolor,                   am_redkeycolour,                       am_redkeycolor,                        0                      ),
    CVAR_BOOL         (am_rotatemode,                    am_rotatemode,                         am_rotatemode,                         BOOLVALUEALIAS         ),
    CVAR_INT          (am_secretcolor,                   am_secretcolour,                       am_secretcolor,                        SECRETCOLORVALUEALIAS  ),
    CVAR_INT          (am_teleportercolor,               am_teleportercolour,                   am_teleportercolor,                    0                      ),
    CVAR_BOOL         (am_thickwalls,                    am_thickwalls,                         am_thickwalls,                         BOOLVALUEALIAS         ),
    CVAR_INT          (am_thingcolor,                    am_thingcolour,                        am_thingcolor,                         0                      ),
    CVAR_INT          (am_tswallcolor,                   am_tswallcolour,                       am_tswallcolor,                        0                      ),
    CVAR_INT          (am_wallcolor,                     am_wallcolour,                         am_wallcolor,                          0                      ),
    CVAR_INT          (am_yellowdoorcolor,               am_yellowdoorcolour,                   am_yellowdoorcolor,                    0                      ),
    CVAR_INT          (am_yellowkeycolor,                am_yellowkeycolour,                    am_yellowkeycolor,                     0                      ),
    CVAR_BOOL         (animatednumbers,                  animatedstats,                         animatednumbers,                       BOOLVALUEALIAS         ),
    CVAR_BOOL         (author,                           am_author,                             author,                                BOOLVALUEALIAS         ),
    CVAR_BOOL         (autoaim,                          autoaim,                               autoaim,                               BOOLVALUEALIAS         ),
    CVAR_BOOL         (autofire,                         autofire,                              autofire,                              BOOLVALUEALIAS         ),
    CVAR_BOOL         (autoload,                         autoload,                              autoload,                              BOOLVALUEALIAS         ),
    CVAR_BOOL         (autosave,                         autosave,                              autosave,                              BOOLVALUEALIAS         ),
    CVAR_BOOL         (autoswitch,                       autoswitch,                            autoswitch,                            BOOLVALUEALIAS         ),
    CVAR_BOOL         (autotilt,                         autotilt,                              autotilt,                              BOOLVALUEALIAS         ),
    CVAR_BOOL         (autouse,                          autouse,                               autouse,                               BOOLVALUEALIAS         ),
    CVAR_BOOL         (centerweapon,                     centreweapon,                          centerweapon,                          BOOLVALUEALIAS         ),
    CVAR_BOOL         (cleanscreenshots,                 cleanscreenshots,                      cleanscreenshots,                      BOOLVALUEALIAS         ),
    CVAR_BOOL         (clock,                            clock,                                 showclock,                             BOOLVALUEALIAS         ),
    CVAR_BOOL         (colorednumbers,                   colourednumbers,                       colorednumbers,                        BOOLVALUEALIAS         ),
    CVAR_BOOL         (compresssavegames,                compresssavegames,                     compresssavegames,                     BOOLVALUEALIAS         ),
    CVAR_BOOL         (compressscreenshots,              compressscreenshots,                   compressscreenshots,                   BOOLVALUEALIAS         ),
    CVAR_INT          (con_edgecolor,                    con_edgecolour,                        con_edgecolor,                         EDGECOLORVALUEALIAS    ),
    CVAR_BOOL         (con_liquidglass,                  con_liquidglass,                       con_liquidglass,                       BOOLVALUEALIAS         ),
    CVAR_BOOL         (con_timestamps,                   con_timestamps,                        con_timestamps,                        BOOLVALUEALIAS         ),
    CVAR_INT          (con_warninglevel,                 con_warninglevel,                      con_warninglevel,                      WARNINGLEVELVALUEALIAS ),
    CVAR_INT          (crosshair,                        crosshair,                             crosshair,                             CROSSHAIRVALUEALIAS    ),
    CVAR_INT          (crosshaircolor,                   crosshaircolour,                       crosshaircolor,                        0                      ),
    CVAR_BOOL         (discordpresence,                  discordpresence,                       discordpresence,                       BOOLVALUEALIAS         ),
    CVAR_BOOL         (english,                          english,                               english,                               ENGLISHVALUEALIAS      ),
    CVAR_INT          (episode,                          episode,                               episode,                               0                      ),
    CVAR_INT          (expansion,                        expansion,                             expansion,                             0                      ),
    CVAR_INT          (facebackcolor,                    facebackcolour,                        facebackcolor,                         0                      ),
    CVAR_BOOL         (flashkeys,                        flashkeys,                             flashkeys,                             BOOLVALUEALIAS         ),
    CVAR_BOOL         (freelook,                         mouselook,                             freelook,                              BOOLVALUEALIAS         ),
    CVAR_BOOL         (groupmessages,                    groupmessages,                         groupmessages,                         BOOLVALUEALIAS         ),
    CVAR_BOOL         (infighting,                       infighting,                            infighting,                            BOOLVALUEALIAS         ),
    CVAR_BOOL         (infiniteheight,                   infiniteheight,                        infiniteheight,                        BOOLVALUEALIAS         ),
    CVAR_BOOL         (joy_analog,                       gp_analog,                             joy_analog,                            BOOLVALUEALIAS         ),
    CVAR_BOOL         (joy_autoaim_horizontal,           joy_autoaim_horizontal,                joy_autoaim_horizontal,                BOOLVALUEALIAS         ),
    CVAR_FLOAT_PERCENT(joy_deadzone_left,                gp_deadzone_left,                      joy_deadzone_left,                     0                      ),
    CVAR_FLOAT_PERCENT(joy_deadzone_right,               gp_deadzone_right,                     joy_deadzone_right,                    0                      ),
    CVAR_BOOL         (joy_gyro,                         joy_gyro,                              joy_gyro,                              BOOLVALUEALIAS         ),
    CVAR_INT_PERCENT  (joy_gyro_sensitivity,             joy_gyro_sensitivity,                  joy_gyro_sensitivity,                  0                      ),
    CVAR_BOOL         (joy_invertyaxis,                  gp_invertyaxis,                        joy_invertyaxis,                       BOOLVALUEALIAS         ),
    CVAR_INT_PERCENT  (joy_rumble_barrels,               gp_vibrate_barrels,                    joy_rumble_barrels,                    0                      ),
    CVAR_INT_PERCENT  (joy_rumble_damage,                gp_vibrate_damage,                     joy_rumble_damage,                     0                      ),
    CVAR_BOOL         (joy_rumble_fall,                  joy_rumble_fall,                       joy_rumble_fall,                       BOOLVALUEALIAS         ),
    CVAR_BOOL         (joy_rumble_pickup,                joy_rumble_pickup,                     joy_rumble_pickup,                     BOOLVALUEALIAS         ),
    CVAR_INT_PERCENT  (joy_rumble_weapons,               gp_vibrate_weapons,                    joy_rumble_weapons,                    0                      ),
    CVAR_FLOAT        (joy_sensitivity_horizontal,       gp_sensitivity_horizontal,             joy_sensitivity_horizontal,            0                      ),
    CVAR_FLOAT        (joy_sensitivity_vertical,         gp_sensitivity_vertical,               joy_sensitivity_vertical,              0                      ),
    CVAR_BOOL         (joy_swapthumbsticks,              gp_swapthumbsticks,                    joy_swapthumbsticks,                   BOOLVALUEALIAS         ),
    CVAR_INT          (joy_thumbsticks,                  gp_thumbsticks,                        joy_thumbsticks,                       0                      ),
    CVAR_BOOL         (m_acceleration,                   m_acceleration,                        m_acceleration,                        BOOLVALUEALIAS         ),
    CVAR_BOOL         (m_doubleclick_use,                m_doubleclick_use,                     m_doubleclick_use,                     BOOLVALUEALIAS         ),
    CVAR_BOOL         (m_invertyaxis,                    m_invertyaxis,                         m_invertyaxis,                         BOOLVALUEALIAS         ),
    CVAR_BOOL         (m_novertical,                     m_novertical,                          m_novertical,                          BOOLVALUEALIAS         ),
    CVAR_BOOL         (m_pointer,                        m_pointer,                             m_pointer,                             BOOLVALUEALIAS         ),
    CVAR_FLOAT        (m_sensitivity_horizontal,         m_sensitivity,                         m_sensitivity_horizontal,              0                      ),
    CVAR_FLOAT        (m_sensitivity_vertical,           m_sensitivity_vertical,                m_sensitivity_vertical,                0                      ),
    CVAR_BOOL         (m_smoothing,                      m_smoothing,                           m_smoothing,                           BOOLVALUEALIAS         ),
    CVAR_BOOL         (melt,                             wipe,                                  melt,                                  BOOLVALUEALIAS         ),
    CVAR_BOOL         (menuhighlight,                    menuhighlight,                         menuhighlight,                         BOOLVALUEALIAS         ),
    CVAR_BOOL         (menushadow,                       menushadow,                            menushadow,                            BOOLVALUEALIAS         ),
    CVAR_BOOL         (menuspin,                         menuspin,                              menuspin,                              BOOLVALUEALIAS         ),
    CVAR_BOOL         (messages,                         messages,                              messages,                              BOOLVALUEALIAS         ),
    CVAR_BOOL         (milestones,                       milestones,                            milestones,                            BOOLVALUEALIAS         ),
    CVAR_INT_PERCENT  (movebob,                          movebob,                               movebob,                               0                      ),
    CVAR_BOOL         (negativehealth,                   negativehealth,                        negativehealth,                        BOOLVALUEALIAS         ),
    CVAR_BOOL         (obituaries,                       con_obituaries,                        obituaries,                            BOOLVALUEALIAS         ),
    CVAR_INT          (playergender,                     playergender,                          playergender,                          GENDERVALUEALIAS       ),
    CVAR_STRING       (playername,                       playername,                            playername,                            0                      ),
    CVAR_BOOL         (r_antialiasing,                   r_supersampling,                       r_antialiasing,                        BOOLVALUEALIAS         ),
    CVAR_INT          (r_berserkeffect,                  r_berserkeffect,                       r_berserkeffect,                       0                      ),
    CVAR_INT          (r_blood,                          r_blood,                               r_blood,                               BLOODVALUEALIAS        ),
    CVAR_BOOL         (r_blood_gibs,                     r_blood_gibs,                          r_blood_gibs,                          BOOLVALUEALIAS         ),
    CVAR_BOOL         (r_blood_melee,                    r_blood_melee,                         r_blood_melee,                         BOOLVALUEALIAS         ),
    CVAR_INT          (r_bloodsplats_max,                r_bloodsplats_max,                     r_bloodsplats_max,                     0                      ),
    CVAR_BOOL         (r_bloodsplats_translucency,       r_bloodsplats_translucency,            r_bloodsplats_translucency,            BOOLVALUEALIAS         ),
    CVAR_BOOL         (r_brightmaps,                     r_brightmaps,                          r_brightmaps,                          BOOLVALUEALIAS         ),
    CVAR_BOOL         (r_corpses_color,                  r_corpses_colour,                      r_corpses_color,                       BOOLVALUEALIAS         ),
    CVAR_BOOL         (r_corpses_gib,                    r_corpses_gib,                         r_corpses_gib,                         BOOLVALUEALIAS         ),
    CVAR_BOOL         (r_corpses_mirrored,               r_corpses_mirrored,                    r_corpses_mirrored,                    BOOLVALUEALIAS         ),
    CVAR_BOOL         (r_corpses_moreblood,              r_corpses_moreblood,                   r_corpses_moreblood,                   BOOLVALUEALIAS         ),
    CVAR_BOOL         (r_corpses_nudge,                  r_corpses_nudge,                       r_corpses_nudge,                       BOOLVALUEALIAS         ),
    CVAR_BOOL         (r_corpses_slide,                  r_corpses_slide,                       r_corpses_slide,                       BOOLVALUEALIAS         ),
    CVAR_BOOL         (r_corpses_smearblood,             r_corpses_smearblood,                  r_corpses_smearblood,                  BOOLVALUEALIAS         ),
    CVAR_BOOL         (r_damageeffect,                   r_damageeffect,                        r_damageeffect,                        BOOLVALUEALIAS         ),
    CVAR_INT          (r_detail,                         r_detail,                              r_detail,                              DETAILVALUEALIAS       ),
    CVAR_BOOL         (r_diskicon,                       r_diskicon,                            r_diskicon,                            BOOLVALUEALIAS         ),
    CVAR_BOOL         (r_ditheredlighting,               r_ditheredlighting,                    r_ditheredlighting,                    BOOLVALUEALIAS         ),
    CVAR_BOOL         (r_easingsectors,                  r_easingsectors,                       r_easingsectors,                       BOOLVALUEALIAS         ),
    CVAR_INT_PERCENT  (r_extralighting,                  r_levelbrightness,                     r_extralighting,                       0                      ),
    CVAR_INT          (r_fakecontrast,                   r_fakecontrast,                        r_fakecontrast,                        FAKECONTRASTVALUEALIAS ),
    CVAR_BOOL         (r_fixmaperrors,                   r_fixmaperrors,                        r_fixmaperrors,                        BOOLVALUEALIAS         ),
    CVAR_BOOL         (r_fixspriteoffsets,               r_fixspriteoffsets,                    r_fixspriteoffsets,                    BOOLVALUEALIAS         ),
    CVAR_BOOL         (r_floatbob,                       r_floatbob,                            r_floatbob,                            BOOLVALUEALIAS         ),
    CVAR_INT          (r_fov,                            r_fov,                                 r_fov,                                 0                      ),
    CVAR_FLOAT        (r_gamma,                          r_gamma,                               r_gamma,                               GAMMAVALUEALIAS        ),
    CVAR_BOOL         (r_graduallighting,                r_graduallighting,                     r_graduallighting,                     BOOLVALUEALIAS         ),
    CVAR_BOOL         (r_homindicator,                   r_homindicator,                        r_homindicator,                        BOOLVALUEALIAS         ),
    CVAR_BOOL         (r_hud,                            r_hud,                                 r_hud,                                 BOOLVALUEALIAS         ),
    CVAR_BOOL         (r_hud_ammobars,                   r_althud_ammobars,                     r_hud_ammobars,                        BOOLVALUEALIAS         ),
    CVAR_BOOL         (r_hud_altfont,                    r_althudfont,                          r_hud_altfont,                         BOOLVALUEALIAS         ),
    CVAR_INT          (r_hud_style,                      r_hud_style,                           r_hud_style,                           HUDSTYLEVALUEALIAS     ),
    CVAR_BOOL         (r_hud_translucency,               r_hud_translucency,                    r_hud_translucency,                    BOOLVALUEALIAS         ),
    CVAR_INT          (r_invulnerabilityeffect,          r_invulnerabilityeffect,               r_invulnerabilityeffect,               INVULNVALUEALIAS       ),
    CVAR_BOOL         (r_liquid_bob,                     r_liquid_bob,                          r_liquid_bob,                          BOOLVALUEALIAS         ),
    CVAR_BOOL         (r_liquid_bobsprites,              r_liquid_bobsprites,                   r_liquid_bobsprites,                   BOOLVALUEALIAS         ),
    CVAR_BOOL         (r_liquid_clipsprites,             r_liquid_clipsprites,                  r_liquid_clipsprites,                  BOOLVALUEALIAS         ),
    CVAR_BOOL         (r_liquid_current,                 r_liquid_current,                      r_liquid_current,                      BOOLVALUEALIAS         ),
    CVAR_BOOL         (r_liquid_lowerview,               r_liquid_lowerview,                    r_liquid_lowerview,                    BOOLVALUEALIAS         ),
    CVAR_BOOL         (r_liquid_rocksprites,             r_liquid_rocksprites,                  r_liquid_rocksprites,                  BOOLVALUEALIAS         ),
    CVAR_BOOL         (r_liquid_swirl,                   r_liquid_swirl,                        r_liquid_swirl,                        BOOLVALUEALIAS         ),
    CVAR_OTHER        (r_lowpixelsize,                   r_lowpixelsize,                        r_lowpixelsize,                        0                      ),
    CVAR_BOOL         (r_mirroredweapons,                r_mirroredweapons,                     r_mirroredweapons,                     BOOLVALUEALIAS         ),
    CVAR_BOOL         (r_percolumnlighting,              r_percolumnlighting,                   r_percolumnlighting,                   BOOLVALUEALIAS         ),
    CVAR_BOOL         (r_pickupeffect,                   r_pickupeffect,                        r_pickupeffect,                        BOOLVALUEALIAS         ),
    CVAR_BOOL         (r_playerweapon,                   r_playersprites,                       r_playerweapon,                        BOOLVALUEALIAS         ),
    CVAR_BOOL         (r_playerweapon_translucency,      r_playerweapon_translucency,           r_playerweapon_translucency,           BOOLVALUEALIAS         ),
    CVAR_BOOL         (r_radiallighting,                 r_radiallighting,                      r_radiallighting,                      BOOLVALUEALIAS         ),
    CVAR_BOOL         (r_radsuiteffect,                  r_radsuiteffect,                       r_radsuiteffect,                       BOOLVALUEALIAS         ),
    CVAR_BOOL         (r_randomstartframes,              r_randomstartframes,                   r_randomstartframes,                   BOOLVALUEALIAS         ),
    CVAR_BOOL         (r_rockettrails,                   r_rockettrails,                        r_rockettrails,                        BOOLVALUEALIAS         ),
    CVAR_BOOL         (r_rockettrails_translucency,      r_rockettrails_translucency,           r_rockettrails_translucency,           BOOLVALUEALIAS         ),
    CVAR_INT          (r_screensize,                     r_screensize,                          r_screensize,                          0                      ),
    CVAR_BOOL         (r_shadows,                        r_shadows,                             r_shadows,                             BOOLVALUEALIAS         ),
    CVAR_BOOL         (r_shadows_soft,                   r_shadows_soft,                        r_shadows_soft,                        BOOLVALUEALIAS         ),
    CVAR_BOOL         (r_shadows_translucency,           r_shadows_translucency,                r_shadows_translucency,                BOOLVALUEALIAS         ),
    CVAR_BOOL         (r_shake_barrels,                  r_shake_barrels,                       r_shake_barrels,                       BOOLVALUEALIAS         ),
    CVAR_BOOL         (r_shake_berserk,                  r_shake_berserk,                       r_shake_berserk,                       BOOLVALUEALIAS         ),
    CVAR_BOOL         (r_shake_damage,                   r_shake_damage,                        r_shake_damage,                        BOOLVALUEALIAS         ),
    CVAR_INT          (r_skyprojection,                  r_skyprojection,                       r_skyprojection,                       SKYPROJECTIONVALUEALIAS),
    CVAR_BOOL         (r_sprites_tilt,                   r_sprites_tilt,                        r_sprites_tilt,                        BOOLVALUEALIAS         ),
    CVAR_BOOL         (r_sprites_translucency,           r_translucency,                        r_sprites_translucency,                BOOLVALUEALIAS         ),
    CVAR_BOOL         (r_teleportzoom,                   r_teleportzoom,                        r_teleportzoom,                        BOOLVALUEALIAS         ),
    CVAR_BOOL         (r_textures,                       r_textures,                            r_textures,                            BOOLVALUEALIAS         ),
    CVAR_BOOL         (r_textures_translucency,          r_textures_translucency,               r_textures_translucency,               BOOLVALUEALIAS         ),
    CVAR_INT          (r_voxelangles,                    r_voxelangles,                         r_voxelangles,                         VOXELANGLESVALUEALIAS  ),
    CVAR_INT          (r_voxels,                         r_voxels,                              r_voxels,                              VOXELSVALUEALIAS       ),
    CVAR_INT          (s_channels,                       s_channels,                            s_channels,                            0                      ),
    CVAR_BOOL         (s_fullsfx,                        s_fullsfx,                             s_fullsfx,                             BOOLVALUEALIAS         ),
    CVAR_BOOL         (s_lowermenumusic,                 s_lowermenumusic,                      s_lowermenumusic,                      BOOLVALUEALIAS         ),
    CVAR_BOOL         (s_musicinbackground,              s_musicinbackground,                   s_musicinbackground,                   BOOLVALUEALIAS         ),
    CVAR_INT_PERCENT  (s_musicvolume,                    s_musicvolume,                         s_musicvolume,                         0                      ),
    CVAR_BOOL         (s_randommusic,                    s_randommusic,                         s_randommusic,                         BOOLVALUEALIAS         ),
    CVAR_BOOL         (s_randompitch,                    s_randompitch,                         s_randompitch,                         BOOLVALUEALIAS         ),
    CVAR_BOOL         (s_remix,                          s_remix,                               s_remix,                               BOOLVALUEALIAS         ),
    CVAR_INT_PERCENT  (s_sfxvolume,                      s_sfxvolume,                           s_sfxvolume,                           0                      ),
    CVAR_BOOL         (s_stereo,                         s_stereo,                              s_stereo,                              BOOLVALUEALIAS         ),
    CVAR_INT          (savegame,                         savegame,                              savegame,                              0                      ),
    CVAR_BOOL         (secretmessages,                   secretmessages,                        secretmessages,                        BOOLVALUEALIAS         ),
    CVAR_INT          (skilllevel,                       skilllevel,                            skilllevel,                            0                      ),
    CVAR_BOOL         (smoothtransitions,                fade,                                  smoothtransitions,                     BOOLVALUEALIAS         ),
    CVAR_BOOL         (snapcrosshair,                    snapcrosshair,                         snapcrosshair,                         BOOLVALUEALIAS         ),
    CVAR_INT_PERCENT  (stillbob,                         stillbob,                              stillbob,                              0                      ),
    CVAR_INT          (sucktime,                         sucktime,                              sucktime,                              SUCKTIMEVALUEALIAS     ),
    CVAR_INT          (timeformat,                       con_timestampformat,                   timeformat,                            TIMEFORMATVALUEALIAS   ),
    CVAR_BOOL         (tossdrop,                         tossdrop,                              tossdrop,                              BOOLVALUEALIAS         ),
    CVAR_INT_PERCENT  (turbo,                            turbo,                                 turbo,                                 0                      ),
    CVAR_INT          (units,                            units,                                 units,                                 UNITSVALUEALIAS        ),
    CVAR_STRING       (version,                          version,                               version,                               0                      ),
    CVAR_INT          (vid_aspectratio,                  vid_aspectratio,                       vid_aspectratio,                       RATIOVALUEALIAS        ),
    CVAR_INT_PERCENT  (vid_blue,                         vid_blue,                              vid_blue,                              0                      ),
    CVAR_BOOL         (vid_borderlesswindow,             vid_borderlesswindow,                  vid_borderlesswindow,                  BOOLVALUEALIAS         ),
    CVAR_INT_PERCENT  (vid_brightness,                   vid_brightness,                        vid_brightness,                        0                      ),
    CVAR_INT          (vid_capfps,                       vid_capfps,                            vid_capfps,                            CAPVALUEALIAS          ),
    CVAR_INT_PERCENT  (vid_contrast,                     vid_contrast,                          vid_contrast,                          0                      ),
    CVAR_INT          (vid_display,                      vid_display,                           vid_display,                           0                      ),
#if !defined(_WIN32)
    CVAR_STRING       (vid_driver,                       vid_driver,                            vid_driver,                            0                      ),
#endif
    CVAR_BOOL         (vid_fullscreen,                   vid_fullscreen,                        vid_fullscreen,                        BOOLVALUEALIAS         ),
    CVAR_INT_PERCENT  (vid_green,                        vid_green,                             vid_green,                             0                      ),
    CVAR_INT_PERCENT  (vid_motionblur,                   vid_motionblur,                        vid_motionblur,                        0                      ),
    CVAR_BOOL         (vid_pillarboxes,                  vid_pillarboxes,                       vid_pillarboxes,                       BOOLVALUEALIAS         ),
    CVAR_INT_PERCENT  (vid_red,                          vid_red,                               vid_red,                               0                      ),
    CVAR_INT_PERCENT  (vid_saturation,                   vid_saturation,                        vid_saturation,                        0                      ),
    CVAR_STRING       (vid_scaleapi,                     vid_scaleapi,                          vid_scaleapi,                          0                      ),
    CVAR_STRING       (vid_scalefilter,                  vid_scalefilter,                       vid_scalefilter,                       0                      ),
    CVAR_OTHER        (vid_screenresolution,             vid_screenresolution,                  vid_screenresolution,                  0                      ),
    CVAR_BOOL         (vid_showfps,                      vid_showfps,                           vid_showfps,                           BOOLVALUEALIAS         ),
    CVAR_INT          (vid_vsync,                        vid_vsync,                             vid_vsync,                             VSYNCVALUEALIAS        ),
    CVAR_BOOL         (vid_widescreen,                   vid_widescreen,                        vid_widescreen,                        BOOLVALUEALIAS         ),
    CVAR_OTHER        (vid_windowpos,                    vid_windowposition,                    vid_windowpos,                         0                      ),
    CVAR_OTHER        (vid_windowsize,                   vid_windowsize,                        vid_windowsize,                        0                      ),
#if defined(_WIN32)
    CVAR_STRING       (wad,                              wad,                                   wad,                                   0                      ),
#endif
    CVAR_STRING       (wadfolder,                        iwadfolder,                            wadfolder,                             0                      ),
    CVAR_INT_PERCENT  (weaponbob,                        weaponbob,                             weaponbob,                             0                      ),
    CVAR_BOOL         (weaponbounce,                     weaponbounce,                          weaponbounce,                          BOOLVALUEALIAS         ),
    CVAR_BOOL         (weaponcarousel,                   weaponcarousel,                        weaponcarousel,                        BOOLVALUEALIAS         ),
    CVAR_INT          (weaponcarouselbordercolor,        weaponcarouselbordercolour,            weaponcarouselbordercolor,             CAROUSELCOLORVALUEALIAS),
    CVAR_INT          (weaponcarouselcolor,              weaponcarouselcolour,                  weaponcarouselcolor,                   CAROUSELCOLORVALUEALIAS),
    CVAR_INT          (weaponcarouselhighlightcolor,     weaponcarouselhighlightcolour,         weaponcarouselhighlightcolor,          CAROUSELCOLORVALUEALIAS),
    CVAR_BOOL         (weaponrecoil,                     weaponrecoil,                          weaponrecoil,                          BOOLVALUEALIAS         ),
    CVAR_BOOL         (weapontilt,                       weapontilt,                            weapontilt,                            BOOLVALUEALIAS         ),
    BLANKLINE,
    COMMENT("; player stats" ),
    STAT_INT_UNSIGNED (automapopened,                    stat_automapopened,                    stat_automapopened,                    0                      ),
    STAT_INT_UNSIGNED (barrelsexploded,                  stat_barrelsexploded,                  stat_barrelsexploded,                  0                      ),
    STAT_INT_UNSIGNED (cheatsentered,                    stat_cheats,                           stat_cheatsentered,                    0                      ),
    STAT_INT_UNSIGNED (consoleopened,                    stat_consoleopened,                    stat_consoleopened,                    0                      ),
    STAT_INT_UNSIGNED (damageinflicted,                  stat_damageinflicted,                  stat_damageinflicted,                  0                      ),
    STAT_INT_UNSIGNED (damagereceived,                   stat_damagereceived,                   stat_damagereceived,                   0                      ),
    STAT_INT_UNSIGNED (deaths,                           stat_deaths,                           stat_deaths,                           0                      ),
    STAT_INT_UNSIGNED (distancetraveled,                 stat_distancetraveled,                 stat_distancetraveled,                 0                      ),
    STAT_INT_UNSIGNED (firstrun,                         stat_firstrun,                         stat_firstrun,                         0                      ),
    STAT_INT_UNSIGNED (gamesloaded,                      stat_gamesloaded,                      stat_gamesloaded,                      0                      ),
    STAT_INT_UNSIGNED (gamessaved,                       stat_gamessaved,                       stat_gamessaved,                       0                      ),
    STAT_INT_UNSIGNED (itemspickedup,                    stat_itemspickedup,                    stat_itemspickedup,                    0                      ),
    STAT_INT_UNSIGNED (itemspickedup_ammo_bullets,       stat_itemspickedup_ammo_bullets,       stat_itemspickedup_ammo[am_clip],      0                      ),
    STAT_INT_UNSIGNED (itemspickedup_ammo_shells,        stat_itemspickedup_ammo_shells,        stat_itemspickedup_ammo[am_shell],     0                      ),
    STAT_INT_UNSIGNED (itemspickedup_ammo_rockets,       stat_itemspickedup_ammo_rockets,       stat_itemspickedup_ammo[am_misl],      0                      ),
    STAT_INT_UNSIGNED (itemspickedup_ammo_cells,         stat_itemspickedup_ammo_cells,         stat_itemspickedup_ammo[am_cell],      0                      ),
    STAT_INT_UNSIGNED (itemspickedup_ammo_fuel,          stat_itemspickedup_ammo_fuel,          stat_itemspickedup_ammo_fuel,          0                      ),
    STAT_INT_UNSIGNED (itemspickedup_armor,              stat_itemspickedup_armor,              stat_itemspickedup_armor,              0                      ),
    STAT_INT_UNSIGNED (itemspickedup_health,             stat_itemspickedup_health,             stat_itemspickedup_health,             0                      ),
    STAT_INT_UNSIGNED (itemspickedup_keys,               stat_itemspickedup_keys,               stat_itemspickedup_keys,               0                      ),
    STAT_INT_UNSIGNED (itemspickedup_powerups,           stat_itemspickedup_powerups,           stat_itemspickedup_powerups,           0                      ),
    STAT_INT_UNSIGNED (mapsfinished,                     mapscompleted,                         stat_mapsfinished,                     0                      ),
    STAT_INT_UNSIGNED (mapsstarted,                      stat_mapsstarted,                      stat_mapsstarted,                      0                      ),
    STAT_INT_UNSIGNED (monstersgibbed,                   stat_monstersgibbed,                   stat_monstersgibbed,                   0                      ),
    STAT_INT_UNSIGNED (monsterskilled,                   stat_monsterskilled,                   stat_monsterskilled_total,             0                      ),
    STAT_INT_UNSIGNED (monsterskilled_infighting,        stat_monsterskilled_infighting,        stat_monsterskilled_infighting,        0                      ),
    STAT_INT_UNSIGNED (monsterskilled_arachnotrons,      stat_monsterskilled_arachnotrons,      stat_monsterskilled[MT_BABY],          0                      ),
    STAT_INT_UNSIGNED (monsterskilled_archviles,         stat_monsterskilled_archviles,         stat_monsterskilled[MT_VILE],          0                      ),
    STAT_INT_UNSIGNED (monsterskilled_banshees,          stat_monsterskilled_banshees,          stat_monsterskilled[MT_BANSHEE],       0                      ),
    STAT_INT_UNSIGNED (monsterskilled_baronsofhell,      stat_monsterskilled_baronsofhell,      stat_monsterskilled[MT_BRUISER],       0                      ),
    STAT_INT_UNSIGNED (monsterskilled_cacodemons,        stat_monsterskilled_cacodemons,        stat_monsterskilled[MT_HEAD],          0                      ),
    STAT_INT_UNSIGNED (monsterskilled_chaingunners,      stat_monsterskilled_heavyweapondudes,  stat_monsterskilled[MT_CHAINGUY],      0                      ),
    STAT_INT_UNSIGNED (monsterskilled_cyberdemons,       stat_monsterskilled_cyberdemons,       stat_monsterskilled[MT_CYBORG],        0                      ),
    STAT_INT_UNSIGNED (monsterskilled_ghouls,            stat_monsterskilled_ghouls,            stat_monsterskilled[MT_GHOUL],         0                      ),
    STAT_INT_UNSIGNED (monsterskilled_hellknights,       stat_monsterskilled_hellknights,       stat_monsterskilled[MT_KNIGHT],        0                      ),
    STAT_INT_UNSIGNED (monsterskilled_imps,              stat_monsterskilled_imps,              stat_monsterskilled[MT_TROOP],         0                      ),
    STAT_INT_UNSIGNED (monsterskilled_lostsouls,         stat_monsterskilled_lostsouls,         stat_monsterskilled[MT_SKULL],         0                      ),
    STAT_INT_UNSIGNED (monsterskilled_mancubi,           stat_monsterskilled_mancubi,           stat_monsterskilled[MT_FATSO],         0                      ),
    STAT_INT_UNSIGNED (monsterskilled_mindweavers,       stat_monsterskilled_mindweavers,       stat_monsterskilled[MT_MINDWEAVER],    0                      ),
    STAT_INT_UNSIGNED (monsterskilled_painelementals,    stat_monsterskilled_painelementals,    stat_monsterskilled[MT_PAIN],          0                      ),
    STAT_INT_UNSIGNED (monsterskilled_pinkydemons,       stat_monsterskilled_demons,            stat_monsterskilled[MT_SERGEANT],      0                      ),
    STAT_INT_UNSIGNED (monsterskilled_revenants,         stat_monsterskilled_revenants,         stat_monsterskilled[MT_UNDEAD],        0                      ),
    STAT_INT_UNSIGNED (monsterskilled_shocktroopers,     stat_monsterskilled_shocktroopers,     stat_monsterskilled[MT_SHOCKTROOPER],  0                      ),
    STAT_INT_UNSIGNED (monsterskilled_shotgunguys,       stat_monsterskilled_shotgunguys,       stat_monsterskilled[MT_SHOTGUY],       0                      ),
    STAT_INT_UNSIGNED (monsterskilled_spectres,          stat_monsterskilled_spectres,          stat_monsterskilled[MT_SHADOWS],       0                      ),
    STAT_INT_UNSIGNED (monsterskilled_spidermasterminds, stat_monsterskilled_spidermasterminds, stat_monsterskilled[MT_SPIDER],        0                      ),
    STAT_INT_UNSIGNED (monsterskilled_tyrants,           stat_monsterskilled_tyrants,           stat_monsterskilled[MT_TYRANT],        0                      ),
    STAT_INT_UNSIGNED (monsterskilled_vassagos,          stat_monsterskilled_vassagos,          stat_monsterskilled[MT_VASSAGO],       0                      ),
    STAT_INT_UNSIGNED (monsterskilled_zombiemen,         stat_monsterskilled_zombiemen,         stat_monsterskilled[MT_POSSESSED],     0                      ),
    STAT_INT_UNSIGNED (monstersrespawned,                stat_monstersrespawned,                stat_monstersrespawned,                0                      ),
    STAT_INT_UNSIGNED (monstersresurrected,              stat_monstersresurrected,              stat_monstersresurrected,              0                      ),
    STAT_INT_UNSIGNED (monsterstelefragged,              stat_monsterstelefragged,              stat_monsterstelefragged,              0                      ),
    STAT_INT_UNSIGNED (runs,                             stat_runs,                             stat_runs,                             0                      ),
    STAT_INT_UNSIGNED (secretsfound,                     stat_secretsrevealed,                  stat_secretsfound,                     0                      ),
    STAT_INT_UNSIGNED (shotsfired_fists,                 stat_shotsfired_fists,                 stat_shotsfired[wp_fist],              0                      ),
    STAT_INT_UNSIGNED (shotsfired_chainsaw,              stat_shotsfired_chainsaw,              stat_shotsfired[wp_chainsaw],          0                      ),
    STAT_INT_UNSIGNED (shotsfired_pistol,                stat_shotsfired_pistol,                stat_shotsfired[wp_pistol],            0                      ),
    STAT_INT_UNSIGNED (shotsfired_shotgun,               stat_shotsfired_shotgun,               stat_shotsfired[wp_shotgun],           0                      ),
    STAT_INT_UNSIGNED (shotsfired_supershotgun,          stat_shotsfired_supershotgun,          stat_shotsfired[wp_supershotgun],      0                      ),
    STAT_INT_UNSIGNED (shotsfired_chaingun,              stat_shotsfired_chaingun,              stat_shotsfired[wp_chaingun],          0                      ),
    STAT_INT_UNSIGNED (shotsfired_rocketlauncher,        stat_shotsfired_rocketlauncher,        stat_shotsfired[wp_missile],           0                      ),
    STAT_INT_UNSIGNED (shotsfired_plasmarifle,           stat_shotsfired_plasmarifle,           stat_shotsfired[wp_plasma],            0                      ),
    STAT_INT_UNSIGNED (shotsfired_bfg9000,               stat_shotsfired_bfg9000,               stat_shotsfired[wp_bfg],               0                      ),
    STAT_INT_UNSIGNED (shotsfired_incinerator,           stat_shotsfired_incinerator,           stat_shotsfired_incinerator,           0                      ),
    STAT_INT_UNSIGNED (shotsfired_calamityblade,         stat_shotsfired_calamityblade,         stat_shotsfired_calamityblade,         0                      ),
    STAT_INT_UNSIGNED (shotssuccessful_fists,            stat_shotssuccessful_fist,             stat_shotssuccessful[wp_fist],         0                      ),
    STAT_INT_UNSIGNED (shotssuccessful_chainsaw,         stat_shotssuccessful_chainsaw,         stat_shotssuccessful[wp_chainsaw],     0                      ),
    STAT_INT_UNSIGNED (shotssuccessful_pistol,           stat_shotssuccessful_pistol,           stat_shotssuccessful[wp_pistol],       0                      ),
    STAT_INT_UNSIGNED (shotssuccessful_shotgun,          stat_shotssuccessful_shotgun,          stat_shotssuccessful[wp_shotgun],      0                      ),
    STAT_INT_UNSIGNED (shotssuccessful_supershotgun,     stat_shotssuccessful_supershotgun,     stat_shotssuccessful[wp_supershotgun], 0                      ),
    STAT_INT_UNSIGNED (shotssuccessful_chaingun,         stat_shotssuccessful_chaingun,         stat_shotssuccessful[wp_chaingun],     0                      ),
    STAT_INT_UNSIGNED (shotssuccessful_rocketlauncher,   stat_shotssuccessful_rocketlauncher,   stat_shotssuccessful[wp_missile],      0                      ),
    STAT_INT_UNSIGNED (shotssuccessful_plasmarifle,      stat_shotssuccessful_plasmarifle,      stat_shotssuccessful[wp_plasma],       0                      ),
    STAT_INT_UNSIGNED (shotssuccessful_bfg9000,          stat_shotssuccessful_bfg9000,          stat_shotssuccessful[wp_bfg],          0                      ),
    STAT_INT_UNSIGNED (shotssuccessful_incinerator,      stat_shotssuccessful_incinerator,      stat_shotssuccessful_incinerator,      0                      ),
    STAT_INT_UNSIGNED (shotssuccessful_calamityblade,    stat_shotssuccessful_calamityblade,    stat_shotssuccessful_calamityblade,    0                      ),
    STAT_INT_UNSIGNED (skilllevel_imtooyoungtodie,       stat_skilllevel_imtooyoungtodie,       stat_skilllevel_imtooyoungtodie,       0                      ),
    STAT_INT_UNSIGNED (skilllevel_heynottoorough,        stat_skilllevel_heynottoorough,        stat_skilllevel_heynottoorough,        0                      ),
    STAT_INT_UNSIGNED (skilllevel_hurtmeplenty,          stat_skilllevel_hurtmeplenty,          stat_skilllevel_hurtmeplenty,          0                      ),
    STAT_INT_UNSIGNED (skilllevel_ultraviolence,         stat_skilllevel_ultraviolence,         stat_skilllevel_ultraviolence,         0                      ),
    STAT_INT_UNSIGNED (skilllevel_nightmare,             stat_skilllevel_nightmare,             stat_skilllevel_nightmare,             0                      ),
    STAT_INT_UNSIGNED (suicides,                         stat_suicides,                         stat_suicides,                         0                      ),
    STAT_INT_UNSIGNED (timeplayed,                       stat_time,                             stat_timeplayed,                       0                      )
};

valuealias_t valuealiases[] =
{
    { "none",              armortype_none,                            ARMORTYPEVALUEALIAS     },
    { "green",             armortype_green,                           ARMORTYPEVALUEALIAS     },
    { "blue",              armortype_blue,                            ARMORTYPEVALUEALIAS     },
    { "none",              r_blood_none,                              BLOODVALUEALIAS         },
    { "red",               r_blood_red,                               BLOODVALUEALIAS         },
    { "all",               r_blood_all,                               BLOODVALUEALIAS         },
    { "green",             r_blood_green,                             BLOODVALUEALIAS         },
    { "nofuzz",            r_blood_nofuzz,                            BLOODVALUEALIAS         },
    { "off",               0,                                         BOOLVALUEALIAS          },
    { "0",                 0,                                         BOOLVALUEALIAS          },
    { "false",             0,                                         BOOLVALUEALIAS          },
    { "no",                0,                                         BOOLVALUEALIAS          },
    { "on",                1,                                         BOOLVALUEALIAS          },
    { "1",                 1,                                         BOOLVALUEALIAS          },
    { "true",              1,                                         BOOLVALUEALIAS          },
    { "yes",               1,                                         BOOLVALUEALIAS          },
    { "off",               0,                                         CAPVALUEALIAS           },
    { "auto",              weaponcarouselcolor_auto,                  CAROUSELCOLORVALUEALIAS },
    { "none",              crosshair_none,                            CROSSHAIRVALUEALIAS     },
    { "off",               crosshair_none,                            CROSSHAIRVALUEALIAS     },
    { "cross",             crosshair_cross,                           CROSSHAIRVALUEALIAS     },
    { "on",                crosshair_cross,                           CROSSHAIRVALUEALIAS     },
    { "angle",             crosshair_angle,                           CROSSHAIRVALUEALIAS     },
    { "dot",               crosshair_dot,                             CROSSHAIRVALUEALIAS     },
    { "bigcross",          crosshair_bigcross,                        CROSSHAIRVALUEALIAS     },
    { "circle",            crosshair_circle,                          CROSSHAIRVALUEALIAS     },
    { "bigcircle",         crosshair_bigcircle,                       CROSSHAIRVALUEALIAS     },
    { "chevron",           crosshair_chevron,                         CROSSHAIRVALUEALIAS     },
    { "chevrons",          crosshair_chevrons,                        CROSSHAIRVALUEALIAS     },
    { "arcs",              crosshair_arcs,                            CROSSHAIRVALUEALIAS     },
    { "low",               r_detail_low,                              DETAILVALUEALIAS        },
    { "high",              r_detail_high,                             DETAILVALUEALIAS        },
    { "auto",              con_edgecolor_auto,                        EDGECOLORVALUEALIAS     },
    { "american",          english_american,                          ENGLISHVALUEALIAS       },
    { "british",           english_british,                           ENGLISHVALUEALIAS       },
    { "none",              r_fakecontrast_none,                       FAKECONTRASTVALUEALIAS  },
    { "vanilla",           r_fakecontrast_vanilla,                    FAKECONTRASTVALUEALIAS  },
    { "smooth",            r_fakecontrast_smooth,                     FAKECONTRASTVALUEALIAS  },
    { "off",               r_gamma_off,                               GAMMAVALUEALIAS         },
    { "other",             playergender_other,                        GENDERVALUEALIAS        },
    { "male",              playergender_male,                         GENDERVALUEALIAS        },
    { "female",            playergender_female,                       GENDERVALUEALIAS        },
    { "big",               r_hud_style_big,                           HUDSTYLEVALUEALIAS      },
    { "small",             r_hud_style_small,                         HUDSTYLEVALUEALIAS      },
    { "alternate",         r_hud_style_alternate,                     HUDSTYLEVALUEALIAS      },
    { "invertedgrayscale", r_invulnerabilityeffect_invertedgrayscale, INVULNVALUEALIAS        },
    { "grayscale",         r_invulnerabilityeffect_grayscale,         INVULNVALUEALIAS        },
    { "greyscale",         r_invulnerabilityeffect_grayscale,         INVULNVALUEALIAS        },
    { "short",             am_pathlength_short,                       PATHLENGTHVALUEALIAS    },
    { "medium",            am_pathlength_medium,                      PATHLENGTHVALUEALIAS    },
    { "long",              am_pathlength_long,                        PATHLENGTHVALUEALIAS    },
    { "endless",           am_pathlength_endless,                     PATHLENGTHVALUEALIAS    },
    { "vanilla",           am_playerarrow_vanilla,                    PLAYERARROWVALUEALIAS   },
    { "modern",            am_playerarrow_modern,                     PLAYERARROWVALUEALIAS   },
    { "auto",              vid_aspectratio_auto,                      RATIOVALUEALIAS         },
    { "16:9",              vid_aspectratio_16_9,                      RATIOVALUEALIAS         },
    { "16:10",             vid_aspectratio_16_10,                     RATIOVALUEALIAS         },
    { "21:9",              vid_aspectratio_21_9,                      RATIOVALUEALIAS         },
    { "32:9",              vid_aspectratio_32_9,                      RATIOVALUEALIAS         },
    { "none",              am_secretcolor_none,                       SECRETCOLORVALUEALIAS   },
    { "vanilla",           r_skyprojection_vanilla,                   SKYPROJECTIONVALUEALIAS },
    { "linear",            r_skyprojection_linear,                    SKYPROJECTIONVALUEALIAS },
    { "cylindrical",       r_skyprojection_cylindrical,               SKYPROJECTIONVALUEALIAS },
    { "off",               sucktime_off,                              SUCKTIMEVALUEALIAS      },
    { "military",          timeformat_military,                       TIMEFORMATVALUEALIAS    },
    { "standard",          timeformat_standard,                       TIMEFORMATVALUEALIAS    },
    { "imperial",          units_imperial,                            UNITSVALUEALIAS         },
    { "metric",            units_metric,                              UNITSVALUEALIAS         },
    { "face",              r_voxelangles_face,                        VOXELANGLESVALUEALIAS   },
    { "smart",             r_voxelangles_smart,                       VOXELANGLESVALUEALIAS   },
    { "spin",              r_voxelangles_spin,                        VOXELANGLESVALUEALIAS   },
    { "off",               r_voxels_off,                              VOXELSVALUEALIAS        },
    { "auto",              r_voxels_auto,                             VOXELSVALUEALIAS        },
    { "on",                r_voxels_on,                               VOXELSVALUEALIAS        },
#if !defined (__APPLE__)
    { "adaptive",          vid_vsync_adaptive,                        VSYNCVALUEALIAS         },
#endif
    { "off",               vid_vsync_off,                             VSYNCVALUEALIAS         },
    { "on",                vid_vsync_on,                              VSYNCVALUEALIAS         },
    { "low",               con_warninglevel_low,                      WARNINGLEVELVALUEALIAS  },
    { "medium",            con_warninglevel_medium,                   WARNINGLEVELVALUEALIAS  },
    { "high",              con_warninglevel_high,                     WARNINGLEVELVALUEALIAS  },
    { "fists",             wp_fist,                                   WEAPONVALUEALIAS        },
    { "pistol",            wp_pistol,                                 WEAPONVALUEALIAS        },
    { "shotgun",           wp_shotgun,                                WEAPONVALUEALIAS        },
    { "chaingun",          wp_chaingun,                               WEAPONVALUEALIAS        },
    { "rocketlauncher",    wp_missile,                                WEAPONVALUEALIAS        },
    { "plasmarifle",       wp_plasma,                                 WEAPONVALUEALIAS        },
    { "incinerator",       wp_id24incinerator,                        WEAPONVALUEALIAS        },
    { "bfg9000",           wp_bfg,                                    WEAPONVALUEALIAS        },
    { "calamityblade",     wp_id24calamityblade,                      WEAPONVALUEALIAS        },
    { "chainsaw",          wp_chainsaw,                               WEAPONVALUEALIAS        },
    { "supershotgun",      wp_supershotgun,                           WEAPONVALUEALIAS        },
    { "",                  0,                                         0                       }
};

static void SaveBind(FILE *file, const char *control, const char *action)
{
    if (action[0] == '+')
    {
        if (strlen(control) == 1)
            fprintf(file, "bind '%s' %s\n", (control[0] == '=' ? "+" : control), action);
        else
            fprintf(file, "bind %s %s\n", control, action);
    }
    else
    {
        if (strlen(control) == 1)
            fprintf(file, "bind '%s' \"%s\"\n", (control[0] == '=' ? "+" : control), action);
        else
            fprintf(file, "bind %s \"%s\"\n", control, action);
    }
}

static void SaveBindByValue(FILE *file, char *action, int value, controltype_t type)
{
    for (int i = 0; controls[i].type; i++)
        if (controls[i].type == type && controls[i].value == value)
        {
            SaveBind(file, controls[i].control, action);
            break;
        }
}

#if defined(_WIN32)
static char *M_ConvertAnsiToUtf8(const char *input)
{
    WCHAR   *wide;
    int     utf8len;
    char    *output;

    if (!input)
        return M_StringDuplicate("");

    if (!(wide = (WCHAR *)malloc(32768 * sizeof(WCHAR))))
        return M_StringDuplicate(input);

    if (!MultiByteToWideChar(CP_ACP, 0, input, -1, wide, 32768))
    {
        free(wide);
        return M_StringDuplicate(input);
    }

    if (!(utf8len = WideCharToMultiByte(CP_UTF8, 0, wide, -1, NULL, 0, NULL, NULL))
        || !(output = malloc((size_t)utf8len)))
    {
        free(wide);
        return M_StringDuplicate(input);
    }

    if (!WideCharToMultiByte(CP_UTF8, 0, wide, -1, output, utf8len, NULL, NULL))
    {
        free(wide);
        free(output);
        return M_StringDuplicate(input);
    }

    free(wide);
    return output;
}

static char *M_ConvertUtf8ToAnsi(const char *input)
{
    WCHAR   *wide;
    int     ansilen;
    char    *output;

    if (!input)
        return M_StringDuplicate("");

    if (!(wide = (WCHAR *)malloc(32768 * sizeof(WCHAR))))
        return M_StringDuplicate(input);

    if (!MultiByteToWideChar(CP_UTF8, 0, input, -1, wide, 32768))
    {
        free(wide);
        return M_StringDuplicate(input);
    }

    if (!(ansilen = WideCharToMultiByte(CP_ACP, 0, wide, -1, NULL, 0, "?", NULL))
        || !(output = malloc((size_t)ansilen)))
    {
        free(wide);
        return M_StringDuplicate(input);
    }

    if (!WideCharToMultiByte(CP_ACP, 0, wide, -1, output, ansilen, "?", NULL))
    {
        free(wide);
        free(output);
        return M_StringDuplicate(input);
    }

    free(wide);
    return output;
}
#endif

//
// M_SaveCVARs
//
void M_SaveCVARs(void)
{
    int         numaliases = 0;
    const int   numcvars = arrlen(cvars);
    FILE        *file;

    if (!cvarsloaded || vanilla || togglingvanilla || splashscreen)
        return;

    if (!(file = fopen(configfile, "wb")))
    {
        static bool warning;

        if (!warning)
        {
            warning = true;
            C_Warning(0, BOLD("%s") " couldn't be saved.", configfile);
        }

        return;
    }

#if defined(_WIN32)
    fputs("\xEF\xBB\xBF", file);
#endif

    if (!widestcvar)
        for (int i = 0; i < numcvars; i++)
            widestcvar = MAX(widestcvar, (int)strlen(cvars[i].name));

    for (int i = 0; i < numcvars; i++)
    {
        if (!*cvars[i].name)
        {
            fputs("\n", file);
            continue;
        }

        if (cvars[i].name[0] == ';')
        {
            fputs(cvars[i].name, file);
            continue;
        }

        // Print the name
        fprintf(file, "%-*s ", widestcvar, cvars[i].name);

        // Print the value
        switch (cvars[i].type)
        {
            case DEFAULT_BOOL:
            {
                bool    alias = false;
                int     value = *(bool *)cvars[i].location;

                for (int j = 0; *valuealiases[j].text; j++)
                    if (value == valuealiases[j].value && cvars[i].valuealiastype == valuealiases[j].type)
                    {
                        fputs(valuealiases[j].text, file);
                        alias = true;
                        break;
                    }

                if (!alias)
                {
                    char    *temp = commify(value);

                    fputs(temp, file);
                    free(temp);
                }

                break;
            }

            case DEFAULT_INT32:
            {
                bool    alias = false;
                int     value = *(int *)cvars[i].location;

                for (int j = 0; *valuealiases[j].text; j++)
                    if (value == valuealiases[j].value && cvars[i].valuealiastype == valuealiases[j].type)
                    {
                        fputs(valuealiases[j].text, file);
                        alias = true;
                        break;
                    }

                if (!alias)
                {
                    char    *temp = commify(value);

                    fputs(temp, file);
                    free(temp);
                }

                break;
            }

            case DEFAULT_UINT64:
                if (!M_CheckParm("-nostats"))
                {
                    char    *temp = commify(*(uint64_t *)cvars[i].location);

                    fputs(temp, file);
                    free(temp);
                }

                break;

            case DEFAULT_INT32_PERCENT:
            {
                bool    alias = false;
                int     value = *(int *)cvars[i].location;

                for (int j = 0; *valuealiases[j].text; j++)
                    if (value == valuealiases[j].value && cvars[i].valuealiastype == valuealiases[j].type)
                    {
                        fputs(valuealiases[j].text, file);
                        alias = true;
                        break;
                    }

                if (!alias)
                {
                    char    *temp = commify(value);

                    fprintf(file, "%s%%", temp);
                    free(temp);
                }

                break;
            }

            case DEFAULT_FLOAT:
            {
                float   value = *(float *)cvars[i].location;

                if (M_StringCompare(cvars[i].name, stringize(r_gamma)))
                {
                    bool    alias = false;

                    for (int j = 0; *valuealiases[j].text; j++)
                        if (value == valuealiases[j].value && cvars[i].valuealiastype == valuealiases[j].type)
                        {
                            fputs(valuealiases[j].text, file);
                            alias = true;
                            break;
                        }

                    if (!alias)
                    {
                        static char buffer[128];
                        int         len;

                        M_snprintf(buffer, sizeof(buffer), "%.2f", value);
                        len = (int)strlen(buffer);

                        if (len >= 2 && buffer[len - 1] == '0' && buffer[len - 2] == '0')
                            buffer[len - 1] = '\0';

                        fputs(buffer, file);
                    }
                }
                else
                {
                    char    *temp = striptrailingzero(value, 1);

                    fputs(temp, file);
                    free(temp);
                }

                break;
            }

            case DEFAULT_FLOAT_PERCENT:
            {
                bool    alias = false;
                float   value = *(float *)cvars[i].location;

                for (int j = 0; *valuealiases[j].text; j++)
                    if (value == valuealiases[j].value && cvars[i].valuealiastype == valuealiases[j].type)
                    {
                        fputs(valuealiases[j].text, file);
                        alias = true;
                        break;
                    }

                if (!alias)
                {
                    char    *temp = striptrailingzero(value, 1);

                    fprintf(file, "%s%%", temp);
                    free(temp);
                }

                break;
            }

            case DEFAULT_STRING:
            {
                const char  *value = *(char **)cvars[i].location;

                if (!value)
                    value = "";

#if defined(_WIN32)
                char        *temp = M_ConvertAnsiToUtf8(value);
                const bool  raw = (M_StringCompare(value, EMPTYVALUE)
                                || M_StringCompare(cvars[i].name, stringize(version)));

                if (raw)
                    fputs(temp, file);
                else
                    fprintf(file, "\"%s\"", temp);

                free(temp);
#else
                if (M_StringCompare(value, EMPTYVALUE)
                    || M_StringCompare(cvars[i].name, stringize(version)))
                    fputs(value, file);
                else
                    fprintf(file, "\"%s\"", value);
#endif

                break;
            }

            case DEFAULT_OTHER:
            {
#if defined(_WIN32)
                char    *temp = M_ConvertAnsiToUtf8(*(char **)cvars[i].location);

                fputs(temp, file);
                free(temp);
#else
                fputs(*(char **)cvars[i].location, file);
#endif
                break;
            }
        }

        fputs("\n", file);
    }

    fputs("\n; bound controls\n", file);

    for (int i = 0; *actions[i].action; i++)
    {
        if (actions[i].keyboard1 && *(int *)actions[i].keyboard1)
            SaveBindByValue(file, actions[i].action, *(int *)actions[i].keyboard1, keyboardcontrol);

        if (actions[i].keyboard2 && *(int *)actions[i].keyboard2)
            SaveBindByValue(file, actions[i].action, *(int *)actions[i].keyboard2, keyboardcontrol);
    }

    for (int i = 0; controls[i].type; i++)
        if (controls[i].type == keyboardcontrol && keyactionlist[controls[i].value][0])
            SaveBind(file, controls[i].control, keyactionlist[controls[i].value]);

    for (int i = 0; *actions[i].action; i++)
        if (actions[i].mouse1 && *(int *)actions[i].mouse1 != -1)
            SaveBindByValue(file, actions[i].action, *(int *)actions[i].mouse1, mousecontrol);

    for (int i = 0; controls[i].type; i++)
        if (controls[i].type == mousecontrol && mouseactionlist[controls[i].value][0])
            SaveBind(file, controls[i].control, mouseactionlist[controls[i].value]);

    for (int i = 0; *actions[i].action; i++)
    {
        if (actions[i].controller1 && *(int *)actions[i].controller1)
            SaveBindByValue(file, actions[i].action, *(int *)actions[i].controller1, controllercontrol);

        if (actions[i].controller2 && *(int *)actions[i].controller2)
            SaveBindByValue(file, actions[i].action, *(int *)actions[i].controller2, controllercontrol);
    }

    for (int i = 0; i < MAXALIASES; i++)
        if (*aliases[i].name)
            numaliases++;

    if (numaliases)
    {
        fputs("\n; aliases\n", file);

        for (int i = 0; i < MAXALIASES; i++)
            if (*aliases[i].name)
                fprintf(file, "alias %s \"%s\"\n", aliases[i].name, aliases[i].string);
    }

    fclose(file);
}

void M_SetStringCVAR(char **location, const char *value)
{
    static struct
    {
        char    **location;
        char    *string;
    } allocated[16];

    char    *string = M_StringDuplicate(value);

    for (int i = 0; i < arrlen(allocated); i++)
        if (!allocated[i].location || allocated[i].location == location)
        {
            if (allocated[i].location && allocated[i].string == *location)
                free(*location);

            allocated[i].location = location;
            allocated[i].string = string;
            break;
        }

    *location = string;
}

// Parses bool values in the configuration file
static int ParseBoolParameter(const char *cvar, const char *value, const int valuealiastype)
{
    int index;
    int defaultnumber;

    for (int i = 0; *valuealiases[i].text; i++)
        if (M_StringCompare(value, valuealiases[i].text) && valuealiastype == valuealiases[i].type)
            return valuealiases[i].value;

    index = C_GetIndex(cvar);
    defaultnumber = (int)consolecmds[index].defaultnumber;

    C_Warning(0, "The " BOLD("%s") " CVAR in " BOLD(DOOMRETRO_CONFIGFILE) " is invalid and has been reset "
        "to its default of " BOLD("%s") ".", consolecmds[index].name, (defaultnumber ? "on" : "off"));

    return defaultnumber;
}

// Parses integer values in the configuration file
static int ParseIntParameter(const char *cvar, const char *strparm, const int valuealiastype)
{
    int parm;
    int index;

    for (int i = 0; *valuealiases[i].text; i++)
        if (M_StringCompare(strparm, valuealiases[i].text) && valuealiastype == valuealiases[i].type)
            return valuealiases[i].value;

    index = C_GetIndex(cvar);

    if (sscanf(strparm, "%10d", &parm) == 1
        && parm >= consolecmds[index].minimumvalue && parm <= consolecmds[index].maximumvalue)
        return parm;
    else
    {
        int     defaultnumber = (int)consolecmds[index].defaultnumber;
        char    *temp = C_LookupAliasFromValue(defaultnumber, consolecmds[index].aliases);

        C_Warning(0, "The " BOLD("%s") " CVAR in " BOLD(DOOMRETRO_CONFIGFILE) " is "
            "invalid and has been reset to its default of " BOLD("%s%s") ".",
            consolecmds[index].name, temp, (consolecmds[index].flags == CF_PERCENT ? "%%" : ""));
        free(temp);

        return defaultnumber;
    }
}

// Parses float values in the configuration file
static float ParseFloatParameter(const char *cvar, const char *strparm, const int valuealiastype)
{
    float   parm;
    int     index;

    for (int i = 0; *valuealiases[i].text; i++)
        if (M_StringCompare(strparm, valuealiases[i].text) && valuealiastype == valuealiases[i].type)
            return (float)valuealiases[i].value;

    index = C_GetIndex(cvar);

    if (M_StringCompare(cvar, stringize(r_gamma))
        && sscanf(strparm, "%10f", &parm) == 1
        && parm >= r_gamma_min && parm <= r_gamma_max)
        return parm;
    else if (sscanf(strparm, "%10f", &parm) == 1
        && parm >= (float)consolecmds[index].minimumvalue && parm <= (float)consolecmds[index].maximumvalue)
        return parm;
    else
    {
        float   defaultnumber = consolecmds[index].defaultnumber;
        char    *temp = striptrailingzero(*(float *)consolecmds[index].variable, 1);

        C_Warning(0, "The " BOLD("%s") " CVAR in " BOLD(DOOMRETRO_CONFIGFILE) " is "
            "invalid and has been reset to its default of " BOLD("%s%s") ".",
            consolecmds[index].name, temp, (consolecmds[index].flags == CF_PERCENT ? "%%" : ""));
        free(temp);

        return defaultnumber;
    }
}

static bool M_EarlierVersion(char *version1, char *version2)
{
    int major1 = 0;
    int minor1 = 0;
    int patch1 = 0;
    int major2 = 0;
    int minor2 = 0;
    int patch2 = 0;

    if (sscanf(version1, "%d.%d.%d", &major1, &minor1, &patch1) == 3)
    {
        if (sscanf(version2, "%d.%d.%d", &major2, &minor2, &patch2) == 3)
            return (major1 < major2
                || (major1 == major2 && minor1 < minor2)
                || (major1 == major2 && minor1 == minor2 && patch1 < patch2));
        else if (sscanf(version2, "%d.%d", &major2, &minor2) == 2)
            return (major1 < major2
                || (major1 == major2 && minor1 <= minor2));
    }
    else if (sscanf(version1, "%d.%d", &major1, &minor1) == 2)
    {
        if (sscanf(version2, "%d.%d.%d", &major2, &minor2, &patch2) == 3)
            return (major1 < major2
                || (major1 == major2 && minor1 <= minor2));
        else if (sscanf(version2, "%d.%d", &major2, &minor2) == 2)
            return (major1 < major2
                || (major1 == major2 && minor1 < minor2));
    }

    return false;
}

static void M_CheckCVARs(void)
{
    if (!*wadfolder || M_StringCompare(wadfolder, wadfolder_default) || !M_FolderExists(wadfolder))
        D_InitWADfolder();

    I_SetGamma(r_gamma);

    if (M_StringCompare(playername, "you"))
        playername = playername_default;

    if (r_screensize < r_screensize_max)
    {
        r_hud = false;

        if (r_screensize < r_screensize_max - 1)
            vid_widescreen = false;
    }
    else if (!vid_widescreen)
    {
        r_hud = false;
        r_screensize = r_screensize_max - 1;
    }

    musicvolume = (s_musicvolume * 31 + 50) / 100;

    sfxvolume = (s_sfxvolume * 31 + 50) / 100;

    if (M_EarlierVersion(version, DOOMRETRO_VERSIONSTRING_5_7_2))
        stat_distancetraveled /= UNITSPERFOOT;

    if (M_EarlierVersion(version, version_default))
        C_Warning(0, "Thank you for upgrading " ITALICS(DOOMRETRO_NAME "!")
            " Enter " BOLD("releasenotes") " to list what's changed since the last version.");

    version = version_default;

    if (!M_StringCompare(vid_scaleapi, vid_scaleapi_software)
#if defined(_WIN32)
        && !M_StringCompare(vid_scaleapi, vid_scaleapi_direct3d)
#else
        && !M_StringCompare(vid_scaleapi, vid_scaleapi_opengles)
        && !M_StringCompare(vid_scaleapi, vid_scaleapi_opengles2)
#endif
        && !M_StringCompare(vid_scaleapi, vid_scaleapi_opengl))
    {
        vid_scaleapi = vid_scaleapi_default;
        C_Warning(0, "The " BOLD("%s") " CVAR in " BOLD(DOOMRETRO_CONFIGFILE) " is "
            "invalid and has been reset to its default of " BOLD("\"%s\"") ".",
            stringize(vid_scaleapi), vid_scaleapi_default);
    }

    if (!M_StringCompare(vid_scalefilter, vid_scalefilter_linear)
        && !M_StringCompare(vid_scalefilter, vid_scalefilter_nearest)
        && !M_StringCompare(vid_scalefilter, vid_scalefilter_nearest_linear))
    {
        vid_scalefilter = vid_scalefilter_default;
        C_Warning(0, "The " BOLD("%s") " CVAR in " BOLD(DOOMRETRO_CONFIGFILE) " is "
            "invalid and has been reset to its default of " BOLD("\"%s\"") ".",
            stringize(vid_scalefilter), vid_scalefilter_default);
    }

    if (!keyboardsizedown && !keyboardsizedown2 && !IsControlBound(keyboardcontrol, '-', false))
        bindfunc2("bind", "'-' +sizedown");

    if (!keyboardsizeup && !keyboardsizeup2 && !IsControlBound(keyboardcontrol, '=', false))
        bindfunc2("bind", "'=' +sizeup");

    if (!keyboardweapon8A && !keyboardweapon8B && !IsControlBound(keyboardcontrol, '8', false))
        bindfunc2("bind", "'8' +weapon8");

    if (!keyboardweapon9A && !keyboardweapon9B && !IsControlBound(keyboardcontrol, '9', false))
        bindfunc2("bind", "'9' +weapon9");
}

//
// M_LoadCVARs
//
void M_LoadCVARs(const char *filename)
{
    const bool  isconfigfile = M_StringEndsWith(filename, DOOMRETRO_CONFIGFILE);
    int         bindcount = 0;
    int         cvarcount = 0;
    int         statcount = 0;
    const int   numcvars = arrlen(cvars);
    char        line[1024];
    bool        firstline = true;

    // read the file in, overriding any set defaults
    FILE        *file = fopen(filename, "rb");

    if (!file)
    {
        C_Output("All settings will be saved in " BOLD("%s") ".", filename);
        cvarsloaded = true;

        if (M_CheckParm("-norun"))
        {
            M_SaveCVARs();
            exit(0);
        }

        return;
    }

    if (isconfigfile && !togglingvanilla)
        for (int i = 0; i < MAXALIASES; i++)
        {
            aliases[i].name[0] = '\0';
            aliases[i].string[0] = '\0';
        }

    // Clear all default controls before reading them from config file
    if (isconfigfile && (!togglingvanilla || !vanilla))
    {
        for (int i = 0; *actions[i].action; i++)
        {
            if (actions[i].keyboard1)
                *(int *)actions[i].keyboard1 = 0;

            if (actions[i].keyboard2)
                *(int *)actions[i].keyboard2 = 0;

            if (actions[i].mouse1)
                *(int *)actions[i].mouse1 = -1;

            if (actions[i].controller1)
                *(int *)actions[i].controller1 = 0;

            if (actions[i].controller2)
                *(int *)actions[i].controller2 = 0;
        }

        for (int i = 0; i < NUMKEYS; i++)
            keyactionlist[i][0] = '\0';

        for (int i = 0; i < MAXMOUSEBUTTONS + 4; i++)
            mouseactionlist[i][0] = '\0';
    }

    while (fgets(line, sizeof(line), file))
    {
        char    cvar[64] = "";
        char    value[256] = "";

        if (firstline && (unsigned char)line[0] == 0xEF
            && (unsigned char)line[1] == 0xBB && (unsigned char)line[2] == 0xBF)
            memmove(line, line + 3, strlen(line + 3) + 1);

        firstline = false;

        if (sscanf(line, "%63s %255[^\r\n]", cvar, value) != 2)
            continue;

        if (cvar[0] == ';')
            continue;

        if (M_StringCompare(cvar, "bind"))
        {
            nobindoutput = isconfigfile;
            bindfunc2("bind", value);
            nobindoutput = false;
            bindcount++;
            continue;
        }
        else if (M_StringCompare(cvar, "alias"))
        {
            if (!togglingvanilla)
                aliasfunc2("alias", value);

            continue;
        }

        if (togglingvanilla)
        {
            char    *temp1 = uncommify(value);
            char    *temp2 = M_StringJoin(cvar, " ", temp1, NULL);

            C_ExecuteInput(temp2);
            free(temp1);
            free(temp2);
            continue;
        }

        if (M_StringCompare(cvar, "r_althud"))
        {
            if (M_StringCompare(value, "on"))
                r_hud_style = r_hud_style_alternate;

            continue;
        }

        // Find the setting in the list
        for (int i = 0; i < numcvars; i++)
        {
            if (!M_StringCompare(cvar, cvars[i].name) && !M_StringCompare(cvar, cvars[i].oldname))
                continue;       // not this one

            // parameter found
            switch (cvars[i].type)
            {
                case DEFAULT_STRING:
                {
                    char    *temp;
                    size_t  length;
                    size_t  cmdlength = (size_t)consolecmds[C_GetIndex(cvar)].length;

#if defined(_WIN32)
                    char    *decoded = M_ConvertUtf8ToAnsi(value);

                    temp = M_StringDuplicate(decoded);
                    free(decoded);
#else
                    temp = M_StringDuplicate(value);
#endif

                    length = strlen(temp);

                    M_StripQuotes(temp);

                    if (cmdlength < length)
                        temp[cmdlength] = '\0';

                    M_SetStringCVAR((char **)cvars[i].location, temp);
                    free(temp);
                    cvarcount++;
                    break;
                }

                case DEFAULT_BOOL:
                    *(bool *)cvars[i].location = ParseBoolParameter(cvars[i].name, value, cvars[i].valuealiastype);
                    cvarcount++;
                    break;

                case DEFAULT_INT32:
                {
                    char    *temp = uncommify(value);

                    *(int *)cvars[i].location = ParseIntParameter(cvars[i].name, temp, cvars[i].valuealiastype);
                    free(temp);
                    cvarcount++;
                    break;
                }

                case DEFAULT_UINT64:
                {
                    char    *temp = uncommify(value);
                    char    *endptr = NULL;

                    errno = 0;

                    if (temp[0] == '-')
                        *(uint64_t *)cvars[i].location = 0;
                    else
                    {
                        uint64_t    parsed = strtoull(temp, &endptr, 10);

                        if (endptr == temp || *endptr != '\0' || errno == ERANGE)
                            *(uint64_t *)cvars[i].location = 0;
                        else
                        {
                            *(uint64_t *)cvars[i].location = (uint64_t)parsed;
                            statcount++;
                        }
                    }

                    free(temp);
                    break;
                }

                case DEFAULT_INT32_PERCENT:
                {
                    char    *temp = uncommify(value);

                    if (temp[strlen(temp) - 1] == '%')
                        temp[strlen(temp) - 1] = '\0';

                    *(int *)cvars[i].location = ParseIntParameter(cvars[i].name, temp, cvars[i].valuealiastype);
                    free(temp);
                    cvarcount++;
                    break;
                }

                case DEFAULT_FLOAT:
                {
                    char    *temp = uncommify(value);

                    *(float *)cvars[i].location = ParseFloatParameter(cvars[i].name, temp, cvars[i].valuealiastype);
                    free(temp);
                    cvarcount++;
                    break;
                }

                case DEFAULT_FLOAT_PERCENT:
                {
                    char    *temp = uncommify(value);

                    if (temp[strlen(temp) - 1] == '%')
                        temp[strlen(temp) - 1] = '\0';

                    *(float *)cvars[i].location = ParseFloatParameter(cvars[i].name, temp, cvars[i].valuealiastype);
                    free(temp);
                    cvarcount++;
                    break;
                }

                case DEFAULT_OTHER:
                {
#if defined(_WIN32)
                    char    *decoded = M_ConvertUtf8ToAnsi(value);

                    M_SetStringCVAR((char **)cvars[i].location, decoded);
                    free(decoded);
#else
                    M_SetStringCVAR((char **)cvars[i].location, value);
#endif
                    cvarcount++;
                    break;
                }
            }
        }
    }

    if (ferror(file))
        C_Warning(0, "An error occurred while reading " BOLD("%s") ".", filename);

    fclose(file);

    if (!togglingvanilla)
    {
        if (isconfigfile)
        {
            char    *temp1 = commify(cvarcount);
            char    *temp2 = commify(statcount);
            char    *temp3 = commify(bindcount);

            C_Output("%s CVARs and %s player stats have been loaded from " BOLD("%s") ".", temp1, temp2, filename);
            C_Output("%s actions have been bound to controls for the keyboard, mouse and controller.", temp3);

            free(temp1);
            free(temp2);
            free(temp3);
        }

        cvarsloaded = true;
    }

    M_CheckCVARs();
}
