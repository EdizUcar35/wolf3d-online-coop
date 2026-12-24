// mapinfo.cpp - see mapinfo.h

#include "mapinfo.h"

namespace MapInfo
{
#include "tables_wl6.inc"
#include "tables_sod.inc"

    static const Game wolf = { false, statDefs_wl6, &sprites_wl6 };
    static const Game spear = { true, statDefs_sod, &sprites_sod };

    const Game &GetGame (bool sp) { return sp ? spear : wolf; }

    const char *StatName (int type, bool en)
    {
        static const char *tr[] = { "Süs", "Engel", "Kan/kemik (+1 can)", "Köpek maması",
            "İlk yardım", "Altın anahtar", "Gümüş anahtar", "Anahtar 3", "Anahtar 4", "Haç",
            "Kadeh", "Sandık", "Taç", "Mermi", "Mermi", "Makineli tüfek", "Chaingun", "Yemek",
            "Ekstra can", "25 mermi", "Kader Mızrağı", "Sırt çantası", "Su birikintisi",
            "Mutfak", "Mermi kutusu" };
        static const char *eng[] = { "Decoration", "Obstacle", "Gibs (+1 HP)", "Dog food",
            "First aid", "Gold key", "Silver key", "Key 3", "Key 4", "Cross", "Chalice",
            "Chest", "Crown", "Ammo clip", "Ammo clip", "Machine gun", "Chain gun", "Food",
            "Extra life", "25 ammo", "Spear of Destiny", "Backpack", "Puddle", "Kitchen",
            "Ammo box" };
        const int n = sizeof (tr) / sizeof (tr[0]);
        if (type < 0 || type >= n)
            return en ? "Object" : "Nesne";
        return en ? eng[type] : tr[type];
    }

    const char *EnemyName (int e, bool en)
    {
        static const char *tr[] = { "Asker", "Subay", "SS", "Köpek", "Mutant" };
        static const char *eng[] = { "Guard", "Officer", "SS", "Dog", "Mutant" };
        return e >= 0 && e < NUM_ENEMIES ? (en ? eng[e] : tr[e]) : "?";
    }

    int EnemySprite (const Game &g, int e)
    {
        const SpriteNums &s = *g.spr;
        const int n[] = { s.guard, s.officer, s.ss, s.dog, s.mutant };
        return e >= 0 && e < NUM_ENEMIES ? n[e] : -1;
    }

    // stand/patrol base codes; tiers +36/+72 (mutants +18/+36)
    static const int standBase[] = { 108, 116, 126, 134, 216 };
    static const int patrolBase[] = { 112, 120, 130, 138, 220 };

    int EnemyCode (int e, bool patrol, int dir, int tier)
    {
        if (e < 0 || e >= NUM_ENEMIES)
            return 0;
        const int step = e == E_MUTANT ? 18 : 36;
        return (patrol ? patrolBase[e] : standBase[e]) + tier * step + (dir & 3);
    }

    Obj Describe (const Game &g, int code)
    {
        Obj o;
        if (!code)
            return o;
        const SpriteNums &s = *g.spr;
        if (code >= 19 && code <= 22)
        {
            o.kind = K_START;
            static const int dirs[] = { 1, 0, 3, 2 };   // N E S W
            o.dir = dirs[code - 19];
            o.tr = "Oyuncu başlangıcı";
            o.en = "Player start";
            return o;
        }
        for (const StatDef *d = g.stats; d->code; d++)
            if (d->code == code)
            {
                o.kind = K_STATIC;
                o.sprite = d->sprite;
                o.statKind = d->kind;
                o.block = d->kind == SK_BLOCK;
                o.tr = StatName (d->type, false);
                o.en = StatName (d->type, true);
                return o;
            }
        if (code >= 90 && code <= 97)
        {
            o.kind = K_ARROW;
            o.dir = code - 90;
            o.tr = "Devriye dönüş oku";
            o.en = "Patrol turn arrow";
            return o;
        }
        if (code == PUSHWALL)
        {
            o.kind = K_PUSHWALL;
            o.tr = "İtilebilir duvar (gizli geçit)";
            o.en = "Push wall (secret)";
            return o;
        }
        if (code == VICTORY)
        {
            o.kind = K_VICTORY;
            o.tr = "Oyun sonu karesi";
            o.en = "Victory tile";
            return o;
        }
        if (code == 124)
        {
            o.kind = K_DEAD;
            o.sprite = s.deadguard;
            o.tr = "Ölü asker";
            o.en = "Dead guard";
            return o;
        }
        // regular enemies
        for (int e = 0; e < NUM_ENEMIES; e++)
        {
            const int step = e == E_MUTANT ? 18 : 36;
            for (int tier = 0; tier < 3; tier++)
                for (int p = 0; p < 2; p++)
                {
                    const int base = (p ? patrolBase[e] : standBase[e]) + tier * step;
                    if (code >= base && code < base + 4)
                    {
                        o.kind = K_ENEMY;
                        o.enemy = e;
                        o.sprite = EnemySprite (g, e);
                        o.dir = code - base;
                        o.tier = tier;
                        o.patrol = p != 0;
                        o.tr = EnemyName (e, false);
                        o.en = EnemyName (e, true);
                        return o;
                    }
                }
        }
        struct B { int code, sprite; const char *tr, *en; bool spearOnly, wolfOnly; };
        const B bosses[] = {
            { 214, s.hans, "Hans Grosse", "Hans Grosse", false, true },
            { 197, s.gretel, "Gretel Grosse", "Gretel Grosse", false, true },
            { 215, s.gift, "Otto Giftmacher", "Otto Giftmacher", false, true },
            { 179, s.fat, "General Fettgesicht", "General Fettgesicht", false, true },
            { 196, s.schabbs, "Dr. Schabbs", "Dr. Schabbs", false, true },
            { 160, s.fake, "Sahte Hitler", "Fake Hitler", false, true },
            { 178, s.mecha, "Hitler (zırhlı)", "Hitler (mech)", false, true },
            { 224, s.blinky, "Hayalet", "Ghost", false, true },
            { 225, s.clyde, "Hayalet", "Ghost", false, true },
            { 226, s.pinky, "Hayalet", "Ghost", false, true },
            { 227, s.inky, "Hayalet", "Ghost", false, true },
            { 125, s.trans, "Trans Grosse", "Trans Grosse", true, false },
            { 142, s.uber, "Übermutant", "Ubermutant", true, false },
            { 143, s.will, "Barnacle Wilhelm", "Barnacle Wilhelm", true, false },
            { 161, s.death, "Ölüm Şövalyesi", "Death Knight", true, false },
            { 106, s.spectre, "Hayalet (Spectre)", "Spectre", true, false },
            { 107, s.angel, "Ölüm Meleği", "Angel of Death", true, false } };
        for (const B &b : bosses)
            if (b.code == code && (g.spear ? !b.wolfOnly : !b.spearOnly))
            {
                o.kind = K_BOSS;
                o.sprite = b.sprite;
                o.tr = b.tr;
                o.en = b.en;
                return o;
            }
        o.kind = K_UNKNOWN;
        o.tr = "Bilinmeyen nesne";
        o.en = "Unknown object";
        return o;
    }
}
