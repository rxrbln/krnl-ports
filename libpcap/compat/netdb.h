// SPDX-License-Identifier: BSD-2-Clause
#pragma once
#include_next <netdb.h>
#include <netinet/in.h>
// Keep this private subset out of the application namespace.
#define getaddrinfo krnl_pcap_getaddrinfo
#define freeaddrinfo krnl_pcap_freeaddrinfo
#define getnetbyname krnl_pcap_getnetbyname
#define getprotobyname krnl_pcap_getprotobyname
#define getservent krnl_pcap_getservent
#define endservent krnl_pcap_endservent
#define EAI_NONAME -2
#define EAI_SERVICE -8
#define EAI_MEMORY -10
#define EAI_SYSTEM -11
struct addrinfo {
    int ai_flags, ai_family, ai_socktype, ai_protocol;
    socklen_t ai_addrlen;
    struct sockaddr *ai_addr;
    char *ai_canonname;
    struct addrinfo *ai_next;
};
struct servent { char *s_name; char **s_aliases; int s_port; char *s_proto; };
struct netent { char *n_name; char **n_aliases; int n_addrtype; uint32_t n_net; };
struct protoent { char *p_name; char **p_aliases; int p_proto; };
struct netent *getnetbyname(const char *);
struct protoent *getprotobyname(const char *);
struct servent *getservent(void);
void endservent(void);
int getaddrinfo(const char *, const char *, const struct addrinfo *, struct addrinfo **);
void freeaddrinfo(struct addrinfo *);
