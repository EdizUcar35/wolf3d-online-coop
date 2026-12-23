// lw_netsock.h - minimal UDP socket layer for lw_net.cpp.
//
// Kept apart from the game code because the Windows socket headers clash
// with the game's own types (byte, boolean) and struct packing.

#ifndef LW_NETSOCK_H
#define LW_NETSOCK_H

#include <stdint.h>

struct NetAddr
{
    uint8_t ip[4];          // IPv4, in order (1.2.3.4 -> {1,2,3,4})
    uint16_t port;
};

bool NS_Open (int port);                // non-blocking UDP socket on port
void NS_Close (void);
// > 0: bytes received, 0: nothing waiting, < 0: error
int  NS_Recv (uint8_t *buf, int size, NetAddr *from);
void NS_Send (const uint8_t *buf, int len, const NetAddr &to);
// "1.2.3.4", "1.2.3.4:5" or "name:5"; defPort if no port is given
bool NS_Resolve (const char *text, int defPort, NetAddr &out);
const char *NS_AddrStr (const NetAddr &a);  // "1.2.3.4:5" (static buffer)
bool NS_Same (const NetAddr &a, const NetAddr &b);

#endif
