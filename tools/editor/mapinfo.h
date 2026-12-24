// mapinfo.h - what the map codes mean (Wolfenstein 3D and Spear of
// Destiny, as the engine's ScanInfoPlane and SetupGameLevel read them),
// with the sprite numbers from the engine's own headers (tables_*.inc).

#pragma once

namespace MapInfo
{
    struct StatDef { int code, sprite, type, kind; };
    struct SpriteNums
    {
        int guard, officer, ss, dog, mutant, deadguard;
        int hans, gretel, gift, fat, schabbs, fake, mecha;
        int blinky, clyde, pinky, inky;
        int trans, uber, will, death, spectre, angel;
        int demo;
    };

    // editor kinds of static objects (tables_*.inc, kind column)
    enum StatKind { SK_DECO, SK_BLOCK, SK_KEY, SK_WEAPON, SK_AMMO, SK_HEALTH,
        SK_TREASURE, SK_SPECIAL };

    enum Kind { K_NONE, K_START, K_STATIC, K_ENEMY, K_BOSS, K_ARROW, K_PUSHWALL,
        K_VICTORY, K_DEAD, K_UNKNOWN };

    enum Enemy { E_GUARD, E_OFFICER, E_SS, E_DOG, E_MUTANT, NUM_ENEMIES };

    struct Obj
    {
        Kind kind = K_NONE;
        int sprite = -1;            // -1: no sprite (drawn as a symbol)
        int dir = -1;               // 0 east, 1 north, 2 west, 3 south (arrows: 0..7)
        int tier = 0;               // 0 every difficulty, 1 medium+, 2 hard
        bool patrol = false;
        bool block = false;         // players cannot walk there
        int statKind = -1;
        int enemy = -1;             // Enemy for K_ENEMY
        const char *tr = "", *en = "";
    };

    struct Game
    {
        bool spear;
        const StatDef *stats;
        const SpriteNums *spr;
    };

    const Game &GetGame (bool spear);
    Obj Describe (const Game &g, int code);         // plane 1 (objects)
    const char *StatName (int type, bool en);
    const char *EnemyName (int enemy, bool en);
    int EnemySprite (const Game &g, int enemy);
    int EnemyCode (int enemy, bool patrol, int dir, int tier);

    // plane 0 (walls, doors, floors)
    inline bool IsWall (int t) { return t >= 1 && t <= 63; }
    inline bool IsDoor (int t) { return t >= 90 && t <= 101; }
    inline bool IsFloor (int t) { return t >= 106 && t <= 143; }
    enum { ELEVATOR = 21, AMBUSH = 106, ALTELEVATOR = 107, FIRSTAREA = 107,
        DEFAULTFLOOR = 108, LASTAREA = 143, PUSHWALL = 98, VICTORY = 99 };
    inline int DoorLock (int t) { return (t - 90) / 2; }    // 0 normal 1 gold 2 silver 5 elevator
    inline bool DoorVertical (int t) { return (t & 1) == 0; }
}
