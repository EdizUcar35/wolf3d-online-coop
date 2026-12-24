// lw_coop.cpp - co-op balance rules (chosen by the host / the launcher).
//
// With more players the game gets easier: more guns on the enemies, more
// people to share the work. These rules scale the game with the number of
// players. A profile sets four numbers, each "per extra player":
//
//               enemy HP   boss HP   dropped ammo   extra enemies
//   classic       +0 %      +75 %       +0 %          +100 %   (SplitWolf)
//   light        +25 %     +100 %      +25 %          +115 %
//   balanced     +50 %     +150 %      +50 %          +130 %
//   hard        +100 %     +200 %     +100 %          +150 %
//
// "Extra enemies" are copies placed next to each standing enemy (SplitWolf
// already adds one copy per extra player; 130 % = one copy plus a 30 %
// chance of a second). Which enemy gets the extra copy is decided by a hash
// of the map position, so every machine and every replay of a level agree.
//
// Two switches go with it:
//   weapons stay   machine guns, chain guns (and Weltuntergang's rifle)
//                  stay on the floor; every player can take each one once
//   team exit      the exit switch only works when every living player is
//                  near it
//
// Options: --coop classic|light|balanced|hard, --weaponstay 0|1,
// --teamexit 0|1. Defaults: balanced, both switches on (classic: off).
// Netplay: the host's rules are sent to the other player.

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "wl_def.h"

int coopBossHpPct = 175;            // used by LWMP_BOSSHPFACTOR
int coopEnemyHpPct = 100;
int coopDropPct = 100;
int coopCopiesPct = 100;

namespace Coop
{
    struct Profile { const char *name; int hp, boss, drop, copies; };
    static const Profile profiles[NUM_PROFILES] =
    {
        { "classic",    0,  75,   0, 100 },
        { "light",     25, 100,  25, 115 },
        { "balanced",  50, 150,  50, 130 },
        { "hard",     100, 200, 100, 150 },
    };

    static int profile = P_BALANCED;
    static int weaponStay = -1;     // -1: profile default
    static int teamExit = -1;

    const char *ProfileName (int p)
    {
        return p >= 0 && p < NUM_PROFILES ? profiles[p].name : "?";
    }

    bool ParseArg (int argc, char **argv, int &i, bool &hasError)
    {
        if (!strcmp (argv[i], "--coop"))
        {
            if (++i >= argc)
            {
                hasError = true;
                return true;
            }
            for (int p = 0; p < NUM_PROFILES; p++)
                if (!strcmp (argv[i], profiles[p].name))
                {
                    profile = p;
                    return true;
                }
            hasError = true;
            return true;
        }
        if (!strcmp (argv[i], "--weaponstay") || !strcmp (argv[i], "--teamexit"))
        {
            const bool ws = argv[i][2] == 'w';
            if (++i >= argc)
            {
                hasError = true;
                return true;
            }
            (ws ? weaponStay : teamExit) = atoi (argv[i]) ? 1 : 0;
            return true;
        }
        return false;
    }

    bool WeaponStay (void)
    {
        if (LWMP_NUM_PLAYERS < 2)
            return false;
        return weaponStay >= 0 ? weaponStay != 0 : profile != P_CLASSIC;
    }

    bool TeamExit (void)
    {
        if (LWMP_NUM_PLAYERS < 2)
            return false;
        return teamExit >= 0 ? teamExit != 0 : profile != P_CLASSIC;
    }

    // netplay: the host's rules in three bytes
    void Get (uint8_t out[3])
    {
        out[0] = (uint8_t) profile;
        out[1] = (uint8_t) (WeaponStay () ? 1 : 0);
        out[2] = (uint8_t) (TeamExit () ? 1 : 0);
    }

    void Set (const uint8_t in[3])
    {
        profile = in[0] < NUM_PROFILES ? in[0] : P_BALANCED;
        weaponStay = in[1] ? 1 : 0;
        teamExit = in[2] ? 1 : 0;
        Update ();
    }

    // the numbers for this profile and number of players (at level start)
    void Update (void)
    {
        const int extra = LWMP_NUM_PLAYERS - 1;
        const Profile &p = profiles[profile];
        coopEnemyHpPct = 100 + p.hp * extra;
        coopBossHpPct = 100 + p.boss * extra;
        coopDropPct = 100 + p.drop * extra;
        coopCopiesPct = p.copies * extra;
    }

    const char *Describe (void)
    {
        static char s[160];
        Update ();
        snprintf (s, sizeof (s), "%s: enemy HP %d%%, boss HP %d%%, dropped ammo "
            "%d%%, extra enemies %d%%, weapons stay %s, team exit %s",
            profiles[profile].name, coopEnemyHpPct, coopBossHpPct,
            coopDropPct, coopCopiesPct, WeaponStay () ? "on" : "off",
            TeamExit () ? "on" : "off");
        return s;
    }

    // copies to add next to a standing enemy at this map spot
    int CopiesAt (int tilex, int tiley)
    {
        int n = coopCopiesPct / 100;
        const int frac = coopCopiesPct % 100;
        if (frac)
        {
            uint32_t h = 2166136261u;
            const int v[4] = { gamestate.episode, gamestate.mapon, tilex, tiley };
            for (int k = 0; k < 4; k++)
            {
                h ^= (uint32_t) v[k];
                h *= 16777619u;
                h ^= h >> 13;
            }
            if ((int) (h % 100) < frac)
                n++;
        }
        return n;
    }

    int DroppedAmmo (int ammo)
    {
        return (ammo * coopDropPct + 50) / 100;
    }

    //------------------------------------------------------------------
    // team exit

    // Every living player within this many tiles of the exit switch.
    enum { EXIT_RANGE = 5 };

    bool ExitAllowed (int switchx, int switchy)
    {
        if (!TeamExit ())
            return true;
        const int me = LWMP_GetInstance ();
        int missing = -1;
        int c;
        for (LWMP_REPEAT(c))
        {
            if (LWMP_GetInstance () == me || gamestate.health_mp <= 0)
                continue;
            const int dx = player_mp->tilex - switchx;
            const int dy = player_mp->tiley - switchy;
            if (dx < -EXIT_RANGE || dx > EXIT_RANGE ||
                dy < -EXIT_RANGE || dy > EXIT_RANGE)
            {
                if (missing < 0)
                    missing = LWMP_GetInstance ();
            }
        }
        LWMP_SetInstance (me);
        if (missing < 0)
            return true;

        char text[64];
        snprintf (text, sizeof (text), "WAIT FOR P%d AT THE EXIT", missing + 1);
        LW_OverlayNotice (me, text);
        snprintf (text, sizeof (text), "P%d IS WAITING AT THE EXIT", me + 1);
        for (int i = 0; i < LWMP_NUM_PLAYERS; i++)
            if (i != me)
                LW_OverlayNotice (i, text);
        return false;
    }
}

#ifdef NET_TEST
//------------------------------------------------------------------
// tests: NETT_EXITTEST=frame puts player 1 at the exit switch and presses
// "use" with player 2 far away (must be refused), then brings player 2
// next to the switch and presses again (level must end). Both PCs run it
// at the same frame, so the games stay in sync.

void Cmd_Use (void);

namespace Coop
{
    static void Place (int who, int tx, int ty, int angle)
    {
        int c;
        for (LWMP_REPEAT(c))
        {
            if (LWMP_GetInstance () != who)
                continue;
            player_mp->tilex = tx;
            player_mp->tiley = ty;
            player_mp->x = ((int32_t) tx << TILESHIFT) + TILEGLOBAL / 2;
            player_mp->y = ((int32_t) ty << TILESHIFT) + TILEGLOBAL / 2;
            player_mp->angle = angle;
        }
    }

    void ExitTest (void)
    {
        // an exit switch with floor to its west or east
        int sx = -1, sy = -1, px = 0, angle = 0;
        for (int y = 1; y < MAPSIZE - 1 && sx < 0; y++)
            for (int x = 1; x < MAPSIZE - 1 && sx < 0; x++)
                if (tilemap[x][y] == ELEVATORTILE)
                {
                    if (!tilemap[x - 1][y]) { sx = x; sy = y; px = x - 1; angle = 0; }
                    else if (!tilemap[x + 1][y]) { sx = x; sy = y; px = x + 1; angle = 180; }
                }
        if (sx < 0)
        {
            fprintf (stderr, "exit test: no exit switch\n");
            return;
        }
        int c;
        Place (0, px, sy, angle);
        for (LWMP_REPEAT(c))
            if (LWMP_GetInstance () == 0)
            {
                memset (buttonheld_mp, 0, sizeof (buttonheld_mp));
                Cmd_Use ();
            }
        fprintf (stderr, "exit test: switch %d,%d, mate far: playstate %d\n",
            sx, sy, (int) playstate);
        if (getenv ("NETT_EXITFAR"))
            return;
        Place (1, px, sy, angle);
        for (LWMP_REPEAT(c))
            if (LWMP_GetInstance () == 0)
            {
                memset (buttonheld_mp, 0, sizeof (buttonheld_mp));
                Cmd_Use ();
            }
        fprintf (stderr, "exit test: mate near: playstate %d\n", (int) playstate);
    }
}
#endif
#ifdef NET_TEST
void CoopExitTest (void) { Coop::ExitTest (); }

// NETT_WEAPONTEST: a staying chain gun; player 1 takes it, cannot take it
// again, dies (loses it) and takes it again; player 2 takes it too.
void CoopWeaponTest (void)
{
    int c;
    statobj_t *gun = NULL;
    for (LWMP_REPEAT(c))
        if (LWMP_GetInstance () == 0)
        {
            PlaceItemType (bo_chaingun, player_mp->tilex, player_mp->tiley);
            for (statobj_t *s = &statobjlist[0]; s != laststatobj; s++)
                if (s->shapenum != -1 && s->itemnumber == bo_chaingun &&
                    s->tilex == player_mp->tilex && s->tiley == player_mp->tiley)
                    gun = s;
        }
    if (!gun)
    {
        fprintf (stderr, "weapon test: no gun\n");
        return;
    }
    int steps[5];
    for (LWMP_REPEAT(c))
        if (LWMP_GetInstance () == 0)
        {
            GetBonus (gun);
            steps[0] = gamestate.bestweapon_mp == wp_chaingun;
            const int ammo = gamestate.ammo_mp;
            GetBonus (gun);
            steps[1] = gamestate.ammo_mp == ammo;       // not taken twice
            gamestate.bestweapon_mp = gamestate.weapon_mp =
                gamestate.chosenweapon_mp = wp_pistol;  // "died"
            GetBonus (gun);
            steps[2] = gamestate.bestweapon_mp == wp_chaingun;
        }
    for (LWMP_REPEAT(c))
        if (LWMP_GetInstance () == 1)
        {
            GetBonus (gun);
            steps[3] = gamestate.bestweapon_mp == wp_chaingun;
        }
    steps[4] = gun->shapenum != -1;                     // still on the floor
    fprintf (stderr, "weapon test: take %d, not twice %d, again after death %d, "
        "player 2 %d, stays %d\n", steps[0], steps[1], steps[2], steps[3], steps[4]);
}
#endif
