#include "ui.h"

typedef enum {
  UI_HIT_NONE,
  UI_HIT_TAB,
  UI_HIT_GUTTER,
  UI_HIT_BP_TOGGLE,
} ui_hit_kind_t;

static const struct {
  struct {
    Clay_Color app;
    Clay_Color panel;
    Clay_Color header;
    Clay_Color hover;
  } bg;
  struct {
    Clay_Color strong;
    Clay_Color subtle;
  } border;
  struct {
    Clay_Color strong;
    Clay_Color primary;
    Clay_Color muted;
    Clay_Color code;
  } fg;
  struct {
    Clay_Color solid;
    Clay_Color ghost;
  } danger;
  struct {
    Clay_Color arrow;
    Clay_Color line;
  } current;
  Clay_Color accent;
  Clay_Color transparent;
} ui_theme = {
  .bg = {
    .app    = { 30, 30, 30, 255 },
    .panel  = { 37, 37, 38, 255 },
    .header = { 45, 45, 48, 255 },
    .hover  = { 42, 45, 46, 255 },
  },
  .border = {
    .strong = { 63, 63, 70, 255 },
    .subtle = { 45, 45, 48, 255 },
  },
  .fg = {
    .strong  = { 255, 255, 255, 255 },
    .primary = { 204, 204, 204, 255 },
    .muted   = { 133, 133, 133, 255 },
    .code    = { 212, 212, 212, 255 },
  },
  .danger = {
    .solid = { 229, 20, 0, 255 },
    .ghost = { 229, 20, 0, 90 },
  },
  .current = {
    .arrow = { 255, 204, 0, 255 },
    .line  = { 255, 235, 120, 24 },
  },
  .accent      = { 0, 122, 204, 255 },
  .transparent = { 0, 0, 0, 0 },
};

static const Clay_Color ui_token_colors [HL_TOKEN_COUNT] = {
  [HL_TOKEN_NONE]     = { 212, 212, 212, 255 },
  [HL_TOKEN_KEYWORD]  = { 86, 156, 214, 255 },
  [HL_TOKEN_TYPE]     = { 78, 201, 176, 255 },
  [HL_TOKEN_FUNCTION] = { 220, 220, 170, 255 },
  [HL_TOKEN_STRING]   = { 206, 145, 120, 255 },
  [HL_TOKEN_NUMBER]   = { 181, 206, 168, 255 },
  [HL_TOKEN_COMMENT]  = { 106, 153, 85, 255 },
  [HL_TOKEN_PREPROC]  = { 197, 134, 192, 255 },
  [HL_TOKEN_CONSTANT] = { 79, 193, 255, 255 },
};

#define UI_SIDEBAR_WIDTH 520
#define UI_TAB_HEIGHT    34
#define UI_LINE_HEIGHT   20
#define UI_ROW_HEIGHT    24
#define UI_HEADER_HEIGHT 28

static dbg_t* ui_dbg;
static sp_mem_t ui_frame;

static Clay_String ui_str(sp_str_t str) {
  return (Clay_String) { .length = (s32)str.len, .chars = str.data };
}

static Clay_String ui_u32(u32 value) {
  return ui_str(sp_fmt(ui_frame, "{}", sp_fmt_uint(value)).value);
}

static void* ui_hit(ui_hit_kind_t kind, u32 index) {
  return (void*)(uintptr_t)(((u64)kind << 32) | (u64)index);
}

static void ui_handle_hit(Clay_ElementId id, Clay_PointerData pointer, void* user_data) {
  if (pointer.state != CLAY_POINTER_DATA_PRESSED_THIS_FRAME) return;

  u64 packed = (u64)(uintptr_t)user_data;
  ui_hit_kind_t kind = (ui_hit_kind_t)(packed >> 32);
  u32 index = (u32)packed;

  switch (kind) {
    case UI_HIT_NONE: {
    } break;
    case UI_HIT_TAB: {
      ui_dbg->active_file = index;
    } break;
    case UI_HIT_GUTTER: {
      dbg_toggle_breakpoint(ui_dbg, ui_dbg->active_file, index);
    } break;
    case UI_HIT_BP_TOGGLE: {
      ui_dbg->breakpoints[index].active = !ui_dbg->breakpoints[index].active;
    } break;
  }
}

static void ui_panel_header(Clay_String title) {
  CLAY_AUTO_ID({
    .layout = {
      .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED(UI_HEADER_HEIGHT) },
      .padding = { 10, 10, 0, 0 },
      .childAlignment = { .y = CLAY_ALIGN_Y_CENTER },
    },
    .backgroundColor = ui_theme.bg.header,
  }) {
    CLAY_TEXT(title, CLAY_TEXT_CONFIG({
      .fontId = UI_FONT_UI_BOLD,
      .fontSize = 12,
      .textColor = ui_theme.fg.strong,
    }));
  }
}

static void ui_cell_aligned(Clay_SizingAxis width, sp_str_t text, Clay_Color color, u16 font, Clay_LayoutAlignmentX align) {
  CLAY_AUTO_ID({
    .layout = {
      .sizing = { width, CLAY_SIZING_GROW(0) },
      .padding = { 10, 10, 0, 0 },
      .childAlignment = { align, CLAY_ALIGN_Y_CENTER },
    },
    .clip = { .horizontal = true },
  }) {
    if (!sp_str_empty(text)) {
      CLAY_TEXT(ui_str(text), CLAY_TEXT_CONFIG({
        .fontId = font,
        .fontSize = 13,
        .textColor = color,
        .wrapMode = CLAY_TEXT_WRAP_NONE,
      }));
    }
  }
}

static void ui_cell(Clay_SizingAxis width, sp_str_t text, Clay_Color color, u16 font) {
  ui_cell_aligned(width, text, color, font, CLAY_ALIGN_X_LEFT);
}

static void ui_tab_bar(dbg_t* dbg) {
  CLAY(CLAY_ID("TabBar"), {
    .layout = {
      .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED(UI_TAB_HEIGHT) },
      .childGap = 1,
    },
    .backgroundColor = ui_theme.bg.panel,
  }) {
    sp_da_for(dbg->files, it) {
      bool active = (u32)it == dbg->active_file;
      CLAY(CLAY_IDI("Tab", (u32)it), {
        .layout = {
          .sizing = { CLAY_SIZING_FIT(0), CLAY_SIZING_GROW(0) },
          .padding = { 14, 14, 0, 0 },
          .childAlignment = { .y = CLAY_ALIGN_Y_CENTER },
        },
        .backgroundColor = active ? ui_theme.accent : (Clay_Hovered() ? ui_theme.bg.hover : ui_theme.bg.header),
      }) {
        Clay_OnHover(ui_handle_hit, ui_hit(UI_HIT_TAB, (u32)it));
        CLAY_TEXT(ui_str(dbg->files[it].name), CLAY_TEXT_CONFIG({
          .fontId = UI_FONT_UI,
          .fontSize = 13,
          .textColor = active ? ui_theme.fg.strong : ui_theme.fg.primary,
        }));
      }
    }
  }
}

static void ui_source_line(dbg_t* dbg, hl_line_t* source_line, u32 line) {
  dbg_breakpoint_t* bp = dbg_find_breakpoint(dbg, dbg->active_file, line);
  bool current = dbg->active_file == dbg->current_file && line == dbg->current_line;

  CLAY(CLAY_IDI("Line", line), {
    .layout = {
      .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED(UI_LINE_HEIGHT) },
      .childAlignment = { .y = CLAY_ALIGN_Y_CENTER },
    },
    .backgroundColor = current ? ui_theme.current.line : ui_theme.transparent,
  }) {
    CLAY(CLAY_IDI("Gutter", line), {
      .layout = {
        .sizing = { CLAY_SIZING_FIXED(24), CLAY_SIZING_GROW(0) },
        .childAlignment = { CLAY_ALIGN_X_CENTER, CLAY_ALIGN_Y_CENTER },
      },
    }) {
      Clay_OnHover(ui_handle_hit, ui_hit(UI_HIT_GUTTER, line));
      bool ghost = !bp && Clay_Hovered();
      if (bp || ghost) {
        CLAY_AUTO_ID({
          .layout = { .sizing = { CLAY_SIZING_FIXED(12), CLAY_SIZING_FIXED(12) } },
          .backgroundColor = ghost ? ui_theme.danger.ghost : (bp->active ? ui_theme.danger.solid : ui_theme.transparent),
          .cornerRadius = CLAY_CORNER_RADIUS(6),
          .border = {
            .color = ghost ? ui_theme.danger.ghost : ui_theme.danger.solid,
            .width = (bp && !bp->active) ? (Clay_BorderWidth)CLAY_BORDER_OUTSIDE(2) : (Clay_BorderWidth)sp_zero,
          },
        });
      }
    }

    CLAY(CLAY_IDI("LineNum", line), {
      .layout = {
        .sizing = { CLAY_SIZING_FIXED(40), CLAY_SIZING_GROW(0) },
        .childAlignment = { CLAY_ALIGN_X_RIGHT, CLAY_ALIGN_Y_CENTER },
      },
    }) {
      CLAY_TEXT(ui_u32(line), CLAY_TEXT_CONFIG({
        .fontId = UI_FONT_CODE,
        .fontSize = 13,
        .textColor = current ? ui_theme.fg.primary : ui_theme.fg.muted,
      }));
    }

    CLAY(CLAY_IDI("LineArrow", line), {
      .layout = {
        .sizing = { CLAY_SIZING_FIXED(26), CLAY_SIZING_GROW(0) },
        .childAlignment = { CLAY_ALIGN_X_CENTER, CLAY_ALIGN_Y_CENTER },
      },
    }) {
      if (current) {
        CLAY_TEXT(CLAY_STRING("▶"), CLAY_TEXT_CONFIG({
          .fontId = UI_FONT_CODE,
          .fontSize = 12,
          .textColor = ui_theme.current.arrow,
        }));
      }
    }

    sp_da_for(source_line->spans, it) {
      hl_span_t* span = &source_line->spans[it];
      CLAY_TEXT(ui_str(span->text), CLAY_TEXT_CONFIG({
        .fontId = UI_FONT_CODE,
        .fontSize = 14,
        .textColor = ui_token_colors[span->token],
        .wrapMode = CLAY_TEXT_WRAP_NONE,
      }));
    }
  }
}

static void ui_spacer(u32 height) {
  if (!height) return;
  CLAY_AUTO_ID({
    .layout = { .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED((f32)height) } },
  });
}

static void ui_source(dbg_t* dbg) {
  Clay_ElementData source_data = Clay_GetElementData(CLAY_ID("Source"));

  CLAY(CLAY_ID("Source"), {
    .layout = {
      .layoutDirection = CLAY_TOP_TO_BOTTOM,
      .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_GROW(0) },
      .padding = { 0, 0, 6, 6 },
    },
    .backgroundColor = ui_theme.bg.app,
    .clip = { .horizontal = true, .vertical = true, .childOffset = Clay_GetScrollOffset() },
  }) {
    dbg_file_t* file = dbg_active_file(dbg);
    u32 num_lines = (u32)sp_da_size(file->hl.lines);

    hl_range_t range = hl_visible((hl_viewport_t) {
      .scroll = -Clay_GetScrollOffset().y,
      .height = source_data.boundingBox.height,
      .line_height = UI_LINE_HEIGHT,
      .padding = 6,
      .num_lines = num_lines,
      .overscan = 4,
    });

    ui_spacer(range.first * UI_LINE_HEIGHT);
    sp_for_range(it, range.first, range.first + range.count) {
      ui_source_line(dbg, &file->hl.lines[it], it + 1);
    }
    ui_spacer((num_lines - (range.first + range.count)) * UI_LINE_HEIGHT);
  }
}

static void ui_editor(dbg_t* dbg) {
  CLAY(CLAY_ID("Editor"), {
    .layout = {
      .layoutDirection = CLAY_TOP_TO_BOTTOM,
      .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_GROW(0) },
    },
  }) {
    ui_tab_bar(dbg);
    CLAY(CLAY_ID("TabDivider"), {
      .layout = { .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED(1) } },
      .backgroundColor = ui_theme.border.strong,
    });
    ui_source(dbg);
  }
}

static void ui_watches(dbg_t* dbg) {
  CLAY(CLAY_ID("Watches"), {
    .layout = {
      .layoutDirection = CLAY_TOP_TO_BOTTOM,
      .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_PERCENT(0.55f) },
    },
    .backgroundColor = ui_theme.bg.panel,
  }) {
    ui_panel_header(CLAY_STRING("Watch"));

    CLAY(CLAY_ID("WatchColumns"), {
      .layout = {
        .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED(UI_ROW_HEIGHT) },
        .padding = { 0, 8, 0, 0 },
      },
      .border = { .color = ui_theme.border.strong, .width = { .bottom = 1 } },
    }) {
      ui_cell(CLAY_SIZING_PERCENT(0.24f), sp_str_lit("Name"), ui_theme.fg.muted, UI_FONT_UI);
      ui_cell(CLAY_SIZING_PERCENT(0.28f), sp_str_lit("Type"), ui_theme.fg.muted, UI_FONT_UI);
      ui_cell(CLAY_SIZING_GROW(0), sp_str_lit("Value"), ui_theme.fg.muted, UI_FONT_UI);
    }

    CLAY(CLAY_ID("WatchRows"), {
      .layout = {
        .layoutDirection = CLAY_TOP_TO_BOTTOM,
        .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_GROW(0) },
      },
      .clip = { .vertical = true, .childOffset = Clay_GetScrollOffset() },
    }) {
      sp_da_for(dbg->watches, it) {
        dbg_watch_t* watch = &dbg->watches[it];
        CLAY(CLAY_IDI("WatchRow", (u32)it), {
          .layout = {
            .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED(UI_ROW_HEIGHT) },
            .padding = { 0, 8, 0, 0 },
          },
          .backgroundColor = Clay_Hovered() ? ui_theme.bg.hover : ui_theme.transparent,
          .border = { .color = ui_theme.border.subtle, .width = { .bottom = 1 } },
        }) {
          ui_cell(CLAY_SIZING_PERCENT(0.24f), watch->name, ui_theme.fg.primary, UI_FONT_UI);
          ui_cell(CLAY_SIZING_PERCENT(0.28f), watch->type, ui_theme.fg.muted, UI_FONT_CODE);
          ui_cell(CLAY_SIZING_GROW(0), watch->value, ui_theme.fg.code, UI_FONT_CODE);
        }
      }

      CLAY(CLAY_ID("WatchAdd"), {
        .layout = {
          .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED(UI_ROW_HEIGHT) },
        },
      }) {
        ui_cell(CLAY_SIZING_GROW(0), sp_str_lit("Add item to watch"), ui_theme.fg.muted, UI_FONT_UI);
      }
    }
  }
}

static void ui_breakpoints(dbg_t* dbg) {
  CLAY(CLAY_ID("Breakpoints"), {
    .layout = {
      .layoutDirection = CLAY_TOP_TO_BOTTOM,
      .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_GROW(0) },
    },
    .backgroundColor = ui_theme.bg.panel,
  }) {
    ui_panel_header(CLAY_STRING("Breakpoints"));

    CLAY(CLAY_ID("BpColumns"), {
      .layout = {
        .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED(UI_ROW_HEIGHT) },
      },
      .border = { .color = ui_theme.border.strong, .width = { .bottom = 1 } },
    }) {
      CLAY_AUTO_ID({ .layout = { .sizing = { CLAY_SIZING_FIXED(32), CLAY_SIZING_GROW(0) } } });
      ui_cell(CLAY_SIZING_PERCENT(0.34f), sp_str_lit("Name"), ui_theme.fg.muted, UI_FONT_UI);
      ui_cell(CLAY_SIZING_GROW(0), sp_str_lit("Condition"), ui_theme.fg.muted, UI_FONT_UI);
      ui_cell_aligned(CLAY_SIZING_FIXED(52), sp_str_lit("Hits"), ui_theme.fg.muted, UI_FONT_UI, CLAY_ALIGN_X_RIGHT);
    }

    CLAY(CLAY_ID("BpRows"), {
      .layout = {
        .layoutDirection = CLAY_TOP_TO_BOTTOM,
        .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_GROW(0) },
      },
      .clip = { .vertical = true, .childOffset = Clay_GetScrollOffset() },
    }) {
      sp_da_for(dbg->breakpoints, it) {
        dbg_breakpoint_t* bp = &dbg->breakpoints[it];
        CLAY(CLAY_IDI("BpRow", (u32)it), {
          .layout = {
            .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED(UI_ROW_HEIGHT) },
            .childAlignment = { .y = CLAY_ALIGN_Y_CENTER },
          },
          .backgroundColor = Clay_Hovered() ? ui_theme.bg.hover : ui_theme.transparent,
          .border = { .color = ui_theme.border.subtle, .width = { .bottom = 1 } },
        }) {
          CLAY(CLAY_IDI("BpToggle", (u32)it), {
            .layout = {
              .sizing = { CLAY_SIZING_FIXED(32), CLAY_SIZING_GROW(0) },
              .childAlignment = { CLAY_ALIGN_X_CENTER, CLAY_ALIGN_Y_CENTER },
            },
          }) {
            Clay_OnHover(ui_handle_hit, ui_hit(UI_HIT_BP_TOGGLE, (u32)it));
            CLAY(CLAY_IDI("BpCheck", (u32)it), {
              .layout = {
                .sizing = { CLAY_SIZING_FIXED(14), CLAY_SIZING_FIXED(14) },
                .childAlignment = { CLAY_ALIGN_X_CENTER, CLAY_ALIGN_Y_CENTER },
              },
              .backgroundColor = bp->active ? ui_theme.accent : ui_theme.transparent,
              .cornerRadius = CLAY_CORNER_RADIUS(3),
              .border = {
                .color = bp->active ? ui_theme.accent : ui_theme.fg.muted,
                .width = CLAY_BORDER_OUTSIDE(1),
              },
            }) {
              if (bp->active) {
                CLAY_TEXT(CLAY_STRING("✓"), CLAY_TEXT_CONFIG({
                  .fontId = UI_FONT_CODE,
                  .fontSize = 11,
                  .textColor = ui_theme.fg.strong,
                }));
              }
            }
          }

          CLAY(CLAY_IDI("BpName", (u32)it), {
            .layout = {
              .sizing = { CLAY_SIZING_PERCENT(0.34f), CLAY_SIZING_GROW(0) },
              .padding = { 10, 0, 0, 0 },
              .childGap = 6,
              .childAlignment = { .y = CLAY_ALIGN_Y_CENTER },
            },
            .clip = { .horizontal = true },
          }) {
            CLAY_AUTO_ID({
              .layout = { .sizing = { CLAY_SIZING_FIXED(10), CLAY_SIZING_FIXED(10) } },
              .backgroundColor = bp->active ? ui_theme.danger.solid : ui_theme.danger.ghost,
              .cornerRadius = CLAY_CORNER_RADIUS(5),
            });
            sp_str_t name = sp_fmt(ui_frame, "{}, line {}",
              sp_fmt_str(dbg->files[bp->file].name),
              sp_fmt_uint(bp->line)).value;
            CLAY_TEXT(ui_str(name), CLAY_TEXT_CONFIG({
              .fontId = UI_FONT_UI,
              .fontSize = 13,
              .textColor = ui_theme.fg.primary,
              .wrapMode = CLAY_TEXT_WRAP_NONE,
            }));
          }

          ui_cell(CLAY_SIZING_GROW(0), bp->condition, ui_theme.fg.muted, UI_FONT_CODE);
          ui_cell_aligned(CLAY_SIZING_FIXED(52), bp->hit_count ? sp_fmt(ui_frame, "{}", sp_fmt_uint(bp->hit_count)).value : sp_str_lit(""), ui_theme.fg.primary, UI_FONT_UI, CLAY_ALIGN_X_RIGHT);
        }
      }
    }
  }
}

static void ui_sidebar(dbg_t* dbg) {
  CLAY(CLAY_ID("Sidebar"), {
    .layout = {
      .layoutDirection = CLAY_TOP_TO_BOTTOM,
      .sizing = { CLAY_SIZING_FIXED(UI_SIDEBAR_WIDTH), CLAY_SIZING_GROW(0) },
      .childGap = 1,
    },
    .backgroundColor = ui_theme.border.strong,
  }) {
    ui_watches(dbg);
    ui_breakpoints(dbg);
  }
}

Clay_RenderCommandArray ui_build(dbg_t* dbg, sp_mem_t frame) {
  ui_dbg = dbg;
  ui_frame = frame;

  Clay_BeginLayout();

  CLAY(CLAY_ID("Root"), {
    .layout = {
      .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_GROW(0) },
      .childGap = 1,
    },
    .backgroundColor = ui_theme.border.strong,
  }) {
    ui_editor(dbg);
    ui_sidebar(dbg);
  }

  return Clay_EndLayout();
}
