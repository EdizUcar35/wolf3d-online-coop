#ifndef WL_DEF_H
#define WL_DEF_H

// Defines which version shall be built and configures supported extra features
#include "version.h"

#include <assert.h>
#include <fcntl.h>
#include <map>
#include <math.h>
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#if defined(_arch_dreamcast)
#	include <string.h>
#	include "dc/dc_main.h"
#elif !defined(_WIN32)
#	include <stdint.h>
#	include <string.h>
#	include <stdarg.h>
#endif
#include <SDL.h>

#if !defined O_BINARY
#	define O_BINARY 0
#endif

#define DATADIR ""

#pragma pack(1)

#if defined(_arch_dreamcast)
#define YESBUTTONNAME "A"
#define NOBUTTONNAME  "B"
#elif defined(GP2X)
#define YESBUTTONNAME "Y"
#define NOBUTTONNAME  "B"
#else
#define YESBUTTONNAME "Y"
#define NOBUTTONNAME  "N"
#endif

#include "foreign.h"

#ifndef SPEAR
    #include "audiowl6.h"
    #ifdef UPLOAD
        #include "gfxv_apo.h"
    #else
        #ifdef GOODTIMES
            #include "gfxv_wl6.h"
        #else
            #include "gfxv_apo.h"
        #endif
    #endif
#else
    #include "audiosod.h"
    #include "gfxv_sod.h"
    #include "f_spear.h"
#endif

#include "wl_types.h"

typedef struct
{
    int x,y;
} Point;
typedef struct
{
    Point ul,lr;
} Rect;

void Quit(const char *errorStr, ...);

#include "id_pm.h"
#include "id_sd.h"
#include "id_in.h"
#include "id_vl.h"
#include "id_vh.h"
#include "id_us.h"
#include "id_ca.h"
#include "id_lwmp.h"
#include "id_lwex.h"

#include "wl_menu.h"
#pragma pack()
#include "lw_vec.h"
#pragma pack(1)
#include "wl_autoplay.h"

#define MAPSPOT(x,y,plane) (mapsegs[plane][((y)<<mapshift)+(x)])

#define SIGN(x)         ((x)>0?1:-1)
#define ABS(x)          ((int)(x)>0?(x):-(x))
#define LABS(x)         ((int32_t)(x)>0?(x):-(x))

#define abs(x) ABS(x)

/*
=============================================================================

                            GLOBAL CONSTANTS

=============================================================================
*/

#define MAXTICS 10
#define DEMOTICS        4

#define MAXACTORS       250         // max number of nazis, etc / map
#define MAXSTATS        1500         // max number of lamps, bonus, etc
#define MAXDOORS        64          // max number of sliding doors
#define MAXWALLTILES    64          // max number of wall tiles

//
// tile constants
//

#define ICONARROWS      90
#define PUSHABLETILE    98
#define EXITTILE        99          // at end of castle
#define AREATILE        107         // first of NUMAREAS floor tiles
#define NUMAREAS        37
#define ELEVATORTILE    21
#define AMBUSHTILE      106
#define ALTELEVATORTILE 107

#define NUMBERCHARS     9

#ifdef ENDOBJ
#define EXITLEVEL       105
#endif

//----------------

#define EXTRAPOINTS     40000

#define PLAYERSPEED     3000
#define RUNSPEED        6000

#define SCREENSEG       0xa000

#define SCREENBWIDE     80

#define HEIGHTRATIO     0.50            // also defined in id_mm.c

#define BORDERCOLOR     3
#define FLASHCOLOR      5
#define FLASHTICS       4

#ifndef SPEAR
    #define LRpack      8       // # of levels to store in endgame
#else
    #define LRpack      20
#endif

#define PLAYERSIZE      MINDIST         // player radius
#define MINACTORDIST    0x10000l        // minimum dist from player center
                                        // to any actor center
#define MINPLAYERDIST   0x9000l         // minimum dist from player center
                                        // to any player center
#define MINACTORDISTBAR 0xd800l         // minimum dist from player center
                                        // to barrel object

#define NUMLATCHPICS    100

#undef M_PI
#define PI              3.141592657
#define M_PI PI

#define GLOBAL1         (1l<<16)
#define TILEGLOBAL      GLOBAL1
#define PIXGLOBAL       (GLOBAL1/64)
#define TILESHIFT       16l
#define UNSIGNEDSHIFT   8

#define TILE2POS(a)     (((a) << TILESHIFT) + 0x8000)

#define ANGLES          360             // must be divisable by 4
#define ANGLEQUAD       (ANGLES/4)
#define ANGLEOCT        (ANGLES/8)
#define FINEANGLES      3600
#define ANG90           (FINEANGLES/4)
#define ANG180          (ANG90*2)
#define ANG270          (ANG90*3)
#define ANG360          (ANG90*4)
#define VANG90          (ANGLES/4)
#define VANG180         (VANG90*2)
#define VANG270         (VANG90*3)
#define VANG360         (VANG90*4)

#define MINDIST         (0x5800l)

#define mapshift        6
#define MAPSIZE         (1<<mapshift)
#define maparea         MAPSIZE*MAPSIZE

#define mapheight       MAPSIZE
#define mapwidth        MAPSIZE

#define TILE_IN_MAP(x, y) (((x) >= 0 && (x) < MAPSIZE) && ((y) >= 0 && (y) < MAPSIZE))

#ifdef USE_HIRES

#define TEXTURESHIFT    7
#define TEXTURESIZE     (1<<TEXTURESHIFT)
#define TEXTUREFROMFIXEDSHIFT 2
#define TEXTUREMASK     (TEXTURESIZE*(TEXTURESIZE-1))

#define SPRITESCALEFACTOR 1

#else

#define TEXTURESHIFT    6
#define TEXTURESIZE     (1<<TEXTURESHIFT)
#define TEXTUREFROMFIXEDSHIFT 4
#define TEXTUREMASK     (TEXTURESIZE*(TEXTURESIZE-1))

#define SPRITESCALEFACTOR 2

#endif

#define NORTH   0
#define EAST    1
#define SOUTH   2
#define WEST    3


#define STATUSLINES     40

#define SCREENSIZE      (SCREENBWIDE*208)
#define PAGE1START      0
#define PAGE2START      (SCREENSIZE)
#define PAGE3START      (SCREENSIZE*2u)
#define FREESTART       (SCREENSIZE*3u)


#define PIXRADIUS       512

#define STARTAMMO       8

#define TARGETPLAYER_INDEX(ob) (((ob)->targetplayer > 0) ? ((ob)->targetplayer - 1) : 0)

#ifndef MIN
#define MIN(x,y) ((x)<(y)?(x):(y))
#endif

#ifndef MAX
#define MAX(x,y) ((x)>(y)?(x):(y))
#endif

#define WOLFTICRATE_DEFAULT 7
#define TICS2MILLI(tics) ((tics) * 100 / WOLFTICRATE_DEFAULT)
#define TICS2SECFP(tics) (FP(TICS2MILLI(tics)) / 1000)
#define TICS2SEC(tics) ((double)TICS2MILLI(tics) / 1000.0)

#define MILLI2TICS(milli) ((milli) * WOLFTICRATE_DEFAULT / 100)
#define SECS2TICS(secs) MILLI2TICS(secs * 1000)

// object flag values

typedef enum
{
    FL_SHOOTABLE        = 0x00000001,
    FL_BONUS            = 0x00000002,
    FL_NEVERMARK        = 0x00000004,
    FL_VISABLE          = 0x00000008,
    FL_ATTACKMODE       = 0x00000010,
    FL_FIRSTATTACK      = 0x00000020,
    FL_AMBUSH           = 0x00000040,
    FL_NONMARK          = 0x00000080,
    FL_FULLBRIGHT       = 0x00000100,
#ifdef USE_DIR3DSPR
    // you can choose one of the following values in wl_act1.cpp
    // to make a static sprite a directional 3d sprite
    // (see example at the end of the statinfo array)
    FL_DIR_HORIZ_MID    = 0x00000200,
    FL_DIR_HORIZ_FW     = 0x00000400,
    FL_DIR_HORIZ_BW     = 0x00000600,
    FL_DIR_VERT_MID     = 0x00000a00,
    FL_DIR_VERT_FW      = 0x00000c00,
    FL_DIR_VERT_BW      = 0x00000e00,

    // these values are just used to improve readability of code
    FL_DIR_NONE         = 0x00000000,
    FL_DIR_POS_MID      = 0x00000200,
    FL_DIR_POS_FW       = 0x00000400,
    FL_DIR_POS_BW       = 0x00000600,
    FL_DIR_POS_MASK     = 0x00000600,
    FL_DIR_VERT_FLAG    = 0x00000800,
    FL_DIR_MASK         = 0x00000e00,
#endif
    FL_PAINHOLD         = 0x00001000,
    FL_NODRAW           = 0x00002000,
    FL_IMMUNE           = 0x00004000,
    // next free bit is   0x00008000
} objflag_t;


//
// sprite constants
//

enum
{
    SPR_DEMO,
#ifndef APOGEE_1_0
    SPR_DEATHCAM,
#endif
//
// static sprites
//
    SPR_STAT_0,SPR_STAT_1,SPR_STAT_2,SPR_STAT_3,
    SPR_STAT_4,SPR_STAT_5,SPR_STAT_6,SPR_STAT_7,

    SPR_STAT_8,SPR_STAT_9,SPR_STAT_10,SPR_STAT_11,
    SPR_STAT_12,SPR_STAT_13,SPR_STAT_14,SPR_STAT_15,

    SPR_STAT_16,SPR_STAT_17,SPR_STAT_18,SPR_STAT_19,
    SPR_STAT_20,SPR_STAT_21,SPR_STAT_22,SPR_STAT_23,

    SPR_STAT_24,SPR_STAT_25,SPR_STAT_26,SPR_STAT_27,
    SPR_STAT_28,SPR_STAT_29,SPR_STAT_30,SPR_STAT_31,

    SPR_STAT_32,SPR_STAT_33,SPR_STAT_34,SPR_STAT_35,
    SPR_STAT_36,SPR_STAT_37,SPR_STAT_38,SPR_STAT_39,

    SPR_STAT_40,SPR_STAT_41,SPR_STAT_42,SPR_STAT_43,
    SPR_STAT_44,SPR_STAT_45,SPR_STAT_46,SPR_STAT_47,

#ifdef SPEAR
    SPR_STAT_48,SPR_STAT_49,SPR_STAT_50,SPR_STAT_51,
#endif

//
// guard
//
    SPR_GRD_S_1,SPR_GRD_S_2,SPR_GRD_S_3,SPR_GRD_S_4,
    SPR_GRD_S_5,SPR_GRD_S_6,SPR_GRD_S_7,SPR_GRD_S_8,

    SPR_GRD_W1_1,SPR_GRD_W1_2,SPR_GRD_W1_3,SPR_GRD_W1_4,
    SPR_GRD_W1_5,SPR_GRD_W1_6,SPR_GRD_W1_7,SPR_GRD_W1_8,

    SPR_GRD_W2_1,SPR_GRD_W2_2,SPR_GRD_W2_3,SPR_GRD_W2_4,
    SPR_GRD_W2_5,SPR_GRD_W2_6,SPR_GRD_W2_7,SPR_GRD_W2_8,

    SPR_GRD_W3_1,SPR_GRD_W3_2,SPR_GRD_W3_3,SPR_GRD_W3_4,
    SPR_GRD_W3_5,SPR_GRD_W3_6,SPR_GRD_W3_7,SPR_GRD_W3_8,

    SPR_GRD_W4_1,SPR_GRD_W4_2,SPR_GRD_W4_3,SPR_GRD_W4_4,
    SPR_GRD_W4_5,SPR_GRD_W4_6,SPR_GRD_W4_7,SPR_GRD_W4_8,

    SPR_GRD_PAIN_1,SPR_GRD_DIE_1,SPR_GRD_DIE_2,SPR_GRD_DIE_3,
    SPR_GRD_PAIN_2,SPR_GRD_DEAD,

    SPR_GRD_SHOOT1,SPR_GRD_SHOOT2,SPR_GRD_SHOOT3,

//
// dogs
//
    SPR_DOG_W1_1,SPR_DOG_W1_2,SPR_DOG_W1_3,SPR_DOG_W1_4,
    SPR_DOG_W1_5,SPR_DOG_W1_6,SPR_DOG_W1_7,SPR_DOG_W1_8,

    SPR_DOG_W2_1,SPR_DOG_W2_2,SPR_DOG_W2_3,SPR_DOG_W2_4,
    SPR_DOG_W2_5,SPR_DOG_W2_6,SPR_DOG_W2_7,SPR_DOG_W2_8,

    SPR_DOG_W3_1,SPR_DOG_W3_2,SPR_DOG_W3_3,SPR_DOG_W3_4,
    SPR_DOG_W3_5,SPR_DOG_W3_6,SPR_DOG_W3_7,SPR_DOG_W3_8,

    SPR_DOG_W4_1,SPR_DOG_W4_2,SPR_DOG_W4_3,SPR_DOG_W4_4,
    SPR_DOG_W4_5,SPR_DOG_W4_6,SPR_DOG_W4_7,SPR_DOG_W4_8,

    SPR_DOG_DIE_1,SPR_DOG_DIE_2,SPR_DOG_DIE_3,SPR_DOG_DEAD,
    SPR_DOG_JUMP1,SPR_DOG_JUMP2,SPR_DOG_JUMP3,



//
// ss
//
    SPR_SS_S_1,SPR_SS_S_2,SPR_SS_S_3,SPR_SS_S_4,
    SPR_SS_S_5,SPR_SS_S_6,SPR_SS_S_7,SPR_SS_S_8,

    SPR_SS_W1_1,SPR_SS_W1_2,SPR_SS_W1_3,SPR_SS_W1_4,
    SPR_SS_W1_5,SPR_SS_W1_6,SPR_SS_W1_7,SPR_SS_W1_8,

    SPR_SS_W2_1,SPR_SS_W2_2,SPR_SS_W2_3,SPR_SS_W2_4,
    SPR_SS_W2_5,SPR_SS_W2_6,SPR_SS_W2_7,SPR_SS_W2_8,

    SPR_SS_W3_1,SPR_SS_W3_2,SPR_SS_W3_3,SPR_SS_W3_4,
    SPR_SS_W3_5,SPR_SS_W3_6,SPR_SS_W3_7,SPR_SS_W3_8,

    SPR_SS_W4_1,SPR_SS_W4_2,SPR_SS_W4_3,SPR_SS_W4_4,
    SPR_SS_W4_5,SPR_SS_W4_6,SPR_SS_W4_7,SPR_SS_W4_8,

    SPR_SS_PAIN_1,SPR_SS_DIE_1,SPR_SS_DIE_2,SPR_SS_DIE_3,
    SPR_SS_PAIN_2,SPR_SS_DEAD,

    SPR_SS_SHOOT1,SPR_SS_SHOOT2,SPR_SS_SHOOT3,

//
// mutant
//
    SPR_MUT_S_1,SPR_MUT_S_2,SPR_MUT_S_3,SPR_MUT_S_4,
    SPR_MUT_S_5,SPR_MUT_S_6,SPR_MUT_S_7,SPR_MUT_S_8,

    SPR_MUT_W1_1,SPR_MUT_W1_2,SPR_MUT_W1_3,SPR_MUT_W1_4,
    SPR_MUT_W1_5,SPR_MUT_W1_6,SPR_MUT_W1_7,SPR_MUT_W1_8,

    SPR_MUT_W2_1,SPR_MUT_W2_2,SPR_MUT_W2_3,SPR_MUT_W2_4,
    SPR_MUT_W2_5,SPR_MUT_W2_6,SPR_MUT_W2_7,SPR_MUT_W2_8,

    SPR_MUT_W3_1,SPR_MUT_W3_2,SPR_MUT_W3_3,SPR_MUT_W3_4,
    SPR_MUT_W3_5,SPR_MUT_W3_6,SPR_MUT_W3_7,SPR_MUT_W3_8,

    SPR_MUT_W4_1,SPR_MUT_W4_2,SPR_MUT_W4_3,SPR_MUT_W4_4,
    SPR_MUT_W4_5,SPR_MUT_W4_6,SPR_MUT_W4_7,SPR_MUT_W4_8,

    SPR_MUT_PAIN_1,SPR_MUT_DIE_1,SPR_MUT_DIE_2,SPR_MUT_DIE_3,
    SPR_MUT_PAIN_2,SPR_MUT_DIE_4,SPR_MUT_DEAD,

    SPR_MUT_SHOOT1,SPR_MUT_SHOOT2,SPR_MUT_SHOOT3,SPR_MUT_SHOOT4,

//
// officer
//
    SPR_OFC_S_1,SPR_OFC_S_2,SPR_OFC_S_3,SPR_OFC_S_4,
    SPR_OFC_S_5,SPR_OFC_S_6,SPR_OFC_S_7,SPR_OFC_S_8,

    SPR_OFC_W1_1,SPR_OFC_W1_2,SPR_OFC_W1_3,SPR_OFC_W1_4,
    SPR_OFC_W1_5,SPR_OFC_W1_6,SPR_OFC_W1_7,SPR_OFC_W1_8,

    SPR_OFC_W2_1,SPR_OFC_W2_2,SPR_OFC_W2_3,SPR_OFC_W2_4,
    SPR_OFC_W2_5,SPR_OFC_W2_6,SPR_OFC_W2_7,SPR_OFC_W2_8,

    SPR_OFC_W3_1,SPR_OFC_W3_2,SPR_OFC_W3_3,SPR_OFC_W3_4,
    SPR_OFC_W3_5,SPR_OFC_W3_6,SPR_OFC_W3_7,SPR_OFC_W3_8,

    SPR_OFC_W4_1,SPR_OFC_W4_2,SPR_OFC_W4_3,SPR_OFC_W4_4,
    SPR_OFC_W4_5,SPR_OFC_W4_6,SPR_OFC_W4_7,SPR_OFC_W4_8,

    SPR_OFC_PAIN_1,SPR_OFC_DIE_1,SPR_OFC_DIE_2,SPR_OFC_DIE_3,
    SPR_OFC_PAIN_2,SPR_OFC_DIE_4,SPR_OFC_DEAD,

    SPR_OFC_SHOOT1,SPR_OFC_SHOOT2,SPR_OFC_SHOOT3,

#ifndef SPEAR
//
// ghosts
//
    SPR_BLINKY_W1,SPR_BLINKY_W2,SPR_PINKY_W1,SPR_PINKY_W2,
    SPR_CLYDE_W1,SPR_CLYDE_W2,SPR_INKY_W1,SPR_INKY_W2,

//
// hans
//
    SPR_BOSS_W1,SPR_BOSS_W2,SPR_BOSS_W3,SPR_BOSS_W4,
    SPR_BOSS_SHOOT1,SPR_BOSS_SHOOT2,SPR_BOSS_SHOOT3,SPR_BOSS_DEAD,

    SPR_BOSS_DIE1,SPR_BOSS_DIE2,SPR_BOSS_DIE3,

//
// schabbs
//
    SPR_SCHABB_W1,SPR_SCHABB_W2,SPR_SCHABB_W3,SPR_SCHABB_W4,
    SPR_SCHABB_SHOOT1,SPR_SCHABB_SHOOT2,

    SPR_SCHABB_DIE1,SPR_SCHABB_DIE2,SPR_SCHABB_DIE3,SPR_SCHABB_DEAD,
    SPR_HYPO1,SPR_HYPO2,SPR_HYPO3,SPR_HYPO4,

//
// fake
//
    SPR_FAKE_W1,SPR_FAKE_W2,SPR_FAKE_W3,SPR_FAKE_W4,
    SPR_FAKE_SHOOT,SPR_FIRE1,SPR_FIRE2,

    SPR_FAKE_DIE1,SPR_FAKE_DIE2,SPR_FAKE_DIE3,SPR_FAKE_DIE4,
    SPR_FAKE_DIE5,SPR_FAKE_DEAD,

//
// hitler
//
    SPR_MECHA_W1,SPR_MECHA_W2,SPR_MECHA_W3,SPR_MECHA_W4,
    SPR_MECHA_SHOOT1,SPR_MECHA_SHOOT2,SPR_MECHA_SHOOT3,SPR_MECHA_DEAD,

    SPR_MECHA_DIE1,SPR_MECHA_DIE2,SPR_MECHA_DIE3,

    SPR_HITLER_W1,SPR_HITLER_W2,SPR_HITLER_W3,SPR_HITLER_W4,
    SPR_HITLER_SHOOT1,SPR_HITLER_SHOOT2,SPR_HITLER_SHOOT3,SPR_HITLER_DEAD,

    SPR_HITLER_DIE1,SPR_HITLER_DIE2,SPR_HITLER_DIE3,SPR_HITLER_DIE4,
    SPR_HITLER_DIE5,SPR_HITLER_DIE6,SPR_HITLER_DIE7,

//
// giftmacher
//
    SPR_GIFT_W1,SPR_GIFT_W2,SPR_GIFT_W3,SPR_GIFT_W4,
    SPR_GIFT_SHOOT1,SPR_GIFT_SHOOT2,

    SPR_GIFT_DIE1,SPR_GIFT_DIE2,SPR_GIFT_DIE3,SPR_GIFT_DEAD,
#endif
//
// Rocket, smoke and small explosion
//
    SPR_ROCKET_1,SPR_ROCKET_2,SPR_ROCKET_3,SPR_ROCKET_4,
    SPR_ROCKET_5,SPR_ROCKET_6,SPR_ROCKET_7,SPR_ROCKET_8,

    SPR_SMOKE_1,SPR_SMOKE_2,SPR_SMOKE_3,SPR_SMOKE_4,
    SPR_BOOM_1,SPR_BOOM_2,SPR_BOOM_3,

//
// Angel of Death's DeathSparks(tm)
//
#ifdef SPEAR
    SPR_HROCKET_1,SPR_HROCKET_2,SPR_HROCKET_3,SPR_HROCKET_4,
    SPR_HROCKET_5,SPR_HROCKET_6,SPR_HROCKET_7,SPR_HROCKET_8,

    SPR_HSMOKE_1,SPR_HSMOKE_2,SPR_HSMOKE_3,SPR_HSMOKE_4,
    SPR_HBOOM_1,SPR_HBOOM_2,SPR_HBOOM_3,

    SPR_SPARK1,SPR_SPARK2,SPR_SPARK3,SPR_SPARK4,
#endif

#ifndef SPEAR
//
// gretel
//
    SPR_GRETEL_W1,SPR_GRETEL_W2,SPR_GRETEL_W3,SPR_GRETEL_W4,
    SPR_GRETEL_SHOOT1,SPR_GRETEL_SHOOT2,SPR_GRETEL_SHOOT3,SPR_GRETEL_DEAD,

    SPR_GRETEL_DIE1,SPR_GRETEL_DIE2,SPR_GRETEL_DIE3,

//
// fat face
//
    SPR_FAT_W1,SPR_FAT_W2,SPR_FAT_W3,SPR_FAT_W4,
    SPR_FAT_SHOOT1,SPR_FAT_SHOOT2,SPR_FAT_SHOOT3,SPR_FAT_SHOOT4,

    SPR_FAT_DIE1,SPR_FAT_DIE2,SPR_FAT_DIE3,SPR_FAT_DEAD,

//
// bj
//
#ifdef APOGEE_1_0
    SPR_BJ_W1=360,
#elif defined(APOGEE_1_1) && defined(UPLOAD)
    SPR_BJ_W1=406,
#else
    SPR_BJ_W1,
#endif
    SPR_BJ_W2,SPR_BJ_W3,SPR_BJ_W4,
    SPR_BJ_JUMP1,SPR_BJ_JUMP2,SPR_BJ_JUMP3,SPR_BJ_JUMP4,
#else
//
// THESE ARE FOR 'SPEAR OF DESTINY'
//

//
// Trans Grosse
//
    SPR_TRANS_W1,SPR_TRANS_W2,SPR_TRANS_W3,SPR_TRANS_W4,
    SPR_TRANS_SHOOT1,SPR_TRANS_SHOOT2,SPR_TRANS_SHOOT3,SPR_TRANS_DEAD,

    SPR_TRANS_DIE1,SPR_TRANS_DIE2,SPR_TRANS_DIE3,

//
// Wilhelm
//
    SPR_WILL_W1,SPR_WILL_W2,SPR_WILL_W3,SPR_WILL_W4,
    SPR_WILL_SHOOT1,SPR_WILL_SHOOT2,SPR_WILL_SHOOT3,SPR_WILL_SHOOT4,

    SPR_WILL_DIE1,SPR_WILL_DIE2,SPR_WILL_DIE3,SPR_WILL_DEAD,

//
// UberMutant
//
    SPR_UBER_W1,SPR_UBER_W2,SPR_UBER_W3,SPR_UBER_W4,
    SPR_UBER_SHOOT1,SPR_UBER_SHOOT2,SPR_UBER_SHOOT3,SPR_UBER_SHOOT4,

    SPR_UBER_DIE1,SPR_UBER_DIE2,SPR_UBER_DIE3,SPR_UBER_DIE4,
    SPR_UBER_DEAD,

//
// Death Knight
//
    SPR_DEATH_W1,SPR_DEATH_W2,SPR_DEATH_W3,SPR_DEATH_W4,
    SPR_DEATH_SHOOT1,SPR_DEATH_SHOOT2,SPR_DEATH_SHOOT3,SPR_DEATH_SHOOT4,

    SPR_DEATH_DIE1,SPR_DEATH_DIE2,SPR_DEATH_DIE3,SPR_DEATH_DIE4,
    SPR_DEATH_DIE5,SPR_DEATH_DIE6,SPR_DEATH_DEAD,

//
// Ghost
//
    SPR_SPECTRE_W1,SPR_SPECTRE_W2,SPR_SPECTRE_W3,SPR_SPECTRE_W4,
    SPR_SPECTRE_F1,SPR_SPECTRE_F2,SPR_SPECTRE_F3,SPR_SPECTRE_F4,

//
// Angel of Death
//
    SPR_ANGEL_W1,SPR_ANGEL_W2,SPR_ANGEL_W3,SPR_ANGEL_W4,
    SPR_ANGEL_SHOOT1,SPR_ANGEL_SHOOT2,SPR_ANGEL_TIRED1,SPR_ANGEL_TIRED2,

    SPR_ANGEL_DIE1,SPR_ANGEL_DIE2,SPR_ANGEL_DIE3,SPR_ANGEL_DIE4,
    SPR_ANGEL_DIE5,SPR_ANGEL_DIE6,SPR_ANGEL_DIE7,SPR_ANGEL_DEAD,

#endif

//
// player attack frames
//
    SPR_KNIFEREADY,SPR_KNIFEATK1,SPR_KNIFEATK2,SPR_KNIFEATK3,
    SPR_KNIFEATK4,

    SPR_PISTOLREADY,SPR_PISTOLATK1,SPR_PISTOLATK2,SPR_PISTOLATK3,
    SPR_PISTOLATK4,

    SPR_MACHINEGUNREADY,SPR_MACHINEGUNATK1,SPR_MACHINEGUNATK2,SPR_MACHINEGUNATK3,
    SPR_MACHINEGUNATK4,

    SPR_CHAINREADY,SPR_CHAINATK1,SPR_CHAINATK2,SPR_CHAINATK3,
    SPR_CHAINATK4,

    SPR_TANKGUNREADY,SPR_TANKGUNATK1,SPR_TANKGUNATK2,SPR_TANKGUNATK3,
    SPR_TANKGUNATK4,

    SPR_TANKWHEELREADY,SPR_TANKWHEELATK1,SPR_TANKWHEELATK2,SPR_TANKWHEELATK3,
    SPR_TANKWHEELATK4,

    SPR_MG42READY,SPR_MG42ATK1,SPR_MG42ATK2,SPR_MG42ATK3,
    SPR_MG42ATK4,

    SPR_FLAGREADY,SPR_FLAGATK1,SPR_FLAGATK2,SPR_FLAGATK3,
    SPR_FLAGATK4,

    SPR_FISTSREADY,SPR_FISTSATK1,SPR_FISTSATK2,SPR_FISTSATK3,
    SPR_FISTSATK4,
    
    SPR_BJ_KNIFEREADY, SPR_BJ_KNIFEATK1, SPR_BJ_KNIFEATK2, SPR_BJ_KNIFEATK3,
    SPR_BJ_KNIFEATK4,

    SPR_BJ_PISTOLREADY, SPR_BJ_PISTOLATK1, SPR_BJ_PISTOLATK2, SPR_BJ_PISTOLATK3,
    SPR_BJ_PISTOLATK4,

    SPR_BJ_MACHINEGUNREADY, SPR_BJ_MACHINEGUNATK1, SPR_BJ_MACHINEGUNATK2, SPR_BJ_MACHINEGUNATK3,
    SPR_BJ_MACHINEGUNATK4,

    SPR_BJ_CHAINREADY, SPR_BJ_CHAINATK1, SPR_BJ_CHAINATK2, SPR_BJ_CHAINATK3,
    SPR_BJ_CHAINATK4,

    SPR_BJ_TANKGUNREADY, SPR_BJ_TANKGUNATK1, SPR_BJ_TANKGUNATK2, SPR_BJ_TANKGUNATK3,
    SPR_BJ_TANKGUNATK4,

    SPR_BJ_TANKWHEELREADY, SPR_BJ_TANKWHEELATK1, SPR_BJ_TANKWHEELATK2, SPR_BJ_TANKWHEELATK3,
    SPR_BJ_TANKWHEELATK4,

    SPR_BJ_MG42READY, SPR_BJ_MG42ATK1, SPR_BJ_MG42ATK2, SPR_BJ_MG42ATK3,
    SPR_BJ_MG42ATK4,

    SPR_BJ_FLAGREADY, SPR_BJ_FLAGATK1, SPR_BJ_FLAGATK2, SPR_BJ_FLAGATK3,
    SPR_BJ_FLAGATK4,

    SPR_BJ_FISTSREADY, SPR_BJ_FISTSATK1, SPR_BJ_FISTSATK2, SPR_BJ_FISTSATK3,
    SPR_BJ_FISTSATK4,

    SPR_BJ_STAND, SPR_BJ_M1, SPR_BJ_M2, SPR_BJ_M3, SPR_BJ_M4,
    SPR_BJ_PAIN_1, SPR_BJ_PAIN_2,

    SPR_BJ_STAND_KNIFE, SPR_BJ_M1_KNIFE, SPR_BJ_M2_KNIFE, SPR_BJ_M3_KNIFE, SPR_BJ_M4_KNIFE,
    SPR_BJ_PAIN_1_KNIFE, SPR_BJ_PAIN_2_KNIFE,

    SPR_BJ_STAND_PISTOL, SPR_BJ_M1_PISTOL, SPR_BJ_M2_PISTOL, SPR_BJ_M3_PISTOL, SPR_BJ_M4_PISTOL,
    SPR_BJ_PAIN_1_PISTOL, SPR_BJ_PAIN_2_PISTOL,

    SPR_BJ_STAND_CHAIN, SPR_BJ_M1_CHAIN, SPR_BJ_M2_CHAIN, SPR_BJ_M3_CHAIN, SPR_BJ_M4_CHAIN,
    SPR_BJ_PAIN_1_CHAIN, SPR_BJ_PAIN_2_CHAIN,

    SPR_BJ_STAND_TANKGUN, SPR_BJ_M1_TANKGUN, SPR_BJ_M2_TANKGUN, SPR_BJ_M3_TANKGUN, SPR_BJ_M4_TANKGUN,
    SPR_BJ_PAIN_1_TANKGUN, SPR_BJ_PAIN_2_TANKGUN,

    SPR_BJ_STAND_TANKWHEEL, SPR_BJ_M1_TANKWHEEL, SPR_BJ_M2_TANKWHEEL, SPR_BJ_M3_TANKWHEEL, SPR_BJ_M4_TANKWHEEL,
    SPR_BJ_PAIN_1_TANKWHEEL, SPR_BJ_PAIN_2_TANKWHEEL,

    SPR_BJ_STAND_MG42, SPR_BJ_M1_MG42, SPR_BJ_M2_MG42, SPR_BJ_M3_MG42, SPR_BJ_M4_MG42,
    SPR_BJ_PAIN_1_MG42, SPR_BJ_PAIN_2_MG42,

    SPR_BJ_STAND_FLAG, SPR_BJ_M1_FLAG, SPR_BJ_M2_FLAG, SPR_BJ_M3_FLAG, SPR_BJ_M4_FLAG,
    SPR_BJ_PAIN_1_FLAG, SPR_BJ_PAIN_2_FLAG,

    SPR_BJ_STAND_FISTS, SPR_BJ_M1_FISTS, SPR_BJ_M2_FISTS, SPR_BJ_M3_FISTS, SPR_BJ_M4_FISTS,
    SPR_BJ_PAIN_1_FISTS, SPR_BJ_PAIN_2_FISTS,

    SPR_BJ_DIE_1, SPR_BJ_DIE_2, SPR_BJ_DIE_3, SPR_BJ_DEAD,
    SPR_BJ_BACKPACK,SPR_BJ_FALL,

    SPR_RESPAWN_1, SPR_RESPAWN_2, SPR_RESPAWN_3, SPR_RESPAWN_4, 
    SPR_RESPAWN_5, 

    SPR_BJ_CGIB_DEAD, SPR_BJ_CGIB_DIE_1, SPR_BJ_CGIB_DIE_2, 
    SPR_BJ_CGIB_DIE_3,

    SPR_BJ_RGIB_DEAD, SPR_BJ_RGIB_DIE_1, SPR_BJ_RGIB_DIE_2, 
    SPR_BJ_RGIB_DIE_3,

    SPR_DOG_CGIB_DEAD, SPR_DOG_CGIB_DIE_1, SPR_DOG_CGIB_DIE_2, 
    SPR_DOG_CGIB_DIE_3,

    SPR_DOG_RGIB_DEAD, SPR_DOG_RGIB_DIE_1, SPR_DOG_RGIB_DIE_2, 
    SPR_DOG_RGIB_DIE_3,

    SPR_GRD_CGIB_DEAD, SPR_GRD_CGIB_DIE_1, SPR_GRD_CGIB_DIE_2, 
    SPR_GRD_CGIB_DIE_3,

    SPR_GRD_RGIB_DEAD, SPR_GRD_RGIB_DIE_1, SPR_GRD_RGIB_DIE_2, 
    SPR_GRD_RGIB_DIE_3,

    SPR_MUT_CGIB_DEAD, SPR_MUT_CGIB_DIE_1, SPR_MUT_CGIB_DIE_2, 
    SPR_MUT_CGIB_DIE_3, SPR_MUT_CGIB_DIE_4,

    SPR_MUT_RGIB_DEAD, SPR_MUT_RGIB_DIE_1, SPR_MUT_RGIB_DIE_2, 
    SPR_MUT_RGIB_DIE_3, SPR_MUT_RGIB_DIE_4,

    SPR_OFC_CGIB_DEAD, SPR_OFC_CGIB_DIE_1, SPR_OFC_CGIB_DIE_2, 
    SPR_OFC_CGIB_DIE_3, SPR_OFC_CGIB_DIE_4,

    SPR_OFC_RGIB_DEAD, SPR_OFC_RGIB_DIE_1, SPR_OFC_RGIB_DIE_2,
    SPR_OFC_RGIB_DIE_3, SPR_OFC_RGIB_DIE_4,

    SPR_SS_CGIB_DEAD, SPR_SS_CGIB_DIE_1, SPR_SS_CGIB_DIE_2, 
    SPR_SS_CGIB_DIE_3,

    SPR_SS_RGIB_DEAD, SPR_SS_RGIB_DIE_1, SPR_SS_RGIB_DIE_2, 
    SPR_SS_RGIB_DIE_3,

    SPR_WBARREL_STAND,
    SPR_WBARREL_DIE1,SPR_WBARREL_DIE2,SPR_WBARREL_DIE3,SPR_WBARREL_DIE4,
    SPR_WBARREL_DEAD,

    SPR_TBARREL_STAND,
    SPR_TBARREL_DIE1,SPR_TBARREL_DIE2,SPR_TBARREL_DIE3,
    SPR_TBARREL_DEAD,

    SPR_EBARREL_STAND,
    SPR_EBARREL_DIE1,SPR_EBARREL_DIE2,SPR_EBARREL_DIE3,
    SPR_EBARREL_DEAD,

    SPR_TANK,SPR_TANK_NOGUN,

    SPR_MG42,

    SPR_DEFUSEBOMB_IDLE1,SPR_DEFUSEBOMB_IDLE2,SPR_DEFUSEBOMB_DEFUSED,

    SPR_HEART1,SPR_HEART2,

    SPR_FLAG_ANIM1,SPR_FLAG_ANIM2,SPR_FLAG_ANIM3,SPR_FLAG_ANIM4,
    SPR_FLAG_ANIM5,SPR_FLAG_ANIM6,

    SPR_HPILLAR_IDLE,SPR_HPILLAR_SKULL1,SPR_HPILLAR_SKULL2,

    SPR_HSOUL1,SPR_HSOUL2,SPR_HSOUL3,SPR_HSOUL4,SPR_HSOUL5,

    SPR_BLOODWELL,SPR_BLOODSINK,SPR_EMPTYSINK,SPR_BLOODKITCHEN,
    SPR_EMPTYKITCHEN,

    SPR_RAMPAGEAMMO,


    SPR_NUMSPRITES,

    SPR_BJ_NUMSPRITES = SPR_BJ_PAIN_2 - SPR_BJ_STAND + 1,
};

/*
=============================================================================

                               GLOBAL TYPES

=============================================================================
*/

typedef enum {
    minimap_rflg_area = 0x01,
    minimap_rflg_vis = 0x02,
} minimap_reveal_flag_t;

typedef enum {
    di_north,
    di_east,
    di_south,
    di_west
} controldir_t;

typedef enum {
    dr_normal,
    dr_lock1,
    dr_lock2,
    dr_lock3,
    dr_lock4,
    dr_elevator,
    dr_max
} door_t;

typedef enum {
  dr_orient_horz,
  dr_orient_vert,
  dr_orient_max
} door_orient_t;

typedef enum {
  dr_face_front,
  dr_face_side,
  dr_face_max,
} door_face_t;

typedef enum {
    ac_badobject = -1,
    ac_no,
    ac_yes,
    ac_allways
} activetype;

typedef enum {
    nothing,
    playerobj,
    inertobj,
    guardobj,
    officerobj,
    ssobj,
    dogobj,
    bossobj,
    schabbobj,
    fakeobj,
    mechahitlerobj,
    mutantobj,
    needleobj,
    fireobj,
    bjobj,
    bjmutantobj,
    bjmutantdogobj,
    ghostobj,
    realhitlerobj,
    gretelobj,
    giftobj,
    fatobj,
    rocketobj,

    spectreobj,
    angelobj,
    transobj,
    uberobj,
    willobj,
    deathobj,
    hrocketobj,
    sparkobj,
    wbarrelobj,
    tbarrelobj,
    ebarrelobj,
    tankobj,
} classtype;

typedef enum {
    none,
    block,
    bo_gibs,
    bo_alpo,
    bo_firstaid,
    bo_key1,
    bo_key2,
    bo_key3,
    bo_key4,
    bo_cross,
    bo_chalice,
    bo_bible,
    bo_crown,
    bo_clip,
    bo_clip2,
    bo_machinegun,
    bo_chaingun,
    bo_food,
    bo_fullheal,
    bo_25clip,
    bo_spear,
    bo_backpack,
    bo_puddle,
    bo_kitchen,
    bo_rampageclip,
} wl_stat_t;

typedef enum {
    east,
    northeast,
    north,
    northwest,
    west,
    southwest,
    south,
    southeast,
    nodir
} dirtype;


typedef enum {
    en_guard,
    en_officer,
    en_ss,
    en_dog,
    en_boss,
    en_schabbs,
    en_fake,
    en_hitler,
    en_mutant,
    en_blinky,
    en_clyde,
    en_pinky,
    en_inky,
    en_gretel,
    en_gift,
    en_fat,
    en_spectre,
    en_angel,
    en_trans,
    en_uber,
    en_will,
    en_death,
    en_bjmutant,
    en_bjmutantdog,
    en_wbarrel,
    en_tbarrel,
    en_ebarrel,
    NUMENEMIES,
} enemy_t;

typedef void (* statefunc) (void *);

typedef struct statestruct
{
    boolean rotate;
    short   shapenum;           // a shapenum of -1 means get from ob->temp1
    short   tictime;
    void    (*think) (void *),(*action) (void *);
    struct  statestruct *next;
} statetype;


//---------------------
//
// trivial actor structure
//
//---------------------

typedef struct statstruct
{
    byte      tilex,tiley;
    short     shapenum;           // if shapenum == -1 the obj has been removed
    byte      *LWMP_DECL(visspot);
    uint32_t  flags;
    byte      itemnumber;
} statobj_t;


//---------------------
//
// door actor structure
//
//---------------------

typedef enum
{
    dr_open,dr_closed,dr_opening,dr_closing
} doortype;

typedef struct doorstruct
{
    byte     tilex,tiley;
    boolean  vertical;
    byte     lock;
    doortype action;
    short    ticcount;
} doorobj_t;

#define NUMWEAPONS      4
#define NUMWEAPONSEXTRA 9

typedef enum
{
    wp_knife,
    wp_pistol,
    wp_machinegun,
    wp_chaingun,
    wp_max,
    wp_tankgun = wp_max,
    wp_tankwheel,
    wp_tankmax,
    wp_mg42 = wp_tankmax,
    wp_flag,
    wp_fists,
} weapontype;

#define MAX_BACKPACKS 30

typedef struct Backpack_s
{
    bool valid;
    int tilex, tiley;
    int ammo;
    int keys;
    bool hasWeapon[wp_max];
} Backpack_t;

//--------------------
//
// thinking actor structure
//
//--------------------

typedef struct objstruct
{
    activetype  active;
    short       ticcount;
    classtype   obclass;
    statetype   *state;

    uint32_t    flags;              // FL_SHOOTABLE, etc
    uint32_t    LWMP_DECL(visflags); // FL_VISABLE only

    int32_t     distance;           // if negative, wait for that door to open
    dirtype     dir;

    fixed       x,y;
    word        tilex,tiley;
    byte        areanumber;

    short       LWMP_DECL(viewx);
    word        LWMP_DECL(viewheight);

    // in global coord
    fixed       LWMP_DECL(transx);
    fixed       LWMP_DECL(transy);

    short       angle;
    short       hitpoints;
    int32_t     speed;

    short       temp1,temp2,hidden;
    int         targetplayer;
    int32_t     run_dist;
    bool        shooting;
    bool        victoryBjSpawn;
    int         shade;
    int         player_index;
    int         attackingPlayer;
    unsigned    findnewtarget_tics;
    Backpack_t  bjMutantBackpack;
    weapontype  bjMutantWeapon;
    int         bjMutantChaseFactor;
    bool        gibbed;
    int         gibActorId;
    LWMP_GibMethod_t gibMethod;
    int32_t     painHoldStartTicTime;
    short       starthitpoints;
    int         soundPosChannel[5];
    byte        zombiedata[16];
    byte        rampagedata[16];
    byte        zombieharvesterdata[16];
    int32_t     actorDist;
    byte        allowclip;
    struct objstruct *next,*prev;
} objtype;

enum
{
    bt_nobutton=-1,
    bt_attack=0,
    bt_strafe,
    bt_run,
    bt_use,
    bt_readyknife,
    bt_readypistol,
    bt_readymachinegun,
    bt_readychaingun,
    bt_nextweapon,
    bt_prevweapon,
    bt_esc,
    bt_pause,
    bt_strafeleft,
    bt_straferight,
    bt_nextcolor,
    bt_minimap,
    bt_moveforward,
    bt_movebackward,
    bt_turnleft,
    bt_turnright,
    NUMBUTTONS
};


enum
{
    gd_baby,
    gd_easy,
    gd_medium,
    gd_hard,
    gd_max
};

namespace GameMode
{
    enum e
    {
        classic,
        instagib,
        defuse,
        vampire,
        ctf,
        harvester,
        bjmutant,
        rampage,
        zombie,
        zombieharvester,
        max,
    };

    namespace Lock
    {
        struct UnbeatenInfo
        {
            bool modeState;
            bool episodeStates[6];
        };

        extern struct UnbeatenInfo state[GameMode::max];

        void victory(void);

        bool isSet(GameMode::e mode);
    }
}

typedef struct Fall_s
{
    fixed pos;
    fixed vel;
    int bounce;
} Fall_t;

//---------------
//
// gamestate structure
//
//---------------

typedef struct
{
    short       difficulty;
    short       mapon;
    int32_t     oldscore,score,nextextra;
    short       LWMP_DECL(lives);
    short       LWMP_DECL(health);
    short       LWMP_DECL(ammo);
    short       LWMP_DECL(keys);
    weapontype  LWMP_DECL(bestweapon);
    weapontype  LWMP_DECL(weapon);
    weapontype  LWMP_DECL(chosenweapon);

#ifdef WEAPONBOBBLE
   boolean      LWMP_DECL(bobdir);
   boolean      LWMP_DECL(bobdir2);
   short        LWMP_DECL(bobber);
   short        LWMP_DECL(bobber2);
#endif

    short       LWMP_DECL(faceframe);
    short       LWMP_DECL(attackframe);
    short       LWMP_DECL(attackcount);
    short       LWMP_DECL(attacktics);
    short       LWMP_DECL(weaponframe);

    short       episode,secretcount,treasurecount,killcount,
                secrettotal,treasuretotal,killtotal;
    int32_t     TimeCount;
    int32_t     killx,killy,killby;
    boolean     victoryflag;            // set during victory animations
    int32_t     LWMP_DECL(hurt_tics);
    int32_t     LWMP_DECL(damage_tics);
    short       LWMP_DECL(pain_frame);
    short       LWMP_DECL(player_shade);
    byte        LWMP_DECL(player_spawnx);
    byte        LWMP_DECL(player_spawny);
    int         LWMP_DECL(player_spawndir);
    fixed       LWMP_DECL(player_camz);
    Fall_t      LWMP_DECL(player_fall);
    Backpack_t  backpacks[MAX_BACKPACKS];
    byte        minimap_reveal[MAPSIZE][MAPSIZE];
    byte        tankdata[64];
    byte        mg42data[64];
    GameMode::e mode;
    byte        defusemodedata[8];
    byte        vampiremodedata[8];
    byte        ctfflagdata[32];
    byte        harvestermodedata[192];
    byte        LWMP_DECL(rampageplayerdata)[8];
    int32_t     LWMP_DECL(moveanimtics);
} gametype;


typedef enum
{
    ex_stillplaying,
    ex_completed,
    ex_died,
    ex_warped,
    ex_resetgame,
    ex_loadedgame,
    ex_victorious,
    ex_abort,
    ex_demodone,
    ex_secretlevel
} exit_t;


extern word *mapsegs[MAPPLANES];
extern int mapon;

/*
=============================================================================

                             WL_MAIN DEFINITIONS

=============================================================================
*/

#define FOCALLENGTH     (0x5700l)               // in global coordinates

#define SAVE_FIELD(x) \
do { \
    fwrite(&(x), sizeof(x), 1, file); \
    checksum = DoChecksum((byte *)&(x),sizeof(x),checksum); \
} while (0)

#define SAVE_ARRAY(x, c) \
do { \
    int tmpsz = sizeof((x)[0]) * (c); \
    fwrite(&(x)[0], tmpsz, 1, file); \
    checksum = DoChecksum((byte *)&(x)[0],tmpsz,checksum); \
} while (0)

#define LOAD_FIELD(x) \
do { \
    fread(&(x), sizeof(x), 1, file); \
    checksum = DoChecksum((byte *)&(x),sizeof(x),checksum); \
} while (0)

#define LOAD_ARRAY(x, c) \
do { \
    int tmpsz = sizeof((x)[0]) * (c); \
    fread(&(x)[0], tmpsz, 1, file); \
    checksum = DoChecksum((byte *)&(x)[0],tmpsz,checksum); \
} while (0)

extern  boolean  loadedgame;
extern  fixed    focallength;
extern  int      LWMP_DECL(viewscreenx), LWMP_DECL(viewscreeny);
extern  int      LWMP_DECL(viewwidth);
extern  int      LWMP_DECL(viewheight);
extern  short    LWMP_DECL(centerx);
extern  int32_t  LWMP_DECL(heightnumerator);
extern  fixed    LWMP_DECL(viewscale);

extern  int      dirangle[9];

extern  int      mouseadjustment;
extern  int      LWMP_DECL(joyadjustment);
extern  int      unbeatenmodes;
extern  int      LWMP_DECL(shootdelta);
extern  unsigned LWMP_DECL(screenofs);

extern  boolean  startgame;
extern  char     str[80];
extern  char     configdir[256];
extern  char     configname[32];
extern  char     sounddir[256];

//
// Command line parameter variables
//
extern  boolean  param_debugmode;
extern  boolean  param_nowait;
extern  boolean  param_nosound;
extern  int      param_difficulty;
extern  int      param_tedlevel;
extern  int      param_joystickindex;
extern  int      param_samplerate;
extern  int      param_audiobuffer;
extern  int      param_mission;
extern  boolean  param_goodtimes;
extern  boolean  param_ignorenumchunks;


void            NewGame (int difficulty,int episode,GameMode::e mode = GameMode::classic);
void            CalcProjection (int32_t focal);
void            NewViewSize (int width);
boolean         LoadTheGame(FILE *file,int x,int y);
boolean         SaveTheGame(FILE *file,int x,int y);
void            ShowViewSize (int width);
void            ShutdownId (void);
int32_t         DoChecksum(byte *source, unsigned size, int32_t checksum);


/*
=============================================================================

                         WL_GAME DEFINITIONS

=============================================================================
*/

extern  gametype        gamestate;
extern  byte            bordercol;
extern  SDL_Surface     *latchpics[NUMLATCHPICS];
extern  char            demoname[13];

void    SetupGameLevel (void);
void    GameLoop (void);
void    DrawPlayBorder (void);
void    DrawStatusBorder (byte color);
void    DrawPlayScreen (void);
void    DrawPlayBorderSides (void);
void    ShowActStatus();

void    PlayDemo (int demonumber);
void    RecordDemo (void);


#ifdef SPEAR
extern  int32_t            spearx,speary;
extern  unsigned        spearangle;
extern  boolean         spearflag;
#endif


#define ClearMemory SD_StopDigitized


// JAB
#define PlaySoundLocTile(s,tx,ty)       PlaySoundLocGlobal(s,(((int32_t)(tx) << TILESHIFT) + (1L << (TILESHIFT - 1))),(((int32_t)ty << TILESHIFT) + (1L << (TILESHIFT - 1))), 0)
#define PlaySoundLocActor(s,ob)         PlaySoundLocGlobal(s,(ob)->x,(ob)->y, ((ob) - objlist) + 1)
int  PlaySoundLocGlobal(word s,fixed gx,fixed gy,int objId);
void ClearObjectSoundLoc(int objId, int channel);
void UpdateSoundLoc(void);


/*
=============================================================================

                            WL_PLAY DEFINITIONS

=============================================================================
*/

#define BASEMOVE                35
#define RUNMOVE                 70
#define BASETURN                35
#define RUNTURN                 70

#define JOYSCALE                2
#define JOYEXPO                 2
#define JOYDEADZONE             12
#define TRIGGERDEADZONE         64
#define JOYBUTTONS              13 // Adjust if more buttons polled

#ifndef USE_SPLITBONUSFLASH
#define NUMREDSHIFTS    6
#endif
#define REDSTEPS        8

#ifndef USE_SPLITBONUSFLASH
#define NUMWHITESHIFTS  3
#endif
#define WHITESTEPS      20
#define WHITETICS       6

extern  byte            tilemap[MAPSIZE][MAPSIZE];      // wall values only
extern  byte            LWMP_DECL(spotvis)[MAPSIZE][MAPSIZE];
extern  objtype         *actorat[MAPSIZE][MAPSIZE];

extern  objtype         *LWMP_DECL(player);

extern  unsigned        tics;

extern  int             viewsize;

extern  int             lastgamemusicoffset;

//
// current user input
//
extern  int         LWMP_DECL(controlx),LWMP_DECL(controly);
                    // range from -100 to 100
extern  boolean     LWMP_DECL(buttonstate)[NUMBUTTONS];
extern  objtype     objlist[MAXACTORS];
extern  boolean     LWMP_DECL(buttonheld)[NUMBUTTONS];
extern  exit_t      playstate;
extern  int         levelcompletedby;
extern  boolean     LWMP_DECL(madenoise);
extern  statobj_t   statobjlist[MAXSTATS];
extern  statobj_t   *laststatobj;
extern  objtype     *newobj,*killerobj;
extern  doorobj_t   doorobjlist[MAXDOORS];
extern  doorobj_t   *lastdoorobj;
extern  int         godmode;
extern  int         notargetmode;

extern  boolean     demorecord,demoplayback;
extern  int8_t      *demoptr, *lastdemoptr;
extern  memptr      demobuffer;
#ifdef USE_SPLITBONUSFLASH
extern  int         LWMP_DECL(damagecount), LWMP_DECL(bonuscount);
#else
extern  int         damagecount, bonuscount;
#endif

//
// control info
//
extern  boolean     mouseenabled, joystickenabled, movewithmouse;
extern  int         LWMP_DECL(dirscan)[4];
extern  int         LWMP_DECL(buttonscan)[NUMBUTTONS];
extern  int         buttonmouse[4];
extern  int         LWMP_DECL(buttonjoy)[32];

void    InitActorList (void);
void    GetNewActor (void);
void    PlayLoop (void);

void    CenterWindow(word w,word h);

void    InitRedShifts (void);
void    FinishPaletteShifts (void);

void    RemoveObj (objtype *gone);
void    PollControls (void);
int     StopMusic(void);
void    StartMusic(void);
void    ContinueMusic(int offs);
void    StartDamageFlash (int damage);
void    StartBonusFlash (void);

void    PL_ResetHurtAnim(void);
void    PL_ResetFallAnim(void);

void    PL_ToggleAutoplay(void);
void    PL_Autoplay(void);
void    PL_FillBackpack(Backpack_t *backpack);

bool    SpawnBackpack(int tilex, int tiley, Backpack_t filledBackpack);

#ifdef SPEAR
extern  int32_t     LWMP_DECL(funnyticount);  // FOR FUNNY BJ FACE
#endif

extern  objtype     *objfreelist;     // *obj,*player,*lastobj,

extern  boolean     noclip,ammocheat;
extern  int         singlestep, extravbls;

/*
=============================================================================

                                WL_INTER

=============================================================================
*/

namespace ParTimes
{
    int curLevelSeconds(void);
}

void IntroScreen (void);
void PG13(void);
void DrawHighScores(void);
void CheckHighScore (int32_t score,word other);
void Victory (void);
void LevelCompleted (void);
void ClearSplitVWB (void);

void PreloadGraphics(void);

void PreloadUpdate (unsigned current, unsigned total);

/*
=============================================================================

                                WL_DEBUG

=============================================================================
*/

int DebugKeys (void);

void SaveBMP(SDL_Surface *surf, const char *fname);

/*
=============================================================================

                            WL_DRAW DEFINITIONS

=============================================================================
*/

#define MAXVISABLE 250

extern int doorlock_to_doorpage[dr_max][dr_face_max];
extern byte vgaCeiling[];

//
// math tables
//
extern  short *LWMP_DECL(pixelangle);
extern  int32_t finetangent[FINEANGLES/4];
extern  fixed sintable[];
extern  fixed *costable;
extern  int *wallheight;
extern  word horizwall[],vertwall[];
extern  int32_t    lasttimecount;
extern  int32_t    frameon;

extern  unsigned screenloc[3];

extern  boolean fizzlein, fpscounter;
extern  int     fps, fps_frames, fps_time;
extern boolean superdamage;

// the focal point
extern  fixed   viewx;
extern  fixed   viewy;

extern  fixed   viewsin,viewcos;

void    ThreeDRefresh(void);
void    CalcTics (void);
void    CalcViewVariables (void);

typedef struct
{
    word leftpix,rightpix;
    word dataofs[64];
// table data after dataofs[rightpix-leftpix+1]
} t_compshape;

int ObjectPlayerIndex(objtype *obj);
bool ObjectIsPlayer(objtype *obj);
int CalcObjectShapeNum(objtype *obj, int shapenum);
bool PlayerShadeIsUsed(int shade);
int CalcPlayerShadesFree(int *free_shades);
int CalcObjectShade(objtype *obj);
int CalcObjectAngle(objtype *ob);
int CalcRotate(objtype *ob);

extern int weaponscale[NUMWEAPONSEXTRA];

extern  unsigned lwSpawnSeed;
extern  int lwNetView;           // netplay: local player shown, -1 = all

#ifdef NET_TEST
namespace NetTest          // lw_nettest.cpp: determinism test harness
{
    void Init (void);
    bool Active (void);
    void PollControls (void);
    void EndFrame (void);
    void FixedTics (void);
}
#endif

namespace Net               // lw_net.cpp: two-player netplay (lockstep, UDP)
{
    bool ParseArg (int argc, char **argv, int &i, bool &hasError);
    bool Enabled (void);    // --host / --join given
    bool Active (void);     // connected, in a session
    void ForceLayout (void);
    void RunCodeMode (void);    // --netcode: print this PC's code, exit
    void Prepare (void);        // before the window: port, code exchange
    void Connect (void);
    void Shutdown (void);
    void FixedTics (void);
    void Exchange (void);
    void EndFrame (void);
    void RestrictMenu (void);   // menu items that must stay off in netplay
    void SavedGame (int slot, const char *title);   // menu saved a game
    const char *LoadPath (void);    // session starts from this save, or NULL
}
void NetUseSaveSlots (void);        // wl_menu.cpp
const char *NetSavePath (int slot);
void NetWriteSave (int slot, const char *title);
extern int lwNetSoundSim;           // wl_game.cpp: netplay sound placement
void NetSoundInit (void);


int CalcPlayerWeaponShapeNum(void);

/* COLOR REMAP */

enum
{
    COLORREMAP_SHADE_DEFAULT,
    COLORREMAP_SHADE_GREEN = COLORREMAP_SHADE_DEFAULT,
    COLORREMAP_SHADE_GREY,
    COLORREMAP_SHADE_RED,
    COLORREMAP_SHADE_YELLOW,
    COLORREMAP_SHADE_LIGHTBLUE,
    COLORREMAP_SHADE_DARKBLUE,
    COLORREMAP_SHADE_VIOLET,
    COLORREMAP_SHADE_BROWN,
    COLORREMAP_SHADE_MAX,
    COLORREMAP_SHADE_ZOMBIE = COLORREMAP_SHADE_MAX * 2,
};

typedef int color_remap_shade_t;

extern byte *color_remap;

void ColorRemap_InitTables(void);

void ColorRemap_SetShade(color_remap_shade_t shade);

/*
=============================================================================

                             WL_STATE DEFINITIONS

=============================================================================
*/
#define TURNTICS        10
#define SPDPATROL       512
#define SPDDOG          1500
#define SPDBJMUTANT     1024


void    InitHitRect (objtype *ob, unsigned radius);
void    SpawnNewObj (unsigned tilex, unsigned tiley, statetype *state);
void    NewState (objtype *ob, statetype *state);

boolean TryWalk (objtype *ob);
void    SelectChaseDir (objtype *ob);
void    SelectDodgeDir (objtype *ob);
void    SelectRunDir (objtype *ob);
void    MoveObj (objtype *ob, int32_t move);
boolean SightPlayer (objtype *ob);

void    KillActor (objtype *ob);
bool    DamageActor (objtype *ob, unsigned damage);

boolean CheckCoordLine (fixed fx1, fixed fy1, fixed fx2, fixed fy2, 
    boolean binarydoor);
#define CheckObjLine(ob,check)    CheckCoordLine(ob->x,ob->y,check->x,check->y,false)
boolean CheckTileLine (unsigned tx1, unsigned ty1, unsigned tx2, unsigned ty2,
    boolean binarydoor);
boolean CheckLine (objtype *ob);
boolean CheckSight (objtype *ob);

void SplashDamage (objtype *ob, short maxdamage, fixed blastradius, 
    boolean hurtenemies);

bool    DropItem (wl_stat_t itemtype, int tilex, int tiley);
void    FirstSighting (objtype *ob);

/*
=============================================================================

                             WL_AGENT DEFINITIONS

=============================================================================
*/

extern  int         LWMP_DECL(joyIndex);
extern  short       LWMP_DECL(anglefrac);
extern  int         LWMP_DECL(facecount);
extern  int         LWMP_DECL(facetimes);
// player coordinates scaled to unsigned
extern  word        LWMP_DECL(plux);
extern  word        LWMP_DECL(pluy);

extern  int32_t     LWMP_DECL(thrustspeed);
extern  vec3fixed_t LWMP_DECL(thrustvector);
extern  objtype  *LWMP_DECL(LastAttacker);

void    Thrust (int angle, int32_t speed);
void    SpawnPlayer (int tilex, int tiley, int dir, 
int     used_pspawn[LWMP_MAX_PLAYERS]);
void    TakeDamage (int points,objtype *attacker);
void    GivePoints (int32_t points);
void    GetBonus (statobj_t *check);
void    GiveWeapon (int weapon_val);
void    GiveAmmo (int ammo_val);
void    GiveKey (int key);
void    GiveKeys (int keys);

//
// player state info
//

void    StatusDrawFace(unsigned picnum);
void    DrawFace (void);
void    DrawHealth (void);
void    HealSelf (int points);
void    DrawLevel (void);
void    DrawLives (void);
void    GiveExtraMan (void);
void    DrawScore (void);
void    DrawWeapon (void);
void    DrawKeys (void);
void    DrawAmmo (void);

void    InitPlayerColor(void);
void    SetPlayState(exit_t newstate);
void    RespawnPlayer (objtype *ob);
void    Cmd_Use (void);

void    TurnAim (objtype *ob, int controlx);
void    ClipMove (objtype *ob, int32_t xmove, int32_t ymove);

namespace Player
{
    short &ammo(void);

    short displayAmmo(void);

    weapontype weapon(void);

    bool weaponRequiresAmmo(void);

    bool noWeaponSwitch(void);

    void checkWeaponChange(void);

    fixed camZ(void);

    void preKill(void);

    void controlMovement(objtype *ob);

    short viewAngle(objtype *ob);

    int weaponShape(void);

    const lwlib::Vector2f viewDir(void);

    const lwlib::Point2f viewPos(void);

    bool reachEnabled(void);

    double reach(void);

    const lwlib::Point2f reachPos(void);
}


/*
=============================================================================

                             WL_ACT1 DEFINITIONS

=============================================================================
*/

typedef struct statinfo_s
{
    short      picnum;
    wl_stat_t  type;
    uint32_t   specialFlags;    // they are ORed to the statobj_t flags
} statinfo_t;

extern  statinfo_t statinfo[];
extern  int        spr_to_statinfo_type[SPR_NUMSPRITES];

extern  doorobj_t doorobjlist[MAXDOORS];
extern  doorobj_t *lastdoorobj;
extern  short     doornum;

extern  word      doorposition[MAXDOORS];

extern  byte      areaconnect[NUMAREAS][NUMAREAS];

extern  boolean   LWMP_DECL(areabyplayer)[NUMAREAS];

extern word     pwallstate;
extern word     pwallpos;        // amount a pushable wall has been moved (0-63)
extern word     pwallx,pwally;
extern byte     pwalldir,pwalltile;


void InitDoorList (void);
void InitStaticList (void);
void SpawnStatic (int tilex, int tiley, int type);
void SpawnDoor (int tilex, int tiley, boolean vertical, int lock);
void MoveDoors (void);
void MovePWalls (void);
void OpenDoor (int door);
void PlaceItemType (int itemtype, int tilex, int tiley);
void PushWall (int checkx, int checky, int dir);
void OperateDoor (int door);
void InitAreas (void);

/*
=============================================================================

                             WL_ACT2 DEFINITIONS

=============================================================================
*/

#define s_nakedbody s_static10

namespace Gib
{
    namespace Constants
    {
        extern const int instantLimit;
    }

    bool gotInstantGib(objtype *ob, unsigned damage);

    void takeDamage(objtype *ob, unsigned damage);

    void exitPainHold(objtype *ob);

    bool extremeDamage(objtype *ob);

    bool inPainHold(objtype *ob);

    bool painHoldExpired(objtype *ob);
}

extern short starthitpoints[4][NUMENEMIES];

extern  statetype s_player;
extern  statetype s_attack;
extern  statetype s_playerdie1;
extern  statetype s_playerdie2;
extern  statetype s_playerdie3;
extern  statetype s_playerdie4;
extern  statetype s_playerdead;
extern  statetype s_playerrespawn1;
extern  statetype s_playerrespawn2;
extern  statetype s_playerrespawn3;
extern  statetype s_playerrespawn4;
extern  statetype s_playerrespawn5;

extern  statetype s_grddie1;
extern  statetype s_dogdie1;
extern  statetype s_ofcdie1;
extern  statetype s_mutdie1;
extern  statetype s_ssdie1;
extern  statetype s_bossdie1;
extern  statetype s_schabbdie1;
extern  statetype s_fakedie1;
extern  statetype s_mechadie1;
extern  statetype s_hitlerdie1;
extern  statetype s_greteldie1;
extern  statetype s_giftdie1;
extern  statetype s_fatdie1;

extern  statetype s_spectredie1;
extern  statetype s_angeldie1;
extern  statetype s_transdie0;
extern  statetype s_uberdie0;
extern  statetype s_willdie1;
extern  statetype s_deathdie1;
extern  statetype s_wbarreldie1;
extern  statetype s_tbarreldie1;
extern  statetype s_ebarreldie1;


extern  statetype s_grdchase1;
extern  statetype s_dogchase1;
extern  statetype s_ofcchase1;
extern  statetype s_sschase1;
extern  statetype s_mutchase1;
extern  statetype s_bosschase1;
extern  statetype s_schabbchase1;
extern  statetype s_fakechase1;
extern  statetype s_mechachase1;
extern  statetype s_gretelchase1;
extern  statetype s_giftchase1;
extern  statetype s_fatchase1;

extern  statetype s_spectrechase1;
extern  statetype s_angelchase1;
extern  statetype s_transchase1;
extern  statetype s_uberchase1;
extern  statetype s_willchase1;
extern  statetype s_deathchase1;

extern  statetype s_blinkychase1;
extern  statetype s_hitlerchase1;

extern  statetype s_grdpain;
extern  statetype s_grdpain1;
extern  statetype s_dogpain;
extern  statetype s_ofcpain;
extern  statetype s_ofcpain1;
extern  statetype s_sspain;
extern  statetype s_sspain1;
extern  statetype s_mutpain;
extern  statetype s_mutpain1;

extern  statetype s_deathcam;

extern  statetype s_schabbdeathcam2;
extern  statetype s_hitlerdeathcam2;
extern  statetype s_giftdeathcam2;
extern  statetype s_fatdeathcam2;

extern  statetype s_bjmutantstand;
extern  statetype s_bjmutantpain;
extern  statetype s_bjmutantpain1;
extern  statetype s_bjmutantchase1;
extern  statetype s_bjmutantdogchase1;
extern  statetype s_bjmutantpistolshoot1;
extern  statetype s_bjmutantmachinegunshoot1;
extern  statetype s_bjmutantchaingunshoot1;
extern  statetype s_bjmutantdie1;
extern  statetype s_bjmutantdie4;
extern  statetype s_bjmutantpath1;
extern  statetype s_bjmutantmelee1;

void SpawnStand (enemy_t which, int tilex, int tiley, int dir);
void SpawnPatrol (enemy_t which, int tilex, int tiley, int dir);
void KillActor (objtype *ob);

void SpawnDeadGuard (int tilex, int tiley);
void SpawnBoss (int tilex, int tiley);
void SpawnGretel (int tilex, int tiley);
void SpawnTrans (int tilex, int tiley);
void SpawnUber (int tilex, int tiley);
void SpawnWill (int tilex, int tiley);
void SpawnDeath (int tilex, int tiley);
void SpawnWbarrel (int tilex, int tiley);
void SpawnTbarrel (int tilex, int tiley);
void SpawnEbarrel (int tilex, int tiley);
void SpawnAngel (int tilex, int tiley);
void SpawnSpectre (int tilex, int tiley);
void SpawnGhosts (int which, int tilex, int tiley);
void SpawnSchabbs (int tilex, int tiley);
void SpawnGift (int tilex, int tiley);
void SpawnFat (int tilex, int tiley);
void SpawnFakeHitler (int tilex, int tiley);
void SpawnHitler (int tilex, int tiley);

void A_DeathScream (objtype *ob);
void SpawnBJVictory (void);

void A_EbarrelSplashDamage (objtype *ob);
void T_Wbarrel(objtype *ob);
void T_Tbarrel(objtype *ob);

void Object_StopSoundPosChannel(objtype *ob, int channel);

void SpawnBjMutant(void);
void BjMutant_EnterShootState(objtype *ob);
void BjMutant_PlayShootSound(objtype *ob);

void T_FindNewTarget(objtype *ob);

/*
=============================================================================

                             WL_TEXT DEFINITIONS

=============================================================================
*/

extern  char    helpfilename[],endfilename[];

extern  void    HelpScreens(void);
extern  void    EndText(void);
#ifdef HAVOC
extern  void    LogDiscScreens(char* choice);
#endif

/*
=============================================================================

                             WL_MUTANTREMAP DEFINITIONS

=============================================================================
*/

const byte *MutantRemap_GetTable(void);


/*
=============================================================================

                             WL_ZOMBIEREMAP DEFINITIONS

=============================================================================
*/

const byte *ZombieRemap_GetTable(void);


/*
=============================================================================

                               GP2X DEFINITIONS

=============================================================================
*/

#if defined(GP2X)

#if defined(GP2X_940)
void GP2X_MemoryInit(void);
void GP2X_Shutdown(void);
#endif
void GP2X_ButtonDown(int button);
void GP2X_ButtonUp(int button);

#endif


/*
=============================================================================

                             MISC DEFINITIONS

=============================================================================
*/

#define FP_UNIT (1 << 16)
#define FP2(x, y) (((x) << 16) + (y))
#define FP(x) ((x) << TILESHIFT)
#define FP_TRUNC(x) ((x) >> 16)
#define FP_REM(x) ((x) & (FP_UNIT - 1))
#define FP_REM_SCALE(x, y) ((FP_REM(x) * (y)) / FP_UNIT)
#define FP_ONE 0x10000l
#define FP_HALF 0x8000l
#define FP_SQ(x) fixedpt_mul(x,x)

static inline fixed FixedMul(fixed a, fixed b)
{
    return (fixed)(((int64_t)a * b + 0x8000) >> 16);
}

static inline fixed FixedDiv(fixed a, fixed b)
{
    return (fixed)(((int64_t)a << 16) / b);
}

#ifdef PLAYDEMOLIKEORIGINAL
    #define DEMOCHOOSE_ORIG_SDL(orig, sdl) ((demorecord || demoplayback) ? (orig) : (sdl))
    #define DEMOCOND_ORIG                  (demorecord || demoplayback)
    #define DEMOIF_SDL                     if(DEMOCOND_SDL)
#else
    #define DEMOCHOOSE_ORIG_SDL(orig, sdl) (sdl)
    #define DEMOCOND_ORIG                  false
    #define DEMOIF_SDL
#endif
#define DEMOCOND_SDL                   (!DEMOCOND_ORIG)

#define GetTicks() ((SDL_GetTicks()*7)/100)

#define ISPOINTER(x) ((((uintptr_t)(x)) & ~0xffff) != 0)

#define CHECKMALLOCRESULT(x) if(!(x)) Quit("Out of memory at %s:%i", __FILE__, __LINE__)

#ifdef _WIN32
    #define strcasecmp stricmp
    #define strncasecmp strnicmp
    #define snprintf _snprintf
#else
    static inline char* itoa(int value, char* string, int radix)
    {
	    sprintf(string, "%d", value);
	    return string;
    }

    static inline char* ltoa(long value, char* string, int radix)
    {
	    sprintf(string, "%ld", value);
	    return string;
    }
#endif

#define lengthof(x) (sizeof(x) / sizeof(*(x)))
#define endof(x)    ((x) + lengthof(x))

static inline word READWORD(byte *&ptr)
{
    word val = ptr[0] | ptr[1] << 8;
    ptr += 2;
    return val;
}

static inline longword READLONGWORD(byte *&ptr)
{
    longword val = ptr[0] | ptr[1] << 8 | ptr[2] << 16 | ptr[3] << 24;
    ptr += 4;
    return val;
}

#define COUNT_ARRAY(a) (sizeof(a) / sizeof((a)[0]))

/*
=============================================================================

                           FEATURE DEFINITIONS

=============================================================================
*/

#ifdef USE_FEATUREFLAGS
    // The currently available feature flags
    #define FF_STARSKY      0x0001
    #define FF_PARALLAXSKY  0x0002
    #define FF_CLOUDSKY     0x0004
    #define FF_RAIN         0x0010
    #define FF_SNOW         0x0020

    // The ffData... variables contain the 16-bit values of the according corners of the current level.
    // The corners are overwritten with adjacent tiles after initialization in SetupGameLevel
    // to avoid interpretation as e.g. doors.
    extern int ffDataTopLeft, ffDataTopRight, ffDataBottomLeft, ffDataBottomRight;

    /*************************************************************
     * Current usage of ffData... variables:
     * ffDataTopLeft:     lower 8-bit: ShadeDefID
     * ffDataTopRight:    FeatureFlags
     * ffDataBottomLeft:  CloudSkyDefID or ParallaxStartTexture
     * ffDataBottomRight: unused
     *************************************************************/

    // The feature flags are stored as a wall in the upper right corner of each level
    static inline word GetFeatureFlags()
    {
        return ffDataTopRight;
    }

#endif

#ifdef USE_FLOORCEILINGTEX
    void DrawFloorAndCeiling(byte *vbuf, unsigned vbufPitch, int min_wallheight);
#endif

#ifdef USE_PARALLAX
    void DrawParallax(byte *vbuf, unsigned vbufPitch);
#endif

#ifdef USE_DIR3DSPR
    void Scale3DShape(byte *vbuf, unsigned vbufPitch, statobj_t *ob);
#endif

/*
=============================================================================

                             ID_LWMP DEFINITIONS

=============================================================================
*/

#define vx LWMP_GetVirtualCoordX
#define vy LWMP_GetVirtualCoordY
#define vw LWMP_GetVirtualCoordW
#define vh LWMP_GetVirtualCoordH

#define sb(stmt) \
do { \
    LWMP_PushMatrixStatusBar(); \
    stmt; \
    LWMP_PopMatrix(); \
} while (0)

#define ch(stmt) \
do { \
    LWMP_PushMatrixCombinedHUD(); \
    stmt; \
    LWMP_PopMatrix(); \
} while (0)

bool LWMP_ObjectIsGibActor(objtype *ob);

void LWMP_GibPreKillActor(objtype *ob, objtype *attacker,
    bool forceRocketGib = false);

int LWMP_GibRemapShape(objtype *ob, int shapenum);

/*
=============================================================================

                             ID_LWEX DEFINITIONS

=============================================================================
*/

doorobj_t *LWEX_GetDoor(vec2i_t pos);

/*
=============================================================================

                         COOP DIFFICULTY DEFINITIONS

=============================================================================
*/


namespace CoopDifficulty
{
    void reset(void);

    void spawnStand (enemy_t which, int tilex, int tiley, int dir);

    void getFreeSpots(int tilex, int tiley,
        std::vector<lwlib::Point2i> &spots);
}


/*
============================================================================

                            TANK DEFINITIONS

============================================================================
*/

namespace Tank
{
    bool objIsPassenger(objtype *ob);

    bool objIsDriver(objtype *ob);

    bool objIsGunner(objtype *ob);

    void controlMovement(objtype *ob);

    void spawn(int tilex, int tiley);

    void die(objtype *ob);

    void test(void);

    bool checkType(objtype *ob);

    bool driverExists(void);

    bool checkUse(objtype *&ob);

    void use(objtype *ob);

    short &ammo(void);

    short displayAmmo(void);

    weapontype weapon(void);

    void reset(void);

    void exit(bool die);

    void checkWeaponChange(void);

    fixed camZ(void);

    short viewAngle(objtype *ob);

    int weaponShape(void);

    void addHitObj(objtype *hitObj);

    bool canSpawn(void);

    objtype *getDriverObj(void);
}


/*
============================================================================

                            MG42 DEFINITIONS

============================================================================
*/

namespace Mg42
{
    bool objIsPassenger(objtype *ob);

    void controlMovement(objtype *ob);

    void spawn(int tilex, int tiley);

    void test(void);

    bool checkUse(objtype *&ob);

    void use(objtype *ob);

    short &ammo(void);

    short displayAmmo(void);

    weapontype weapon(void);

    void reset(void);

    void exit(bool die);

    fixed camZ(void);

    bool canSpawn(void);
}


/*
============================================================================

                        INSTAGIB MODE DEFINITIONS

============================================================================
*/

namespace InstagibMode
{
    bool enabled(void);

    void remapStatic(int &type);
}


/*
============================================================================

                        DEFUSE BOMB DEFINITIONS

============================================================================
*/

namespace DefuseBomb
{
    void spawn(int tilex, int tiley);

    void test(void);
}


/*
============================================================================

                          DEFUSE MODE DEFINITIONS

============================================================================
*/

namespace DefuseMode
{
    void reset(void);

    bool enabled(void);

    bool &dispTimer(void);

    void drawTimeLeft(void);
}


/*
============================================================================

                          VAMPIRE MODE DEFINITIONS

============================================================================
*/

namespace VampireMode
{
    void reset(void);

    bool enabled(void);

    bool canFeed(void);

    void drawBloodBar(void);

    void drain(void);

    void feed(void);

    bool canDrinkBlood(void);

    void drinkBlood(int hp = 10);

    void remapShape(wl_stat_t itemnumber, short &shapenum);

    void checkUse(statobj_t *statptr);
}


/*
============================================================================

                            CTF MODE DEFINITIONS

============================================================================
*/

namespace CtfMode
{
    bool enabled(void);

    int limit(void);

    void drawTimeLeft(void);
}


/*
============================================================================

                            CTF FLAG DEFINITIONS

============================================================================
*/

namespace CtfFlag
{
    void reset(void);

    objtype *spawn(void);

    bool objIsCarrier(objtype *playerObj);

    bool drop(void);

    bool droppedSecs(int &secs);
}


/*
============================================================================

                        HARVESTER MODE DEFINITIONS

============================================================================
*/

namespace HarvesterMode
{
    bool enabled(void);

    void reset(void);

    void drawTimeLeft(void);

    void spawnPillar(int tilex, int tiley);

    void poll(void);

    void enemyKilled(objtype *ob);
}


/*
============================================================================

                         BJ MUTANT MODE DEFINITIONS

============================================================================
*/

namespace BjMutantMode
{
    bool enabled(void);

    void replaceWeap(weapontype &wp);

    void scaleHp(short &hp);

    void scaleAmmo(int &ammo);
}


/*
============================================================================

                         RAMPAGE MODE DEFINITIONS

============================================================================
*/

namespace RampageMode
{
    bool enabled(void);

    namespace HitObj
    {
        typedef std::vector<objtype *> Vec;

        void reset(Vec *l);

        void next(objtype *ob);
    }

    namespace Player
    {
        void drainAmmo(void);

        void clipMove(int32_t xmove, int32_t ymove);

        void drawRageBar(void);

        void resistDamage(int &points);
    }

    namespace Enemy
    {
        void die(objtype *ob);
    }

    void resetLaunch(objtype *ob);

    void launch(objtype *ob);

    void enemyKilled(objtype *ob);

    void remapStatic(int &type);
}


/*
============================================================================

                           ZOMBIE MODE DEFINITIONS

============================================================================
*/

namespace ZombieMode
{
    bool enabled(void);

    void shootChance(objtype *ob, int &chance);

    void bite(objtype *ob);

    void rest(objtype *ob);

    bool fakeKill(objtype *ob);

    bool wantsRest(objtype *ob);

    void scaleHp(short &hp);

    void scaleSpeed(int32_t &speed);

    void scaleAmmo(int &ammo);

    void setShade(int &shade);

    bool enemySightSound(objtype *ob, soundnames &snd);

    bool enemyDieSound(objtype *ob, soundnames &snd);

    void remapShapeNum(int &shapenum);
}


/*
============================================================================

                    ZOMBIE HARVESTER MODE DEFINITIONS

============================================================================
*/

namespace ZombieHarvesterMode
{
    bool enabled(void);

    void drawTimeLeft(void);

    bool wasAlive(objtype *ob);

    void spawnPillar(int tilex, int tiley);

    void reset(void);

    void poll(void);

    void enemyKilled(objtype *ob);

    void shootChance(objtype *ob, int &chance);

    void bite(objtype *ob);

    void die(objtype *ob);

    bool enemySightSound(objtype *ob, soundnames &snd);

    bool enemyDieSound(objtype *ob, soundnames &snd);

    void remapShapeNum(objtype *ob, int &shapenum);

    void fakeKill(objtype *ob);

    namespace Harvester
    {
        void reset(void);

        void drawTimeLeft(void);

        void spawnPillar(int tilex, int tiley);

        void poll(void);

        void enemyKilled(objtype *ob);

        void spawnZombies(void);

        void clearCaptured(void);
    }

    namespace Zombie
    {
        void shootChance(objtype *ob, int &chance);

        void bite(objtype *ob);

        void rest(objtype *ob);

        void scaleHp(short &hp);

        void scaleSpeed(int32_t &speed);

        void setShade(int &shade);

        bool enemySightSound(objtype *ob, soundnames &snd);

        bool enemyDieSound(objtype *ob, soundnames &snd);

        void remapShapeNum(int &shapenum);

        bool &wasAlive(objtype *ob);

        void fakeKill(objtype *ob);
    }
}


/*
============================================================================

                     INFINITE AMMO MODE DEFINITIONS

============================================================================
*/

namespace InfiniteAmmoMode
{
    bool enabled(void);
}


/*
============================================================================

                     ALL WEAPONS MODE DEFINITIONS

============================================================================
*/

namespace AllWeaponsMode
{
    bool enabled(void);
}


/*
============================================================================

                     INFINITE LIVES MODE DEFINITIONS

============================================================================
*/

namespace InfiniteLivesMode
{
    bool enabled(void);
}


/*
============================================================================

                           ENEMY DEFINITIONS

============================================================================
*/

namespace Enemy
{
    void dropAmmo(objtype *ob);

    void die(objtype *ob);

    soundnames sightSound(objtype *ob);

    soundnames dieSound(objtype *ob);
}


/*
============================================================================

                                 OBJECT

============================================================================
*/

namespace Object
{
    const lwlib::Point2f getPos(objtype *ob);

    void setPos(objtype *ob, const lwlib::Point2f pos);
}


/*
============================================================================

                     SPAWN SPECIAL OBJECTS DEFINITIONS

============================================================================
*/

namespace SpawnSpecialObjects
{
    void reset(void);

    void enemyAt(int tilex, int tiley, int hp, int areanumber);

    void go(void);
}


/*
============================================================================

                           WL_MENU DEFINITIONS

============================================================================
*/

namespace GameModeMenu
{
    void draw(void);

    bool getSelection(GameMode::e &mode);

    namespace Page1
    {
        void draw(void);

        bool getSelection(GameMode::e &mode);
    }

    namespace Page2
    {
        void draw(void);

        bool getSelection(GameMode::e &mode);
    }
}

#endif
