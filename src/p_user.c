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

#include "c_cmds.h"
#include "c_console.h"
#include "d_deh.h"
#include "doomstat.h"
#include "g_game.h"
#include "hu_stuff.h"
#include "i_system.h"
#include "i_timer.h"
#include "m_config.h"
#include "m_menu.h"
#include "p_inter.h"
#include "p_local.h"
#include "r_sky.h"
#include "s_sound.h"
#include "st_stuff.h"

bool        autousing = false;
int         deadpitch = -1;

static int  *ammodiffspeed;
static int  *maxammodiffspeed;
static int  armordiffspeed = 0;
static int  healthdiffspeed = 0;

//
// Movement
//

//
// P_Thrust
// Moves the given origin along a given angle.
//
static void P_Thrust(angle_t angle, fixed_t move)
{
    viewplayer->mo->momx += FixedMul(move, finecosine[(angle >>= ANGLETOFINESHIFT)]);
    viewplayer->mo->momy += FixedMul(move, finesine[angle]);
}

//
// P_Bob
// Same as P_Thrust(), but only affects bobbing.
//
// killough 10/98: We apply thrust separately between the real physical player
// and the part which affects bobbing. This way, bobbing only comes from player
// motion, nothing external, avoiding many problems, e.g. bobbing should not
// occur on conveyors, unless the player walks on one, and bobbing should be
// reduced at a regular rate, even on ice (where the player coasts).
//
static void P_Bob(angle_t angle, fixed_t move)
{
    viewplayer->momx += FixedMul(move, finecosine[(angle >>= ANGLETOFINESHIFT)]);
    viewplayer->momy += FixedMul(move, finesine[angle]);
}

static bool P_IsCrouching(const mobj_t *mo)
{
    return (mo->height < mo->info->height);
}

static void P_UpdateCrouch(mobj_t *mo, const bool held)
{
    if (held)
    {
        if (!P_IsCrouching(mo) && mo->info->height > 1)
        {
            mo->height = mo->info->height / 2;
            viewplayer->deltaviewheight = 0;
        }
    }
    else if (P_IsCrouching(mo) && P_CanStand(mo))
    {
        mo->height = mo->info->height;
        viewplayer->deltaviewheight = MAX(0, (VIEWHEIGHT - viewplayer->viewheight) >> 3);
    }
}

//
// P_CalcHeight
// Calculate the walking/running height adjustment
//
void P_CalcHeight(void)
{
    mobj_t  *mo = viewplayer->mo;

    viewplayer->viewz = mo->z + viewplayer->viewheight;

    if (viewplayer->playerstate == PST_LIVE)
    {
        // Regular movement bobbing
        // (needs to be calculated for gun swing even if not on ground)
        const fixed_t   momx = viewplayer->momx;
        const fixed_t   momy = viewplayer->momy;
        const bool      crouching = P_IsCrouching(mo);
        const fixed_t   eyeheight = (crouching ? VIEWHEIGHT / 2 : VIEWHEIGHT);
        fixed_t         bob = (MAXBOB * stillbob / 400) / 2;

        if (momx | momy)
            bob = MAX(MIN((FixedMul(momx, momx) + FixedMul(momy, momy)) >> 2, MAXBOB) * movebob / 200, bob);

        if (viewplayer->bouncemax)
        {
            viewplayer->bounce -= FRACUNIT * 3 / 2;

            if (viewplayer->bounce < viewplayer->bouncemax)
                viewplayer->bounce = -viewplayer->bounce;

            if (!viewplayer->bounce)
                viewplayer->bouncemax = 0;
        }

        // move viewheight
        viewplayer->viewheight += viewplayer->deltaviewheight;

        if (viewplayer->viewheight > eyeheight)
        {
            viewplayer->viewheight = (crouching ? MAX(viewplayer->viewheight - 4 * FRACUNIT, eyeheight) : eyeheight);
            viewplayer->deltaviewheight = 0;
        }

        if (viewplayer->viewheight < eyeheight / 2)
        {
            viewplayer->viewheight = eyeheight / 2;

            if (viewplayer->deltaviewheight < 1)
                viewplayer->deltaviewheight = 1;
        }

        if (viewplayer->deltaviewheight)
        {
            viewplayer->deltaviewheight += FRACUNIT / 4;

            if (!viewplayer->deltaviewheight)
                viewplayer->deltaviewheight = 1;
        }

        viewplayer->viewz += FixedMul(bob, finesine[(FINEANGLES / 20 * maptime) & FINEMASK]);
    }

    if (mo->flags2 & MF2_FEETARECLIPPED)
    {
        sector_t    *sector = mo->subsector->sector;

        if (viewplayer->playerstate == PST_DEAD)
        {
            if (r_liquid_bobsprites && !sector->heightsec)
                viewplayer->viewz += animatedliquiddiff;
        }
        else if (r_liquid_lowerview && !sector->heightsec)
            viewplayer->viewz -= FOOTCLIPSIZE;
    }

    viewplayer->viewz = BETWEEN(mo->floorz + 4 * FRACUNIT, viewplayer->viewz, mo->ceilingz - 4 * FRACUNIT);
}

//
// P_CheckForSteps
//
static bool P_CheckForSteps(const fixed_t width)
{
    const sector_t  *sector1 = R_PointInSubsector(viewx + width * viewcos, viewy + width * viewsin)->sector;
    const sector_t  *sector2 = R_PointInSubsector(viewx + width * 2 * viewcos, viewy + width * 2 * viewsin)->sector;

    if (sector1->terraintype == sector2->terraintype)
    {
        const fixed_t   step = sector1->floorheight;
        const int       delta = step - viewplayer->mo->floorz;

        if (delta == sector2->floorheight - step)
        {
            if (delta >= MINSTEPSIZE && delta <= MAXSTEPSIZE)
            {
                viewplayer->pitch = MIN(viewplayer->pitch + AUTOTILTUNIT, AUTOTILTMAX);
                return true;
            }
            else if (delta >= -MAXSTEPSIZE && delta <= -MINSTEPSIZE)
            {
                viewplayer->pitch = MAX(-AUTOTILTMAX, viewplayer->pitch - AUTOTILTUNIT);
                return true;
            }
        }
    }

    return false;
}

//
// P_MovePlayer
//
void P_MovePlayer(void)
{
    mobj_t          *mo = viewplayer->mo;
    const ticcmd_t  *cmd = &viewplayer->cmd;
    const bool      crouching = P_IsCrouching(mo);
    const int       forward = (crouching ? cmd->forwardmove / 2 : cmd->forwardmove);
    const int       side = (crouching ? cmd->sidemove / 2 : cmd->sidemove);

    mo->angle += ((cmd->angleturn * turbo / 100) << FRACBITS);

    // killough 10/98:
    // We must apply thrust to the player and bobbing separately, to avoid
    // anomalies. The thrust applied to bobbing is always the same strength on
    // ice, because the player still "works just as hard" to move, while the
    // thrust applied to the movement varies with 'movefactor'.
    if ((forward | side) && (mo->z <= mo->floorz || (mo->flags2 & MF2_ONMOBJ)))
    {
        int         friction;
        const int   movefactor = P_GetMoveFactor(mo, &friction);
        angle_t     angle = mo->angle;

        // killough 11/98:
        // On sludge, make bobbing depend on efficiency.
        // On ice, make it depend on effort.
        const int   bobfactor = (friction < ORIG_FRICTION ? movefactor : ORIG_FRICTION_FACTOR);

        if (forward)
        {
            P_Bob(angle, forward * bobfactor);
            P_Thrust(angle, forward * movefactor);
        }

        if (side)
        {
            P_Bob((angle -= ANG90), side * bobfactor);
            P_Thrust(angle, side * movefactor);
        }

        if (mo->state == &states[S_PLAY])
            P_SetMobjState(mo, S_PLAY_RUN1);
    }

    if (autotilt && !freelook && !(viewplayer->cheats & (CF_FREEZE | CF_NOCLIP)))
    {
        if (!P_CheckForSteps(STEP1DISTANCE) && !P_CheckForSteps(STEP2DISTANCE))
        {
            if (viewplayer->pitch > 0)
            {
                if ((viewplayer->pitch -= AUTOTILTUNIT) < AUTOTILTUNIT)
                    viewplayer->pitch = 0;
            }
            else if ((viewplayer->pitch += AUTOTILTUNIT) > -AUTOTILTUNIT)
                viewplayer->pitch = 0;
        }
    }
    else if (canfreelook)
    {
        if (cmd->pitch)
            viewplayer->pitch = BETWEEN(-PITCHMAX * MLOOKUNIT, viewplayer->pitch + cmd->pitch,
                PITCHMAX * MLOOKUNIT);

        if (viewplayer->pitch && !usefreelook)
        {
            if (viewplayer->pitch > 0)
            {
                if ((viewplayer->pitch -= 16 * MLOOKUNIT) < 16 * MLOOKUNIT)
                    viewplayer->pitch = 0;
            }
            else if ((viewplayer->pitch += 16 * MLOOKUNIT) > -16 * MLOOKUNIT)
                viewplayer->pitch = 0;
        }
    }
}

//
// P_ReduceDamageCount
//
static void P_ReduceDamageCount(void)
{
    if (viewplayer->damagecount)
    {
        viewplayer->damagecount--;

        if (r_shake_damage)
            I_UpdateBlitFunc(viewplayer->damagecount && !(viewplayer->cheats & CF_GODMODE)
                && !viewplayer->powers[pw_invulnerability]);
    }
    else
        healthcvar = false;
}

//
// P_DeathThink
// Fall on your face when dying.
// Decrease POV height to floor height.
//
static void P_DeathThink(void)
{
    static bool     facingkiller;
    static int      deathcount;
    mobj_t          *mo = viewplayer->mo;
    const mobj_t    *attacker = viewplayer->attacker;

    weaponrumbletics = 1;
    idlechainsawrumblestrength = 0;

    if (viewplayer->cheats & CF_FREEZE)
    {
        viewplayer->cheats &= ~CF_FREEZE;
        C_Input("freeze off");
    }

    infight = (infighting && !solonet && !(viewplayer->cheats & CF_NOTARGET));

    P_MovePlayerSprites();

    // fall to the ground
    if (mo->z <= mo->floorz || (mo->flags2 & MF2_ONMOBJ))
    {
        if (canfreelook)
        {
            static int  inc;

            if (deadpitch == -1)
            {
                const double    viewheightrange = ((double)viewplayer->viewheight - DEADVIEWHEIGHT) / FRACUNIT;

                inc = MAX(1, ABS(DEADPITCH - viewplayer->pitch));

                if (viewheightrange)
                    inc = (int)(inc / viewheightrange + 0.5);

                if (inc)
                    deadpitch = DEADPITCH / inc * inc;
            }

            if (viewplayer->pitch > deadpitch)
                viewplayer->pitch -= inc;
            else if (viewplayer->pitch < deadpitch)
                viewplayer->pitch += inc;

            if (ABS(viewplayer->pitch - deadpitch) < inc)
                viewplayer->pitch = deadpitch;
        }

        if (viewplayer->viewheight > DEADVIEWHEIGHT)
            viewplayer->viewheight -= FRACUNIT;

        if (viewplayer->viewheight < DEADVIEWHEIGHT)
            viewplayer->viewheight = DEADVIEWHEIGHT;
    }

    viewplayer->deltaviewheight = 0;
    P_CalcHeight();

    if (attacker && attacker != mo && !facingkiller)
    {
        const angle_t   angle = R_PointToAngle2(mo->x, mo->y, attacker->x, attacker->y);
        const angle_t   delta = angle - mo->angle;

        if (delta < ANG5 || delta > (angle_t)(-ANG5))
        {
            // Looking at killer, so fade damage flash down.
            mo->angle = angle;
            P_ReduceDamageCount();
            facingkiller = true;
        }
        else
        {
            mo->angle += (delta < ANG180 ? ANG5 : -ANG5);

            if (r_shake_damage)
                I_UpdateBlitFunc(viewplayer->damagecount && !(viewplayer->cheats & CF_GODMODE)
                    && !viewplayer->powers[pw_invulnerability]);
        }
    }
    else
        P_ReduceDamageCount();

    if (viewplayer->bonuscount)
        viewplayer->bonuscount--;

    if (consoleactive)
        return;

    if ((viewplayer->cmd.buttons & BT_USE) || gamekeydown[KEY_SPACE] || gamekeydown[KEY_ENTER]
        || ((viewplayer->cmd.buttons & BT_ATTACK) && !viewplayer->damagecount && deathcount > TICRATE * 2
            && (!automapactive || am_followmode || !am_mousepanning || !m_pointer || mousefire != MOUSEFIRE_DEFAULT)))
    {
        deathcount = 0;
        damagerumbletics = 1;
        viewplayer->playerstate = PST_REBORN;
        facingkiller = false;
        gamekeydown[KEY_SPACE] = false;
        gamekeydown[KEY_ENTER] = false;

        S_StopSounds();
    }
    else
        deathcount++;
}

//
// P_ResurrectPlayer
//
void P_ResurrectPlayer(const int health)
{
    mobj_t  *mo = viewplayer->mo;
    mobj_t  *thing;

    // remove player's corpse
    P_RemoveMobj(mo);

    // spawn a teleport fog
    thing = P_SpawnMobj(viewx + 20 * viewcos, viewy + 20 * viewsin, ONFLOORZ, MT_TFOG);
    thing->angle = viewangle;
    S_StartSound(thing, sfx_telept);

    // telefrag anything in this spot
    P_TeleportMove(thing, thing->x, thing->y, thing->z, true);

    // respawn the player
    thing = P_SpawnMobj(viewx, viewy, ONFLOORZ, MT_PLAYER);
    thing->angle = viewangle;
    thing->player = viewplayer;
    thing->health = health;
    thing->reactiontime = 18;
    viewplayer->mo = thing;
    viewplayer->playerstate = PST_LIVE;
    viewplayer->viewheight = VIEWHEIGHT;
    P_AnimateHealth(viewplayer->negativehealth);
    viewplayer->health = health;

    I_UpdateControllerLEDByHealth(viewplayer->health);

    viewplayer->negativehealth = health;
    viewplayer->pitch = 0;
    viewplayer->oldpitch = 0;
    viewplayer->recoil = 0;
    viewplayer->oldrecoil = 0;
    infight = false;

    P_SetupPlayerSprites();
    P_MapEnd();

    viewplayer->deaths--;
    stat_deaths--;
    M_SaveCVARs();

    C_HideConsole();
}

static bool P_OwnsPickupItem(const int item)
{
    if (item >= PI_BLUEKEY && item <= PI_REDSKULL)
        return (viewplayer->cards[it_bluecard + item - PI_BLUEKEY] > 0);

    switch (item)
    {
        case PI_BACKPACK:
            return viewplayer->backpack;

        case PI_GREENARMOR:
            return (viewplayer->armortype == green_armor_class);

        case PI_BLUEARMOR:
            return (viewplayer->armortype == blue_armor_class);

        case PI_AREAMAP:
            return (viewplayer->powers[pw_allmap] != 0);

        case PI_LITEAMP:
            return (viewplayer->powers[pw_infrared] != 0);

        case PI_BERSERK:
            return (viewplayer->powers[pw_strength] != 0);

        case PI_BLURSPHERE:
            return (viewplayer->powers[pw_invisibility] != 0);

        case PI_RADSUIT:
            return (viewplayer->powers[pw_ironfeet] != 0);

        case PI_INVULNSPHERE:
            return (viewplayer->powers[pw_invulnerability] != 0);

        default:
            return false;
    }
}

bool P_WeaponSelectable(const weapontype_t weapon)
{
    const weaponinfo_t  *info;
    bool                allowed;

    if (weapon < 0 || weapon >= numweapons || !viewplayer->weaponowned[weapon])
        return false;

    info = &weaponinfo[weapon];
    allowed = (info->noswitchweapon == wp_nochange || !viewplayer->weaponowned[info->noswitchweapon]);

    if (info->allowswitchweapon != wp_nochange && viewplayer->weaponowned[info->allowswitchweapon])
        allowed = true;

    if (allowed && P_OwnsPickupItem(info->noswitchitem))
        allowed = false;
    if (!allowed && P_OwnsPickupItem(info->allowswitchitem))
        allowed = true;

    return (allowed && (infiniteammo || info->ammotype == am_noammo
        || viewplayer->ammo[info->ammotype] >= info->ammopershot));
}

static bool P_WeaponBefore(const int a, const int b)
{
    const weaponinfo_t  *first = &weaponinfo[a];
    const weaponinfo_t  *second = &weaponinfo[b];

    if (first->slot != second->slot)
        return (first->slot < second->slot);

    if (first->slotpriority != second->slotpriority)
        return (first->slotpriority > second->slotpriority);

    return (a < b);
}

static weapontype_t P_FindWeapon(const int slot, const bool backwards)
{
    const weapontype_t  current = (viewplayer->pendingweapon == wp_nochange ? viewplayer->readyweapon : viewplayer->pendingweapon);
    const bool          within = (slot < 0 || weaponinfo[current].slot == slot);
    weapontype_t        first = wp_nochange;
    weapontype_t        next = wp_nochange;

    for (int i = 0; i < numweapons; i++)
    {
        if ((slot >= 0 && weaponinfo[i].slot != slot) || !P_WeaponSelectable(i))
            continue;

        if (first == wp_nochange || (backwards ? P_WeaponBefore(first, i) : P_WeaponBefore(i, first)))
            first = i;

        if (within && (backwards ? P_WeaponBefore(i, current) : P_WeaponBefore(current, i))
            && (next == wp_nochange || (backwards ? P_WeaponBefore(next, i) : P_WeaponBefore(i, next))))
            next = i;
    }

    return (next == wp_nochange ? first : next);
}

weapontype_t P_WeaponInSlot(const int slot)
{
    return P_FindWeapon(slot, false);
}

weapontype_t P_CycleWeapon(const bool backwards)
{
    return P_FindWeapon(-1, backwards);
}

void P_ChangeWeapon(weapontype_t newweapon, bool best)
{
    const weapontype_t  readyweapon = viewplayer->readyweapon;

    if (newweapon < 0 || newweapon >= numweapons || (id24dehacked && !P_WeaponSelectable(newweapon)))
        return;

    if (newweapon == wp_fist && best)
    {
        if (readyweapon == wp_fist)
        {
            if (viewplayer->weaponowned[wp_chainsaw])
            {
                newweapon = wp_chainsaw;
                viewplayer->fistorchainsaw = wp_chainsaw;
            }
            else
                newweapon = wp_nochange;
        }
        else if (readyweapon == wp_chainsaw)
        {
            if (viewplayer->powers[pw_strength])
                viewplayer->fistorchainsaw = wp_fist;
            else
                newweapon = wp_nochange;
        }
        else
            newweapon = viewplayer->fistorchainsaw;
    }
    else
    {
        // Don't switch to a weapon without any or enough ammo.
        const ammotype_t    ammotype = weaponinfo[newweapon].ammotype;

        if (ammotype != am_noammo && viewplayer->ammo[ammotype] < weaponinfo[newweapon].ammopershot && !infiniteammo)
            newweapon = wp_nochange;

        // Select the preferred shotgun.
        else if (newweapon == wp_shotgun && best)
        {
            if ((!viewplayer->weaponowned[wp_shotgun]
                || readyweapon == wp_shotgun
                || (viewplayer->preferredshotgun == wp_supershotgun && readyweapon != wp_supershotgun))
                && viewplayer->weaponowned[wp_supershotgun] && viewplayer->ammo[am_shell] >= 2)
                newweapon = viewplayer->preferredshotgun = wp_supershotgun;
            else if (readyweapon == wp_supershotgun
                || (viewplayer->preferredshotgun == wp_supershotgun && viewplayer->ammo[am_shell] == 1))
                viewplayer->preferredshotgun = wp_shotgun;
        }
    }

    if (newweapon != wp_nochange && newweapon != readyweapon && viewplayer->weaponowned[newweapon])
    {
        const bool  oldberserkeffectactive = ST_BerserkEffectActive();

        viewplayer->pendingweapon = newweapon;

        if (newweapon == wp_fist && viewplayer->powers[pw_strength])
            S_StartSound(NULL, sfx_getpow);

        if (ST_BerserkEffectActive() != oldberserkeffectactive)
            ST_SetBerserkEffectActive(ST_BerserkEffectActive(), false);

        if ((viewplayer->cheats & CF_CHOPPERS) && newweapon != wp_chainsaw)
            G_RemoveChoppers();
    }
}

void P_InitAmmoAnimation(void)
{
    ammodiff = I_Calloc(numammo, sizeof(*ammodiff));
    maxammodiff = I_Calloc(numammo, sizeof(*maxammodiff));
    ammodiffspeed = I_Calloc(numammo, sizeof(*ammodiffspeed));
    maxammodiffspeed = I_Calloc(numammo, sizeof(*maxammodiffspeed));
}

void P_AnimateAllStatsFromStart(void)
{
    const ammotype_t    ammotype = weaponinfo[viewplayer->readyweapon].ammotype;

    healthdiffspeed = MIN(ABS(-viewplayer->health) / 20 + 1, 20);
    healthdiff = -viewplayer->health - healthdiffspeed;

    armordiffspeed = MIN(ABS(-viewplayer->armor) / 20 + 1, 20);
    armordiff = -viewplayer->armor - armordiffspeed;

    if (ammotype != am_noammo)
    {
        ammodiffspeed[ammotype] = MIN(viewplayer->ammo[ammotype] / 20 + 1, 20);
        ammodiff[ammotype] = -viewplayer->ammo[ammotype];
    }
}

void P_AnimateHealth(const int diff)
{
    if (animatednumbers)
    {
        healthdiff = BETWEEN(-maxhealth, diff, maxhealth);
        healthdiffspeed = MIN(ABS(healthdiff) / 20 + 1, 20);
    }
}

void P_AnimateArmor(const int diff)
{
    if (animatednumbers)
    {
        armordiff = diff;
        armordiffspeed = MIN(ABS(diff) / 20 + 1, 20);
    }
}

void P_AnimateAmmo(const int diff, const ammotype_t type)
{
    if (animatednumbers)
    {
        ammodiff[type] = diff;
        ammodiffspeed[type] = MIN(ABS(diff) / 20 + 1, 20);
    }
}

void P_AnimateMaxAmmo(const int diff, const ammotype_t type)
{
    if (animatednumbers)
    {
        maxammodiff[type] = diff;
        maxammodiffspeed[type] = MIN(ABS(diff) / 20 + 1, 20);
    }
}

static void P_TryJump(mobj_t *mo, const bool movementlocked)
{
    if (!nojump && !movementlocked && !P_IsCrouching(mo) && !viewplayer->jumptics
        && (mo->z <= mo->floorz || (mo->flags2 & MF2_ONMOBJ)))
    {
        mo->momz = JUMPHEIGHT;
        viewplayer->jumptics = JUMPCOOLDOWN;
    }
}

//
// P_PlayerThink
//
void P_PlayerThink(void)
{
    ticcmd_t    *cmd;
    mobj_t      *mo = viewplayer->mo;
    bool        movementlocked;
    static int  motionblur;

    if (viewplayer->bonuscount)
        viewplayer->bonuscount--;

    if (menuactive)
    {
        if (viewplayer->damagecount)
            viewplayer->damagecount = MAX(0, viewplayer->damagecount - 5);

        if (menuspin && !(helpscreen && !palettescreen) && (!consoleheight || consoleoverlaymenu)
            && ((messagetoprint && !consoleactive) || !messagetoprint))
            mo->angle += ANG1 / (menuspinspeed = MIN(menuspinspeed + 1, 512)) * 8 * menuspindirection;

        return;
    }

    if (animatednumbers)
    {
        if (healthdiff < 0)
            healthdiff = MIN(healthdiff + healthdiffspeed, 0);
        else if (healthdiff > 0)
            healthdiff = MAX(0, healthdiff - healthdiffspeed);

        if (healthdiff)
            healthhighlight = I_GetTimeMS() + TICRATE;

        if (armordiff < 0)
            armordiff = MIN(armordiff + armordiffspeed, 0);
        else if (armordiff > 0)
            armordiff = MAX(0, armordiff - armordiffspeed);

        if (armordiff)
            armorhighlight = I_GetTimeMS() + TICRATE;

        for (ammotype_t i = 0; i < numammo; i++)
        {
            if (ammodiff[i] < 0)
                ammodiff[i] = MIN(ammodiff[i] + ammodiffspeed[i], 0);
            else if (ammodiff[i] > 0)
                ammodiff[i] = MAX(0, ammodiff[i] - ammodiffspeed[i]);

            if (maxammodiff[i] < 0)
                maxammodiff[i] = MIN(maxammodiff[i] + maxammodiffspeed[i], 0);
            else if (maxammodiff[i] > 0)
                maxammodiff[i] = MAX(0, maxammodiff[i] - maxammodiffspeed[i]);
        }
    }

    if (consoleactive)
    {
        if (viewplayer->damagecount)
        {
            if (!healthcvar)
                viewplayer->damagecount = MAX(0, viewplayer->damagecount - 5);

            P_ReduceDamageCount();
        }

        return;
    }

    P_ReduceDamageCount();

    // [AM] Assume we can interpolate at the beginning of the tic.
    mo->interpolate = 1;

    P_MobjInterpolation(mo);
    viewplayer->oldviewz = viewplayer->viewz;
    viewplayer->oldpitch = viewplayer->pitch;
    viewplayer->oldrecoil = viewplayer->recoil;

    if (viewplayer->cheats & CF_NOCLIP)
        mo->flags |= MF_NOCLIP;
    else
        mo->flags &= ~MF_NOCLIP;

    cmd = &viewplayer->cmd;

    // chainsaw run forward
    if (mo->flags & MF_JUSTATTACKED)
    {
        cmd->angleturn = 0;
        cmd->forwardmove = 0xC800 / 512;
        cmd->sidemove = 0;
        mo->flags &= ~MF_JUSTATTACKED;
    }

    if (vid_motionblur)
    {
        motionblur = 0;

        if (!automapactive)
        {
            if (viewplayer->damagecount)
                motionblur = MAX(motionblur, 100);
            else
            {
                if (cmd->angleturn)
                    motionblur = MIN(ABS(cmd->angleturn) * 100 / 960, 150);

                if (canfreelook && usefreelook && cmd->pitch)
                    motionblur = MAX(motionblur, MIN(ABS(cmd->pitch) * 100 / 96, 150));
            }
        }

        I_SetMotionBlur(motionblur * vid_motionblur / 100);
    }
    else if (motionblur)
    {
        motionblur = 0;
        I_SetMotionBlur(0);
    }

    if (viewplayer->recoil)
        viewplayer->recoil -= SIGN(viewplayer->recoil);

    if (viewplayer->playerstate == PST_DEAD)
    {
        P_DeathThink();
        return;
    }

    if (viewplayer->jumptics)
        viewplayer->jumptics--;

    if (!(viewplayer->cheats & CF_FREEZE))
        P_UpdateCrouch(mo, (cmd->buttons & BT_CROUCH));

    // Move around.
    // Reaction time is used to prevent movement for a bit after a teleport.
    if ((movementlocked = !!mo->reactiontime))
        mo->reactiontime--;
    else
        P_MovePlayer();

    P_CalcHeight();

    if (viewplayer->cheats & CF_FREEZE)
        return;

    // cycle psprites
    P_MovePlayerSprites();

    // [BH] regenerate health by 1% every second up to 100%
    if (regenhealth && mo->health < initial_health && !(maptime % TICRATE) && !viewplayer->damagecount)
    {
        P_GiveHealth(1, MAXHEALTH, true);
        S_StartSound(viewplayer->mo, sfx_itemup);
    }

    // [BH] Check all sectors player is touching are special
    for (const struct msecnode_s *seclist = mo->touching_sectorlist; seclist; seclist = seclist->m_tnext)
    {
        sector_t    *sector = seclist->m_sector;

        if (sector->special && mo->z == sector->floorheight)
        {
            P_PlayerInSpecialSector(sector);
            break;
        }
    }

    if (cmd->buttons & BT_SPECIAL)
        // A special event has no other buttons.
        cmd->buttons = 0;

    if (cmd->buttons & BT_JUMP)
    {
        if (!viewplayer->jumpheld)
            P_TryJump(mo, movementlocked);

        viewplayer->jumpheld = true;
    }
    else
        viewplayer->jumpheld = false;

    if ((cmd->buttons & BT_CHANGE) && (!automapactive || am_followmode))
    {
        const int           request = ((cmd->buttons & BT_WEAPONSLOT) ? cmd->weapon : (cmd->buttons & BT_WEAPONMASK) >> BT_WEAPONSHIFT);
        const bool          best = !(cmd->buttons & BT_NOBEST);
        const bool          slotkey = (id24dehacked && best && !(cmd->buttons & BT_WEAPONSLOT));
        const weapontype_t  newweapon = (slotkey ? P_WeaponInSlot(request < NUMWEAPONKEYS ? request + 1 : request - 1) : request);

        P_ChangeWeapon(newweapon, best && !slotkey);

        if (newweapon != wp_nochange && (cmd->buttons & BT_QUICKSWITCH) && viewplayer->pendingweapon == newweapon)
            P_QuickSwitchWeapon();
    }

    // check for use
    if (autouse && !(viewplayer->cheats & CF_NOCLIP))
    {
        autousing = true;
        P_UseLines();
        autousing = false;
    }

    if (cmd->buttons & BT_USE)
    {
        if (!viewplayer->usedown)
        {
            P_UseLines();
            viewplayer->usedown = true;
        }
    }
    else
        viewplayer->usedown = false;

    // Counters, time dependent power ups.
    if (viewplayer->powers[pw_invulnerability] > 0)
        viewplayer->powers[pw_invulnerability]--;

    if (viewplayer->powers[pw_invisibility] > 0)
        if (!--viewplayer->powers[pw_invisibility])
            viewplayer->mo->flags &= ~MF_FUZZ;

    if (viewplayer->powers[pw_infrared] > 0)
        viewplayer->powers[pw_infrared]--;

    if (viewplayer->powers[pw_ironfeet] > 0)
        viewplayer->powers[pw_ironfeet]--;

    // Handling colormaps.
    if (viewplayer->powers[pw_invulnerability] > STARTFLASHING
        || (viewplayer->powers[pw_invulnerability] & FLASHONTIC))
        viewplayer->fixedcolormap = (r_invulnerabilityeffect == r_invulnerabilityeffect_grayscale ?
            GRAYCOLORMAP : INVERSECOLORMAP);
    else
        viewplayer->fixedcolormap = (viewplayer->powers[pw_infrared] > STARTFLASHING
            || (viewplayer->powers[pw_infrared] & FLASHONTIC));
}
