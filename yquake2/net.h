// SPDX-License-Identifier: GPL-2.0-only
// Private to Yamagi's network.c. krnl libc has IPv4 sockets and host lookup,
// but no addrinfo interface. IPv6 requests fail before opening a socket.
#pragma once
#include <arpa/inet.h>
#include <netdb.h>
#include <stdlib.h>
#include <string.h>

struct in6_addr { unsigned char s6_addr[16]; };
struct sockaddr_in6 {
    sa_family_t sin6_family;
    in_port_t sin6_port;
    uint32_t sin6_flowinfo;
    struct in6_addr sin6_addr;
    uint32_t sin6_scope_id;
};
struct ipv6_mreq { struct in6_addr ipv6mr_multiaddr; unsigned ipv6mr_interface; };
#define IPPROTO_IPV6 41
#define IPV6_MULTICAST_IF 17
#define IPV6_JOIN_GROUP 20
#define IN6_IS_ADDR_V4MAPPED(a) (!memcmp((a)->s6_addr, (unsigned char[12]){[10]=255,[11]=255}, 12))
#define IN6_IS_ADDR_LINKLOCAL(a) ((a)->s6_addr[0] == 0xfe && ((a)->s6_addr[1] & 0xc0) == 0x80)
#define IN6_IS_ADDR_MULTICAST(a) ((a)->s6_addr[0] == 0xff)
static unsigned if_nametoindex(const char *name) { (void)name; return 0; }

#define PF_UNSPEC AF_UNSPEC
#define AI_PASSIVE 1
#define AI_NUMERICHOST 4
#define NI_NUMERICHOST 1
struct addrinfo {
    int ai_flags, ai_family, ai_socktype, ai_protocol;
    socklen_t ai_addrlen;
    struct sockaddr *ai_addr;
    struct addrinfo *ai_next;
    struct sockaddr_in addr;
};

static const char *gai_strerror(int code)
{
    switch (code) {
    case 1: return "Address family unavailable";
    case 2: return "Invalid host or port";
    default: return "Out of memory";
    }
}

static int getaddrinfo(const char *host, const char *service,
                       const struct addrinfo *hints, struct addrinfo **result)
{
    if (hints->ai_family != AF_UNSPEC && hints->ai_family != AF_INET) return 1;
    char *end;
    long port = service ? strtol(service, &end, 10) : 0;
    if (service && (end == service || *end || port < 0 || port > 65535)) return 2;
    struct hostent *he = gethostbyname(host);
    if (!he || he->h_addrtype != AF_INET) return 2;
    struct addrinfo *ai = calloc(1, sizeof(*ai));
    if (!ai) return 3;
    ai->ai_family = ai->addr.sin_family = AF_INET;
    ai->ai_socktype = hints->ai_socktype;
    ai->ai_protocol = hints->ai_protocol;
    ai->ai_addr = (struct sockaddr *)&ai->addr;
    ai->ai_addrlen = sizeof(ai->addr);
    ai->addr.sin_port = htons(port);
    memcpy(&ai->addr.sin_addr, he->h_addr, sizeof(ai->addr.sin_addr));
    *result = ai;
    return 0;
}

static void freeaddrinfo(struct addrinfo *ai) { free(ai); }

static int getnameinfo(const struct sockaddr *addr, socklen_t len, char *host,
                       socklen_t size, char *service, socklen_t slen, int flags)
{
    (void)slen;
    if (addr->sa_family != AF_INET || len < sizeof(struct sockaddr_in)) return 1;
    if (service || flags != NI_NUMERICHOST) return 2;
    const struct sockaddr_in *in = (const struct sockaddr_in *)addr;
    return inet_ntop(AF_INET, &in->sin_addr, host, size) ? 0 : 2;
}
