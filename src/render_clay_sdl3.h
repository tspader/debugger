#ifndef RENDER_CLAY_SDL3_H
#define RENDER_CLAY_SDL3_H

#include <SDL3/SDL.h>
#include <SDL3_ttf/SDL_ttf.h>
#include "clay.h"

typedef struct {
    SDL_Renderer *renderer;
    TTF_TextEngine *textEngine;
    TTF_Font **fonts;
} Clay_SDL3RendererData;

void SDL_Clay_RenderClayCommands(Clay_SDL3RendererData *rendererData, Clay_RenderCommandArray *rcommands);

#endif
