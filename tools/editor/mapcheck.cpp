// mapcheck.cpp - see mapcheck.h

#include "mapcheck.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <deque>

using namespace MapInfo;
using WolfData::Map;

namespace MapCheck
{
    static std::string Fmt (bool en, const char *tr, const char *eng, ...)
    {
        char buf[512];
        va_list ap;
        va_start (ap, eng);
        vsnprintf (buf, sizeof (buf), en ? eng : tr, ap);
        va_end (ap);
        return buf;
    }

    static int P0 (const Map &m, int x, int y)
    {
        return x >= 0 && y >= 0 && x < m.width && y < m.height ? m.At (0, x, y) : 1;
    }

    static int P1 (const Map &m, int x, int y)
    {
        return x >= 0 && y >= 0 && x < m.width && y < m.height ? m.At (1, x, y) : 0;
    }

    // a square people can stand on (doors count: they open)
    static bool Walkable (const Map &m, const Game &g, int x, int y, bool doors)
    {
        const int t = P0 (m, x, y);
        if (IsDoor (t))
            return doors;
        if (!IsFloor (t))
            return false;
        const Obj o = Describe (g, P1 (m, x, y));
        return !o.block;
    }

    int FindStart (const Map &m, int &sx, int &sy)
    {
        int n = 0;
        sx = sy = -1;
        for (int y = 0; y < m.height; y++)              // the engine's order: the last one wins
            for (int x = 0; x < m.width; x++)
            {
                const int c = m.At (1, x, y);
                if (c >= 19 && c <= 22)
                {
                    n++;
                    sx = x;
                    sy = y;
                }
            }
        return n;
    }

    // the engine's NextPlayerSpawnTile pattern
    static const int pattern[] = {
        43, -3,-3,  42, -2,-3,  41, -1,-3,  40,  0,-3,  39,  1,-3,  38,  2,-3,  37,  3,-3,
        44, -3,-2,  21, -2,-2,  20, -1,-2,  19,  0,-2,  18,  1,-2,  17,  2,-2,  36,  3,-2,
        45, -3,-1,  22, -2,-1,   7, -1,-1,   6,  0,-1,   5,  1,-1,  16,  2,-1,  35,  3,-1,
        46, -3, 0,  23, -2, 0,   8, -1, 0,   0,  0, 0,   4,  1, 0,  15,  2, 0,  34,  3, 0,
        47, -3, 1,  24, -2, 1,   1, -1, 1,   2,  0, 1,   3,  1, 1,  14,  2, 1,  33,  3, 1,
        48, -3, 2,   9, -2, 2,  10, -1, 2,  11,  0, 2,  12,  1, 2,  13,  2, 2,  32,  3, 2,
        25, -3, 3,  26, -2, 3,  27, -1, 3,  28,  0, 3,  29,  1, 3,  30,  2, 3,  31,  3, 3 };

    static bool PatternTile (int n, int &dx, int &dy)
    {
        for (int i = 0; i < 49; i++)
            if (pattern[i * 3] == n)
            {
                dx = pattern[i * 3 + 1];
                dy = pattern[i * 3 + 2];
                return true;
            }
        return false;
    }

    // squares reachable from (sx, sy) without opening doors
    static std::vector<char> Room (const Map &m, const Game &g, int sx, int sy, bool doors)
    {
        std::vector<char> seen (m.width * m.height, 0);
        std::deque<int> q;
        if (sx < 0)
            return seen;
        seen[sy * m.width + sx] = 1;
        q.push_back (sy * m.width + sx);
        while (!q.empty ())
        {
            const int i = q.front ();
            q.pop_front ();
            const int x = i % m.width, y = i / m.width;
            const int d[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
            for (auto &dd : d)
            {
                const int nx = x + dd[0], ny = y + dd[1];
                if (nx < 0 || ny < 0 || nx >= m.width || ny >= m.height)
                    continue;
                const int j = ny * m.width + nx;
                if (seen[j])
                    continue;
                // push walls open a way too (only when looking for any way)
                const bool push = doors && P1 (m, nx, ny) == PUSHWALL;
                if (!Walkable (m, g, nx, ny, doors) && !push)
                    continue;
                seen[j] = 1;
                q.push_back (j);
            }
        }
        return seen;
    }

    // as the engine (SpawnPlayer): first a free square of the pattern that
    // can be walked to from the start within 4 squares (doors open), then
    // any free square of the pattern
    std::vector<Spawn> Spawns (const Map &m, const Game &g, int players)
    {
        std::vector<Spawn> out;
        int sx, sy;
        if (!FindStart (m, sx, sy))
            return out;
        bool reach[9][9] = {};
        {
            int qx[81], qy[81], head = 0, tail = 0;
            reach[4][4] = true;
            qx[tail] = sx;
            qy[tail++] = sy;
            while (head < tail)
            {
                const int x = qx[head], y = qy[head++];
                const int d[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
                for (auto &dd : d)
                {
                    const int nx = x + dd[0], ny = y + dd[1];
                    if (nx - sx < -4 || nx - sx > 4 || ny - sy < -4 || ny - sy > 4 ||
                        nx < 0 || ny < 0 || nx >= m.width || ny >= m.height ||
                        reach[ny - sy + 4][nx - sx + 4])
                        continue;
                    const int t = m.At (0, nx, ny);
                    if (!IsFloor (t) && !IsDoor (t))
                        continue;
                    if (IsFloor (t) && m.At (1, nx, ny) == PUSHWALL)
                        continue;
                    reach[ny - sy + 4][nx - sx + 4] = true;
                    qx[tail] = nx;
                    qy[tail++] = ny;
                }
            }
        }
        std::vector<int> used = { sy * m.width + sx };
        for (int p = 1; p < players; p++)
        {
            Spawn s;
            for (int pass = 0; pass < 2 && s.x < 0; pass++)
                for (int n = 0; n < 49; n++)
                {
                    int dx, dy;
                    if (!PatternTile (n, dx, dy))
                        continue;
                    if (pass == 0 && !reach[dy + 4][dx + 4])
                        continue;
                    const int x = sx + dx, y = sy + dy;
                    if (x < 0 || y < 0 || x >= m.width || y >= m.height)
                        continue;
                    const int t = m.At (0, x, y);
                    if (!IsFloor (t))
                        continue;
                    const int c = m.At (1, x, y);
                    const Obj o = Describe (g, c);
                    const bool ok = c == 0 || (c >= 19 && c <= 22) ||
                        (o.kind == K_STATIC && !o.block);
                    bool taken = false;
                    for (int u : used)
                        taken |= u == y * m.width + x;
                    if (!ok || taken)
                        continue;
                    s.x = x;
                    s.y = y;
                    s.sameRoom = pass == 0;
                    used.push_back (y * m.width + x);
                    break;
                }
            out.push_back (s);
        }
        return out;
    }

    std::vector<Issue> Check (const Map &m, const Game &g, bool en)
    {
        std::vector<Issue> out;
        auto add = [&] (int level, int x, int y, const std::string &t) {
            out.push_back ({ level, x, y, t });
        };

        // codes the engine does not know, the border
        int badCode = 0, bx = -1, by = -1, open = 0, ox = -1, oy = -1;
        for (int y = 0; y < m.height; y++)
            for (int x = 0; x < m.width; x++)
            {
                const int t = m.At (0, x, y);
                if (!IsWall (t) && !IsDoor (t) && !IsFloor (t))
                {
                    if (!badCode++)
                        bx = x, by = y;
                }
                const bool edge = x == 0 || y == 0 || x == m.width - 1 || y == m.height - 1;
                if (edge && !IsWall (t))
                {
                    if (!open++)
                        ox = x, oy = y;
                }
            }
        if (badCode)
            add (2, bx, by, Fmt (en, "%d karede geçersiz zemin/duvar kodu (ör. %d,%d): boş kare 0 olamaz, zemin 108-143 olmalı.",
                "%d squares have an invalid floor/wall code (e.g. %d,%d): empty squares cannot be 0, floors are 108-143.",
                badCode, bx, by));
        if (open)
            add (1, ox, oy, Fmt (en, "Harita kenarında %d kare duvar değil: kenar tamamen duvar olmalı.",
                "%d squares on the map edge are not walls: the edge must be all walls.", open));

        // starts and teammates
        int sx, sy;
        const int starts = FindStart (m, sx, sy);
        if (!starts)
            add (2, -1, -1, Fmt (en, "Oyuncu başlangıcı yok (nesne 19-22).", "No player start (object 19-22)."));
        else
        {
            if (starts > 1)
                add (1, sx, sy, Fmt (en, "%d başlangıç var; oyun sonuncusunu (en alttaki) kullanır.",
                    "%d starts; the game uses the last one (lowest on the map).", starts));
            if (!IsFloor (m.At (0, sx, sy)))
                add (2, sx, sy, Fmt (en, "Başlangıç bir duvarın ya da kapının üstünde.",
                    "The start is on a wall or a door."));
            const std::vector<Spawn> sp = Spawns (m, g, 4);
            for (size_t i = 0; i < sp.size (); i++)
            {
                if (sp[i].x < 0)
                    add (2, sx, sy, Fmt (en, "Oyuncu %d için başlangıcın 3 kare yakınında boş zemin yok: oyun açılmaz. Başlangıcın çevresinde boş yer bırak.",
                        "No free floor square within 3 squares of the start for player %d: the game will not start. Leave free squares around the start.", (int) i + 2));
                else if (!sp[i].sameRoom)
                    add (1, sp[i].x, sp[i].y, Fmt (en, "Oyuncu %d duvarın öbür yanında (%d,%d) doğar: başlangıcın çevresinde boş yer bırak.",
                        "Player %d starts behind a wall (%d,%d): leave free squares around the start.",
                        (int) i + 2, sp[i].x, sp[i].y));
            }
        }

        // exits
        int exits = 0, ex = -1, ey = -1;
        for (int y = 0; y < m.height; y++)
            for (int x = 0; x < m.width; x++)
                if (m.At (0, x, y) == ELEVATOR)
                {
                    bool reach = false;
                    const int d[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
                    for (auto &dd : d)
                        reach |= IsFloor (P0 (m, x + dd[0], y + dd[1]));
                    if (!reach)
                        continue;
                    exits++;
                    if (ex < 0)
                        ex = x, ey = y;
                    // room for the team: floor within 5 squares
                    int room = 0;
                    for (int yy = y - 5; yy <= y + 5; yy++)
                        for (int xx = x - 5; xx <= x + 5; xx++)
                            room += Walkable (m, g, xx, yy, false);
                    if (room < 4)
                        add (1, x, y, Fmt (en, "Çıkışın çevresinde 4 kişilik yer yok (takım çıkışında herkes 5 kare yakın olmalı).",
                            "No room for 4 players near the exit (with team exit everyone must be within 5 squares)."));
                }
        bool victory = false;
        for (int i = 0; i < m.width * m.height; i++)
            victory |= m.plane[1][i] == VICTORY;
        if (!exits && !victory)
            add (1, -1, -1, Fmt (en, "Çıkış yok: asansör şalteri (duvar 21) zemine bakmalı.",
                "No exit: an elevator switch (wall 21) facing a floor square."));
        if (starts && exits)
        {
            const std::vector<char> reach = Room (m, g, sx, sy, true);
            bool ok = false;
            for (int y = 0; y < m.height && !ok; y++)
                for (int x = 0; x < m.width && !ok; x++)
                    if (m.At (0, x, y) == ELEVATOR)
                    {
                        const int d[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
                        for (auto &dd : d)
                        {
                            const int nx = x + dd[0], ny = y + dd[1];
                            if (nx >= 0 && ny >= 0 && nx < m.width && ny < m.height &&
                                reach[ny * m.width + nx])
                                ok = true;
                        }
                    }
            if (!ok)
                add (1, ex, ey, Fmt (en, "Başlangıçtan çıkışa yol yok (kapılar ve itilebilir duvarlar açık sayıldı).",
                    "No way from the start to the exit (doors and push walls counted as open)."));
        }

        // doors, objects on walls, push walls
        int doors = 0, objWall = 0, owx = -1, owy = -1;
        for (int y = 0; y < m.height; y++)
            for (int x = 0; x < m.width; x++)
            {
                const int t = m.At (0, x, y), c = m.At (1, x, y);
                if (IsDoor (t))
                {
                    doors++;
                    const bool v = DoorVertical (t);
                    const bool walls = v ? (IsWall (P0 (m, x, y - 1)) && IsWall (P0 (m, x, y + 1)))
                                         : (IsWall (P0 (m, x - 1, y)) && IsWall (P0 (m, x + 1, y)));
                    if (!walls)
                        add (1, x, y, Fmt (en, "Kapının iki yanında duvar yok (%d,%d).",
                            "A door without walls on both sides (%d,%d).", x, y));
                }
                if (c == PUSHWALL && !IsWall (t))
                    add (1, x, y, Fmt (en, "İtilebilir duvar işareti duvarın üstünde değil (%d,%d).",
                        "A push wall marker that is not on a wall (%d,%d).", x, y));
                else if (c && c != PUSHWALL && (IsWall (t) || IsDoor (t)))
                {
                    if (!objWall++)
                        owx = x, owy = y;
                }
            }
        if (doors > 64)
            add (2, -1, -1, Fmt (en, "%d kapı var; oyun en çok 64 kapı açar.", "%d doors; the game loads at most 64.", doors));
        if (objWall)
            add (1, owx, owy, Fmt (en, "%d nesne duvarın ya da kapının üstünde (ör. %d,%d); oyunda görünmez ya da sıkışır.",
                "%d objects are on walls or doors (e.g. %d,%d); in the game they vanish or get stuck.", objWall, owx, owy));

        // enemies and their co-op copies
        int standing = 0, total = 0, stuck = 0, sx2 = -1, sy2 = -1;
        for (int y = 0; y < m.height; y++)
            for (int x = 0; x < m.width; x++)
            {
                const Obj o = Describe (g, m.At (1, x, y));
                if (o.kind != K_ENEMY && o.kind != K_BOSS)
                    continue;
                total++;
                if (o.kind == K_ENEMY && !o.patrol)
                {
                    standing++;
                    int free = 0;
                    for (int yy = y - 1; yy <= y + 1; yy++)
                        for (int xx = x - 1; xx <= x + 1; xx++)
                            if ((xx != x || yy != y) && Walkable (m, g, xx, yy, false) &&
                                Describe (g, P1 (m, xx, yy)).kind == K_NONE)
                                free++;
                    if (!free && !stuck++)
                        sx2 = x, sy2 = y;
                }
            }
        if (stuck)
            add (0, sx2, sy2, Fmt (en, "%d bekleyen düşmanın yanında boş kare yok: co-op'ta onların kopyası konamaz.",
                "%d standing enemies have no free square next to them: no co-op copies for them.", stuck));
        const int four = total + standing * 39 / 10;      // 4 players, balanced profile
        if (four > 900)
            add (1, -1, -1, Fmt (en, "4 kişide yaklaşık %d düşman olur; 900'den sonra kopya eklenmez.",
                "About %d enemies with 4 players; past 900 no more copies are added.", four));
        add (0, -1, -1, Fmt (en, "Düşman: %d (bekleyen %d). 4 kişi, dengeli profil: yaklaşık %d.",
            "Enemies: %d (%d standing). 4 players, balanced profile: about %d.", total, standing, four));
        return out;
    }
}
