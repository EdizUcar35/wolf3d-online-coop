// wolfgfx.h - the game's look for the map editor: palette, wall textures
// and sprites from VSWAP, the fonts from VGAGRAPH, and an 8-bit canvas to
// draw on (palette indices, like the game's own screen).

#pragma once

#include <stdint.h>
#include <string>
#include <vector>

namespace WolfGfx
{
    // a 64x64 picture: palette indices, row-major, with a mask for sprites
    struct Pic
    {
        int w = 0, h = 0;
        std::vector<uint8_t> px, mask;      // mask: 1 = opaque
        bool Empty () const { return px.empty (); }
    };

    struct Font
    {
        int height = 0;
        std::vector<Pic> glyph;             // 256 (+ extra, see Glyph())
        int Width (const std::string &utf8) const;
        const Pic *Glyph (unsigned codepoint) const;
        std::vector<std::pair<unsigned, Pic> > extra;   // Turkish letters
    };

    struct Data
    {
        bool spear = false;
        uint8_t pal[256][3];
        std::vector<Pic> walls;             // VSWAP pages before the sprites
        std::vector<Pic> sprites;
        Font font[2];                       // small, big
        int doorWall = 0;                   // first door page (walls.size()-8)
        bool Load (const std::string &dir, const std::string &ext, std::string &err);
        // walls and sprites from another VSWAP (a mod's own)
        bool LoadPages (const std::string &vswap);
        const Pic *Wall (int page) const
        {
            return page >= 0 && page < (int) walls.size () && !walls[page].Empty () ? &walls[page] : nullptr;
        }
        const Pic *Sprite (int n) const
        {
            return n >= 0 && n < (int) sprites.size () && !sprites[n].Empty () ? &sprites[n] : nullptr;
        }
    };

    struct Canvas
    {
        int w = 0, h = 0;
        std::vector<uint8_t> px;
        int clipX0 = 0, clipY0 = 0, clipX1 = 0, clipY1 = 0;

        void Init (int width, int height);
        void Clip (int x, int y, int cw, int ch);
        void NoClip () { Clip (0, 0, w, h); }
        void Put (int x, int y, uint8_t c)
        {
            if (x >= clipX0 && y >= clipY0 && x < clipX1 && y < clipY1)
                px[y * w + x] = c;
        }
        void Fill (int x, int y, int fw, int fh, uint8_t c);
        void Frame (int x, int y, int fw, int fh, uint8_t c);
        void HLine (int x0, int x1, int y, uint8_t c);
        void VLine (int x, int y0, int y1, uint8_t c);
        void Line (int x0, int y0, int x1, int y1, uint8_t c);
        // a picture scaled into a box (nearest), sprites with their mask
        void Draw (const Pic &p, int x, int y, int dw, int dh);
        // UTF-8 text; returns the width
        int Text (const Font &f, int x, int y, uint8_t c, const std::string &s);
        int TextCenter (const Font &f, int cx, int y, uint8_t c, const std::string &s);
    };

    // UTF-8 -> code points
    std::vector<unsigned> Decode (const std::string &s);
}
