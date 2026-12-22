// lw_nettest.cpp - netplay groundwork: determinism test harness.
//
// Netplay (lockstep) only works if two machines that are fed the same
// inputs compute exactly the same game. This harness checks that on one
// machine first:
//
//   NETT_MODE=record  NETT_FILE=in.bin  NETT_HASH=a.txt  -> random inputs,
//                                                           saved per frame
//   NETT_MODE=replay  NETT_FILE=in.bin  NETT_HASH=b.txt  -> same inputs back
//
// and a.txt must equal b.txt line for line. Each line is a hash of the game
// state after one frame. Replaying with another resolution or split layout
// shows whether game logic depends on rendering.
//
// Other variables: NETT_TICS (tics per frame, default 2 = 35 Hz),
// NETT_FRAMES (frames to run, default 2000), NETT_SEED (input generator).
//
// Only compiled with -DNET_TEST (Linux test build).

#include "wl_def.h"
#include "lw_netcmd.h"

#ifdef NET_TEST

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern int rndindex;
extern statetype s_grdstand;

namespace NetTest
{
    enum Mode { off, record, replay };

    static Mode mode = off;
    static FILE *inFile = NULL;
    static FILE *hashFile = NULL;
    static int fixedTics = 2;
    static int maxFrames = 2000;
    static int frame = 0;
    static uint32_t monkeySeed = 12345;

    // One player's input for one frame, as it would go over the network.
    struct Cmd
    {
        int8_t  turn;       // controlx per tic
        int8_t  move;       // controly per tic
        uint32_t buttons;   // bit i = buttonstate[i]
    };

    // independent of the game's RNG so that recording does not disturb it
    static uint32_t monkeyRand (void)
    {
        monkeySeed = monkeySeed * 1103515245u + 12345u;
        return (monkeySeed >> 16) & 0x7fff;
    }

    struct Monkey
    {
        int hold;
        Cmd cmd;
    };
    static Monkey monkeys[LWMP_MAX_PLAYERS];

    static Cmd MonkeyCmd (int player)
    {
        Monkey &m = monkeys[player];
        if (m.hold <= 0)
        {
            m.hold = 10 + monkeyRand () % 40;
            memset (&m.cmd, 0, sizeof (m.cmd));
            static const int8_t moves[] = { -BASEMOVE, 0, BASEMOVE, BASEMOVE,
                RUNMOVE };
            m.cmd.move = moves[monkeyRand () % 5];
            m.cmd.turn = (int8_t) ((int) (monkeyRand () % 71) - 35);
            if (monkeyRand () % 3 == 0)
                m.cmd.buttons |= 1u << bt_attack;
            if (monkeyRand () % 4 == 0)
                m.cmd.buttons |= 1u << bt_use;
            if (monkeyRand () % 6 == 0)
                m.cmd.buttons |= 1u << bt_nextweapon;
        }
        m.hold--;
        Cmd c = m.cmd;
        // tap "use" and weapon change instead of holding them
        if (m.hold % 8 != 0)
            c.buttons &= ~((1u << bt_use) | (1u << bt_nextweapon));
        return c;
    }

    void Init (void)
    {
        const char *m = getenv ("NETT_MODE");
        if (!m)
            return;
        if (!strcmp (m, "record"))
            mode = record;
        else if (!strcmp (m, "replay"))
            mode = replay;
        else
            return;

        const char *f = getenv ("NETT_FILE");
        const char *h = getenv ("NETT_HASH");
        if (getenv ("NETT_TICS"))
            fixedTics = atoi (getenv ("NETT_TICS"));
        if (getenv ("NETT_FRAMES"))
            maxFrames = atoi (getenv ("NETT_FRAMES"));
        if (getenv ("NETT_SEED"))
            monkeySeed = (uint32_t) atoi (getenv ("NETT_SEED"));

        lwSpawnSeed = 1;        // no clock-based randomness
        inFile = f ? fopen (f, mode == record ? "wb" : "rb") : NULL;
        hashFile = h ? fopen (h, "w") : NULL;
        if (!inFile)
        {
            fprintf (stderr, "NETT: cannot open NETT_FILE\n");
            exit (2);
        }
        fprintf (stderr, "NETT: %s, %d tics/frame, %d frames\n",
            mode == record ? "record" : "replay", fixedTics, maxFrames);
    }

    bool Active (void)
    {
        return mode != off;
    }

    void FixedTics (void)
    {
        tics = fixedTics;
    }

    // Replaces CalcTics and the device polling in PollControls.
    void PollControls (void)
    {
        int c, i;

        tics = fixedTics;

        for (LWMP_REPEAT(c))
        {
            uint8_t b[NETCMD_BYTES];
            NetCmd cmd;
            if (mode == record)
            {
                Cmd m = MonkeyCmd (LWMP_GetInstance ());
                cmd.turn = (int16_t) (m.turn * tics);
                cmd.move = (int16_t) (m.move * tics);
                cmd.buttons = m.buttons;
                NetCmd_Pack (cmd, b);
                fwrite (b, NETCMD_BYTES, 1, inFile);
            }
            else
            {
                if (fread (b, NETCMD_BYTES, 1, inFile) != 1)
                {
                    fprintf (stderr, "NETT: input file ended at frame %d\n", frame);
                    exit (3);
                }
                cmd = NetCmd_Unpack (b);
            }
            // the pause/menu buttons would leave the play loop
            cmd.buttons &= ~((1u << bt_esc) | (1u << bt_pause));

            memcpy (buttonheld_mp, buttonstate_mp, sizeof (buttonstate_mp));
            NetCmd_Apply (cmd);
        }
    }

    // FNV-1a over everything that decides how the game goes on.
    static uint32_t hashv;
    static void H (const void *p, size_t n)
    {
        const uint8_t *b = (const uint8_t *) p;
        while (n--)
        {
            hashv ^= *b++;
            hashv *= 16777619u;
        }
    }
    template <typename T> static void HV (T v) { H (&v, sizeof (v)); }

    static uint32_t HashGame (void)
    {
        hashv = 2166136261u;
        HV (gamestate.TimeCount);
        HV (gamestate.mapon);
        HV (rndindex);
        HV ((int) playstate);

        int c;
        for (LWMP_REPEAT(c))
        {
            HV (gamestate.health_mp);
            HV (gamestate.ammo_mp);
            HV (gamestate.keys_mp);
            HV ((int) gamestate.weapon_mp);
            HV ((int) gamestate.bestweapon_mp);
            HV (gamestate.lives_mp);
        }

        for (objtype *ob = objlist; ob; ob = ob->next)
        {
            HV ((int) ob->obclass);
            HV (ob->x);
            HV (ob->y);
            HV (ob->tilex);
            HV (ob->tiley);
            HV (ob->angle);
            HV ((int) ob->dir);
            HV (ob->hitpoints);
            HV (ob->flags);
            HV (ob->ticcount);
            HV ((long) ((char *) ob->state - (char *) &s_grdstand));
        }

        for (statobj_t *st = &statobjlist[0]; st != laststatobj; st++)
        {
            HV (st->tilex);
            HV (st->tiley);
            HV (st->shapenum);
            HV (st->flags);
        }

        for (doorobj_t *d = &doorobjlist[0]; d != lastdoorobj; d++)
        {
            HV (doorposition[d - doorobjlist]);
            HV ((int) d->action);
            HV (d->ticcount);
        }

        return hashv;
    }

    static void Dump (FILE *f)
    {
        int c;
        fprintf (f, "time %d rnd %d play %d\n", (int) gamestate.TimeCount,
            rndindex, (int) playstate);
        for (LWMP_REPEAT(c))
            fprintf (f, "p hp %d ammo %d keys %d w %d\n", gamestate.health_mp,
                gamestate.ammo_mp, gamestate.keys_mp, (int) gamestate.weapon_mp);
        for (objtype *ob = objlist; ob; ob = ob->next)
            fprintf (f, "o cls %d x %d y %d t %d,%d a %d d %d hp %d fl %x tc %d st %ld\n",
                (int) ob->obclass, ob->x, ob->y, ob->tilex, ob->tiley, ob->angle,
                (int) ob->dir, ob->hitpoints, ob->flags, ob->ticcount,
                (long) ((char *) ob->state - (char *) &s_grdstand));
        for (statobj_t *st = &statobjlist[0]; st != laststatobj; st++)
            fprintf (f, "s %d,%d %d %x\n", st->tilex, st->tiley, st->shapenum, st->flags);
        for (doorobj_t *d = &doorobjlist[0]; d != lastdoorobj; d++)
            fprintf (f, "d %d %d %d\n", doorposition[d - doorobjlist], (int) d->action, d->ticcount);
    }

    // Called once at the end of every frame of the play loop.
    void EndFrame (void)
    {
        if (getenv ("NETT_DUMP") && atoi (getenv ("NETT_DUMP")) == frame)
        {
            FILE *f = fopen (getenv ("NETT_DUMPFILE"), "w");
            if (f) { Dump (f); fclose (f); }
        }
        if (hashFile)
            fprintf (hashFile, "%06d %08x\n", frame, HashGame ());
        frame++;
        // A player died for good: in netplay that is the end of the session
        // (back to the lobby), so the test ends here too. What follows in a
        // local game (menus, title demos) runs on the wall clock.
        if (playstate == ex_died)
        {
            if (hashFile)
                fprintf (hashFile, "end died\n");
            maxFrames = frame;
        }
        if (frame >= maxFrames)
        {
            if (hashFile)
                fclose (hashFile);
            fclose (inFile);
            int c;
            fprintf (stderr, "NETT: done, %d frames, kills %d/%d, map %d",
                frame, gamestate.killcount, gamestate.killtotal,
                gamestate.mapon);
            for (LWMP_REPEAT(c))
                fprintf (stderr, ", p%d hp %d ammo %d lives %d",
                    LWMP_GetInstance () + 1, gamestate.health_mp,
                    gamestate.ammo_mp, gamestate.lives_mp);
            fprintf (stderr, "\n");
            exit (0);
        }
    }
}

#endif // NET_TEST
