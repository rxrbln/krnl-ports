// SPDX-License-Identifier: GPL-2.0-or-later
// Quake III video and input using krnl's built-in SDL and libGL.
#include "renderer/tr_local.h"
#include "unix/linux_local.h"
#include "ui/keycodes.h"
#include <SDL.h>

static SDL_Window *window;
static SDL_GLContext context;

void (*qglMultiTexCoord2fARB)(GLenum, GLfloat, GLfloat);
void (*qglActiveTextureARB)(GLenum);
void (*qglClientActiveTextureARB)(GLenum);
void (*qglLockArraysEXT)(GLint, GLint);
void (*qglUnlockArraysEXT)(void);

void GLimp_Init(void) {
    qglLockArraysEXT = NULL;
    qglUnlockArraysEXT = NULL;
    int width, height;
    float aspect;
    if (!R_GetModeInfo(&width, &height, &aspect, r_mode->integer) || width <= 0 || height <= 0)
        ri.Error(ERR_FATAL, "Invalid r_mode %d", r_mode->integer);
    if (SDL_Init(SDL_INIT_VIDEO) < 0)
        ri.Error(ERR_FATAL, "SDL_Init: %s", SDL_GetError());

    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, r_depthbits->integer);
    SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, r_stencilbits->integer);
    SDL_GL_SetAttribute(SDL_GL_BUFFER_SIZE, r_colorbits->integer);
    window = SDL_CreateWindow("Quake III Arena", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                              width, height, SDL_WINDOW_OPENGL |
                              (r_fullscreen->integer ? SDL_WINDOW_FULLSCREEN : 0));
    if (!window || !(context = SDL_GL_CreateContext(window)))
        ri.Error(ERR_FATAL, "SDL OpenGL context: %s", SDL_GetError());
    SDL_SetRelativeMouseMode(SDL_TRUE);

    // Without a compositor glGetWidth reports the entire scanout.
    GLint viewport[4];
    glGetIntegerv(GL_VIEWPORT, viewport);
    glConfig.vidWidth = viewport[2];
    glConfig.vidHeight = viewport[3];
    glConfig.windowAspect = width == glConfig.vidWidth && height == glConfig.vidHeight ?
                            aspect : (float)glConfig.vidWidth / glConfig.vidHeight;
    glConfig.isFullscreen = r_fullscreen->integer != 0;
    glConfig.driverType = GLDRV_ICD;
    glConfig.hardwareType = GLHW_GENERIC;
    glConfig.colorBits = r_colorbits->integer == 16 ? 16 : 32;
    glGetIntegerv(GL_DEPTH_BITS, &glConfig.depthBits);
    glGetIntegerv(GL_STENCIL_BITS, &glConfig.stencilBits);
    Q_strncpyz(glConfig.vendor_string, (const char *)glGetString(GL_VENDOR), sizeof(glConfig.vendor_string));
    Q_strncpyz(glConfig.renderer_string, (const char *)glGetString(GL_RENDERER), sizeof(glConfig.renderer_string));
    Q_strncpyz(glConfig.version_string, (const char *)glGetString(GL_VERSION), sizeof(glConfig.version_string));
    Q_strncpyz(glConfig.extensions_string, (const char *)glGetString(GL_EXTENSIONS), sizeof(glConfig.extensions_string));

    if (r_allowExtensions->integer && r_ext_compiled_vertex_array->integer &&
        strstr(glConfig.extensions_string, "GL_EXT_compiled_vertex_array")) {
        qglLockArraysEXT = (__typeof__(qglLockArraysEXT))SDL_GL_GetProcAddress("glLockArraysEXT");
        qglUnlockArraysEXT = (__typeof__(qglUnlockArraysEXT))SDL_GL_GetProcAddress("glUnlockArraysEXT");
        if (!qglLockArraysEXT || !qglUnlockArraysEXT)
            ri.Error(ERR_FATAL, "Missing compiled vertex array entry points");
    }

    glConfig.maxActiveTextures = 1;
    if (r_allowExtensions->integer && r_ext_multitexture->integer) {
        glGetIntegerv(GL_MAX_TEXTURE_UNITS, &glConfig.maxActiveTextures);
        if (glConfig.maxActiveTextures > 1) {
            qglMultiTexCoord2fARB = glMultiTexCoord2f;
            qglActiveTextureARB = glActiveTexture;
            qglClientActiveTextureARB = glClientActiveTexture;
        }
    }
}

void GLimp_Shutdown(void) {
    if (context) SDL_GL_DeleteContext(context);
    if (window) SDL_DestroyWindow(window);
    context = NULL;
    window = NULL;
    SDL_Quit();
    qglMultiTexCoord2fARB = NULL;
    qglActiveTextureARB = NULL;
    qglClientActiveTextureARB = NULL;
    qglLockArraysEXT = NULL;
    qglUnlockArraysEXT = NULL;
    memset(&glConfig, 0, sizeof(glConfig));
    memset(&glState, 0, sizeof(glState));
}

void GLimp_EndFrame(void) { SDL_GL_SwapWindow(window); }
void GLimp_LogComment(char *comment) {}
void GLimp_SetGamma(unsigned char red[256], unsigned char green[256], unsigned char blue[256]) {}
qboolean GLimp_SpawnRenderThread(void (*function)(void)) { return qfalse; }
void *GLimp_RendererSleep(void) { return NULL; }
void GLimp_FrontEndSleep(void) {}
void GLimp_WakeRenderer(void *data) {}

void IN_Init(void) {}
void IN_Frame(void) {}
void IN_Shutdown(void) {}

static int keycode(SDL_Keycode sym) {
    if (sym >= SDLK_F1 && sym <= SDLK_F12) return K_F1 + sym - SDLK_F1;
    switch (sym) {
    case SDLK_BACKSPACE: return K_BACKSPACE;
    case SDLK_DELETE: return K_DEL;
    case SDLK_INSERT: return K_INS;
    case SDLK_UP: return K_UPARROW;
    case SDLK_DOWN: return K_DOWNARROW;
    case SDLK_LEFT: return K_LEFTARROW;
    case SDLK_RIGHT: return K_RIGHTARROW;
    case SDLK_HOME: return K_HOME;
    case SDLK_END: return K_END;
    case SDLK_PAGEUP: return K_PGUP;
    case SDLK_PAGEDOWN: return K_PGDN;
    case SDLK_LALT: case SDLK_RALT: return K_ALT;
    case SDLK_LCTRL: case SDLK_RCTRL: return K_CTRL;
    case SDLK_LSHIFT: case SDLK_RSHIFT: return K_SHIFT;
    case SDLK_KP_ENTER: return K_ENTER;
    case SDLK_PAUSE: return K_PAUSE;
    default: return sym > 0 && sym < 127 ? sym : 0;
    }
}

static int character(SDL_Keysym keysym) {
    int c = keysym.sym;
    if (c < 0 || c >= 127) return 0;
    if (keysym.mod & 1) {
        const char *plain = "`1234567890-=[]\\;',./";
        const char *shift = "~!@#$%^&*()_+{}|:\"<>?";
        const char *p = strchr(plain, c);
        if (p) return shift[p - plain];
        if (c >= 'a' && c <= 'z') return c - 'a' + 'A';
    }
    return c;
}

void Sys_SendKeyEvents(void) {
    SDL_Event ev;
    int key, ch;
    while (window && SDL_PollEvent(&ev)) {
        switch (ev.type) {
        case SDL_QUIT:
            Cbuf_AddText("quit\n");
            break;
        case SDL_KEYDOWN:
        case SDL_KEYUP:
            key = keycode(ev.key.keysym.sym);
            if (key) Sys_QueEvent(0, SE_KEY, key, ev.type == SDL_KEYDOWN, 0, NULL);
            if (ev.type == SDL_KEYDOWN && (ch = character(ev.key.keysym)))
                Sys_QueEvent(0, SE_CHAR, ch, 0, 0, NULL);
            break;
        case SDL_MOUSEMOTION:
            Sys_QueEvent(0, SE_MOUSE, ev.motion.xrel, ev.motion.yrel, 0, NULL);
            break;
        case SDL_MOUSEBUTTONDOWN:
        case SDL_MOUSEBUTTONUP:
            if (ev.button.button < 1 || ev.button.button > 5) break;
            key = ev.button.button == SDL_BUTTON_RIGHT ? K_MOUSE2 :
                  ev.button.button == SDL_BUTTON_MIDDLE ? K_MOUSE3 : K_MOUSE1 + ev.button.button - 1;
            Sys_QueEvent(0, SE_KEY, key, ev.type == SDL_MOUSEBUTTONDOWN, 0, NULL);
            break;
        case SDL_MOUSEWHEEL:
            if (!ev.wheel.y) break;
            key = ev.wheel.y > 0 ? K_MWHEELUP : K_MWHEELDOWN;
            Sys_QueEvent(0, SE_KEY, key, 1, 0, NULL);
            Sys_QueEvent(0, SE_KEY, key, 0, 0, NULL);
            break;
        }
    }
}
