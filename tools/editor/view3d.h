// view3d.h - the editor's 3D preview: a small ray caster with the game's
// own walls, doors and sprites, so a map can be walked through before it
// is played.

#pragma once

#include "mapinfo.h"
#include "wolfdata.h"
#include "wolfgfx.h"

namespace View3D
{
    struct Camera
    {
        double x = 32.5, y = 32.5;      // in squares; y grows to the south
        double angle = 0;               // radians, 0 east, pi/2 north
    };

    // draws into a w*h picture (palette indices)
    void Render (WolfGfx::Pic &out, int w, int h, const WolfData::Map &m,
        const WolfGfx::Data &gfx, const MapInfo::Game &g, const Camera &cam,
        int ceiling, int maxTier);

    // moves the camera, stopping at walls (doors can be walked through)
    void Move (Camera &cam, const WolfData::Map &m, double forward, double side);

    // the game's ceiling colour of a level (Wolfenstein 3D: episode*10+map)
    int CeilingColour (bool spear, int level);
}
