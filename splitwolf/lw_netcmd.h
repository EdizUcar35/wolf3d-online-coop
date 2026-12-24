// lw_netcmd.h - one player's input for one frame, as sent over the network.
//
// Netplay is lockstep: each machine sends its local players' commands for a
// frame and simulates the frame once it has everybody's. A command holds
// exactly what the game reads from the input devices: turning and moving
// for the whole frame, and the button states.
//
// Wire format (8 bytes, little endian):
//   int16 turn   controlx for the frame
//   int16 move   controly for the frame
//   uint32 buttons  bits 0..NUMBUTTONS-1 = buttonstate[], bit 24/25 = the
//                   Weltuntergang weapon slot keys 5 and 6
//
// The game itself is unchanged: PollControls fills controlx/controly and
// buttonstate as before; NetCmd_Capture reads them back into a command and
// NetCmd_Apply writes a (remote) command into them.

#ifndef LW_NETCMD_H
#define LW_NETCMD_H

#define NETCMD_BYTES        8
// not a button: "the games went out of sync, resync after this frame"
// (lw_net.cpp; either player can set it, both act on it at the same frame)
#define NETCMD_RESYNC       (1u << 30)

struct NetCmd
{
    int16_t  turn;
    int16_t  move;
    uint32_t buttons;
};

// for the active player (LWMP instance)
NetCmd  NetCmd_Capture (void);
void    NetCmd_Apply (const NetCmd &cmd);

void    NetCmd_Pack (const NetCmd &cmd, uint8_t out[NETCMD_BYTES]);
NetCmd  NetCmd_Unpack (const uint8_t in[NETCMD_BYTES]);

#endif
