// lw_netsock.cpp - minimal UDP socket layer (Winsock / BSD sockets).

#include "lw_netsock.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
    #undef DATADIR              // the build defines it; clashes with objidl.h
    #define WIN32_LEAN_AND_MEAN
    #include <winsock2.h>
    #include <ws2tcpip.h>
    typedef int socklen_t;
    #define NS_CLOSESOCK closesocket
    static bool WouldBlock (void)
    {
        int e = WSAGetLastError ();
        return e == WSAEWOULDBLOCK || e == WSAECONNRESET;
    }
#else
    #include <sys/types.h>
    #include <sys/socket.h>
    #include <netinet/in.h>
    #include <arpa/inet.h>
    #include <netdb.h>
    #include <fcntl.h>
    #include <unistd.h>
    #include <errno.h>
    typedef int SOCKET;
    #define INVALID_SOCKET (-1)
    #define NS_CLOSESOCK close
    static bool WouldBlock (void)
    {
        return errno == EAGAIN || errno == EWOULDBLOCK || errno == ECONNREFUSED;
    }
#endif

static SOCKET sock = INVALID_SOCKET;

static bool StartNet (void)
{
#ifdef _WIN32
    static bool started = false;
    if (!started)
    {
        WSADATA wsa;
        if (WSAStartup (MAKEWORD (2, 2), &wsa) != 0)
            return false;
        started = true;
    }
#endif
    return true;
}

static void ToSock (const NetAddr &a, sockaddr_in &s)
{
    memset (&s, 0, sizeof (s));
    s.sin_family = AF_INET;
    memcpy (&s.sin_addr, a.ip, 4);
    s.sin_port = htons (a.port);
}

static void FromSock (const sockaddr_in &s, NetAddr &a)
{
    memcpy (a.ip, &s.sin_addr, 4);
    a.port = ntohs (s.sin_port);
}

bool NS_Open (int port)
{
    if (!StartNet ())
        return false;
    sock = socket (AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (sock == INVALID_SOCKET)
        return false;
    sockaddr_in a;
    memset (&a, 0, sizeof (a));
    a.sin_family = AF_INET;
    a.sin_addr.s_addr = htonl (INADDR_ANY);
    a.sin_port = htons ((uint16_t) port);
    if (bind (sock, (sockaddr *) &a, sizeof (a)) != 0)
    {
        NS_CLOSESOCK (sock);
        sock = INVALID_SOCKET;
        return false;
    }
#ifdef _WIN32
    u_long nb = 1;
    ioctlsocket (sock, FIONBIO, &nb);
    // do not turn ICMP "port unreachable" into socket errors
    BOOL off = FALSE;
    DWORD ret = 0;
    WSAIoctl (sock, _WSAIOW (IOC_VENDOR, 12), &off, sizeof (off), NULL, 0,
        &ret, NULL, NULL);
#else
    fcntl (sock, F_SETFL, fcntl (sock, F_GETFL) | O_NONBLOCK);
#endif
    return true;
}

void NS_Close (void)
{
    if (sock != INVALID_SOCKET)
        NS_CLOSESOCK (sock);
    sock = INVALID_SOCKET;
}

int NS_Recv (uint8_t *buf, int size, NetAddr *from)
{
    sockaddr_in s;
    socklen_t len = sizeof (s);
    int n = recvfrom (sock, (char *) buf, size, 0, (sockaddr *) &s, &len);
    if (n < 0)
        return WouldBlock () ? 0 : -1;
    if (from)
        FromSock (s, *from);
    return n;
}

void NS_Send (const uint8_t *buf, int len, const NetAddr &to)
{
    sockaddr_in s;
    ToSock (to, s);
    sendto (sock, (const char *) buf, len, 0, (const sockaddr *) &s, sizeof (s));
}

bool NS_Resolve (const char *text, int defPort, NetAddr &out)
{
    char host[256];
    snprintf (host, sizeof (host), "%s", text);
    // tolerate spaces pasted around the code
    char *h = host;
    while (*h == ' ' || *h == '\t')
        h++;
    for (char *e = h + strlen (h); e > h && (e[-1] == ' ' || e[-1] == '\t' ||
        e[-1] == '\r' || e[-1] == '\n'); )
        *--e = 0;
    int p = defPort;
    char *c = strrchr (h, ':');
    if (c)
    {
        *c = 0;
        p = atoi (c + 1);
    }
    if (!*h || p <= 0 || p > 65535)
        return false;
    addrinfo hints, *res = NULL;
    memset (&hints, 0, sizeof (hints));
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_DGRAM;
    if (!StartNet ())
        return false;
    if (getaddrinfo (h, NULL, &hints, &res) != 0 || !res)
        return false;
    sockaddr_in s;
    memcpy (&s, res->ai_addr, sizeof (s));
    freeaddrinfo (res);
    FromSock (s, out);
    out.port = (uint16_t) p;
    return true;
}

const char *NS_AddrStr (const NetAddr &a)
{
    static char s[32];
    snprintf (s, sizeof (s), "%d.%d.%d.%d:%d", a.ip[0], a.ip[1], a.ip[2],
        a.ip[3], a.port);
    return s;
}

bool NS_Same (const NetAddr &a, const NetAddr &b)
{
    return !memcmp (a.ip, b.ip, 4) && a.port == b.port;
}
