// SPDX-License-Identifier: GPL-2.0-only
// Linux ABI for the offline STK build only. In particular, ENet probes
// both address families on startup and can run without either one.
#include <arpa/inet.h>
#include <errno.h>
#include <net/if.h>
#include <netdb.h>
#include <resolv.h>
#include <sys/socket.h>

const struct in6_addr in6addr_any = IN6ADDR_ANY_INIT;

static int offline(void)
{
    errno = ENETDOWN;
    return -1;
}

int stk_socket(int domain, int type, int protocol)
{
    errno = EAFNOSUPPORT;
    return -1;
}

ssize_t recvmsg(int fd, struct msghdr *msg, int flags) { return offline(); }
ssize_t sendmsg(int fd, const struct msghdr *msg, int flags) { return offline(); }
unsigned if_nametoindex(const char *name)
{
    errno = ENODEV;
    return 0;
}

int getaddrinfo(const char *node, const char *service,
                const struct addrinfo *hints, struct addrinfo **res)
{
    *res = NULL;
    errno = ENETDOWN;
    return EAI_SYSTEM;
}
void freeaddrinfo(struct addrinfo *res) {}
const char *gai_strerror(int code) { return "Networking unavailable in offline build"; }
int res_query(const char *name, int cls, int type, unsigned char *out, int len)
{
    return offline();
}
int dn_skipname(const unsigned char *p, const unsigned char *end) { return offline(); }
int ns_name_uncompress(const unsigned char *msg, const unsigned char *end,
                       const unsigned char *src, char *dst, size_t size) { return offline(); }
unsigned ns_get16(const unsigned char *p)
{
    return ((unsigned)p[0] << 8) | p[1];
}
int ns_initparse(const unsigned char *msg, int size, ns_msg *handle) { return offline(); }
int ns_parserr(ns_msg *handle, ns_sect section, int index, ns_rr *rr) { return offline(); }
