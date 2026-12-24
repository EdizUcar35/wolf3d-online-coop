/*
 * Wolf3D-Coop launcher (Windows).
 *
 * One window to start everything. At the top, "continue" starts the last
 * game again (from its newest save). Below: how to play (this PC, online
 * host, join a friend), the game (Wolfenstein 3D, Spear of Destiny, the
 * mission packs, other game folders, mods), where to start and the
 * difficulty. Everything else (map, co-op rules, full screen, language)
 * sits under "more settings". Buttons for adding mods and maps and for the
 * map editor appear when those tools are in the game folder.
 *
 * Folder layout next to the launcher:
 *   games\<folder>\game.ini   which games that folder holds (see below)
 *   games\<folder>\...        the .exe files, SDL2 DLLs, lwmp\ and the data
 *   mods\<name>\              a data-only mod: its VSWAP/GAMEMAPS/... files
 *                             (missing files are copied from the base game),
 *                             mod.ini (optional): name=...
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
 * Tools (optional, in a game folder with modbase=1): wolfmod.exe (adds a
 * mod from a zip or data file, or single maps to the "My maps" collection,
 * and prints a report) and splitwolf-editor.exe (the map editor).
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
#include <commdlg.h>
#include <shellapi.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#define APPNAME L"Wolfenstein 3D Co-op"
#define MAXENTRY 64
#define WM_APP_GAMEEXIT (WM_APP + 1)

/* ------------------------------------------------------------------------ */
/* strings */

enum
{
    S_CONTINUE, S_AGAIN, S_BTNSPLIT, S_BTNHOST, S_BTNJOIN, S_DSPLIT, S_DHOST,
    S_DJOIN, S_DSAVE, S_DNEW, S_GAME, S_MISSIONGROUP, S_MODGROUP, S_PLAYERS,
    S_STARTFROM, S_NEWGAME, S_MENU, S_SAVE, S_EPISODE, S_MAP, S_DIFF, S_MORE,
    S_LESS, S_PROFILE, S_SUMMARY, S_WEAPONSTAY, S_TEAMEXIT, S_FULLSCREEN,
    S_LANGUAGE, S_PLAY, S_CLOSE, S_HOSTDECIDES, S_HELPSPLIT, S_HELPHOST,
    S_HELPJOIN, S_NOGAMES, S_LASTERROR, S_NOSTART, S_SECRET, S_COPYFAIL,
    S_GAMEEND, S_ADDMOD, S_ADDMAP, S_EDITOR, S_PICKMOD, S_PICKMAP, S_TOOLFAIL,
    S_MODDONE, S_COUNT
};

static const wchar_t *strTR[S_COUNT] =
{
    L"\x25B6  Devam et:  %ls", L"\x25B6  Tekrar başlat:  %ls",
    L"Bu bilgisayarda\n(bölünmüş ekran)", L"İnternette\noyun aç (host)",
    L"Arkadaşıma\nkatıl",
    L"bölünmüş ekran, %d kişi", L"internette host", L"arkadaşına katıl",
    L"kayıt %d \"%hs\"", L"bölüm %d, harita %d",
    L"Oyun:", L"Görev paketleri (Spear of Destiny)", L"Modlar", L"Oyuncu:",
    L"Başla:", L"Yeni oyun", L"Oyunun kendi menüsü", L"Kayıt %d: %hs",
    L"Bölüm:", L"Harita:", L"Zorluk:",
    L"Ayrıntılı ayarlar \x25BE", L"Ayrıntılı ayarları gizle \x25B4",
    L"Co-op kuralları:",
    L"%d kişide: düşman canı ×%ls · boss canı ×%ls · düşen mermi ×%ls · ayakta duran düşman sayısı ×%ls",
    L"Silahlar yerde kalsın (herkes her silahı bir kez alır)",
    L"Bölüm çıkışı: yaşayan herkes asansörün yanında olmalı",
    L"Tam ekran", L"Dil:", L"Başlat", L"Kapat",
    L"Bölümü, zorluğu ve kuralları host seçer; aynı oyunu seçmen yeter.",
    L"Her oyuncu kendi klavyesi ya da gamepad'iyle oynar. Oyunda: ESC menü, Tab harita boyutu, H gizli duvarlar.",
    L"Oyun açılınca kodun ekranda (panoya da kopyalanır): arkadaşına gönder, onunkini Ctrl+V ile yapıştırıp Enter. Oyunda: ESC menü (ikiniz de durur), Tab harita boyutu, F10 çıkış.",
    L"Oyun açılınca host'un kodunu Ctrl+V ile yapıştırıp Enter'a bas; kendi kodunu da ona gönder. Oyunda: ESC menü, Tab harita boyutu, F10 çıkış.",
    L"Oyun bulunamadı: 'games' klasöründe oyun yok.",
    L"Son oyun bir hatayla kapandı: %ls",
    L"Oyun başlatılamadı: %ls",
    L"Gizli", L"Mod için eksik dosyalar kopyalanamadı.",
    L"Oyun hemen kapandı (çıkış kodu %lu). Oyun klasöründeki last-error.txt ve net-log.txt dosyalarına bak.",
    L"Mod ekle…", L"Harita ekle…", L"Harita editörü",
    L"Modu seç: zip dosyası ya da modun klasöründeki bir veri dosyası (GAMEMAPS, VSWAP ...)",
    L"Haritanın geldiği zip ya da GAMEMAPS dosyasını seç",
    L"Araç çalıştırılamadı: %ls", L"Mod ve harita ekleme"
};

static const wchar_t *strEN[S_COUNT] =
{
    L"\x25B6  Continue:  %ls", L"\x25B6  Start again:  %ls",
    L"On this PC\n(split screen)", L"Online:\nstart a game (host)",
    L"Join\na friend",
    L"split screen, %d players", L"online host", L"join a friend",
    L"save %d \"%hs\"", L"episode %d, map %d",
    L"Game:", L"Mission packs (Spear of Destiny)", L"Mods", L"Players:",
    L"Start:", L"New game", L"The game's own menu", L"Save %d: %hs",
    L"Episode:", L"Map:", L"Difficulty:",
    L"More settings \x25BE", L"Hide more settings \x25B4",
    L"Co-op rules:",
    L"%d players: enemy HP ×%ls · boss HP ×%ls · dropped ammo ×%ls · number of standing enemies ×%ls",
    L"Weapons stay on the floor (everyone takes each one once)",
    L"Level exit: every living player must be at the exit",
    L"Full screen", L"Language:", L"Play", L"Close",
    L"The host picks level, difficulty and rules; just pick the same game.",
    L"Every player uses their own keyboard or gamepad. In the game: ESC menu, Tab map size, H secret walls.",
    L"When the game opens, your code is on the screen (and copied): send it to your friend, paste theirs with Ctrl+V and press Enter. In the game: ESC menu (pauses both), Tab map size, F10 quit.",
    L"When the game opens, paste the host's code with Ctrl+V and press Enter; send your code to the host. In the game: ESC menu, Tab map size, F10 quit.",
    L"No games found in the 'games' folder.",
    L"The last game ended with an error: %ls",
    L"Could not start the game: %ls",
    L"Secret", L"Could not copy the missing files for the mod.",
    L"The game closed at once (exit code %lu). See last-error.txt and net-log.txt in the game folder.",
    L"Add a mod…", L"Add a map…", L"Map editor",
    L"Pick the mod: a zip file or a data file in the mod's folder (GAMEMAPS, VSWAP ...)",
    L"Pick the zip or GAMEMAPS file the map comes from",
    L"Could not run the tool: %ls", L"Adding mods and maps"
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

static const wchar_t *diffTR[4] = { L"Çok kolay", L"Kolay", L"Normal", L"Zor" };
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
            wchar_t ini[MAX_PATH], title[64];
            swprintf (ini, MAX_PATH, L"%ls\\mod.ini", dir);
            GetPrivateProfileStringW (L"mod", L"name", fd.cFileName, title, 64, ini);
            swprintf (e->name, 64, L"%ls (%ls)", title, base->name);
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
    ID_CONTINUE = 100, ID_SPLIT, ID_HOST, ID_JOIN, ID_GAMELABEL, ID_GAME,
    ID_SUB, ID_ADDMOD, ID_ADDMAP, ID_EDITOR, ID_STARTLABEL, ID_START,
    ID_PLAYERSLABEL, ID_PLAYERS, ID_EPLABEL, ID_EPISODE, ID_DIFFLABEL, ID_DIFF,
    ID_HOSTNOTE, ID_MORE, ID_MAPLABEL, ID_MAP, ID_FULLSCREEN, ID_LANGLABEL,
    ID_LANG, ID_PROFLABEL, ID_PROFILE, ID_SUMMARY, ID_WEAPONSTAY, ID_TEAMEXIT,
    ID_HELP, ID_PLAY, ID_CLOSE, ID_STATUS
};

static HWND wnd;
static HFONT font, bold, big;
static int dpi = 96;
static wchar_t iniPath[MAX_PATH];
static wchar_t statusText[600];
static int startSaveSlot[16];           /* start combo item -> save slot */
static int startKind[16];               /* 0 new, 1 menu, 2 save */
static int showMore = 0;
static int haveLast = 0;                /* launcher.ini has a last game */
static wchar_t modTool[MAX_PATH], editorTool[MAX_PATH], toolDir[MAX_PATH];

static int S (int v) { return MulDiv (v, dpi, 96); }

static HWND Ctl (const wchar_t *cls, const wchar_t *text, DWORD style,
    int id, HFONT f)
{
    HWND c = CreateWindowExW (0, cls, text, WS_CHILD | style, 0, 0, 10, 10,
        wnd, (HMENU) (INT_PTR) id, GetModuleHandleW (NULL), NULL);
    SendMessageW (c, WM_SETFONT, (WPARAM) f, TRUE);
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

/* place a control (DIP units) and show it, or hide it */
static void Place (int id, int on, int x, int y, int w, int h)
{
    HWND c = Item (id);
    if (on)
        SetWindowPos (c, NULL, S (x), S (y), S (w), S (h), SWP_NOZORDER | SWP_NOACTIVATE);
    ShowWindow (c, on ? SW_SHOW : SW_HIDE);
}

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

static int Players (void)
{
    const int n = Mode () == 0 ? Sel (ID_PLAYERS) + 2 : 2;
    return n < 2 ? 2 : n;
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
    const int n = Players (), extra = n - 1;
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

/* a split-screen save keeps its player count and layout (SplitWolf stores
   the view sizes): after the 32-byte title, int instance, players, layout */
static int ReadSaveLayout (const wchar_t *path, int *players, const char **layout)
{
    static const char *names[] = { "1x1", "2x1", "1x2", "3x1", "1x3", "2x2", "4x1", "1x4" };
    FILE *f = _wfopen (path, L"rb");
    if (!f)
        return 0;
    int v[3] = { 0, 0, 0 };
    const int ok = fseek (f, 32, SEEK_SET) == 0 && fread (v, sizeof (int), 3, f) == 3;
    fclose (f);
    if (!ok || v[1] < 2 || v[1] > 4 || v[2] < 0 || v[2] > 7)
        return 0;
    *players = v[1];
    *layout = names[v[2]];
    return 1;
}

/* saves of a game for a mode: split screen "savegam", online "netgame" */
static void SavePath (const Entry *g, int mode, int slot, wchar_t *out)
{
    swprintf (out, MAX_PATH, L"%ls\\%ls%d.%ls", g->dir,
        mode == 1 ? L"netgame" : L"savegam", slot, g->ext);
}

/* the newest save of that game and mode, or -1 */
static int NewestSave (const Entry *g, int mode)
{
    int best = -1;
    ULONGLONG bestTime = 0;
    for (int slot = 0; slot < 10; slot++)
    {
        wchar_t path[MAX_PATH];
        SavePath (g, mode, slot, path);
        WIN32_FILE_ATTRIBUTE_DATA fa;
        if (!GetFileAttributesExW (path, GetFileExInfoStandard, &fa))
            continue;
        const ULONGLONG t = ((ULONGLONG) fa.ftLastWriteTime.dwHighDateTime << 32) |
            fa.ftLastWriteTime.dwLowDateTime;
        if (best < 0 || t > bestTime)
        {
            best = slot;
            bestTime = t;
        }
    }
    return best;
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
    if (e >= 0 && mode != 2)
    {
        for (int slot = 0; slot < 10 && k < 15; slot++)
        {
            wchar_t path[MAX_PATH];
            SavePath (&entries[e], mode, slot, path);
            if (!FileExists (path))
                continue;
            char title[33];
            ReadSaveTitle (path, title);
            wchar_t s[120];
            swprintf (s, 100, T (S_SAVE), slot, title);
            int sp;
            const char *sl;
            if (mode == 0 && ReadSaveLayout (path, &sp, &sl))
            {
                wchar_t p[24];
                swprintf (p, 24, lang ? L"  (%d players)" : L"  (%d kişi)", sp);
                wcscat (s, p);
            }
            Add (ID_START, s);
            startKind[k] = 2;
            startSaveSlot[k] = slot;
            k++;
        }
    }
    if (mode == 0)
    {
        Add (ID_START, T (S_MENU));
        startKind[k++] = 1;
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

static void FillSub (void)
{
    const int t = Sel (ID_GAME);
    const int old = Sel (ID_SUB);
    Clear (ID_SUB);
    const int group = (t >= 0 && t < numTop) ? top[t].group : 0;
    if (!group)
        return;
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

/* the text of the "continue" button, from launcher.ini */
static void ContinueText (void)
{
    wchar_t game[64];
    GetPrivateProfileStringW (L"launcher", L"game", L"", game, 64, iniPath);
    haveLast = 0;
    int e = -1;
    for (int i = 0; i < numEntries; i++)
        if (!_wcsicmp (entries[i].section, game))
            e = i;
    if (e < 0)
        return;
    const int mode = GetPrivateProfileIntW (L"launcher", L"mode", 0, iniPath);
    int players = GetPrivateProfileIntW (L"launcher", L"players", 2, iniPath);
    wchar_t how[80], where[120], all[300], s[340];
    where[0] = 0;
    int cont = 0;
    if (mode != 2)
    {
        const int slot = NewestSave (&entries[e], mode);
        if (slot >= 0)
        {
            wchar_t path[MAX_PATH];
            char title[33];
            const char *layout;
            SavePath (&entries[e], mode, slot, path);
            if (mode == 0)
                ReadSaveLayout (path, &players, &layout);
            ReadSaveTitle (path, title);
            swprintf (where, 120, T (S_DSAVE), slot, title);
            cont = 1;
        }
        else
            swprintf (where, 120, T (S_DNEW),
                GetPrivateProfileIntW (L"launcher", L"episode", 0, iniPath) + 1,
                GetPrivateProfileIntW (L"launcher", L"map", 0, iniPath) + 1);
    }
    if (mode == 0)
        swprintf (how, 80, T (S_DSPLIT), players);
    else
        wcscpy (how, T (mode == 1 ? S_DHOST : S_DJOIN));
    swprintf (all, 300, where[0] ? L"%ls · %ls · %ls" : L"%ls · %ls", entries[e].name, how, where);
    swprintf (s, 340, T (cont ? S_CONTINUE : S_AGAIN), all);
    SetWindowTextW (Item (ID_CONTINUE), s);
    haveLast = 1;
}

/* everything's position: rows from the top, hidden rows take no room */
static void Layout (void)
{
    const int mode = Mode ();
    const int join = mode == 2;
    const int e = CurrentEntry ();
    const int t = Sel (ID_GAME);
    const int sub = t >= 0 && t < numTop && top[t].group != 0;
    const int tools = modTool[0] || editorTool[0];
    const int kind = Sel (ID_START) >= 0 ? startKind[Sel (ID_START)] : 0;
    const int newGame = !join && kind == 0;
    int y = 12;

    Place (ID_CONTINUE, haveLast, 14, y, 512, 46);
    if (haveLast)
        y += 56;

    Place (ID_SPLIT, 1, 14, y, 168, 52);
    Place (ID_HOST, 1, 186, y, 168, 52);
    Place (ID_JOIN, 1, 358, y, 168, 52);
    y += 64;

    Place (ID_GAMELABEL, 1, 14, y + 4, 92, 20);
    Place (ID_GAME, 1, 110, y, sub ? 206 : 416, 400);
    Place (ID_SUB, sub, 322, y, 204, 400);
    y += 32;

    Place (ID_ADDMOD, modTool[0] != 0, 110, y, 132, 26);
    Place (ID_ADDMAP, modTool[0] != 0, 248, y, 132, 26);
    Place (ID_EDITOR, editorTool[0] != 0, 386, y, 140, 26);
    if (tools)
        y += 34;

    Place (ID_STARTLABEL, !join, 14, y + 4, 92, 20);
    Place (ID_START, !join, 110, y, mode == 0 && kind != 2 ? 280 : 416, 400);
    Place (ID_PLAYERSLABEL, mode == 0 && kind != 2, 396, y + 4, 66, 20);
    Place (ID_PLAYERS, mode == 0 && kind != 2, 466, y, 60, 200);
    Place (ID_HOSTNOTE, join, 14, y + 2, 512, 22);
    y += 32;

    Place (ID_EPLABEL, newGame, 14, y + 4, 92, 20);
    Place (ID_EPISODE, newGame, 110, y, 220, 400);
    Place (ID_DIFFLABEL, newGame, 336, y + 4, 60, 20);
    Place (ID_DIFF, newGame, 398, y, 128, 200);
    Enable (ID_EPISODE, e >= 0 && entries[e].episodes > 1);
    if (newGame)
        y += 34;

    Place (ID_MORE, 1, 14, y, 250, 26);
    SetWindowTextW (Item (ID_MORE), T (showMore ? S_LESS : S_MORE));
    y += 34;

    const int rules = showMore && !join;
    Place (ID_MAPLABEL, showMore && newGame, 14, y + 4, 92, 20);
    Place (ID_MAP, showMore && newGame, 110, y, 110, 400);
    Place (ID_FULLSCREEN, showMore, newGame ? 236 : 14, y + 2, 120, 22);
    Place (ID_LANGLABEL, showMore, 370, y + 4, 50, 20);
    Place (ID_LANG, showMore, 422, y, 104, 100);
    if (showMore)
        y += 34;
    Place (ID_PROFLABEL, rules, 14, y + 4, 92, 20);
    Place (ID_PROFILE, rules, 110, y, 416, 200);
    if (rules)
        y += 32;
    Place (ID_SUMMARY, rules, 14, y, 512, 36);
    if (rules)
        y += 38;
    Place (ID_WEAPONSTAY, rules, 14, y, 512, 22);
    if (rules)
        y += 24;
    Place (ID_TEAMEXIT, rules, 14, y, 512, 22);
    if (rules)
        y += 30;

    Place (ID_HELP, 1, 14, y, 512, 50);
    y += 56;
    Place (ID_PLAY, 1, 290, y, 116, 36);
    Place (ID_CLOSE, 1, 412, y, 114, 36);
    y += 44;
    Place (ID_STATUS, 1, 14, y, 512, 36);
    y += 40;

    SetWindowTextW (Item (ID_HELP), T (mode == 0 ? S_HELPSPLIT :
        mode == 1 ? S_HELPHOST : S_HELPJOIN));
    SetWindowTextW (Item (ID_STATUS), statusText[0] ? statusText :
        (numEntries ? L"" : T (S_NOGAMES)));
    Enable (ID_PLAY, e >= 0);
    Enable (ID_CONTINUE, haveLast);
    UpdateSummary ();

    /* the window grows and shrinks with the rows */
    RECT r = { 0, 0, S (540), S (y) };
    const DWORD style = (DWORD) GetWindowLongW (wnd, GWL_STYLE);
    AdjustWindowRect (&r, style, FALSE);
    SetWindowPos (wnd, NULL, 0, 0, r.right - r.left, r.bottom - r.top,
        SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
    InvalidateRect (wnd, NULL, TRUE);
}

static void SetTexts (void)
{
    SetWindowTextW (Item (ID_SPLIT), T (S_BTNSPLIT));
    SetWindowTextW (Item (ID_HOST), T (S_BTNHOST));
    SetWindowTextW (Item (ID_JOIN), T (S_BTNJOIN));
    SetWindowTextW (Item (ID_GAMELABEL), T (S_GAME));
    SetWindowTextW (Item (ID_ADDMOD), T (S_ADDMOD));
    SetWindowTextW (Item (ID_ADDMAP), T (S_ADDMAP));
    SetWindowTextW (Item (ID_EDITOR), T (S_EDITOR));
    SetWindowTextW (Item (ID_STARTLABEL), T (S_STARTFROM));
    SetWindowTextW (Item (ID_PLAYERSLABEL), T (S_PLAYERS));
    SetWindowTextW (Item (ID_EPLABEL), T (S_EPISODE));
    SetWindowTextW (Item (ID_DIFFLABEL), T (S_DIFF));
    SetWindowTextW (Item (ID_HOSTNOTE), T (S_HOSTDECIDES));
    SetWindowTextW (Item (ID_MAPLABEL), T (S_MAP));
    SetWindowTextW (Item (ID_FULLSCREEN), T (S_FULLSCREEN));
    SetWindowTextW (Item (ID_LANGLABEL), T (S_LANGUAGE));
    SetWindowTextW (Item (ID_PROFLABEL), T (S_PROFILE));
    SetWindowTextW (Item (ID_WEAPONSTAY), T (S_WEAPONSTAY));
    SetWindowTextW (Item (ID_TEAMEXIT), T (S_TEAMEXIT));
    SetWindowTextW (Item (ID_PLAY), T (S_PLAY));
    SetWindowTextW (Item (ID_CLOSE), T (S_CLOSE));
    FillTop ();
    FillSub ();
    FillFixed ();
    FillEpisodes ();
    FillStart ();
    ContinueText ();
    Layout ();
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
    PUT (L"episode", L"%d", Sel (ID_EPISODE));
    PUT (L"map", L"%d", Sel (ID_MAP));
    PUT (L"difficulty", L"%d", Sel (ID_DIFF));
    PUT (L"profile", L"%d", Sel (ID_PROFILE));
    PUT (L"weaponstay", L"%d", Checked (ID_WEAPONSTAY));
    PUT (L"teamexit", L"%d", Checked (ID_TEAMEXIT));
    PUT (L"fullscreen", L"%d", Checked (ID_FULLSCREEN));
    PUT (L"language", L"%d", lang);
    PUT (L"more", L"%d", showMore);
#undef PUT
}

static int GetI (const wchar_t *k, int def)
{
    return GetPrivateProfileIntW (L"launcher", k, def, iniPath);
}

/* the controls as they were at the last start */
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
    SetSel (ID_START, 0);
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
    showMore = GetI (L"more", 0) != 0;
    Layout ();
}

/* ------------------------------------------------------------------------ */
/* starting the game */

static HANDLE gameProcess = NULL;
static wchar_t gameDir[MAX_PATH];
static int editorRunning = 0;           /* the editor may have added maps */
static void FindTools (void);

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
        Layout ();
        return;
    }
    const int mode = Mode ();
    const int players = Players ();
    const int kind = Sel (ID_START) >= 0 ? startKind[Sel (ID_START)] : 0;

    char opt[512] = "";
    char tmp[128];
    if (mode == 0)
    {
        /* a save brings its own player count: the views must match it */
        int n = players;
        const char *layout = players == 2 ? "2x1" : "2x2";
        if (kind == 2)
        {
            wchar_t path[MAX_PATH];
            SavePath (g, 0, startSaveSlot[Sel (ID_START)], path);
            ReadSaveLayout (path, &n, &layout);
        }
        snprintf (tmp, sizeof (tmp), " --split %d --splitlayout %s --res 640 400",
            n, layout);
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
        Layout ();
        return;
    }
    CloseHandle (pi.hThread);
    gameProcess = pi.hProcess;
    ShowWindow (wnd, SW_HIDE);
    CreateThread (NULL, 0, WaitThread, pi.hProcess, 0, NULL);
}

/* "continue": the last settings, from the newest save if there is one */
static void Continue (void)
{
    LoadSettings ();
    const int e = CurrentEntry ();
    if (e < 0)
        return;
    const int mode = Mode ();
    if (mode != 2)
    {
        const int slot = NewestSave (&entries[e], mode);
        if (slot >= 0)
        {
            FillStart ();
            for (int k = 0; k < 16; k++)
                if (startKind[k] == 2 && startSaveSlot[k] == slot)
                {
                    SetSel (ID_START, k);
                    break;
                }
        }
    }
    Layout ();
    Launch ();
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
    if (editorRunning)
    {
        editorRunning = 0;
        FindGames ();
        FindTools ();
        SetTexts ();
        LoadSettings ();
    }
    FillStart ();                       /* a new save may be there now */
    ContinueText ();
    Layout ();
    ShowWindow (wnd, SW_SHOW);
    SetForegroundWindow (wnd);
}

/* ------------------------------------------------------------------------ */
/* tools: adding mods and maps, the map editor */

static void FindTools (void)
{
    modTool[0] = editorTool[0] = toolDir[0] = 0;
    for (int i = 0; i < numEntries; i++)
    {
        if (!entries[i].modbase || entries[i].group)
            continue;
        wchar_t p[MAX_PATH];
        swprintf (p, MAX_PATH, L"%ls\\wolfmod.exe", entries[i].dir);
        if (!modTool[0] && FileExists (p))
            wcscpy (modTool, p);
        swprintf (p, MAX_PATH, L"%ls\\splitwolf-editor.exe", entries[i].dir);
        if (!editorTool[0] && FileExists (p))
        {
            wcscpy (editorTool, p);
            wcscpy (toolDir, entries[i].dir);
        }
    }
}

static int PickFile (const wchar_t *title, wchar_t *out)
{
    OPENFILENAMEW ofn;
    memset (&ofn, 0, sizeof (ofn));
    out[0] = 0;
    ofn.lStructSize = sizeof (ofn);
    ofn.hwndOwner = wnd;
    ofn.lpstrFilter = L"Zip, GAMEMAPS\0*.zip;GAMEMAPS.*;*.WL6;*.SOD;*.SD2;*.SD3;*.WL1\0*.*\0*.*\0";
    ofn.lpstrFile = out;
    ofn.nMaxFile = MAX_PATH;
    ofn.lpstrTitle = title;
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_HIDEREADONLY;
    return GetOpenFileNameW (&ofn);
}

/* after wolfmod: "@select <mod folder> <episode> <map>" picks what it added */
static void SelectAdded (const wchar_t *folder, int episode, int map)
{
    int e = -1;
    for (int i = 0; i < numEntries; i++)
        if (entries[i].group == 2 && !_wcsicmp (entries[i].section, folder))
            e = i;
    if (e < 0)
        return;
    for (int t = 0; t < numTop; t++)
        if (top[t].entry < 0 && top[t].group == 2)
            SetSel (ID_GAME, t);
    FillSub ();
    int k = 0;
    for (int i = 0; i < numEntries; i++)
        if (entries[i].group == 2)
        {
            if (i == e)
                SetSel (ID_SUB, k);
            k++;
        }
    FillEpisodes ();
    FillStart ();
    SetSel (ID_START, 0);
    if (episode < entries[e].episodes)
        SetSel (ID_EPISODE, episode);
    if (map < entries[e].maps)
        SetSel (ID_MAP, map);
    if (map > 0)
        showMore = 1;                   /* the map choice is in the details */
}

/* runs wolfmod.exe (import: a mod, addmap: one map) and shows its report */
static void RunModTool (int addMap)
{
    wchar_t src[MAX_PATH];
    if (!modTool[0] || !PickFile (T (addMap ? S_PICKMAP : S_PICKMOD), src))
        return;
    wchar_t cmd[2048];
    swprintf (cmd, 2048, L"\"%ls\" %ls \"%ls\" \"%ls\"%ls", modTool,
        addMap ? L"addmap" : L"import", src, root, lang ? L" --en" : L"");

    SECURITY_ATTRIBUTES sa = { sizeof (sa), NULL, TRUE };
    HANDLE rd, wr;
    if (!CreatePipe (&rd, &wr, &sa, 0))
        return;
    SetHandleInformation (rd, HANDLE_FLAG_INHERIT, 0);
    STARTUPINFOW si;
    PROCESS_INFORMATION pi;
    memset (&si, 0, sizeof (si));
    si.cb = sizeof (si);
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdOutput = wr;
    si.hStdError = wr;
    si.hStdInput = GetStdHandle (STD_INPUT_HANDLE);
    HCURSOR old = SetCursor (LoadCursor (NULL, IDC_WAIT));
    if (!CreateProcessW (modTool, cmd, NULL, NULL, TRUE, CREATE_NO_WINDOW, NULL,
        root, &si, &pi))
    {
        CloseHandle (rd);
        CloseHandle (wr);
        SetCursor (old);
        swprintf (statusText, 600, T (S_TOOLFAIL), modTool);
        Layout ();
        return;
    }
    CloseHandle (wr);
    static char out[32768];
    DWORD total = 0, n;
    while (total < sizeof (out) - 1 &&
        ReadFile (rd, out + total, sizeof (out) - 1 - total, &n, NULL) && n)
        total += n;
    out[total] = 0;
    CloseHandle (rd);
    WaitForSingleObject (pi.hProcess, 120000);
    DWORD code = 1;
    GetExitCodeProcess (pi.hProcess, &code);
    CloseHandle (pi.hProcess);
    CloseHandle (pi.hThread);
    SetCursor (old);

    /* the report without the "@select" line, which says what to pick */
    static wchar_t wout[32768];
    MultiByteToWideChar (CP_UTF8, 0, out, -1, wout, 32768);
    wchar_t selFolder[64] = L"";
    int selEp = 0, selMap = 0;
    wchar_t *at = wcsstr (wout, L"@select ");
    if (at)
    {
        wchar_t *line = at + 8, *end = wcschr (line, L'\n');
        if (end)
            *end = 0;
        /* "<folder with spaces> <episode> <map>": numbers from the right */
        wchar_t *sp2 = wcsrchr (line, L' ');
        if (sp2)
        {
            selMap = _wtoi (sp2 + 1);
            *sp2 = 0;
            wchar_t *sp1 = wcsrchr (line, L' ');
            if (sp1)
            {
                selEp = _wtoi (sp1 + 1);
                *sp1 = 0;
                wcsncpy (selFolder, line, 63);
                selFolder[63] = 0;
            }
        }
        *at = 0;
    }
    for (int len = (int) wcslen (wout); len > 0 &&
        (wout[len - 1] == L'\n' || wout[len - 1] == L'\r'); len--)
        wout[len - 1] = 0;
    MessageBoxW (wnd, wout, T (S_MODDONE), code == 0 ? MB_ICONINFORMATION :
        code == 2 ? MB_ICONWARNING : MB_ICONERROR);
    FindGames ();
    FindTools ();
    SetTexts ();
    if (selFolder[0])
    {
        SelectAdded (selFolder, selEp, selMap);
        Layout ();
    }
}

/* the editor: on its own, or to add one map from a zip or GAMEMAPS file */
static void StartEditor (int addMap)
{
    wchar_t src[MAX_PATH] = L"";
    if (!editorTool[0] || (addMap && !PickFile (T (S_PICKMAP), src)))
        return;
    wchar_t cmd[2048];
    swprintf (cmd, 2048, L"\"%ls\" --root \"%ls\"%ls%ls%ls%ls", editorTool, root,
        addMap ? L" --import \"" : L"", src, addMap ? L"\"" : L"",
        lang ? L" --en" : L"");
    STARTUPINFOW si;
    PROCESS_INFORMATION pi;
    memset (&si, 0, sizeof (si));
    si.cb = sizeof (si);
    wcsncpy (gameDir, toolDir, MAX_PATH - 1);
    if (!CreateProcessW (editorTool, cmd, NULL, NULL, FALSE, CREATE_NO_WINDOW,
        NULL, toolDir, &si, &pi))
    {
        swprintf (statusText, 600, T (S_TOOLFAIL), editorTool);
        Layout ();
        return;
    }
    CloseHandle (pi.hThread);
    gameProcess = pi.hProcess;
    editorRunning = 1;
    ShowWindow (wnd, SW_HIDE);
    CreateThread (NULL, 0, WaitThread, pi.hProcess, 0, NULL);
}

/* ------------------------------------------------------------------------ */

static void CreateControls (void)
{
    Ctl (L"BUTTON", L"", BS_PUSHBUTTON | WS_TABSTOP, ID_CONTINUE, bold);
    Ctl (L"BUTTON", L"", BS_AUTORADIOBUTTON | BS_PUSHLIKE | BS_MULTILINE | WS_GROUP | WS_TABSTOP, ID_SPLIT, font);
    Ctl (L"BUTTON", L"", BS_AUTORADIOBUTTON | BS_PUSHLIKE | BS_MULTILINE, ID_HOST, font);
    Ctl (L"BUTTON", L"", BS_AUTORADIOBUTTON | BS_PUSHLIKE | BS_MULTILINE, ID_JOIN, font);
    Ctl (L"STATIC", L"", WS_GROUP, ID_GAMELABEL, font);
    Ctl (L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP, ID_GAME, font);
    Ctl (L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP, ID_SUB, font);
    Ctl (L"BUTTON", L"", BS_PUSHBUTTON | WS_TABSTOP, ID_ADDMOD, font);
    Ctl (L"BUTTON", L"", BS_PUSHBUTTON | WS_TABSTOP, ID_ADDMAP, font);
    Ctl (L"BUTTON", L"", BS_PUSHBUTTON | WS_TABSTOP, ID_EDITOR, font);
    Ctl (L"STATIC", L"", 0, ID_STARTLABEL, font);
    Ctl (L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP, ID_START, font);
    Ctl (L"STATIC", L"", SS_RIGHT, ID_PLAYERSLABEL, font);
    HWND pl = Ctl (L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_TABSTOP, ID_PLAYERS, font);
    SendMessageW (pl, CB_ADDSTRING, 0, (LPARAM) L"2");
    SendMessageW (pl, CB_ADDSTRING, 0, (LPARAM) L"3");
    SendMessageW (pl, CB_ADDSTRING, 0, (LPARAM) L"4");
    SendMessageW (pl, CB_SETCURSEL, 0, 0);
    Ctl (L"STATIC", L"", 0, ID_EPLABEL, font);
    Ctl (L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP, ID_EPISODE, font);
    Ctl (L"STATIC", L"", SS_RIGHT, ID_DIFFLABEL, font);
    Ctl (L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_TABSTOP, ID_DIFF, font);
    Ctl (L"STATIC", L"", 0, ID_HOSTNOTE, font);
    Ctl (L"BUTTON", L"", BS_PUSHBUTTON | WS_TABSTOP, ID_MORE, font);
    Ctl (L"STATIC", L"", 0, ID_MAPLABEL, font);
    Ctl (L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP, ID_MAP, font);
    Ctl (L"BUTTON", L"", BS_AUTOCHECKBOX | WS_TABSTOP, ID_FULLSCREEN, font);
    Ctl (L"STATIC", L"", SS_RIGHT, ID_LANGLABEL, font);
    HWND l = Ctl (L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_TABSTOP, ID_LANG, font);
    SendMessageW (l, CB_ADDSTRING, 0, (LPARAM) L"Türkçe");
    SendMessageW (l, CB_ADDSTRING, 0, (LPARAM) L"English");
    SendMessageW (l, CB_SETCURSEL, lang, 0);
    Ctl (L"STATIC", L"", 0, ID_PROFLABEL, font);
    Ctl (L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_TABSTOP, ID_PROFILE, font);
    Ctl (L"STATIC", L"", 0, ID_SUMMARY, font);
    Ctl (L"BUTTON", L"", BS_AUTOCHECKBOX | WS_TABSTOP, ID_WEAPONSTAY, font);
    Ctl (L"BUTTON", L"", BS_AUTOCHECKBOX | WS_TABSTOP, ID_TEAMEXIT, font);
    Ctl (L"STATIC", L"", 0, ID_HELP, font);
    Ctl (L"BUTTON", L"", BS_DEFPUSHBUTTON | WS_TABSTOP, ID_PLAY, big);
    Ctl (L"BUTTON", L"", BS_PUSHBUTTON | WS_TABSTOP, ID_CLOSE, font);
    Ctl (L"STATIC", L"", 0, ID_STATUS, font);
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
            else if (id == ID_CONTINUE && code == BN_CLICKED)
                Continue ();
            else if ((id == ID_CLOSE && code == BN_CLICKED) || id == IDCANCEL)
            {
                SaveSettings ();
                DestroyWindow (h);
            }
            else if (id == ID_MORE && code == BN_CLICKED)
            {
                showMore = !showMore;
                Layout ();
            }
            else if (id == ID_ADDMOD && code == BN_CLICKED)
                RunModTool (0);
            else if (id == ID_ADDMAP && code == BN_CLICKED)
                RunModTool (1);
            else if (id == ID_EDITOR && code == BN_CLICKED)
                StartEditor (0);
            else if (id == ID_GAME && code == CBN_SELCHANGE)
            {
                FillSub ();
                FillEpisodes ();
                FillStart ();
                Layout ();
            }
            else if (id == ID_SUB && code == CBN_SELCHANGE)
            {
                FillEpisodes ();
                FillStart ();
                Layout ();
            }
            else if ((id == ID_SPLIT || id == ID_HOST || id == ID_JOIN) &&
                code == BN_CLICKED)
            {
                FillStart ();
                Layout ();
            }
            else if ((id == ID_START || id == ID_PLAYERS || id == ID_PROFILE) &&
                code == CBN_SELCHANGE)
                Layout ();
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
    ncm.lfMessageFont.lfHeight = -MulDiv (12, dpi, 72);
    big = CreateFontIndirectW (&ncm.lfMessageFont);

    FindGames ();
    FindTools ();

    WNDCLASSW wc;
    memset (&wc, 0, sizeof (wc));
    wc.lpfnWndProc = WndProc;
    wc.hInstance = inst;
    wc.hCursor = LoadCursor (NULL, IDC_ARROW);
    wc.hIcon = LoadIconW (inst, MAKEINTRESOURCEW (1));
    wc.hbrBackground = GetSysColorBrush (COLOR_WINDOW);
    wc.lpszClassName = L"Wolf3DCoopLauncher";
    RegisterClassW (&wc);

    const DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
    wnd = CreateWindowExW (0, wc.lpszClassName, APPNAME, style,
        CW_USEDEFAULT, CW_USEDEFAULT, S (560), S (600), NULL, NULL, inst, NULL);
    /* your own icon: icon.ico next to the launcher (window and taskbar) */
    {
        wchar_t ico[MAX_PATH];
        swprintf (ico, MAX_PATH, L"%ls\\icon.ico", root);
        if (FileExists (ico))
        {
            HICON bigIcon = (HICON) LoadImageW (NULL, ico, IMAGE_ICON,
                GetSystemMetrics (SM_CXICON), GetSystemMetrics (SM_CYICON), LR_LOADFROMFILE);
            HICON smallIcon = (HICON) LoadImageW (NULL, ico, IMAGE_ICON,
                GetSystemMetrics (SM_CXSMICON), GetSystemMetrics (SM_CYSMICON), LR_LOADFROMFILE);
            if (bigIcon) SendMessageW (wnd, WM_SETICON, ICON_BIG, (LPARAM) bigIcon);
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
