// lw_net.cpp - two-player netplay over UDP (deterministic lockstep).
//
// Both machines run the whole game. Every frame each machine sends its
// player's input (a NetCmd, 8 bytes) for frame f + delay; a frame is only
// simulated when both players' inputs for it are there. Same inputs and a
// deterministic game give the same game on both machines. Every 35 frames
// the machines compare a hash of the game state; a mismatch stops the
// session ("desync").
//
//   host:  splitwolf --split 2 --splitlayout 2x1 --res 1280 400 --host [port]
//   join:  splitwolf --split 2 --splitlayout 2x1 --res 1280 400 --join addr[:port]
//
// The host picks level, difficulty and options (--tedlevel, --hard ...);
// the joining side takes them over. Packets are small and every packet
// repeats the inputs the other side has not confirmed yet, so a lost packet
// costs nothing but a little delay. Log: net-log.txt.

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <time.h>

#include "lw_netsock.h"
#include "wl_def.h"
#include "lw_netcmd.h"

extern int rndindex;
void WriteConfig (void);
extern bool lwNetAspect;        // id_vl.cpp
extern statetype s_grdstand;
extern int param_difficulty;
extern int param_tedlevel;
extern GameMode::e param_defaultgamemode;

namespace Net
{
    // 70 frames per second: one Wolf3D tic per frame, like the original game
    enum { PROTOCOL = 3, DEFAULT_PORT = 41500, RING = 512, MAXSEND = 64,
           HASH_EVERY = 35, HASHRING = 64, FRAME_TICS = 1 };
    enum PacketType { P_HELLO = 1, P_WELCOME, P_GO, P_CMD, P_PING, P_BYE,
                      P_PAUSE, P_SAVE, P_FILEREQ, P_FILEDATA,
                      P_SYNC, P_SYNCACK, P_START };
    enum Welcome { WS_OK = 0, WS_PROTOCOL, WS_BUILD, WS_DATA, WS_FULL };
    static const uint32_t MAGIC = 0x314e5753;      // "SWN1"

    enum Role { R_NONE, R_HOST, R_JOIN };
    static Role role = R_NONE;
    static char joinAddr[256];
    static char peerAddr[256];      // host: the joining player's code (punching)
    static int port = DEFAULT_PORT; // host's port (joining side: the target)
    static int localPort = -1;      // our UDP port (default: DEFAULT_PORT)
    static bool codeMode = false;

    // saves: the host may start from a save; the joining side gets the
    // file over the network so both load exactly the same bytes
    static int loadSlot = -1;
    static uint8_t *loadData = NULL;
    static uint32_t loadSize = 0;
    static char loadPath[300];
    static bool haveLoad = false;
    enum { FILECHUNK = 1024 };
    struct PendingSave { bool set; int seq, slot; char title[32]; };
    static PendingSave pendingSave;
    static int lastSaveDoneSeq = -1, lastSaveDoneSlot = -1;
    static bool wantFullscreen = false;
    static int delay = 5;           // input delay in frames (70 Hz: ~71 ms)
    static bool delayGiven = false; // --netdelay: no automatic choice

    static NetAddr peer;
    static bool connected = false;

    // shared pause: either player's ESC / Pause stops both games at the
    // same frame (it travels in the input like any other button)
    static uint32_t prevButtons[2];
    static int pauseRequest = 0;            // bit 2*player: menu, +1: pause
    static int pauseSeq = 0;                // pauses so far (same on both)
    static int resumedSeq = 0;              // last pause we have left
    static int remotePauseSeq = 0;          // last pause state the other
    static int remotePauseReady = 0;        // side sent (ready = not in menu)
    static int remoteResumedSeq = 0;        // other side has left pause no.
    static SDL_atomic_t pauseWire;          // 0 or (seq << 1) | ready
    static int localIndex = 0;
    static FILE *logf = NULL;

    // lockstep state
    static int frame = 0;                   // next frame to simulate
    static NetCmd localCmd[RING];
    static NetCmd remoteCmd[RING];
    static int localTop = -1;               // highest frame with a local cmd
    static int remoteTop = -1;              // remote cmds known up to here
    static int peerAck = -1;                // peer has our cmds up to here
    static uint32_t myHash[HASHRING];
    static int myHashFrame[HASHRING];
    static uint32_t peerHash[HASHRING];
    static int peerHashFrame[HASHRING];
    static int lastHashFrame = -1;
    static uint32_t lastHash = 0;

    static uint32_t lastRecvMs = 0;

    // diagnostics (net-log.txt every 10 s): waits for the other player's
    // input and round-trip time
    static uint32_t sentMs[RING];           // when frame f's input first went out
    static int statFrames = 0, statStalls = 0, statRttN = 0;
    static uint32_t statWait = 0, statMaxWait = 0, statRttSum = 0, statRttMax = 0;
    static SDL_atomic_t lastSendMs;
    static SDL_atomic_t threadRun;
    static SDL_Thread *pinger = NULL;
    static double frameBase = 0;            // SDL ms of frame 0 (pacing)
    static int paceFrame = 0;

#ifdef NET_TEST
    static int lossPercent = 0;
    static int testFrames = 0;
    static FILE *testHash = NULL;
    static uint32_t monkeySeed = 1;
#endif

    //----------------------------------------------------------------------

    static void Log (const char *fmt, ...)
    {
        if (!logf)
            logf = fopen ("net-log.txt", "w");
        va_list ap;
        if (logf)
        {
            fprintf (logf, "[%7u] ", (unsigned) SDL_GetTicks ());
            va_start (ap, fmt);
            vfprintf (logf, fmt, ap);
            va_end (ap);
            fputc ('\n', logf);
            fflush (logf);
        }
        va_start (ap, fmt);
        vfprintf (stderr, fmt, ap);
        va_end (ap);
        fputc ('\n', stderr);
    }

    static void Title (const char *fmt, ...)
    {
        char buf[200];
        va_list ap;
        va_start (ap, fmt);
        vsnprintf (buf, sizeof (buf), fmt, ap);
        va_end (ap);
        if (window)
            SDL_SetWindowTitle (window, buf);
    }

    static uint32_t Fnv (uint32_t h, const void *p, size_t n)
    {
        const uint8_t *b = (const uint8_t *) p;
        while (n--)
        {
            h ^= *b++;
            h *= 16777619u;
        }
        return h;
    }

    // Same build on both sides: protocol, game variant and compile time.
    static uint32_t BuildId (void)
    {
        static const char id[] = "SplitWolf-net " __DATE__ " " __TIME__
#if   defined(SPEAR_MP)
            " SODMP"
#elif defined(SPEAR)
            " SOD"
#else
            " WL6"
#endif
            ;
        return Fnv (2166136261u, id, sizeof (id));
    }

    static uint32_t HashFile (uint32_t h, const char *base)
    {
        char name[64];
        snprintf (name, sizeof (name), "%s%s", base, extension);
        FILE *f = fopen (name, "rb");
        if (!f)
        {
            for (char *p = name; *p; p++)       // try upper case too
                if (*p >= 'a' && *p <= 'z') *p -= 32;
            f = fopen (name, "rb");
        }
        if (!f)
            return Fnv (h, "missing", 7);
        uint8_t buf[16384];
        size_t n;
        while ((n = fread (buf, 1, sizeof (buf), f)) > 0)
            h = Fnv (h, buf, n);
        fclose (f);
        return h;
    }

    // The data the game logic depends on: maps and walls/sprites.
    static uint32_t DataHash (void)
    {
        uint32_t h = 2166136261u;
        h = HashFile (h, "maphead.");
        h = HashFile (h, "gamemaps.");
        h = HashFile (h, "vswap.");
        return h;
    }

    //----------------------------------------------------------------------
    // packets

    struct Buf
    {
        uint8_t d[1400];
        int n;
        Buf () : n (0) {}
        void u8 (uint8_t v) { d[n++] = v; }
        void u16 (uint16_t v) { u8 (v & 255); u8 (v >> 8); }
        void u32 (uint32_t v) { u16 (v & 0xffff); u16 (v >> 16); }
    };
    struct Rd
    {
        const uint8_t *d;
        int n, p;
        bool bad;
        Rd (const uint8_t *data, int len) : d (data), n (len), p (0), bad (false) {}
        uint8_t u8 (void) { if (p >= n) { bad = true; return 0; } return d[p++]; }
        uint16_t u16 (void) { uint16_t a = u8 (); return a | (u8 () << 8); }
        uint32_t u32 (void) { uint32_t a = u16 (); return a | ((uint32_t) u16 () << 16); }
    };

    static void Start (Buf &b, PacketType t)
    {
        b.u32 (MAGIC);
        b.u8 ((uint8_t) t);
    }

    static void SendTo (const Buf &b, const NetAddr &to)
    {
#ifdef NET_TEST
        if (lossPercent && (int) (rand () % 100) < lossPercent)
            return;
#endif
        NS_Send (b.d, b.n, to);
        SDL_AtomicSet (&lastSendMs, (int) SDL_GetTicks ());
    }

    static void Send (const Buf &b)
    {
        SendTo (b, peer);
    }

    static bool SameAddr (const NetAddr &a, const NetAddr &b)
    {
        return NS_Same (a, b);
    }

    static const char *AddrStr (const NetAddr &a)
    {
        return NS_AddrStr (a);
    }

    // keeps NAT mappings and the other side's timeout alive while this side
    // sits in a screen that does not run the play loop (intermission, death)
    static int PingThread (void *)
    {
        while (SDL_AtomicGet (&threadRun))
        {
            SDL_Delay (200);
            const int pw = SDL_AtomicGet (&pauseWire);
            if (connected && pw)            // paused: tell the other side
            {                               // (also while a menu is open)
                Buf b;
                Start (b, P_PAUSE);
                b.u32 ((uint32_t) (pw >> 1));
                b.u8 ((uint8_t) (pw & 1));
                Send (b);
            }
            else if (connected && (int) SDL_GetTicks () - SDL_AtomicGet (&lastSendMs) > 1000)
            {
                Buf b;
                Start (b, P_PING);
                Send (b);
            }
        }
        return 0;
    }

    //----------------------------------------------------------------------

    static void OpenSocket (int bindPort)
    {
        if (!NS_Open (bindPort))
            Quit ("Netplay: cannot use UDP port %d (is another copy of the "
                "game running?)", bindPort);
    }

    static int Recv (uint8_t *buf, int size, NetAddr *from)
    {
        return NS_Recv (buf, size, from);
    }

    // keep the window alive while waiting; F10 or closing the window quits
    static void Pump (void)
    {
        IN_ProcessEvents ();
        if (Keyboard[sc_F10])
            Quit ("Netplay: you left the session.");
    }

    static bool Resolve (const char *text, int defPort, NetAddr &out)
    {
        return NS_Resolve (text, defPort, out);
    }

    //----------------------------------------------------------------------
    // STUN (RFC 5389): ask a public server which address and port our UDP
    // socket has on the internet. That address is the "code" the players
    // exchange; both then send to each other at once (hole punching).

    static bool StunQuery (const char *server, NetAddr &mapped)
    {
        NetAddr srv;
        if (!Resolve (server, 3478, srv))
            return false;
        uint8_t req[20];
        memset (req, 0, sizeof (req));
        req[1] = 0x01;                                  // binding request
        req[4] = 0x21; req[5] = 0x12; req[6] = 0xA4; req[7] = 0x42;
        for (int k = 8; k < 20; k++)
            req[k] = (uint8_t) (rand () ^ (SDL_GetTicks () >> k));
        for (int attempt = 0; attempt < 4; attempt++)
        {
            NS_Send (req, sizeof (req), srv);
            uint32_t start = SDL_GetTicks ();
            while (SDL_GetTicks () - start < 500)
            {
                uint8_t pk[1500];
                NetAddr from;
                int n = NS_Recv (pk, sizeof (pk), &from);
                if (n < 20 || pk[0] != 0x01 || pk[1] != 0x01 ||
                    memcmp (pk + 4, req + 4, 16))
                {
                    SDL_Delay (5);
                    continue;
                }
                int p = 20;
                while (p + 4 <= n)
                {
                    int type = (pk[p] << 8) | pk[p + 1];
                    int alen = (pk[p + 2] << 8) | pk[p + 3];
                    const uint8_t *v = pk + p + 4;
                    if (p + 4 + alen > n)
                        break;
                    if ((type == 0x0020 || type == 0x0001) && alen >= 8 &&
                        v[1] == 0x01)
                    {
                        uint16_t mp = (uint16_t) ((v[2] << 8) | v[3]);
                        uint8_t ip[4] = { v[4], v[5], v[6], v[7] };
                        if (type == 0x0020)                 // XOR-MAPPED
                        {
                            mp ^= 0x2112;
                            ip[0] ^= 0x21; ip[1] ^= 0x12;
                            ip[2] ^= 0xA4; ip[3] ^= 0x42;
                        }
                        memcpy (mapped.ip, ip, 4);
                        mapped.port = mp;
                        return true;
                    }
                    p += 4 + ((alen + 3) & ~3);
                }
            }
        }
        return false;
    }

    static void OpenSocket (int bindPort);

    static bool socketOpen = false;

    static int LocalPort (void)
    {
        if (localPort >= 0)
            return localPort;
        return role == R_HOST ? port : DEFAULT_PORT;
    }

    // Asks two STUN servers for our public address. code = "ip:port" or "".
    static void GetCode (char *code, size_t size, const char **nat,
        NetAddr *server)
    {
        const char *testStun = getenv ("SW_STUN");      // tests only
        const char *s1 = testStun ? testStun : "stun.l.google.com:19302";
        const char *s2 = testStun ? testStun : "stun.cloudflare.com:3478";
        NetAddr a, b;
        bool okA = StunQuery (s1, a);
        bool okB = StunQuery (s2, b);
        if (!okB && !testStun)
        {
            s2 = "stun1.l.google.com:19302";
            okB = StunQuery (s2, b);
        }
        code[0] = 0;
        if (!okA && !okB)
        {
            *nat = "NO-INTERNET: no answer from the STUN servers (firewall?)";
            return;
        }
        const NetAddr &m = okA ? a : b;
        snprintf (code, size, "%s", NS_AddrStr (m));
        if (server)
            Resolve (okA ? s1 : s2, 3478, *server);
        if (okA && okB && !NS_Same (a, b))
            *nat = "SYMMETRIC: this network changes the port for every "
                "destination - a direct connection will probably fail here";
        else if (okA && okB)
            *nat = a.port == LocalPort () ? "GOOD (port kept)" : "GOOD";
        else
            *nat = "UNKNOWN (only one STUN server answered)";
    }

    static void WriteCodeFile (const char *code, const char *nat)
    {
        FILE *f = fopen ("net-code.txt", "w");
        if (f)
        {
            fprintf (f, "%s\nNAT: %s\n", code[0] ? code : "-", nat);
            fclose (f);
        }
    }

    // --netcode: print this PC's code and a NAT check, then exit
    void RunCodeMode (void)
    {
        if (!codeMode)
            return;
        SDL_Init (SDL_INIT_VIDEO);
        OpenSocket (LocalPort ());
        char code[64];
        const char *nat;
        GetCode (code, sizeof (code), &nat, NULL);
        WriteCodeFile (code, nat);
        printf ("CODE: %s\nNAT: %s\n", code[0] ? code : "-", nat);
        if (code[0])
            SDL_SetClipboardText (code);
        NS_Close ();
        SDL_Quit ();
        exit (code[0] ? 0 : 1);
    }

    // Keeps the NAT mapping of our game port open while the players swap
    // codes (home routers forget idle UDP mappings after 30 s or so).
    static SDL_atomic_t keepRun;
    static NetAddr keepServer;
    static int KeepAlive (void *)
    {
        while (SDL_AtomicGet (&keepRun))
        {
            for (int k = 0; k < 100 && SDL_AtomicGet (&keepRun); k++)
                SDL_Delay (100);
            if (!SDL_AtomicGet (&keepRun))
                break;
            uint8_t req[20];
            memset (req, 0, sizeof (req));
            req[1] = 0x01;
            req[4] = 0x21; req[5] = 0x12; req[6] = 0xA4; req[7] = 0x42;
            req[8] = (uint8_t) SDL_GetTicks ();
            NS_Send (req, sizeof (req), keepServer);
        }
        return 0;
    }

    static void ReadLine (char *buf, size_t size)
    {
        buf[0] = 0;
        if (!fgets (buf, (int) size, stdin))
            buf[0] = 0;
        char *p = buf;
        while (*p == ' ' || *p == '\t')
            p++;
        memmove (buf, p, strlen (p) + 1);
        size_t n = strlen (buf);
        while (n && (buf[n - 1] == '\n' || buf[n - 1] == '\r' ||
            buf[n - 1] == ' ' || buf[n - 1] == '\t'))
            buf[--n] = 0;
    }

    // Before the game window opens: open the game's UDP port, and unless
    // the other side's address was given, get our code from STUN on that
    // same port, show it and ask for the other player's code. Using the
    // game's own port matters: many routers give every new socket a new
    // public port, so a code from another program would be wrong.
    void Prepare (void)
    {
        if (role == R_NONE || codeMode)
            return;
        OpenSocket (LocalPort ());
        socketOpen = true;

        const bool needCode = role == R_HOST ? !peerAddr[0] : !joinAddr[0];
        if (!needCode)
            return;

        SDL_Init (SDL_INIT_VIDEO);
        char code[64];
        const char *nat;
        printf ("\nGetting this PC's code...\n");
        fflush (stdout);
        bool haveServer = true;
        GetCode (code, sizeof (code), &nat, &keepServer);
        WriteCodeFile (code, nat);
        if (!code[0])
        {
            haveServer = false;
            printf ("CODE: -\nNAT: %s\n", nat);
            Quit ("Netplay: could not get this PC's code (no answer from the "
                "STUN servers). Check the internet connection and the firewall.");
        }
        SDL_SetClipboardText (code);
        printf ("\n  CODE: %s      (copied to the clipboard)\n  NAT:  %s\n\n",
            code, nat);
        printf ("Send your CODE to the other player and wait for theirs.\n"
            "Keep this window open (the code works only while it is open).\n\n");
        printf (role == R_HOST ? "Paste player 2's code and press Enter: "
                               : "Paste the host's (player 1) code and press Enter: ");
        fflush (stdout);

        SDL_Thread *keeper = NULL;
        if (haveServer)
        {
            SDL_AtomicSet (&keepRun, 1);
            keeper = SDL_CreateThread (KeepAlive, "netkeep", NULL);
        }
        char line[256];
        for (;;)
        {
            ReadLine (line, sizeof (line));
            NetAddr test;
            if (line[0] && Resolve (line, DEFAULT_PORT, test))
                break;
            if (feof (stdin))
                Quit ("Netplay: no code was entered.");
            printf ("That does not look like a code (example: 85.107.92.172:23132)."
                " Try again: ");
            fflush (stdout);
        }
        if (keeper)
        {
            SDL_AtomicSet (&keepRun, 0);
            SDL_WaitThread (keeper, NULL);
        }
        Log ("my code %s (NAT %s), other player's code %s", code, nat, line);
        if (role == R_HOST)
            snprintf (peerAddr, sizeof (peerAddr), "%s", line);
        else
        {
            snprintf (joinAddr, sizeof (joinAddr), "%s", line);
            char *c = strrchr (joinAddr, ':');
            if (c)
            {
                *c = 0;
                port = atoi (c + 1);
            }
        }
        printf ("\nStarting the game window...\n");
        fflush (stdout);
    }

    //----------------------------------------------------------------------
    // options

    bool ParseArg (int argc, char **argv, int &i, bool &hasError)
    {
        if (!strcmp (argv[i], "--host"))
        {
            role = R_HOST;
            if (i + 1 < argc && argv[i + 1][0] != '-')
                port = atoi (argv[++i]);
            return true;
        }
        if (!strcmp (argv[i], "--join"))
        {
            role = R_JOIN;
            if (i + 1 >= argc || argv[i + 1][0] == '-')
                return true;            // no address: asked for at start
            snprintf (joinAddr, sizeof (joinAddr), "%s", argv[++i]);
            char *c = strrchr (joinAddr, ':');
            if (c)
            {
                *c = 0;
                port = atoi (c + 1);
            }
            return true;
        }
        if (!strcmp (argv[i], "--peer"))         // host: the joiner's code
        {
            if (++i >= argc)
                hasError = true;
            else
                snprintf (peerAddr, sizeof (peerAddr), "%s", argv[i]);
            return true;
        }
        if (!strcmp (argv[i], "--netport"))      // our own UDP port
        {
            if (++i >= argc)
                hasError = true;
            else
                localPort = atoi (argv[i]);
            return true;
        }
        if (!strcmp (argv[i], "--loadslot"))     // host: start from a save
        {
            if (++i >= argc)
                hasError = true;
            else
                loadSlot = atoi (argv[i]);
            if (loadSlot < 0 || loadSlot > 9)
                hasError = true;
            return true;
        }
        if (!strcmp (argv[i], "--noaspect"))     // netplay: 16:10 pixels
        {
            lwNetAspect = false;
            return true;
        }
        if (!strcmp (argv[i], "--netcode"))
        {
            codeMode = true;
            return true;
        }
        if (!strcmp (argv[i], "--netdelay"))
        {
            if (++i >= argc)
                hasError = true;
            else
            {
                delay = atoi (argv[i]);
                delayGiven = true;
            }
            if (delay < 1) delay = 1;
            if (delay > 20) delay = 20;
            return true;
        }
        return false;
    }

    bool Enabled (void)
    {
        return role != R_NONE;
    }

    bool Active (void)
    {
        return connected;
    }

    //----------------------------------------------------------------------
    // session start

    struct Settings
    {
        uint32_t seed;
        int32_t tedlevel;
        uint8_t difficulty, gamemode, viewsize, delay;
        uint32_t loadSize, loadHash;        // 0 = new game
    };

    static void PutSettings (Buf &b, const Settings &s)
    {
        b.u32 (s.seed);
        b.u32 ((uint32_t) s.tedlevel);
        b.u8 (s.difficulty);
        b.u8 (s.gamemode);
        b.u8 (s.viewsize);
        b.u8 (s.delay);
        b.u32 (s.loadSize);
        b.u32 (s.loadHash);
    }

    static Settings GetSettings (Rd &r)
    {
        Settings s;
        s.seed = r.u32 ();
        s.tedlevel = (int32_t) r.u32 ();
        s.difficulty = r.u8 ();
        s.gamemode = r.u8 ();
        s.viewsize = r.u8 ();
        s.delay = r.u8 ();
        s.loadSize = r.u32 ();
        s.loadHash = r.u32 ();
        return s;
    }

    // Game logic depends on the rendered views (hitscan, pickups), so both
    // machines must render the same layout. Called after the options.
    void ForceLayout (void)
    {
        if (role == R_NONE)
            return;
        LWMP_SetNumPlayers (2);
        LWMP_SetLayout ("2x1");
        LWMP_SetResolution (1280, 400);
        // the window shows only our player (host = player 1, joining
        // side = player 2); set now so the window and the status bar
        // are sized for it from the start (same on both machines)
        lwNetView = role == R_HOST ? 0 : 1;

        // open in a window while connecting (status in the title bar), go
        // full screen once the session starts (unless --windowed)
        wantFullscreen = fullscreen;
        if (wantFullscreen)
        {
            fullscreen = false;
            forcegrabmouse = true;          // mouse look as in full screen
        }
    }

    static void ApplySettings (const Settings &s)
    {
        lwSpawnSeed = s.seed ? s.seed : 1;
        param_tedlevel = s.tedlevel;
        param_difficulty = s.difficulty;
        param_defaultgamemode = (GameMode::e) s.gamemode;
        delay = s.delay;
        if (viewsize != s.viewsize)
        {
            viewsize = s.viewsize;
            NewViewSize (viewsize);
        }
        lwNetView = localIndex;
        Log ("settings: level %d, difficulty %d, mode %d, viewsize %d, "
            "delay %d, seed %u", s.tedlevel, s.difficulty, s.gamemode,
            s.viewsize, s.delay, (unsigned) s.seed);
    }

    static void HostWait (void)
    {
        Settings s;
        s.seed = (uint32_t) time (NULL) ^ (SDL_GetTicks () << 16);
        if (!s.seed) s.seed = 1;
        s.tedlevel = param_tedlevel >= 0 ? param_tedlevel : 0;
        s.difficulty = (uint8_t) param_difficulty;
        s.gamemode = (uint8_t) param_defaultgamemode;
        s.viewsize = (uint8_t) viewsize;
        s.delay = (uint8_t) delay;
        s.loadSize = s.loadHash = 0;
        if (loadSlot >= 0)
        {
            snprintf (loadPath, sizeof (loadPath), "%s", NetSavePath (loadSlot));
            FILE *f = fopen (loadPath, "rb");
            if (!f)
                Quit ("Netplay: there is no netplay save in slot %d (%s).",
                    loadSlot, loadPath);
            fseek (f, 0, SEEK_END);
            long n = ftell (f);
            fseek (f, 0, SEEK_SET);
            if (n <= 32 || n > 16 * 1024 * 1024)
                Quit ("Netplay: save file %s is damaged.", loadPath);
            loadData = (uint8_t *) malloc (n);
            loadSize = (uint32_t) fread (loadData, 1, n, f);
            fclose (f);
            s.loadSize = loadSize;
            s.loadHash = Fnv (2166136261u, loadData, loadSize);
            haveLoad = true;
            Log ("starting from save slot %d (%u bytes)", loadSlot,
                (unsigned) loadSize);
        }

        const uint32_t build = BuildId (), data = DataHash ();
        Log ("hosting on UDP port %d (build %08x, data %08x)", port,
            (unsigned) build, (unsigned) data);
        Title ("Hosting on port %d - waiting for player 2 (F10 = quit)", port);

        NetAddr punch;
        bool punching = peerAddr[0] && Resolve (peerAddr, DEFAULT_PORT, punch);
        if (peerAddr[0] && !punching)
            Quit ("Netplay: cannot read the other player's code \"%s\"", peerAddr);
        if (punching)
            Log ("sending to player 2's code %s (hole punching)", AddrStr (punch));
        uint32_t lastPunch = 0;

        bool welcomed = false;
        for (;;)
        {
            Pump ();
            if (punching && !welcomed && SDL_GetTicks () - lastPunch > 250)
            {
                Buf p;
                Start (p, P_PING);              // opens our NAT towards them
                SendTo (p, punch);
                lastPunch = SDL_GetTicks ();
            }
            uint8_t pk[1500];
            NetAddr from;
            int n;
            while ((n = Recv (pk, sizeof (pk), &from)) > 0)
            {
                Rd r (pk, n);
                if (r.u32 () != MAGIC)
                    continue;
                int type = r.u8 ();
                if (type == P_HELLO)
                {
                    int proto = r.u16 ();
                    uint32_t b = r.u32 (), d = r.u32 ();
                    if (r.bad)
                        continue;
                    if (welcomed && !SameAddr (from, peer))
                    {
                        Buf w; Start (w, P_WELCOME); w.u8 (WS_FULL);
                        SendTo (w, from);
                        continue;
                    }
                    uint8_t status = WS_OK;
                    if (proto != PROTOCOL) status = WS_PROTOCOL;
                    else if (b != build) status = WS_BUILD;
                    else if (d != data) status = WS_DATA;
                    Buf w;
                    Start (w, P_WELCOME);
                    w.u8 (status);
                    w.u8 (1);                       // your player index
                    PutSettings (w, s);
                    SendTo (w, from);
                    if (status == WS_OK)
                    {
                        if (!welcomed)
                            Log ("player 2 at %s", AddrStr (from));
                        peer = from;
                        welcomed = true;
                    }
                    else
                        Log ("refused %s: status %d", AddrStr (from), status);
                }
                else if (welcomed && SameAddr (from, peer) &&
                    type == P_FILEREQ && haveLoad)
                {
                    uint32_t off = r.u32 ();
                    if (r.bad)
                        continue;
                    for (int k = 0; k < 8 && off < loadSize; k++)
                    {
                        const uint32_t len = loadSize - off < FILECHUNK ?
                            loadSize - off : FILECHUNK;
                        Buf d;
                        Start (d, P_FILEDATA);
                        d.u32 (off);
                        d.u16 ((uint16_t) len);
                        memcpy (d.d + d.n, loadData + off, len);
                        d.n += len;
                        SendTo (d, from);
                        off += len;
                    }
                }
                else if (welcomed && SameAddr (from, peer) &&
                    (type == P_GO || type == P_CMD || type == P_PING))
                {
                    localIndex = 0;
                    ApplySettings (s);
                    lastRecvMs = SDL_GetTicks ();
                    return;
                }
            }
            SDL_Delay (5);
        }
    }

    // joining side: get the host's save file (stop-and-go: ask for the
    // first missing byte, the host answers with up to 8 KB from there)
    static void FetchSave (const Settings &s)
    {
        loadSize = s.loadSize;
        loadData = (uint8_t *) malloc (loadSize);
        uint32_t have = 0, lastAsk = 0, start = SDL_GetTicks ();
        Log ("receiving the host's save (%u bytes)", (unsigned) loadSize);
        while (have < loadSize)
        {
            Pump ();
            const uint32_t now = SDL_GetTicks ();
            if (now - start > 60000)
                Quit ("Netplay: could not receive the host's save file.");
            if (now - lastAsk > 40)
            {
                Buf q;
                Start (q, P_FILEREQ);
                q.u32 (have);
                Send (q);
                lastAsk = now;
                Title ("Receiving the host's save ... %u%%",
                    (unsigned) ((uint64_t) have * 100 / loadSize));
            }
            uint8_t pk[1500];
            NetAddr from;
            int n;
            while ((n = Recv (pk, sizeof (pk), &from)) > 0)
            {
                if (!SameAddr (from, peer))
                    continue;
                Rd r (pk, n);
                if (r.u32 () != MAGIC || r.u8 () != P_FILEDATA)
                    continue;
                uint32_t off = r.u32 ();
                uint32_t len = r.u16 ();
                if (r.bad || r.p + (int) len > n || off != have ||
                    off + len > loadSize)
                    continue;
                memcpy (loadData + have, pk + r.p, len);
                have += len;
                lastAsk = 0;                // ask for the next part now
            }
            SDL_Delay (2);
        }
        if (Fnv (2166136261u, loadData, loadSize) != s.loadHash)
            Quit ("Netplay: the host's save file arrived damaged. Try again.");
        snprintf (loadPath, sizeof (loadPath), "net-load.sav");
        FILE *f = fopen (loadPath, "wb");
        if (!f || fwrite (loadData, 1, loadSize, f) != loadSize)
            Quit ("Netplay: cannot write %s.", loadPath);
        fclose (f);
        haveLoad = true;
        Log ("save received");
    }

    static void JoinConnect (void)
    {
        if (!Resolve (joinAddr, port, peer))
            Quit ("Netplay: cannot read the host's code \"%s\"", joinAddr);

        const uint32_t build = BuildId (), data = DataHash ();
        Log ("joining %s (build %08x, data %08x)", AddrStr (peer),
            (unsigned) build, (unsigned) data);

        uint32_t start = SDL_GetTicks (), lastHello = 0;
        for (;;)
        {
            Pump ();
            uint32_t now = SDL_GetTicks ();
            Title ("Connecting to %s ... %us (F10 = quit)", AddrStr (peer),
                (unsigned) ((now - start) / 1000));
            if (now - start > 120000)
                Quit ("Netplay: no answer from %s after 2 minutes.\n\n"
                    "Check that both of you entered each other's code and that\n"
                    "the host's game is waiting. See net-log.txt.",
                    AddrStr (peer));
            if (now - lastHello > 300)
            {
                Buf b;
                Start (b, P_HELLO);
                b.u16 (PROTOCOL);
                b.u32 (build);
                b.u32 (data);
                Send (b);
                lastHello = now;
            }
            uint8_t pk[1500];
            NetAddr from;
            int n;
            while ((n = Recv (pk, sizeof (pk), &from)) > 0)
            {
                if (!SameAddr (from, peer))
                    continue;
                Rd r (pk, n);
                if (r.u32 () != MAGIC || r.u8 () != P_WELCOME)
                    continue;
                int status = r.u8 ();
                if (status == WS_PROTOCOL || status == WS_BUILD)
                    Quit ("Netplay: the host runs a different version of the game.\n"
                        "Both players need the same .exe.");
                if (status == WS_DATA)
                    Quit ("Netplay: the host has different game data files.\n"
                        "Both players need the same maps and VSWAP file.");
                if (status == WS_FULL)
                    Quit ("Netplay: the host already has a second player.");
                localIndex = r.u8 ();
                Settings s = GetSettings (r);
                if (r.bad || localIndex != 1)
                    continue;
                if (s.loadSize)
                    FetchSave (s);
                for (int k = 0; k < 3; k++)
                {
                    Buf g;
                    Start (g, P_GO);
                    Send (g);
                }
                Log ("connected, I am player %d", localIndex + 1);
                ApplySettings (s);
                lastRecvMs = SDL_GetTicks ();
                return;
            }
            SDL_Delay (5);
        }
    }

    // Input delay from the measured round trip: just enough frames for the
    // other player's input to arrive in time. Less delay = the controls
    // (mouse look above all) answer sooner. The host measures and decides.
    static void PickDelay (void)
    {
        const uint32_t start = SDL_GetTicks ();
        if (role == R_HOST)
        {
            uint32_t rtts[16];
            int got = 0, sent = 0;
            uint32_t lastSend = 0;
            while (got < 10 && SDL_GetTicks () - start < 3000)
            {
                Pump ();
                const uint32_t now = SDL_GetTicks ();
                if (sent < 16 && now - lastSend >= 25)
                {
                    Buf b;
                    Start (b, P_SYNC);
                    b.u32 (now);
                    Send (b);
                    sent++;
                    lastSend = now;
                }
                uint8_t pk[1500];
                NetAddr from;
                int n;
                while ((n = Recv (pk, sizeof (pk), &from)) > 0)
                {
                    if (!SameAddr (from, peer))
                        continue;
                    Rd r (pk, n);
                    if (r.u32 () != MAGIC || r.u8 () != P_SYNCACK)
                        continue;
                    const uint32_t t = r.u32 ();
                    if (!r.bad && got < 16)
                        rtts[got++] = SDL_GetTicks () - t;
                }
                SDL_Delay (1);
            }
            int rtt = 150;                          // nothing measured
            if (got)
            {
                for (int i = 0; i < got; i++)       // median
                    for (int j = i + 1; j < got; j++)
                        if (rtts[j] < rtts[i])
                        {
                            uint32_t t = rtts[i]; rtts[i] = rtts[j]; rtts[j] = t;
                        }
                rtt = (int) rtts[got / 2];
            }
            if (!delayGiven)
            {
                const double frameMs = 1000.0 * FRAME_TICS / 70.0;
                delay = (int) ((rtt / 2.0 + 12.0) / frameMs + 0.999) + 1;
                if (delay < 2) delay = 2;
                if (delay > 12) delay = 12;
            }
            Log ("round trip %d ms (%d samples): input delay %d frames (%d ms)",
                rtt, got, delay, (int) (delay * 1000.0 * FRAME_TICS / 70.0));
            // tell the other side; it answers with its first commands
            for (int k = 0; k < 10; k++)
            {
                Buf b;
                Start (b, P_START);
                b.u8 ((uint8_t) delay);
                Send (b);
                SDL_Delay (2);
            }
        }
        else
        {
            for (;;)
            {
                Pump ();
                if (SDL_GetTicks () - start > 10000)
                    Quit ("Netplay: the host did not start the game.");
                uint8_t pk[1500];
                NetAddr from;
                int n;
                bool started = false;
                while ((n = Recv (pk, sizeof (pk), &from)) > 0)
                {
                    if (!SameAddr (from, peer))
                        continue;
                    Rd r (pk, n);
                    if (r.u32 () != MAGIC)
                        continue;
                    const int type = r.u8 ();
                    if (type == P_SYNC)
                    {
                        const uint32_t t = r.u32 ();
                        if (r.bad)
                            continue;
                        Buf b;
                        Start (b, P_SYNCACK);
                        b.u32 (t);
                        Send (b);
                    }
                    else if (type == P_START)
                    {
                        const int d = r.u8 ();
                        if (!r.bad && d >= 1 && d <= 20)
                        {
                            delay = d;
                            started = true;
                        }
                    }
                }
                if (started)
                    break;
                SDL_Delay (1);
            }
            Log ("input delay %d frames (%d ms), chosen by the host", delay,
                (int) (delay * 1000.0 * FRAME_TICS / 70.0));
        }
    }

    // Called once the window exists, before the game starts.
    void Connect (void)
    {
        if (role == R_NONE)
            return;
        if (!socketOpen)
            OpenSocket (LocalPort ());
        socketOpen = true;
        NetUseSaveSlots ();             // "netgame?" files, apart from
                                        // split-screen saves
#ifdef NET_TEST
        if (getenv ("NETT_LOSS"))
            lossPercent = atoi (getenv ("NETT_LOSS"));
        if (getenv ("NETT_FRAMES"))
            testFrames = atoi (getenv ("NETT_FRAMES"));
        if (getenv ("NETT_HASH"))
            testHash = fopen (getenv ("NETT_HASH"), "w");
#endif
        if (role == R_HOST)
            HostWait ();
        else
            JoinConnect ();
        PickDelay ();

        memset (localCmd, 0, sizeof (localCmd));
        memset (remoteCmd, 0, sizeof (remoteCmd));
        for (int k = 0; k < HASHRING; k++)
            myHashFrame[k] = peerHashFrame[k] = -1;
        frame = 0;
        localTop = remoteTop = peerAck = delay - 1;     // frames before the
                                                        // delay have no input
        connected = true;
        SDL_AtomicSet (&lastSendMs, (int) SDL_GetTicks ());
        SDL_AtomicSet (&threadRun, 1);
        pinger = SDL_CreateThread (PingThread, "netping", NULL);
        frameBase = SDL_GetTicks ();
        paceFrame = 0;
        Title ("SplitWolf netplay - player %d", localIndex + 1);
        if (wantFullscreen && window)
            SDL_SetWindowFullscreen (window, SDL_WINDOW_FULLSCREEN_DESKTOP);
#ifdef NET_TEST
        monkeySeed = 1000 + localIndex * 7777;
#endif
    }

    void Shutdown (void)
    {
        if (!connected)
            return;
        connected = false;
        for (int k = 0; k < 3; k++)
        {
            Buf b;
            Start (b, P_BYE);
            Send (b);
        }
        SDL_AtomicSet (&threadRun, 0);
        if (pinger)
            SDL_WaitThread (pinger, NULL);
        pinger = NULL;
        Log ("session ended at frame %d", frame);
#ifdef NET_TEST
        if (testHash)
            fclose (testHash);
        testHash = NULL;
#endif
    }

    //----------------------------------------------------------------------
    // lockstep

    static void Fail (const char *fmt, ...)
    {
        char buf[300];
        va_list ap;
        va_start (ap, fmt);
        vsnprintf (buf, sizeof (buf), fmt, ap);
        va_end (ap);
        Log ("%s", buf);
        Shutdown ();
        Quit ("%s", buf);
    }

    static void CheckHash (int slot)
    {
        if (myHashFrame[slot] >= 0 && myHashFrame[slot] == peerHashFrame[slot]
            && myHash[slot] != peerHash[slot])
            Fail ("Netplay: the two games went out of sync at frame %d "
                "(%08x / %08x).\nPlease send net-log.txt from both PCs.",
                myHashFrame[slot], (unsigned) myHash[slot],
                (unsigned) peerHash[slot]);
    }

    static void SendCmds (void)
    {
        Buf b;
        Start (b, P_CMD);
        b.u32 ((uint32_t) remoteTop);           // ack: we have theirs up to
        int first = peerAck + 1;
        if (first < localTop - MAXSEND + 1)
            first = localTop - MAXSEND + 1;
        int count = localTop - first + 1;
        if (count < 0)
            count = 0;
        b.u32 ((uint32_t) first);
        b.u8 ((uint8_t) count);
        for (int f = first; f < first + count; f++)
        {
            uint8_t c[NETCMD_BYTES];
            NetCmd_Pack (localCmd[f % RING], c);
            for (int k = 0; k < NETCMD_BYTES; k++)
                b.u8 (c[k]);
        }
        b.u32 ((uint32_t) lastHashFrame);
        b.u32 (lastHash);
        b.u32 ((uint32_t) resumedSeq);
        Send (b);
    }

    static void Receive (void)
    {
        uint8_t pk[1500];
        NetAddr from;
        int n;
        while ((n = Recv (pk, sizeof (pk), &from)) > 0)
        {
            if (!SameAddr (from, peer))
                continue;
            Rd r (pk, n);
            if (r.u32 () != MAGIC)
                continue;
            int type = r.u8 ();
            lastRecvMs = SDL_GetTicks ();
            if (type == P_BYE)
                Fail ("Netplay: the other player left the game.");
            if (type == P_SAVE)
            {
                PendingSave ps;
                ps.seq = (int) r.u32 ();
                ps.slot = r.u8 ();
                for (int j = 0; j < 32; j++)
                    ps.title[j] = (char) r.u8 ();
                ps.title[31] = 0;
                if (!r.bad && ps.slot >= 0 && ps.slot <= 9)
                {
                    ps.set = true;
                    pendingSave = ps;
                }
                continue;
            }
            if (type == P_PAUSE)
            {
                int seq = (int) r.u32 ();
                int ready = r.u8 ();
                if (r.bad)
                    continue;
                if (seq >= remotePauseSeq)
                {
                    remotePauseSeq = seq;
                    remotePauseReady = ready;
                }
                continue;
            }
            if (type != P_CMD)
                continue;
            int ack = (int) r.u32 ();
            int first = (int) r.u32 ();
            int count = r.u8 ();
            if (r.bad)
                continue;
            if (ack > peerAck)
            {
                if (ack <= localTop && ack > localTop - RING + 1 && sentMs[ack % RING])
                {
                    const uint32_t rtt = SDL_GetTicks () - sentMs[ack % RING];
                    statRttSum += rtt;
                    statRttN++;
                    if (rtt > statRttMax)
                        statRttMax = rtt;
                }
                peerAck = ack;
            }
            for (int k = 0; k < count; k++)
            {
                uint8_t c[NETCMD_BYTES];
                for (int j = 0; j < NETCMD_BYTES; j++)
                    c[j] = r.u8 ();
                int f = first + k;
                if (f == remoteTop + 1 && f < frame + RING - 1)
                {
                    remoteCmd[f % RING] = NetCmd_Unpack (c);
                    remoteTop = f;
                }
            }
            int hf = (int) r.u32 ();
            uint32_t h = r.u32 ();
            if (!r.bad && hf >= 0)
            {
                int slot = (hf / HASH_EVERY) % HASHRING;
                peerHashFrame[slot] = hf;
                peerHash[slot] = h;
                CheckHash (slot);
            }
            int rs = (int) r.u32 ();
            if (!r.bad && rs > remoteResumedSeq)
                remoteResumedSeq = rs;
        }
    }

    // CalcTics in netplay: a fixed step, paced to 70 frames per second.
    // Also used by loops outside the play loop that time themselves.
    void FixedTics (void)
    {
        tics = FRAME_TICS;
        double now = SDL_GetTicks ();
        double target = frameBase + paceFrame * (1000.0 * FRAME_TICS / 70.0);
        if (target > now)
            SDL_Delay ((Uint32) (target - now));
        else if (now - target > 2 * (1000.0 * FRAME_TICS / 70.0))
        {
            // behind by more than two frames (we waited for the other
            // player, or the PC was busy): carry on from now instead of
            // running frames back to back to catch up, which looks like a
            // jump
            frameBase = now - paceFrame * (1000.0 * FRAME_TICS / 70.0);
        }
        paceFrame++;
    }

#ifdef NET_TEST
    static uint32_t MonkeyRand (void)
    {
        monkeySeed = monkeySeed * 1103515245u + 12345u;
        return (monkeySeed >> 16) & 0x7fff;
    }

    static NetCmd MonkeyCmd (void)
    {
        static int hold = 0;
        static NetCmd m;
        if (hold <= 0)
        {
            hold = 10 + MonkeyRand () % 40;
            static const int moves[] = { -BASEMOVE, 0, BASEMOVE, BASEMOVE, RUNMOVE };
            m.move = (int16_t) (moves[MonkeyRand () % 5] * FRAME_TICS);
            m.turn = (int16_t) (((int) (MonkeyRand () % 71) - 35) * FRAME_TICS);
            m.buttons = 0;
            if (MonkeyRand () % 3 == 0) m.buttons |= 1u << bt_attack;
            if (MonkeyRand () % 4 == 0) m.buttons |= 1u << bt_use;
            if (MonkeyRand () % 6 == 0) m.buttons |= 1u << bt_nextweapon;
        }
        hold--;
        NetCmd c = m;
        if (hold % 8 != 0)
            c.buttons &= ~((1u << bt_use) | (1u << bt_nextweapon));
        return c;
    }
#endif

    // After PollControls has read all local devices into every player slot:
    // merge them into this machine's command, exchange, and replace every
    // player's controls with the commands for this frame.
    void Exchange (void)
    {
        int c;
        NetCmd mine;
        mine.turn = mine.move = 0;
        mine.buttons = 0;
        int turn = 0, move = 0;
        for (LWMP_REPEAT(c))            // any local device controls our player
        {
            NetCmd k = NetCmd_Capture ();
            turn += k.turn;
            move += k.move;
            mine.buttons |= k.buttons;
        }
        if (turn > 150 * FRAME_TICS) turn = 150 * FRAME_TICS;
        if (turn < -150 * FRAME_TICS) turn = -150 * FRAME_TICS;
        if (move > 100 * FRAME_TICS) move = 100 * FRAME_TICS;
        if (move < -100 * FRAME_TICS) move = -100 * FRAME_TICS;
        mine.turn = (int16_t) turn;
        mine.move = (int16_t) move;
#ifdef NET_TEST
        if (getenv ("NETT_MONKEY"))
            mine = MonkeyCmd ();
#endif
        // ESC (keyboard; the gamepad's menu button is bt_esc already) and
        // the Pause key travel in the command: both games pause together
        if (Keyboard[sc_Escape])
            mine.buttons |= 1u << bt_esc;
        if (Paused)
        {
            mine.buttons |= 1u << bt_pause;
            Paused = false;
        }

        const int target = frame + delay;
        while (localTop < target)               // normally exactly one
        {
            localTop++;
            localCmd[localTop % RING] = mine;
            sentMs[localTop % RING] = SDL_GetTicks ();
        }
        SendCmds ();

        // wait for the other player's command for this frame
        uint32_t waitStart = SDL_GetTicks (), lastSend = waitStart;
        bool titled = false;
        for (;;)
        {
            Receive ();
            if (remoteTop >= frame)
                break;
            uint32_t now = SDL_GetTicks ();
            if (now - lastRecvMs > 20000)
                Fail ("Netplay: lost the connection to the other player.");
            if (now - lastSend >= 30)
            {
                SendCmds ();
                lastSend = now;
            }
            if (!titled && now - waitStart > 1000)
            {
                Title ("Waiting for player %d ... (F10 = quit)", 2 - localIndex);
                titled = true;
            }
            Pump ();
            SDL_Delay (1);
        }
        if (titled)
            Title ("SplitWolf netplay - player %d", localIndex + 1);

        const uint32_t waited = SDL_GetTicks () - waitStart;
        statWait += waited;
        if (waited > 8)
            statStalls++;
        if (waited > statMaxWait)
            statMaxWait = waited;
        if (++statFrames >= 700)
        {
            Log ("stats: %d frames, %d waits > 8 ms, waited %u ms (max %u), "
                "rtt avg %u ms max %u, delay %d frames (%d ms)", statFrames,
                statStalls, (unsigned) statWait, (unsigned) statMaxWait,
                (unsigned) (statRttN ? statRttSum / statRttN : 0),
                (unsigned) statRttMax, delay, delay * 1000 / 70);
            statFrames = statStalls = statRttN = 0;
            statWait = statMaxWait = statRttSum = statRttMax = 0;
        }

        for (LWMP_REPEAT(c))
        {
            const int i = LWMP_GetInstance ();
            NetCmd cmd = i == localIndex ? localCmd[frame % RING]
                                         : remoteCmd[frame % RING];
            if (i < 2)
            {
                const uint32_t pressed = cmd.buttons & ~prevButtons[i];
                prevButtons[i] = cmd.buttons;
                if (pressed & (1u << bt_esc))
                    pauseRequest |= 1 << (i * 2);
                if (pressed & (1u << bt_pause))
                    pauseRequest |= 1 << (i * 2 + 1);
            }
            cmd.buttons &= ~((1u << bt_esc) | (1u << bt_pause));
            NetCmd_Apply (cmd);
        }
        frame++;
    }

    //----------------------------------------------------------------------
    // state hash

    static uint32_t hv;
    static void H (const void *p, size_t n) { hv = Fnv (hv, p, n); }
    template <typename T> static void HV (T v) { H (&v, sizeof (v)); }

    uint32_t HashGame (void)
    {
        hv = 2166136261u;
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
        return hv;
    }

    //----------------------------------------------------------------------
    // shared pause and menu

    // Things in the menu that would change the game for one side only
    // (new/load/save game, view size, end game) are switched off.
    void RestrictMenu (void)
    {
        if (!connected)
            return;
        MainMenu[newgame].active = 0;
        MainMenu[loadgame].active = 0;
        MainMenu[changeview].active = 0;
        MainMenu[viewscores].active = 0;        // "End Game"
        if (!MainMenu[MainItems.curpos].active)
            MainItems.curpos = backtodemo;      // cursor on "Back to Game"
    }

    const char *LoadPath (void)
    {
        return haveLoad ? loadPath : NULL;
    }

    // Our menu saved a game: the other PC writes the same save (both
    // games are paused at the same frame, so the state is the same).
    void SavedGame (int slot, const char *title)
    {
        if (!connected)
            return;
        Log ("saved slot %d \"%s\" (pause %d)", slot, title, pauseSeq);
        for (int k = 0; k < 6; k++)
        {
            Buf b;
            Start (b, P_SAVE);
            b.u32 ((uint32_t) pauseSeq);
            b.u8 ((uint8_t) slot);
            for (int j = 0; j < 32; j++)
                b.u8 ((uint8_t) title[j < 31 ? j : 31]);
            Send (b);
        }
    }

    static void DoPendingSave (void)
    {
        if (!pendingSave.set)
            return;
        pendingSave.set = false;
        if (pendingSave.seq != pauseSeq || (lastSaveDoneSeq == pendingSave.seq
            && lastSaveDoneSlot == pendingSave.slot))
            return;
        lastSaveDoneSeq = pendingSave.seq;
        lastSaveDoneSlot = pendingSave.slot;
        NetWriteSave (pendingSave.slot, pendingSave.title);
        Log ("other player saved: wrote slot %d \"%s\" here too",
            pendingSave.slot, pendingSave.title);
    }

    static void SetPauseWire (bool ready)
    {
        SDL_AtomicSet (&pauseWire, (pauseSeq << 1) | (ready ? 1 : 0));
    }

    static void PauseMessage (const char *text)
    {
        int c;
        ClearMemory ();
        CA_CacheGrChunk (STARTFONT + 1);
        for (LWMP_NONSPLIT(c))
        {
            WindowX = 0;
            WindowY = 0;
            WindowW = 320;
            WindowH = 160;          // centred over the 3D view
            Message (text);
        }
        UNCACHEGRCHUNK (STARTFONT + 1);
        VW_UpdateScreen ();
    }

    static void LocalMenu (void)
    {
        SetPauseWire (false);
        ClearMemory ();
        VW_FadeOut ();
        US_ControlPanel (sc_Escape);
        WriteConfig ();                     // keep changed controls
        SETFONTCOLOR (0, 15);
        IN_ClearKeysDown ();
        VW_FadeOut ();
        if (viewsize != 21)
            DrawPlayScreen ();
        VW_FadeIn ();
        SetPauseWire (true);
    }

    static void PauseSession (int request)
    {
        pauseSeq++;
        const int me = localIndex;
        const bool myMenu = (request >> (me * 2)) & 1;
        const bool myPause = (request >> (me * 2 + 1)) & 1;
        Log ("pause %d at frame %d (request %x)", pauseSeq, frame, request);
        int c;

        const int lastoffs = StopMusic ();
        if (myMenu)
            LocalMenu ();
        else if (myPause)
        {
            SetPauseWire (false);
            for (LWMP_NONSPLIT(c))
            {
                LatchDrawPic (20 - 4, 80 - 2 * 8, PAUSEDPIC);
            }
            VW_UpdateScreen ();
            IN_ClearKeysDown ();
            for (;;)                        // any key or button goes on
            {
                Pump ();
                Receive ();
                if (LastScan != sc_None ||
                    (IN_JoyPresent (0) && IN_JoyButtons (0)))
                    break;
                SDL_Delay (5);
            }
            IN_ClearKeysDown ();
        }
        SetPauseWire (true);

        // wait until the other side is done too
        uint32_t lastDraw = 0;
        int shown = -1;
        for (;;)
        {
            Receive ();
            DoPendingSave ();
            if (remoteResumedSeq >= pauseSeq ||
                (remotePauseSeq == pauseSeq && remotePauseReady))
                break;
            const int inMenu = remotePauseSeq == pauseSeq && !remotePauseReady;
            const uint32_t now = SDL_GetTicks ();
            if (inMenu != shown || now - lastDraw > 3000)
            {
                char text[160];
                snprintf (text, sizeof (text),
                    "PAUSED\n\nPlayer %d %s\n\nESC: your own settings",
                    2 - me, inMenu ? "is in the menu." : "paused the game.");
                PauseMessage (text);
                shown = inMenu;
                lastDraw = now;
            }
            if (now - lastRecvMs > 60000)
                Fail ("Netplay: lost the connection to the other player.");
            Pump ();
            if (Keyboard[sc_Escape])
            {
                LocalMenu ();
                shown = -1;
            }
            SDL_Delay (5);
        }

        resumedSeq = pauseSeq;
        SDL_AtomicSet (&pauseWire, 0);
        IN_ClearKeysDown ();
        if (viewsize != 21)
            DrawPlayScreen ();
        ContinueMusic (lastoffs);
        if (MousePresent && IN_IsInputGrabbed ())
            IN_CenterMouse ();
        frameBase = SDL_GetTicks () - paceFrame * (1000.0 * FRAME_TICS / 70.0);
        lastRecvMs = SDL_GetTicks ();
        SendCmds ();
        Log ("pause %d over", pauseSeq);
    }

    // Once per simulated frame, at the end of the play loop step.
    void EndFrame (void)
    {
        const int f = frame - 1;            // the frame just simulated
#ifdef NET_TEST
        if (testHash)
            fprintf (testHash, "%06d %08x\n", f, HashGame ());
        if (testFrames && frame >= testFrames)
        {
            Log ("test done: %d frames, map %d, kills %d", frame,
                gamestate.mapon, gamestate.killcount);
            Shutdown ();
            exit (0);
        }
#endif
        if (f % HASH_EVERY == 0)
        {
            const int slot = (f / HASH_EVERY) % HASHRING;
            myHash[slot] = HashGame ();
            myHashFrame[slot] = f;
            lastHash = myHash[slot];
            lastHashFrame = f;
            CheckHash (slot);
        }
        if (Keyboard[sc_F10])
            Fail ("Netplay: you left the game.");

        // Alt+Enter: switch between window and full screen (local only)
        static bool altEnterHeld = false;
        const bool altEnter = Keyboard[sc_Alt] && Keyboard[sc_Enter];
        if (altEnter && !altEnterHeld && window)
        {
            const bool full = (SDL_GetWindowFlags (window) &
                SDL_WINDOW_FULLSCREEN_DESKTOP) != 0;
            SDL_SetWindowFullscreen (window, full ? 0 : SDL_WINDOW_FULLSCREEN_DESKTOP);
        }
        altEnterHeld = altEnter;

        if (pauseRequest)
        {
            const int r = pauseRequest;
            pauseRequest = 0;
            PauseSession (r);
        }
    }
}
