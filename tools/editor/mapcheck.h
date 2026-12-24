// mapcheck.h - checks a map the way the engine and the co-op rules will
// meet it: starts and where players 2-4 appear, exits and room for the team
// at the switch, doors between walls, the map border, enemy copies.

#pragma once

#include "mapinfo.h"
#include "wolfdata.h"

#include <string>
#include <vector>

namespace MapCheck
{
    struct Issue
    {
        int level;                      // 0 info, 1 warning, 2 error (the game may stop)
        int x, y;                       // -1: whole map
        std::string text;
    };

    std::vector<Issue> Check (const WolfData::Map &m, const MapInfo::Game &g, bool en);

    // where players 2..4 appear next to the start (engine order); -1 if none
    struct Spawn { int x = -1, y = -1; bool sameRoom = true; };
    int FindStart (const WolfData::Map &m, int &sx, int &sy);   // number of starts
    std::vector<Spawn> Spawns (const WolfData::Map &m, const MapInfo::Game &g, int players);
}
