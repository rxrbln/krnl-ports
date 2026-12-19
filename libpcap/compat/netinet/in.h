// SPDX-License-Identifier: BSD-2-Clause
#pragma once
#include_next <netinet/in.h>
#define PF_UNSPEC AF_UNSPEC
#define INET6_ADDRSTRLEN 46
struct in6_addr { uint8_t s6_addr[16]; };
struct sockaddr_in6 {
    sa_family_t sin6_family;
    in_port_t sin6_port;
    uint32_t sin6_flowinfo;
    struct in6_addr sin6_addr;
    uint32_t sin6_scope_id;
};
#define IPPROTO_NONE 59
#define IN_CLASSA_NET 0xff000000U
#define IN_CLASSB_NET 0xffff0000U
#define IN_CLASSC_NET 0xffffff00U
#define IN_CLASSA(i) (((i) & 0x80000000U) == 0)
#define IN_CLASSB(i) (((i) & 0xc0000000U) == 0x80000000U)
#define IN_CLASSC(i) (((i) & 0xe0000000U) == 0xc0000000U)
