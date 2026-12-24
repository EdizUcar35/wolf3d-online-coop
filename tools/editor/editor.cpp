// editor.cpp - the co-op map editor (splitwolf-editor.exe).
//
// A small program in the game's own look: the game's palette, font, walls
// and sprites. It opens maps from the "My maps" collection, the base games
// (read-only: changes are saved into the collection) and data mods, shows
// what a level will look like in 3D, checks it for co-op problems (where
// players 2-4 appear, room at the exit, enemy copies, doors, the border)
// and starts a split-screen test game with 1-4 players.
//
//   splitwolf-editor --root <launcher folder> [--en] [--import <GAMEMAPS or zip>]
//   splitwolf-editor --selftest <out dir> --root <folder>   (pictures of every screen)
//
// Without --root the launcher folder is two levels above the program
// (it lives in games\<game>\ next to SDL2.dll).

#include "wolfdata.h"
#include "wolfcommon.h"
#include "wolfgfx.h"
#include "mapinfo.h"
#include "mapcheck.h"
#include "view3d.h"

#include <SDL.h>

#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <algorithm>
#include <map>
#include <memory>
#include <string>
#include <vector>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <sys/wait.h>
#include <unistd.h>
#endif

using namespace WolfData;
using namespace WolfCommon;
using namespace MapInfo;
using WolfGfx::Canvas;
using WolfGfx::Pic;

static bool en = false;
static const char *L (const char *tr, const char *eng) { return en ? eng : tr; }

static std::string Fmt (const char *f, ...)
{
    char buf[1024];
    va_list ap;
    va_start (ap, f);
    vsnprintf (buf, sizeof (buf), f, ap);
    va_end (ap);
    return buf;
}

//==========================================================================
// layout (canvas pixels; the window scales it)

enum { CW = 800, CH = 500 };
enum { MX = 4, MY = 20, MW = 448, MH = 448 };           // map view
enum { PX = 458, PW = 338 };                            // right panel
enum { GRIDY = 40, GRIDH = 252, ICON = 32, STEP = 37, COLS = 9 };
enum { OPTY = 296, INFOY = 352, BTNY = 386, BTNW = 81, BTNH = 22 };
enum { STATY = 472 };

struct Colours { uint8_t bg, bord, bord2, deact, text, hi, read, floor, grid; };
static const Colours wolfColours = { 0x2d, 0x29, 0x23, 0x2b, 0x17, 0x13, 0x4a, 0x19, 0x1c };
static const Colours spearColours = { 0x9d, 0x99, 0x93, 0x9b, 0x17, 0x13, 0x4a, 0x19, 0x1c };

//==========================================================================
// what is being edited

enum SourceKind { SRC_COLLECTION, SRC_BASE, SRC_MOD, SRC_FILE, SRC_NEW };

struct Source
{
    SourceKind kind = SRC_NEW;
    int base = -1;                      // index into bases
    std::string dir;                    // mod / collection folder, or the file's folder
    std::string label;
    std::string file;                   // SRC_FILE: the GAMEMAPS file
};

struct App
{
    std::string root;
    std::vector<Base> bases;
    std::vector<Source> sources;        // for the open dialog
    std::map<std::string, std::unique_ptr<WolfGfx::Data> > gfxCache;
    WolfGfx::Data *gfx = nullptr;
    const Colours *col = &wolfColours;
    const Game *game = nullptr;

    Source src;                         // the open map's source
    MapSet set;                         // all maps of that source
    int slot = 0;
    Map map;                            // the map being edited
    bool dirty = false;
    bool haveMap = false;

    // view
    int zoomIdx = 0;
    double vx = 0, vy = 0;              // top-left square shown
    int hoverX = -1, hoverY = -1;

    // palette
    int tab = 0, sel = 0, palScroll = 0;
    int optDir = 1, optTier = 0, viewTier = 2, testPlayers = 2;
    bool optPatrol = false;

    // tools
    bool painting = false, erasing = false, rect = false;
    int rectX0 = 0, rectY0 = 0;
    std::vector<std::pair<std::vector<uint16_t>, std::vector<uint16_t> > > undo, redo;

    // modes
    enum Mode { M_EDIT, M_OPEN, M_SAVEAS, M_3D, M_CHECK, M_RENAME, M_QUIT } mode = M_EDIT;
    int openSource = 0, openSel = -1;
    MapSet openSet;
    std::map<int, std::string> openUsed;    // collection slots in use (open dialog)
    Collection saveColl;                    // the collection shown by "save as"
    bool saveThenTest = false;
    std::vector<MapCheck::Issue> issues;
    int flashX = -1, flashY = -1;
    std::string renameText;
    View3D::Camera cam;
    std::string status, message;
    Uint32 messageTime = 0;
} app;

static Canvas cv;

static const WolfGfx::Font &Small () { return app.gfx->font[0]; }
static const WolfGfx::Font &Big () { return app.gfx->font[1]; }

static void Message (const std::string &m)
{
    app.message = m;
    app.messageTime = SDL_GetTicks ();
}

//==========================================================================
// palette entries

enum Tab { T_WALL, T_DOOR, T_FLOOR, T_OBJECT, T_ITEM, T_ENEMY, NUM_TABS };
enum Special { X_NONE, X_START, X_ENEMY };
enum IconKind { I_WALL, I_SPRITE, I_AREA, I_SYMBOL };

struct Entry
{
    int plane = 0, code = 0;
    IconKind icon = I_WALL;
    int pic = 0;                        // wall page or sprite number
    Special special = X_NONE;
    int enemy = -1;
    std::string tr, en;
};

static std::vector<Entry> entries[NUM_TABS];

static void BuildPalette ()
{
    for (auto &e : entries)
        e.clear ();
    const Game &g = *app.game;
    const int doorWall = app.gfx->doorWall;
    for (int t = 1; t <= 63; t++)
        if ((t - 1) * 2 + 1 < doorWall)
        {
            Entry e;
            e.plane = 0;
            e.code = t;
            e.icon = I_WALL;
            e.pic = (t - 1) * 2;
            e.tr = t == ELEVATOR ? "Asansör şalteri (çıkış)" : Fmt ("Duvar %d", t);
            e.en = t == ELEVATOR ? "Elevator switch (exit)" : Fmt ("Wall %d", t);
            entries[T_WALL].push_back (e);
        }
    struct D { int code, page; const char *tr, *en; };
    const D doors[] = { { 90, 0, "Kapı", "Door" }, { 92, 6, "Altın anahtarlı kapı", "Gold key door" },
        { 94, 6, "Gümüş anahtarlı kapı", "Silver key door" }, { 100, 4, "Asansör kapısı", "Elevator door" } };
    for (const D &d : doors)
    {
        Entry e;
        e.plane = 0;
        e.code = d.code;
        e.pic = doorWall + d.page;
        e.tr = d.tr;
        e.en = d.en;
        entries[T_DOOR].push_back (e);
    }
    for (int a = DEFAULTFLOOR; a <= LASTAREA; a++)
    {
        Entry e;
        e.plane = 0;
        e.code = a;
        e.icon = I_AREA;
        e.tr = Fmt ("Zemin, alan %d", a - FIRSTAREA);
        e.en = Fmt ("Floor, area %d", a - FIRSTAREA);
        entries[T_FLOOR].push_back (e);
    }
    {
        Entry e;
        e.plane = 0;
        e.icon = I_AREA;
        e.code = AMBUSH;
        e.tr = "Pusu zemini: üstündeki düşman ses duymaz, seni görene kadar bekler";
        e.en = "Ambush floor: the enemy on it does not hear, waits until it sees you";
        entries[T_FLOOR].push_back (e);
        e.code = ALTELEVATOR;
        e.tr = "Gizli çıkış zemini: şaltere buradan basılırsa gizli bölüme gider";
        e.en = "Secret exit floor: pressing the switch from here goes to the secret level";
        entries[T_FLOOR].push_back (e);
    }
    {
        Entry e;
        e.plane = 1;
        e.icon = I_SYMBOL;
        e.special = X_START;
        e.code = 19;
        e.tr = "Oyuncu başlangıcı (yön aşağıdan; diğer oyuncular yanında doğar)";
        e.en = "Player start (direction below; the others start next to it)";
        entries[T_OBJECT].push_back (e);
    }
    for (const StatDef *d = g.stats; d->code; d++)
    {
        if (!app.gfx->Sprite (d->sprite))       // SplitWolf's own items (from lwmp\)
            continue;
        Entry e;
        e.plane = 1;
        e.code = d->code;
        e.icon = I_SPRITE;
        e.pic = d->sprite;
        e.tr = StatName (d->type, false);
        e.en = StatName (d->type, true);
        if (d->kind == SK_DECO || d->kind == SK_BLOCK)
        {
            e.tr += Fmt (" (%d)", d->code);
            e.en += Fmt (" (%d)", d->code);
        }
        entries[d->kind == SK_DECO || d->kind == SK_BLOCK ? T_OBJECT : T_ITEM].push_back (e);
    }
    for (int a = 0; a < 8; a++)
    {
        Entry e;
        e.plane = 1;
        e.code = 90 + a;
        e.icon = I_SYMBOL;
        e.tr = "Devriye dönüş oku: devriyedeki düşman burada döner";
        e.en = "Patrol arrow: a patrolling enemy turns here";
        entries[T_OBJECT].push_back (e);
    }
    {
        Entry e;
        e.plane = 1;
        e.icon = I_SYMBOL;
        e.code = PUSHWALL;
        e.tr = "İtilebilir duvar: bir duvarın üstüne koy (gizli geçit)";
        e.en = "Push wall: put it on a wall (secret passage)";
        entries[T_OBJECT].push_back (e);
        e.code = VICTORY;
        e.tr = "Oyun sonu karesi: üstüne basınca oyun biter";
        e.en = "Victory tile: stepping on it ends the game";
        entries[T_OBJECT].push_back (e);
    }
    for (int en_ = 0; en_ < NUM_ENEMIES; en_++)
    {
        Entry e;
        e.plane = 1;
        e.icon = I_SPRITE;
        e.special = X_ENEMY;
        e.enemy = en_;
        e.pic = EnemySprite (g, en_);
        e.tr = EnemyName (en_, false);
        e.en = EnemyName (en_, true);
        entries[T_ENEMY].push_back (e);
    }
    const int bossCodes[] = { 124, 214, 197, 215, 179, 196, 160, 178, 224, 225, 226, 227,
        125, 142, 143, 161, 106, 107 };
    for (int c : bossCodes)
    {
        const Obj o = Describe (g, c);
        if (o.kind != K_BOSS && o.kind != K_DEAD)
            continue;
        Entry e;
        e.plane = 1;
        e.code = c;
        e.icon = I_SPRITE;
        e.pic = o.sprite;
        e.tr = o.tr;
        e.en = o.en;
        entries[T_ENEMY].push_back (e);
    }
}

static int StartCode (int dir)
{
    static const int codes[4] = { 20, 19, 22, 21 };     // E N W S
    return codes[dir & 3];
}

static int PaintCode (const Entry &e)
{
    if (e.special == X_START)
        return StartCode (app.optDir);
    if (e.special == X_ENEMY)
        return EnemyCode (e.enemy, app.optPatrol, app.optDir, app.optTier);
    return e.code;
}

static const Entry *Selected ()
{
    auto &list = entries[app.tab];
    return app.sel >= 0 && app.sel < (int) list.size () ? &list[app.sel] : nullptr;
}

//==========================================================================
// loading

static WolfGfx::Data *GfxFor (const Base &b, const std::string &modDir)
{
    std::string key = b.dir + "|" + b.ext + "|" + modDir;
    auto it = app.gfxCache.find (key);
    if (it != app.gfxCache.end ())
        return it->second.get ();
    std::unique_ptr<WolfGfx::Data> d (new WolfGfx::Data);
    std::string err;
    if (!d->Load (b.dir, b.ext, err))
        return nullptr;
    if (!modDir.empty ())
    {
        const std::string v = Join (modDir, "VSWAP." + b.ext);
        if (FileExists (v))
            d->LoadPages (v);
    }
    WolfGfx::Data *p = d.get ();
    app.gfxCache[key] = std::move (d);
    return p;
}

static void FindSources ()
{
    app.sources.clear ();
    for (size_t i = 0; i < app.bases.size (); i++)
    {
        const Base &b = app.bases[i];
        Source c;
        c.kind = SRC_COLLECTION;
        c.base = (int) i;
        c.dir = Join (Join (app.root, "mods"), CollectionFolder (b));
        c.label = Fmt ("%s (%s)", L ("Haritalarım", "My maps"), b.name.c_str ());
        app.sources.push_back (c);
        Source o;
        o.kind = SRC_BASE;
        o.base = (int) i;
        o.dir = b.dir;
        o.label = Fmt ("%s (%s)", b.name.c_str (), L ("orijinal", "original"));
        app.sources.push_back (o);
    }
    // mods: folders with GAMEMAPS of a base game's extension
    const std::string mods = Join (app.root, "mods");
    for (const std::string &d : ListDir (mods, true))
    {
        const std::string dir = Join (mods, d);
        for (size_t i = 0; i < app.bases.size (); i++)
        {
            const Base &b = app.bases[i];
            if (dir == Join (mods, CollectionFolder (b)))
                continue;
            if (!FileExists (Join (dir, DataName (2, b.ext))) && !FileExists (Join (dir, DataName (7, b.ext))))
                continue;
            Source m;
            m.kind = SRC_MOD;
            m.base = (int) i;
            m.dir = dir;
            Ini ini = ReadIni (Join (dir, "mod.ini"));
            std::string name = ini["mod"]["NAME"];
            m.label = Fmt ("%s (%s)", name.empty () ? d.c_str () : name.c_str (), L ("mod", "mod"));
            app.sources.push_back (m);
            break;
        }
    }
}

static bool LoadSourceMaps (const Source &s, MapSet &out)
{
    const Base &b = app.bases[s.base];
    std::string err;
    switch (s.kind)
    {
        case SRC_COLLECTION:
        {
            Collection c;
            if (!LoadCollection (app.root, b, c))
                return false;
            out = c.maps;
            return true;
        }
        case SRC_BASE:
            return LoadBaseMaps (b, out);
        case SRC_MOD:
        {
            const std::string h = Join (s.dir, DataName (3, b.ext)), g = Join (s.dir, DataName (2, b.ext));
            if (FileExists (h) && FileExists (g))
                return LoadMaps (h, g, out, err);
            return LoadBaseMaps (b, out);
        }
        case SRC_FILE:
        {
            std::string h = Join (s.dir, "MAPHEAD." + b.ext);
            for (const std::string &f : ListDir (s.dir, false))
                if (Upper (f) == "MAPHEAD." + Upper (b.ext))
                    h = Join (s.dir, f);
            const bool maptemp = Upper (BaseName (s.file)).substr (0, 7) == "MAPTEMP";
            return LoadMaps (h, s.file, out, err, !maptemp);
        }
        default:
            return false;
    }
}

static int Slots (const Base &b) { return std::min ((int) NUMMAPS, b.episodes * b.maps); }

static void ResetView ()
{
    app.zoomIdx = 0;
    app.vx = app.vy = 0;
    app.undo.clear ();
    app.redo.clear ();
    app.issues.clear ();
}

static void UseBase (int base, const std::string &modDir)
{
    const Base &b = app.bases[base];
    WolfGfx::Data *g = GfxFor (b, modDir);
    if (g)
        app.gfx = g;
    if (!app.gfx)
        return;
    app.game = &GetGame (app.gfx->spear);
    app.col = app.gfx->spear ? &spearColours : &wolfColours;
    BuildPalette ();
    app.sel = std::min (app.sel, (int) entries[app.tab].size () - 1);
}

static bool OpenMap (const Source &s, const MapSet &set, int slot)
{
    if (slot < 0 || slot >= (int) set.maps.size ())
        return false;
    app.src = s;
    app.set = set;
    app.slot = slot;
    app.map = set.maps[slot];
    if (!app.map.present || app.map.width != 64 || app.map.height != 64)
    {
        Message (L ("Bu yerde 64x64 harita yok.", "No 64x64 map in this slot."));
        return false;
    }
    app.haveMap = true;
    app.dirty = false;
    UseBase (s.base, s.kind == SRC_MOD ? s.dir : "");
    ResetView ();
    app.mode = App::M_EDIT;
    return true;
}

// a new map: walls everywhere, one room with the start and the exit switch
static void NewMap (int base)
{
    Source s;
    s.kind = SRC_NEW;
    s.base = base;
    s.label = L ("Yeni harita", "New map");
    MapSet set;
    LoadBaseMaps (app.bases[base], set);
    Map m;
    m.present = true;
    m.name = en ? "New map" : "Yeni harita";
    m.Clear (64, 64);
    for (int i = 0; i < 64 * 64; i++)
        m.plane[0][i] = 1;
    for (int y = 28; y < 36; y++)
        for (int x = 27; x < 37; x++)
            m.At (0, x, y) = DEFAULTFLOOR;
    m.At (0, 32, 27) = ELEVATOR;                        // exit switch in the north wall
    m.At (1, 32, 34) = 19;                              // start, facing north
    const int slot = CollectionSlots (app.bases[base]).empty () ? 0 : CollectionSlots (app.bases[base])[0];
    set.maps[slot] = m;
    OpenMap (s, set, slot);
    app.dirty = true;
}

//==========================================================================
// saving

static bool WriteMod (std::string &err)
{
    const Base &b = app.bases[app.src.base];
    const std::string h = Join (app.src.dir, DataName (3, b.ext)), g = Join (app.src.dir, DataName (2, b.ext));
    // the mod's own files are kept once as .yedek before the first save
    for (const std::string &f : { h, g })
        if (FileExists (f) && !FileExists (f + ".yedek"))
            CopyFileTo (f, f + ".yedek");
    app.set.maps[app.slot] = app.map;
    return SaveMaps (h, g, app.set, err);
}

static bool SaveToCollection (int slot, std::string &err)
{
    const Base &b = app.bases[app.src.base];
    Collection c;
    if (!LoadCollection (app.root, b, c))
    {
        err = "cannot read the collection";
        return false;
    }
    c.maps.maps[slot] = app.map;
    c.used[slot] = std::string (L ("editör", "editor")) + " | " + app.map.name;
    if (!SaveCollection (b, c, en, err))
        return false;
    Source s;
    s.kind = SRC_COLLECTION;
    s.base = app.src.base;
    s.dir = c.dir;
    s.label = Fmt ("%s (%s)", L ("Haritalarım", "My maps"), b.name.c_str ());
    app.src = s;
    app.set = c.maps;
    app.slot = slot;
    app.dirty = false;
    FindSources ();
    return true;
}

static void EnterSaveAs ()
{
    app.saveColl = Collection ();
    LoadCollection (app.root, app.bases[app.src.base], app.saveColl);
    app.mode = App::M_SAVEAS;
}

static void Save (bool forceAs)
{
    std::string err;
    if (!forceAs && app.src.kind == SRC_COLLECTION)
    {
        if (SaveToCollection (app.slot, err))
        {
            std::string where;
            SlotName (app.bases[app.src.base], app.slot, en, where);
            Message (Fmt (L ("Kaydedildi: Haritalarım, %s", "Saved: My maps, %s"), where.c_str ()));
        }
        else
            Message (Fmt (L ("Kaydedilemedi: %s", "Could not save: %s"), err.c_str ()));
        return;
    }
    if (!forceAs && app.src.kind == SRC_MOD)
    {
        if (WriteMod (err))
        {
            app.dirty = false;
            Message (Fmt (L ("Kaydedildi: %s (eski dosyalar .yedek olarak duruyor)",
                "Saved: %s (the old files are kept as .yedek)"), BaseName (app.src.dir).c_str ()));
        }
        else
            Message (Fmt (L ("Kaydedilemedi: %s", "Could not save: %s"), err.c_str ()));
        return;
    }
    EnterSaveAs ();
}

//==========================================================================
// editing

static void PushUndo ()
{
    app.undo.push_back ({ app.map.plane[0], app.map.plane[1] });
    if (app.undo.size () > 200)
        app.undo.erase (app.undo.begin ());
    app.redo.clear ();
}

static void Undo (bool re)
{
    auto &from = re ? app.redo : app.undo;
    auto &to = re ? app.undo : app.redo;
    if (from.empty ())
        return;
    to.push_back ({ app.map.plane[0], app.map.plane[1] });
    app.map.plane[0] = from.back ().first;
    app.map.plane[1] = from.back ().second;
    from.pop_back ();
    app.dirty = true;
}

static bool In (int x, int y) { return x >= 0 && y >= 0 && x < 64 && y < 64; }

static int NeighbourArea (int x, int y)
{
    const int d[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
    for (auto &dd : d)
        if (In (x + dd[0], y + dd[1]))
        {
            const int t = app.map.At (0, x + dd[0], y + dd[1]);
            if (t >= DEFAULTFLOOR && t <= LASTAREA)
                return t;
        }
    return DEFAULTFLOOR;
}

// one square: paint with the selected entry, or erase in the entry's plane
static void PaintAt (int x, int y, bool erase)
{
    if (!In (x, y))
        return;
    const Entry *e = Selected ();
    if (!e)
        return;
    Map &m = app.map;
    if (erase)
    {
        if (e->plane == 0)
        {
            if (!IsFloor (m.At (0, x, y)))
                m.At (0, x, y) = NeighbourArea (x, y);
            if (m.At (1, x, y) == PUSHWALL)
                m.At (1, x, y) = 0;
        }
        else
            m.At (1, x, y) = 0;
        app.dirty = true;
        return;
    }
    if (e->plane == 0)
    {
        int code = e->code;
        if (IsDoor (code))
        {
            const bool ew = IsWall (In (x - 1, y) ? m.At (0, x - 1, y) : 1) &&
                IsWall (In (x + 1, y) ? m.At (0, x + 1, y) : 1);
            const bool ns = IsWall (In (x, y - 1) ? m.At (0, x, y - 1) : 1) &&
                IsWall (In (x, y + 1) ? m.At (0, x, y + 1) : 1);
            code = (code & ~1) + (ew && !ns ? 1 : 0);   // walls left and right: horizontal door
        }
        m.At (0, x, y) = code;
        // walls and doors carry no objects (but a wall can be a push wall)
        if ((IsWall (code) && m.At (1, x, y) != PUSHWALL) || IsDoor (code))
            m.At (1, x, y) = 0;
    }
    else
    {
        const int code = PaintCode (*e);
        const int t = m.At (0, x, y);
        if (code == PUSHWALL ? !IsWall (t) : !IsFloor (t))
        {
            Message (code == PUSHWALL ? L ("İtilebilir duvar bir duvarın üstüne konur.", "A push wall goes on a wall.")
                : L ("Nesneler zemine konur (duvara ya da kapıya değil).", "Objects go on floors (not walls or doors)."));
            return;
        }
        if (e->special == X_START)                     // one start: move it
            for (int i = 0; i < 64 * 64; i++)
                if (m.plane[1][i] >= 19 && m.plane[1][i] <= 22)
                    m.plane[1][i] = 0;
        m.At (1, x, y) = code;
    }
    app.dirty = true;
}

static void FillAt (int x, int y)
{
    const Entry *e = Selected ();
    if (!e || !In (x, y))
        return;
    if (e->plane != 0)
    {
        Message (L ("Doldurma yalnız duvar, kapı ve zeminle çalışır.", "Fill works with walls, doors and floors only."));
        return;
    }
    Map &m = app.map;
    const int from = m.At (0, x, y), to = e->code;
    if (from == to)
        return;
    std::vector<int> stack = { y * 64 + x };
    int n = 0;
    while (!stack.empty () && n < 4096)
    {
        const int i = stack.back ();
        stack.pop_back ();
        const int cx = i % 64, cy = i / 64;
        if (m.plane[0][i] != from)
            continue;
        PaintAt (cx, cy, false);
        n++;
        if (m.plane[0][i] == from)
            continue;
        if (cx > 0) stack.push_back (i - 1);
        if (cx < 63) stack.push_back (i + 1);
        if (cy > 0) stack.push_back (i - 64);
        if (cy < 63) stack.push_back (i + 64);
    }
}

static void RectAt (int x0, int y0, int x1, int y1, bool erase)
{
    if (x0 > x1) std::swap (x0, x1);
    if (y0 > y1) std::swap (y0, y1);
    const Entry *e = Selected ();
    if (e && e->plane == 1 && !erase)
    {
        Message (L ("Dikdörtgen yalnız duvar, kapı ve zeminle çalışır.", "Rectangles work with walls, doors and floors only."));
        return;
    }
    for (int y = y0; y <= y1; y++)
        for (int x = x0; x <= x1; x++)
            PaintAt (x, y, erase);
}

static void PickAt (int x, int y)
{
    if (!In (x, y))
        return;
    const int c1 = app.map.At (1, x, y), c0 = app.map.At (0, x, y);
    auto find = [&] (int tab, int code) {
        for (size_t i = 0; i < entries[tab].size (); i++)
            if (entries[tab][i].code == code && entries[tab][i].special == X_NONE)
            {
                app.tab = tab;
                app.sel = (int) i;
                app.palScroll = 0;
                return true;
            }
        return false;
    };
    if (c1)
    {
        const Obj o = Describe (*app.game, c1);
        if (o.kind == K_ENEMY)
        {
            app.tab = T_ENEMY;
            app.sel = o.enemy;
            app.optPatrol = o.patrol;
            app.optDir = o.dir;
            app.optTier = o.tier;
            return;
        }
        if (o.kind == K_START)
        {
            app.tab = T_OBJECT;
            app.sel = 0;
            app.optDir = o.dir;
            return;
        }
        if (find (T_OBJECT, c1) || find (T_ITEM, c1) || find (T_ENEMY, c1))
            return;
    }
    if (IsDoor (c0) && find (T_DOOR, c0 & ~1))
        return;
    if (find (T_WALL, c0) || find (T_FLOOR, c0))
        return;
}

//==========================================================================
// drawing helpers

static const int zooms[] = { 7, 10, 14, 20, 28 };
static int TS () { return zooms[app.zoomIdx]; }

static void ClampView ()
{
    const double visible = (double) MW / TS ();
    app.vx = std::max (0.0, std::min (app.vx, 64 - visible));
    app.vy = std::max (0.0, std::min (app.vy, 64 - visible));
}

static bool ScreenToTile (int sx, int sy, int &tx, int &ty)
{
    if (sx < MX || sy < MY || sx >= MX + MW || sy >= MY + MH)
        return false;
    tx = (int) floor (app.vx + (double) (sx - MX) / TS ());
    ty = (int) floor (app.vy + (double) (sy - MY) / TS ());
    return In (tx, ty);
}

static void TileToScreen (int tx, int ty, int &sx, int &sy)
{
    sx = MX + (int) floor ((tx - app.vx) * TS ());
    sy = MY + (int) floor ((ty - app.vy) * TS ());
}

static void Button (int x, int y, int w, int h, const std::string &text, bool active, bool hover)
{
    const Colours &c = *app.col;
    cv.Fill (x, y, w, h, active ? c.bord : c.deact);
    cv.Frame (x, y, w, h, hover ? c.hi : c.bord2);
    cv.TextCenter (Small (), x + w / 2, y + (h - Small ().height) / 2 + 1,
        active ? c.read : hover ? c.hi : c.text, text);
}

static int mouseX = -1, mouseY = -1;
static bool Hover (int x, int y, int w, int h)
{
    return mouseX >= x && mouseY >= y && mouseX < x + w && mouseY < y + h;
}

static uint8_t AreaColour (int code)
{
    if (code == AMBUSH)
        return 0x28;
    if (code == ALTELEVATOR)
        return 0x6f;
    static const uint8_t c[] = { 0x19, 0x31, 0x45, 0x58, 0x6c, 0x7d, 0x91, 0xa4,
        0xb8, 0xca, 0x2c, 0x3e, 0x52, 0x66, 0x78, 0x8b, 0x9f, 0xb2 };
    return c[(code - DEFAULTFLOOR) % (sizeof (c) / sizeof (c[0]))];
}

static void Arrow (int cx, int cy, int r, int dir8, uint8_t colour)
{
    const double a = dir8 * M_PI / 4;
    const int ex = cx + (int) lround (cos (a) * r), ey = cy - (int) lround (sin (a) * r);
    const int bx = cx - (int) lround (cos (a) * r), by = cy + (int) lround (sin (a) * r);
    cv.Line (bx, by, ex, ey, colour);
    for (int s = -1; s <= 1; s += 2)
    {
        const double b = a + M_PI + s * 0.6;
        cv.Line (ex, ey, ex + (int) lround (cos (b) * r * 0.7), ey - (int) lround (sin (b) * r * 0.7), colour);
    }
}

static void DrawIcon (const Entry &e, int x, int y, int size)
{
    const Colours &c = *app.col;
    switch (e.icon)
    {
        case I_WALL:
            if (const Pic *p = app.gfx->Wall (e.pic))
                cv.Draw (*p, x, y, size, size);
            break;
        case I_SPRITE:
            cv.Fill (x, y, size, size, c.floor);
            if (const Pic *p = app.gfx->Sprite (e.pic))
                cv.Draw (*p, x, y, size, size);
            break;
        case I_AREA:
            cv.Fill (x, y, size, size, AreaColour (e.code));
            cv.TextCenter (Small (), x + size / 2, y + (size - Small ().height) / 2,
                0x0f, e.code == AMBUSH ? "P" : e.code == ALTELEVATOR ? "G" : std::to_string (e.code - FIRSTAREA));
            break;
        case I_SYMBOL:
            cv.Fill (x, y, size, size, c.floor);
            if (e.special == X_START)
            {
                static const int d8[4] = { 0, 2, 4, 6 };
                Arrow (x + size / 2, y + size / 2, size / 3, d8[app.optDir], 0x0a);
            }
            else if (e.code >= 90 && e.code <= 97)
                Arrow (x + size / 2, y + size / 2, size / 3, e.code - 90, 0x0f);
            else if (e.code == PUSHWALL)
            {
                if (const Pic *p = app.gfx->Wall (0))
                    cv.Draw (*p, x, y, size, size);
                cv.Frame (x + 2, y + 2, size - 4, size - 4, 0x0e);
                cv.TextCenter (Small (), x + size / 2, y + (size - Small ().height) / 2, 0x0e, "P");
            }
            else if (e.code == VICTORY)
            {
                cv.Line (x + 4, y + 4, x + size - 5, y + size - 5, 0x0c);
                cv.Line (x + size - 5, y + 4, x + 4, y + size - 5, 0x0c);
            }
            break;
    }
}

//==========================================================================
// screens

static const char *TabName (int t)
{
    static const char *tr[] = { "Duvar", "Kapı", "Zemin", "Nesne", "Eşya", "Düşman" };
    static const char *eng[] = { "Walls", "Doors", "Floor", "Objects", "Items", "Enemies" };
    return en ? eng[t] : tr[t];
}

static std::string SourceTitle ()
{
    if (!app.haveMap)
        return "";
    const Base &b = app.bases[app.src.base];
    std::string where;
    SlotName (b, app.slot, en, where);
    std::string s = app.src.label;
    if (app.src.kind != SRC_NEW)
        s += ", " + where;
    return s + ": " + app.map.name + (app.dirty ? " *" : "");
}

static void DrawMap ()
{
    const Colours &c = *app.col;
    const Map &m = app.map;
    const Game &g = *app.game;
    const int ts = TS ();
    cv.Fill (MX, MY, MW, MH, 0);
    cv.Clip (MX, MY, MW, MH);
    const int x0 = std::max (0, (int) floor (app.vx)), y0 = std::max (0, (int) floor (app.vy));
    const int x1 = std::min (63, (int) ceil (app.vx + (double) MW / ts)), y1 = std::min (63, (int) ceil (app.vy + (double) MH / ts));
    for (int y = y0; y <= y1; y++)
        for (int x = x0; x <= x1; x++)
        {
            int sx, sy;
            TileToScreen (x, y, sx, sy);
            const int t = m.At (0, x, y);
            if (IsWall (t))
            {
                if (const Pic *p = app.gfx->Wall ((t - 1) * 2))
                    cv.Draw (*p, sx, sy, ts, ts);
                else
                    cv.Fill (sx, sy, ts, ts, 0x0d);
            }
            else if (IsDoor (t))
            {
                cv.Fill (sx, sy, ts, ts, c.floor);
                const int lock = DoorLock (t);
                const uint8_t dc = lock == 1 ? 0x0e : lock == 2 ? 0x0b : lock == 5 ? 0x09 : 0x06;
                const int th = std::max (2, ts / 4);
                if (DoorVertical (t))
                    cv.Fill (sx + ts / 2 - th / 2, sy, th, ts, dc);
                else
                    cv.Fill (sx, sy + ts / 2 - th / 2, ts, th, dc);
            }
            else if (IsFloor (t))
            {
                const bool areas = app.tab == T_FLOOR;
                cv.Fill (sx, sy, ts, ts, areas || t == AMBUSH || t == ALTELEVATOR ? AreaColour (t) : c.floor);
                if (ts >= 14)
                {
                    cv.HLine (sx, sx + ts - 1, sy, c.grid);
                    cv.VLine (sx, sy, sy + ts - 1, c.grid);
                }
                if (areas && ts >= 20)
                    cv.Text (Small (), sx + 2, sy + 2, 0x0f, std::to_string (t - FIRSTAREA));
            }
            else
            {
                cv.Fill (sx, sy, ts, ts, 0x0d);         // a code the game does not know
                cv.Line (sx, sy, sx + ts - 1, sy + ts - 1, 0);
            }
            const int code = m.At (1, x, y);
            if (!code)
                continue;
            const Obj o = Describe (g, code);
            if (o.sprite >= 0)
            {
                if (const Pic *p = app.gfx->Sprite (o.sprite))
                    cv.Draw (*p, sx, sy, ts, ts);
            }
            switch (o.kind)
            {
                case K_START:
                {
                    static const int d8[4] = { 0, 2, 4, 6 };
                    Arrow (sx + ts / 2, sy + ts / 2, std::max (2, ts / 2 - 1), d8[o.dir], 0x0a);
                    break;
                }
                case K_ARROW:
                    Arrow (sx + ts / 2, sy + ts / 2, std::max (2, ts / 2 - 2), o.dir, 0x0f);
                    break;
                case K_PUSHWALL:
                    cv.Frame (sx + 1, sy + 1, ts - 2, ts - 2, 0x0e);
                    break;
                case K_VICTORY:
                    cv.Line (sx + 1, sy + 1, sx + ts - 2, sy + ts - 2, 0x0c);
                    cv.Line (sx + ts - 2, sy + 1, sx + 1, sy + ts - 2, 0x0c);
                    break;
                case K_ENEMY:
                    if (ts >= 10)
                    {
                        static const uint8_t tierCol[3] = { 0x0a, 0x0e, 0x0c };
                        cv.Fill (sx + 1, sy + 1, 3, 3, tierCol[o.tier]);
                        if (o.patrol)
                            cv.Fill (sx + ts - 4, sy + 1, 3, 3, 0x0b);
                    }
                    if (ts >= 20)
                    {
                        static const int d8[4] = { 0, 2, 4, 6 };
                        Arrow (sx + ts - 6, sy + ts - 6, 4, d8[o.dir], 0x0f);
                    }
                    if (o.tier > app.viewTier)                  // hidden at this difficulty
                        for (int yy = sy; yy < sy + ts; yy += 2)
                            cv.HLine (sx, sx + ts - 1, yy, 0);
                    break;
                case K_UNKNOWN:
                    cv.TextCenter (Small (), sx + ts / 2, sy + (ts - Small ().height) / 2, 0x0d, "?");
                    break;
                default:
                    break;
            }
        }

    // where players 2-4 appear
    const std::vector<MapCheck::Spawn> sp = MapCheck::Spawns (m, g, 4);
    static const uint8_t pc[4] = { 0x0a, 0x0c, 0x0e, 0x0b };
    for (size_t i = 0; i < sp.size (); i++)
    {
        if (sp[i].x < 0)
            continue;
        int sx, sy;
        TileToScreen (sp[i].x, sp[i].y, sx, sy);
        cv.Frame (sx + 1, sy + 1, ts - 2, ts - 2, pc[i + 1]);
        if (ts >= 10)
            cv.TextCenter (Small (), sx + ts / 2, sy + (ts - Small ().height) / 2 + 1, pc[i + 1], std::to_string (i + 2));
    }

    // rectangle being drawn, hovered square, a square from the check list
    if (app.rect && In (app.hoverX, app.hoverY))
    {
        int ax, ay, bx, by;
        TileToScreen (std::min (app.rectX0, app.hoverX), std::min (app.rectY0, app.hoverY), ax, ay);
        TileToScreen (std::max (app.rectX0, app.hoverX) + 1, std::max (app.rectY0, app.hoverY) + 1, bx, by);
        cv.Frame (ax, ay, bx - ax, by - ay, c.read);
    }
    else if (In (app.hoverX, app.hoverY))
    {
        int sx, sy;
        TileToScreen (app.hoverX, app.hoverY, sx, sy);
        cv.Frame (sx, sy, ts, ts, 0x0f);
    }
    if (In (app.flashX, app.flashY) && (SDL_GetTicks () / 250) % 2 == 0)
    {
        int sx, sy;
        TileToScreen (app.flashX, app.flashY, sx, sy);
        cv.Frame (sx - 2, sy - 2, ts + 4, ts + 4, c.read);
        cv.Frame (sx - 3, sy - 3, ts + 6, ts + 6, c.read);
    }
    cv.NoClip ();
    cv.Frame (MX - 1, MY - 1, MW + 2, MH + 2, c.bord2);
}

static std::string Describe0 (int t)
{
    if (IsWall (t))
        return t == ELEVATOR ? L ("asansör şalteri", "elevator switch") : Fmt (L ("duvar %d", "wall %d"), t);
    if (IsDoor (t))
    {
        const int lock = DoorLock (t);
        return Fmt ("%s (%d)", lock == 1 ? L ("altın kapı", "gold door") : lock == 2 ? L ("gümüş kapı", "silver door")
            : lock == 5 ? L ("asansör kapısı", "elevator door") : L ("kapı", "door"), t);
    }
    if (t == AMBUSH)
        return L ("pusu zemini", "ambush floor");
    if (t == ALTELEVATOR)
        return L ("gizli çıkış zemini", "secret exit floor");
    if (IsFloor (t))
        return Fmt (L ("zemin, alan %d", "floor, area %d"), t - FIRSTAREA);
    return Fmt (L ("geçersiz kod %d", "invalid code %d"), t);
}

static void DrawPanel ()
{
    const Colours &c = *app.col;
    cv.Fill (PX, MY, PW, STATY - MY - 4, c.bg);
    cv.Frame (PX, MY, PW, STATY - MY - 4, c.bord2);
    // tabs
    const int tw = (PW - 4) / NUM_TABS;
    for (int t = 0; t < NUM_TABS; t++)
        Button (PX + 2 + t * tw, MY + 2, tw - 2, 16, TabName (t), t == app.tab, Hover (PX + 2 + t * tw, MY + 2, tw - 2, 16));
    // palette
    auto &list = entries[app.tab];
    cv.Clip (PX + 2, GRIDY, PW - 4, GRIDH);
    for (size_t i = 0; i < list.size (); i++)
    {
        const int row = (int) i / COLS - app.palScroll, col = (int) i % COLS;
        const int x = PX + 6 + col * STEP, y = GRIDY + 2 + row * STEP;
        if (y + ICON < GRIDY || y > GRIDY + GRIDH)
            continue;
        DrawIcon (list[i], x, y, ICON);
        if ((int) i == app.sel)
        {
            cv.Frame (x - 2, y - 2, ICON + 4, ICON + 4, c.read);
            cv.Frame (x - 1, y - 1, ICON + 2, ICON + 2, c.read);
        }
        else if (Hover (x, y, ICON, ICON))
            cv.Frame (x - 1, y - 1, ICON + 2, ICON + 2, c.hi);
    }
    cv.NoClip ();
    const int rows = ((int) list.size () + COLS - 1) / COLS;
    if (rows * STEP > GRIDH)
    {
        const int barH = GRIDH * GRIDH / (rows * STEP);
        const int barY = GRIDY + app.palScroll * STEP * GRIDH / (rows * STEP);
        cv.Fill (PX + PW - 5, barY, 3, barH, c.bord);
    }

    // options
    int y = OPTY;
    const Entry *e = Selected ();
    const bool dirOpt = e && (e->special == X_ENEMY || e->special == X_START);
    if (dirOpt)
    {
        cv.Text (Small (), PX + 6, y + 4, c.text, L ("Yön:", "Facing:"));
        static const char *dTr[4] = { "Doğu", "Kuzey", "Batı", "Güney" };
        static const char *dEn[4] = { "East", "North", "West", "South" };
        for (int d = 0; d < 4; d++)
            Button (PX + 70 + d * 66, y, 62, 16, en ? dEn[d] : dTr[d], app.optDir == d, Hover (PX + 70 + d * 66, y, 62, 16));
    }
    if (e && e->special == X_ENEMY)
    {
        y += 19;
        cv.Text (Small (), PX + 6, y + 4, c.text, L ("Duruş:", "Stance:"));
        Button (PX + 70, y, 95, 16, L ("Bekler", "Stands"), !app.optPatrol, Hover (PX + 70, y, 95, 16));
        Button (PX + 169, y, 95, 16, L ("Devriye", "Patrols"), app.optPatrol, Hover (PX + 169, y, 95, 16));
        y += 19;
        cv.Text (Small (), PX + 6, y + 4, c.text, L ("Zorluk:", "From:"));
        static const char *tTr[3] = { "Her zorluk", "Orta ve üstü", "Yalnız zor" };
        static const char *tEn[3] = { "Every level", "Medium+", "Hard only" };
        for (int t = 0; t < 3; t++)
            Button (PX + 70 + t * 88, y, 84, 16, en ? tEn[t] : tTr[t], app.optTier == t, Hover (PX + 70 + t * 88, y, 84, 16));
    }
    if (app.tab == T_FLOOR)
        cv.Text (Small (), PX + 6, OPTY + 4, c.text, L ("Kapıların iki yanı farklı alan olmalı (ses).", "Both sides of a door should be different areas (sound)."));

    // the selected entry
    if (e)
    {
        std::string name = en ? e->en : e->tr;
        if (e->special != X_NONE)
            name += Fmt ("  [%d]", PaintCode (*e));
        // wrap to two lines
        std::string l1 = name, l2;
        if (Small ().Width (name) > PW - 12)
        {
            size_t cut = name.size ();
            while (cut > 0 && (Small ().Width (name.substr (0, cut)) > PW - 12 || name[cut - 1] != ' '))
                cut--;
            if (cut > 0)
            {
                l1 = name.substr (0, cut);
                l2 = name.substr (cut);
            }
        }
        cv.Text (Small (), PX + 6, INFOY, c.read, l1);
        cv.Text (Small (), PX + 6, INFOY + 12, c.read, l2);
    }

    // buttons
    struct B { const char *tr, *en; };
    static const char *diffTr[3] = { "Kolay", "Orta", "Zor" };
    static const char *diffEn[3] = { "Easy", "Medium", "Hard" };
    const std::string labels[12] = {
        L ("Kaydet F2", "Save F2"), L ("Farklı kaydet", "Save as"), L ("Aç F4", "Open F4"), L ("Yeni", "New"),
        L ("3D F3", "3D F3"), L ("Kontrol F6", "Check F6"), L ("Test F5", "Test F5"),
        Fmt (L ("Oyuncu: %d", "Players: %d"), app.testPlayers),
        L ("Geri al", "Undo"), L ("Yinele", "Redo"), L ("Ad değiştir", "Rename"),
        Fmt ("%s: %s", L ("Zorluk", "Level"), en ? diffEn[app.viewTier] : diffTr[app.viewTier]) };
    for (int i = 0; i < 12; i++)
    {
        const int bx = PX + 5 + (i % 4) * (BTNW + 2), by = BTNY + (i / 4) * (BTNH + 4);
        Button (bx, by, BTNW, BTNH, labels[i], false, Hover (bx, by, BTNW, BTNH));
    }
}

static void DrawStatus ()
{
    const Colours &c = *app.col;
    cv.Fill (0, STATY, CW, CH - STATY, c.bord2);
    std::string line1;
    if (In (app.hoverX, app.hoverY))
    {
        const int t = app.map.At (0, app.hoverX, app.hoverY), o = app.map.At (1, app.hoverX, app.hoverY);
        line1 = Fmt ("%d,%d: %s", app.hoverX, app.hoverY, Describe0 (t).c_str ());
        if (o)
        {
            const Obj d = Describe (*app.game, o);
            line1 += Fmt ("  +  %s (%d)", en ? d.en : d.tr, o);
            if (d.kind == K_ENEMY)
            {
                static const char *tTr[3] = { "her zorlukta", "ortada ve zorda", "yalnız zorda" };
                static const char *tEn[3] = { "every level", "medium and hard", "hard only" };
                line1 += Fmt (", %s%s", en ? tEn[d.tier] : tTr[d.tier], d.patrol ? L (", devriye", ", patrols") : "");
            }
        }
    }
    else
        line1 = L ("Sol tık: çiz   Sağ tık: sil   Orta tık / Alt: seç   Shift+sürükle: dikdörtgen   Ctrl+tık: doldur",
            "Left: paint   Right: erase   Middle / Alt: pick   Shift+drag: rectangle   Ctrl+click: fill");
    cv.Text (Small (), 6, STATY + 3, c.hi, line1);
    std::string line2 = app.message;
    if (line2.empty () || SDL_GetTicks () - app.messageTime > 8000)
        line2 = L ("Tekerlek: yakınlaş   Oklar/sürükle (boşluk): kaydır   Ctrl+Z / Ctrl+Y   2 3 4: diğer oyuncuların doğduğu yer",
            "Wheel: zoom   Arrows/drag (space): scroll   Ctrl+Z / Ctrl+Y   2 3 4: where the other players start");
    cv.Text (Small (), 6, STATY + 15, c.read, line2);
}

static void DrawTitle ()
{
    const Colours &c = *app.col;
    cv.Fill (0, 0, CW, 18, c.bord);
    cv.Text (Small (), 6, 4, c.read, L ("HARİTA EDİTÖRÜ", "MAP EDITOR"));
    cv.Text (Small (), 110, 4, c.hi, SourceTitle ());
}

//--------------------------------------------------------------------------
// dialogs

static int listTop = 44, rowH = 12;

static void DrawOpen ()
{
    const Colours &c = *app.col;
    cv.Fill (0, 18, CW, STATY - 18, c.bg);
    cv.Text (Big (), 10, 22, c.read, L ("Harita aç", "Open a map"));
    // sources
    for (size_t i = 0; i < app.sources.size (); i++)
    {
        const int y = listTop + (int) i * (rowH + 2);
        const bool selc = (int) i == app.openSource;
        if (selc)
            cv.Fill (8, y - 1, 250, rowH + 1, c.bord);
        cv.Text (Small (), 12, y, selc ? c.read : Hover (8, y - 1, 250, rowH + 1) ? c.hi : c.text, app.sources[i].label);
    }
    // maps of that source
    if (app.openSource >= 0 && app.openSource < (int) app.sources.size ())
    {
        const Source &s = app.sources[app.openSource];
        const Base &b = app.bases[s.base];
        const int n = Slots (b);
        const int perCol = 30;
        for (int i = 0; i < n && i < (int) app.openSet.maps.size (); i++)
        {
            const int x = 270 + (i / perCol) * 262, y = listTop + (i % perCol) * rowH;
            const Map &mm = app.openSet.maps[i];
            std::string where;
            if (b.ext == "SOD" || n <= 10)
                where = Fmt ("%2d", i + 1);
            else
                where = Fmt ("%d-%d", i / b.maps + 1, i % b.maps + 1);
            std::string name = mm.present ? mm.name : L ("(boş)", "(empty)");
            if (s.kind == SRC_COLLECTION && app.openUsed.count (i))
                name = "* " + name;
            const bool sl = i == app.openSel;
            if (sl)
                cv.Fill (x - 2, y - 1, 258, rowH, c.bord);
            cv.Text (Small (), x, y, sl ? c.read : Hover (x - 2, y - 1, 258, rowH) ? c.hi : c.text, where);
            cv.Text (Small (), x + 30, y, sl ? c.read : mm.present ? c.text : c.deact, name);
        }
    }
    const std::string bl[3] = { L ("Aç", "Open"), L ("Yeni harita", "New map"), L ("Vazgeç", "Cancel") };
    for (int i = 0; i < 3; i++)
        Button (270 + i * 100, STATY - 30, 94, 22, bl[i], false, Hover (270 + i * 100, STATY - 30, 94, 22));
    cv.Text (Small (), 10, STATY - 26, c.text, L ("* kendi eklediğin haritalar", "* maps you added"));
}

static void DrawSaveAs ()
{
    const Colours &c = *app.col;
    cv.Fill (0, 18, CW, STATY - 18, c.bg);
    const Base &b = app.bases[app.src.base];
    cv.Text (Big (), 10, 22, c.read, Fmt (L ("Haritalarım'a kaydet (%s)", "Save into My maps (%s)"), b.name.c_str ()));
    cv.Text (Small (), 10, 40, c.text, L ("Bir yer seç. Haritayı bitirince oyun o bölümün sıradaki haritasıyla devam eder.",
        "Pick a slot. After the map the game goes on with that episode's next map."));
    const Collection &coll = app.saveColl;
    const std::vector<int> slots = CollectionSlots (b);
    const int perCol = 26;
    for (size_t k = 0; k < slots.size (); k++)
    {
        const int i = slots[k];
        const int x = 10 + ((int) k / perCol) * 262, y = 60 + ((int) k % perCol) * rowH;
        std::string where;
        SlotName (b, i, en, where);
        const bool mine = coll.used.count (i) != 0;
        const std::string name = i < (int) coll.maps.maps.size () && coll.maps.maps[i].present ?
            coll.maps.maps[i].name : "";
        const bool hv = Hover (x - 2, y - 1, 258, rowH);
        if (hv)
            cv.Fill (x - 2, y - 1, 258, rowH, c.bord);
        cv.Text (Small (), x, y, hv ? c.read : c.text, where);
        cv.Text (Small (), x + 120, y, mine ? c.read : c.text, (mine ? "* " : "") + name);
    }
    Button (CW - 110, STATY - 30, 100, 22, L ("Vazgeç", "Cancel"), false, Hover (CW - 110, STATY - 30, 100, 22));
    cv.Text (Small (), 10, STATY - 26, c.text, L ("* senin haritan (üstüne yazılır)", "* your map (gets replaced)"));
}

static void DrawCheck ()
{
    const Colours &c = *app.col;
    cv.Fill (PX, MY, PW, STATY - MY - 4, c.bg);
    cv.Frame (PX, MY, PW, STATY - MY - 4, c.bord2);
    cv.Text (Big (), PX + 6, MY + 4, c.read, L ("Kontrol", "Check"));
    int y = MY + 24;
    static const uint8_t lc[3] = { 0x17, 0x0e, 0x0c };
    static const char *lt[3] = { "-", "!", "X" };
    for (size_t i = 0; i < app.issues.size () && y < STATY - 40; i++)
    {
        const MapCheck::Issue &is = app.issues[i];
        // wrap
        std::vector<std::string> lines;
        std::string rest = is.text;
        while (!rest.empty ())
        {
            size_t cut = rest.size ();
            while (Small ().Width (rest.substr (0, cut)) > PW - 26 && cut > 0)
            {
                size_t sp = rest.rfind (' ', cut - 1);
                if (sp == std::string::npos || sp == 0)
                    break;
                cut = sp;
            }
            lines.push_back (rest.substr (0, cut));
            rest = cut < rest.size () ? rest.substr (cut + 1) : "";
        }
        const int h = (int) lines.size () * 11 + 3;
        const bool hv = is.x >= 0 && Hover (PX + 2, y - 1, PW - 4, h);
        if (hv)
            cv.Fill (PX + 2, y - 1, PW - 4, h, c.bord);
        cv.Text (Small (), PX + 6, y, lc[is.level], lt[is.level]);
        for (size_t k = 0; k < lines.size (); k++)
            cv.Text (Small (), PX + 18, y + (int) k * 11, hv ? c.read : lc[is.level], lines[k]);
        y += h + 2;
    }
    if (app.issues.empty ())
        cv.Text (Small (), PX + 6, y, c.text, L ("Sorun yok.", "No problems."));
    cv.Text (Small (), PX + 6, STATY - 34, c.text, L ("Satıra tıkla: haritada gösterir. Esc / F6: geri.", "Click a line to see it on the map. Esc / F6: back."));
    cv.Text (Small (), PX + 6, STATY - 22, c.text, L ("X: oyun açılmayabilir   !: uyarı   -: bilgi", "X: the game may not start   !: warning   -: info"));
}

static void Draw3D ()
{
    const Colours &c = *app.col;
    cv.Fill (0, 18, CW, STATY - 18, c.bg);
    Pic p;
    View3D::Render (p, 320, 200, app.map, *app.gfx, *app.game, app.cam,
        View3D::CeilingColour (app.gfx->spear, app.slot), app.viewTier);
    cv.Draw (p, 80, 30, 640, 400);
    cv.Frame (79, 29, 642, 402, c.bord2);
    cv.TextCenter (Small (), CW / 2, 438, c.text, L ("W A S D / oklar: yürü   Fare: dön   Zorluk butonu: düşmanlar   Esc / F3: haritaya dön",
        "W A S D / arrows: walk   Mouse: turn   Level button: enemies   Esc / F3: back to the map"));
}

static void DrawRename ()
{
    const Colours &c = *app.col;
    cv.Fill (200, 200, 400, 80, c.bg);
    cv.Frame (200, 200, 400, 80, c.bord);
    cv.Text (Small (), 212, 210, c.text, L ("Haritanın adı (en çok 15 harf, Enter: tamam, Esc: vazgeç)",
        "Map name (15 letters at most, Enter: done, Esc: cancel)"));
    cv.Fill (212, 232, 376, 18, 0);
    cv.Text (Big (), 216, 234, c.read, app.renameText + ((SDL_GetTicks () / 400) % 2 ? "_" : ""));
}

static void DrawQuit ()
{
    const Colours &c = *app.col;
    cv.Fill (180, 190, 440, 70, c.bg);
    cv.Frame (180, 190, 440, 70, c.bord);
    cv.Text (Small (), 192, 200, c.read, L ("Kaydedilmemiş değişiklikler var.", "There are unsaved changes."));
    cv.Text (Small (), 192, 216, c.text, L ("Enter: kaydet ve çık   D: kaydetmeden çık   Esc: vazgeç",
        "Enter: save and quit   D: quit without saving   Esc: cancel"));
}

static void DrawAll ()
{
    cv.Fill (0, 0, CW, CH, app.col->bg);
    DrawTitle ();
    if (!app.haveMap && app.mode != App::M_OPEN)
    {
        DrawStatus ();
        return;
    }
    switch (app.mode)
    {
        case App::M_OPEN: DrawOpen (); break;
        case App::M_SAVEAS: DrawSaveAs (); break;
        case App::M_3D: Draw3D (); break;
        default:
            DrawMap ();
            if (app.mode == App::M_CHECK)
                DrawCheck ();
            else
                DrawPanel ();
            if (app.mode == App::M_RENAME)
                DrawRename ();
            if (app.mode == App::M_QUIT)
                DrawQuit ();
            break;
    }
    DrawStatus ();
}

//==========================================================================
// actions

static void RunCheck ()
{
    app.issues = MapCheck::Check (app.map, *app.game, en);
    app.mode = App::M_CHECK;
}

static void Start3D ()
{
    int sx, sy;
    MapCheck::FindStart (app.map, sx, sy);
    if (In (app.hoverX, app.hoverY) && IsFloor (app.map.At (0, app.hoverX, app.hoverY)) &&
        (SDL_GetModState () & KMOD_SHIFT))
        sx = app.hoverX, sy = app.hoverY;
    if (sx < 0)
        sx = sy = 32;
    app.cam.x = sx + 0.5;
    app.cam.y = sy + 0.5;
    const Obj o = Describe (*app.game, app.map.At (1, sx, sy));
    app.cam.angle = o.kind == K_START ? o.dir * M_PI / 2 : M_PI / 2;
    app.mode = App::M_3D;
    SDL_SetRelativeMouseMode (SDL_TRUE);
}

static void Stop3D ()
{
    app.mode = App::M_EDIT;
    SDL_SetRelativeMouseMode (SDL_FALSE);
}

static SDL_Window *window = nullptr;
static bool dryRun = false;

static std::string Quote (const std::string &s) { return "\"" + s + "\""; }

static void RunTest ()
{
    if (app.src.kind != SRC_COLLECTION && app.src.kind != SRC_MOD)
    {
        app.saveThenTest = true;
        EnterSaveAs ();
        Message (L ("Test için önce Haritalarım'a kaydet.", "Save into My maps to test it."));
        return;
    }
    if (app.dirty)
    {
        Save (false);
        if (app.dirty)
            return;
    }
    const Base &b = app.bases[app.src.base];
    if (!CompleteFolder (b, app.src.dir))
    {
        Message (L ("Oyun dosyaları kopyalanamadı.", "Could not copy the game files."));
        return;
    }
    static const char *diff[3] = { "--easy", "--normal", "--hard" };
    std::string args = b.args;
    if (app.testPlayers > 1)
        args += Fmt (" --split %d --splitlayout %s --res 640 400", app.testPlayers, app.testPlayers == 2 ? "2x1" : "2x2");
    args += Fmt (" --tedlevel %d %s --coop balanced --weaponstay 1 --teamexit 1 --splitdatadir ", app.slot, diff[app.viewTier]);
    args += Quote (Join (b.dir, "lwmp"));
    const std::string cmd = Quote (b.exe) + " " + args;
    if (dryRun || getenv ("EDITOR_DRYRUN"))
    {
        printf ("TEST: cd %s && %s\n", app.src.dir.c_str (), cmd.c_str ());
        fflush (stdout);
        Message ("dry run: " + cmd);
        return;
    }
    Message (L ("Oyun açılıyor… (F10: çık, Alt+Enter: pencere)", "Starting the game… (F10: quit, Alt+Enter: window)"));
    SDL_HideWindow (window);
#ifdef _WIN32
    auto W = [] (const std::string &s) {
        std::wstring w (s.size () + 1, 0);
        w.resize (MultiByteToWideChar (CP_UTF8, 0, s.c_str (), -1, &w[0], (int) w.size ()) - 1);
        return w;
    };
    std::wstring wcmd = W (cmd), wexe = W (b.exe), wdir = W (app.src.dir);
    STARTUPINFOW si;
    PROCESS_INFORMATION pi;
    memset (&si, 0, sizeof (si));
    si.cb = sizeof (si);
    if (CreateProcessW (wexe.c_str (), &wcmd[0], NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, wdir.c_str (), &si, &pi))
    {
        CloseHandle (pi.hThread);
        while (WaitForSingleObject (pi.hProcess, 50) == WAIT_TIMEOUT)
        {
            SDL_Event ev;
            while (SDL_PollEvent (&ev))
                ;
        }
        DWORD code = 0;
        GetExitCodeProcess (pi.hProcess, &code);
        CloseHandle (pi.hProcess);
        if (code)
        {
            std::vector<uint8_t> e;
            ReadFile (Join (app.src.dir, "last-error.txt"), e);
            std::string t (e.begin (), e.end ());
            for (char &ch : t)
                if (ch == '\r' || ch == '\n') ch = ' ';
            Message (t.empty () ? Fmt (L ("Oyun %lu koduyla kapandı.", "The game ended with code %lu."), (unsigned long) code)
                : Fmt (L ("Oyun hatası: %s", "Game error: %s"), t.c_str ()));
        }
        else
            Message (L ("Test bitti.", "Test finished."));
    }
    else
        Message (L ("Oyun başlatılamadı.", "Could not start the game."));
#else
    const pid_t pid = fork ();
    if (pid == 0)
    {
        if (chdir (app.src.dir.c_str ()) != 0)
            _exit (127);
        execl ("/bin/sh", "sh", "-c", cmd.c_str (), (char *) NULL);
        _exit (127);
    }
    int st = 0;
    while (pid > 0 && waitpid (pid, &st, WNOHANG) == 0)
    {
        SDL_Event ev;
        while (SDL_PollEvent (&ev))
            ;
        SDL_Delay (50);
    }
    Message (L ("Test bitti.", "Test finished."));
#endif
    SDL_ShowWindow (window);
    SDL_RaiseWindow (window);
}

static void SelectOpenSource (int i)
{
    app.openSource = i;
    app.openSet = MapSet ();
    app.openUsed.clear ();
    if (i < 0 || i >= (int) app.sources.size ())
        return;
    LoadSourceMaps (app.sources[i], app.openSet);
    if (app.sources[i].kind == SRC_COLLECTION)
    {
        Collection c;
        if (LoadCollection (app.root, app.bases[app.sources[i].base], c))
            app.openUsed = c.used;
    }
}

static void OpenDialog ()
{
    FindSources ();
    if (app.haveMap)
    {
        for (size_t i = 0; i < app.sources.size (); i++)
            if (app.sources[i].kind == app.src.kind && app.sources[i].base == app.src.base &&
                app.sources[i].dir == app.src.dir)
                app.openSource = (int) i;
    }
    SelectOpenSource (std::max (0, std::min (app.openSource, (int) app.sources.size () - 1)));
    app.openSel = app.haveMap ? app.slot : 0;
    app.mode = App::M_OPEN;
}

static bool wantQuit = false;

static void TryQuit ()
{
    if (app.dirty)
        app.mode = App::M_QUIT;
    else
        wantQuit = true;
}

//==========================================================================
// input

static void ZoomAt (int sx, int sy, int dir)
{
    const int old = TS ();
    const int ni = std::max (0, std::min (4, app.zoomIdx + dir));
    if (ni == app.zoomIdx)
        return;
    double fx = 32, fy = 32;
    if (sx >= MX && sy >= MY && sx < MX + MW && sy < MY + MH)
    {
        fx = app.vx + (double) (sx - MX) / old;
        fy = app.vy + (double) (sy - MY) / old;
    }
    else
        sx = MX + MW / 2, sy = MY + MH / 2;
    app.zoomIdx = ni;
    app.vx = fx - (double) (sx - MX) / TS ();
    app.vy = fy - (double) (sy - MY) / TS ();
    ClampView ();
}

static void Center (int x, int y)
{
    if (app.zoomIdx < 2)
        app.zoomIdx = 2;
    const double vis = (double) MW / TS ();
    app.vx = x + 0.5 - vis / 2;
    app.vy = y + 0.5 - vis / 2;
    ClampView ();
}

static void PanelClick (int x, int y)
{
    const int tw = (PW - 4) / NUM_TABS;
    if (y >= MY + 2 && y < MY + 18)
    {
        const int t = (x - PX - 2) / tw;
        if (t >= 0 && t < NUM_TABS)
        {
            app.tab = t;
            app.sel = 0;
            app.palScroll = 0;
        }
        return;
    }
    if (y >= GRIDY && y < GRIDY + GRIDH)
    {
        const int col = (x - PX - 6) / STEP, row = (y - GRIDY - 2) / STEP + app.palScroll;
        const int i = row * COLS + col;
        if (col >= 0 && col < COLS && i >= 0 && i < (int) entries[app.tab].size ())
            app.sel = i;
        return;
    }
    const Entry *e = Selected ();
    if (y >= OPTY && y < OPTY + 16 && e && (e->special == X_ENEMY || e->special == X_START))
    {
        const int d = (x - PX - 70) / 66;
        if (x >= PX + 70 && d >= 0 && d < 4)
            app.optDir = d;
        return;
    }
    if (e && e->special == X_ENEMY)
    {
        if (y >= OPTY + 19 && y < OPTY + 35)
        {
            if (x >= PX + 70 && x < PX + 165) app.optPatrol = false;
            if (x >= PX + 169 && x < PX + 264) app.optPatrol = true;
            return;
        }
        if (y >= OPTY + 38 && y < OPTY + 54)
        {
            const int t = (x - PX - 70) / 88;
            if (x >= PX + 70 && t >= 0 && t < 3)
                app.optTier = t;
            return;
        }
    }
    for (int i = 0; i < 12; i++)
    {
        const int bx = PX + 5 + (i % 4) * (BTNW + 2), by = BTNY + (i / 4) * (BTNH + 4);
        if (x < bx || y < by || x >= bx + BTNW || y >= by + BTNH)
            continue;
        switch (i)
        {
            case 0: Save (false); break;
            case 1: Save (true); break;
            case 2: OpenDialog (); break;
            case 3: NewMap (app.src.base); break;
            case 4: Start3D (); break;
            case 5: RunCheck (); break;
            case 6: RunTest (); break;
            case 7: app.testPlayers = app.testPlayers % 4 + 1; break;
            case 8: Undo (false); break;
            case 9: Undo (true); break;
            case 10: app.renameText = app.map.name; app.mode = App::M_RENAME; SDL_StartTextInput (); break;
            case 11: app.viewTier = (app.viewTier + 1) % 3; break;
        }
        return;
    }
}

static void OpenClick (int x, int y, bool dbl)
{
    for (size_t i = 0; i < app.sources.size (); i++)
    {
        const int ry = listTop + (int) i * (rowH + 2);
        if (x >= 8 && x < 258 && y >= ry - 1 && y < ry + rowH)
        {
            SelectOpenSource ((int) i);
            app.openSel = -1;
            return;
        }
    }
    if (app.openSource >= 0 && app.openSource < (int) app.sources.size ())
    {
        const Base &b = app.bases[app.sources[app.openSource].base];
        const int n = Slots (b);
        for (int i = 0; i < n; i++)
        {
            const int mx = 270 + (i / 30) * 262, my = listTop + (i % 30) * rowH;
            if (x >= mx - 2 && x < mx + 256 && y >= my - 1 && y < my + rowH - 1)
            {
                app.openSel = i;
                if (dbl)
                    OpenMap (app.sources[app.openSource], app.openSet, i);
                return;
            }
        }
    }
    for (int i = 0; i < 3; i++)
        if (x >= 270 + i * 100 && x < 364 + i * 100 && y >= STATY - 30 && y < STATY - 8)
        {
            if (i == 0 && app.openSel >= 0)
                OpenMap (app.sources[app.openSource], app.openSet, app.openSel);
            else if (i == 1)
                NewMap (app.sources.empty () ? 0 : app.sources[app.openSource].base);
            else if (i == 2 && app.haveMap)
                app.mode = App::M_EDIT;
        }
}

static void SaveAsClick (int x, int y)
{
    if (x >= CW - 110 && y >= STATY - 30 && y < STATY - 8)
    {
        app.mode = App::M_EDIT;
        app.saveThenTest = false;
        return;
    }
    const Base &b = app.bases[app.src.base];
    const std::vector<int> slots = CollectionSlots (b);
    for (size_t k = 0; k < slots.size (); k++)
    {
        const int sx = 10 + ((int) k / 26) * 262, sy = 60 + ((int) k % 26) * rowH;
        if (x >= sx - 2 && x < sx + 256 && y >= sy - 1 && y < sy + rowH - 1)
        {
            std::string err, where;
            if (SaveToCollection (slots[k], err))
            {
                SlotName (b, slots[k], en, where);
                Message (Fmt (L ("Kaydedildi: Haritalarım, %s", "Saved: My maps, %s"), where.c_str ()));
                app.mode = App::M_EDIT;
                if (app.saveThenTest)
                {
                    app.saveThenTest = false;
                    RunTest ();
                }
            }
            else
                Message (Fmt (L ("Kaydedilemedi: %s", "Could not save: %s"), err.c_str ()));
            return;
        }
    }
}

static void CheckClick (int x, int y)
{
    int ry = MY + 24;
    for (const MapCheck::Issue &is : app.issues)
    {
        // same wrapping as DrawCheck: count lines
        int lines = 1;
        std::string rest = is.text;
        lines = 0;
        while (!rest.empty ())
        {
            size_t cut = rest.size ();
            while (Small ().Width (rest.substr (0, cut)) > PW - 26 && cut > 0)
            {
                size_t sp = rest.rfind (' ', cut - 1);
                if (sp == std::string::npos || sp == 0)
                    break;
                cut = sp;
            }
            lines++;
            rest = cut < rest.size () ? rest.substr (cut + 1) : "";
        }
        const int h = lines * 11 + 3;
        if (x >= PX && y >= ry - 1 && y < ry - 1 + h && is.x >= 0)
        {
            app.flashX = is.x;
            app.flashY = is.y;
            Center (is.x, is.y);
            return;
        }
        ry += h + 2;
    }
}

static bool spaceDown = false, panning = false;
static int panX0, panY0;
static double panVX0, panVY0;

static void MouseDown (int x, int y, int button, bool dbl)
{
    mouseX = x;
    mouseY = y;
    switch (app.mode)
    {
        case App::M_OPEN: OpenClick (x, y, dbl); return;
        case App::M_SAVEAS: SaveAsClick (x, y); return;
        case App::M_CHECK:
            if (x >= PX)
            {
                CheckClick (x, y);
                return;
            }
            break;
        case App::M_EDIT: break;
        default: return;
    }
    if (x >= PX && app.mode == App::M_EDIT)
    {
        if (button == SDL_BUTTON_LEFT)
            PanelClick (x, y);
        return;
    }
    int tx, ty;
    if (!ScreenToTile (x, y, tx, ty))
        return;
    const SDL_Keymod mod = SDL_GetModState ();
    if (spaceDown)
    {
        panning = true;
        panX0 = x;
        panY0 = y;
        panVX0 = app.vx;
        panVY0 = app.vy;
        return;
    }
    if (button == SDL_BUTTON_MIDDLE || (button == SDL_BUTTON_LEFT && (mod & KMOD_ALT)))
    {
        PickAt (tx, ty);
        return;
    }
    const bool erase = button == SDL_BUTTON_RIGHT;
    if (button != SDL_BUTTON_LEFT && !erase)
        return;
    PushUndo ();
    if (mod & KMOD_CTRL)
    {
        if (!erase)
            FillAt (tx, ty);
        return;
    }
    if (mod & KMOD_SHIFT)
    {
        app.rect = true;
        app.erasing = erase;
        app.rectX0 = tx;
        app.rectY0 = ty;
        return;
    }
    app.painting = true;
    app.erasing = erase;
    PaintAt (tx, ty, erase);
}

static void MouseMove (int x, int y)
{
    mouseX = x;
    mouseY = y;
    if (panning)
    {
        app.vx = panVX0 - (double) (x - panX0) / TS ();
        app.vy = panVY0 - (double) (y - panY0) / TS ();
        ClampView ();
        return;
    }
    int tx, ty;
    if (app.mode == App::M_EDIT || app.mode == App::M_CHECK)
    {
        if (ScreenToTile (x, y, tx, ty))
        {
            app.hoverX = tx;
            app.hoverY = ty;
            if (app.painting)
                PaintAt (tx, ty, app.erasing);
        }
        else
            app.hoverX = app.hoverY = -1;
    }
}

static void MouseUp (int x, int y)
{
    panning = false;
    if (app.rect)
    {
        int tx, ty;
        if (!ScreenToTile (x, y, tx, ty))
        {
            tx = app.hoverX;
            ty = app.hoverY;
        }
        if (In (tx, ty))
            RectAt (app.rectX0, app.rectY0, tx, ty, app.erasing);
    }
    app.rect = false;
    app.painting = false;
}

static void Wheel (int dy)
{
    if (app.mode == App::M_EDIT && mouseX >= PX && mouseY >= GRIDY && mouseY < GRIDY + GRIDH)
    {
        const int rows = ((int) entries[app.tab].size () + COLS - 1) / COLS;
        const int visible = GRIDH / STEP;
        app.palScroll = std::max (0, std::min (std::max (0, rows - visible), app.palScroll - dy));
        return;
    }
    if (app.mode == App::M_EDIT || app.mode == App::M_CHECK)
        ZoomAt (mouseX, mouseY, dy > 0 ? 1 : -1);
}

static void KeyDown (const SDL_Keysym &k)
{
    const bool ctrl = (k.mod & KMOD_CTRL) != 0;
    if (app.mode == App::M_RENAME)
    {
        if (k.sym == SDLK_RETURN || k.sym == SDLK_KP_ENTER)
        {
            if (!app.renameText.empty ())
            {
                app.map.name = app.renameText;
                app.dirty = true;
            }
            app.mode = App::M_EDIT;
            SDL_StopTextInput ();
        }
        else if (k.sym == SDLK_ESCAPE)
        {
            app.mode = App::M_EDIT;
            SDL_StopTextInput ();
        }
        else if (k.sym == SDLK_BACKSPACE && !app.renameText.empty ())
            app.renameText.pop_back ();
        return;
    }
    if (app.mode == App::M_QUIT)
    {
        if (k.sym == SDLK_RETURN)
        {
            Save (false);
            if (!app.dirty)
                wantQuit = true;
            else if (app.mode != App::M_SAVEAS)
                app.mode = App::M_EDIT;
        }
        else if (k.sym == SDLK_d)
            wantQuit = true;
        else if (k.sym == SDLK_ESCAPE)
            app.mode = App::M_EDIT;
        return;
    }
    if (app.mode == App::M_3D)
    {
        if (k.sym == SDLK_ESCAPE || k.sym == SDLK_F3)
            Stop3D ();
        else if (k.sym == SDLK_1 || k.sym == SDLK_2 || k.sym == SDLK_3)
            app.viewTier = k.sym - SDLK_1;
        return;
    }
    if (k.sym == SDLK_ESCAPE)
    {
        if (app.mode == App::M_EDIT)
            TryQuit ();
        else if (app.haveMap)
            app.mode = App::M_EDIT;
        else
            wantQuit = true;
        return;
    }
    if (app.mode == App::M_OPEN || app.mode == App::M_SAVEAS)
    {
        if (app.mode == App::M_OPEN && (k.sym == SDLK_RETURN || k.sym == SDLK_KP_ENTER) && app.openSel >= 0)
            OpenMap (app.sources[app.openSource], app.openSet, app.openSel);
        return;
    }
    if (!app.haveMap)
        return;
    switch (k.sym)
    {
        case SDLK_F2: Save (false); break;
        case SDLK_F3: Start3D (); break;
        case SDLK_F4: OpenDialog (); break;
        case SDLK_F5: RunTest (); break;
        case SDLK_F6:
            if (app.mode == App::M_CHECK)
                app.mode = App::M_EDIT;
            else
                RunCheck ();
            break;
        case SDLK_s: if (ctrl) Save ((k.mod & KMOD_SHIFT) != 0); break;
        case SDLK_z: if (ctrl) Undo (false); break;
        case SDLK_y: if (ctrl) Undo (true); break;
        case SDLK_o: if (ctrl) OpenDialog (); break;
        case SDLK_SPACE: spaceDown = true; break;
        case SDLK_PLUS: case SDLK_KP_PLUS: case SDLK_EQUALS: ZoomAt (-1, -1, 1); break;
        case SDLK_MINUS: case SDLK_KP_MINUS: ZoomAt (-1, -1, -1); break;
        case SDLK_LEFT: app.vx -= 4; ClampView (); break;
        case SDLK_RIGHT: app.vx += 4; ClampView (); break;
        case SDLK_UP: app.vy -= 4; ClampView (); break;
        case SDLK_DOWN: app.vy += 4; ClampView (); break;
        case SDLK_TAB:
            app.tab = (app.tab + ((k.mod & KMOD_SHIFT) ? NUM_TABS - 1 : 1)) % NUM_TABS;
            app.sel = 0;
            app.palScroll = 0;
            break;
        default: break;
    }
}

static void Tick3D (double dt)
{
    const Uint8 *ks = SDL_GetKeyboardState (nullptr);
    double fwd = 0, side = 0, turn = 0;
    if (ks[SDL_SCANCODE_W] || ks[SDL_SCANCODE_UP]) fwd += 1;
    if (ks[SDL_SCANCODE_S] || ks[SDL_SCANCODE_DOWN]) fwd -= 1;
    if (ks[SDL_SCANCODE_A]) side -= 1;
    if (ks[SDL_SCANCODE_D]) side += 1;
    if (ks[SDL_SCANCODE_LEFT]) turn += 1;
    if (ks[SDL_SCANCODE_RIGHT]) turn -= 1;
    const double speed = (ks[SDL_SCANCODE_LSHIFT] ? 6.0 : 3.5) * dt;
    app.cam.angle += turn * 2.5 * dt;
    if (fwd || side)
        View3D::Move (app.cam, app.map, fwd * speed, side * speed);
}

//==========================================================================
// self test (Linux, headless): pictures of the screens and a save round trip

static void SavePPM (const std::string &path)
{
    FILE *f = fopen (path.c_str (), "wb");
    if (!f)
        return;
    fprintf (f, "P6 %d %d 255\n", CW, CH);
    for (int i = 0; i < CW * CH; i++)
        fwrite (app.gfx->pal[cv.px[i]], 3, 1, f);
    fclose (f);
}

static int SelfTest (const std::string &out)
{
    MakeDirs (out);
    auto shot = [&] (const char *name) {
        DrawAll ();
        SavePPM (Join (out, std::string (name) + ".ppm"));
        printf ("shot %s\n", name);
    };
    OpenDialog ();
    shot ("01-open");
    // open the base game's E1M1 (source 1) and look at it
    OpenClick (12, listTop + 1 * (rowH + 2) + 2, false);
    OpenMap (app.sources[1], app.openSet, 0);
    MouseMove (MX + 200, MY + 200);
    shot ("02-map");
    app.tab = T_ENEMY;
    app.sel = 0;
    ZoomAt (MX + 220, MY + 410, 1);
    ZoomAt (MX + 220, MY + 410, 1);
    shot ("03-enemies-zoom");
    // paint: guards in a row, a rectangle of floor, a door, then undo once
    PushUndo ();
    for (int x = 25; x < 29; x++)
        PaintAt (x, 55, false);
    app.tab = T_FLOOR;
    app.sel = 3;
    PushUndo ();
    RectAt (10, 10, 14, 13, false);
    app.tab = T_DOOR;
    app.sel = 1;
    PushUndo ();
    PaintAt (29, 57, false);
    Undo (false);
    app.tab = T_ITEM;
    app.sel = 2;
    shot ("04-items");
    RunCheck ();
    shot ("05-check");
    app.mode = App::M_EDIT;
    Start3D ();
    shot ("06-3d");
    Stop3D ();
    // save into the collection (base maps are read-only: Save as)
    Save (false);
    shot ("07-saveas");
    SaveAsClick (10, 60 + 2 * rowH + 2);
    printf ("after save: src %d slot %d dirty %d msg %s\n", app.src.kind, app.slot, app.dirty, app.message.c_str ());
    Collection c;
    LoadCollection (app.root, app.bases[0], c);
    printf ("collection slot %d same %d used %zu\n", app.slot, SameMap (c.maps.maps[app.slot], app.map), c.used.size ());
    dryRun = true;
    app.testPlayers = 3;
    RunTest ();
    // a new map and its check
    NewMap (0);
    app.mode = App::M_EDIT;
    shot ("08-new");
    RunCheck ();
    for (auto &i : app.issues)
        printf ("new map check [%d] %s\n", i.level, i.text.c_str ());
    {
        std::string err;
        printf ("new map saved to slot 0: %d %s\n", SaveToCollection (0, err), err.c_str ());
    }
    app.renameText = "Test";
    app.mode = App::M_RENAME;
    shot ("09-rename");
    app.mode = App::M_EDIT;
    app.dirty = true;
    TryQuit ();
    shot ("10-quit");
    return 0;
}

//==========================================================================

static std::string ExeDir ()
{
    char *p = SDL_GetBasePath ();
    std::string s = p ? p : "";
    SDL_free (p);
    return s;
}

int main (int argc, char **argv)
{
    std::string selftest, import;
    for (int i = 1; i < argc; i++)
    {
        const std::string a = argv[i];
        if (a == "--en")
            en = true;
        else if (a == "--root" && i + 1 < argc)
            app.root = argv[++i];
        else if (a == "--import" && i + 1 < argc)
            import = argv[++i];
        else if (a == "--selftest" && i + 1 < argc)
            selftest = argv[++i];
    }
    if (SDL_Init (SDL_INIT_VIDEO) != 0)
    {
        fprintf (stderr, "SDL: %s\n", SDL_GetError ());
        return 1;
    }
    if (app.root.empty ())
        app.root = DirName (DirName (ExeDir ()));
    app.bases = FindBases (app.root);
    if (app.bases.empty ())
    {
        SDL_ShowSimpleMessageBox (SDL_MESSAGEBOX_ERROR, "Wolf3D Co-op",
            L ("Oyun bulunamadı: launcher klasöründe games\\...\\game.ini ve oyun dosyaları olmalı.",
               "No game found: the launcher folder needs games\\...\\game.ini and the game files."), nullptr);
        return 1;
    }
    for (size_t i = 0; i < app.bases.size () && !app.gfx; i++)
        UseBase ((int) i, "");
    if (!app.gfx)
    {
        SDL_ShowSimpleMessageBox (SDL_MESSAGEBOX_ERROR, "Wolf3D Co-op",
            L ("Oyunun grafik dosyaları okunamadı (VSWAP, VGAGRAPH).", "Could not read the game's graphics (VSWAP, VGAGRAPH)."), nullptr);
        return 1;
    }
    cv.Init (CW, CH);

    if (!import.empty ())
    {
        // a GAMEMAPS file: open its first map that differs from the base game
        Source s;
        s.kind = SRC_FILE;
        s.file = import;
        s.dir = DirName (import);
        s.label = BaseName (import);
        const std::string up = Upper (BaseName (import));
        const size_t dot = up.rfind ('.');
        const Base *b = dot == std::string::npos ? nullptr : BaseFor (app.bases, up.substr (dot + 1));
        s.base = b ? (int) (b - &app.bases[0]) : 0;
        MapSet set, base;
        if (LoadSourceMaps (s, set))
        {
            LoadBaseMaps (app.bases[s.base], base);
            int first = -1;
            for (int i = 0; i < NUMMAPS && first < 0; i++)
                if (set.maps[i].present && !SameMap (set.maps[i], base.maps[i]))
                    first = i;
            OpenMap (s, set, first < 0 ? 0 : first);
        }
    }

    if (!selftest.empty ())
        return SelfTest (selftest);

    SDL_DisplayMode dm;
    int ww = CW * 2, wh = CH * 2;
    if (SDL_GetDesktopDisplayMode (0, &dm) == 0)
    {
        const int s = std::max (1, std::min ((dm.w * 9 / 10) / CW, (dm.h * 9 / 10) / CH));
        ww = CW * s;
        wh = CH * s;
    }
    window = SDL_CreateWindow (L ("Wolf3D Co-op - Harita editörü", "Wolf3D Co-op - Map editor"),
        SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, ww, wh, SDL_WINDOW_RESIZABLE);
    SDL_SetHint (SDL_HINT_RENDER_SCALE_QUALITY, "0");
    SDL_Renderer *ren = SDL_CreateRenderer (window, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (!ren)
        ren = SDL_CreateRenderer (window, -1, 0);
    SDL_RenderSetLogicalSize (ren, CW, CH);
    SDL_Texture *tex = SDL_CreateTexture (ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, CW, CH);
    std::vector<uint32_t> rgb (CW * CH);

    if (!app.haveMap)
        OpenDialog ();

    Uint32 last = SDL_GetTicks (), lastClick = 0;
    int lastClickX = -1, lastClickY = -1;
    while (!wantQuit)
    {
        SDL_Event ev;
        const bool busy = app.mode == App::M_3D;
        if (busy ? SDL_PollEvent (&ev) : SDL_WaitEventTimeout (&ev, 100))
        {
            do
            {
                switch (ev.type)
                {
                    case SDL_QUIT: TryQuit (); break;
                    case SDL_MOUSEBUTTONDOWN:
                    {
                        const Uint32 now = SDL_GetTicks ();
                        const bool dbl = now - lastClick < 400 && abs (ev.button.x - lastClickX) < 4 &&
                            abs (ev.button.y - lastClickY) < 4;
                        lastClick = now;
                        lastClickX = ev.button.x;
                        lastClickY = ev.button.y;
                        if (app.mode != App::M_3D)
                            MouseDown (ev.button.x, ev.button.y, ev.button.button, dbl);
                        break;
                    }
                    case SDL_MOUSEBUTTONUP: MouseUp (ev.button.x, ev.button.y); break;
                    case SDL_MOUSEMOTION:
                        if (app.mode == App::M_3D)
                            app.cam.angle -= ev.motion.xrel * 0.004;
                        else
                            MouseMove (ev.motion.x, ev.motion.y);
                        break;
                    case SDL_MOUSEWHEEL: Wheel (ev.wheel.y); break;
                    case SDL_KEYDOWN: KeyDown (ev.key.keysym); break;
                    case SDL_KEYUP:
                        if (ev.key.keysym.sym == SDLK_SPACE)
                        {
                            spaceDown = false;
                            panning = false;
                        }
                        break;
                    case SDL_TEXTINPUT:
                        if (app.mode == App::M_RENAME)
                            for (const char *p = ev.text.text; *p; p++)
                                if ((unsigned char) *p >= 32 && (unsigned char) *p < 127 && app.renameText.size () < 15)
                                    app.renameText += *p;
                        break;
                    default: break;
                }
            } while (SDL_PollEvent (&ev));
        }
        const Uint32 now = SDL_GetTicks ();
        const double dt = std::min (0.1, (now - last) / 1000.0);
        last = now;
        if (app.mode == App::M_3D)
            Tick3D (dt);
        if (app.dirty)
            SDL_SetWindowTitle (window, L ("Wolf3D Co-op - Harita editörü *", "Wolf3D Co-op - Map editor *"));
        else
            SDL_SetWindowTitle (window, L ("Wolf3D Co-op - Harita editörü", "Wolf3D Co-op - Map editor"));

        DrawAll ();
        for (int i = 0; i < CW * CH; i++)
        {
            const uint8_t *p = app.gfx->pal[cv.px[i]];
            rgb[i] = 0xff000000u | (p[0] << 16) | (p[1] << 8) | p[2];
        }
        SDL_UpdateTexture (tex, nullptr, rgb.data (), CW * 4);
        SDL_RenderClear (ren);
        SDL_RenderCopy (ren, tex, nullptr, nullptr);
        SDL_RenderPresent (ren);
    }
    SDL_Quit ();
    return 0;
}
