// view3d.cpp - see view3d.h

#include "view3d.h"

#include <math.h>
#include <algorithm>
#include <vector>

using namespace MapInfo;
using WolfData::Map;
using WolfGfx::Pic;

namespace View3D
{
    int CeilingColour (bool spear, int level)
    {
        // the engine's vgaCeiling (wl_draw.cpp)
        static const unsigned char wolf[60] = {
            0x1d,0x1d,0x1d,0x1d,0x1d,0x1d,0x1d,0x1d,0x1d,0xbf,
            0x4e,0x4e,0x4e,0x1d,0x8d,0x4e,0x1d,0x2d,0x1d,0x8d,
            0x1d,0x1d,0x1d,0x1d,0x1d,0x2d,0xdd,0x1d,0x1d,0x98,
            0x1d,0x9d,0x2d,0xdd,0xdd,0x9d,0x2d,0x4d,0x1d,0xdd,
            0x7d,0x1d,0x2d,0x2d,0xdd,0xd7,0x1d,0x1d,0x1d,0x2d,
            0x1d,0x1d,0x1d,0x1d,0xdd,0xdd,0x7d,0xdd,0xdd,0xdd };
        static const unsigned char sod[21] = {
            0x6f,0x4f,0x1d,0xde,0xdf,0x2e,0x7f,0x9e,0xae,0x7f,
            0x1d,0xde,0xdf,0xde,0xdf,0xde,0xe1,0xdc,0x2e,0x1d,0xdc };
        if (spear)
            return level >= 0 && level < 21 ? sod[level] : 0x1d;
        return level >= 0 && level < 60 ? wolf[level] : 0x1d;
    }

    static int T0 (const Map &m, int x, int y)
    {
        return x >= 0 && y >= 0 && x < m.width && y < m.height ? m.At (0, x, y) : 1;
    }

    void Move (Camera &cam, const Map &m, double forward, double side)
    {
        const double dx = cos (cam.angle), dy = -sin (cam.angle);
        const double mx = dx * forward - dy * side, my = dy * forward + dx * side;
        const double r = 0.22;
        auto free = [&] (double x, double y) {
            for (int k = 0; k < 4; k++)
            {
                const double cx = x + ((k & 1) ? r : -r), cy = y + ((k & 2) ? r : -r);
                const int t = T0 (m, (int) floor (cx), (int) floor (cy));
                if (!IsFloor (t) && !IsDoor (t))
                    return false;
            }
            return true;
        };
        if (free (cam.x + mx, cam.y))
            cam.x += mx;
        if (free (cam.x, cam.y + my))
            cam.y += my;
    }

    void Render (Pic &out, int w, int h, const Map &m, const WolfGfx::Data &gfx,
        const Game &g, const Camera &cam, int ceiling, int maxTier)
    {
        out.w = w;
        out.h = h;
        out.px.assign (w * h, 0);
        out.mask.assign (w * h, 1);
        for (int y = 0; y < h / 2; y++)
            std::fill (out.px.begin () + y * w, out.px.begin () + (y + 1) * w, (uint8_t) ceiling);
        for (int y = h / 2; y < h; y++)
            std::fill (out.px.begin () + y * w, out.px.begin () + (y + 1) * w, (uint8_t) 0x19);

        const double k = 0.66;                  // tan (half field of view)
        const double dirX = cos (cam.angle), dirY = -sin (cam.angle);
        const double plX = -dirY * k, plY = dirX * k;
        std::vector<double> zbuf (w, 1e9);
        const double proj = (w / 2) / k;        // on-screen height of a square at distance 1

        for (int c = 0; c < w; c++)
        {
            const double camX = 2.0 * c / w - 1;
            const double rx = dirX + plX * camX, ry = dirY + plY * camX;
            int mx = (int) floor (cam.x), my = (int) floor (cam.y);
            const double ddx = rx == 0 ? 1e30 : fabs (1 / rx), ddy = ry == 0 ? 1e30 : fabs (1 / ry);
            int sx, sy;
            double sdx, sdy;
            if (rx < 0) { sx = -1; sdx = (cam.x - mx) * ddx; } else { sx = 1; sdx = (mx + 1 - cam.x) * ddx; }
            if (ry < 0) { sy = -1; sdy = (cam.y - my) * ddy; } else { sy = 1; sdy = (my + 1 - cam.y) * ddy; }
            int side = 0, page = -1;
            double dist = 0, texX = 0;
            for (int steps = 0; steps < 256; steps++)
            {
                const int px = mx, py = my;
                if (sdx < sdy) { sdx += ddx; mx += sx; side = 0; }
                else { sdy += ddy; my += sy; side = 1; }
                const int t = T0 (m, mx, my);
                if (IsDoor (t))
                {
                    // the door stands in the middle of its square
                    const bool vert = DoorVertical (t);
                    double tt, along;
                    if (vert)
                    {
                        if (rx == 0)
                            continue;
                        tt = (mx + 0.5 - cam.x) / rx;
                        along = cam.y + tt * ry;
                        if ((int) floor (along) != my || tt <= 0)
                            continue;
                    }
                    else
                    {
                        if (ry == 0)
                            continue;
                        tt = (my + 0.5 - cam.y) / ry;
                        along = cam.x + tt * rx;
                        if ((int) floor (along) != mx || tt <= 0)
                            continue;
                    }
                    const int lock = DoorLock (t);
                    page = gfx.doorWall + (lock == 5 ? 4 : lock ? 6 : 0) + (vert ? 1 : 0);
                    dist = tt;
                    texX = along - floor (along);
                    break;
                }
                if (IsWall (t))
                {
                    dist = side == 0 ? sdx - ddx : sdy - ddy;
                    double wx = side == 0 ? cam.y + dist * ry : cam.x + dist * rx;
                    wx -= floor (wx);
                    if ((side == 0 && rx < 0) || (side == 1 && ry > 0))
                        wx = 1 - wx;
                    texX = wx;
                    // the face next to a door shows the door frame
                    if (IsDoor (T0 (m, px, py)))
                        page = gfx.doorWall + (side == 0 ? 3 : 2);
                    else
                        page = (t - 1) * 2 + (side == 1 ? 1 : 0);
                    break;
                }
            }
            if (page < 0 || dist <= 0.0001)
                continue;
            zbuf[c] = dist;
            const Pic *tex = gfx.Wall (page);
            const int lineH = (int) (proj / dist);
            const int y0 = h / 2 - lineH / 2;
            const int tx = std::min (63, std::max (0, (int) (texX * 64)));
            for (int y = std::max (0, y0); y < std::min (h, y0 + lineH); y++)
            {
                const int ty = std::min (63, (y - y0) * 64 / std::max (1, lineH));
                out.px[y * w + c] = tex ? tex->px[ty * 64 + tx] : 0x17;
            }
        }

        // sprites, far ones first
        struct S { double x, y, d; int sprite; };
        std::vector<S> list;
        for (int y = 0; y < m.height; y++)
            for (int x = 0; x < m.width; x++)
            {
                const int code = m.At (1, x, y);
                if (!code)
                    continue;
                const Obj o = Describe (g, code);
                if (o.sprite < 0 || (o.kind == K_ENEMY && o.tier > maxTier))
                    continue;
                const double ox = x + 0.5, oy = y + 0.5;
                list.push_back ({ ox, oy, (ox - cam.x) * (ox - cam.x) + (oy - cam.y) * (oy - cam.y), o.sprite });
            }
        std::sort (list.begin (), list.end (), [] (const S &a, const S &b) { return a.d > b.d; });
        const double det = plX * dirY - dirX * plY;
        for (const S &s : list)
        {
            const double relX = s.x - cam.x, relY = s.y - cam.y;
            const double u = (relX * dirY - dirX * relY) / det;
            const double v = (plX * relY - relX * plY) / det;
            if (v < 0.2)
                continue;
            const Pic *p = gfx.Sprite (s.sprite);
            if (!p)
                continue;
            const int size = (int) (proj / v);
            const int cx = (int) ((u / v + 1) * w / 2);
            const int x0 = cx - size / 2, y0 = h / 2 - size / 2;
            for (int x = std::max (0, x0); x < std::min (w, x0 + size); x++)
            {
                if (zbuf[x] < v)
                    continue;
                const int tx = (x - x0) * 64 / size;
                for (int y = std::max (0, y0); y < std::min (h, y0 + size); y++)
                {
                    const int ty = (y - y0) * 64 / size, i = ty * 64 + tx;
                    if (p->mask[i])
                        out.px[y * w + x] = p->px[i];
                }
            }
        }
    }
}
