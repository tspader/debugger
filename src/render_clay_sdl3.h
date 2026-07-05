#ifndef RENDER_CLAY_SDL3_H
#define RENDER_CLAY_SDL3_H

#include <SDL3/SDL.h>
#include <SDL3_ttf/SDL_ttf.h>
#include "clay.h"
#include "sp.h"
#include "intern/intern.h"

typedef struct {
    const c8 *data;
    u32 font;
    u32 size;
} Clay_SDL3TextKey;

_Static_assert(sizeof(Clay_SDL3TextKey) == 16, "Clay_SDL3TextKey must be padding-free");

typedef struct {
    u32 font;
    u32 size;
} Clay_SDL3FontKey;

typedef struct {
    TTF_Text *text;
    u32 generation;
} Clay_SDL3CachedText;

typedef struct {
    SDL_Renderer *renderer;
    TTF_TextEngine *textEngine;
    TTF_Font **fonts;
    sp_intern_t *intern;
    sp_ht(Clay_SDL3FontKey, TTF_Font*) fontCache;
    sp_ht(Clay_SDL3TextKey, Clay_SDL3CachedText) textCache;
    u32 generation;
} Clay_SDL3RendererData;

TTF_Font *SDL_Clay_GetFont(Clay_SDL3RendererData *rendererData, u32 font, u32 size);
void SDL_Clay_RenderClayCommands(Clay_SDL3RendererData *rendererData, Clay_RenderCommandArray *rcommands);

#endif
