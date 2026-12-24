/*
 * Wolf3D-Coop launcher (Windows).
 *
 * One window to start everything: pick the game (Wolfenstein 3D, Spear of
 * Destiny, its mission packs, other games and data-only mods), how to play
 * (split screen on this PC, online host, online join), where to start and
 * the co-op rules, then Play. It starts the right SplitWolf .exe with the
 * right options in the right folder.
 *
 * Folder layout next to the launcher:
 *   games\<folder>\game.ini   which games that folder holds (see below)
 *   games\<folder>\...        the .exe files, SDL2 DLLs, lwmp\ and the data
 *   mods\<name>\              a data-only mod: its VSWAP/GAMEMAPS/... files
 *                             (missing files are copied from the base game)
 *
 * game.ini: one section per game, for example
 *   [Spear of Destiny]
 *   exe=splitwolf-sod.exe     program in this folder
 *   args=                     extra options (e.g. --mission 2)
 *   ext=sod                   data file extension (saves use it too)
 *   check=VSWAP.SOD           listed only if this file is there
 *   episodes=1                episodes to offer, maps per episode
 *   maps=21
 *   episode1=...              episode names (optional)
 *   group=missionpacks        shown under "Mission packs"
 *   order=2                   position in the list
 *   modbase=1                 mods with this data extension use this game
 *
 * Build: tools/build-launcher.sh (zig, no other libraries).
 */

#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <commctrl.h>
#include <shellapi.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#define APPNAME L"Wolfenstein 3D Co-op"
#define MAXENTRY 48
#define WM_APP_GAMEEXIT (WM_APP + 1)

/* ------------------------------------------------------------------------ */
/* strings */

enum
{
    S_GAME, S_MISSION, S_MOD, S_MISSIONGROUP, S_MODGROUP, S_HOW, S_SPLIT,
    S_PLAYERS, S_HOST, S_JOIN, S_START, S_STARTFROM, S_NEWGAME, S_MENU,
    S_SAVE, S_EPISODE, S_MAP, S_DIFF, S_RULES, S_PROFILE, S_SUMMARY,
    S_WEAPONSTAY, S_TEAMEXIT, S_FULLSCREEN, S_PLAY, S_CLOSE, S_HOSTDECIDES,
    S_HELPSPLIT, S_HELPHOST, S_HELPJOIN, S_NOGAMES, S_LASTERROR, S_NOSTART,
    S_SECRET, S_COPYFAIL, S_GAMEEND, S_COUNT
};

static const wchar_t *strTR[S_COUNT] =
{
    L"Oyun:", L"Görev paketi:", L"Mod:", L"Görev paketleri (Spear of Destiny)",
    L"Modlar", L"Nasıl oynanacak", L"Bu bilgisayarda (bölünmüş ekran)",
    L"Oyuncu:", L"İnternette: oyunu ben açıyorum (host)",
    L"İnternette: arkadaşımın oyununa katılıyorum", L"Başlangıç", L"Başla:",
    L"Yeni oyun", L"Oyunun kendi menüsü (kayıt yükleme vb.)",
    L"Kayıt %d: %hs", L"Bölüm:", L"Harita:", L"Zorluk:", L"Co-op kuralları",
    L"Profil:",
    L"%d kişide: düşman canı ×%ls · boss canı ×%ls · düşen mermi ×%ls · ayakta duran düşman sayısı ×%ls",
    L"Silahlar yerde kalsın (herkes her silahı bir kez alır)",
    L"Bölüm çıkışı: yaşayan herkes asansörün yanında olmalı",
    L"Tam ekran", L"Başlat", L"Kapat",
    L"Bölümü, zorluğu ve kuralları host seçer; aynı oyunu seçmeniz yeter.",
    L"Her oyuncu kendi klavyesi/gamepad'iyle oynar. Oyunda: ESC menü, Tab harita, H gizli duvarlar.",
    L"Oyun açılınca kodun ekranda (panoya da kopyalanır): arkadaşına gönder, onunkini Ctrl+V ile yapıştırıp Enter. Oyunda: ESC menü (ikiniz de durur), Tab harita, F10 çıkış.",
    L"Oyun açılınca host'un kodunu Ctrl+V ile yapıştırıp Enter'a bas; kendi kodunu da ona gönder. Oyunda: ESC menü, Tab harita, F10 çıkış.",
    L"Oyun bulunamadı: 'games' klasöründe oyun yok.",
    L"Son oyun bir hatayla kapandı: %ls",
    L"Oyun başlatılamadı: %ls",
    L"Gizli", L"Mod için eksik dosyalar kopyalanamadı.",
    L"Oyun hemen kapandı (çıkış kodu %lu). Oyun klasöründeki last-error.txt ve net-log.txt dosyalarına bak."
};

static const wchar_t *strEN[S_COUNT] =
{
    L"Game:", L"Mission pack:", L"Mod:", L"Mission packs (Spear of Destiny)",
    L"Mods", L"How to play", L"On this PC (split screen)", L"Players:",
    L"Online: I start the game (host)", L"Online: I join my friend's game",
    L"Start", L"Start:", L"New game", L"The game's own menu (load a save etc.)",
    L"Save %d: %hs", L"Episode:", L"Map:", L"Difficulty:", L"Co-op rules",
    L"Profile:",
    L"%d players: enemy HP ×%ls · boss HP ×%ls · dropped ammo ×%ls · number of standing enemies ×%ls",
    L"Weapons stay on the floor (everyone takes each one once)",
    L"Level exit: every living player must be at the exit",
    L"Full screen", L"Play", L"Close",
    L"The host picks level, difficulty and rules; just pick the same game.",
    L"Every player uses their own keyboard/gamepad. In the game: ESC menu, Tab map, H secret walls.",
    L"When the game opens, your code is on the screen (and copied): send it to your friend, paste theirs with Ctrl+V and press Enter. In the game: ESC menu (pauses both), Tab map, F10 quit.",
    L"When the game opens, paste the host's code with Ctrl+V and press Enter; send your code to the host. In the game: ESC menu, Tab map, F10 quit.",
    L"No games found in the 'games' folder.",
    L"The last game ended with an error: %ls",
    L"Could not start the game: %ls",
    L"Secret", L"Could not copy the missing files for the mod.",
    L"The game closed at once (exit code %lu). See last-error.txt and net-log.txt in the game folder."
};

static int lang = 0;                    /* 0 Turkish, 1 English */
static const wchar_t *T (int id) { return (lang ? strEN : strTR)[id]; }

static const wchar_t *profileTR[4] = { L"Klasik (SplitWolf'un kendi ayarı)",
    L"Hafif", L"Dengeli (önerilen)", L"Zor" };
static const wchar_t *profileEN[4] = { L"Classic (SplitWolf's own)",
    L"Light", L"Balanced (recommended)", L"Hard" };
static const char *profileArg[4] = { "classic", "light", "balanced", "hard" };
/* per extra player, as in lw_coop.cpp: enemy hp, boss hp, drops, copies */
static const int profileNum[4][4] =
{
    { 0, 75, 0, 100 }, { 25, 100, 25, 115 }, { 50, 150, 50, 130 },
    { 100, 200, 100, 150 }
};

static const wchar_t *diffTR[4] = { L"Can I play, Daddy? (çok kolay)",
    L"Don't hurt me. (kolay)", L"Bring 'em on! (normal)",
    L"I am Death incarnate! (zor)" };
static const wchar_t *diffEN[4] = { L"Can I play, Daddy?", L"Don't hurt me.",
    L"Bring 'em on!", L"I am Death incarnate!" };
static const char *diffArg[4] = { "--baby", "--easy", "--normal", "--hard" };

/* ------------------------------------------------------------------------ */
/* games */

typedef struct
{
    wchar_t name[64];
    wchar_t section[64];        /* game.ini section (or mod folder name) */
    int group;                  /* 0 own entry, 1 mission packs, 2 mods */
    int order;
    wchar_t dir[MAX_PATH];      /* working folder (data, saves) */
    wchar_t exe[MAX_PATH];      /* full path */
    wchar_t args[128];
    wchar_t ext[8];
    wchar_t lwmp[MAX_PATH];     /* --splitdatadir for mods, else empty */
    wchar_t base[MAX_PATH];     /* mods: the base game folder */
    int episodes, maps;
    wchar_t epname[6][64];
    int modbase;
} Entry;

static Entry entries[MAXENTRY];
static int numEntries = 0;
static wchar_t root[MAX_PATH];

/* top combo: an entry or a group (1 mission packs, 2 mods) */
typedef struct { int entry; int group; } TopItem;
static TopItem top[MAXENTRY];
static int numTop = 0;

static int FileExists (const wchar_t *p)
{
    DWORD a = GetFileAttributesW (p);
    return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
}

static void ReadGameIni (const wchar_t *dir)
{
    wchar_t ini[MAX_PATH], names[4096];
    swprintf (ini, MAX_PATH, L"%ls\\game.ini", dir);
    if (!FileExists (ini))
        return;
    DWORD n = GetPrivateProfileSectionNamesW (names, 4096, ini);
    for (wchar_t *s = names; n && *s && numEntries < MAXENTRY; s += wcslen (s) + 1)
    {
        Entry *e = &entries[numEntries];
        memset (e, 0, sizeof (*e));
        wchar_t v[MAX_PATH], path[MAX_PATH];
        GetPrivateProfileStringW (s, L"check", L"", v, MAX_PATH, ini);
        if (v[0])
        {
            swprintf (path, MAX_PATH, L"%ls\\%ls", dir, v);
            if (!FileExists (path))
                continue;
        }
        GetPrivateProfileStringW (s, L"exe", L"", v, MAX_PATH, ini);
        swprintf (e->exe, MAX_PATH, L"%ls\\%ls", dir, v);
        if (!v[0] || !FileExists (e->exe))
            continue;
        wcsncpy (e->name, s, 63);
        wcsncpy (e->section, s, 63);
        wcsncpy (e->dir, dir, MAX_PATH - 1);
        GetPrivateProfileStringW (s, L"args", L"", e->args, 128, ini);
        GetPrivateProfileStringW (s, L"ext", L"wl6", e->ext, 8, ini);
        GetPrivateProfileStringW (s, L"group", L"", v, MAX_PATH, ini);
        e->group = !_wcsicmp (v, L"missionpacks") ? 1 : 0;
        e->order = GetPrivateProfileIntW (s, L"order", 50, ini);
        e->episodes = GetPrivateProfileIntW (s, L"episodes", 1, ini);
        e->maps = GetPrivateProfileIntW (s, L"maps", 10, ini);
        if (e->episodes < 1) e->episodes = 1;
        if (e->episodes > 6) e->episodes = 6;
        if (e->maps < 1) e->maps = 1;
        if (e->maps > 60) e->maps = 60;
        e->modbase = GetPrivateProfileIntW (s, L"modbase", 0, ini);
        for (int k = 0; k < 6; k++)
        {
            wchar_t key[16];
            swprintf (key, 16, L"episode%d", k + 1);
            GetPrivateProfileStringW (s, key, L"", e->epname[k], 64, ini);
        }
        numEntries++;
    }
}

/* data-only mods: mods\<name>\ with VSWAP.<ext> of a game marked modbase */
static void FindMods (void)
{
    wchar_t pat[MAX_PATH];
    swprintf (pat, MAX_PATH, L"%ls\\mods\\*", root);
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW (pat, &fd);
    if (h == INVALID_HANDLE_VALUE)
        return;
    const int baseCount = numEntries;
    do
    {
        if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || fd.cFileName[0] == L'.')
            continue;
        for (int b = 0; b < baseCount && numEntries < MAXENTRY; b++)
        {
            const Entry *base = &entries[b];
            if (!base->modbase)
                continue;
            wchar_t dir[MAX_PATH], check[MAX_PATH];
            swprintf (dir, MAX_PATH, L"%ls\\mods\\%ls", root, fd.cFileName);
            swprintf (check, MAX_PATH, L"%ls\\VSWAP.%ls", dir, base->ext);
            wchar_t check2[MAX_PATH];
            swprintf (check2, MAX_PATH, L"%ls\\GAMEMAPS.%ls", dir, base->ext);
            if (!FileExists (check) && !FileExists (check2))
                continue;
            Entry *e = &entries[numEntries++];
            *e = *base;
            e->group = 2;
            e->modbase = 0;
            swprintf (e->name, 64, L"%ls (%ls)", fd.cFileName, base->name);
            wcsncpy (e->section, fd.cFileName, 63);
            wcsncpy (e->dir, dir, MAX_PATH - 1);
            wcsncpy (e->base, base->dir, MAX_PATH - 1);
            swprintf (e->lwmp, MAX_PATH, L"%ls\\lwmp", base->dir);
            break;
        }
    } while (FindNextFileW (h, &fd));
    FindClose (h);
}

static int CmpEntry (const void *a, const void *b)
{
    const Entry *x = (const Entry *) a, *y = (const Entry *) b;
    if (x->group != y->group) return x->group - y->group;
    if (x->order != y->order) return x->order - y->order;
    return _wcsicmp (x->name, y->name);
}

static void FindGames (void)
{
    numEntries = 0;
    wchar_t pat[MAX_PATH];
    swprintf (pat, MAX_PATH, L"%ls\\games\\*", root);
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW (pat, &fd);
    if (h != INVALID_HANDLE_VALUE)
    {
        do
        {
            if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && fd.cFileName[0] != L'.')
            {
                wchar_t dir[MAX_PATH];
                swprintf (dir, MAX_PATH, L"%ls\\games\\%ls", root, fd.cFileName);
                ReadGameIni (dir);
            }
        } while (FindNextFileW (h, &fd));
        FindClose (h);
    }
    FindMods ();
    qsort (entries, numEntries, sizeof (Entry), CmpEntry);
}

/* ------------------------------------------------------------------------ */
/* window */

enum
{
    ID_GAME = 100, ID_SUB, ID_SUBLABEL, ID_LANG, ID_HOWBOX, ID_SPLIT, ID_HOST,
    ID_JOIN, ID_PLAYERS, ID_PLAYERSLABEL, ID_STARTBOX, ID_STARTLABEL,
    ID_START, ID_EPLABEL, ID_EPISODE, ID_MAPLABEL, ID_MAP, ID_DIFFLABEL,
    ID_DIFF, ID_RULESBOX, ID_PROFLABEL, ID_PROFILE, ID_SUMMARY, ID_WEAPONSTAY,
    ID_TEAMEXIT, ID_FULLSCREEN, ID_PLAY, ID_CLOSE, ID_HELP, ID_STATUS,
    ID_GAMELABEL, ID_HOSTNOTE
};

static HWND wnd;
static HFONT font, bold;
static int dpi = 96;
static wchar_t iniPath[MAX_PATH];
static wchar_t statusText[600];
static int startSaveSlot[16];           /* start combo item -> save slot */
static int startKind[16];               /* 0 new, 1 menu, 2 save */

static int S (int v) { return MulDiv (v, dpi, 96); }

static HWND Ctl (const wchar_t *cls, const wchar_t *text, DWORD style,
    int x, int y, int w, int h, int id)
{
    HWND c = CreateWindowExW (0, cls, text, WS_CHILD | WS_VISIBLE | style,
        S (x), S (y), S (w), S (h), wnd, (HMENU) (INT_PTR) id,
        GetModuleHandleW (NULL), NULL);
    SendMessageW (c, WM_SETFONT, (WPARAM) font, TRUE);
    return c;
}

static HWND Item (int id) { return GetDlgItem (wnd, id); }
static int Sel (int id) { return (int) SendMessageW (Item (id), CB_GETCURSEL, 0, 0); }
static void SetSel (int id, int i) { SendMessageW (Item (id), CB_SETCURSEL, i, 0); }
static void Clear (int id) { SendMessageW (Item (id), CB_RESETCONTENT, 0, 0); }
static void Add (int id, const wchar_t *s) { SendMessageW (Item (id), CB_ADDSTRING, 0, (LPARAM) s); }
static int Checked (int id) { return SendMessageW (Item (id), BM_GETCHECK, 0, 0) == BST_CHECKED; }
static void Check (int id, int on) { SendMessageW (Item (id), BM_SETCHECK, on ? BST_CHECKED : BST_UNCHECKED, 0); }
static void Enable (int id, int on) { EnableWindow (Item (id), on); }
static void Show (int id, int on) { ShowWindow (Item (id), on ? SW_SHOW : SW_HIDE); }

static int Mode (void)                  /* 0 split, 1 host, 2 join */
{
    if (Checked (ID_HOST)) return 1;
    if (Checked (ID_JOIN)) return 2;
    return 0;
}

/* the game the two combos point at, or -1 */
static int CurrentEntry (void)
{
    const int t = Sel (ID_GAME);
    if (t < 0 || t >= numTop)
        return -1;
    if (top[t].entry >= 0)
        return top[t].entry;
    const int s = Sel (ID_SUB);
    int k = 0;
    for (int i = 0; i < numEntries; i++)
        if (entries[i].group == top[t].group)
        {
            if (k == s)
                return i;
            k++;
        }
    return -1;
}

static void Players (int *n)
{
    *n = Mode () == 0 ? Sel (ID_PLAYERS) + 2 : 2;
    if (*n < 2) *n = 2;
}

static void FormatX (wchar_t *out, int pct)
{
    if (pct % 100 == 0)
        swprintf (out, 16, L"%d", pct / 100);
    else if (pct % 10 == 0)
        swprintf (out, 16, L"%d.%d", pct / 100, (pct % 100) / 10);
    else
        swprintf (out, 16, L"%d.%02d", pct / 100, pct % 100);
}

static void UpdateSummary (void)
{
    int p = Sel (ID_PROFILE);
    if (p < 0) p = 2;
    int n;
    Players (&n);
    const int extra = n - 1;
    wchar_t a[16], b[16], c[16], d[16], s[300];
    FormatX (a, 100 + profileNum[p][0] * extra);
    FormatX (b, 100 + profileNum[p][1] * extra);
    FormatX (c, 100 + profileNum[p][2] * extra);
    FormatX (d, 100 + profileNum[p][3] * extra);
    swprintf (s, 300, T (S_SUMMARY), n, a, b, c, d);
    SetWindowTextW (Item (ID_SUMMARY), s);
}

static void ReadSaveTitle (const wchar_t *path, char *title)
{
    title[0] = 0;
    FILE *f = _wfopen (path, L"rb");
    if (!f)
        return;
    if (fread (title, 1, 32, f) != 32)
        title[0] = 0;
    title[31] = 0;
    fclose (f);
    for (char *p = title; *p; p++)
        if ((unsigned char) *p < 32 || (unsigned char) *p > 126)
            *p = ' ';
}

static void FillStart (void)
{
    const int e = CurrentEntry ();
    const int mode = Mode ();
    const int old = Sel (ID_START);
    Clear (ID_START);
    int k = 0;
    Add (ID_START, T (S_NEWGAME));
    startKind[k++] = 0;
    if (mode == 0)
    {
        Add (ID_START, T (S_MENU));
        startKind[k++] = 1;
    }
    if (mode == 1 && e >= 0)
    {
        for (int slot = 0; slot < 10 && k < 16; slot++)
        {
            wchar_t path[MAX_PATH];
            swprintf (path, MAX_PATH, L"%ls\\netgame%d.%ls", entries[e].dir, slot,
                entries[e].ext);
            if (!FileExists (path))
                continue;
            char title[33];
            ReadSaveTitle (path, title);
            wchar_t s[100];
            swprintf (s, 100, T (S_SAVE), slot, title);
            Add (ID_START, s);
            startKind[k] = 2;
            startSaveSlot[k] = slot;
            k++;
        }
    }
    SetSel (ID_START, old >= 0 && old < k ? old : 0);
}

static void FillEpisodes (void)
{
    const int e = CurrentEntry ();
    int oldEp = Sel (ID_EPISODE), oldMap = Sel (ID_MAP);
    Clear (ID_EPISODE);
    Clear (ID_MAP);
    if (e < 0)
        return;
    const Entry *g = &entries[e];
    for (int k = 0; k < g->episodes; k++)
    {
        wchar_t s[90];
        if (g->epname[k][0])
            swprintf (s, 90, L"%d: %ls", k + 1, g->epname[k]);
        else
            swprintf (s, 90, L"%d", k + 1);
        Add (ID_EPISODE, s);
    }
    for (int m = 0; m < g->maps; m++)
    {
        wchar_t s[32];
        if (g->maps == 10 && m == 9)
            swprintf (s, 32, L"10 (%ls)", T (S_SECRET));
        else
            swprintf (s, 32, L"%d", m + 1);
        Add (ID_MAP, s);
    }
    SetSel (ID_EPISODE, oldEp >= 0 && oldEp < g->episodes ? oldEp : 0);
    SetSel (ID_MAP, oldMap >= 0 && oldMap < g->maps ? oldMap : 0);
}

static void UpdateEnables (void)
{
    const int mode = Mode ();
    const int join = mode == 2;
    const int kind = Sel (ID_START) >= 0 ? startKind[Sel (ID_START)] : 0;
    Enable (ID_PLAYERS, mode == 0);
    Enable (ID_PLAYERSLABEL, mode == 0);
    Enable (ID_START, !join);
    Enable (ID_STARTLABEL, !join);
    const int newGame = !join && kind == 0;
    const int e = CurrentEntry ();
    Enable (ID_EPISODE, newGame && e >= 0 && entries[e].episodes > 1);
    Enable (ID_EPLABEL, newGame);
    Enable (ID_MAP, newGame);
    Enable (ID_MAPLABEL, newGame);
    Enable (ID_DIFF, newGame);
    Enable (ID_DIFFLABEL, newGame);
    Enable (ID_PROFILE, !join);
    Enable (ID_PROFLABEL, !join);
    Enable (ID_WEAPONSTAY, !join);
    Enable (ID_TEAMEXIT, !join);
    Show (ID_SUMMARY, !join);
    Show (ID_HOSTNOTE, join);
    Enable (ID_PLAY, e >= 0);
    SetWindowTextW (Item (ID_HELP), T (mode == 0 ? S_HELPSPLIT :
        mode == 1 ? S_HELPHOST : S_HELPJOIN));
    UpdateSummary ();
}

static void FillSub (void)
{
    const int t = Sel (ID_GAME);
    const int old = Sel (ID_SUB);
    Clear (ID_SUB);
    const int group = (t >= 0 && t < numTop) ? top[t].group : 0;
    Show (ID_SUB, group != 0);
    Show (ID_SUBLABEL, group != 0);
    if (!group)
        return;
    SetWindowTextW (Item (ID_SUBLABEL), T (group == 1 ? S_MISSION : S_MOD));
    int k = 0;
    for (int i = 0; i < numEntries; i++)
        if (entries[i].group == group)
        {
            Add (ID_SUB, entries[i].name);
            k++;
        }
    SetSel (ID_SUB, old >= 0 && old < k ? old : 0);
}

static void FillTop (void)
{
    const int old = Sel (ID_GAME);
    Clear (ID_GAME);
    numTop = 0;
    int haveGroup[3] = { 0, 0, 0 };
    for (int i = 0; i < numEntries; i++)
    {
        const int g = entries[i].group;
        if (g == 0)
        {
            Add (ID_GAME, entries[i].name);
            top[numTop].entry = i;
            top[numTop].group = 0;
            numTop++;
        }
        else if (!haveGroup[g])
        {
            haveGroup[g] = 1;
            Add (ID_GAME, T (g == 1 ? S_MISSIONGROUP : S_MODGROUP));
            top[numTop].entry = -1;
            top[numTop].group = g;
            numTop++;
        }
    }
    SetSel (ID_GAME, old >= 0 && old < numTop ? old : 0);
}

static void FillFixed (void)
{
    int old = Sel (ID_DIFF);
    Clear (ID_DIFF);
    for (int k = 0; k < 4; k++)
        Add (ID_DIFF, (lang ? diffEN : diffTR)[k]);
    SetSel (ID_DIFF, old >= 0 ? old : 2);
    old = Sel (ID_PROFILE);
    Clear (ID_PROFILE);
    for (int k = 0; k < 4; k++)
        Add (ID_PROFILE, (lang ? profileEN : profileTR)[k]);
    SetSel (ID_PROFILE, old >= 0 ? old : 2);
}

static void SetTexts (void)
{
    SetWindowTextW (Item (ID_GAMELABEL), T (S_GAME));
    SetWindowTextW (Item (ID_HOWBOX), T (S_HOW));
    SetWindowTextW (Item (ID_SPLIT), T (S_SPLIT));
    SetWindowTextW (Item (ID_PLAYERSLABEL), T (S_PLAYERS));
    SetWindowTextW (Item (ID_HOST), T (S_HOST));
    SetWindowTextW (Item (ID_JOIN), T (S_JOIN));
    SetWindowTextW (Item (ID_STARTBOX), T (S_START));
    SetWindowTextW (Item (ID_STARTLABEL), T (S_STARTFROM));
    SetWindowTextW (Item (ID_EPLABEL), T (S_EPISODE));
    SetWindowTextW (Item (ID_MAPLABEL), T (S_MAP));
    SetWindowTextW (Item (ID_DIFFLABEL), T (S_DIFF));
    SetWindowTextW (Item (ID_RULESBOX), T (S_RULES));
    SetWindowTextW (Item (ID_PROFLABEL), T (S_PROFILE));
    SetWindowTextW (Item (ID_WEAPONSTAY), T (S_WEAPONSTAY));
    SetWindowTextW (Item (ID_TEAMEXIT), T (S_TEAMEXIT));
    SetWindowTextW (Item (ID_FULLSCREEN), T (S_FULLSCREEN));
    SetWindowTextW (Item (ID_PLAY), T (S_PLAY));
    SetWindowTextW (Item (ID_CLOSE), T (S_CLOSE));
    SetWindowTextW (Item (ID_HOSTNOTE), T (S_HOSTDECIDES));
    FillTop ();
    FillSub ();
    FillFixed ();
    FillEpisodes ();
    FillStart ();
    UpdateEnables ();
    SetWindowTextW (Item (ID_STATUS), statusText[0] ? statusText :
        (numEntries ? L"" : T (S_NOGAMES)));
}

/* ------------------------------------------------------------------------ */
/* settings */

static void SaveSettings (void)
{
    wchar_t v[64];
    const int e = CurrentEntry ();
#define PUT(k, fmt, x) (swprintf (v, 64, fmt, x), WritePrivateProfileStringW (L"launcher", k, v, iniPath))
    if (e >= 0)
    {
        WritePrivateProfileStringW (L"launcher", L"game", entries[e].section, iniPath);
        PUT (L"group", L"%d", entries[e].group);
    }
    PUT (L"mode", L"%d", Mode ());
    PUT (L"players", L"%d", Sel (ID_PLAYERS) + 2);
    PUT (L"start", L"%d", Sel (ID_START));
    PUT (L"episode", L"%d", Sel (ID_EPISODE));
    PUT (L"map", L"%d", Sel (ID_MAP));
    PUT (L"difficulty", L"%d", Sel (ID_DIFF));
    PUT (L"profile", L"%d", Sel (ID_PROFILE));
    PUT (L"weaponstay", L"%d", Checked (ID_WEAPONSTAY));
    PUT (L"teamexit", L"%d", Checked (ID_TEAMEXIT));
    PUT (L"fullscreen", L"%d", Checked (ID_FULLSCREEN));
    PUT (L"language", L"%d", lang);
#undef PUT
}

static int GetI (const wchar_t *k, int def)
{
    return GetPrivateProfileIntW (L"launcher", k, def, iniPath);
}

static void LoadSettings (void)
{
    wchar_t game[64];
    GetPrivateProfileStringW (L"launcher", L"game", L"", game, 64, iniPath);
    const int group = GetI (L"group", 0);
    for (int t = 0; t < numTop; t++)
    {
        if (top[t].entry >= 0 && !_wcsicmp (entries[top[t].entry].section, game))
            SetSel (ID_GAME, t);
        if (top[t].entry < 0 && top[t].group == group)
        {
            int k = 0;
            for (int i = 0; i < numEntries; i++)
                if (entries[i].group == group)
                {
                    if (!_wcsicmp (entries[i].section, game))
                    {
                        SetSel (ID_GAME, t);
                        FillSub ();
                        SetSel (ID_SUB, k);
                    }
                    k++;
                }
        }
    }
    FillSub ();
    const int mode = GetI (L"mode", 0);
    Check (ID_SPLIT, mode == 0);
    Check (ID_HOST, mode == 1);
    Check (ID_JOIN, mode == 2);
    int p = GetI (L"players", 2);
    SetSel (ID_PLAYERS, (p >= 2 && p <= 4 ? p : 2) - 2);
    FillEpisodes ();
    FillStart ();
    SetSel (ID_START, 0);               /* saves change; start from "new" */
    const int ep = GetI (L"episode", 0), map = GetI (L"map", 0);
    if (ep >= 0) SetSel (ID_EPISODE, ep);
    if (Sel (ID_EPISODE) < 0) SetSel (ID_EPISODE, 0);
    if (map >= 0) SetSel (ID_MAP, map);
    if (Sel (ID_MAP) < 0) SetSel (ID_MAP, 0);
    const int d = GetI (L"difficulty", 2);
    SetSel (ID_DIFF, d >= 0 && d < 4 ? d : 2);
    const int pr = GetI (L"profile", 2);
    SetSel (ID_PROFILE, pr >= 0 && pr < 4 ? pr : 2);
    Check (ID_WEAPONSTAY, GetI (L"weaponstay", 1));
    Check (ID_TEAMEXIT, GetI (L"teamexit", 1));
    Check (ID_FULLSCREEN, GetI (L"fullscreen", 1));
    UpdateEnables ();
}

/* ------------------------------------------------------------------------ */
/* starting the game */

static HANDLE gameProcess = NULL;
static wchar_t gameDir[MAX_PATH];

static DWORD WINAPI WaitThread (LPVOID p)
{
    HANDLE h = (HANDLE) p;
    WaitForSingleObject (h, INFINITE);
    DWORD code = 0;
    GetExitCodeProcess (h, &code);
    PostMessageW (wnd, WM_APP_GAMEEXIT, (WPARAM) code, 0);
    return 0;
}

/* mods: copy the base game's files the mod does not have (never replaces) */
static int CompleteMod (const Entry *e)
{
    static const wchar_t *files[] = { L"AUDIOHED", L"AUDIOT", L"GAMEMAPS",
        L"MAPHEAD", L"VGADICT", L"VGAGRAPH", L"VGAHEAD", L"VSWAP" };
    for (int k = 0; k < 8; k++)
    {
        wchar_t from[MAX_PATH], to[MAX_PATH];
        swprintf (to, MAX_PATH, L"%ls\\%ls.%ls", e->dir, files[k], e->ext);
        if (FileExists (to))
            continue;
        swprintf (from, MAX_PATH, L"%ls\\%ls.%ls", e->base, files[k], e->ext);
        if (!CopyFileW (from, to, TRUE))
            return 0;
    }
    return 1;
}

static void Launch (void)
{
    const int e = CurrentEntry ();
    if (e < 0)
        return;
    const Entry *g = &entries[e];
    if (g->group == 2 && !CompleteMod (g))
    {
        wcscpy (statusText, T (S_COPYFAIL));
        SetWindowTextW (Item (ID_STATUS), statusText);
        return;
    }
    const int mode = Mode ();
    int players;
    Players (&players);
    const int kind = Sel (ID_START) >= 0 ? startKind[Sel (ID_START)] : 0;

    char opt[512] = "";
    char tmp[128];
    if (mode == 0)
    {
        snprintf (tmp, sizeof (tmp), " --split %d --splitlayout %s --res 640 400",
            players, players == 2 ? "2x1" : "2x2");
        strcat (opt, tmp);
    }
    else
        strcat (opt, mode == 1 ? " --host" : " --join");
    if (mode != 2)
    {
        if (kind == 0)
        {
            const int ep = Sel (ID_EPISODE) < 0 ? 0 : Sel (ID_EPISODE);
            const int map = Sel (ID_MAP) < 0 ? 0 : Sel (ID_MAP);
            const int level = g->maps == 10 ? ep * 10 + map : map;
            snprintf (tmp, sizeof (tmp), " --tedlevel %d %s", level,
                diffArg[Sel (ID_DIFF) < 0 ? 2 : Sel (ID_DIFF)]);
            strcat (opt, tmp);
        }
        else if (kind == 2)
        {
            snprintf (tmp, sizeof (tmp), " --loadslot %d",
                startSaveSlot[Sel (ID_START)]);
            strcat (opt, tmp);
        }
        const int p = Sel (ID_PROFILE) < 0 ? 2 : Sel (ID_PROFILE);
        snprintf (tmp, sizeof (tmp), " --coop %s --weaponstay %d --teamexit %d",
            profileArg[p], Checked (ID_WEAPONSTAY), Checked (ID_TEAMEXIT));
        strcat (opt, tmp);
    }
    if (!Checked (ID_FULLSCREEN))
        strcat (opt, " --windowed");

    wchar_t cmd[2048], wopt[600];
    MultiByteToWideChar (CP_UTF8, 0, opt, -1, wopt, 600);
    swprintf (cmd, 2048, L"\"%ls\"%ls%ls%ls%ls%ls%ls", g->exe,
        g->args[0] ? L" " : L"", g->args, wopt,
        g->lwmp[0] ? L" --splitdatadir \"" : L"", g->lwmp,
        g->lwmp[0] ? L"\"" : L"");

    SaveSettings ();
    wcsncpy (gameDir, g->dir, MAX_PATH - 1);
    wchar_t errFile[MAX_PATH];
    swprintf (errFile, MAX_PATH, L"%ls\\last-error.txt", gameDir);
    DeleteFileW (errFile);

    STARTUPINFOW si;
    PROCESS_INFORMATION pi;
    memset (&si, 0, sizeof (si));
    si.cb = sizeof (si);
    if (!CreateProcessW (g->exe, cmd, NULL, NULL, FALSE, CREATE_NO_WINDOW,
        NULL, g->dir, &si, &pi))
    {
        wchar_t msg[300];
        FormatMessageW (FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
            NULL, GetLastError (), 0, msg, 300, NULL);
        swprintf (statusText, 600, T (S_NOSTART), msg);
        SetWindowTextW (Item (ID_STATUS), statusText);
        return;
    }
    CloseHandle (pi.hThread);
    gameProcess = pi.hProcess;
    ShowWindow (wnd, SW_HIDE);
    CreateThread (NULL, 0, WaitThread, pi.hProcess, 0, NULL);
}

static void GameEnded (DWORD code)
{
    if (gameProcess)
        CloseHandle (gameProcess);
    gameProcess = NULL;
    statusText[0] = 0;
    if (code != 0)
    {
        wchar_t path[MAX_PATH];
        swprintf (path, MAX_PATH, L"%ls\\last-error.txt", gameDir);
        FILE *f = _wfopen (path, L"rb");
        char line[400] = "";
        if (f)
        {
            size_t n = fread (line, 1, sizeof (line) - 1, f);
            line[n] = 0;
            fclose (f);
            for (char *p = line; *p; p++)
                if (*p == '\r' || *p == '\n')
                    *p = ' ';
        }
        if (line[0] && !strstr (line, "you left"))
        {
            wchar_t w[400];
            MultiByteToWideChar (CP_UTF8, 0, line, -1, w, 400);
            swprintf (statusText, 600, T (S_LASTERROR), w);
        }
        else if (!line[0])
            swprintf (statusText, 600, T (S_GAMEEND), (unsigned long) code);
    }
    FillStart ();                       /* a new save may be there now */
    UpdateEnables ();
    SetWindowTextW (Item (ID_STATUS), statusText);
    ShowWindow (wnd, SW_SHOW);
    SetForegroundWindow (wnd);
}

/* ------------------------------------------------------------------------ */

static void CreateControls (void)
{
    Ctl (L"STATIC", L"", 0, 16, 16, 110, 20, ID_GAMELABEL);
    Ctl (L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP, 130, 12, 300, 300, ID_GAME);
    HWND l = Ctl (L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_TABSTOP, 440, 12, 80, 100, ID_LANG);
    SendMessageW (l, CB_ADDSTRING, 0, (LPARAM) L"Türkçe");
    SendMessageW (l, CB_ADDSTRING, 0, (LPARAM) L"English");
    SendMessageW (l, CB_SETCURSEL, lang, 0);
    Ctl (L"STATIC", L"", 0, 16, 46, 110, 20, ID_SUBLABEL);
    Ctl (L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP, 130, 42, 390, 300, ID_SUB);

    Ctl (L"BUTTON", L"", BS_GROUPBOX, 10, 74, 510, 104, ID_HOWBOX);
    Ctl (L"BUTTON", L"", BS_AUTORADIOBUTTON | WS_GROUP | WS_TABSTOP, 22, 96, 330, 22, ID_SPLIT);
    Ctl (L"BUTTON", L"", BS_AUTORADIOBUTTON, 22, 122, 480, 22, ID_HOST);
    Ctl (L"BUTTON", L"", BS_AUTORADIOBUTTON, 22, 148, 480, 22, ID_JOIN);
    Ctl (L"STATIC", L"", SS_RIGHT | WS_GROUP, 360, 98, 80, 20, ID_PLAYERSLABEL);
    HWND pl = Ctl (L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_TABSTOP, 446, 94, 60, 100, ID_PLAYERS);
    SendMessageW (pl, CB_ADDSTRING, 0, (LPARAM) L"2");
    SendMessageW (pl, CB_ADDSTRING, 0, (LPARAM) L"3");
    SendMessageW (pl, CB_ADDSTRING, 0, (LPARAM) L"4");
    SendMessageW (pl, CB_SETCURSEL, 0, 0);

    Ctl (L"BUTTON", L"", BS_GROUPBOX, 10, 186, 510, 112, ID_STARTBOX);
    Ctl (L"STATIC", L"", 0, 22, 210, 100, 20, ID_STARTLABEL);
    Ctl (L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP, 130, 206, 378, 300, ID_START);
    Ctl (L"STATIC", L"", 0, 22, 240, 100, 20, ID_EPLABEL);
    Ctl (L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP, 130, 236, 230, 300, ID_EPISODE);
    Ctl (L"STATIC", L"", SS_RIGHT, 366, 240, 52, 20, ID_MAPLABEL);
    Ctl (L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP, 424, 236, 84, 300, ID_MAP);
    Ctl (L"STATIC", L"", 0, 22, 270, 100, 20, ID_DIFFLABEL);
    Ctl (L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_TABSTOP, 130, 266, 378, 200, ID_DIFF);

    Ctl (L"BUTTON", L"", BS_GROUPBOX, 10, 306, 510, 144, ID_RULESBOX);
    Ctl (L"STATIC", L"", 0, 22, 330, 100, 20, ID_PROFLABEL);
    Ctl (L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_TABSTOP, 130, 326, 378, 200, ID_PROFILE);
    Ctl (L"STATIC", L"", 0, 22, 356, 490, 36, ID_SUMMARY);
    Ctl (L"STATIC", L"", 0, 22, 356, 490, 36, ID_HOSTNOTE);
    Ctl (L"BUTTON", L"", BS_AUTOCHECKBOX | WS_TABSTOP, 22, 396, 490, 22, ID_WEAPONSTAY);
    Ctl (L"BUTTON", L"", BS_AUTOCHECKBOX | WS_TABSTOP, 22, 420, 490, 22, ID_TEAMEXIT);

    Ctl (L"STATIC", L"", 0, 14, 458, 506, 50, ID_HELP);
    Ctl (L"BUTTON", L"", BS_AUTOCHECKBOX | WS_TABSTOP, 16, 518, 200, 24, ID_FULLSCREEN);
    HWND play = Ctl (L"BUTTON", L"", BS_DEFPUSHBUTTON | WS_TABSTOP, 300, 514, 104, 32, ID_PLAY);
    SendMessageW (play, WM_SETFONT, (WPARAM) bold, TRUE);
    Ctl (L"BUTTON", L"", BS_PUSHBUTTON | WS_TABSTOP, 414, 514, 104, 32, ID_CLOSE);
    Ctl (L"STATIC", L"", 0, 14, 554, 506, 36, ID_STATUS);
}

static LRESULT CALLBACK WndProc (HWND h, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg)
    {
        case WM_COMMAND:
        {
            const int id = LOWORD (wp), code = HIWORD (wp);
            if ((id == ID_PLAY && code == BN_CLICKED) || id == IDOK)
                Launch ();
            else if ((id == ID_CLOSE && code == BN_CLICKED) || id == IDCANCEL)
            {
                SaveSettings ();
                DestroyWindow (h);
            }
            else if (id == ID_GAME && code == CBN_SELCHANGE)
            {
                FillSub ();
                FillEpisodes ();
                FillStart ();
                UpdateEnables ();
            }
            else if (id == ID_SUB && code == CBN_SELCHANGE)
            {
                FillEpisodes ();
                FillStart ();
                UpdateEnables ();
            }
            else if ((id == ID_SPLIT || id == ID_HOST || id == ID_JOIN) &&
                code == BN_CLICKED)
            {
                FillStart ();
                UpdateEnables ();
            }
            else if ((id == ID_START || id == ID_PLAYERS || id == ID_PROFILE) &&
                code == CBN_SELCHANGE)
                UpdateEnables ();
            else if (id == ID_LANG && code == CBN_SELCHANGE)
            {
                lang = Sel (ID_LANG) == 1;
                SetTexts ();
            }
            return 0;
        }
        case WM_APP_GAMEEXIT:
            GameEnded ((DWORD) wp);
            return 0;
        case WM_CTLCOLORSTATIC:
        {
            HDC dc = (HDC) wp;
            if ((HWND) lp == Item (ID_STATUS))
                SetTextColor (dc, RGB (170, 0, 0));
            else if ((HWND) lp == Item (ID_SUMMARY) || (HWND) lp == Item (ID_HOSTNOTE) ||
                (HWND) lp == Item (ID_HELP))
                SetTextColor (dc, RGB (70, 70, 70));
            SetBkMode (dc, TRANSPARENT);
            return (LRESULT) GetSysColorBrush (COLOR_WINDOW);
        }
        case WM_CLOSE:
            SaveSettings ();
            DestroyWindow (h);
            return 0;
        case WM_DESTROY:
            PostQuitMessage (0);
            return 0;
    }
    return DefWindowProcW (h, msg, wp, lp);
}

int WINAPI wWinMain (HINSTANCE inst, HINSTANCE prev, PWSTR cmdline, int show)
{
    (void) prev; (void) cmdline;
    SetProcessDPIAware ();
    INITCOMMONCONTROLSEX icc = { sizeof (icc), ICC_STANDARD_CLASSES };
    InitCommonControlsEx (&icc);

    GetModuleFileNameW (NULL, root, MAX_PATH);
    wchar_t *slash = wcsrchr (root, L'\\');
    if (slash)
        *slash = 0;
    swprintf (iniPath, MAX_PATH, L"%ls\\launcher.ini", root);
    lang = GetPrivateProfileIntW (L"launcher", L"language",
        PRIMARYLANGID (GetUserDefaultUILanguage ()) == LANG_TURKISH ? 0 : 1, iniPath) ? 1 : 0;

    HDC sdc = GetDC (NULL);
    dpi = GetDeviceCaps (sdc, LOGPIXELSY);
    ReleaseDC (NULL, sdc);
    NONCLIENTMETRICSW ncm;
    ncm.cbSize = sizeof (ncm);
    SystemParametersInfoW (SPI_GETNONCLIENTMETRICS, sizeof (ncm), &ncm, 0);
    ncm.lfMessageFont.lfHeight = -MulDiv (10, dpi, 72);
    font = CreateFontIndirectW (&ncm.lfMessageFont);
    ncm.lfMessageFont.lfWeight = FW_BOLD;
    bold = CreateFontIndirectW (&ncm.lfMessageFont);

    FindGames ();

    WNDCLASSW wc;
    memset (&wc, 0, sizeof (wc));
    wc.lpfnWndProc = WndProc;
    wc.hInstance = inst;
    wc.hCursor = LoadCursor (NULL, IDC_ARROW);
    wc.hIcon = LoadIconW (inst, MAKEINTRESOURCEW (1));
    wc.hbrBackground = GetSysColorBrush (COLOR_WINDOW);
    wc.lpszClassName = L"Wolf3DCoopLauncher";
    RegisterClassW (&wc);

    RECT r = { 0, 0, S (530), S (594) };
    const DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
    AdjustWindowRect (&r, style, FALSE);
    wnd = CreateWindowExW (0, wc.lpszClassName, APPNAME, style,
        CW_USEDEFAULT, CW_USEDEFAULT, r.right - r.left, r.bottom - r.top,
        NULL, NULL, inst, NULL);
    /* your own icon: icon.ico next to the launcher (window and taskbar) */
    {
        wchar_t ico[MAX_PATH];
        swprintf (ico, MAX_PATH, L"%ls\\icon.ico", root);
        if (FileExists (ico))
        {
            HICON big = (HICON) LoadImageW (NULL, ico, IMAGE_ICON,
                GetSystemMetrics (SM_CXICON), GetSystemMetrics (SM_CYICON), LR_LOADFROMFILE);
            HICON smallIcon = (HICON) LoadImageW (NULL, ico, IMAGE_ICON,
                GetSystemMetrics (SM_CXSMICON), GetSystemMetrics (SM_CYSMICON), LR_LOADFROMFILE);
            if (big) SendMessageW (wnd, WM_SETICON, ICON_BIG, (LPARAM) big);
            if (smallIcon) SendMessageW (wnd, WM_SETICON, ICON_SMALL, (LPARAM) smallIcon);
        }
    }
    CreateControls ();
    SetTexts ();
    LoadSettings ();
    SendMessageW (Item (ID_LANG), CB_SETCURSEL, lang, 0);
    ShowWindow (wnd, show);
    UpdateWindow (wnd);

    MSG m;
    while (GetMessageW (&m, NULL, 0, 0) > 0)
    {
        if (!IsDialogMessageW (wnd, &m))
        {
            TranslateMessage (&m);
            DispatchMessageW (&m);
        }
    }
    return 0;
}
