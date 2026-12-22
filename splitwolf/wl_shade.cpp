#include "version.h"

#if defined(USE_SHADING) || defined(USE_SHADING_LW)
#include "wl_def.h"
#include "wl_shade.h"

typedef struct {
    uint8_t destRed, destGreen, destBlue;   // values between 0 and 255
    uint8_t fogStrength;
} shadedef_t;

shadedef_t shadeDefs[] = {
    {   0,   0,   0, LSHADE_NOSHADING },
    {   0,   0,   0, LSHADE_NORMAL },
    {   0,   0,   0, LSHADE_FOG },
    {  40,  40,  40, LSHADE_NORMAL },
    {  60,  60,  60, LSHADE_FOG }
};

uint8_t shadetable[SHADE_COUNT][256];
int LSHADE_flag;


#if defined(USE_SHADING_LW) && defined(USE_SPLITBONUSFLASH)
uint8_t shadeTableDamageFlash[NUMREDSHIFTS][256];
uint8_t shadeTableBonusFlash[NUMWHITESHIFTS][256];
#endif

#ifdef USE_FEATUREFLAGS

// The lower 8-bit of the upper left tile of every map determine
// the used shading definition of shadeDefs.
static inline int GetShadeDefID()
{
    int shadeID = ffDataTopLeft & 0x00ff;
    assert(shadeID >= 0 && shadeID < lengthof(shadeDefs));
    return shadeID;
}

#else

static int GetShadeDefID()
{
    int shadeID;
    switch(gamestate.episode * 10 + mapon)
    {
        case  0: shadeID = 4; break;
        case  1:
        case  2:
        case  6: shadeID = 1; break;
        case  3: shadeID = 0; break;
        case  5: shadeID = 2; break;
        default: shadeID = 3; break;
    }
    assert(shadeID >= 0 && shadeID < lengthof(shadeDefs));
    return shadeID;
}

#endif


// Returns the palette index of the nearest matching color of the
// given RGB color in given palette
byte GetColor(byte red, byte green, byte blue, SDL_Color *palette)
{
    byte mincol = 0;
    double mindist = 200000.F, curdist, DRed, DGreen, DBlue;

    SDL_Color *palPtr = palette;

    for(int col = 0; col < 256; col++, palPtr++)
    {
        DRed   = (double)red   - palPtr->r;
        DGreen = (double)green - palPtr->g;
        DBlue  = (double)blue  - palPtr->b;
        curdist = DRed * DRed + DGreen * DGreen + DBlue * DBlue;
        if(curdist < mindist)
        {
            mindist = curdist;
            mincol = (byte) col;
        }
    }
    return mincol;
}

// Fade all colors in 32 steps down to the destination-RGB
// (use gray for fogging, black for standard shading)
void GenerateShadeTable(byte destRed, byte destGreen, byte destBlue,
                        SDL_Color *palette, int fog, 
                        uint8_t shadeTableOut[SHADE_COUNT][256])
{
    double curRed, curGreen, curBlue, redStep, greenStep, blueStep;
    SDL_Color *palPtr = palette;

    // Set the fog-flag
    LSHADE_flag=fog;

    // Color loop
    for(int i = 0; i < 256; i++, palPtr++)
    {
        // Get original palette color
        curRed   = palPtr->r;
        curGreen = palPtr->g;
        curBlue  = palPtr->b;

        // Calculate increment per step
        redStep   = ((double) destRed   - curRed)   / (SHADE_COUNT + 8);
        greenStep = ((double) destGreen - curGreen) / (SHADE_COUNT + 8);
        blueStep  = ((double) destBlue  - curBlue)  / (SHADE_COUNT + 8);

        // Calc color for each shade of the current color
        for (int shade = 0; shade < SHADE_COUNT; shade++)
        {
            shadeTableOut[shade][i] = GetColor((byte) curRed, (byte) curGreen, (byte) curBlue, palette);

            // Inc to next shade
            curRed   += redStep;
            curGreen += greenStep;
            curBlue  += blueStep;
        }
    }
}

void NoShading()
{
    for(int shade = 0; shade < SHADE_COUNT; shade++)
        for(int i = 0; i < 256; i++)
            shadetable[shade][i] = i;
}

#ifdef USE_SHADING_LW
void InitColorShift(int r, int g, int b, int shift, int steps,
    SDL_Color *pal)
{
    SDL_Color *workptr, *baseptr;
    int i, j, delta;

    workptr = pal;
    baseptr = gamepal;

    for (i = 0; i <= 255; i++)
    {
        delta = r - baseptr->r;
        workptr->r = baseptr->r + delta * shift / steps;
        delta = g - baseptr->g;
        workptr->g = baseptr->g + delta * shift / steps;
        delta = b - baseptr->b;
        workptr->b = baseptr->b + delta * shift / steps;
        baseptr++;
        workptr++;
    }
}

void GenerateColorShift(SDL_Color *palette, SDL_Color *palette2, uint8_t *outcols)
{
    SDL_Color *palPtr = palette2;
    for(int i = 0; i < 256; i++, palPtr++)
        outcols[i] = GetColor(palPtr->r, palPtr->g, palPtr->b, palette);
}

void GenerateColorShiftTable(byte destRed, byte destGreen, byte destBlue,
                        SDL_Color *palette, int shifts, int steps, uint8_t shadeTableOut[][256])
{
    for (int shift = 0; shift < shifts; shift++)
    {
        SDL_Color newpal[256];
        InitColorShift(destRed, destGreen, destBlue, shift, steps, newpal);
        GenerateColorShift(palette, newpal, shadeTableOut[shift]);
    }
}
#endif

void InitLevelShadeTable()
{
#ifdef USE_SHADING_LW
    GenerateShadeTable(0, 0, 0, gamepal, 0, shadetable);
#ifdef USE_SPLITBONUSFLASH
    GenerateColorShiftTable(255, 0, 0, gamepal, NUMREDSHIFTS, REDSTEPS, shadeTableDamageFlash);
    GenerateColorShiftTable(255, 248, 0, gamepal, NUMWHITESHIFTS, WHITESTEPS, shadeTableBonusFlash);
#endif
#else
    shadedef_t *shadeDef = &shadeDefs[GetShadeDefID()];
    if(shadeDef->fogStrength == LSHADE_NOSHADING)
        NoShading();
    else
        GenerateShadeTable(shadeDef->destRed, shadeDef->destGreen, shadeDef->destBlue, gamepal, shadeDef->fogStrength, shadetable);
#endif
}

int GetShade(int scale)
{
    int shade = (scale >> 1) / (((viewwidth_mp * 3) >> 8) + 1 + LSHADE_flag);  // TODO: reconsider this...
    if(shade > 32) shade = 32;
    else if(shade < 1) shade = 1;
    shade = 32 - shade;

    return shade;
}

#endif
