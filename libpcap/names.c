// Network database subset used by libpcap's expression compiler and tcpdump.
// SPDX-License-Identifier: BSD-2-Clause
#include <arpa/inet.h>
#include <netdb.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

static const struct service { const char *name; unsigned port, proto; } services[] = {
    {"ftp", 21, 6}, {"ssh", 22, 6}, {"telnet", 23, 6}, {"smtp", 25, 6},
    {"domain", 53, 6}, {"domain", 53, 17}, {"bootps", 67, 17}, {"bootpc", 68, 17},
    {"tftp", 69, 17}, {"http", 80, 6}, {"pop3", 110, 6}, {"ntp", 123, 17},
    {"imap", 143, 6}, {"snmp", 161, 17}, {"https", 443, 6}, {"https", 443, 17},
    {"syslog", 514, 17}, {"imaps", 993, 6}, {"mdns", 5353, 17}, {NULL, 0, 0}
};

static size_t cursor;
void endservent(void) { cursor = 0; }
struct servent *getservent(void) {
    static struct servent entry;
    const struct service *s = &services[cursor];
    if (!s->name) return NULL;
    ++cursor;
    entry.s_name = (char *)s->name;
    entry.s_proto = s->proto == 6 ? "tcp" : "udp";
    entry.s_port = htons(s->port);
    return &entry;
}

struct netent *getnetbyname(const char *name) {
    static struct netent loop = {"loopback", NULL, AF_INET, 127};
    return !strcasecmp(name, loop.n_name) ? &loop : NULL;
}

struct protoent *getprotobyname(const char *name) {
    static struct protoent protocols[] = {
        {"icmp", NULL, 1}, {"igmp", NULL, 2}, {"tcp", NULL, 6}, {"udp", NULL, 17},
        {"ipv6", NULL, 41}, {"gre", NULL, 47}, {"esp", NULL, 50}, {"ah", NULL, 51},
        {"icmpv6", NULL, 58}, {"sctp", NULL, 132}, {NULL, NULL, 0}
    };
    for (struct protoent *p = protocols; p->p_name; ++p)
        if (!strcasecmp(name, p->p_name)) return p;
    return NULL;
}

// libpcap asks for either a host or a named service. krnl resolves host names to IPv4.
int getaddrinfo(const char *host, const char *service, const struct addrinfo *hints, struct addrinfo **result) {
    struct sockaddr_in addr = {.sin_family = AF_INET};
    if (host) {
        struct hostent *h = gethostbyname(host);
        if (!h || !h->h_addr || h->h_length != 4) return EAI_NONAME;
        memcpy(&addr.sin_addr, h->h_addr, 4);
    } else if (service) {
        if (!strcasecmp(service, "dns")) service = "domain";
        const struct service *s = services;
        while (s->name && (s->proto != (unsigned)hints->ai_protocol || strcasecmp(service, s->name))) ++s;
        if (!s->name) return EAI_SERVICE;
        addr.sin_port = htons(s->port);
    } else return EAI_NONAME;
    struct addrinfo *ai = calloc(1, sizeof(*ai) + sizeof(addr));
    if (!ai) return EAI_MEMORY;
    ai->ai_family = AF_INET;
    ai->ai_socktype = hints->ai_socktype;
    ai->ai_protocol = hints->ai_protocol;
    ai->ai_addrlen = sizeof(addr);
    ai->ai_addr = (struct sockaddr *)(ai + 1);
    memcpy(ai->ai_addr, &addr, sizeof(addr));
    *result = ai;
    return 0;
}
void freeaddrinfo(struct addrinfo *ai) { free(ai); }

// Numeric IPv6 literals in filters, including :: compression and IPv4 tails.
int krnl_pcap_pton(int af, const char *s, void *out) {
    if (af != AF_INET6) return inet_pton(af, s, out);
    uint8_t bytes[16];
    int used = 0, gap = -1;
    if (*s == ':') {
        if (s[1] != ':') return 0;
        gap = 0;
        s += 2;
    }
    while (*s) {
        if (used == 16) return 0;
        const char *start = s;
        unsigned value = 0;
        while (*s && *s != ':' && *s != '.') {
            unsigned c = *s++;
            if (s - start > 4) return 0;
            if (c >= '0' && c <= '9') c -= '0';
            else if ((c | 32) >= 'a' && (c | 32) <= 'f') c = (c | 32) - 'a' + 10;
            else return 0;
            value = value * 16 + c;
        }
        if (s == start) return 0;
        if (*s == '.') {
            struct in_addr v4;
            if (used > 12 || inet_pton(AF_INET, start, &v4) != 1) return 0;
            memcpy(bytes + used, &v4, 4);
            used += 4;
            break;
        }
        bytes[used++] = value >> 8;
        bytes[used++] = value;
        if (!*s) break;
        if (!*++s) return 0;
        if (*s == ':') {
            if (gap >= 0) return 0;
            gap = used;
            ++s;
        }
    }
    if (gap >= 0) {
        if (used == 16) return 0;
        memmove(bytes + gap + 16 - used, bytes + gap, used - gap);
        memset(bytes + gap, 0, 16 - used);
    } else if (used != 16) return 0;
    memcpy(out, bytes, 16);
    return 1;
}
