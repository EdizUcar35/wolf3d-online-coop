// wolfcommon.h - what wolfmod and the map editor share: the launcher
// folder's base games (games\\*\\game.ini), small INI files, folder names
// and the "My maps" collection.

#pragma once

#include "wolfdata.h"

#include <map>
#include <string>
#include <vector>

namespace WolfCommon
{
    struct Base
    {
        std::string name;                   // section, e.g. "Wolfenstein 3D"
        std::string dir, ext;               // ext upper case
        std::string exe, args;              // the game, from game.ini
        int episodes = 1, maps = 10, order = 50;
        WolfData::DataSet data;
    };

    // [section] -> KEY (upper case) -> value; files in UTF-8, UTF-8 with BOM
    // or UTF-16LE with BOM (what the launcher reads with any language)
    typedef std::map<std::string, std::map<std::string, std::string> > Ini;
    std::vector<std::string> ReadLines (const std::string &path);
    Ini ReadIni (const std::string &path);
    bool WriteIni (const std::string &path, const std::string &utf8);   // UTF-16LE
    int ToInt (const std::string &s, int def);

    // games with modbase=1 whose data and exe are there
    std::vector<Base> FindBases (const std::string &root);
    // WL6/WL1/WL3 -> Wolf3D, SOD/SD1/SD2/SD3/SDM -> Spear of Destiny
    const Base *BaseFor (const std::vector<Base> &bases, const std::string &ext);
    bool LoadBaseMaps (const Base &b, WolfData::MapSet &maps);
    bool SameMap (const WolfData::Map &a, const WolfData::Map &b);

    std::string FolderName (const std::string &utf8);   // ASCII, safe everywhere
    std::string DataName (int idx, const std::string &ext);

    // "My maps": mods\\Haritalarim-<game>\\, normal level slots only
    std::string CollectionFolder (const Base &b);
    std::vector<int> CollectionSlots (const Base &b);
    bool SlotName (const Base &b, int slot, bool en, std::string &out);
    struct Collection
    {
        std::string dir;                    // mods\\Haritalarim-<game>
        WolfData::MapSet maps;              // the base game's maps where none was added
        std::map<int, std::string> used;    // slot -> "source | map name"
        bool exists = false;
    };
    bool LoadCollection (const std::string &root, const Base &b, Collection &c);
    bool SaveCollection (const Base &b, const Collection &c, bool en, std::string &err);

    // copies the base game's data files a folder does not have (never replaces)
    bool CompleteFolder (const Base &b, const std::string &dir);
}
