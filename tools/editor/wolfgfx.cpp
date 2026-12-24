// wolfgfx.cpp - see wolfgfx.h

#include "wolfgfx.h"
#include "wolfdata.h"

#include <string.h>
#include <algorithm>

using namespace WolfData;

namespace WolfGfx
{
    static const uint8_t wolfPal[256][3] =
    {
#define RGB(r, g, b) { (uint8_t) ((r) * 255 / 63), (uint8_t) ((g) * 255 / 63), (uint8_t) ((b) * 255 / 63) }
#include "../../splitwolf/wolfpal.inc"
    };
    static const uint8_t sodPal[256][3] =
    {
#include "../../splitwolf/sodpal.inc"
#undef RGB
    };

    static uint16_t W16 (const uint8_t *p) { return (uint16_t) (p[0] | (p[1] << 8)); }

    //----------------------------------------------------------------------
    // VSWAP

    static Pic WallPic (const std::vector<uint8_t> &page)
    {
        Pic p;
        if (page.size () < 4096)
            return p;
        p.w = p.h = 64;
        p.px.resize (4096);
        p.mask.assign (4096, 1);
        for (int x = 0; x < 64; x++)                // stored column by column
            for (int y = 0; y < 64; y++)
                p.px[y * 64 + x] = page[x * 64 + y];
        return p;
    }

    static Pic SpritePic (const std::vector<uint8_t> &s)
    {
        Pic p;
        if (s.size () < 4)
            return p;
        const int left = W16 (&s[0]), right = W16 (&s[2]);
        if (left > right || right > 63)
            return p;
        p.w = p.h = 64;
        p.px.assign (4096, 0);
        p.mask.assign (4096, 0);
        for (int x = left; x <= right; x++)
        {
            const size_t ofs = 4 + 2 * (x - left);
            if (ofs + 2 > s.size ())
                return Pic ();
            size_t cmd = W16 (&s[ofs]);
            while (cmd + 6 <= s.size () && W16 (&s[cmd]))
            {
                const int end = W16 (&s[cmd]) / 2, start = W16 (&s[cmd + 4]) / 2;
                const int16_t src = (int16_t) W16 (&s[cmd + 2]);
                for (int y = start; y < end && y < 64; y++)
                {
                    const int i = src + y;
                    if (i >= 0 && i < (int) s.size ())
                    {
                        p.px[y * 64 + x] = s[i];
                        p.mask[y * 64 + x] = 1;
                    }
                }
                cmd += 6;
            }
        }
        return p;
    }

    //----------------------------------------------------------------------
    // VGAGRAPH (Huffman) fonts

    static bool Huff (const std::vector<uint8_t> &dict, const uint8_t *src, size_t srcLen,
        std::vector<uint8_t> &out, size_t outLen)
    {
        if (dict.size () < 1020)
            return false;
        auto node = [&] (int n, int bit) { return W16 (&dict[n * 4 + bit * 2]); };
        out.clear ();
        int cur = 254;
        size_t i = 0;
        while (out.size () < outLen && i < srcLen)
        {
            uint8_t val = src[i++];
            for (int b = 0; b < 8 && out.size () < outLen; b++)
            {
                const uint16_t next = node (cur, (val >> b) & 1);
                if (next < 256)
                {
                    out.push_back ((uint8_t) next);
                    cur = 254;
                }
                else
                {
                    cur = next - 256;
                    if (cur > 254)
                        return false;
                }
            }
        }
        return out.size () == outLen;
    }

    static bool LoadChunk (const std::vector<uint8_t> &head, const std::vector<uint8_t> &graph,
        const std::vector<uint8_t> &dict, int chunk, std::vector<uint8_t> &out)
    {
        auto pos = [&] (int c) -> int32_t
        {
            if ((size_t) (c * 3 + 3) > head.size ())
                return -1;
            int32_t v = head[c * 3] | (head[c * 3 + 1] << 8) | (head[c * 3 + 2] << 16);
            return v == 0xffffff ? -1 : v;
        };
        const int32_t a = pos (chunk);
        if (a < 0 || (size_t) a + 4 > graph.size ())
            return false;
        int32_t b = -1;
        for (int c = chunk + 1; b < 0 && (size_t) (c * 3 + 3) <= head.size (); c++)
            b = pos (c);
        if (b < 0)
            b = (int32_t) graph.size ();
        const uint32_t len = graph[a] | (graph[a + 1] << 8) | (graph[a + 2] << 16) | ((uint32_t) graph[a + 3] << 24);
        if (len > (1u << 20) || b < a + 4)
            return false;
        return Huff (dict, &graph[a + 4], b - a - 4, out, len);
    }

    static bool MakeFont (const std::vector<uint8_t> &d, Font &f)
    {
        if (d.size () < 2 + 512 + 256)
            return false;
        f.height = (int16_t) W16 (&d[0]);
        if (f.height <= 0 || f.height > 40)
            return false;
        f.glyph.assign (256, Pic ());
        for (int c = 0; c < 256; c++)
        {
            const int loc = W16 (&d[2 + 2 * c]);
            const int w = d[2 + 512 + c];
            Pic &g = f.glyph[c];
            g.w = w;
            g.h = f.height;
            g.px.assign (w * f.height, 0);
            g.mask.assign (w * f.height, 0);
            for (int y = 0; y < f.height; y++)
                for (int x = 0; x < w; x++)
                {
                    const size_t i = loc + y * w + x;
                    if (i < d.size () && d[i])
                    {
                        g.px[y * w + x] = 1;
                        g.mask[y * w + x] = 1;
                    }
                }
        }
        return true;
    }

    // Turkish (and a few other) letters made from the font's own letters
    // with marks drawn on: the game's font has only ASCII
    static void AddLetters (Font &f)
    {
        auto top = [&] (const Pic &g) {
            for (int y = 0; y < g.h; y++)
                for (int x = 0; x < g.w; x++)
                    if (g.mask[y * g.w + x])
                        return y;
            return g.h;
        };
        auto bottom = [&] (const Pic &g) {
            for (int y = g.h - 1; y >= 0; y--)
                for (int x = 0; x < g.w; x++)
                    if (g.mask[y * g.w + x])
                        return y;
            return -1;
        };
        auto dot = [] (Pic &g, int x, int y) {
            if (x >= 0 && y >= 0 && x < g.w && y < g.h)
                g.px[y * g.w + x] = g.mask[y * g.w + x] = 1;
        };
        auto clearRow = [] (Pic &g, int y) {
            for (int x = 0; x < g.w; x++)
                if (y >= 0 && y < g.h)
                    g.px[y * g.w + x] = g.mask[y * g.w + x] = 0;
        };
        // capitals reach the top: drop rows from the middle of the letter
        // (shifting its upper half down) until there is room for a mark
        auto makeRoom = [&] (Pic &g, int need) {
            for (int guard = 0; guard < 4 && top (g) < need; guard++)
            {
                const int t = top (g), b = bottom (g), mid = (t + b) / 2;
                for (int y = mid; y > 0; y--)
                    for (int x = 0; x < g.w; x++)
                    {
                        g.px[y * g.w + x] = g.px[(y - 1) * g.w + x];
                        g.mask[y * g.w + x] = g.mask[(y - 1) * g.w + x];
                    }
                clearRow (g, 0);
            }
        };
        struct L { unsigned cp; char base; int mark; };   // 0 dots, 1 cedilla, 2 breve, 3 dot, 4 no dot
        const L list[] = {
            { 0x00fc, 'u', 0 }, { 0x00dc, 'U', 0 }, { 0x00f6, 'o', 0 }, { 0x00d6, 'O', 0 },
            { 0x00e4, 'a', 0 }, { 0x00c4, 'A', 0 },
            { 0x00e7, 'c', 1 }, { 0x00c7, 'C', 1 }, { 0x015f, 's', 1 }, { 0x015e, 'S', 1 },
            { 0x011f, 'g', 2 }, { 0x011e, 'G', 2 }, { 0x0130, 'I', 3 }, { 0x0131, 'i', 4 } };
        for (const L &l : list)
        {
            Pic g = f.glyph[(unsigned char) l.base];
            if (g.w <= 0)
                continue;
            const int t = top (g), b = bottom (g), mid = g.w / 2 - (g.w > 3 ? 1 : 0);
            switch (l.mark)
            {
                case 0:                                     // two dots above
                {
                    makeRoom (g, 2);
                    int l = g.w, r = -1;
                    for (int y = 0; y < g.h; y++)
                        for (int x = 0; x < g.w; x++)
                            if (g.mask[y * g.w + x])
                            {
                                l = std::min (l, x);
                                r = std::max (r, x);
                            }
                    if (r - l >= 4)
                    {
                        l++;
                        r--;
                    }
                    const int y = top (g) - 2;
                    dot (g, l, y);
                    dot (g, r, y);
                    break;
                }
                case 1:                                     // cedilla below
                    if (b + 1 < g.h)
                        dot (g, mid, b + 1);
                    else
                    {
                        clearRow (g, b);
                        dot (g, mid, b);
                    }
                    break;
                case 2:                                     // breve above
                {
                    makeRoom (g, 2);
                    const int y = top (g) - 2;
                    dot (g, mid - 1, y);
                    dot (g, mid + 2, y);
                    for (int x = mid; x <= mid + 1; x++)
                        dot (g, x, y + 1 < top (g) ? y + 1 : y);
                    break;
                }
                case 3:                                     // dot above
                    makeRoom (g, 2);
                    dot (g, mid, top (g) - 2);
                    break;
                case 4:                                     // dotless i
                {
                    // the i's dot is the top run of rows above a gap
                    int y = t;
                    while (y < g.h)
                    {
                        bool any = false;
                        for (int x = 0; x < g.w; x++)
                            any |= g.mask[y * g.w + x] != 0;
                        if (!any)
                            break;
                        clearRow (g, y);
                        y++;
                    }
                    break;
                }
            }
            f.extra.push_back ({ l.cp, g });
        }
    }

    const Pic *Font::Glyph (unsigned cp) const
    {
        if (cp < 128 && cp < glyph.size ())
            return &glyph[cp];
        for (const auto &e : extra)
            if (e.first == cp)
                return &e.second;
        return glyph.size () > '?' ? &glyph['?'] : nullptr;
    }

    std::vector<unsigned> Decode (const std::string &s)
    {
        std::vector<unsigned> out;
        for (size_t i = 0; i < s.size ();)
        {
            unsigned c = (uint8_t) s[i];
            int n = c < 0x80 ? 1 : c < 0xe0 ? 2 : c < 0xf0 ? 3 : 4;
            if (n > 1)
            {
                c &= 0xff >> (n + 1);
                for (int k = 1; k < n && i + k < s.size (); k++)
                    c = (c << 6) | ((uint8_t) s[i + k] & 63);
            }
            out.push_back (c);
            i += n;
        }
        return out;
    }

    int Font::Width (const std::string &s) const
    {
        int w = 0;
        for (unsigned c : Decode (s))
            if (const Pic *g = Glyph (c))
                w += g->w;
        return w;
    }

    //----------------------------------------------------------------------

    bool Data::LoadPages (const std::string &path)
    {
        std::vector<uint8_t> file;
        Vswap v;
        if (!ReadFile (path, file) || !LoadVswap (file, v) || v.spriteStart < 8)
            return false;
        walls.clear ();
        sprites.clear ();
        for (int i = 0; i < v.spriteStart; i++)
            walls.push_back (WallPic (v.pages[i]));
        for (int i = v.spriteStart; i < v.soundStart; i++)
            sprites.push_back (SpritePic (v.pages[i]));
        doorWall = v.spriteStart - 8;
        return true;
    }

    bool Data::Load (const std::string &dir, const std::string &ext, std::string &err)
    {
        DataSet set;
        if (!FindDataSetExt (dir, ext, set) || !set.Has (7))
        {
            err = "VSWAP." + ext + " missing in " + dir;
            return false;
        }
        spear = Upper (ext) == "SOD" || Upper (ext) == "SD2" || Upper (ext) == "SD3";
        memcpy (pal, spear ? sodPal : wolfPal, sizeof (pal));

        if (!LoadPages (set.path[7]))
        {
            err = "cannot read " + set.path[7];
            return false;
        }

        // fonts: chunks 1 and 2 (STARTFONT) in both games
        std::vector<uint8_t> head, graph, dict, chunk;
        if (set.Has (6) && set.Has (5) && set.Has (4) && ReadFile (set.path[6], head) &&
            ReadFile (set.path[5], graph) && ReadFile (set.path[4], dict))
        {
            for (int k = 0; k < 2; k++)
                if (LoadChunk (head, graph, dict, 1 + k, chunk) && MakeFont (chunk, font[k]))
                    AddLetters (font[k]);
        }
        if (font[0].glyph.empty () || font[1].glyph.empty ())
        {
            err = "cannot read the fonts (VGAGRAPH)";
            return false;
        }
        return true;
    }

    //----------------------------------------------------------------------
    // canvas

    void Canvas::Init (int width, int height)
    {
        w = width;
        h = height;
        px.assign (w * h, 0);
        NoClip ();
    }

    void Canvas::Clip (int x, int y, int cw, int ch)
    {
        clipX0 = std::max (0, x);
        clipY0 = std::max (0, y);
        clipX1 = std::min (w, x + cw);
        clipY1 = std::min (h, y + ch);
    }

    void Canvas::Fill (int x, int y, int fw, int fh, uint8_t c)
    {
        const int x0 = std::max (x, clipX0), y0 = std::max (y, clipY0);
        const int x1 = std::min (x + fw, clipX1), y1 = std::min (y + fh, clipY1);
        for (int yy = y0; yy < y1; yy++)
            memset (&px[yy * w + x0], c, std::max (0, x1 - x0));
    }

    void Canvas::Frame (int x, int y, int fw, int fh, uint8_t c)
    {
        HLine (x, x + fw - 1, y, c);
        HLine (x, x + fw - 1, y + fh - 1, c);
        VLine (x, y, y + fh - 1, c);
        VLine (x + fw - 1, y, y + fh - 1, c);
    }

    void Canvas::HLine (int x0, int x1, int y, uint8_t c)
    {
        for (int x = x0; x <= x1; x++)
            Put (x, y, c);
    }

    void Canvas::VLine (int x, int y0, int y1, uint8_t c)
    {
        for (int y = y0; y <= y1; y++)
            Put (x, y, c);
    }

    void Canvas::Line (int x0, int y0, int x1, int y1, uint8_t c)
    {
        const int dx = abs (x1 - x0), dy = -abs (y1 - y0);
        const int sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1;
        int e = dx + dy;
        for (;;)
        {
            Put (x0, y0, c);
            if (x0 == x1 && y0 == y1)
                break;
            const int e2 = 2 * e;
            if (e2 >= dy) { e += dy; x0 += sx; }
            if (e2 <= dx) { e += dx; y0 += sy; }
        }
    }

    void Canvas::Draw (const Pic &p, int x, int y, int dw, int dh)
    {
        if (p.Empty () || dw <= 0 || dh <= 0)
            return;
        const int x0 = std::max (x, clipX0), y0 = std::max (y, clipY0);
        const int x1 = std::min (x + dw, clipX1), y1 = std::min (y + dh, clipY1);
        for (int yy = y0; yy < y1; yy++)
        {
            const int sy = (yy - y) * p.h / dh;
            for (int xx = x0; xx < x1; xx++)
            {
                const int sx = (xx - x) * p.w / dw, i = sy * p.w + sx;
                if (p.mask[i])
                    px[yy * w + xx] = p.px[i];
            }
        }
    }

    int Canvas::Text (const Font &f, int x, int y, uint8_t c, const std::string &s)
    {
        const int start = x;
        for (unsigned cp : Decode (s))
        {
            const Pic *g = f.Glyph (cp);
            if (!g)
                continue;
            for (int yy = 0; yy < g->h; yy++)
                for (int xx = 0; xx < g->w; xx++)
                    if (g->mask[yy * g->w + xx])
                        Put (x + xx, y + yy, c);
            x += g->w;
        }
        return x - start;
    }

    int Canvas::TextCenter (const Font &f, int cx, int y, uint8_t c, const std::string &s)
    {
        return Text (f, cx - f.Width (s) / 2, y, c, s);
    }
}
