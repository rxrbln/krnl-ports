// SPDX-License-Identifier: GPL-2.0-only
// Only Yamagi's Unix loader and renderer discovery use these hooks.
#include "client/header/client.h"
#include "game/header/game.h"
#include "platform.h"

extern game_export_t *GetGameAPI(const game_import_t *);
extern refexport_t GetRefAPI(refimport_t);
extern refexport_t GetGL1RefAPI(refimport_t);
extern refexport_t GetGL3RefAPI(refimport_t);
extern unsigned char __yq_gl3_start[], __yq_gl3_end[];

static struct module {
    const char *name, *symbol;
    void *entry;
} modules[] = {
    {"game.so", "GetGameAPI", GetGameAPI},
    {"ref_soft.so", "GetRefAPI", GetRefAPI},
    {"ref_gl1.so", "GetRefAPI", GetGL1RefAPI},
    {"ref_gl3.so", "GetRefAPI", GetGL3RefAPI},
};

static struct module *lookup(const char *path)
{
    if (!path) return NULL;
    const char *slash = strrchr(path, '/');
    const char *name = slash ? slash + 1 : path;
    for (size_t i = 0; i < sizeof(modules) / sizeof(*modules); ++i)
        if (!strcmp(modules[i].name, name)) return &modules[i];
    return NULL;
}

int YQ_Builtin(const char *path) { return lookup(path) != NULL; }
qboolean YQ_HasRenderer(const char *path) { return YQ_Builtin(path); }

void *YQ_Open(const char *path, int flags)
{
    (void)flags;
    struct module *module = lookup(path);
    // Recreate the zero-filled storage normally supplied by a fresh dlopen.
    if (module && module->entry == GetGL3RefAPI)
        memset(__yq_gl3_start, 0, (uintptr_t)__yq_gl3_end - (uintptr_t)__yq_gl3_start);
    return module;
}

void *YQ_Symbol(void *handle, const char *symbol)
{
    struct module *module = handle;
    return module && !strcmp(module->symbol, symbol) ? module->entry : NULL;
}

int YQ_Close(void *handle) { (void)handle; return 0; }
char *YQ_Error(void) { return "Module or symbol is not linked into yquake2"; }

extern int YQ_Main(int argc, char **argv);

int main(int argc, char **argv)
{
    // No user home directory, mode switching or reported refresh rate.
    // Leave the user's options last so they override these startup settings.
    char *defaults[] = {
        "-portable", "+set", "vid_fullscreen", "0", "+set", "r_vsync", "0"
    };
    const int count = sizeof(defaults) / sizeof(*defaults);
    char *args[argc + count + 1];
    args[0] = argv[0];
    memcpy(args + 1, defaults, sizeof(defaults));
    for (int i = 1; i < argc; ++i) args[count + i] = argv[i];
    args[count + argc] = NULL;
    return YQ_Main(argc + count, args);
}
