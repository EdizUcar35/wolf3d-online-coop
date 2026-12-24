// wolfmod - adds mods and single maps to the co-op launcher's folder.
//
//   wolfmod import <zip | folder | data file> <launcher folder> [--en]
//       Makes mods\<name>\ from a mod download: finds the data files,
//       checks each part against the base game and keeps what our engine
//       can use (see "parts" below), fills empty map slots from the base
//       game, writes mod.ini and UYUMLULUK.txt (a report).
//
//   wolfmod addmap <zip | GAMEMAPS file | folder> <launcher folder> [--en]
//       Puts the maps that differ from the base game into the "My maps"
//       collection of that game (mods\Haritalarim-<game>\), in the next free
//       normal level slot. Map packs (many maps) and maps that come with
//       their own walls (VSWAP) are added as a mod instead.
//
//   wolfmod info <zip | folder | data file> <launcher folder> [--en]
//       Only the report, nothing is written.
//
// Output is UTF-8 text for the launcher's message box. A line starting with
// "@select " tells the launcher what to pick afterwards:
//   @select <mod folder> <episode 0..> <map 0..>
// Exit code: 0 everything fits, 2 added with warnings, 1 nothing added.
//
// Parts of a mod and what happens to them:
//   maps       always used; empty slots come from the base game, maps that
//              are not 64x64 are replaced by the base game's
//   walls      always used (any number)
//   sprites    used when the count matches the base game; otherwise used
//              only if they are in the same order (else the base game's)
//   sounds     digitized sounds always used
//   graphics   VGAGRAPH/VGAHEAD/VGADICT used when the chunk count matches
//   music/AdLib AUDIOHED/AUDIOT used when the chunk count matches
//   EXE        not run; kept in "orijinal" for later. A changed EXE means new
//              code (enemies, weapons, features) that our engine does not have.

#include "wolfdata.h"
#include "third_party/miniz/miniz.h"

#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include <algorithm>
#include <map>
#include <set>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <unistd.h>
#endif

using namespace WolfData;

static bool en = false;
static std::string out;                 // collected report
static int warnings = 0;

static void Say (const char *tr, const char *eng, ...)
{
    char buf[2048];
    va_list ap;
    va_start (ap, eng);
    vsnprintf (buf, sizeof (buf), en ? eng : tr, ap);
    va_end (ap);
    out += buf;
    out += "\n";
}

static void Warn (const char *tr, const char *eng, ...)
{
    char buf[2048];
    va_list ap;
    va_start (ap, eng);
    vsnprintf (buf, sizeof (buf), en ? eng : tr, ap);
    va_end (ap);
    out += "! ";
    out += buf;
    out += "\n";
    warnings++;
}

//--------------------------------------------------------------------------
// the source: all files of a zip (and zips inside it), a folder or the
// folder of a single file, loaded into memory

struct SrcFile
{
    std::string rel;                    // path inside the source, '/'
    std::string name;                   // upper-case base name
    std::vector<uint8_t> data;
};

static const size_t MAXFILE = 64u << 20;

static void AddZip (const std::vector<uint8_t> &zip, const std::string &prefix,
    std::vector<SrcFile> &files, int depth)
{
    mz_zip_archive z;
    memset (&z, 0, sizeof (z));
    if (!mz_zip_reader_init_mem (&z, zip.data (), zip.size (), 0))
        return;
    const int n = (int) mz_zip_reader_get_num_files (&z);
    for (int i = 0; i < n; i++)
    {
        mz_zip_archive_file_stat st;
        if (!mz_zip_reader_file_stat (&z, i, &st) || st.m_is_directory ||
            st.m_uncomp_size > MAXFILE)
            continue;
        size_t size = 0;
        void *p = mz_zip_reader_extract_to_heap (&z, i, &size, 0);
        if (!p)
            continue;
        SrcFile f;
        f.rel = prefix + st.m_filename;
        std::replace (f.rel.begin (), f.rel.end (), '\\', '/');
        f.name = Upper (BaseName (f.rel));
        f.data.assign ((uint8_t *) p, (uint8_t *) p + size);
        mz_free (p);
        const size_t dot = f.name.rfind ('.');
        if (depth < 2 && dot != std::string::npos && f.name.substr (dot) == ".ZIP")
            AddZip (f.data, f.rel + "/", files, depth + 1);
        else
            files.push_back (std::move (f));
    }
    mz_zip_reader_end (&z);
}

static void AddDir (const std::string &dir, const std::string &prefix,
    std::vector<SrcFile> &files, int depth)
{
    for (const std::string &n : ListDir (dir, false))
    {
        const std::string path = Join (dir, n);
        if (FileSize (path) > MAXFILE)
            continue;
        SrcFile f;
        f.rel = prefix + n;
        f.name = Upper (n);
        if (!ReadFile (path, f.data))
            continue;
        const size_t dot = f.name.rfind ('.');
        if (depth < 2 && dot != std::string::npos && f.name.substr (dot) == ".ZIP")
            AddZip (f.data, f.rel + "/", files, depth + 1);
        else
            files.push_back (std::move (f));
    }
    if (depth < 4)
        for (const std::string &n : ListDir (dir, true))
            AddDir (Join (dir, n), prefix + n + "/", files, depth + 1);
}

static bool LoadSource (const std::string &src, std::vector<SrcFile> &files)
{
    if (DirExists (src))
    {
        AddDir (src, "", files, 0);
        return true;
    }
    if (!FileExists (src))
        return false;
    const std::string up = Upper (BaseName (src));
    if (up.size () > 4 && up.substr (up.size () - 4) == ".ZIP")
    {
        std::vector<uint8_t> zip;
        if (!ReadFile (src, zip))
            return false;
        AddZip (zip, "", files, 0);
        return true;
    }
    // a single data file: its folder, without subfolders
    const std::string dir = DirName (src);
    for (const std::string &n : ListDir (dir.empty () ? "." : dir, false))
    {
        const std::string path = Join (dir, n);
        if (FileSize (path) > MAXFILE)
            continue;
        SrcFile f;
        f.rel = n;
        f.name = Upper (n);
        if (ReadFile (path, f.data))
            files.push_back (std::move (f));
    }
    return true;
}

//--------------------------------------------------------------------------
// data files in the source

enum { D_AUDIOHED, D_AUDIOT, D_GAMEMAPS, D_MAPHEAD, D_VGADICT, D_VGAGRAPH,
    D_VGAHEAD, D_VSWAP };

struct ModData
{
    std::string ext;                    // as found, upper case
    const SrcFile *file[8] = {};
    bool maptemp = false;               // GAMEMAPS is a MAPTEMP file
    std::vector<const SrcFile *> exes, texts, other;
    int Count () const
    {
        int n = 0;
        for (int i = 0; i < 8; i++)
            n += file[i] != NULL;
        return n;
    }
};

static int Depth (const std::string &rel)
{
    return (int) std::count (rel.begin (), rel.end (), '/');
}

static bool FindModData (const std::vector<SrcFile> &files, ModData &out)
{
    std::map<std::string, ModData> byExt;
    for (const SrcFile &f : files)
    {
        const size_t dot = f.name.rfind ('.');
        if (dot == std::string::npos || f.name.size () - dot != 4)
            continue;
        std::string base = f.name.substr (0, dot);
        const std::string ext = f.name.substr (dot + 1);
        bool maptemp = false;
        if (base == "MAPTEMP")
        {
            base = "GAMEMAPS";
            maptemp = true;
        }
        const int idx = DataIndex (base.c_str ());
        if (idx < 0)
            continue;
        ModData &d = byExt[ext];
        d.ext = ext;
        // the first one, or a shallower one (a zip with "old" subfolders)
        // GAMEMAPS beats MAPTEMP
        if (!d.file[idx] || Depth (f.rel) < Depth (d.file[idx]->rel) ||
            (idx == D_GAMEMAPS && d.maptemp && !maptemp))
        {
            d.file[idx] = &f;
            if (idx == D_GAMEMAPS)
                d.maptemp = maptemp;
        }
    }
    const ModData *best = NULL;
    for (const auto &kv : byExt)
        if (!best || kv.second.Count () > best->Count ())
            best = &kv.second;
    if (!best)
        return false;
    out = *best;
    std::set<const SrcFile *> used (out.file, out.file + 8);
    for (const SrcFile &f : files)
    {
        if (used.count (&f))
            continue;
        const size_t dot = f.name.rfind ('.');
        const std::string ext = dot == std::string::npos ? "" : f.name.substr (dot + 1);
        if (ext == "EXE")
            out.exes.push_back (&f);
        else if (ext == "TXT" || ext == "DOC" || ext == "NFO" || ext == "DIZ" ||
            ext == "ME" || ext == "1ST" || ext == "MD" || ext == "PDF" || f.name == "README")
            out.texts.push_back (&f);
        else
            out.other.push_back (&f);
    }
    return true;
}

//--------------------------------------------------------------------------
// launcher folder: base games from games\*\game.ini (modbase=1)

struct Base
{
    std::string name;                   // section, e.g. "Wolfenstein 3D"
    std::string dir, ext;               // ext upper case
    int episodes = 1, maps = 10;
    DataSet data;
};

static std::vector<std::string> ReadLines (const std::string &path)
{
    std::vector<uint8_t> d;
    std::vector<std::string> lines;
    if (!ReadFile (path, d))
        return lines;
    std::string text;
    if (d.size () >= 2 && d[0] == 0xff && d[1] == 0xfe)
    {
        // UTF-16LE -> UTF-8 (the launcher reads mod.ini written that way)
        for (size_t i = 2; i + 1 < d.size (); i += 2)
        {
            unsigned c = d[i] | (d[i + 1] << 8);
            if (c >= 0xd800 && c < 0xdc00 && i + 3 < d.size ())
            {
                const unsigned lo = d[i + 2] | (d[i + 3] << 8);
                c = 0x10000 + ((c - 0xd800) << 10) + (lo - 0xdc00);
                i += 2;
            }
            if (c < 0x80) text += (char) c;
            else if (c < 0x800) { text += (char) (0xc0 | (c >> 6)); text += (char) (0x80 | (c & 63)); }
            else if (c < 0x10000) { text += (char) (0xe0 | (c >> 12)); text += (char) (0x80 | ((c >> 6) & 63)); text += (char) (0x80 | (c & 63)); }
            else { text += (char) (0xf0 | (c >> 18)); text += (char) (0x80 | ((c >> 12) & 63)); text += (char) (0x80 | ((c >> 6) & 63)); text += (char) (0x80 | (c & 63)); }
        }
    }
    else
    {
        size_t i = (d.size () >= 3 && d[0] == 0xef && d[1] == 0xbb && d[2] == 0xbf) ? 3 : 0;
        text.assign (d.begin () + i, d.end ());
    }
    std::string line;
    for (char c : text)
    {
        if (c == '\n')
        {
            lines.push_back (line);
            line.clear ();
        }
        else if (c != '\r')
            line += c;
    }
    if (!line.empty ())
        lines.push_back (line);
    return lines;
}

typedef std::map<std::string, std::map<std::string, std::string> > Ini;

static Ini ReadIni (const std::string &path)
{
    Ini ini;
    std::string sec;
    for (std::string l : ReadLines (path))
    {
        while (!l.empty () && (l[0] == ' ' || l[0] == '\t'))
            l.erase (0, 1);
        if (l.empty () || l[0] == ';' || l[0] == '#')
            continue;
        if (l[0] == '[')
        {
            const size_t e = l.find (']');
            sec = l.substr (1, e == std::string::npos ? std::string::npos : e - 1);
            ini[sec];
            continue;
        }
        const size_t eq = l.find ('=');
        if (eq == std::string::npos)
            continue;
        std::string k = l.substr (0, eq), v = l.substr (eq + 1);
        while (!k.empty () && k.back () == ' ') k.pop_back ();
        while (!v.empty () && (v[0] == ' ')) v.erase (0, 1);
        ini[sec][Upper (k)] = v;
    }
    return ini;
}

// UTF-16LE with BOM: GetPrivateProfileStringW then reads any language
static bool WriteIni (const std::string &path, const std::string &utf8)
{
    std::vector<uint8_t> d = { 0xff, 0xfe };
    for (size_t i = 0; i < utf8.size ();)
    {
        unsigned c = (uint8_t) utf8[i];
        int n = c < 0x80 ? 1 : c < 0xe0 ? 2 : c < 0xf0 ? 3 : 4;
        if (n > 1)
        {
            c &= (0xff >> (n + 1));
            for (int k = 1; k < n && i + k < utf8.size (); k++)
                c = (c << 6) | ((uint8_t) utf8[i + k] & 63);
        }
        i += n;
        if (c == '\n')
        {
            d.push_back ('\r');
            d.push_back (0);
        }
        if (c >= 0x10000)
        {
            const unsigned v = c - 0x10000, hi = 0xd800 + (v >> 10), lo = 0xdc00 + (v & 0x3ff);
            d.push_back ((uint8_t) hi); d.push_back ((uint8_t) (hi >> 8));
            d.push_back ((uint8_t) lo); d.push_back ((uint8_t) (lo >> 8));
        }
        else
        {
            d.push_back ((uint8_t) c);
            d.push_back ((uint8_t) (c >> 8));
        }
    }
    return WriteFile (path, d);
}

static int ToInt (const std::string &s, int def)
{
    if (s.empty ())
        return def;
    return atoi (s.c_str ());
}

static std::vector<Base> FindBases (const std::string &root)
{
    std::vector<Base> bases;
    const std::string games = Join (root, "games");
    for (const std::string &g : ListDir (games, true))
    {
        const std::string dir = Join (games, g);
        Ini ini = ReadIni (Join (dir, "game.ini"));
        for (auto &kv : ini)
        {
            auto &s = kv.second;
            if (ToInt (s["MODBASE"], 0) != 1)
                continue;
            Base b;
            b.name = kv.first;
            b.dir = dir;
            b.ext = Upper (s["EXT"].empty () ? "wl6" : s["EXT"]);
            b.episodes = ToInt (s["EPISODES"], 1);
            b.maps = ToInt (s["MAPS"], 10);
            if (!FindDataSetExt (dir, b.ext, b.data) || b.data.Count () < 8)
                continue;
            if (!FileExists (Join (dir, s["EXE"])))
                continue;
            bases.push_back (b);
        }
    }
    return bases;
}

// the base game for data with this extension: WL6/WL1/WL3 -> Wolf3D,
// SOD/SD1/SD2/SD3/SDM -> Spear of Destiny
static const Base *BaseFor (const std::vector<Base> &bases, const std::string &ext)
{
    std::string want = ext;
    if (ext == "WL1" || ext == "WL3" || ext == "WJ6")
        want = "WL6";
    else if (ext == "SD1" || ext == "SD2" || ext == "SD3" || ext == "SDM")
        want = "SOD";
    for (const Base &b : bases)
        if (b.ext == want)
            return &b;
    return NULL;
}

static bool LoadBaseMaps (const Base &b, MapSet &maps)
{
    std::string err;
    return LoadMaps (b.data.path[D_MAPHEAD], b.data.path[D_GAMEMAPS], maps, err);
}

static bool LoadSrcMaps (const ModData &m, MapSet &maps, std::string &err)
{
    if (!m.file[D_MAPHEAD] || !m.file[D_GAMEMAPS])
        return false;
    // LoadMaps reads files: put both into a temporary folder
#ifdef _WIN32
    wchar_t t[MAX_PATH];
    GetTempPathW (MAX_PATH, t);
    char u[MAX_PATH * 3];
    WideCharToMultiByte (CP_UTF8, 0, t, -1, u, sizeof (u), NULL, NULL);
    const std::string tmp = Join (u, "wolfmod-" + std::to_string (GetCurrentProcessId ()));
#else
    const std::string tmp = "/tmp/wolfmod-" + std::to_string ((long) getpid ());
#endif
    MakeDirs (tmp);
    const std::string h = Join (tmp, "MAPHEAD.TMP"), g = Join (tmp, "GAMEMAPS.TMP");
    bool ok = WriteFile (h, m.file[D_MAPHEAD]->data) && WriteFile (g, m.file[D_GAMEMAPS]->data) &&
        LoadMaps (h, g, maps, err, !m.maptemp);
    RemoveFile (h);
    RemoveFile (g);
    RemoveDir (tmp);
    return ok;
}

static bool SameMap (const Map &a, const Map &b)
{
    if (a.present != b.present || a.width != b.width || a.height != b.height)
        return false;
    for (int p = 0; p < 2; p++)                 // plane 2 is unused
        if (a.plane[p] != b.plane[p])
            return false;
    return true;
}

//--------------------------------------------------------------------------
// names

// a folder name that works everywhere: ASCII letters, digits, space - _
static std::string FolderName (const std::string &utf8)
{
    static const struct { const char *from, *to; } tr[] = {
        { "ı", "i" }, { "İ", "I" }, { "ş", "s" }, { "Ş", "S" }, { "ğ", "g" },
        { "Ğ", "G" }, { "ü", "u" }, { "Ü", "U" }, { "ö", "o" }, { "Ö", "O" },
        { "ç", "c" }, { "Ç", "C" }, { "ä", "a" }, { "Ä", "A" }, { "ß", "ss" } };
    std::string s;
    for (size_t i = 0; i < utf8.size ();)
    {
        bool done = false;
        for (const auto &t : tr)
        {
            const size_t n = strlen (t.from);
            if (!utf8.compare (i, n, t.from))
            {
                s += t.to;
                i += n;
                done = true;
                break;
            }
        }
        if (done)
            continue;
        const unsigned char c = utf8[i];
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
            c == '-' || c == '_' || c == ' ')
            s += (char) c;
        else if (c == '.' || c == '(' || c == ')')
            s += ' ';
        else if (c >= 0x80)
        {
            while (i + 1 < utf8.size () && ((unsigned char) utf8[i + 1] & 0xc0) == 0x80)
                i++;
            s += '_';
        }
        i++;
    }
    while (!s.empty () && (s.back () == ' ' || s.back () == '_'))
        s.pop_back ();
    while (!s.empty () && (s[0] == ' ' || s[0] == '_'))
        s.erase (0, 1);
    if (s.size () > 40)
        s.resize (40);
    return s.empty () ? "mod" : s;
}

static std::string Stem (const std::string &src)
{
    std::string n = BaseName (src);
    const size_t dot = n.rfind ('.');
    if (dot != std::string::npos && dot > 0 && !DirExists (src))
        n = n.substr (0, dot);
    return n;
}

static std::string UniqueDir (const std::string &mods, const std::string &name)
{
    std::string d = Join (mods, name);
    for (int k = 2; DirExists (d) || FileExists (d); k++)
        d = Join (mods, name + " " + std::to_string (k));
    return d;
}

static std::string DataName (int idx, const std::string &ext)
{
    return std::string (dataNames[idx]) + "." + ext;
}

//--------------------------------------------------------------------------
// import

struct Result
{
    bool ok = false;
    std::string dir, folder, title;
};

static int SameIndexSprites (const Vswap &a, const Vswap &b, int n)
{
    int same = 0;
    for (int i = 0; i < n; i++)
        same += a.pages[a.spriteStart + i] == b.pages[b.spriteStart + i];
    return same;
}

// base sprites found in the mod at another position: inserted sprites
static int ShiftedSprites (const Vswap &mod, const Vswap &base)
{
    std::map<std::vector<uint8_t>, int> where;
    for (int i = 0; i < mod.Sprites (); i++)
        where.emplace (mod.pages[mod.spriteStart + i], i);
    int shifted = 0;
    for (int i = 0; i < base.Sprites (); i++)
    {
        auto it = where.find (base.pages[base.spriteStart + i]);
        if (it != where.end () && it->second != i)
            shifted++;
    }
    return shifted;
}

static Result Import (const std::string &src, const std::string &root, bool write,
    const std::vector<SrcFile> &files, const ModData &m, const Base &base)
{
    Result r;
    const std::string ext = base.ext;
    r.title = Stem (src);
    r.folder = FolderName (r.title);
    const std::string mods = Join (root, "mods");
    r.dir = UniqueDir (mods, r.folder);
    r.folder = BaseName (r.dir);

    Say ("Mod: %s", "Mod: %s", r.title.c_str ());
    Say ("Oyun: %s (%s dosyaları)", "Game: %s (%s files)", base.name.c_str (), m.ext.c_str ());
    if (m.ext != ext)
        Say ("Dosyalar .%s olarak kaydedilecek.", "Files will be stored as .%s.", ext.c_str ());

    std::vector<std::pair<std::string, std::vector<uint8_t> > > outFiles;
    std::vector<std::string> notes;
    int fits = 0, total = 0;

    // maps
    if (m.file[D_GAMEMAPS] || m.file[D_MAPHEAD])
    {
        total++;
        MapSet mod, bmaps;
        std::string err;
        if (!LoadSrcMaps (m, mod, err))
            Warn ("Haritalar okunamadı (%s); ana oyunun haritaları kullanılacak.",
                "The maps could not be read (%s); the base game's maps are used.",
                m.file[D_MAPHEAD] ? (m.file[D_GAMEMAPS] ? "bozuk" : "GAMEMAPS yok") : "MAPHEAD yok");
        else if (!LoadBaseMaps (base, bmaps))
            Warn ("Ana oyunun haritaları okunamadı.", "The base game's maps could not be read.");
        else
        {
            const int slots = base.episodes * base.maps;
            int own = 0, filled = 0, wrong = 0, changed = 0;
            for (int i = 0; i < slots && i < NUMMAPS; i++)
            {
                Map &mm = mod.maps[i];
                if (mm.present && (mm.width != 64 || mm.height != 64))
                {
                    mm = bmaps.maps[i];
                    wrong++;
                }
                else if (!mm.present)
                {
                    mm = bmaps.maps[i];
                    filled++;
                }
                else
                {
                    own++;
                    changed += !SameMap (mm, bmaps.maps[i]);
                }
            }
            Say ("Haritalar: %d harita (%d tanesi ana oyundan farklı).",
                "Maps: %d maps (%d differ from the base game).", own, changed);
            if (filled)
                Say ("  Boş %d harita yeri ana oyunun haritalarıyla dolduruldu (sıradaki bölüme geçince oyun çökmesin diye).",
                    "  %d empty map slots were filled with the base game's maps (so the next level never crashes).", filled);
            if (wrong)
                Warn ("%d harita 64x64 değil, bu motor yalnız 64x64 harita açar; yerlerine ana oyunun haritaları kondu.",
                    "%d maps are not 64x64, which this engine cannot load; the base game's maps were used instead.", wrong);
            if (filled || wrong || m.maptemp)
            {
                const std::string h = Join (r.dir, DataName (D_MAPHEAD, ext));
                const std::string g = Join (r.dir, DataName (D_GAMEMAPS, ext));
                if (write)
                {
                    MakeDirs (r.dir);
                    if (!SaveMaps (h, g, mod, err))
                        Warn ("Haritalar yazılamadı: %s", "Could not write the maps: %s", err.c_str ());
                }
            }
            else
            {
                outFiles.push_back ({ DataName (D_MAPHEAD, ext), m.file[D_MAPHEAD]->data });
                outFiles.push_back ({ DataName (D_GAMEMAPS, ext), m.file[D_GAMEMAPS]->data });
            }
            fits++;
        }
    }

    // walls, sprites, sounds
    if (m.file[D_VSWAP])
    {
        total++;
        Vswap mv, bv;
        std::vector<uint8_t> bfile;
        if (!LoadVswap (m.file[D_VSWAP]->data, mv))
            Warn ("VSWAP bozuk; ana oyunun duvarları ve spriteları kullanılacak.",
                "VSWAP is damaged; the base game's walls and sprites are used.");
        else if (!ReadFile (base.data.path[D_VSWAP], bfile) || !LoadVswap (bfile, bv))
            Warn ("Ana oyunun VSWAP dosyası okunamadı.", "The base game's VSWAP could not be read.");
        else
        {
            const int walls = mv.spriteStart, bwalls = bv.spriteStart;
            Say ("Duvarlar: %d sayfa (ana oyun %d) - kullanılıyor.",
                "Walls: %d pages (base game %d) - used.", walls, bwalls);
            const int ms = mv.Sprites (), bs = bv.Sprites ();
            bool useModSprites = true, keepBaseTail = false;
            if (ms == bs)
                Say ("Spritelar: %d, ana oyunla aynı düzende - kullanılıyor.",
                    "Sprites: %d, same layout as the base game - used.", ms);
            else
            {
                const int n = std::min (ms, bs);
                const int same = SameIndexSprites (mv, bv, n), shifted = ShiftedSprites (mv, bv);
                if (same + shifted < n / 4)
                {
                    // redrawn sprites: nothing to compare
                    keepBaseTail = ms < bs;
                    Warn ("Spritelar: mod %d, ana oyun %d. Spritelar baştan çizilmiş, sıra karşılaştırılamadı: yeni spritelar sona eklendiyse sorun yok, araya eklendiyse bazı nesneler yanlış görünebilir.",
                        "Sprites: mod %d, base game %d. The sprites were redrawn, so their order could not be compared: fine if new sprites were added at the end, some objects may look wrong if they were inserted.",
                        ms, bs);
                }
                else if (shifted > same)
                {
                    useModSprites = false;
                    Warn ("Spritelar: mod %d, ana oyun %d. Mod araya yeni spritelar eklemiş, sıra kaymış (%d sprite başka yerde); bizim kodla nesneler yanlış görünürdü. Ana oyunun spriteları kullanılıyor.",
                        "Sprites: mod %d, base game %d. The mod inserted new sprites and the order moved (%d sprites elsewhere); objects would look wrong with our code. The base game's sprites are used.",
                        ms, bs, shifted);
                }
                else if (ms > bs)
                    Warn ("Spritelar: mod %d, ana oyun %d. Sondaki %d yeni sprite bizim kodda kullanılmaz (yeni düşman/eşya için EXE değişikliği gerekir).",
                        "Sprites: mod %d, base game %d. The %d extra sprites at the end are not used by our code (new enemies/items need EXE changes).",
                        ms, bs, ms - bs);
                else
                {
                    keepBaseTail = true;
                    Warn ("Spritelar: mod %d, ana oyun %d. Eksik %d sprite ana oyundan tamamlandı.",
                        "Sprites: mod %d, base game %d. The missing %d sprites were taken from the base game.",
                        ms, bs, bs - ms);
                }
            }
            const int msnd = (int) mv.pages.size () - mv.soundStart;
            Say ("Sesler (dijital): %d sayfa - kullanılıyor.", "Sounds (digitized): %d pages - used.", msnd);

            std::vector<uint8_t> vdata;
            if (useModSprites && !keepBaseTail)
                vdata = m.file[D_VSWAP]->data;
            else
            {
                Vswap c;
                c.pages.assign (mv.pages.begin (), mv.pages.begin () + mv.spriteStart);
                c.spriteStart = (int) c.pages.size ();
                for (int i = 0; i < bs; i++)
                    c.pages.push_back (useModSprites && i < ms ?
                        mv.pages[mv.spriteStart + i] : bv.pages[bv.spriteStart + i]);
                c.soundStart = (int) c.pages.size ();
                c.pages.insert (c.pages.end (), mv.pages.begin () + mv.soundStart, mv.pages.end ());
                vdata = SaveVswap (c);
            }
            outFiles.push_back ({ DataName (D_VSWAP, ext), vdata });
            fits += useModSprites && !keepBaseTail;
        }
    }

    // menu/HUD graphics: the chunk count is built into the engine
    if (m.file[D_VGAHEAD] || m.file[D_VGAGRAPH] || m.file[D_VGADICT])
    {
        total++;
        const int bc = VgaChunks (base.data.path[D_VGAHEAD]);
        const int mc = m.file[D_VGAHEAD] ? (int) (m.file[D_VGAHEAD]->data.size () / 3) - 1 : -1;
        if (!m.file[D_VGAHEAD] || !m.file[D_VGAGRAPH] || !m.file[D_VGADICT])
            Warn ("Grafik dosyaları eksik (VGAHEAD, VGAGRAPH, VGADICT üçü birlikte gerekir); menü ve HUD grafikleri orijinal kalacak.",
                "Graphics files are incomplete (VGAHEAD, VGAGRAPH and VGADICT go together); menu and HUD graphics stay original.");
        else if (mc != bc)
            Warn ("Grafikler: mod %d parça, ana oyun %d. Düzen farklı (EXE'ye bağlı); menü, HUD ve ara ekran grafikleri orijinal kalacak.",
                "Graphics: mod %d chunks, base game %d. The layout differs (tied to the EXE); menu, HUD and intermission graphics stay original.",
                mc, bc);
        else
        {
            Say ("Grafikler (menü/HUD): %d parça, aynı düzen - kullanılıyor.",
                "Graphics (menu/HUD): %d chunks, same layout - used.", mc);
            for (int i : { D_VGAHEAD, D_VGAGRAPH, D_VGADICT })
                outFiles.push_back ({ DataName (i, ext), m.file[i]->data });
            fits++;
        }
    }

    // music and AdLib sounds
    if (m.file[D_AUDIOHED] || m.file[D_AUDIOT])
    {
        total++;
        const int bc = AudioChunks (base.data.path[D_AUDIOHED]);
        const int mc = m.file[D_AUDIOHED] ? (int) (m.file[D_AUDIOHED]->data.size () / 4) - 1 : -1;
        if (!m.file[D_AUDIOHED] || !m.file[D_AUDIOT])
            Warn ("Müzik dosyaları eksik (AUDIOHED ve AUDIOT birlikte gerekir); müzik orijinal kalacak.",
                "Music files are incomplete (AUDIOHED and AUDIOT go together); music stays original.");
        else if (mc != bc)
            Warn ("Müzik/AdLib sesleri: mod %d parça, ana oyun %d. Düzen farklı; müzik ve AdLib sesleri orijinal kalacak.",
                "Music/AdLib sounds: mod %d chunks, base game %d. The layout differs; music and AdLib sounds stay original.",
                mc, bc);
        else
        {
            Say ("Müzik ve AdLib sesleri: %d parça - kullanılıyor.",
                "Music and AdLib sounds: %d chunks - used.", mc);
            outFiles.push_back ({ DataName (D_AUDIOHED, ext), m.file[D_AUDIOHED]->data });
            outFiles.push_back ({ DataName (D_AUDIOT, ext), m.file[D_AUDIOT]->data });
            fits++;
        }
    }

    // the EXE
    int tier = (fits == total) ? 1 : 2;
    if (!m.exes.empty ())
    {
        // the same EXE as the original game next to the base data?
        bool original = false;
        for (const std::string &bx : base.data.exes)
        {
            std::vector<uint8_t> d;
            for (const SrcFile *x : m.exes)
                if (Upper (BaseName (bx)) == x->name && ReadFile (bx, d) && d == x->data)
                    original = true;
        }
        if (original)
            Say ("EXE: orijinal oyunun EXE'siyle aynı - kod değişikliği yok.",
                "EXE: same as the original game's - no code changes.");
        else
        {
            tier = 3;
            Warn ("EXE: mod kendi EXE'siyle geliyor (%s). Oyun kodu değişmiş olabilir: yeni düşman, silah, eşya veya özellikler bizim sürümde çalışmaz; haritalar ve uyumlu grafikler çalışır. EXE 'orijinal' klasöründe saklandı.",
                "EXE: the mod comes with its own EXE (%s). The game code may be changed: new enemies, weapons, items or features do not work in our version; maps and fitting graphics do. The EXE was kept in the 'orijinal' folder.",
                m.exes[0]->name.c_str ());
        }
    }

    if (!total)
    {
        Warn ("Bu kaynakta oyun verisi yok.", "There is no game data in this source.");
        return r;
    }

    const char *verdict[4] = { "", en ? "fully compatible" : "tam uyumlu",
        en ? "partly compatible (some parts stay original)" : "kısmen uyumlu (bazı parçalar orijinal kalıyor)",
        en ? "partly compatible (the mod changes game code)" : "kısmen uyumlu (mod oyun kodunu değiştiriyor)" };
    out += "\n";
    Say ("Sonuç: %s.", "Result: %s.", verdict[tier]);

    if (!write)
    {
        r.ok = true;
        return r;
    }

    if (!MakeDirs (r.dir))
    {
        Warn ("Klasör açılamadı: %s", "Could not make the folder: %s", r.dir.c_str ());
        return r;
    }
    for (auto &f : outFiles)
        if (!WriteFile (Join (r.dir, f.first), f.second))
        {
            Warn ("Yazılamadı: %s", "Could not write: %s", f.first.c_str ());
            return r;
        }
    for (const SrcFile *t : m.texts)
        if (!FileExists (Join (r.dir, BaseName (t->rel))))
            WriteFile (Join (r.dir, BaseName (t->rel)), t->data);
    if (!m.exes.empty () || !m.other.empty ())
    {
        const std::string o = Join (r.dir, "orijinal");
        MakeDirs (o);
        for (const SrcFile *x : m.exes)
            WriteFile (Join (o, BaseName (x->rel)), x->data);
        for (const SrcFile *x : m.other)
            WriteFile (Join (o, BaseName (x->rel)), x->data);
        // the original data files too, for a later, better conversion
        for (int i = 0; i < 8; i++)
            if (m.file[i])
                WriteFile (Join (o, BaseName (m.file[i]->rel)), m.file[i]->data);
    }

    std::string ini = "; " + std::string (en ? "Made by wolfmod from: " : "wolfmod tarafından şundan yapıldı: ") +
        BaseName (src) + "\n[mod]\nname=" + r.title + "\nbase=" + base.name +
        "\ncompat=" + std::to_string (tier) + "\nsource=" + BaseName (src) + "\n";
    WriteIni (Join (r.dir, "mod.ini"), ini);

    r.ok = true;
    return r;
}

// the report goes into the mod folder too; the launcher selects the mod
static void Finish (const Result &r)
{
    WriteIni (Join (r.dir, "UYUMLULUK.txt"), out);
    out += "\n";
    Say ("Eklendi: mods\\%s (launcher'da 'Modlar' altında seçili).",
        "Added: mods\\%s (selected under 'Mods' in the launcher).", r.folder.c_str ());
    out += "@select " + r.folder + " 0 0\n";
}

//--------------------------------------------------------------------------
// the "My maps" collection

// normal levels only: no boss, no secret level (their end works differently)
static std::vector<int> CollectionSlots (const Base &b)
{
    std::vector<int> s;
    if (b.ext == "SOD")
    {
        for (int i : { 0, 1, 2, 3, 5, 6, 7, 8, 10, 11, 12, 13, 14, 16 })
            if (i < b.maps)
                s.push_back (i);
    }
    else
        for (int e = 0; e < b.episodes; e++)
            for (int i = 0; i < 8 && i < b.maps; i++)
                s.push_back (e * b.maps + i);
    return s;
}

static int AddMaps (const std::string &src, const std::string &root,
    const std::vector<SrcFile> &files, const ModData &m, const Base &base)
{
    MapSet mod, bmaps;
    std::string err;
    if (!LoadSrcMaps (m, mod, err))
    {
        Warn ("Harita okunamadı. GAMEMAPS ve MAPHEAD dosyası birlikte gerekir.",
            "The map could not be read. GAMEMAPS and MAPHEAD are needed together.");
        return 1;
    }
    if (!LoadBaseMaps (base, bmaps))
    {
        Warn ("Ana oyunun haritaları okunamadı.", "The base game's maps could not be read.");
        return 1;
    }

    // the maps that are new: present and different from the base game
    std::vector<int> fresh;
    for (int i = 0; i < NUMMAPS; i++)
        if (mod.maps[i].present && !SameMap (mod.maps[i], bmaps.maps[i]))
            fresh.push_back (i);
    if (fresh.empty ())
    {
        Warn ("Bu dosyadaki haritalar ana oyunun haritalarıyla aynı; eklenecek yeni harita yok.",
            "The maps in this file are the same as the base game's; there is no new map to add.");
        return 1;
    }

    // own walls: then the map only looks right as a mod
    bool ownWalls = false;
    if (m.file[D_VSWAP])
    {
        std::vector<uint8_t> b;
        ownWalls = !ReadFile (base.data.path[D_VSWAP], b) || b != m.file[D_VSWAP]->data;
    }
    if (ownWalls || fresh.size () > 8)
    {
        if (ownWalls)
            Say ("Bu harita kendi duvar/sprite dosyasıyla (VSWAP) geliyor; doğru görünmesi için mod olarak ekleniyor.\n",
                "This map comes with its own walls/sprites (VSWAP); it is added as a mod so it looks right.\n");
        else
            Say ("Bu dosyada %d yeni harita var: harita paketi olarak Modlar'a ekleniyor.\n",
                "This file has %d new maps: it is added to Mods as a map pack.\n", (int) fresh.size ());
        Result r = Import (src, root, true, files, m, base);
        if (!r.ok)
            return 1;
        Finish (r);
        return warnings ? 2 : 0;
    }

    // the collection folder and its maps
    const std::string folder = "Haritalarim-" + FolderName (base.name);
    const std::string dir = Join (Join (root, "mods"), folder);
    const std::string head = Join (dir, DataName (D_MAPHEAD, base.ext));
    const std::string game = Join (dir, DataName (D_GAMEMAPS, base.ext));
    MapSet coll;
    const bool exists = FileExists (head) && FileExists (game);
    if (exists ? !LoadMaps (head, game, coll, err) : !LoadBaseMaps (base, coll))
    {
        Warn ("Harita koleksiyonu okunamadı: %s", "Could not read the map collection: %s", dir.c_str ());
        return 1;
    }
    Ini ini = ReadIni (Join (dir, "mod.ini"));
    auto &used = ini["maps"];

    const std::vector<int> slots = CollectionSlots (base);
    int firstSlot = -1;
    for (int f : fresh)
    {
        const Map &nm = mod.maps[f];
        // already in the collection?
        int at = -1;
        for (int s : slots)
            if (used.count (std::to_string (s)) && SameMap (coll.maps[s], nm))
                at = s;
        if (at < 0)
        {
            for (int s : slots)
                if (!used.count (std::to_string (s)))
                {
                    at = s;
                    break;
                }
            if (at < 0)
            {
                Warn ("Koleksiyon dolu (%d harita). mods\\%s\\mod.ini içindeki [maps] bölümünden bir satır silersen o yer yeniden kullanılır.",
                    "The collection is full (%d maps). Remove a line from [maps] in mods\\%s\\mod.ini to free that slot.",
                    (int) slots.size (), folder.c_str ());
                break;
            }
            if (nm.width != 64 || nm.height != 64)
            {
                Warn ("'%s' 64x64 değil; bu motor yalnız 64x64 harita açar.",
                    "'%s' is not 64x64; this engine only loads 64x64 maps.", nm.name.c_str ());
                continue;
            }
            coll.maps[at] = nm;
            used[std::to_string (at)] = BaseName (src) + " | " + nm.name;
            Say ("Eklendi: '%s'", "Added: '%s'", nm.name.c_str ());
        }
        else
            Say ("Zaten koleksiyonda: '%s'", "Already in the collection: '%s'", nm.name.c_str ());
        if (base.ext == "SOD")
            Say ("  Yeri: Haritalarım, harita %d", "  Slot: My maps, map %d", at + 1);
        else
            Say ("  Yeri: Haritalarım, bölüm %d, harita %d", "  Slot: My maps, episode %d, map %d",
                at / base.maps + 1, at % base.maps + 1);
        if (firstSlot < 0)
            firstSlot = at;
    }
    if (firstSlot < 0)
        return 1;

    if (!MakeDirs (dir) || !SaveMaps (head, game, coll, err))
    {
        Warn ("Koleksiyon yazılamadı: %s", "Could not write the collection: %s", err.c_str ());
        return 1;
    }
    std::string text = std::string ("; ") + (en ? "Your own maps, added with \"Add map\". Lines under [maps]: slot = source | map name\n" :
        "Kendi haritaların, \"Harita ekle\" ile eklendi. [maps] altındaki satırlar: yer = kaynak | harita adı\n") +
        "[mod]\nname=" + (en ? "My maps" : "Haritalarım") + "\nbase=" + base.name + "\ncompat=1\nkind=collection\n[maps]\n";
    std::vector<std::pair<int, std::string> > list;
    for (auto &kv : used)
        list.push_back ({ atoi (kv.first.c_str ()), kv.second });
    std::sort (list.begin (), list.end ());
    for (auto &l : list)
        text += std::to_string (l.first) + "=" + l.second + "\n";
    WriteIni (Join (dir, "mod.ini"), text);

    out += "\n";
    Say ("Launcher'da 'Modlar' altında 'Haritalarım' seçili; haritayı bitirince oyun ana oyunun sıradaki haritasıyla devam eder. Diğer oyuncular başlangıç noktasının yanındaki boş karelerde doğar.",
        "'My maps' under 'Mods' is selected in the launcher; after the map the game goes on with the base game's next map. The other players start on free squares next to the start point.");
    const int ep = base.ext == "SOD" ? 0 : firstSlot / base.maps;
    const int mp = base.ext == "SOD" ? firstSlot : firstSlot % base.maps;
    out += "@select " + folder + " " + std::to_string (ep) + " " + std::to_string (mp) + "\n";
    return warnings ? 2 : 0;
}

//--------------------------------------------------------------------------

static int Run (int argc, char **argv)
{
    std::vector<std::string> args;
    for (int i = 1; i < argc; i++)
    {
        if (!strcmp (argv[i], "--en"))
            en = true;
        else
            args.push_back (argv[i]);
    }
    if (args.size () != 3 || (args[0] != "import" && args[0] != "addmap" && args[0] != "info"))
    {
        Say ("Kullanım: wolfmod import|addmap|info <zip, klasör ya da dosya> <launcher klasörü> [--en]",
            "Usage: wolfmod import|addmap|info <zip, folder or file> <launcher folder> [--en]");
        return 1;
    }
    const std::string &cmd = args[0], &src = args[1], &root = args[2];

    std::vector<SrcFile> files;
    if (!LoadSource (src, files))
    {
        Warn ("Açılamadı: %s", "Could not open: %s", src.c_str ());
        return 1;
    }
    ModData m;
    if (!FindModData (files, m))
    {
        Warn ("Bu kaynakta Wolfenstein 3D / Spear of Destiny veri dosyası bulunamadı (GAMEMAPS, VSWAP ...).",
            "No Wolfenstein 3D / Spear of Destiny data files were found in this source (GAMEMAPS, VSWAP ...).");
        bool pk3 = false;
        for (const SrcFile &f : files)
        {
            const size_t dot = f.name.rfind ('.');
            if (dot != std::string::npos && (f.name.substr (dot) == ".PK3" ||
                f.name.substr (dot) == ".WAD" || f.name == "MAPINFO" || f.name.substr (0, 8) == "MAPINFO."))
                pk3 = true;
        }
        if (pk3)
            Say ("Bu bir ECWolf/GZDoom modu (pk3/wad); bu sürüm onları açamaz.",
                "This is an ECWolf/GZDoom mod (pk3/wad); this version cannot load those.");
        return 1;
    }
    const std::vector<Base> bases = FindBases (root);
    const Base *base = BaseFor (bases, m.ext);
    if (!base)
    {
        if (m.ext == "N3D" || m.ext == "BS1" || m.ext == "BS6" || m.ext == "VSI")
            Warn ("Bu dosyalar başka bir oyuna ait (.%s: Super 3D Noah's Ark / Blake Stone / ...); desteklenmiyor.",
                "These files belong to another game (.%s: Super 3D Noah's Ark / Blake Stone / ...); not supported.",
                m.ext.c_str ());
        else
            Warn (".%s dosyaları için launcher klasöründe ana oyun bulunamadı (games\\...\\game.ini içinde modbase=1 olan oyun).",
                "No base game for .%s files in the launcher folder (a game with modbase=1 in games\\...\\game.ini).",
                m.ext.c_str ());
        return 1;
    }
    if (m.ext == "WL1")
        Say ("Not: bunlar shareware (.WL1) dosyaları; tam sürümün motoruyla açılıyor.",
            "Note: these are shareware (.WL1) files; they are opened with the full version's engine.");

    if (cmd == "addmap")
        return AddMaps (src, root, files, m, *base);

    Result r = Import (src, root, cmd == "import", files, m, *base);
    if (!r.ok)
        return 1;
    if (cmd == "import")
        Finish (r);
    return warnings ? 2 : 0;
}

#ifdef _WIN32
int wmain (int argc, wchar_t **wargv)
{
    std::vector<std::string> a (argc);
    std::vector<char *> argv (argc + 1);
    for (int i = 0; i < argc; i++)
    {
        char buf[MAX_PATH * 4];
        WideCharToMultiByte (CP_UTF8, 0, wargv[i], -1, buf, sizeof (buf), NULL, NULL);
        a[i] = buf;
        argv[i] = &a[i][0];
    }
    argv[argc] = NULL;
    const int rc = Run (argc, argv.data ());
    DWORD w;
    WriteFile (GetStdHandle (STD_OUTPUT_HANDLE), out.data (), (DWORD) out.size (), &w, NULL);
    return rc;
}
#else
int main (int argc, char **argv)
{
    const int rc = Run (argc, argv);
    fwrite (out.data (), 1, out.size (), stdout);
    return rc;
}
#endif
