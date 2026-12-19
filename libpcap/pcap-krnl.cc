// Passive krnl /net capture backend for libpcap.
// SPDX-License-Identifier: BSD-2-Clause
#include <abi/capture.h>
#include <common/ring_client.h>
#include <errno.h>
#include <fcntl.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <netinet/in.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#define restrict __restrict
#include "pcap-int.h"
#undef restrict

namespace {

// libpcap zeroes this storage and owns both the handle and its packet buffer.
struct State {
    abi::CaptureHeader header;
    size_t used;
    bool invalid;
    uint64_t epoch_us;
    pcap_stat stats;
};
struct Handle { pcap_t p; State state; };

int failure(pcap_t* p, const char* reason) {
    snprintf(p->errbuf, PCAP_ERRBUF_SIZE, "%s: %s", p->opt.device, reason);
    return PCAP_ERROR;
}

uint64_t clock_us(int id) {
    timespec t{};
    clock_gettime(id, &t);
    return static_cast<uint64_t>(t.tv_sec) * 1000000 + t.tv_nsec / 1000;
}

// Never read past the packet being delivered. poll(pcap_get_selectable_fd()) must
// still see the next packet. Keep partial records across timeouts and breakloop.
int receive(pcap_t* p, int, pcap_handler callback, u_char* user) {
    auto& state = *static_cast<State*>(p->priv);
    if (state.invalid) return failure(p, "invalid capture header");
    auto& h = state.header;
    const uint64_t deadline = p->opt.timeout > 0 ?
        clock_us(CLOCK_MONOTONIC) + static_cast<uint64_t>(p->opt.timeout) * 1000 : 0;
    for (;;) {
        if (p->break_loop) {
            p->break_loop = 0;
            return PCAP_ERROR_BREAK;
        }
        const bool header = state.used < sizeof(h);
        const size_t offset = header ? state.used : state.used - sizeof(h);
        uint8_t* dest = header ? reinterpret_cast<uint8_t*>(&h) : p->buffer;
        const ssize_t n = read(p->fd, dest + offset, (header ? sizeof(h) : h.captured) - offset);
        if (n < 0) {
            if (errno == EINTR) continue;
            if (errno != EAGAIN) return failure(p, strerror(errno));
            if (p->opt.nonblock) return 0;
            int ms = 100; // periodically observe breakloop even without traffic
            if (deadline) {
                const uint64_t now = clock_us(CLOCK_MONOTONIC);
                if (now >= deadline) return 0;
                if (deadline - now < 100000) ms = (static_cast<unsigned>(deadline - now) + 999) / 1000;
            }
            pollfd fd{p->fd, POLLIN, 0};
            if (poll(&fd, 1, ms) < 0 && errno != EINTR) return failure(p, strerror(errno));
            continue;
        }
        if (n == 0) return failure(p, "interface detached");
        state.used += n;
        if (state.used < sizeof(h)) continue;
        const auto link = p->linktype == DLT_RAW ? abi::CaptureLink::kRawIp : abi::CaptureLink::kEthernet;
        if (h.version != 1 || h.link != link || h.captured > p->bufsize || h.captured > h.original) {
            state.invalid = true;
            return failure(p, "invalid capture header");
        }
        if (state.used == sizeof(h) + h.captured) break;
    }

    state.used = 0;
    ++state.stats.ps_recv;
    state.stats.ps_drop = h.dropped;
    if ((p->direction == PCAP_D_IN && h.direction == abi::CaptureDirection::kTx) ||
        (p->direction == PCAP_D_OUT && h.direction == abi::CaptureDirection::kRx)) return 0;

    // Evaluate the BPF program before shortening the delivered packet for -s.
    unsigned caplen = h.captured;
    if (p->fcode.bf_insns) {
        const unsigned keep = pcapint_filter(p->fcode.bf_insns, p->fcode.bf_len, p->buffer, h.original, h.captured);
        if (!keep) return 0;
        if (caplen > keep) caplen = keep;
    }
    if (caplen > static_cast<unsigned>(p->snapshot)) caplen = p->snapshot;
    pcap_pkthdr packet{};
    uint32_t us;
    packet.ts.tv_sec = abi::divmod_u64_u32(state.epoch_us + h.timestamp_us, 1000000, &us);
    packet.ts.tv_usec = us;
    packet.len = h.original;
    packet.caplen = caplen;
    callback(user, &packet, p->buffer);
    return 1;
}

int activate(pcap_t* p) {
    if (p->opt.rfmon) return PCAP_ERROR_RFMON_NOTSUP;
    const char* name = p->opt.device;
    if (!*name || strchr(name, '/') || strlen(name) >= IFNAMSIZ) return PCAP_ERROR_NO_SUCH_DEVICE;
    char path[IFNAMSIZ + 16];
    snprintf(path, sizeof(path), "/net/%s/capture", name);
    abi::IoRing ring;
    usr::ring_init(ring);
    int fd = usr::p9_open(ring, path, abi::kOpenRead | (p->opt.promisc ? abi::kOpenWrite : 0u));
    if (fd == abi::kErrPerm) return PCAP_ERROR_PERM_DENIED;
    if (fd == abi::kErrNoEnt) return PCAP_ERROR_NO_SUCH_DEVICE;
    if (fd < 0) return failure(p, fd == abi::kErrBusy ? "capture limit reached" : "cannot open capture");
    if (fcntl(fd, F_SETFL, O_NONBLOCK) < 0) {
        close(fd);
        return failure(p, "cannot enable nonblocking reads");
    }
    p->bufsize = 65535;
    p->buffer = static_cast<u_char*>(malloc(p->bufsize));
    if (!p->buffer) {
        close(fd);
        return failure(p, "out of memory");
    }
    int status = 0;
    if (p->opt.promisc && write(fd, "promisc on", 10) != 10) {
        if (errno != ENOSYS) {
            free(p->buffer);
            p->buffer = nullptr;
            close(fd);
            return failure(p, "cannot enable promiscuous mode");
        }
        status = PCAP_WARNING_PROMISC_NOTSUP;
    }
    if (p->snapshot <= 0 || p->snapshot > 65535) p->snapshot = 65535;
    const uint64_t wall = clock_us(CLOCK_REALTIME), mono = clock_us(CLOCK_MONOTONIC);
    static_cast<State*>(p->priv)->epoch_us = wall > mono ? wall - mono : 0;
    p->fd = p->selectable_fd = fd;
    p->linktype = !strcmp(name, "lo") ? DLT_RAW : DLT_EN10MB;
    p->read_op = receive;
    p->setfilter_op = pcapint_install_bpf_program;
    p->set_datalink_op = nullptr;
    p->setdirection_op = [](pcap_t* q, pcap_direction_t d) { q->direction = d; return 0; };
    p->getnonblock_op = [](pcap_t* q) { return q->opt.nonblock; };
    p->setnonblock_op = [](pcap_t* q, int on) { q->opt.nonblock = !!on; return 0; };
    p->stats_op = [](pcap_t* q, pcap_stat* stats) { *stats = static_cast<State*>(q->priv)->stats; return 0; };
    p->inject_op = [](pcap_t* q, const void*, int) { return failure(q, "capture is read-only"); };
    return status;
}

} // namespace

pcap_t* pcapint_create_interface(const char*, char* err) {
    pcap_t* p = pcapint_create_common(err, sizeof(Handle), offsetof(Handle, state));
    if (p) p->activate_op = activate;
    return p;
}

const char* pcap_lib_version() {
    return PCAP_VERSION_STRING_WITH_ADDITIONAL_INFO("krnl /net");
}

int pcapint_platform_finddevs(pcap_if_list_t* list, char* err) {
    // getifaddrs currently only returns interfaces that have IPv4 addresses.
    FILE* f = fopen("/net/interfaces", "r");
    if (!f) {
        snprintf(err, PCAP_ERRBUF_SIZE, "cannot read /net/interfaces");
        return -1;
    }
    char line[512];
    while (fgets(line, sizeof(line), f)) {
        const size_t n = strcspn(line, " ");
        if (!n || n >= IFNAMSIZ || !line[n]) continue;
        line[n] = 0;
        const char* info = line + n + 1;
        unsigned flags = !strcmp(line, "lo") ? PCAP_IF_LOOPBACK : 0;
        if (strstr(info, " up ")) flags |= PCAP_IF_UP;
        if (!strstr(info, " no link")) flags |= PCAP_IF_RUNNING;
        if (!strncmp(info, "wifi ", 5)) flags |= PCAP_IF_WIRELESS;
        if (!pcapint_add_dev(list, line, flags, nullptr, err)) {
            fclose(f);
            return -1;
        }
    }
    fclose(f);
    ifaddrs* addresses;
    if (getifaddrs(&addresses)) return 0;
    int rc = 0;
    for (auto* a = addresses; a; a = a->ifa_next) {
        auto* dev = pcapint_find_dev(list, a->ifa_name);
        if (!dev || !a->ifa_addr || a->ifa_addr->sa_family != AF_INET) continue;
        constexpr size_t size = sizeof(sockaddr_in);
        rc = pcapint_add_addr_to_dev(dev, a->ifa_addr, size, a->ifa_netmask, size,
                                     a->ifa_broadaddr, size, nullptr, 0, err);
        if (rc < 0) break;
    }
    freeifaddrs(addresses);
    return rc;
}

int pcap_lookupnet(const char* name, bpf_u_int32* net, bpf_u_int32* mask, char* err) {
    ifaddrs* addresses;
    if (name && !getifaddrs(&addresses)) {
        for (auto* a = addresses; a; a = a->ifa_next) {
            if (strcmp(name, a->ifa_name) || !a->ifa_addr || !a->ifa_netmask || a->ifa_addr->sa_family != AF_INET) continue;
            *mask = reinterpret_cast<sockaddr_in*>(a->ifa_netmask)->sin_addr.s_addr;
            *net = reinterpret_cast<sockaddr_in*>(a->ifa_addr)->sin_addr.s_addr & *mask;
            freeifaddrs(addresses);
            return 0;
        }
        freeifaddrs(addresses);
    }
    snprintf(err, PCAP_ERRBUF_SIZE, "interface has no IPv4 address");
    return PCAP_ERROR;
}

FILE* pcapint_charset_fopen(const char* path, const char* mode) {
    if (mode[0] == 'r') return fopen(path, mode);
    // libc fopen creates 0644 files. Request owner-only permissions for new traces.
    abi::IoRing ring;
    usr::ring_init(ring);
    const unsigned flags = mode[0] == 'a' ? abi::kOpenAppend | abi::kOpenRead : abi::kOpenTrunc;
    int fd = usr::p9_open(ring, path, abi::kOpenCreate | abi::kOpenWrite | flags |
                                   abi::kCreateMode | (0600u << abi::kCreateModeShift));
    if (fd < 0) {
        errno = fd == abi::kErrPerm ? EACCES : EIO;
        return nullptr;
    }
    FILE* f = fdopen(fd, mode);
    if (!f) close(fd);
    return f;
}
