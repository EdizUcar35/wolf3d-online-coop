// wolfdata.cpp - see wolfdata.h

#include "wolfdata.h"

#include <stdio.h>
#include <string.h>
#include <algorithm>
#include <map>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace WolfData
{
    const char *const dataNames[8] = { "AUDIOHED", "AUDIOT", "GAMEMAPS",
        "MAPHEAD", "VGADICT", "VGAGRAPH", "VGAHEAD", "VSWAP" };

    //----------------------------------------------------------------------
    // files

#ifdef _WIN32
    static std::wstring W (const std::string &s)
    {
        if (s.empty ())
            return std::wstring ();
        const int n = MultiByteToWideChar (CP_UTF8, 0, s.c_str (), -1, NULL, 0);
        std::wstring w (n, 0);
        MultiByteToWideChar (CP_UTF8, 0, s.c_str (), -1, &w[0], n);
        w.resize (n - 1);
        return w;
    }

    static std::string U (const wchar_t *w)
    {
        const int n = WideCharToMultiByte (CP_UTF8, 0, w, -1, NULL, 0, NULL, NULL);
        std::string s (n, 0);
        WideCharToMultiByte (CP_UTF8, 0, w, -1, &s[0], n, NULL, NULL);
        s.resize (n - 1);
        return s;
    }

    static FILE *Open (const std::string &path, const char *mode)
    {
        wchar_t m[8];
        for (int i = 0; i < 7 && (m[i] = mode[i]) != 0; i++)
            m[i + 1] = 0;
        return _wfopen (W (path).c_str (), m);
    }
#else
    static FILE *Open (const std::string &path, const char *mode)
    {
        return fopen (path.c_str (), mode);
    }
#endif

    bool ReadFile (const std::string &path, std::vector<uint8_t> &out)
    {
        FILE *f = Open (path, "rb");
        if (!f)
            return false;
        fseek (f, 0, SEEK_END);
        const long n = ftell (f);
        fseek (f, 0, SEEK_SET);
        out.resize (n > 0 ? n : 0);
        const bool ok = n <= 0 || fread (&out[0], 1, n, f) == (size_t) n;
        fclose (f);
        return ok;
    }

    bool WriteFile (const std::string &path, const std::vector<uint8_t> &data)
    {
        FILE *f = Open (path, "wb");
        if (!f)
            return false;
        const bool ok = data.empty () || fwrite (&data[0], 1, data.size (), f) == data.size ();
        return fclose (f) == 0 && ok;
    }

    bool FileExists (const std::string &path)
    {
#ifdef _WIN32
        const DWORD a = GetFileAttributesW (W (path).c_str ());
        return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
#else
        struct stat st;
        return stat (path.c_str (), &st) == 0 && S_ISREG (st.st_mode);
#endif
    }

    bool DirExists (const std::string &path)
    {
#ifdef _WIN32
        const DWORD a = GetFileAttributesW (W (path).c_str ());
        return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY);
#else
        struct stat st;
        return stat (path.c_str (), &st) == 0 && S_ISDIR (st.st_mode);
#endif
    }

    uint64_t FileSize (const std::string &path)
    {
        FILE *f = Open (path, "rb");
        if (!f)
            return 0;
        fseek (f, 0, SEEK_END);
        const long n = ftell (f);
        fclose (f);
        return n > 0 ? (uint64_t) n : 0;
    }

    bool MakeDirs (const std::string &path)
    {
        if (path.empty () || DirExists (path))
            return true;
        const std::string parent = DirName (path);
        if (!parent.empty () && parent != path && !MakeDirs (parent))
            return false;
#ifdef _WIN32
        return CreateDirectoryW (W (path).c_str (), NULL) || DirExists (path);
#else
        return mkdir (path.c_str (), 0755) == 0 || DirExists (path);
#endif
    }

    bool CopyFileTo (const std::string &from, const std::string &to)
    {
        std::vector<uint8_t> d;
        return ReadFile (from, d) && WriteFile (to, d);
    }

    bool RemoveFile (const std::string &path)
    {
#ifdef _WIN32
        return DeleteFileW (W (path).c_str ()) != 0;
#else
        return remove (path.c_str ()) == 0;
#endif
    }

    bool RemoveDir (const std::string &path)
    {
#ifdef _WIN32
        return RemoveDirectoryW (W (path).c_str ()) != 0;
#else
        return rmdir (path.c_str ()) == 0;
#endif
    }

    std::vector<std::string> ListDir (const std::string &dir, bool dirs)
    {
        std::vector<std::string> out;
#ifdef _WIN32
        WIN32_FIND_DATAW fd;
        HANDLE h = FindFirstFileW (W (Join (dir, "*")).c_str (), &fd);
        if (h == INVALID_HANDLE_VALUE)
            return out;
        do
        {
            if (fd.cFileName[0] == L'.')
                continue;
            const bool isDir = (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
            if (isDir == dirs)
                out.push_back (U (fd.cFileName));
        } while (FindNextFileW (h, &fd));
        FindClose (h);
#else
        DIR *d = opendir (dir.c_str ());
        if (!d)
            return out;
        while (struct dirent *e = readdir (d))
        {
            if (e->d_name[0] == '.')
                continue;
            if (DirExists (Join (dir, e->d_name)) == dirs)
                out.push_back (e->d_name);
        }
        closedir (d);
#endif
        std::sort (out.begin (), out.end ());
        return out;
    }

    std::string Join (const std::string &a, const std::string &b)
    {
        if (a.empty ())
            return b;
        const char last = a[a.size () - 1];
        if (last == '/' || last == '\\')
            return a + b;
#ifdef _WIN32
        return a + "\\" + b;
#else
        return a + "/" + b;
#endif
    }

    std::string BaseName (const std::string &path)
    {
        std::string p = path;
        while (!p.empty () && (p.back () == '/' || p.back () == '\\'))
            p.pop_back ();
        const size_t s = p.find_last_of ("/\\");
        return s == std::string::npos ? p : p.substr (s + 1);
    }

    std::string DirName (const std::string &path)
    {
        std::string p = path;
        while (p.size () > 1 && (p.back () == '/' || p.back () == '\\'))
            p.pop_back ();
        const size_t s = p.find_last_of ("/\\");
        if (s == std::string::npos)
            return "";
        if (s == 0)
            return p.substr (0, 1);
        if (s == 2 && p[1] == ':')              // C:\ stays C:\.
            return p.substr (0, 3);
        return p.substr (0, s);
    }

    std::string Upper (std::string s)
    {
        for (char &c : s)
            if (c >= 'a' && c <= 'z')
                c -= 32;
        return s;
    }

    //----------------------------------------------------------------------
    // maps

    void Map::Clear (int w, int h)
    {
        width = w;
        height = h;
        for (int p = 0; p < MAPPLANES; p++)
            plane[p].assign (w * h, 0);
    }

    static uint16_t RdW (const uint8_t *p) { return (uint16_t) (p[0] | (p[1] << 8)); }
    static uint32_t RdL (const uint8_t *p)
    {
        return (uint32_t) p[0] | ((uint32_t) p[1] << 8) | ((uint32_t) p[2] << 16) |
            ((uint32_t) p[3] << 24);
    }
    static void PutW (std::vector<uint8_t> &v, uint16_t w)
    {
        v.push_back ((uint8_t) w);
        v.push_back ((uint8_t) (w >> 8));
    }
    static void PutL (std::vector<uint8_t> &v, uint32_t l)
    {
        PutW (v, (uint16_t) l);
        PutW (v, (uint16_t) (l >> 16));
    }

    enum { NEARTAG = 0xA7, FARTAG = 0xA8 };

    // Carmack expansion: in = compressed bytes after the length word
    static bool CarmackExpand (const uint8_t *in, size_t inLen, size_t outBytes,
        std::vector<uint16_t> &out)
    {
        out.clear ();
        const size_t words = outBytes / 2;
        size_t ip = 0;
        while (out.size () < words)
        {
            if (ip + 2 > inLen)
                return false;
            uint16_t ch = RdW (in + ip);
            ip += 2;
            const uint8_t high = ch >> 8;
            if (high == NEARTAG || high == FARTAG)
            {
                const int count = ch & 0xff;
                if (!count)
                {
                    if (ip >= inLen)
                        return false;
                    ch |= in[ip++];
                    out.push_back (ch);
                    continue;
                }
                size_t from;
                if (high == NEARTAG)
                {
                    if (ip >= inLen)
                        return false;
                    const int back = in[ip++];
                    if ((size_t) back > out.size ())
                        return false;
                    from = out.size () - back;
                }
                else
                {
                    if (ip + 2 > inLen)
                        return false;
                    from = RdW (in + ip);
                    ip += 2;
                    if (from >= out.size ())
                        return false;
                }
                for (int i = 0; i < count && out.size () < words; i++)
                    out.push_back (out[from + i]);
            }
            else
                out.push_back (ch);
        }
        return true;
    }

    static bool RlewExpand (const std::vector<uint16_t> &in, size_t outWords,
        uint16_t tag, std::vector<uint16_t> &out)
    {
        out.clear ();
        size_t i = 0;
        while (out.size () < outWords && i < in.size ())
        {
            const uint16_t w = in[i++];
            if (w == tag)
            {
                if (i + 2 > in.size ())
                    return false;
                const uint16_t count = in[i++], value = in[i++];
                for (int k = 0; k < count && out.size () < outWords; k++)
                    out.push_back (value);
            }
            else
                out.push_back (w);
        }
        return out.size () == outWords;
    }

    static std::vector<uint16_t> RlewCompress (const std::vector<uint16_t> &in,
        uint16_t tag)
    {
        std::vector<uint16_t> out;
        size_t i = 0;
        while (i < in.size ())
        {
            size_t run = 1;
            while (i + run < in.size () && in[i + run] == in[i] && run < 0xffff)
                run++;
            if (run > 3 || in[i] == tag)
            {
                out.push_back (tag);
                out.push_back ((uint16_t) run);
                out.push_back (in[i]);
            }
            else
                for (size_t k = 0; k < run; k++)
                    out.push_back (in[i]);
            i += run;
        }
        return out;
    }

    // "Carmack" without back references: the engine reads it fine, words
    // with an A7/A8 high byte are escaped
    static void CarmackStore (const std::vector<uint16_t> &in, std::vector<uint8_t> &out)
    {
        for (uint16_t w : in)
        {
            const uint8_t high = w >> 8;
            if (high == NEARTAG || high == FARTAG)
            {
                PutW (out, (uint16_t) (high << 8));
                out.push_back ((uint8_t) w);
            }
            else
                PutW (out, w);
        }
    }

    bool LoadMaps (const std::string &maphead, const std::string &gamemaps,
        MapSet &out, std::string &err, bool carmack)
    {
        std::vector<uint8_t> head, maps;
        // MAPHEAD: RLEW tag and up to 100 offsets (some mods keep only as
        // many as the game has maps; the engine reads only those)
        if (!ReadFile (maphead, head) || head.size () < 6)
        {
            err = "cannot read " + maphead;
            return false;
        }
        const int count = std::min<int> (NUMMAPS, (int) (head.size () - 2) / 4);
        if (!ReadFile (gamemaps, maps))
        {
            err = "cannot read " + gamemaps;
            return false;
        }
        out.rlewTag = RdW (&head[0]);
        if (count == NUMMAPS)
            out.extra.assign (head.begin () + 2 + 4 * NUMMAPS, head.end ());
        out.maps.assign (NUMMAPS, Map ());
        for (int m = 0; m < count; m++)
        {
            const uint32_t pos = RdL (&head[2 + 4 * m]);
            if (pos == 0 || pos == 0xffffffff || pos + 38 > maps.size ())
                continue;
            const uint8_t *h = &maps[pos];
            Map &map = out.maps[m];
            map.width = RdW (h + 18);
            map.height = RdW (h + 20);
            char name[17];
            memcpy (name, h + 22, 16);
            name[16] = 0;
            map.name = name;
            if (map.width <= 0 || map.height <= 0 || map.width > 256 || map.height > 256)
                continue;
            bool ok = true;
            for (int p = 0; p < MAPPLANES && ok; p++)
            {
                const uint32_t start = RdL (h + 4 * p);
                const uint16_t len = RdW (h + 12 + 2 * p);
                if (start + len > maps.size () || len < 2)
                {
                    ok = false;
                    break;
                }
                std::vector<uint16_t> rlew, plane;
                if (carmack)
                {
                    const uint16_t expanded = RdW (&maps[start]);
                    if (!CarmackExpand (&maps[start + 2], len - 2, expanded, rlew) ||
                        rlew.empty ())
                    {
                        ok = false;
                        break;
                    }
                }
                else
                    for (uint16_t i = 0; i + 1 < len; i += 2)
                        rlew.push_back (RdW (&maps[start + i]));
                // rlew[0] = size of the plane in bytes
                std::vector<uint16_t> body (rlew.begin () + 1, rlew.end ());
                if (!RlewExpand (body, (size_t) map.width * map.height, out.rlewTag, plane))
                {
                    ok = false;
                    break;
                }
                map.plane[p] = plane;
            }
            if (ok)
                map.present = true;
            else
                map = Map ();
        }
        return true;
    }

    bool SaveMaps (const std::string &maphead, const std::string &gamemaps,
        const MapSet &set, std::string &err)
    {
        std::vector<uint8_t> maps, head;
        const char sig[] = "TED5v1.0";
        maps.insert (maps.end (), sig, sig + 8);
        PutW (head, set.rlewTag);
        std::vector<uint32_t> offsets (NUMMAPS, 0);
        for (int m = 0; m < NUMMAPS && m < (int) set.maps.size (); m++)
        {
            const Map &map = set.maps[m];
            if (!map.present)
                continue;
            uint32_t start[MAPPLANES];
            uint16_t len[MAPPLANES];
            for (int p = 0; p < MAPPLANES; p++)
            {
                std::vector<uint16_t> rlew;
                rlew.push_back ((uint16_t) (map.width * map.height * 2));
                const std::vector<uint16_t> c = RlewCompress (map.plane[p], set.rlewTag);
                rlew.insert (rlew.end (), c.begin (), c.end ());
                std::vector<uint8_t> carm;
                PutW (carm, (uint16_t) (rlew.size () * 2));
                CarmackStore (rlew, carm);
                if (carm.size () > 0xffff)
                {
                    err = "map " + map.name + " is too large";
                    return false;
                }
                start[p] = (uint32_t) maps.size ();
                len[p] = (uint16_t) carm.size ();
                maps.insert (maps.end (), carm.begin (), carm.end ());
            }
            offsets[m] = (uint32_t) maps.size ();
            for (int p = 0; p < MAPPLANES; p++)
                PutL (maps, start[p]);
            for (int p = 0; p < MAPPLANES; p++)
                PutW (maps, len[p]);
            PutW (maps, (uint16_t) map.width);
            PutW (maps, (uint16_t) map.height);
            char name[16];
            memset (name, 0, sizeof (name));
            strncpy (name, map.name.c_str (), 15);
            maps.insert (maps.end (), name, name + 16);
            const char ted[] = "!ID!";
            maps.insert (maps.end (), ted, ted + 4);
        }
        for (int m = 0; m < NUMMAPS; m++)
            PutL (head, offsets[m]);
        head.insert (head.end (), set.extra.begin (), set.extra.end ());
        if (!WriteFile (gamemaps, maps) || !WriteFile (maphead, head))
        {
            err = "cannot write " + gamemaps;
            return false;
        }
        return true;
    }

    //----------------------------------------------------------------------
    // data sets

    int DataIndex (const char *name)
    {
        for (int i = 0; i < 8; i++)
            if (!strcmp (dataNames[i], name))
                return i;
        return -1;
    }

    int DataSet::Count () const
    {
        int n = 0;
        for (int i = 0; i < 8; i++)
            n += Has (i);
        return n;
    }

    static void Scan (const std::string &dir, bool deep, int depth,
        std::map<std::string, DataSet> &byExt, std::vector<std::string> &exes)
    {
        for (const std::string &f : ListDir (dir, false))
        {
            const std::string up = Upper (f);
            const size_t dot = up.rfind ('.');
            if (dot == std::string::npos)
                continue;
            const std::string base = up.substr (0, dot), ext = up.substr (dot + 1);
            if (ext == "EXE")
            {
                exes.push_back (Join (dir, f));
                continue;
            }
            const int idx = DataIndex (base.c_str ());
            if (idx < 0 || ext.size () != 3)
                continue;
            DataSet &d = byExt[ext];
            if (d.path[idx].empty ())
            {
                d.path[idx] = Join (dir, f);
                d.ext = f.substr (dot + 1);
                if (d.dir.empty ())
                    d.dir = dir;
            }
        }
        if (deep && depth < 4)
            for (const std::string &sub : ListDir (dir, true))
                Scan (Join (dir, sub), deep, depth + 1, byExt, exes);
    }

    bool FindDataSetExt (const std::string &dir, const std::string &ext, DataSet &out)
    {
        std::map<std::string, DataSet> byExt;
        std::vector<std::string> exes;
        Scan (dir, false, 0, byExt, exes);
        auto it = byExt.find (Upper (ext));
        if (it == byExt.end ())
            return false;
        out = it->second;
        out.exes = exes;
        return true;
    }

    bool FindDataSet (const std::string &dir, bool deep, DataSet &out)
    {
        std::map<std::string, DataSet> byExt;
        std::vector<std::string> exes;
        Scan (dir, deep, 0, byExt, exes);
        const DataSet *best = NULL;
        for (const auto &kv : byExt)
            if (!best || kv.second.Count () > best->Count ())
                best = &kv.second;
        if (!best)
            return false;
        out = *best;
        out.exes = exes;
        return true;
    }

    bool ReadVswapInfo (const std::string &path, VswapInfo &out)
    {
        FILE *f = Open (path, "rb");
        if (!f)
            return false;
        uint8_t h[6];
        const bool ok = fread (h, 1, 6, f) == 6;
        fclose (f);
        if (!ok)
            return false;
        out.chunks = RdW (h);
        out.spriteStart = RdW (h + 2);
        out.soundStart = RdW (h + 4);
        return true;
    }

    bool LoadVswap (const std::vector<uint8_t> &f, Vswap &out)
    {
        if (f.size () < 6)
            return false;
        const int chunks = RdW (&f[0]);
        out.spriteStart = RdW (&f[2]);
        out.soundStart = RdW (&f[4]);
        const size_t data = 6 + (size_t) chunks * 6;
        if (chunks <= 0 || data > f.size () || out.spriteStart > out.soundStart ||
            out.soundStart > chunks)
            return false;
        std::vector<uint32_t> off (chunks + 1);
        for (int i = 0; i < chunks; i++)
            off[i] = RdL (&f[6 + 4 * i]);
        off[chunks] = (uint32_t) f.size ();
        out.pages.assign (chunks, std::vector<uint8_t> ());
        for (int i = 0; i < chunks; i++)
        {
            if (!off[i])
                continue;                       // empty page
            const uint16_t len = RdW (&f[6 + 4 * chunks + 2 * i]);
            // like the engine: the size is the distance to the next page,
            // or the stored length when the next page is empty
            uint32_t next = 0;
            for (int k = i + 1; k <= chunks && !next; k++)
                next = off[k];
            uint32_t size = (i + 1 < chunks && !off[i + 1]) ? len : next - off[i];
            if (off[i] > f.size () || off[i] + size > f.size ())
                return false;
            out.pages[i].assign (f.begin () + off[i], f.begin () + off[i] + size);
        }
        return true;
    }

    std::vector<uint8_t> SaveVswap (const Vswap &v)
    {
        const int chunks = (int) v.pages.size ();
        std::vector<uint8_t> f;
        PutW (f, (uint16_t) chunks);
        PutW (f, (uint16_t) v.spriteStart);
        PutW (f, (uint16_t) v.soundStart);
        uint32_t pos = 6 + chunks * 6;
        for (int i = 0; i < chunks; i++)
        {
            PutL (f, v.pages[i].empty () ? 0 : pos);
            pos += (uint32_t) v.pages[i].size ();
        }
        for (int i = 0; i < chunks; i++)
            PutW (f, (uint16_t) v.pages[i].size ());
        for (int i = 0; i < chunks; i++)
            f.insert (f.end (), v.pages[i].begin (), v.pages[i].end ());
        return f;
    }

    int VgaChunks (const std::string &vgahead)
    {
        const uint64_t n = FileSize (vgahead);
        return n ? (int) (n / 3) - 1 : -1;
    }

    int AudioChunks (const std::string &audiohed)
    {
        const uint64_t n = FileSize (audiohed);
        return n ? (int) (n / 4) - 1 : -1;
    }
}
