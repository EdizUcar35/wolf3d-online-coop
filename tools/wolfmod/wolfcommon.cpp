// wolfcommon.cpp - see wolfcommon.h

#include "wolfcommon.h"

#include <stdlib.h>
#include <string.h>
#include <algorithm>

using namespace WolfData;

namespace WolfCommon
{
    std::vector<std::string> ReadLines (const std::string &path)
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

    Ini ReadIni (const std::string &path)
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
    bool WriteIni (const std::string &path, const std::string &utf8)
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

    int ToInt (const std::string &s, int def)
    {
        if (s.empty ())
            return def;
        return atoi (s.c_str ());
    }

    std::vector<Base> FindBases (const std::string &root)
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
                b.exe = Join (dir, s["EXE"]);
            b.order = ToInt (s["ORDER"], 50);
                b.args = s["ARGS"];
                if (!FindDataSetExt (dir, b.ext, b.data) || b.data.Count () < 8)
                    continue;
                if (!FileExists (b.exe))
                    continue;
                bases.push_back (b);
            }
        }
        std::stable_sort (bases.begin (), bases.end (),
            [] (const Base &a, const Base &b) { return a.order < b.order; });
        return bases;
    }

    // the base game for data with this extension: WL6/WL1/WL3 -> Wolf3D,
    // SOD/SD1/SD2/SD3/SDM -> Spear of Destiny
    const Base *BaseFor (const std::vector<Base> &bases, const std::string &ext)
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

    bool LoadBaseMaps (const Base &b, MapSet &maps)
    {
        std::string err;
        return LoadMaps (b.data.path[3], b.data.path[2], maps, err);
    }

    bool SameMap (const Map &a, const Map &b)
    {
        if (a.present != b.present || a.width != b.width || a.height != b.height)
            return false;
        for (int p = 0; p < 2; p++)                 // plane 2 is unused
            if (a.plane[p] != b.plane[p])
                return false;
        return true;
    }

    // a folder name that works everywhere: ASCII letters, digits, space - _
    std::string FolderName (const std::string &utf8)
    {
        const struct { const char *from, *to; } tr[] = {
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

    std::string DataName (int idx, const std::string &ext)
    {
        return std::string (dataNames[idx]) + "." + ext;
    }

    // normal levels only: no boss, no secret level (their end works differently)
    std::vector<int> CollectionSlots (const Base &b)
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

    std::string CollectionFolder (const Base &b)
    {
        return "Haritalarim-" + FolderName (b.name);
    }

    bool SlotName (const Base &b, int slot, bool en, std::string &out)
    {
        char buf[64];
        if (b.maps * b.episodes <= 10 || b.ext == "SOD")
            snprintf (buf, sizeof (buf), en ? "map %d" : "harita %d", slot + 1);
        else
            snprintf (buf, sizeof (buf), en ? "episode %d, map %d" : "bölüm %d, harita %d",
                slot / b.maps + 1, slot % b.maps + 1);
        out = buf;
        return true;
    }

    bool LoadCollection (const std::string &root, const Base &b, Collection &c)
    {
        c.dir = Join (Join (root, "mods"), CollectionFolder (b));
        const std::string head = Join (c.dir, DataName (3, b.ext));
        const std::string game = Join (c.dir, DataName (2, b.ext));
        std::string err;
        c.exists = FileExists (head) && FileExists (game);
        if (c.exists ? !LoadMaps (head, game, c.maps, err) : !LoadBaseMaps (b, c.maps))
            return false;
        c.used.clear ();
        Ini ini = ReadIni (Join (c.dir, "mod.ini"));
        for (auto &kv : ini["maps"])
            c.used[atoi (kv.first.c_str ())] = kv.second;
        return true;
    }

    bool SaveCollection (const Base &b, const Collection &c, bool en, std::string &err)
    {
        if (!MakeDirs (c.dir) || !SaveMaps (Join (c.dir, DataName (3, b.ext)),
            Join (c.dir, DataName (2, b.ext)), c.maps, err))
        {
            if (err.empty ())
                err = "cannot write " + c.dir;
            return false;
        }
        std::string text = std::string ("; ") + (en ?
            "Your own maps (\"Add a map\" and the map editor). Lines under [maps]: slot = source | map name\n" :
            "Kendi haritaların (\"Harita ekle\" ve harita editörü). [maps] altındaki satırlar: yer = kaynak | harita adı\n") +
            "[mod]\nname=" + (en ? "My maps" : "Haritalarım") + "\nbase=" + b.name +
            "\ncompat=1\nkind=collection\n[maps]\n";
        for (auto &kv : c.used)
            text += std::to_string (kv.first) + "=" + kv.second + "\n";
        return WriteIni (Join (c.dir, "mod.ini"), text);
    }

    bool CompleteFolder (const Base &b, const std::string &dir)
    {
        for (int i = 0; i < 8; i++)
        {
            const std::string to = Join (dir, std::string (dataNames[i]) + "." + b.ext);
            if (!FileExists (to) && !CopyFileTo (b.data.path[i], to))
                return false;
        }
        return true;
    }
}
