#define SP_IMPLEMENTATION
#include "sp.h"

#define CLAY_IMPLEMENTATION
#include "clay.h"

#include <SDL3/SDL.h>
#include <SDL3_ttf/SDL_ttf.h>

#include "dbg.h"
#include "ui.h"
#include "render_clay_sdl3.h"

#define APP_FONT_UI_PATH      "/usr/share/fonts/noto/NotoSans-Regular.ttf"
#define APP_FONT_CODE_PATH    "/usr/share/fonts/TTF/JetBrainsMono-Regular.ttf"
#define APP_FONT_UI_BOLD_PATH "/usr/share/fonts/noto/NotoSans-Bold.ttf"

typedef struct {
  SDL_Window* window;
  Clay_SDL3RendererData renderer;
  dbg_t dbg;
  sp_mem_t mem;
} app_t;

static Clay_Dimensions app_measure_text(Clay_StringSlice text, Clay_TextElementConfig* config, void* user_data) {
  Clay_SDL3RendererData* renderer = (Clay_SDL3RendererData*)user_data;
  TTF_Font* font = SDL_Clay_GetFont(renderer, config->fontId, config->fontSize);
  s32 width = 0;
  s32 height = 0;
  TTF_GetStringSize(font, text.chars, text.length, &width, &height);
  return (Clay_Dimensions) { (f32)width, (f32)height };
}

static void app_clay_error(Clay_ErrorData error) {
  sp_log_err("clay: {}", sp_fmt_str(((sp_str_t) { .data = error.errorText.chars, .len = (u32)error.errorText.length })));
}

s32 run(s32 num_args, const c8** args) {
  sp_mem_heap_t* heap = sp_mem_heap_new();
  sp_mem_t mem = sp_mem_heap_as_allocator(heap);

  app_t* app = sp_alloc_type(mem, app_t);
  app->mem = mem;
  sp_intern_t* intern = sp_intern_new(mem);
  dbg_init(&app->dbg, mem, intern);
  app->renderer.intern = intern;
  sp_ht_init(mem, app->renderer.fontCache);
  sp_ht_init(mem, app->renderer.textCache);

  if (!SDL_Init(SDL_INIT_VIDEO)) {
    sp_log_err("SDL_Init: {}", sp_fmt_cstr(SDL_GetError()));
    return 1;
  }
  if (!TTF_Init()) {
    sp_log_err("TTF_Init: {}", sp_fmt_cstr(SDL_GetError()));
    return 1;
  }

  if (!SDL_CreateWindowAndRenderer("dbg", 1600, 1000, SDL_WINDOW_RESIZABLE, &app->window, &app->renderer.renderer)) {
    sp_log_err("SDL_CreateWindowAndRenderer: {}", sp_fmt_cstr(SDL_GetError()));
    return 1;
  }
  SDL_SetRenderVSync(app->renderer.renderer, 1);

  app->renderer.textEngine = TTF_CreateRendererTextEngine(app->renderer.renderer);
  if (!app->renderer.textEngine) {
    sp_log_err("TTF_CreateRendererTextEngine: {}", sp_fmt_cstr(SDL_GetError()));
    return 1;
  }

  app->renderer.fonts = sp_alloc_n(mem, TTF_Font*, UI_NUM_FONTS);
  app->renderer.fonts[UI_FONT_UI] = TTF_OpenFont(APP_FONT_UI_PATH, 13);
  app->renderer.fonts[UI_FONT_CODE] = TTF_OpenFont(APP_FONT_CODE_PATH, 14);
  app->renderer.fonts[UI_FONT_UI_BOLD] = TTF_OpenFont(APP_FONT_UI_BOLD_PATH, 12);
  sp_for(it, UI_NUM_FONTS) {
    if (!app->renderer.fonts[it]) {
      sp_log_err("TTF_OpenFont: {}", sp_fmt_cstr(SDL_GetError()));
      return 1;
    }
  }

  u64 clay_size = Clay_MinMemorySize();
  Clay_Arena arena = {
    .memory = sp_alloc(mem, clay_size),
    .capacity = clay_size,
  };
  s32 width = 0;
  s32 height = 0;
  SDL_GetWindowSize(app->window, &width, &height);
  Clay_Initialize(arena, (Clay_Dimensions) { (f32)width, (f32)height }, (Clay_ErrorHandler) { app_clay_error });
  Clay_SetMeasureTextFunction(app_measure_text, &app->renderer);

  u64 prev = SDL_GetTicks();
  bool quit = false;
  while (!quit) {
    Clay_Vector2 wheel = sp_zero;

    SDL_Event event;
    while (SDL_PollEvent(&event)) {
      switch (event.type) {
        case SDL_EVENT_QUIT: {
          quit = true;
        } break;
        case SDL_EVENT_WINDOW_RESIZED: {
          Clay_SetLayoutDimensions((Clay_Dimensions) { (f32)event.window.data1, (f32)event.window.data2 });
        } break;
        case SDL_EVENT_MOUSE_WHEEL: {
          wheel.x += event.wheel.x;
          wheel.y += event.wheel.y;
        } break;
        default: break;
      }
    }

    f32 mouse_x = 0;
    f32 mouse_y = 0;
    SDL_MouseButtonFlags buttons = SDL_GetMouseState(&mouse_x, &mouse_y);
    Clay_SetPointerState((Clay_Vector2) { mouse_x, mouse_y }, (buttons & SDL_BUTTON_LMASK) != 0);

    u64 now = SDL_GetTicks();
    f32 dt = (f32)(now - prev) / 1000.0f;
    prev = now;
    Clay_UpdateScrollContainers(false, (Clay_Vector2) { wheel.x * 4, wheel.y * 4 }, dt);

    sp_mem_arena_marker_t marker = sp_mem_begin_scratch();
    Clay_RenderCommandArray commands = ui_build(&app->dbg, sp_mem_get_scratch());

    SDL_SetRenderDrawColor(app->renderer.renderer, 30, 30, 30, 255);
    SDL_RenderClear(app->renderer.renderer);
    SDL_Clay_RenderClayCommands(&app->renderer, &commands);
    SDL_RenderPresent(app->renderer.renderer);
    sp_mem_end_scratch(marker);
  }

  return 0;
}
SP_MAIN(run)
