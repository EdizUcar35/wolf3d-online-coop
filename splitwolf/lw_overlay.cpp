// lw_overlay.cpp - co-op overlay map in the top right corner of each view.
//
// Shows the part of the level the team has explored (SplitWolf's minimap
// reveal data: rooms appear when someone enters or opens a door, tiles get
// brighter once seen), the players as arrows and keys lying around, and
// under it every other player's health and ammo. Display only: it draws
// into the finished picture and does not touch the game.
//
// Tab switches it on and off, H shows the secret push walls in explored
// rooms (accessibility; local, not sent over the network).

#include "wl_def.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <algorithm>

bool lwOverlayMap = true;
bool lwOverlaySecrets = false;

namespace
{
    // palette indices nearest to the colours we want (found once)
    struct Pal
    {
        byte bg, frame, floorDim, floorSeen, wall, wallDim, door, doorEdge,
             doorLock1, doorLock2, doorLock3, elevator, pushwall, secret, me,
             mate, mateDead, key1, key2, key3, white, red, yellow, grey;
    };
    Pal pal;
    bool palReady = false;

    byte Nearest (int r, int g, int b)
    {
        int best = 0, bestd = 1 << 30;
        for (int i = 0; i < 256; i++)
        {
            const int dr = gamepal[i].r - r, dg = gamepal[i].g - g,
                db = gamepal[i].b - b;
            const int d = dr * dr * 3 + dg * dg * 4 + db * db * 2;
            if (d < bestd)
            {
                bestd = d;
                best = i;
            }
        }
        return (byte) best;
    }

    void InitPal (void)
    {
        pal.bg = Nearest (8, 8, 12);
        pal.frame = Nearest (120, 120, 120);
        pal.floorDim = Nearest (36, 36, 44);
        pal.floorSeen = Nearest (64, 64, 76);
        pal.wall = Nearest (150, 150, 160);
        pal.wallDim = Nearest (90, 90, 100);
        // normal doors: the colour of the game's own door texture, made
        // brighter so they stand out from the grey walls
        {
            const byte *tex = PM_GetTexture (PMSpriteStart - 8);    // DOORWALL
            long r = 0, g = 0, b = 0;
            for (int i = 0; i < 64 * 64; i++)
            {
                r += gamepal[tex[i]].r;
                g += gamepal[tex[i]].g;
                b += gamepal[tex[i]].b;
            }
            r /= 4096; g /= 4096; b /= 4096;
            long m = std::max (r, std::max (g, b));
            if (m < 1) m = 1;
            const long target = 235;            // brighten, keep the hue
            pal.door = Nearest ((int) (r * target / m), (int) (g * target / m),
                (int) (b * target / m));
            pal.doorEdge = Nearest ((int) (r * 120 / m), (int) (g * 120 / m),
                (int) (b * 120 / m));
        }
        // locked doors in the colour of their key
        pal.doorLock1 = Nearest (255, 215, 0);      // gold key: yellow
        pal.doorLock2 = Nearest (215, 230, 255);    // silver key: silver
        pal.doorLock3 = Nearest (255, 70, 70);
        pal.elevator = Nearest (30, 230, 40);       // level exit: green
        pal.pushwall = Nearest (120, 60, 140);
        pal.secret = Nearest (255, 40, 255);
        pal.me = Nearest (60, 255, 60);
        pal.mate = Nearest (255, 220, 40);
        pal.mateDead = Nearest (150, 30, 30);
        pal.key1 = Nearest (255, 210, 0);
        pal.key2 = Nearest (215, 230, 255);
        pal.key3 = Nearest (255, 80, 80);
        pal.white = Nearest (240, 240, 240);
        pal.red = Nearest (230, 40, 40);
        pal.yellow = Nearest (240, 200, 40);
        pal.grey = Nearest (140, 140, 140);
        palReady = true;
    }

    byte *buf;
    int pitch, clipX0, clipY0, clipX1, clipY1;

    inline void Put (int x, int y, byte c)
    {
        if (x >= clipX0 && x < clipX1 && y >= clipY0 && y < clipY1)
            buf[y * pitch + x] = c;
    }

    void OvRect (int x, int y, int w, int h, byte c)
    {
        for (int j = 0; j < h; j++)
            for (int i = 0; i < w; i++)
                Put (x + i, y + j, c);
    }

    // 3x5 font for the status line
    const char *glyph (char ch)
    {
        switch (ch)
        {
            case '0': return "111101101101111";
            case '1': return "010110010010111";
            case '2': return "111001111100111";
            case '3': return "111001111001111";
            case '4': return "101101111001001";
            case '5': return "111100111001111";
            case '6': return "111100111101111";
            case '7': return "111001010010010";
            case '8': return "111101111101111";
            case '9': return "111101111001111";
            case 'A': return "010101111101101";
            case 'B': return "110101110101110";
            case 'C': return "011100100100011";
            case 'D': return "110101101101110";
            case 'E': return "111100110100111";
            case 'F': return "111100110100100";
            case 'G': return "011100101101011";
            case 'H': return "101101111101101";
            case 'I': return "111010010010111";
            case 'J': return "001001001101010";
            case 'K': return "101101110101101";
            case 'L': return "100100100100111";
            case 'M': return "101111111101101";
            case 'N': return "110101101101101";
            case 'O': return "010101101101010";
            case 'P': return "111101111100100";
            case 'Q': return "010101101110011";
            case 'R': return "110101110101101";
            case 'S': return "011100010001110";
            case 'T': return "111010010010010";
            case 'U': return "101101101101111";
            case 'V': return "101101101101010";
            case 'W': return "101101111111101";
            case 'X': return "101101010101101";
            case 'Y': return "101101010010010";
            case 'Z': return "111001010100111";
            case '%': return "101001010100101";
            case '.': return "000000000000010";
            case ':': return "000010000010000";
            case '-': return "000000111000000";
            case '!': return "010010010000010";
            default:  return "000000000000000";
        }
    }

    int Text (int x, int y, const char *s, byte c, int scale)
    {
        for (; *s; s++)
        {
            const char *g = glyph (*s);
            for (int j = 0; j < 5; j++)
                for (int i = 0; i < 3; i++)
                    if (g[j * 3 + i] == '1')
                        OvRect (x + i * scale, y + j * scale, scale, scale, c);
            x += 4 * scale;
        }
        return x;
    }

    // small icons, 5x5: health cross and a bullet
    void Icon (int x, int y, int scale, bool health)
    {
        static const char *cross = "0010000100111110010000100";
        static const char *bullet = "0010001110011100111001110";
        const char *g = health ? cross : bullet;
        const byte c = health ? pal.red : pal.yellow;
        for (int j = 0; j < 5; j++)
            for (int i = 0; i < 5; i++)
                if (g[j * 5 + i] == '1')
                    OvRect (x + i * scale, y + j * scale, scale, scale, c);
    }

    void Arrow (int cx, int cy, int angle, int size, byte c)
    {
        // a filled dot with a line pointing where the player looks
        OvRect (cx - size / 2, cy - size / 2, size, size, c);
        const double a = angle * 3.14159265358979 / 180.0;
        const int len = size;               // short pointer
        for (int k = 0; k <= len; k++)
        {
            const int px = cx + (int) (cos (a) * k + (cos (a) >= 0 ? 0.5 : -0.5));
            const int py = cy - (int) (sin (a) * k + (sin (a) >= 0 ? 0.5 : -0.5));
            Put (px, py, c);
        }
    }

    byte DoorColour (int doornum)
    {
        switch (doorobjlist[doornum].lock)
        {
            case dr_lock1: return pal.doorLock1;
            case dr_lock2: return pal.doorLock2;
            case dr_lock3:
            case dr_lock4: return pal.doorLock3;
            case dr_elevator: return pal.elevator;
            default: return pal.door;
        }
    }

    // a push wall nobody has pushed yet
    bool IsSecret (int x, int y)
    {
        const int t = tilemap[x][y];
        return t != 0 && t != 64 && !(t & 0x80) &&
            *(mapsegs[1] + (y << mapshift) + x) == PUSHABLETILE;
    }
}

// Tab: overlay map on/off (once per frame, before the views are drawn)
void LW_OverlayKeys (void)
{
    static bool held = false, heldH = false;
    const bool down = Keyboard[sc_Tab] != 0;
    if (down && !held)
        lwOverlayMap = !lwOverlayMap;
    held = down;
    const bool downH = Keyboard[sc_H] != 0;
    if (downH && !heldH)
        lwOverlaySecrets = !lwOverlaySecrets;
    heldH = downH;
}

// Short messages for one player (e.g. "WAIT FOR P2 AT THE EXIT"): set by
// the game logic, shown for a few seconds in that player's view.
namespace
{
    char noticeText[LWMP_MAX_PLAYERS][48];
    uint32_t noticeUntil[LWMP_MAX_PLAYERS];
}

void LW_OverlayNotice (int player, const char *text)
{
    if (player < 0 || player >= LWMP_MAX_PLAYERS)
        return;
    snprintf (noticeText[player], sizeof (noticeText[player]), "%s", text);
    noticeUntil[player] = SDL_GetTicks () + 2500;
}

static void DrawNotice (void)
{
    const int me = LWMP_GetInstance ();
    if (me < 0 || me >= LWMP_MAX_PLAYERS || !noticeText[me][0] ||
        (int32_t) (SDL_GetTicks () - noticeUntil[me]) > 0)
        return;
    if (!palReady)
        InitPal ();
    const int vx0 = vx (viewscreenx_mp), vy0 = vy (viewscreeny_mp);
    const int vwid = vw (viewwidth_mp), vhei = vh (viewheight_mp);
    const int scale = std::max (2, vhei / 90);
    const int len = (int) strlen (noticeText[me]);
    const int w = len * 4 * scale - scale, h = 5 * scale;
    const int x = vx0 + (vwid - w) / 2, y = vy0 + vhei / 4;

    VL_LockSurface (screenBuffer);
    buf = (byte *) screenBuffer->pixels;
    pitch = screenBuffer->pitch;
    clipX0 = vx0; clipY0 = vy0;
    clipX1 = vx0 + vwid; clipY1 = vy0 + vhei;
    OvRect (x - 3 * scale, y - 3 * scale, w + 6 * scale, h + 6 * scale, pal.frame);
    OvRect (x - 2 * scale, y - 2 * scale, w + 4 * scale, h + 4 * scale, pal.bg);
    Text (x, y, noticeText[me], pal.yellow, scale);
    VL_UnlockSurface (screenBuffer);
}

static void DrawMap (void);

// Called once per player view after the 3D view and status bar are drawn.
void LW_DrawOverlayMap (void)
{
    DrawMap ();
    DrawNotice ();
}

static void DrawMap (void)
{
    if (!lwOverlayMap || LWMP_NUM_PLAYERS < 2 || !player_mp)
        return;
    if (!palReady)
        InitPal ();

    // the 3D view of this player, in screen pixels
    const int vx0 = vx (viewscreenx_mp), vy0 = vy (viewscreeny_mp);
    const int vwid = vw (viewwidth_mp), vhei = vh (viewheight_mp);
    if (vwid < 100 || vhei < 80)
        return;

#ifdef SW_TEST
    static const bool showAll = getenv ("SW_MAPALL") != NULL;  // tests
#else
    static const bool showAll = false;
#endif
    // explored area of the level
    int minX = 64, minY = 64, maxX = -1, maxY = -1;
    for (int y = 0; y < MAPSIZE; y++)
        for (int x = 0; x < MAPSIZE; x++)
            if (showAll || (LWEX_GetMinimapRevealTile (vec2i (x, 63 - y)) & minimap_rflg_area))
            {
                if (x < minX) minX = x;
                if (x > maxX) maxX = x;
                if (y < minY) minY = y;
                if (y > maxY) maxY = y;
            }
    int c;
    for (LWMP_REPEAT(c))                // always include every player
    {
        const int px = player_mp->tilex, py = player_mp->tiley;
        if (px < minX) minX = px;
        if (px > maxX) maxX = px;
        if (py < minY) minY = py;
        if (py > maxY) maxY = py;
    }
    // at least 20x20 tiles around that, so a small start room is not huge
    while (maxX - minX + 1 < 20) { if (minX > 0) minX--; if (maxX < 63) maxX++; }
    while (maxY - minY + 1 < 20) { if (minY > 0) minY--; if (maxY < 63) maxY++; }
    minX = std::max (0, minX - 1); minY = std::max (0, minY - 1);
    maxX = std::min (63, maxX + 1); maxY = std::min (63, maxY + 1);
    const int tw = maxX - minX + 1, th = maxY - minY + 1;

    // box: up to 40 % of the view height, square cells
    const int boxMax = vhei * 9 / 20;
    int cell = boxMax / std::max (tw, th);
    if (cell < 2) cell = 2;
    if (cell > 8) cell = 8;
    const int mapW = tw * cell, mapH = th * cell;
    const int margin = std::max (2, vhei / 80);
    const int x0 = vx0 + vwid - mapW - margin * 2;
    const int y0 = vy0 + margin * 2;

    VL_LockSurface (screenBuffer);
    buf = (byte *) screenBuffer->pixels;
    pitch = screenBuffer->pitch;
    clipX0 = vx0; clipY0 = vy0;
    clipX1 = vx0 + vwid; clipY1 = vy0 + vhei;

    OvRect (x0 - margin, y0 - margin, mapW + 2 * margin, mapH + 2 * margin, pal.frame);
    OvRect (x0, y0, mapW, mapH, pal.bg);

    for (int y = minY; y <= maxY; y++)
    {
        for (int x = minX; x <= maxX; x++)
        {
            const byte reveal = showAll ? (minimap_rflg_area | minimap_rflg_vis) :
                LWEX_GetMinimapRevealTile (vec2i (x, 63 - y));
            if (!(reveal & minimap_rflg_area))
                continue;
            const bool seen = (reveal & minimap_rflg_vis) != 0;
            const int tile = tilemap[x][y];
            const int cx = x0 + (x - minX) * cell, cy = y0 + (y - minY) * cell;
            byte col;
            if (tile & 0x80)
            {
                // doors are drawn after the walls (below), a bit larger
                continue;
            }
            else if (tile == 64)
                col = pal.pushwall;
            else if (lwOverlaySecrets && IsSecret (x, y))
                col = pal.secret;
            else if (tile == ELEVATORTILE)
                col = pal.elevator;             // the exit switch
            else if (tile != 0 && tile < AREATILE)
                col = seen ? pal.wall : pal.wallDim;
            else
                col = seen ? pal.floorSeen : pal.floorDim;
            OvRect (cx, cy, cell, cell, col);
        }
    }

    // doors on top: bright, in the game's door colour (key colour for
    // locked doors, green for the exit), with a dark rim one pixel larger
    // than the tile so they stand out against the walls
    for (int y = minY; y <= maxY; y++)
    {
        for (int x = minX; x <= maxX; x++)
        {
            const int tile = tilemap[x][y];
            if (!(tile & 0x80))
                continue;
            if (!showAll && !(LWEX_GetMinimapRevealTile (vec2i (x, 63 - y)) &
                minimap_rflg_area))
                continue;
            const int cx = x0 + (x - minX) * cell, cy = y0 + (y - minY) * cell;
            OvRect (cx - 1, cy - 1, cell + 2, cell + 2, pal.doorEdge);
            OvRect (cx, cy, cell, cell, DoorColour (tile & 0x7f));
        }
    }

    // keys lying on the floor (only once seen)
    for (statobj_t *st = &statobjlist[0]; st != laststatobj; st++)
    {
        if (st->shapenum == -1 || st->tilex < minX || st->tilex > maxX ||
            st->tiley < minY || st->tiley > maxY)
            continue;
        if (!showAll && !(LWEX_GetMinimapRevealTile (vec2i (st->tilex, 63 - st->tiley)) &
            minimap_rflg_vis))
            continue;
        byte col;
        switch (st->itemnumber)
        {
            case bo_key1: col = pal.key1; break;
            case bo_key2: col = pal.key2; break;
            case bo_key3:
            case bo_key4: col = pal.key3; break;
            default: continue;
        }
        const int k = std::max (2, cell / 2);
        OvRect (x0 + (st->tilex - minX) * cell + (cell - k) / 2,
              y0 + (st->tiley - minY) * cell + (cell - k) / 2, k, k, col);
    }

    // players: others first, this view's player on top
    const int me = LWMP_GetInstance ();
    const int dot = std::max (3, cell);
    for (LWMP_REPEAT(c))
    {
        if (LWMP_GetInstance () == me)
            continue;
        const int px = x0 + (int) (((int64_t) player_mp->x - ((int64_t) minX << TILESHIFT)) * cell >> TILESHIFT);
        const int py = y0 + (int) (((int64_t) player_mp->y - ((int64_t) minY << TILESHIFT)) * cell >> TILESHIFT);
        Arrow (px, py, player_mp->angle, dot,
            gamestate.health_mp > 0 ? pal.mate : pal.mateDead);
    }
    {
        const int px = x0 + (int) (((int64_t) player_mp->x - ((int64_t) minX << TILESHIFT)) * cell >> TILESHIFT);
        const int py = y0 + (int) (((int64_t) player_mp->y - ((int64_t) minY << TILESHIFT)) * cell >> TILESHIFT);
        Arrow (px, py, player_mp->angle, dot, pal.me);
    }

    // the other players' health and ammo under the map
    const int scale = std::max (2, vhei / 110);
    int ty = y0 + mapH + margin * 2;
    for (LWMP_REPEAT(c))
    {
        const int i = LWMP_GetInstance ();
        if (i == me)
            continue;
        char s[16];
        int x = x0;
        snprintf (s, sizeof (s), "P%d", i + 1);
        OvRect (x - margin, ty - margin, mapW + 2 * margin, 5 * scale + 2 * margin, pal.bg);
        x = Text (x, ty, s, gamestate.health_mp > 0 ? pal.mate : pal.mateDead, scale);
        x += 2 * scale;
        Icon (x, ty, scale, true);
        x += 6 * scale;
        snprintf (s, sizeof (s), "%d", (int) gamestate.health_mp);
        x = Text (x, ty, s, pal.white, scale);
        x += 3 * scale;
        Icon (x, ty, scale, false);
        x += 6 * scale;
        snprintf (s, sizeof (s), "%d", (int) gamestate.ammo_mp);
        x = Text (x, ty, s, pal.white, scale);
        ty += 5 * scale + 2 * margin + 1;
    }
    LWMP_SetInstance (me);

    VL_UnlockSurface (screenBuffer);
}
