#include <SDL2/SDL.h>
#include <SDL2/SDL_image.h>
#include "bootlog.h"
#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include <string.h>
#include <unistd.h>
#include <time.h>

#ifdef __cplusplus
extern "C" {
#endif

struct SDL_Window
{
    SDL_Surface *screen;
    int logical_w;
    int logical_h;
    int hw_w;
    int hw_h;
    Uint32 flags;
    char title[128];
};

struct SDL_Renderer
{
    SDL_Window *window;
    SDL_Surface *target;
    Uint8 r, g, b, a;
    float scale_x, scale_y;
};

struct SDL_Texture
{
    SDL_Surface *surface;
    int w, h;
    Uint8 rmod, gmod, bmod, amod;
};

static SDL_Window *g_window = NULL;
static SDL_Renderer *g_renderer = NULL;
static SDL_Joystick *g_joy = NULL;
static char *g_base_path = NULL;
static Uint8 g_key_overlay[SDLK_LAST];
static int g_overlay_active = 0;

static SDL_Surface *try_video_mode(int w, int h, Uint32 flags)
{
    SDL_Surface *s = SDL_SetVideoMode(w, h, 16, flags);
    bootlog("SetVideoMode %dx%d flags=0x%x -> %s", w, h, flags,
            s ? "ok" : SDL_GetError());
    return s;
}

static SDLKey joy_button_to_key(int button)
{
    /* RetroFW: 0=B 1=A 2=Y 3=X 4=L 5=R 6=Select 7=Start
     * Firmware also emits these as keys; overlay covers devices that don't. */
    switch (button) {
    case 0: return SDLK_LALT;      /* B  fire */
    case 1: return SDLK_LCTRL;     /* A  attack */
    case 2: return SDLK_LSHIFT;    /* Y  change ammo */
    case 3: return SDLK_SPACE;     /* X  jump */
    case 4: return SDLK_TAB;       /* L */
    case 5: return SDLK_BACKSPACE; /* R */
    case 6: return SDLK_ESCAPE;    /* Select */
    case 7: return SDLK_RETURN;    /* Start */
    default: return SDLK_UNKNOWN;
    }
}

static void overlay_set(SDLKey key, int down)
{
    if (key <= 0 || key >= SDLK_LAST)
        return;
    g_key_overlay[key] = down ? 1 : 0;
    g_overlay_active = 1;
}

static void overlay_hat(Uint8 value)
{
    overlay_set(SDLK_UP,    (value & SDL_HAT_UP) != 0);
    overlay_set(SDLK_DOWN,  (value & SDL_HAT_DOWN) != 0);
    overlay_set(SDLK_LEFT,  (value & SDL_HAT_LEFT) != 0);
    overlay_set(SDLK_RIGHT, (value & SDL_HAT_RIGHT) != 0);
}

static void overlay_axis(int axis, Sint16 value)
{
    const int dead = 16384;
    if (axis == 0) {
        overlay_set(SDLK_LEFT,  value < -dead);
        overlay_set(SDLK_RIGHT, value > dead);
    } else if (axis == 1) {
        overlay_set(SDLK_UP,    value < -dead);
        overlay_set(SDLK_DOWN,  value > dead);
    }
}

static void joy_refresh_overlay(void)
{
    int i;
    if (!g_joy)
        return;
    SDL_JoystickUpdate();
    memset(g_key_overlay, 0, sizeof(g_key_overlay));
    g_overlay_active = 0;
    for (i = 0; i < 8 && i < SDL_JoystickNumButtons(g_joy); ++i) {
        if (SDL_JoystickGetButton(g_joy, i)) {
            overlay_set(joy_button_to_key(i), 1);
        }
    }
    if (SDL_JoystickNumHats(g_joy) > 0)
        overlay_hat(SDL_JoystickGetHat(g_joy, 0));
    if (SDL_JoystickNumAxes(g_joy) >= 2) {
        overlay_axis(0, SDL_JoystickGetAxis(g_joy, 0));
        overlay_axis(1, SDL_JoystickGetAxis(g_joy, 1));
    }
}

SDL_Window *SDL_CreateWindow(const char *title, int x, int y, int w, int h, Uint32 flags)
{
    SDL_Window *win;
    SDL_Surface *screen;
    Uint32 vflags;
    (void)x;
    (void)y;

    if (w <= 0) w = 640;
    if (h <= 0) h = 480;

    /* Same order as working RetroFW ports (7kaa / tesarena): software only. */
    vflags = SDL_SWSURFACE;
    screen = try_video_mode(480, 320, vflags);
    if (!screen)
        screen = try_video_mode(320, 240, vflags);
    if (!screen)
        screen = try_video_mode(320, 480, vflags);
    if (!screen)
        screen = try_video_mode(0, 0, vflags);
    if (!screen) {
        bootlog("all SetVideoMode attempts failed: %s", SDL_GetError());
        return NULL;
    }
    bootlog("video %dx%dx%d pitch=%d flags=0x%x",
            screen->w, screen->h, screen->format->BitsPerPixel,
            screen->pitch, (unsigned)screen->flags);

    win = (SDL_Window *)calloc(1, sizeof(*win));
    if (!win)
        return NULL;
    win->screen = screen;
    win->logical_w = w;
    win->logical_h = h;
    win->hw_w = screen->w;
    win->hw_h = screen->h;
    win->flags = SDL_WINDOW_SHOWN | SDL_WINDOW_FULLSCREEN;
    snprintf(win->title, sizeof(win->title), "%s", title ? title : "OpenClaw");
    SDL_WM_SetCaption(win->title, NULL);
    g_window = win;
    (void)flags;

    SDL_InitSubSystem(SDL_INIT_JOYSTICK);
    SDL_JoystickEventState(SDL_ENABLE);
    if (!g_joy && SDL_NumJoysticks() > 0)
        g_joy = SDL_JoystickOpen(0);
    memset(g_key_overlay, 0, sizeof(g_key_overlay));
    SDL_ShowCursor(SDL_DISABLE);
    SDL_EnableUNICODE(1);
    return win;
}

void SDL_DestroyWindow(SDL_Window *window)
{
    if (!window)
        return;
    if (g_window == window)
        g_window = NULL;
    free(window);
}

void SDL_GetWindowSize(SDL_Window *window, int *w, int *h)
{
    if (!window)
        return;
    if (w) *w = window->logical_w;
    if (h) *h = window->logical_h;
}

int SDL_SetWindowFullscreen(SDL_Window *window, Uint32 flags)
{
    (void)window;
    (void)flags;
    return 0;
}

void SDL_SetWindowSize(SDL_Window *window, int w, int h)
{
    if (!window)
        return;
    window->logical_w = w;
    window->logical_h = h;
}

Uint32 SDL_GetWindowFlags(SDL_Window *window)
{
    return window ? window->flags : 0;
}

SDL_Renderer *SDL_CreateRenderer(SDL_Window *window, int index, Uint32 flags)
{
    SDL_Renderer *r;
    SDL_Surface *target;
    (void)index;
    (void)flags;
    if (!window)
        return NULL;

    target = SDL_CreateRGBSurface(SDL_SWSURFACE, window->logical_w, window->logical_h, 32,
#if SDL_BYTEORDER == SDL_BIG_ENDIAN
                                  0xff000000, 0x00ff0000, 0x0000ff00, 0x000000ff
#else
                                  0x000000ff, 0x0000ff00, 0x00ff0000, 0xff000000
#endif
    );
    if (!target) {
        bootlog("32-bit target failed, trying display format");
        target = SDL_CreateRGBSurface(SDL_SWSURFACE, window->logical_w, window->logical_h, 16, 0, 0, 0, 0);
    }
    if (!target) {
        bootlog("CreateRGBSurface failed: %s", SDL_GetError());
        return NULL;
    }

    r = (SDL_Renderer *)calloc(1, sizeof(*r));
    if (!r) {
        SDL_FreeSurface(target);
        return NULL;
    }
    r->window = window;
    r->target = target;
    r->r = r->g = r->b = 0;
    r->a = 255;
    r->scale_x = r->scale_y = 1.0f;
    g_renderer = r;
    bootlog("renderer target %dx%d", target->w, target->h);
    return r;
}

void SDL_DestroyRenderer(SDL_Renderer *renderer)
{
    if (!renderer)
        return;
    if (g_renderer == renderer)
        g_renderer = NULL;
    if (renderer->target)
        SDL_FreeSurface(renderer->target);
    free(renderer);
}

SDL_Surface *SDL2_GetRendererSurface(SDL_Renderer *renderer)
{
    return renderer ? renderer->target : NULL;
}

int SDL_SetRenderDrawColor(SDL_Renderer *renderer, Uint8 r, Uint8 g, Uint8 b, Uint8 a)
{
    if (!renderer)
        return -1;
    renderer->r = r;
    renderer->g = g;
    renderer->b = b;
    renderer->a = a;
    return 0;
}

int SDL_GetRenderDrawColor(SDL_Renderer *renderer, Uint8 *r, Uint8 *g, Uint8 *b, Uint8 *a)
{
    if (!renderer)
        return -1;
    if (r) *r = renderer->r;
    if (g) *g = renderer->g;
    if (b) *b = renderer->b;
    if (a) *a = renderer->a;
    return 0;
}

int SDL_RenderClear(SDL_Renderer *renderer)
{
    Uint32 c;
    if (!renderer || !renderer->target)
        return -1;
    c = SDL_MapRGBA(renderer->target->format, renderer->r, renderer->g, renderer->b, renderer->a);
    SDL_FillRect(renderer->target, NULL, c);
    return 0;
}

static Uint16 rgb32_to_565(Uint32 p)
{
    Uint8 r = (Uint8)(p & 0xff);
    Uint8 g = (Uint8)((p >> 8) & 0xff);
    Uint8 b = (Uint8)((p >> 16) & 0xff);
    return (Uint16)(((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3));
}

static void present_scale(SDL_Surface *src, SDL_Surface *dst)
{
    int x, y;
    if (SDL_MUSTLOCK(src)) SDL_LockSurface(src);
    if (SDL_MUSTLOCK(dst)) SDL_LockSurface(dst);

    if (src->w == dst->w * 2 && src->h == dst->h * 2 && dst->format->BytesPerPixel == 2 &&
        src->format->BytesPerPixel == 4) {
        Uint8 *srow = (Uint8 *)src->pixels;
        Uint8 *drow = (Uint8 *)dst->pixels;
        for (y = 0; y < dst->h; ++y) {
            Uint32 *s = (Uint32 *)srow;
            Uint16 *d = (Uint16 *)drow;
            for (x = 0; x < dst->w; ++x)
                d[x] = rgb32_to_565(s[x * 2]);
            srow += src->pitch * 2;
            drow += dst->pitch;
        }
    } else {
        SDL_SoftStretch(src, NULL, dst, NULL);
    }

    if (SDL_MUSTLOCK(src)) SDL_UnlockSurface(src);
    if (SDL_MUSTLOCK(dst)) SDL_UnlockSurface(dst);
}

int SDL_RenderPresent(SDL_Renderer *renderer)
{
    SDL_Surface *screen;
    if (!renderer || !renderer->window || !renderer->target)
        return -1;
    screen = renderer->window->screen;
    if (!screen)
        return -1;
    present_scale(renderer->target, screen);
    SDL_Flip(screen);
    return 0;
}

static void scale_rect(SDL_Renderer *r, SDL_Rect *dst)
{
    if (!r || !dst)
        return;
    if (r->scale_x != 1.0f) {
        dst->x = (int)(dst->x * r->scale_x);
        dst->w = (int)(dst->w * r->scale_x);
    }
    if (r->scale_y != 1.0f) {
        dst->y = (int)(dst->y * r->scale_y);
        dst->h = (int)(dst->h * r->scale_y);
    }
}

static int blit_modulated(SDL_Surface *src, SDL_Rect *sr, SDL_Surface *dst, SDL_Rect *dr,
                          Uint8 rmod, Uint8 gmod, Uint8 bmod, Uint8 amod, int flip_h)
{
    int x, y, sw, sh, bpp;
    Uint8 *srow, *drow;
    SDL_Rect src_r, dst_r;

    if (!sr) {
        src_r.x = 0;
        src_r.y = 0;
        src_r.w = src->w;
        src_r.h = src->h;
        sr = &src_r;
    }
    if (!dr) {
        dst_r.x = 0;
        dst_r.y = 0;
        dst_r.w = sr->w;
        dst_r.h = sr->h;
        dr = &dst_r;
    }
    sw = sr->w;
    sh = sr->h;
    bpp = src->format->BytesPerPixel;
    if (bpp != 4)
        return SDL_BlitSurface(src, sr, dst, dr);

    if (SDL_MUSTLOCK(src)) SDL_LockSurface(src);
    if (SDL_MUSTLOCK(dst)) SDL_LockSurface(dst);

    for (y = 0; y < sh; ++y) {
        int dy = dr->y + y;
        int sy = sr->y + y;
        if (dy < 0 || dy >= dst->h || sy < 0 || sy >= src->h)
            continue;
        srow = (Uint8 *)src->pixels + sy * src->pitch + sr->x * 4;
        drow = (Uint8 *)dst->pixels + dy * dst->pitch + dr->x * dst->format->BytesPerPixel;
        for (x = 0; x < sw; ++x) {
            int sx = flip_h ? (sw - 1 - x) : x;
            Uint8 *sp = srow + sx * 4;
            Uint8 r = sp[0], g = sp[1], b = sp[2], a = sp[3];
            int dx;
            if (a == 0)
                continue;
            r = (Uint8)((r * rmod) / 255);
            g = (Uint8)((g * gmod) / 255);
            b = (Uint8)((b * bmod) / 255);
            a = (Uint8)((a * amod) / 255);
            dx = dr->x + x;
            if (dx < 0 || dx >= dst->w)
                continue;
            if (dst->format->BytesPerPixel == 4) {
                Uint8 *dp = drow + x * 4;
                if (a == 255) {
                    dp[0] = r; dp[1] = g; dp[2] = b; dp[3] = 255;
                } else {
                    dp[0] = (Uint8)((r * a + dp[0] * (255 - a)) / 255);
                    dp[1] = (Uint8)((g * a + dp[1] * (255 - a)) / 255);
                    dp[2] = (Uint8)((b * a + dp[2] * (255 - a)) / 255);
                }
            } else if (dst->format->BytesPerPixel == 2) {
                Uint16 *dp = (Uint16 *)drow + x;
                *dp = rgb32_to_565((Uint32)r | ((Uint32)g << 8) | ((Uint32)b << 16));
            }
        }
    }

    if (SDL_MUSTLOCK(src)) SDL_UnlockSurface(src);
    if (SDL_MUSTLOCK(dst)) SDL_UnlockSurface(dst);
    return 0;
}

int SDL_RenderCopy(SDL_Renderer *renderer, SDL_Texture *texture,
                   const SDL_Rect *srcrect, const SDL_Rect *dstrect)
{
    return SDL_RenderCopyEx(renderer, texture, srcrect, dstrect, 0, NULL, SDL_FLIP_NONE);
}

int SDL_RenderCopyEx(SDL_Renderer *renderer, SDL_Texture *texture,
                     const SDL_Rect *srcrect, const SDL_Rect *dstrect,
                     double angle, const SDL_Point *center, SDL_RendererFlip flip)
{
    SDL_Rect dr;
    int flip_h;
    int need_mod;
    (void)angle;
    (void)center;
    if (!renderer || !texture || !texture->surface || !renderer->target)
        return -1;

    if (dstrect)
        dr = *dstrect;
    else {
        dr.x = 0;
        dr.y = 0;
        dr.w = srcrect ? srcrect->w : texture->w;
        dr.h = srcrect ? srcrect->h : texture->h;
    }
    scale_rect(renderer, &dr);
    flip_h = (flip & SDL_FLIP_HORIZONTAL) != 0;
    need_mod = flip_h || texture->rmod != 255 || texture->gmod != 255 ||
               texture->bmod != 255 || texture->amod != 255;

    if (!need_mod)
        return SDL_BlitSurface(texture->surface, (SDL_Rect *)srcrect, renderer->target, &dr);

    return blit_modulated(texture->surface, (SDL_Rect *)srcrect, renderer->target, &dr,
                          texture->rmod, texture->gmod, texture->bmod, texture->amod, flip_h);
}

int SDL_RenderFillRect(SDL_Renderer *renderer, const SDL_Rect *rect)
{
    SDL_Rect dr;
    Uint32 c;
    if (!renderer || !renderer->target)
        return -1;
    c = SDL_MapRGBA(renderer->target->format, renderer->r, renderer->g, renderer->b, renderer->a);
    if (!rect)
        return SDL_FillRect(renderer->target, NULL, c);
    dr = *rect;
    scale_rect(renderer, &dr);
    return SDL_FillRect(renderer->target, &dr, c);
}

int SDL_RenderDrawPoint(SDL_Renderer *renderer, int x, int y)
{
    SDL_Rect r = { x, y, 1, 1 };
    return SDL_RenderFillRect(renderer, &r);
}

int SDL_RenderDrawLine(SDL_Renderer *renderer, int x1, int y1, int x2, int y2)
{
    /* Cheap axis-aligned-ish fill; debug-only. */
    SDL_Rect r;
    r.x = x1 < x2 ? x1 : x2;
    r.y = y1 < y2 ? y1 : y2;
    r.w = abs(x2 - x1) + 1;
    r.h = abs(y2 - y1) + 1;
    if (r.h > r.w) r.w = 1;
    else r.h = 1;
    return SDL_RenderFillRect(renderer, &r);
}

int SDL_RenderSetScale(SDL_Renderer *renderer, float scaleX, float scaleY)
{
    if (!renderer)
        return -1;
    renderer->scale_x = scaleX <= 0.0f ? 1.0f : scaleX;
    renderer->scale_y = scaleY <= 0.0f ? 1.0f : scaleY;
    return 0;
}

int SDL_RenderGetScale(SDL_Renderer *renderer, float *scaleX, float *scaleY)
{
    if (!renderer)
        return -1;
    if (scaleX) *scaleX = renderer->scale_x;
    if (scaleY) *scaleY = renderer->scale_y;
    return 0;
}

int SDL_RenderReadPixels(SDL_Renderer *renderer, const SDL_Rect *rect,
                         Uint32 format, void *pixels, int pitch)
{
    SDL_Surface *src;
    SDL_Rect full;
    int y, w, h, bpp;
    Uint8 *s, *d;
    (void)format;
    if (!renderer || !renderer->target || !pixels)
        return -1;
    src = renderer->target;
    if (!rect) {
        full.x = 0;
        full.y = 0;
        full.w = src->w;
        full.h = src->h;
        rect = &full;
    }
    bpp = src->format->BytesPerPixel;
    w = rect->w;
    h = rect->h;
    if (SDL_MUSTLOCK(src)) SDL_LockSurface(src);
    s = (Uint8 *)src->pixels + rect->y * src->pitch + rect->x * bpp;
    d = (Uint8 *)pixels;
    for (y = 0; y < h; ++y) {
        memcpy(d, s, (size_t)w * bpp);
        s += src->pitch;
        d += pitch;
    }
    if (SDL_MUSTLOCK(src)) SDL_UnlockSurface(src);
    return 0;
}

SDL_Texture *SDL_CreateTexture(SDL_Renderer *renderer, Uint32 format,
                               int access, int w, int h)
{
    SDL_Texture *t;
    SDL_Surface *s;
    (void)format;
    (void)access;
    if (!renderer)
        return NULL;
    s = SDL_CreateRGBSurface(SDL_SWSURFACE, w, h, 32,
#if SDL_BYTEORDER == SDL_BIG_ENDIAN
                             0xff000000, 0x00ff0000, 0x0000ff00, 0x000000ff
#else
                             0x000000ff, 0x0000ff00, 0x00ff0000, 0xff000000
#endif
    );
    if (!s)
        return NULL;
    t = SDL_CreateTextureFromSurface(renderer, s);
    SDL_FreeSurface(s);
    return t;
}

SDL_Texture *SDL_CreateTextureFromSurface(SDL_Renderer *renderer, SDL_Surface *surface)
{
    SDL_Texture *t;
    SDL_Surface *copy;
    (void)renderer;
    if (!surface)
        return NULL;
    copy = SDL_DisplayFormatAlpha(surface);
    if (!copy) {
        copy = SDL_ConvertSurface(surface, surface->format, SDL_SWSURFACE);
        if (!copy)
            return NULL;
    }
    t = (SDL_Texture *)calloc(1, sizeof(*t));
    if (!t) {
        SDL_FreeSurface(copy);
        return NULL;
    }
    t->surface = copy;
    t->w = copy->w;
    t->h = copy->h;
    t->rmod = t->gmod = t->bmod = t->amod = 255;
    return t;
}

void SDL_DestroyTexture(SDL_Texture *texture)
{
    if (!texture)
        return;
    if (texture->surface)
        SDL_FreeSurface(texture->surface);
    free(texture);
}

int SDL_QueryTexture(SDL_Texture *texture, Uint32 *format, int *access, int *w, int *h)
{
    if (!texture)
        return -1;
    if (format) *format = SDL_PIXELFORMAT_ARGB8888;
    if (access) *access = SDL_TEXTUREACCESS_STATIC;
    if (w) *w = texture->w;
    if (h) *h = texture->h;
    return 0;
}

int SDL_SetTextureAlphaMod(SDL_Texture *texture, Uint8 alpha)
{
    if (!texture)
        return -1;
    texture->amod = alpha;
    if (texture->surface)
        SDL_SetAlpha(texture->surface, alpha == 255 ? 0 : SDL_SRCALPHA, alpha);
    return 0;
}

int SDL_SetTextureColorMod(SDL_Texture *texture, Uint8 r, Uint8 g, Uint8 b)
{
    if (!texture)
        return -1;
    texture->rmod = r;
    texture->gmod = g;
    texture->bmod = b;
    return 0;
}

int SDL_SetTextureBlendMode(SDL_Texture *texture, SDL_BlendMode blendMode)
{
    (void)texture;
    (void)blendMode;
    return 0;
}

const Uint8 *SDL_GetKeyboardState(int *numkeys)
{
    static Uint8 merged[SDLK_LAST];
    Uint8 *keys;
    int i, n;
    joy_refresh_overlay();
    keys = SDL_GetKeyState(numkeys);
    n = numkeys && *numkeys > 0 ? *numkeys : SDLK_LAST;
    if (n > SDLK_LAST)
        n = SDLK_LAST;
    if (!keys)
        return merged;
    memcpy(merged, keys, (size_t)n);
    if (g_overlay_active) {
        for (i = 0; i < n; ++i) {
            if (g_key_overlay[i])
                merged[i] = 1;
        }
    }
    return merged;
}

SDL_Scancode SDL_GetScancodeFromKey(SDL_Keycode key)
{
    return key;
}

SDL_bool SDL_IntersectRect(const SDL_Rect *A, const SDL_Rect *B, SDL_Rect *result)
{
    int Amin, Amax, Bmin, Bmax, x, y, w, h;
    if (!A || !B || !result)
        return SDL_FALSE;
    Amin = A->x;
    Amax = Amin + A->w;
    Bmin = B->x;
    Bmax = Bmin + B->w;
    if (Bmin > Amin)
        Amin = Bmin;
    if (Bmax < Amax)
        Amax = Bmax;
    if (Amax <= Amin)
        return SDL_FALSE;
    x = Amin;
    w = Amax - Amin;
    Amin = A->y;
    Amax = Amin + A->h;
    Bmin = B->y;
    Bmax = Bmin + B->h;
    if (Bmin > Amin)
        Amin = Bmin;
    if (Bmax < Amax)
        Amax = Bmax;
    if (Amax <= Amin)
        return SDL_FALSE;
    y = Amin;
    h = Amax - Amin;
    result->x = x;
    result->y = y;
    result->w = w;
    result->h = h;
    return SDL_TRUE;
}

int SDL_HasIntersection(const SDL_Rect *A, const SDL_Rect *B)
{
    int Amin, Amax, Bmin, Bmax;
    if (!A || !B || A->w <= 0 || A->h <= 0 || B->w <= 0 || B->h <= 0)
        return 0;
    Amin = A->x;
    Amax = Amin + A->w;
    Bmin = B->x;
    Bmax = Bmin + B->w;
    if (Bmin > Amin)
        Amin = Bmin;
    if (Bmax < Amax)
        Amax = Bmax;
    if (Amax <= Amin)
        return 0;
    Amin = A->y;
    Amax = Amin + A->h;
    Bmin = B->y;
    Bmax = Bmin + B->h;
    if (Bmin > Amin)
        Amin = Bmin;
    if (Bmax < Amax)
        Amax = Bmax;
    return Amax > Amin;
}

void SDL_DetachThread(SDL_Thread *thread)
{
    (void)thread;
}

int SDL_SetThreadPriority(int priority)
{
    (void)priority;
    return 0;
}

char *SDL_GetBasePath(void)
{
    if (!g_base_path)
        g_base_path = strdup("./");
    return g_base_path;
}

Uint64 SDL_GetPerformanceCounter(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (Uint64)ts.tv_sec * 1000000000ull + (Uint64)ts.tv_nsec;
}

Uint64 SDL_GetPerformanceFrequency(void)
{
    return 1000000000ull;
}

static void vlog(const char *tag, const char *fmt, va_list ap)
{
    char buf[1024];
    vsnprintf(buf, sizeof(buf), fmt, ap);
    fprintf(stderr, "%s%s\n", tag, buf);
    fflush(stderr);
    bootlog("%s%s", tag, buf);
}

void SDL_Log(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    vlog("", fmt, ap);
    va_end(ap);
}

void SDL_LogInfo(int category, const char *fmt, ...)
{
    va_list ap;
    (void)category;
    va_start(ap, fmt);
    vlog("INFO: ", fmt, ap);
    va_end(ap);
}

void SDL_LogError(int category, const char *fmt, ...)
{
    va_list ap;
    (void)category;
    va_start(ap, fmt);
    vlog("ERROR: ", fmt, ap);
    va_end(ap);
}

void SDL_LogWarn(int category, const char *fmt, ...)
{
    va_list ap;
    (void)category;
    va_start(ap, fmt);
    vlog("WARN: ", fmt, ap);
    va_end(ap);
}

SDL_Texture *IMG_LoadTexture(SDL_Renderer *renderer, const char *file)
{
    SDL_Surface *s;
    SDL_Texture *t;
    s = IMG_Load(file);
    if (!s)
        return NULL;
    t = SDL_CreateTextureFromSurface(renderer, s);
    SDL_FreeSurface(s);
    return t;
}

#ifdef __cplusplus
}
#endif
