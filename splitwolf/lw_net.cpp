// lw_net.cpp - two-player netplay over UDP (deterministic lockstep).
//
// Both machines run the whole game. Every frame each machine sends its
// player's input (a NetCmd, 8 bytes) for frame f + delay; a frame is only
// simulated when both players' inputs for it are there. Same inputs and a
// deterministic game give the same game on both machines. Every 35 frames
// the machines compare a hash of the game state. When they differ
// ("desync"), both games stop after the same frame, the host's game state
// is copied to the other PC and both load it ("resync").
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
#include <algorithm>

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
#ifdef NET_TEST
void CoopExitTest (void);       // lw_coop.cpp
void CoopWeaponTest (void);
#endif

namespace Net
{
    // 70 frames per second: one Wolf3D tic per frame, like the original game
    enum { PROTOCOL = 5, DEFAULT_PORT = 41500, RING = 512, MAXSEND = 64,
           HASH_EVERY = 35, HASHRING = 64, FRAME_TICS = 1 };
    enum PacketType { P_HELLO = 1, P_WELCOME, P_GO, P_CMD, P_PING, P_BYE,
                      P_PAUSE, P_SAVE, P_FILEREQ, P_FILEDATA,
                      P_SYNC, P_SYNCACK, P_START,
                      P_RSREQ, P_RSDATA, P_RSDONE };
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
    enum { MINDELAY = 2, MAXDELAY = 12 };

    // adaptive delay: each PC sets the delay of its own inputs. It does not
    // have to match the other side: every input says which frame it is for,
    // so a larger delay just repeats one input and a smaller one drops one
    // (see Exchange). Raised when the other side keeps waiting for our
    // inputs or the round trip grows, lowered slowly when all is quiet.
    static double rttAvg = 0, rttDev = 0;
    static bool rttKnown = false;
    static uint16_t stallTotal = 0;         // our short waits (sent along)
    static uint16_t remoteStallTotal = 0, lastRemoteStalls = 0;
    static int lastAdapt = 0, lastDelayChange = -100000, quietSeconds = 0;
    static int stallFloor = 0, stallFloorAt = -100000;  // a delay that was too small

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

    // resync: a hash mismatch puts NETCMD_RESYNC into our next input; at
    // the end of the frame that input belongs to, both PCs stop, the host
    // saves its game, the other PC fetches the file, and both load it
    static bool wantResync = false;         // we saw different hashes
    static bool resyncNow = false;          // resync after this frame
    static int resyncFrame = -1;            // last resync came after this
    static int resyncIgnoreUntil = -1;      // late requests for that one
    static int resyncGen = 0;               // resyncs so far (both sides)
    static int resyncDone = 0;              // we have loaded resync no.
    static int remoteResyncDone = 0;        // the other side has
    static int resyncHistory[4] = { -100000, -100000, -100000, -100000 };
    static uint8_t *rsData = NULL;          // host: the state to send
    static uint32_t rsSize = 0, rsHash = 0;
    static int rsDataGen = -1;
    static uint8_t *rsRecv = NULL;          // other side: what arrived
    static uint32_t rsRecvSize = 0, rsRecvHash = 0, rsHave = 0;
    static int rsRecvGen = -1;
    static bool rsGotData = false;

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

    // STUN server that keeps the NAT mapping of our game port open while
    // the players swap codes (routers forget idle UDP mappings after 30 s)
    static NetAddr keepServer;

    // Before the game window opens: open the game's UDP port. Unless the
    // other side's address was given on the command line, the connection
    // screen (Lobby, below) then gets our code from STUN on that same port
    // and asks for the other player's code. Using the game's own port
    // matters: many routers give every new socket a new public port, so a
    // code from another program would be wrong.
    static bool lobby = false;

    void Prepare (void)
    {
        if (role == R_NONE || codeMode)
            return;
        OpenSocket (LocalPort ());
        socketOpen = true;
        lobby = role == R_HOST ? !peerAddr[0] : !joinAddr[0];
    }

    //----------------------------------------------------------------------
    // connection screen: shows this PC's code, takes the other player's
    // code (typed or pasted), and the state of the connection

    static char myCode[64];
    static const char *myNat = "";
    static char field[48];                  // the other player's code
    static char status[120];
    static bool statusBad = false;
    static uint32_t lastKeep = 0, lastDraw = 0;
    static bool lobbyShown = false;

    static void SetStatus (bool bad, const char *fmt, ...)
    {
        va_list ap;
        va_start (ap, fmt);
        vsnprintf (status, sizeof (status), fmt, ap);
        va_end (ap);
        statusBad = bad;
        lastDraw = 0;
    }

    // text that fits: cut at the end if wider than maxw
    static void Fit (char *out, size_t size, const char *s, int maxw)
    {
        snprintf (out, size, "%s", s);
        word w, h;
        for (;;)
        {
            VW_MeasurePropString (out, &w, &h);
            const size_t n = strlen (out);
            if (w <= maxw || n == 0)
                break;
            out[n - 1] = 0;
        }
    }

    static void Center (int y, const char *s)
    {
        char t[160];
        Fit (t, sizeof (t), s, WindowW - 8);
        word w, h;
        VW_MeasurePropString (t, &w, &h);
        PrintX = WindowX + (WindowW - w) / 2;
        PrintY = y;
        US_Print (t);
    }

    static void Left (int x, int y, const char *s)
    {
        char t[160];
        Fit (t, sizeof (t), s, 310 - x);
        PrintX = x;
        PrintY = y;
        US_Print (t);
    }

    static void DrawLobby (void)
    {
        int c;
        CA_CacheGrChunk (STARTFONT);
        CA_CacheGrChunk (STARTFONT + 1);
        for (LWMP_NONSPLIT(c))
        {
            VWB_Bar (0, 0, 320, 200, BORDCOLOR);
            DrawWindow (10, 8, 300, 184, BKGDCOLOR);
            fontnumber = 1;
            WindowX = 10;
            WindowW = 300;

            SETFONTCOLOR (READHCOLOR, BKGDCOLOR);
            Center (14, "ONLINE CO-OP");
            fontnumber = 0;                     // the small font from here
            SETFONTCOLOR (TEXTCOLOR, BKGDCOLOR);
            Center (30, role == R_HOST ? "You start the game (player 1)"
                                       : "You join the game (player 2)");

            Left (22, 48, "Your code:");
            SETFONTCOLOR (HIGHLIGHT, BKGDCOLOR);
            fontnumber = 1;
            Left (94, 46, myCode[0] ? myCode : "-");
            fontnumber = 0;
            SETFONTCOLOR (TEXTCOLOR, BKGDCOLOR);
            Left (22, 60, myCode[0] ? "Send it to your friend. It is copied,"
                                    : "No answer from the internet:");
            Left (22, 70, myCode[0] ? "Ctrl+C copies it again."
                                    : "LAN or port forwarding only.");
            if (myNat[0])
            {
                char nat[48];
                snprintf (nat, sizeof (nat), "Network check: %.30s", myNat);
                char *sp = strchr (nat + 15, ' ');     // first word only
                if (sp) *sp = 0;
                Left (22, 82, nat);
            }

            Left (22, 100, role == R_HOST ? "Your friend's code:"
                                          : "The host's code:");
            VWB_Bar (22, 111, 276, 18, BORD2COLOR);
            VWB_Bar (23, 112, 274, 16, 0);
            SETFONTCOLOR (HIGHLIGHT, 0);
            fontnumber = 1;
            Left (27, 114, field);
            if ((SDL_GetTicks () / 400) & 1)
                VWB_Bar (PrintX + 1, 114, 2, 11, HIGHLIGHT);  // cursor
            fontnumber = 0;
            SETFONTCOLOR (TEXTCOLOR, BKGDCOLOR);
            Left (22, 134, "Ctrl+V: paste    Enter: connect");

            SETFONTCOLOR (statusBad ? 0x28 : READHCOLOR, BKGDCOLOR);
            Center (152, status);
            SETFONTCOLOR (TEXTCOLOR, BKGDCOLOR);
            Center (174, "Esc or F10: quit");
        }
        VW_UpdateScreen ();
        if (screenfaded)
            VW_FadeIn ();
        lobbyShown = true;
    }

    static void AddChars (const char *s)
    {
        size_t n = strlen (field);
        for (; *s && n < sizeof (field) - 1; s++)
        {
            char ch = *s;
            if (ch == ' ' || ch == ',' || ch == ';')
                ch = ':';
            if ((ch >= '0' && ch <= '9') || ch == '.' || ch == ':' ||
                ch == '-' || (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z'))
                field[n++] = ch;
        }
        field[n] = 0;
    }

    // Window events and typing while the connection screen is up. Returns
    // true when Enter was pressed on a code that can be read.
    static bool LobbyPump (void)
    {
        bool submit = false;
#ifdef NET_TEST
        // tests: NETT_CODE="ms@code" types the code and presses Enter
        static const char *testCode = getenv ("NETT_CODE");
        static bool testTyped = false;
        if (testCode && !testTyped && strchr (testCode, '@') &&
            (int) SDL_GetTicks () >= atoi (testCode))
        {
            field[0] = 0;
            AddChars (strchr (testCode, '@') + 1);
            testTyped = true;
            submit = true;
        }
#endif
        SDL_Event ev;
        while (SDL_PollEvent (&ev))
        {
            switch (ev.type)
            {
                case SDL_QUIT:
                    Quit ("Netplay: you left the session.");
                    break;
                case SDL_TEXTINPUT:
                    AddChars (ev.text.text);
                    lastDraw = 0;
                    break;
                case SDL_KEYDOWN:
                {
                    const SDL_Keycode k = ev.key.keysym.sym;
                    const bool ctrl = (ev.key.keysym.mod & KMOD_CTRL) != 0;
                    if (k == SDLK_ESCAPE || k == SDLK_F10)
                        Quit ("Netplay: you left the session.");
                    else if (k == SDLK_BACKSPACE && field[0])
                        field[strlen (field) - 1] = 0;
                    else if (ctrl && k == SDLK_v && SDL_HasClipboardText ())
                    {
                        char *clip = SDL_GetClipboardText ();
                        field[0] = 0;
                        if (clip)
                        {
                            char *p = clip;                 // first line only
                            while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n')
                                p++;
                            char *e = p;
                            while (*e && *e != '\r' && *e != '\n')
                                e++;
                            *e = 0;
                            while (e > p && (e[-1] == ' ' || e[-1] == '\t'))
                                *--e = 0;
                            AddChars (p);
                            SDL_free (clip);
                        }
                    }
                    else if (ctrl && k == SDLK_c && myCode[0])
                    {
                        SDL_SetClipboardText (myCode);
                        SetStatus (false, "Your code is copied.");
                    }
                    else if (k == SDLK_RETURN || k == SDLK_KP_ENTER)
                    {
                        NetAddr test;
                        if (!field[0])
                            SetStatus (true, "Type or paste the code first.");
                        else if (!strchr (field, ':'))
                            SetStatus (true, "The code needs the port too "
                                "(like 85.107.92.172:23132).");
                        else if (!Resolve (field, DEFAULT_PORT, test))
                            SetStatus (true, "That is not a code (example: "
                                "85.107.92.172:23132).");
                        else
                            submit = true;
                    }
                    lastDraw = 0;
                    break;
                }
                case SDL_WINDOWEVENT:
                    lastDraw = 0;
                    break;
                default:
                    break;
            }
        }
        const uint32_t now = SDL_GetTicks ();
        // keep this port's mapping in the router alive while we wait
        if (myCode[0] && now - lastKeep > 10000)
        {
            uint8_t req[20];
            memset (req, 0, sizeof (req));
            req[1] = 0x01;
            req[4] = 0x21; req[5] = 0x12; req[6] = 0xA4; req[7] = 0x42;
            req[8] = (uint8_t) now;
            NS_Send (req, sizeof (req), keepServer);
            lastKeep = now;
        }
        if (now - lastDraw > 200)
        {
            DrawLobby ();
            lastDraw = now;
        }
        return submit;
    }

    // Our code first: the screen comes up, then STUN (a second or two).
    static void LobbyStart (void)
    {
        if (!lobby)
            return;
        SDL_StartTextInput ();
        myCode[0] = 0;
        SetStatus (false, "Getting your code ...");
        DrawLobby ();
        GetCode (myCode, sizeof (myCode), &myNat, &keepServer);
        WriteCodeFile (myCode, myNat);
        if (myCode[0])
        {
            SDL_SetClipboardText (myCode);
            Log ("my code %s (NAT %s)", myCode, myNat);
            SetStatus (false, role == R_HOST ?
                "Paste your friend's code and press Enter." :
                "Paste the host's code and press Enter.");
        }
        else
        {
            Log ("no code: %s", myNat);
            SetStatus (true, "No answer from the internet (firewall?).");
        }
        lastKeep = SDL_GetTicks ();
    }

    static void LobbyEnd (void)
    {
        if (!lobby)
            return;
        SDL_StopTextInput ();
        lobby = false;
    }

    // keeps the screen and the window alive in the connection loops
    static bool ConnPump (void)
    {
        if (lobby)
            return LobbyPump ();
        Pump ();
        return false;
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
            if (delay > MAXDELAY) delay = MAXDELAY;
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
        uint8_t coop[3];                    // co-op rules (lw_coop.cpp)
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
        for (int k = 0; k < 3; k++)
            b.u8 (s.coop[k]);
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
        for (int k = 0; k < 3; k++)
            s.coop[k] = r.u8 ();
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
        Coop::Set (s.coop);
        Log ("settings: level %d, difficulty %d, mode %d, viewsize %d, "
            "delay %d, seed %u", s.tedlevel, s.difficulty, s.gamemode,
            s.viewsize, s.delay, (unsigned) s.seed);
        Log ("co-op rules %s", Coop::Describe ());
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
        Coop::Get (s.coop);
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
        const uint32_t waitStart = SDL_GetTicks ();
        uint32_t punchStart = waitStart;
        for (;;)
        {
            if (ConnPump ())                    // a code was entered
            {
                if (Resolve (field, DEFAULT_PORT, punch))
                {
                    snprintf (peerAddr, sizeof (peerAddr), "%s", field);
                    punching = true;
                    punchStart = SDL_GetTicks ();
                    Log ("sending to player 2's code %s (hole punching)",
                        AddrStr (punch));
                }
            }
            if (lobby && !welcomed && punching)
            {
                const unsigned secs = (SDL_GetTicks () - punchStart) / 1000;
                if (secs < 20)
                    SetStatus (false, "Connecting to your friend ... %u s", secs);
                else
                    SetStatus (true, "No answer yet (%u s). Check both codes.", secs);
            }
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
                        if (lobby)
                            SetStatus (false, "Your friend is here. Starting ...");
                        peer = from;
                        welcomed = true;
                    }
                    else
                    {
                        Log ("refused %s: status %d", AddrStr (from), status);
                        if (lobby)
                            SetStatus (true, status == WS_DATA ?
                                "Your friend has different game files." :
                                "Your friend has another version of the game.");
                    }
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
            ConnPump ();
            if (lobby)
                SetStatus (false, "Getting the host's save ... %u%%",
                    (unsigned) ((uint64_t) have * 100 / loadSize));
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
        if (lobby)                              // wait for the host's code
        {
            while (!ConnPump ())
                SDL_Delay (10);
            snprintf (joinAddr, sizeof (joinAddr), "%s", field);
            port = DEFAULT_PORT;
        }
        if (!Resolve (joinAddr, port, peer))
            Quit ("Netplay: cannot read the host's code \"%s\"", joinAddr);

        const uint32_t build = BuildId (), data = DataHash ();
        Log ("joining %s (build %08x, data %08x)", AddrStr (peer),
            (unsigned) build, (unsigned) data);

        uint32_t start = SDL_GetTicks (), lastHello = 0;
        for (;;)
        {
            if (ConnPump ())                    // a corrected code
            {
                NetAddr again;
                if (Resolve (field, DEFAULT_PORT, again))
                {
                    peer = again;
                    start = SDL_GetTicks ();
                    lastHello = 0;
                    Log ("joining %s instead", AddrStr (peer));
                }
            }
            uint32_t now = SDL_GetTicks ();
            Title ("Connecting to %s ... %us (F10 = quit)", AddrStr (peer),
                (unsigned) ((now - start) / 1000));
            if (lobby)
            {
                const unsigned secs = (now - start) / 1000;
                if (secs < 20)
                    SetStatus (false, "Connecting to the host ... %u s", secs);
                else
                    SetStatus (true, "No answer yet (%u s). Check both codes.", secs);
            }
            if (now - start > (lobby ? 300000u : 120000u))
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
                rttAvg = rtt;
                rttKnown = true;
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
        LobbyStart ();                  // connection screen (no codes given)
        if (role == R_HOST)
            HostWait ();
        else
            JoinConnect ();
        if (lobby)
        {
            SetStatus (false, "Connected. Starting ...");
            DrawLobby ();
        }
        PickDelay ();
        LobbyEnd ();
        IN_ClearKeysDown ();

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
            && myHash[slot] != peerHash[slot] && myHashFrame[slot] > resyncFrame)
        {
            Log ("out of sync at frame %d (%08x / %08x): asking for a resync",
                myHashFrame[slot], (unsigned) myHash[slot],
                (unsigned) peerHash[slot]);
            wantResync = true;
            myHashFrame[slot] = -1;             // report it once
        }
    }

#ifdef NET_TEST
    // tests: NETT_LAG=ms holds our input packets back that long (one way),
    // NETT_JITTER=ms adds up to that much at random
    struct LagPacket { uint32_t at; Buf b; };
    static LagPacket lagQueue[256];
    static int lagHead = 0, lagTail = 0;
    static void FlushLag (void)
    {
        const uint32_t now = SDL_GetTicks ();
        while (lagHead != lagTail && (int32_t) (now - lagQueue[lagHead].at) >= 0)
        {
            Send (lagQueue[lagHead].b);
            lagHead = (lagHead + 1) % 256;
        }
    }
    static bool LagSend (const Buf &b)
    {
        static const int lag = getenv ("NETT_LAG") ? atoi (getenv ("NETT_LAG")) : 0;
        static const int jitter = getenv ("NETT_JITTER") ? atoi (getenv ("NETT_JITTER")) : 0;
        if (!lag && !jitter)
            return false;
        if ((lagTail + 1) % 256 == lagHead)
            return true;                        // full: drop (like loss)
        lagQueue[lagTail].at = SDL_GetTicks () + lag + (jitter ? rand () % (jitter + 1) : 0);
        lagQueue[lagTail].b = b;
        lagTail = (lagTail + 1) % 256;
        FlushLag ();
        return true;
    }
#endif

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
        b.u32 ((uint32_t) resyncDone);
        b.u16 (stallTotal);
#ifdef NET_TEST
        if (LagSend (b))
            return;
#endif
        Send (b);
    }

    // host: up to 8 KB of the resync state from offset off
    static void SendResyncData (int gen, uint32_t off)
    {
        if (role != R_HOST || gen != rsDataGen || !rsData)
            return;
        for (int k = 0; k < 8 && off < rsSize; k++)
        {
            const uint32_t len = rsSize - off < FILECHUNK ? rsSize - off : FILECHUNK;
            Buf d;
            Start (d, P_RSDATA);
            d.u32 ((uint32_t) gen);
            d.u32 (rsSize);
            d.u32 (rsHash);
            d.u32 (off);
            d.u16 ((uint16_t) len);
            memcpy (d.d + d.n, rsData + off, len);
            d.n += len;
            Send (d);
            off += len;
        }
    }

    static void Receive (void)
    {
#ifdef NET_TEST
        FlushLag ();
#endif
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
            if (type == P_RSREQ)
            {
                const int gen = (int) r.u32 ();
                const uint32_t off = r.u32 ();
                if (!r.bad)
                    SendResyncData (gen, off);
                continue;
            }
            if (type == P_RSDATA)
            {
                const int gen = (int) r.u32 ();
                const uint32_t size = r.u32 (), hash = r.u32 (), off = r.u32 ();
                const uint32_t len = r.u16 ();
                if (r.bad || role != R_JOIN || gen != rsRecvGen ||
                    r.p + (int) len > n || size == 0 || size > 16 * 1024 * 1024)
                    continue;
                if (!rsRecv || rsRecvSize != size)
                {
                    free (rsRecv);
                    rsRecv = (uint8_t *) malloc (size);
                    rsRecvSize = size;
                    rsHave = 0;
                }
                rsRecvHash = hash;
                if (off == rsHave && off + len <= size)
                {
                    memcpy (rsRecv + off, pk + r.p, len);
                    rsHave += len;
                }
                rsGotData = true;
                continue;
            }
            if (type == P_RSDONE)
            {
                const int gen = (int) r.u32 ();
                if (!r.bad && gen > remoteResyncDone)
                    remoteResyncDone = gen;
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
                    if (rtt < 1000)             // not a pause or a level end
                    {
                        if (!rttKnown)
                        {
                            rttAvg = rtt;
                            rttKnown = true;
                        }
                        const double d = rtt - rttAvg;
                        rttAvg += d * 0.1;
                        rttDev += ((d < 0 ? -d : d) - rttDev) * 0.1;
                    }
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
            if (!r.bad && hf >= 0 && hf > resyncFrame)
            {
                int slot = (hf / HASH_EVERY) % HASHRING;
                peerHashFrame[slot] = hf;
                peerHash[slot] = h;
                CheckHash (slot);
            }
            int rs = (int) r.u32 ();
            if (!r.bad && rs > remoteResumedSeq)
                remoteResumedSeq = rs;
            int rd = (int) r.u32 ();
            if (!r.bad && rd > remoteResyncDone)
                remoteResyncDone = rd;
            const uint16_t st = r.u16 ();
            if (!r.bad)
                remoteStallTotal = st;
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
    // once a second: our input delay from the round trip and from how
    // often the other side had to wait for our inputs
    static void AdaptDelay (void)
    {
        if (delayGiven || frame - lastAdapt < 70)
            return;
        lastAdapt = frame;
        const int peerStalls = (uint16_t) (remoteStallTotal - lastRemoteStalls);
        lastRemoteStalls = remoteStallTotal;
        quietSeconds = peerStalls == 0 ? quietSeconds + 1 : 0;
        if (!rttKnown)
            return;
        // half the round trip (our input's way there) plus its jitter
        const double frameMs = 1000.0 * FRAME_TICS / 70.0;
        int want = (int) ((rttAvg / 2.0 + rttDev + 5.0) / frameMs + 0.999);
        if (want < MINDELAY) want = MINDELAY;
        if (want > MAXDELAY) want = MAXDELAY;
        // a delay at which the other side kept waiting is not tried again
        // for a minute
        const int floor = frame - stallFloorAt < 70 * 60 ? stallFloor : MINDELAY;
        const char *why = NULL;
        int next = delay;
        if (delay < MAXDELAY && frame - lastDelayChange >= 140 && peerStalls >= 3)
        {
            next = delay + 1;
            why = "the other side waited";
            stallFloor = next;
            stallFloorAt = frame;
        }
        else if (delay < MAXDELAY && frame - lastDelayChange >= 140 && want > delay)
        {
            next = delay + 1;
            why = "round trip grew";
        }
        // lower only with room to spare (12 ms), so it does not swing
        // between two values
        else if (delay > std::max ((int) ((rttAvg / 2.0 + rttDev + 17.0) / frameMs + 0.999),
            floor) && delay > MINDELAY && quietSeconds >= 10 &&
            frame - lastDelayChange >= 700)
        {
            next = delay - 1;
            why = "quiet";
        }
        if (why)
        {
            Log ("delay %d -> %d frames (%s; rtt %.0f ms +- %.0f, other side "
                "waited %d times in the last second)", delay, next, why,
                rttAvg, rttDev, peerStalls);
            delay = next;
            lastDelayChange = frame;
        }
    }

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
        if (wantResync)                 // both games stop at that frame
        {
            mine.buttons |= NETCMD_RESYNC;
            wantResync = false;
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
        if (waited > 8 && waited < 300)     // longer: a menu or a level end
            stallTotal++;
        AdaptDelay ();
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
            if (cmd.buttons & NETCMD_RESYNC)
            {
                // a request that left before the last resync was done is
                // for that one (both sides decide this the same way)
                if (frame > resyncIgnoreUntil)
                    resyncNow = true;
                cmd.buttons &= ~NETCMD_RESYNC;
            }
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

    // --loadslot N without netplay (split screen): the save to start from
    int LocalLoadSlot (void)
    {
        return role == R_NONE ? loadSlot : -1;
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

    //----------------------------------------------------------------------
    // resync

    // Both PCs, after the same frame: the host saves its game (plus the
    // few things a save does not hold), the other PC fetches the file, and
    // both load it. Then the game restarts the level from the loaded state
    // (or goes on to the intermission, if the host had just finished it).
    static void ResyncSession (void)
    {
        const int f = frame - 1;
        resyncGen++;
        const int gen = resyncGen;
        Log ("resync %d after frame %d", gen, f);

        // the same problem again and again: give up (same on both PCs)
        for (int k = 3; k > 0; k--)
            resyncHistory[k] = resyncHistory[k - 1];
        resyncHistory[0] = f;
        if (resyncHistory[3] > f - 70 * 60)
            Fail ("Netplay: the two games keep going out of sync (4 times "
                "in a minute).\nPlease send net-log.txt from both PCs.");

        const int lastoffs = StopMusic ();
        (void) lastoffs;
        PauseMessage ("RESYNC\n\nThe two games went out of sync.\n"
            "Copying the host's game ...");

        static const char *path = "net-resync.sav";
        const uint32_t start = SDL_GetTicks ();
        if (role == R_HOST)
        {
            // title area of the save: our state that a save does not keep
            char head[32];
            memset (head, 0, sizeof (head));
            head[0] = 'R';
            head[1] = (char) playstate;
#ifdef SPEAR
            head[2] = spearflag ? 1 : 0;
#endif
            head[4] = (char) levelcompletedby;
            FILE *file = fopen (path, "wb");
            if (!file)
                Fail ("Netplay: cannot write %s.", path);
            fwrite (head, 32, 1, file);
            SaveTheGame (file, 0, 0);
            fclose (file);
            file = fopen (path, "rb");
            if (!file)
                Fail ("Netplay: cannot read %s.", path);
            fseek (file, 0, SEEK_END);
            const long n = ftell (file);
            fseek (file, 0, SEEK_SET);
            free (rsData);
            rsData = (uint8_t *) malloc (n > 0 ? n : 1);
            rsSize = (uint32_t) fread (rsData, 1, n, file);
            fclose (file);
            rsHash = Fnv (2166136261u, rsData, rsSize);
            rsDataGen = gen;
            Log ("resync %d: sending %u bytes", gen, (unsigned) rsSize);
            while (remoteResyncDone < gen)
            {
                Pump ();
                Receive ();
                if (SDL_GetTicks () - start > 60000)
                    Fail ("Netplay: the other player did not get the game "
                        "state (resync).");
                SDL_Delay (2);
            }
        }
        else
        {
            rsRecvGen = gen;
            rsHave = 0;
            rsRecvSize = 0;
            uint32_t lastAsk = 0;
            for (;;)
            {
                Pump ();
                rsGotData = false;
                Receive ();
                if (rsRecvSize && rsHave >= rsRecvSize)
                    break;
                const uint32_t now = SDL_GetTicks ();
                if (now - start > 60000)
                    Fail ("Netplay: could not get the host's game state "
                        "(resync).");
                if (rsGotData || now - lastAsk > 40)
                {
                    Buf q;
                    Start (q, P_RSREQ);
                    q.u32 ((uint32_t) gen);
                    q.u32 (rsHave);
                    Send (q);
                    lastAsk = now;
                }
                SDL_Delay (1);
            }
            if (Fnv (2166136261u, rsRecv, rsRecvSize) != rsRecvHash)
                Fail ("Netplay: the host's game state arrived damaged.");
            FILE *file = fopen (path, "wb");
            if (!file || fwrite (rsRecv, 1, rsRecvSize, file) != rsRecvSize)
                Fail ("Netplay: cannot write %s.", path);
            fclose (file);
            Log ("resync %d: got %u bytes", gen, (unsigned) rsRecvSize);
        }

        // both: load the same file
        FILE *file = fopen (path, "rb");
        if (!file)
            Fail ("Netplay: cannot read %s.", path);
        char head[32];
        if (fread (head, 32, 1, file) != 1 || head[0] != 'R')
            Fail ("Netplay: %s is damaged.", path);
        loadedgame = true;
        LoadTheGame (file, 0, 0);
        fclose (file);

        // what a save does not hold: the same values on both PCs
        int c;
        for (LWMP_REPEAT(c))
        {
            LastAttacker_mp = NULL;
            facetimes_mp = 0;
            facecount_mp = 0;
            thrustspeed_mp = 0;
        }
        killerobj = NULL;
        levelcompletedby = head[4];
#ifdef SPEAR
        spearflag = head[2] != 0;
#endif
        const exit_t hostState = (exit_t) head[1];
        if (hostState == ex_completed || hostState == ex_secretlevel ||
            hostState == ex_victorious || hostState == ex_died)
        {
            playstate = hostState;      // the host had just finished the
            loadedgame = false;         // level (or died): go on from there
        }
        else
            playstate = ex_abort;       // restart the level from the state

        if (role == R_JOIN)
        {
            resyncDone = gen;
            for (int k = 0; k < 3; k++)
            {
                Buf b;
                Start (b, P_RSDONE);
                b.u32 ((uint32_t) gen);
                Send (b);
            }
        }
        else
            resyncDone = gen;

        // hashes from before the resync mean nothing now
        for (int k = 0; k < HASHRING; k++)
            myHashFrame[k] = peerHashFrame[k] = -1;
        lastHashFrame = -1;
        resyncFrame = f;
        // a request sent before this resync was done lands at most the
        // largest input delay later (each side has its own delay now)
        resyncIgnoreUntil = f + MAXDELAY + 1;
        wantResync = false;
        IN_ClearKeysDown ();
        frameBase = SDL_GetTicks () - paceFrame * (1000.0 * FRAME_TICS / 70.0);
        lastRecvMs = SDL_GetTicks ();
        Log ("resync %d done (%u ms)", gen, (unsigned) (SDL_GetTicks () - start));
    }

    // Once per simulated frame, at the end of the play loop step.
    void EndFrame (void)
    {
        const int f = frame - 1;            // the frame just simulated
#ifdef NET_TEST
        // tests: spoil this PC's game at one frame (the resync repairs it)
        static const int desyncAt = getenv ("NETT_DESYNC") ?
            atoi (getenv ("NETT_DESYNC")) : -1;
        if (f == desyncAt)
        {
            Log ("test: spoiling the game state at frame %d", f);
            int c;
            for (LWMP_REPEAT(c))
                gamestate.health_mp -= 7;
            for (objtype *ob = objlist; ob; ob = ob->next)
                if (ob->obclass != playerobj)
                {
                    ob->x += 3000;
                    break;
                }
        }
        static const int exitTestAt = getenv ("NETT_EXITTEST") ?
            atoi (getenv ("NETT_EXITTEST")) : -1;
        if (f == exitTestAt)
            ::CoopExitTest ();
        static const int weaponTestAt = getenv ("NETT_WEAPONTEST") ?
            atoi (getenv ("NETT_WEAPONTEST")) : -1;
        if (f == weaponTestAt)
            ::CoopWeaponTest ();
        if (testHash)
            fprintf (testHash, "%06d %08x\n", f, HashGame ());
        if (testFrames && frame >= testFrames)
        {
            Log ("test done: %d frames, map %d, kills %d of %d", frame,
                gamestate.mapon, gamestate.killcount, gamestate.killtotal);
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

        if (resyncNow)
        {
            resyncNow = false;
            ResyncSession ();
            return;                 // a pause request waits for next frame
        }
        if (pauseRequest)
        {
            const int r = pauseRequest;
            pauseRequest = 0;
            PauseSession (r);
        }
    }
}
