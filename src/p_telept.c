/*
==============================================================================

                                 DOOM Retro
           The classic, refined DOOM source port. For Windows PC.

==============================================================================

    Copyright © 1993-2026 by id Software LLC, a ZeniMax Media company.
    Copyright © 2013-2026 by Brad Harding <mailto:brad@doomretro.com>.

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

#include "i_timer.h"
#include "p_local.h"
#include "p_tick.h"
#include "s_sound.h"
#include "z_zone.h"

//
// TELEPORTATION
//

static struct
{
    mobj_t  *teleport;
    bool    checked;
} *teleports;

static void P_InitTeleportFromSector(void)
{
    if (!teleports)
        teleports = Z_Calloc(numsectors, sizeof(*teleports), PU_LEVEL, (void **)&teleports);
}

void P_ResetTeleportFromSector(int i)
{
    if (!teleports)
        P_InitTeleportFromSector();

    teleports[i].checked = false;
}

void P_ResetTeleportList(void)
{
    teleports = NULL;
}

static mobj_t *P_TeleportFromSector(int i)
{
    if (!teleports)
        P_InitTeleportFromSector();

    if (teleports[i].checked)
        return teleports[i].teleport;

    teleports[i].teleport = NULL;

    for (thinker_t *th = thinkers[th_mobj].cnext; th != &thinkers[th_mobj]; th = th->cnext)
    {
        mobj_t  *m;

        if (th->function == &P_MobjThinker
            && (m = (mobj_t *)th)->type == MT_TELEPORTMAN
            && m->subsector->sector->id == i)
        {
            teleports[i].teleport = m;
            break;
        }
    }

    teleports[i].checked = true;
    return teleports[i].teleport;
}

bool EV_Teleport(const line_t *line, const int side, mobj_t *thing)
{
    // Don't teleport missiles.
    // Don't teleport if hit back of line, so you can get out of teleporter.
    if (side || (thing->flags & MF_MISSILE))
        return false;

    // [BH] Don't teleport corpses or the items they drop once kill CCMD used
    if (thing->flags2 & MF2_MASSACRE)
        return false;

    // killough 01/31/98: improve performance by using
    // P_FindSectorFromLineTag() instead of simple linear search.
    for (int i = -1; (i = P_FindSectorFromLineTag(line, i)) >= 0; )
    {
        mobj_t  *m = P_TeleportFromSector(i);

        if (m)
        {
            const fixed_t   oldx = thing->x;
            const fixed_t   oldy = thing->y;
            const fixed_t   oldz = thing->z;
            player_t        *player = thing->player;
            mobj_t          *fog;
            fixed_t         newx = m->x;
            fixed_t         newy = m->y;

            // killough 05/12/98: exclude voodoo dolls:
            if (player && player->mo != thing)
                player = NULL;

            if (!P_TeleportMove(thing, m->x, m->y, m->z, false))    // killough 08/09/98
                return false;

            // spawn teleport fog at source
            fog = P_SpawnMobj(oldx, oldy, oldz, MT_TFOG);
            fog->angle = thing->angle;
            S_StartSound(fog, sfx_telept);

            // spawn teleport fog at destination
            thing->z = thing->floorz;

            if (player)
            {
                const unsigned int  an = m->angle >> ANGLETOFINESHIFT;

                newx += 20 * finecosine[an];
                newy += 20 * finesine[an];
                player->viewz = thing->z + player->viewheight;
            }

            fog = P_SpawnMobj(newx, newy, thing->z, MT_TFOG);
            fog->angle = m->angle;
            S_StartSound(fog, sfx_telept);

            if (player)
            {
                // [BH] teleport can now be drawn on automap
                if (line->backsector)
                    for (int j = 0; j < line->backsector->linecount; j++)
                        line->backsector->lines[j]->flags |= ML_TELEPORTTRIGGERED;

                // don't move for a bit
                thing->reactiontime = 18;

                player->psprites[ps_weapon].sx = 0;
                player->psprites[ps_weapon].sy = WEAPONTOP;

                player->momx = 0;
                player->momy = 0;

                player->recoil = 0;
                player->oldrecoil = 0;

                player->pitch = 0;
                player->oldpitch = 0;

                if (r_teleportzoom)
                {
                    teleportzoomduration = 350;
                    teleportzoom = I_GetTimeMS() + teleportzoomduration;
                    setsizeneeded = true;
                }
            }

            thing->angle = m->angle;

            thing->momx = 0;
            thing->momy = 0;
            thing->momz = 0;

            return true;
        }
    }

    return false;
}

//
// Silent TELEPORTATION, by Lee Killough
// Primarily for rooms-over-rooms etc.
//
bool EV_SilentTeleport(const line_t *line, const int side, mobj_t *thing)
{
    // don't teleport missiles
    // Don't teleport if hit back of line,
    // so you can get out of teleporter.
    if (side || (thing->flags & MF_MISSILE))
        return false;

    for (int i = -1; (i = P_FindSectorFromLineTag(line, i)) >= 0; )
    {
        mobj_t  *m = P_TeleportFromSector(i);

        if (m)
        {
            // Height of thing above ground, in case of mid-air teleports:
            const fixed_t   z = thing->z - thing->floorz;

            // Get the angle between the exit thing and source linedef.
            // Rotate 90 degrees, so that walking perpendicularly across
            // teleporter linedef causes thing to exit in the direction
            // indicated by the exit thing.
            const angle_t   angle = R_PointToAngle2(0, 0, line->dx, line->dy) - m->angle + ANG90;

            // Sine, cosine of angle adjustment
            const fixed_t   s = finesine[angle >> ANGLETOFINESHIFT];
            const fixed_t   c = finecosine[angle >> ANGLETOFINESHIFT];

            // Momentum of thing crossing teleporter linedef
            const fixed_t   momx = thing->momx;
            const fixed_t   momy = thing->momy;

            // Whether this is the player, and if so, a pointer to their player_t
            player_t *player = thing->player;

            // Attempt to teleport, aborting if blocked
            if (!P_TeleportMove(thing, m->x, m->y, m->z, false))    // killough 08/09/98
                return false;

            // Adjust z position to be same height above ground as before
            thing->z = z + thing->floorz;

            // Rotate thing's momentum to come out of exit just like it entered
            thing->momx = FixedMul(momx, c) - FixedMul(momy, s);
            thing->momy = FixedMul(momy, c) + FixedMul(momx, s);

            // Adjust player's view, in case there has been a height change
            // Voodoo dolls are excluded by making sure player->mo == thing.
            if (player)
            {
                if (player->mo == thing)
                {
                    // Save the current deltaviewheight, used in stepping
                    const fixed_t   deltaviewheight = player->deltaviewheight;

                    // Clear deltaviewheight, since we don't want any changes
                    player->deltaviewheight = 0;

                    // Set player's view according to the newly set parameters
                    P_CalcHeight();

                    // Reset the delta to have the same dynamics as before
                    player->deltaviewheight = deltaviewheight;

                    thing->angle += angle;
                }
                else
                    thing->angle = angle;
            }
            else
                thing->angle += angle;

            return true;
        }
    }

    return false;
}

//
// Silent linedef-based TELEPORTATION, by Lee Killough
// Primarily for rooms-over-rooms etc.
// This is the complete player-preserving kind of teleporter.
// It has advantages over the teleporter with thing exits.
//

// maximum fixed_t units to move object to avoid hiccups
#define FUDGEFACTOR 10

bool EV_SilentLineTeleport(const line_t *line, int side, mobj_t *thing, const bool reverse)
{
    if (side || (thing->flags & MF_MISSILE))
        return false;

    for (int i = -1; (i = P_FindLineFromLineTag(line, i)) >= 0; )
    {
        const line_t    *l = lines + i;

        if (l != line && l->backsector)
        {
            // Get the thing's position along the source linedef
            fixed_t         pos = (ABS(line->dx) > ABS(line->dy) ? FixedDiv(thing->x - line->v1->x, line->dx) :
                                FixedDiv(thing->y - line->v1->y, line->dy));
            const fixed_t   sourcepos = pos;

            // Get the angle between the two linedefs, for rotating
            // orientation and momentum. Rotate 180 degrees, and flip
            // the position across the exit linedef, if reversed.
            const angle_t   angle = (reverse ? (pos = FRACUNIT - pos), 0 : ANG180) + R_PointToAngle2(0, 0, l->dx,
                                l->dy) - R_PointToAngle2(0, 0, line->dx, line->dy);

            // Interpolate position across the exit linedef
            fixed_t         x = l->v2->x - FixedMul(pos, l->dx);
            fixed_t         y = l->v2->y - FixedMul(pos, l->dy);

            // Sine, cosine of angle adjustment
            const fixed_t   s = finesine[angle >> ANGLETOFINESHIFT];
            const fixed_t   c = finecosine[angle >> ANGLETOFINESHIFT];
            const bool      interpolate = (thing->interpolate == 1);
            const fixed_t   dx = (interpolate ? thing->x - thing->oldx : 0);
            const fixed_t   dy = (interpolate ? thing->y - thing->oldy : 0);
            const fixed_t   dz = (interpolate ? thing->z - thing->oldz : 0);

            // Maximum distance thing can be moved away from interpolated
            // exit, to ensure that it is on the correct side of exit linedef
            int             fudge = FUDGEFACTOR;

            // Whether this is the player, and if so, a pointer to their player_t.
            // Voodoo dolls are excluded by making sure thing->player->mo == thing.
            player_t        *player = (thing->player && thing->player->mo == thing ? thing->player : NULL);

            // Whether walking towards first side of exit linedef steps down
            const bool      stepdown = (l->frontsector->floorheight < l->backsector->floorheight);

            // Height of thing above ground
            const fixed_t   z = thing->z - thing->floorz;

            // Side to exit the linedef on positionally.
            //
            // Notes:
            //
            // This flag concerns exit position, not momentum. Due to
            // roundoff error, the thing can land on either the left or
            // the right side of the exit linedef, and steps must be
            // taken to make sure it does not end up on the wrong side.
            //
            // Exit momentum is always towards side 1 in a reversed
            // teleporter, and always towards side 0 otherwise.
            //
            // Exiting positionally on side 1 is always safe, as far
            // as avoiding oscillations and stuck-in-wall problems,
            // but may not be optimum for non-reversed teleporters.
            //
            // Exiting on side 0 can cause oscillations if momentum
            // is towards side 1, as it is with reversed teleporters.
            //
            // Exiting on side 1 slightly improves player viewing
            // when going down a step on a non-reversed teleporter.
            side = (reverse || (player && stepdown));

            // Make sure we are on correct side of exit linedef.
            while (P_PointOnLineSide(x, y, l) != side && --fudge >= 0)
                if (ABS(l->dx) > ABS(l->dy))
                    y -= ((l->dx < 0) != side ? -1 : 1);
                else
                    x += ((l->dy < 0) != side ? -1 : 1);

            if (player)
            {
                const fixed_t   sourcex = line->v1->x + FixedMul(sourcepos, line->dx);
                const fixed_t   sourcey = line->v1->y + FixedMul(sourcepos, line->dy);
                const fixed_t   offsetx = thing->x - sourcex;
                const fixed_t   offsety = thing->y - sourcey;
                const fixed_t   destx = x + FixedMul(offsetx, c) - FixedMul(offsety, s);
                const fixed_t   desty = y + FixedMul(offsety, c) + FixedMul(offsetx, s);
                const fixed_t   destz = z + sides[l->sidenum[stepdown]].sector->floorheight;

                if (P_PointOnLineSide(destx, desty, l) == (int)reverse
                    && P_CheckTeleportPosition(thing, destx, desty, destz))
                {
                    x = destx;
                    y = desty;
                }
            }

            // Attempt to teleport, aborting if blocked
            if (!P_TeleportMove(thing, x, y, z, false)) // killough 08/09/98
                return false;

            // Adjust z position to be same height above ground as before.
            // Ground level at the exit is measured as the higher of the
            // two floor heights at the exit linedef.
            thing->z = z + sides[l->sidenum[stepdown]].sector->floorheight;

            // Momentum of thing crossing teleporter linedef
            x = thing->momx;
            y = thing->momy;

            // Rotate thing's momentum to come out of exit just like it entered
            thing->momx = FixedMul(x, c) - FixedMul(y, s);
            thing->momy = FixedMul(y, c) + FixedMul(x, s);

            // Adjust the player's view, in case there has been a height change
            if (player)
            {
                if (player->mo == thing)
                {
                    // Save the current deltaviewheight, used in stepping
                    const fixed_t   deltaviewheight = player->deltaviewheight;
                    const fixed_t   viewdelta = (interpolate ? player->viewz - player->oldviewz : 0);

                    // Clear deltaviewheight, since we don't want any changes now
                    player->deltaviewheight = 0;

                    // Set player's view according to the newly set parameters
                    P_CalcHeight();

                    // Reset the delta to have the same dynamics as before
                    player->deltaviewheight = deltaviewheight;

                    if (interpolate)
                        player->oldviewz = player->viewz - viewdelta;

                    thing->angle += angle;
                }
                else
                    thing->angle = angle;
            }
            else
                thing->angle += angle;

            if (interpolate)
            {
                thing->oldx = thing->x - (FixedMul(dx, c) - FixedMul(dy, s));
                thing->oldy = thing->y - (FixedMul(dy, c) + FixedMul(dx, s));
                thing->oldz = thing->z - dz;
                thing->oldangle += angle;
                thing->interpolate = 1;
            }

            return true;
        }
    }

    return false;
}
