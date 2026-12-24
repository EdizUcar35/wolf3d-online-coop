// wolfdata.h - Wolfenstein 3D / Spear of Destiny data files for the mod
// tools (wolfmod) and the map editor: maps (MAPHEAD + GAMEMAPS, Carmack and
// RLEW compression), the data file set of a game or mod, and a few facts
// about VSWAP, VGAGRAPH and AUDIOT used to tell whether a mod fits.
//
// File names are UTF-8 everywhere; on Windows the helpers convert them.

#pragma once

#include <stdint.h>
#include <string>
#include <vector>

namespace WolfData
{
    enum { MAPPLANES = 3, NUMMAPS = 100 };

    struct Map
    {
        bool present = false;
        std::string name;
        int width = 64, height = 64;
        std::vector<uint16_t> plane[MAPPLANES];     // width * height each

        uint16_t &At (int p, int x, int y) { return plane[p][y * width + x]; }
        uint16_t At (int p, int x, int y) const { return plane[p][y * width + x]; }
        void Clear (int w = 64, int h = 64);
    };

    struct MapSet
    {
        uint16_t rlewTag = 0xABCD;
        std::vector<Map> maps;                      // NUMMAPS entries
        std::vector<uint8_t> extra;                 // MAPHEAD bytes after the offsets
    };

    // carmack = false reads MAPTEMP files (TED5 output, RLEW only)
    bool LoadMaps (const std::string &maphead, const std::string &gamemaps,
        MapSet &out, std::string &err, bool carmack = true);
    bool SaveMaps (const std::string &maphead, const std::string &gamemaps,
        const MapSet &set, std::string &err);

    // the 8 data files of a game, by base name (VSWAP, GAMEMAPS, ...)
    extern const char *const dataNames[8];

    struct DataSet
    {
        std::string dir, ext;           // ext as found (case kept), e.g. "WL6"
        std::string path[8];            // by dataNames index, "" = missing
        std::vector<std::string> exes;  // *.EXE next to the data
        int Count () const;
        bool Has (int i) const { return !path[i].empty (); }
    };

    // Looks in dir (and, with deep, its subfolders) for data files. When
    // there are several extensions, the one with the most files wins.
    bool FindDataSet (const std::string &dir, bool deep, DataSet &out);
    bool FindDataSetExt (const std::string &dir, const std::string &ext, DataSet &out);
    int DataIndex (const char *name);              // "VSWAP" -> 7, or -1

    struct VswapInfo { int chunks = 0, spriteStart = 0, soundStart = 0; };

    // all pages of a VSWAP: walls [0, spriteStart), sprites up to
    // soundStart, then the digitized sounds and their info page
    struct Vswap
    {
        int spriteStart = 0, soundStart = 0;
        std::vector<std::vector<uint8_t> > pages;
        int Sprites () const { return soundStart - spriteStart; }
    };
    bool LoadVswap (const std::vector<uint8_t> &file, Vswap &out);
    std::vector<uint8_t> SaveVswap (const Vswap &v);
    bool ReadVswapInfo (const std::string &path, VswapInfo &out);
    int VgaChunks (const std::string &vgahead);    // pictures, fonts, ... or -1
    int AudioChunks (const std::string &audiohed); // sounds and songs or -1

    // files and folders (UTF-8)
    bool ReadFile (const std::string &path, std::vector<uint8_t> &out);
    bool WriteFile (const std::string &path, const std::vector<uint8_t> &data);
    bool FileExists (const std::string &path);
    bool DirExists (const std::string &path);
    bool MakeDirs (const std::string &path);
    bool CopyFileTo (const std::string &from, const std::string &to);
    bool RemoveFile (const std::string &path);      // only for our own temporary files
    bool RemoveDir (const std::string &path);       // empty folders only
    std::vector<std::string> ListDir (const std::string &dir, bool dirs);
    std::string Join (const std::string &a, const std::string &b);
    std::string BaseName (const std::string &path);    // last part
    std::string DirName (const std::string &path);
    std::string Upper (std::string s);
    uint64_t FileSize (const std::string &path);
}
