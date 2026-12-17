// SPDX-License-Identifier: GPL-2.0-only
// Only linked into yqtest.elf. Exercise input through the krnl HID driver
// after the client receives its first valid, fully loaded level snapshot.
#include "client/header/client.h"
#include <SDL3/SDL.h>
#include <fcntl.h>
#include <unistd.h>

extern bool __real_SDL_RenderPresent(SDL_Renderer *);

extern bool __real_SDL_GL_SwapWindow(SDL_Window *);

static void inject(const char *event)
{
    int fd = open("/dev/hidctl", O_WRONLY);
    if (fd < 0 || write(fd, event, strlen(event)) != (ssize_t)strlen(event))
        Sys_Error("Cannot inject %s", event);
    close(fd);
}

static bool after_present(void)
{
    static int active;
    if (cls.state != ca_active || !cl.frame.valid || !cl.refresh_prepped) return true;

    ++active;
    if (active == 1) {
        netadr_t addr;
        if (!NET_StringToAdr("192.0.2.1:27910", &addr) || addr.type != NA_IP ||
            strcmp(NET_AdrToString(addr), "[192.0.2.1]:27910"))
            Sys_Error("IPv4 address conversion failed");
        printf("[yq2] IPv4 address conversion passed\n");
    }
    if (active == 3 || active == 25) {
        printf("[yq2] active %d server %d pos %d %d yaw %d\n", active, cl.frame.serverframe,
               cl.frame.playerstate.pmove.origin[0], cl.frame.playerstate.pmove.origin[1], (int)cl.viewangles[1]);
    }
    if (active == 4) {
        inject("sc 11"); // W down
        inject("ms 08 20 00");
    }
    if (active == 17) inject("sc 91"); // W up
    if (active == 30) Cbuf_AddText("quit\n");
    return true;
}

bool __wrap_SDL_RenderPresent(SDL_Renderer *renderer)
{
    if (!__real_SDL_RenderPresent(renderer)) Sys_Error("Present failed: %s", SDL_GetError());
    return after_present();
}

bool __wrap_SDL_GL_SwapWindow(SDL_Window *window)
{
    if (!__real_SDL_GL_SwapWindow(window)) Sys_Error("Swap failed: %s", SDL_GetError());
    return after_present();
}
