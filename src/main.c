#define SP_IMPLEMENTATION
#include "sp.h"
#include "sp/sp_glob.h"

#define CLAY_IMPLEMENTATION
#include "clay.h"

#include <SDL3/SDL.h>
#include <SDL3_ttf/SDL_ttf.h>

#include "dbg.h"
#include "ui.h"
#include "input.h"
#include "script.h"
#include "render_clay_sdl3.h"

typedef struct {
  const c8* env;
  const c8* candidates[8];
} app_font_desc_t;

static const app_font_desc_t app_font_descs[UI_NUM_FONTS] = {
  [UI_FONT_UI] = {
    .env = "DBG_FONT_UI",
    .candidates = {
      "/usr/share/fonts/noto/NotoSans-Regular.ttf",
      "/usr/share/fonts/truetype/noto/NotoSans-Regular.ttf",
      "/usr/share/fonts/google-noto/NotoSans-Regular.ttf",
      "/usr/share/fonts/TTF/DejaVuSans.ttf",
      "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
      "/System/Library/Fonts/Supplemental/Arial.ttf",
      "/System/Library/Fonts/Helvetica.ttc",
    },
  },
  [UI_FONT_CODE] = {
    .env = "DBG_FONT_CODE",
    .candidates = {
      "/usr/share/fonts/TTF/JetBrainsMono-Regular.ttf",
      "/usr/share/fonts/truetype/jetbrains-mono/JetBrainsMono-Regular.ttf",
      "/usr/share/fonts/JetBrainsMono/JetBrainsMono-Regular.ttf",
      "/usr/share/fonts/truetype/dejavu/DejaVuSansMono.ttf",
      "/usr/share/fonts/TTF/DejaVuSansMono.ttf",
      "/System/Library/Fonts/Menlo.ttc",
      "/System/Library/Fonts/Monaco.ttf",
    },
  },
  [UI_FONT_UI_BOLD] = {
    .env = "DBG_FONT_UI_BOLD",
    .candidates = {
      "/usr/share/fonts/noto/NotoSans-Bold.ttf",
      "/usr/share/fonts/truetype/noto/NotoSans-Bold.ttf",
      "/usr/share/fonts/google-noto/NotoSans-Bold.ttf",
      "/usr/share/fonts/TTF/DejaVuSans-Bold.ttf",
      "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf",
      "/System/Library/Fonts/Supplemental/Arial Bold.ttf",
      "/System/Library/Fonts/Helvetica.ttc",
    },
  },
};

static TTF_Font* app_open_font(u32 id, f32 size) {
  const app_font_desc_t* desc = &app_font_descs[id];

  const c8* override = SDL_getenv(desc->env);
  if (override) {
    TTF_Font* font = TTF_OpenFont(override, size);
    if (!font) {
      sp_log_err("TTF_OpenFont({} = {}): {}", sp_fmt_cstr(desc->env), sp_fmt_cstr(override), sp_fmt_cstr(SDL_GetError()));
    }
    return font;
  }

  sp_carr_for(desc->candidates, it) {
    if (!desc->candidates[it]) break;
    TTF_Font* font = TTF_OpenFont(desc->candidates[it], size);
    if (font) return font;
  }

  sp_log_err("no usable font found; set {} to a .ttf path", sp_fmt_cstr(desc->env));
  return SP_NULL;
}

typedef struct {
  SDL_Window* window;
  Clay_SDL3RendererData renderer;
  dbg_t dbg;
  in_t in;
  script_t script;
  bool has_script;
  sp_mem_t mem;
} app_t;

static bool app_key_from_sdl(SDL_KeyboardEvent* event, in_key_t* key) {
  *key = sp_zero_s(in_key_t);
  key->ctrl = (event->mod & SDL_KMOD_CTRL) != 0;
  key->alt = (event->mod & SDL_KMOD_ALT) != 0;

  switch (event->key) {
    case SDLK_ESCAPE: {
      key->code = IN_KEY_ESCAPE;
      return true;
    }
    case SDLK_RETURN: {
      key->code = IN_KEY_ENTER;
      return true;
    }
    case SDLK_BACKSPACE: {
      key->code = IN_KEY_BACKSPACE;
      return true;
    }
    case SDLK_UP: {
      key->code = IN_KEY_UP;
      return true;
    }
    case SDLK_DOWN: {
      key->code = IN_KEY_DOWN;
      return true;
    }
  }

  if (event->key >= 0x20 && event->key <= 0x7e) {
    u32 code = event->key;
    if (event->mod & SDL_KMOD_SHIFT) {
      code = in_shifted(code);
    }
    key->code = code;
    return true;
  }
  return false;
}

static void app_feed_key(app_t* app, in_key_t key) {
  in_focus_t focus = IN_FOCUS_NORMAL;
  if (app->dbg.pick.open) focus = IN_FOCUS_PICK;
  else if (app->dbg.edit.open) focus = IN_FOCUS_EDIT;
  act_t act = in_key(&app->in, key, focus);
  dbg_apply(&app->dbg, act);
}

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
  in_init(&app->in);

  sp_for_range(it, 1, num_args - 1) {
    if (!sp_cstr_equal(args[it], "--script")) continue;
    if (!script_parse(&app->script, mem, sp_cstr_as_str(args[it + 1]))) {
      sp_log_err("bad script: {}", sp_fmt_cstr(args[it + 1]));
      return 1;
    }
    app->has_script = true;
  }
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

  sp_str_t config_path = sp_fs_get_config_path(mem);
  if (!sp_str_empty(config_path)) {
    dbg_viz_load(&app->dbg, sp_fs_join_path(mem, config_path, sp_str_lit("debugger/visualizers")));
  }
  const c8* base_path = SDL_GetBasePath();
  if (base_path) {
    dbg_viz_load(&app->dbg, sp_fs_join_path(mem, sp_cstr_as_str(base_path), sp_str_lit("../viz")));
  }

  proj_attach(&app->dbg, proj_default_path(mem));
  dbg_index_start(&app->dbg);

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
  app->renderer.fonts[UI_FONT_UI] = app_open_font(UI_FONT_UI, 13);
  app->renderer.fonts[UI_FONT_CODE] = app_open_font(UI_FONT_CODE, 14);
  app->renderer.fonts[UI_FONT_UI_BOLD] = app_open_font(UI_FONT_UI_BOLD, 12);
  sp_for(it, UI_NUM_FONTS) {
    if (!app->renderer.fonts[it]) {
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
  u64 frame = 0;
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
        case SDL_EVENT_KEY_DOWN: {
          in_key_t key = sp_zero;
          if (app_key_from_sdl(&event.key, &key)) {
            app_feed_key(app, key);
          }
        } break;
        default: break;
      }
    }

    if (app->has_script && frame > 0) {
      in_key_t key = sp_zero;
      if (script_next(&app->script, &key)) {
        app_feed_key(app, key);
      }
      // Scripts expect scan results on the next frame's key.
      dbg_scan_finish(&app->dbg);
    }

    dbg_poll(&app->dbg);

    f32 mouse_x = 0;
    f32 mouse_y = 0;
    SDL_MouseButtonFlags buttons = SDL_GetMouseState(&mouse_x, &mouse_y);
    Clay_SetPointerState((Clay_Vector2) { mouse_x, mouse_y }, (buttons & SDL_BUTTON_LMASK) != 0);

    if (wheel.y != 0 && !app->dbg.pick.open && Clay_PointerOver(Clay_GetElementId(CLAY_STRING("Source")))) {
      dbg_apply(&app->dbg, (act_t) { .kind = ACT_SCROLL, .scroll = { .lines = (s32)(-wheel.y * 3) } });
      wheel = sp_zero_s(Clay_Vector2);
    }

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
    frame++;
  }

  return 0;
}
SP_MAIN(run)
