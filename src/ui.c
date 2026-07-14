#include "ui.h"

typedef enum {
  UI_HIT_NONE,
  UI_HIT_TAB,
  UI_HIT_GUTTER,
  UI_HIT_BP_TOGGLE,
  UI_HIT_ARGS,
  UI_HIT_WATCH_ADD,
  UI_HIT_WATCH_TOGGLE,
  UI_HIT_WATCH_EXPAND,
  UI_HIT_FRAME,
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
  struct {
    Clay_Color line;
    Clay_Color cursor_bg;
    Clay_Color cursor_fg;
  } edit;
  struct {
    Clay_Color selected;
  } pick;
  Clay_Color search;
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
  .edit = {
    .line      = { 255, 255, 255, 10 },
    .cursor_bg = { 212, 212, 212, 255 },
    .cursor_fg = { 30, 30, 30, 255 },
  },
  .pick = {
    .selected = { 0, 122, 204, 70 },
  },
  .search = { 0, 122, 204, 80 },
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
#define UI_PICK_PREVIEW_MAX_LINES 64
#define UI_PICK_LIST_ROWS 12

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
      dbg_open_file(ui_dbg, index);
    } break;
    case UI_HIT_GUTTER: {
      dbg_toggle_breakpoint(ui_dbg, ui_dbg->active_file, index);
    } break;
    case UI_HIT_BP_TOGGLE: {
      dbg_apply(ui_dbg, (act_t) { .kind = ACT_BP_ACTIVE, .bp = { .index = index, .active = !ui_dbg->breakpoints[index].active } });
    } break;
    case UI_HIT_ARGS: {
      dbg_apply(ui_dbg, (act_t) { .kind = ACT_ARGS_EDIT });
    } break;
    case UI_HIT_WATCH_ADD: {
      dbg_apply(ui_dbg, (act_t) { .kind = ACT_WATCH_EDIT });
    } break;
    case UI_HIT_WATCH_TOGGLE: {
      dbg_apply(ui_dbg, (act_t) { .kind = ACT_WATCH_TOGGLE, .watch = { .index = index } });
    } break;
    case UI_HIT_WATCH_EXPAND: {
      dbg_apply(ui_dbg, (act_t) { .kind = ACT_WATCH_EXPAND, .watch = { .index = index } });
    } break;
    case UI_HIT_FRAME: {
      dbg_apply(ui_dbg, (act_t) { .kind = ACT_FRAME_SELECT, .frame = { .index = index } });
    } break;
  }

  proj_sync(ui_dbg);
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

static void ui_code_text(sp_str_t text, Clay_Color color) {
  CLAY_TEXT(ui_str(text), CLAY_TEXT_CONFIG({
    .fontId = UI_FONT_CODE,
    .fontSize = 14,
    .textColor = color,
    .wrapMode = CLAY_TEXT_WRAP_NONE,
  }));
}

static void ui_edit_inline(dbg_t* dbg, Clay_ElementId id) {
  CLAY(id, {
    .layout = {
      .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_GROW(0) },
      .padding = { 10, 10, 0, 0 },
      .childAlignment = { .y = CLAY_ALIGN_Y_CENTER },
    },
    .clip = { .horizontal = true },
  }) {
    sp_str_t text = { .data = dbg->edit.text, .len = (u32)sp_da_size(dbg->edit.text) };
    if (!sp_str_empty(text)) {
      ui_code_text(text, ui_theme.fg.strong);
    }
    CLAY_AUTO_ID({
      .layout = { .sizing = { CLAY_SIZING_FIXED(8), CLAY_SIZING_FIXED(16) } },
      .backgroundColor = ui_theme.edit.cursor_bg,
    });
  }
}

static void ui_cursor_block(sp_str_t ch) {
  CLAY_AUTO_ID({
    .layout = {
      .sizing = { sp_str_empty(ch) ? CLAY_SIZING_FIXED(8) : CLAY_SIZING_FIT(0), CLAY_SIZING_FIXED(UI_LINE_HEIGHT - 2) },
      .childAlignment = { .y = CLAY_ALIGN_Y_CENTER },
    },
    .backgroundColor = ui_theme.edit.cursor_bg,
  }) {
    if (!sp_str_empty(ch)) {
      ui_code_text(ch, ui_theme.edit.cursor_fg);
    }
  }
}

static sp_str_t ui_search_query(dbg_t* dbg) {
  if (dbg->edit.open && dbg->edit.target == DBG_EDIT_SEARCH) {
    return (sp_str_t) { .data = dbg->edit.text, .len = (u32)sp_da_size(dbg->edit.text) };
  }
  return dbg->search;
}

#define UI_LINE_MATCH_CAP 64

typedef struct {
  u32 starts [UI_LINE_MATCH_CAP];
  u32 count;
  u32 len;
} ui_matches_t;

static ui_matches_t ui_line_matches(sp_str_t text, sp_str_t query) {
  ui_matches_t matches = sp_zero;
  matches.len = query.len;
  if (sp_str_empty(query)) return matches;

  u32 from = 0;
  while (from + query.len <= text.len && matches.count < UI_LINE_MATCH_CAP) {
    s32 found = sp_str_find(sp_str_sub(text, (s32)from, (s32)(text.len - from)), query);
    if (found == SP_STR_NO_MATCH) break;
    matches.starts[matches.count++] = from + (u32)found;
    from = from + (u32)found + query.len;
  }
  return matches;
}

static bool ui_match_at(ui_matches_t* matches, u32 col) {
  sp_for(it, matches->count) {
    if (col >= matches->starts[it] && col < matches->starts[it] + matches->len) return true;
  }
  return false;
}

static u32 ui_match_boundary(ui_matches_t* matches, u32 col, u32 end) {
  u32 boundary = end;
  sp_for(it, matches->count) {
    u32 start = matches->starts[it];
    u32 stop = start + matches->len;
    if (start > col && start < boundary) boundary = start;
    if (stop > col && stop < boundary) boundary = stop;
  }
  return boundary;
}

static void ui_code_spans(hl_line_t* source_line, sp_str_t query, bool with_cursor, u32 cursor_col) {
  ui_matches_t matches = ui_line_matches(source_line->text, query);

  u32 col = 0;
  sp_da_for(source_line->spans, it) {
    hl_span_t* span = &source_line->spans[it];
    u32 end = col + span->text.len;
    u32 pos = col;
    while (pos < end) {
      if (with_cursor && pos == cursor_col) {
        ui_cursor_block(sp_str_sub(span->text, (s32)(pos - col), 1));
        pos++;
        continue;
      }
      u32 stop = ui_match_boundary(&matches, pos, end);
      if (with_cursor && cursor_col > pos && cursor_col < stop) {
        stop = cursor_col;
      }
      sp_str_t text = sp_str_sub(span->text, (s32)(pos - col), (s32)(stop - pos));
      if (ui_match_at(&matches, pos)) {
        CLAY_AUTO_ID({
          .layout = {
            .sizing = { CLAY_SIZING_FIT(0), CLAY_SIZING_GROW(0) },
            .childAlignment = { .y = CLAY_ALIGN_Y_CENTER },
          },
          .backgroundColor = ui_theme.search,
        }) {
          ui_code_text(text, ui_token_colors[span->token]);
        }
      }
      else {
        ui_code_text(text, ui_token_colors[span->token]);
      }
      pos = stop;
    }
    col = end;
  }
  if (with_cursor && !col) {
    ui_cursor_block(sp_str_lit(""));
  }
}

static void ui_source_line(dbg_t* dbg, hl_line_t* source_line, u32 line) {
  dbg_breakpoint_t* bp = dbg_find_breakpoint(dbg, dbg->active_file, line);
  bool current = dbg->active_file == dbg->current_file && line == dbg->current_line;
  bool cursor = line == dbg->cursor.line + 1;

  CLAY(CLAY_IDI("Line", line), {
    .layout = {
      .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED(UI_LINE_HEIGHT) },
      .childAlignment = { .y = CLAY_ALIGN_Y_CENTER },
    },
    .backgroundColor = current ? ui_theme.current.line : (cursor ? ui_theme.edit.line : ui_theme.transparent),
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

    ui_code_spans(source_line, ui_search_query(dbg), cursor, dbg->cursor.col);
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
  f32 view_height = source_data.boundingBox.height - 12;
  dbg->view_lines = view_height > 0 ? (u32)(view_height / UI_LINE_HEIGHT) : 0;

  f32 scroll = (f32)dbg->scroll * UI_LINE_HEIGHT;

  CLAY(CLAY_ID("Source"), {
    .layout = {
      .layoutDirection = CLAY_TOP_TO_BOTTOM,
      .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_GROW(0) },
      .padding = { 0, 0, 6, 6 },
    },
    .backgroundColor = ui_theme.bg.app,
    .clip = { .horizontal = true, .vertical = true, .childOffset = { 0, -scroll } },
  }) {
    dbg_file_t* file = dbg_active_file(dbg);
    if (file) {
      u32 num_lines = (u32)sp_da_size(file->hl.lines);

      hl_range_t range = hl_visible((hl_viewport_t) {
        .scroll = scroll,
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

static void ui_watch_cell(Clay_SizingAxis width, sp_str_t text, Clay_Color color, u16 font, ui_hit_kind_t kind, u32 index) {
  CLAY_AUTO_ID({
    .layout = {
      .sizing = { width, CLAY_SIZING_GROW(0) },
      .padding = { 10, 10, 0, 0 },
      .childAlignment = { .y = CLAY_ALIGN_Y_CENTER },
    },
    .clip = { .horizontal = true },
  }) {
    Clay_OnHover(ui_handle_hit, ui_hit(kind, index));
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

static void ui_watch_name(dbg_t* dbg, dbg_watch_t* watch, u32 index) {
  CLAY_AUTO_ID({
    .layout = {
      .sizing = { CLAY_SIZING_PERCENT(0.24f), CLAY_SIZING_GROW(0) },
      .padding = { (u16)(10 + watch->depth * 12), 10, 0, 0 },
      .childGap = 6,
      .childAlignment = { .y = CLAY_ALIGN_Y_CENTER },
    },
    .clip = { .horizontal = true },
  }) {
    (void)dbg;
    Clay_OnHover(ui_handle_hit, ui_hit(UI_HIT_WATCH_EXPAND, index));
    if (watch->expandable) {
      CLAY_TEXT(watch->expanded ? CLAY_STRING("-") : CLAY_STRING("+"), CLAY_TEXT_CONFIG({
        .fontId = UI_FONT_UI,
        .fontSize = 13,
        .textColor = ui_theme.fg.muted,
        .wrapMode = CLAY_TEXT_WRAP_NONE,
      }));
    }
    CLAY_TEXT(ui_str(watch->name), CLAY_TEXT_CONFIG({
      .fontId = UI_FONT_UI,
      .fontSize = 13,
      .textColor = ui_theme.fg.primary,
      .wrapMode = CLAY_TEXT_WRAP_NONE,
    }));
  }
}

static void ui_watches(dbg_t* dbg) {
  // Only the visible window of watch rows exists; spacers stand in for the
  // rows scrolled out of view so the scrollbar geometry stays honest.
  Clay_ScrollContainerData scroll = Clay_GetScrollContainerData(Clay_GetElementId(CLAY_STRING("WatchRows")));
  u64 first = 0;
  u32 count = 64;
  if (scroll.found) {
    f32 offset = scroll.scrollPosition ? -scroll.scrollPosition->y : 0.0f;
    if (offset < 0.0f) offset = 0.0f;
    first = (u64)(offset / UI_ROW_HEIGHT);
    count = (u32)(scroll.scrollContainerDimensions.height / UI_ROW_HEIGHT) + 2;
  }
  dbg_watch_window(dbg, first, count);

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
      if (dbg->watch_first) {
        CLAY(CLAY_ID("WatchPadTop"), {
          .layout = { .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED((f32)(dbg->watch_first * UI_ROW_HEIGHT)) } },
        });
      }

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
          ui_watch_name(dbg, watch, (u32)it);
          ui_watch_cell(CLAY_SIZING_PERCENT(0.28f), watch->type, ui_theme.fg.muted, UI_FONT_CODE, UI_HIT_WATCH_TOGGLE, (u32)it);
          ui_watch_cell(CLAY_SIZING_GROW(0), watch->value, ui_theme.fg.code, UI_FONT_CODE, UI_HIT_WATCH_TOGGLE, (u32)it);
        }
      }

      u64 shown = dbg->watch_first + sp_da_size(dbg->watches);
      if (dbg->watch_total > shown) {
        CLAY(CLAY_ID("WatchPadBottom"), {
          .layout = { .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED((f32)((dbg->watch_total - shown) * UI_ROW_HEIGHT)) } },
        });
      }

      CLAY(CLAY_ID("WatchAdd"), {
        .layout = {
          .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED(UI_ROW_HEIGHT) },
        },
        .backgroundColor = Clay_Hovered() ? ui_theme.bg.hover : ui_theme.transparent,
      }) {
        Clay_OnHover(ui_handle_hit, ui_hit(UI_HIT_WATCH_ADD, 0));
        if (dbg->edit.open && dbg->edit.target == DBG_EDIT_WATCH) {
          ui_edit_inline(dbg, CLAY_ID("WatchAddEdit"));
        }
        else {
          ui_cell(CLAY_SIZING_GROW(0), sp_str_lit("Add item to watch"), ui_theme.fg.muted, UI_FONT_UI);
        }
      }
    }
  }
}

static void ui_stack(dbg_t* dbg) {
  CLAY(CLAY_ID("Stack"), {
    .layout = {
      .layoutDirection = CLAY_TOP_TO_BOTTOM,
      .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_GROW(0) },
    },
    .backgroundColor = ui_theme.bg.panel,
  }) {
    ui_panel_header(CLAY_STRING("Call Stack"));

    CLAY(CLAY_ID("StackRows"), {
      .layout = {
        .layoutDirection = CLAY_TOP_TO_BOTTOM,
        .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_GROW(0) },
      },
      .clip = { .vertical = true, .childOffset = Clay_GetScrollOffset() },
    }) {
      sp_da_for(dbg->frames, it) {
        dbg_frame_t* frame = &dbg->frames[it];
        bool active = (u32)it == dbg->frame_active;
        CLAY(CLAY_IDI("StackRow", (u32)it), {
          .layout = {
            .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED(UI_ROW_HEIGHT) },
            .childAlignment = { .y = CLAY_ALIGN_Y_CENTER },
          },
          .backgroundColor = Clay_Hovered() ? ui_theme.bg.hover : ui_theme.transparent,
          .border = { .color = ui_theme.border.subtle, .width = { .bottom = 1 } },
        }) {
          Clay_OnHover(ui_handle_hit, ui_hit(UI_HIT_FRAME, (u32)it));

          CLAY(CLAY_IDI("StackArrow", (u32)it), {
            .layout = {
              .sizing = { CLAY_SIZING_FIXED(26), CLAY_SIZING_GROW(0) },
              .childAlignment = { CLAY_ALIGN_X_CENTER, CLAY_ALIGN_Y_CENTER },
            },
          }) {
            if (active) {
              CLAY_TEXT(CLAY_STRING("▶"), CLAY_TEXT_CONFIG({
                .fontId = UI_FONT_CODE,
                .fontSize = 12,
                .textColor = ui_theme.current.arrow,
              }));
            }
          }

          ui_cell(CLAY_SIZING_PERCENT(0.44f), frame->function, active ? ui_theme.fg.strong : ui_theme.fg.primary, UI_FONT_CODE);
          sp_str_t where = sp_str_empty(frame->file)
            ? sp_str_lit("")
            : sp_fmt(ui_frame, "{}:{}", sp_fmt_str(sp_fs_get_name(frame->file)), sp_fmt_uint(frame->line)).value;
          ui_cell(CLAY_SIZING_GROW(0), where, ui_theme.fg.muted, UI_FONT_CODE);
        }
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

static void ui_pick_preview(dbg_t* dbg) {
  CLAY(CLAY_ID("PickPreview"), {
    .layout = {
      .layoutDirection = CLAY_TOP_TO_BOTTOM,
      .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_GROW(0) },
      .padding = { 10, 10, 6, 6 },
    },
    .backgroundColor = ui_theme.bg.app,
    .clip = { .horizontal = true, .vertical = true },
  }) {
    pick_entry_t* entry = pick_selected(&dbg->pick);
    hl_source_t* source = SP_NULLPTR;
    if (entry) {
      switch (dbg_pick_kind(entry->data)) {
        case DBG_PICK_FILE: {
          source = &dbg->files[dbg_pick_index(entry->data)].hl;
        } break;
        case DBG_PICK_PATH: {
          source = dbg_preview_path(dbg, entry->label);
        } break;
        case DBG_PICK_BINARY: {
        } break;
        case DBG_PICK_PROJECT: {
        } break;
        case DBG_PICK_VIZ: {
        } break;
      }
    }

    if (source) {
      sp_da_for(source->lines, it) {
        if (it >= UI_PICK_PREVIEW_MAX_LINES) break;
        CLAY(CLAY_IDI("PickPreviewLine", (u32)it), {
          .layout = {
            .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED(UI_LINE_HEIGHT) },
            .childAlignment = { .y = CLAY_ALIGN_Y_CENTER },
          },
        }) {
          ui_code_spans(&source->lines[it], sp_zero_s(sp_str_t), false, 0);
        }
      }
    }
  }
}

static void ui_pick_list(dbg_t* dbg) {
  pick_t* pick = &dbg->pick;
  CLAY(CLAY_ID("PickList"), {
    .layout = {
      .layoutDirection = CLAY_TOP_TO_BOTTOM,
      .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIT(0) },
    },
    .backgroundColor = ui_theme.bg.panel,
    .border = { .color = ui_theme.border.strong, .width = { .top = 1 } },
  }) {
    u32 count = (u32)sp_da_size(pick->matches);
    u32 start = count > UI_PICK_LIST_ROWS ? count - UI_PICK_LIST_ROWS : 0;
    if (pick->cursor < start) start = pick->cursor;
    u32 end = sp_min(start + UI_PICK_LIST_ROWS, count);

    sp_for_range(it, start, end) {
      bool selected = (u32)it == pick->cursor;
      CLAY(CLAY_IDI("PickRow", (u32)it), {
        .layout = {
          .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED(UI_ROW_HEIGHT) },
          .padding = { 10, 10, 0, 0 },
          .childGap = 8,
          .childAlignment = { .y = CLAY_ALIGN_Y_CENTER },
        },
        .backgroundColor = selected ? ui_theme.pick.selected : ui_theme.transparent,
      }) {
        CLAY_TEXT(CLAY_STRING(">"), CLAY_TEXT_CONFIG({
          .fontId = UI_FONT_CODE,
          .fontSize = 13,
          .textColor = selected ? ui_theme.accent : ui_theme.transparent,
        }));
        CLAY_TEXT(ui_str(pick->entries[pick->matches[it].entry].label), CLAY_TEXT_CONFIG({
          .fontId = UI_FONT_UI,
          .fontSize = 13,
          .textColor = selected ? ui_theme.fg.strong : ui_theme.fg.primary,
        }));
      }
    }
  }
}

static void ui_pick_input(dbg_t* dbg) {
  CLAY(CLAY_ID("PickInput"), {
    .layout = {
      .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED(32) },
      .padding = { 10, 10, 0, 0 },
      .childGap = 8,
      .childAlignment = { .y = CLAY_ALIGN_Y_CENTER },
    },
    .backgroundColor = ui_theme.bg.header,
    .border = { .color = ui_theme.border.strong, .width = { .top = 1 } },
  }) {
    CLAY_TEXT(CLAY_STRING(">"), CLAY_TEXT_CONFIG({
      .fontId = UI_FONT_CODE,
      .fontSize = 14,
      .textColor = ui_theme.accent,
    }));
    sp_str_t query = pick_query(&dbg->pick);
    if (!sp_str_empty(query)) {
      ui_code_text(query, ui_theme.fg.strong);
    }
    CLAY_AUTO_ID({
      .layout = { .sizing = { CLAY_SIZING_FIXED(8), CLAY_SIZING_FIXED(16) } },
      .backgroundColor = ui_theme.edit.cursor_bg,
    });
  }
}

static void ui_pick_modal(dbg_t* dbg) {
  if (!dbg->pick.open) return;

  Clay_ElementData root_data = Clay_GetElementData(CLAY_ID("Root"));
  f32 root_width = root_data.boundingBox.width > 0 ? root_data.boundingBox.width : 1600;
  f32 root_height = root_data.boundingBox.height > 0 ? root_data.boundingBox.height : 1000;

  CLAY(CLAY_ID("PickModal"), {
    .layout = {
      .layoutDirection = CLAY_TOP_TO_BOTTOM,
      .sizing = { CLAY_SIZING_FIXED(root_width * 0.55f), CLAY_SIZING_FIXED(root_height * 0.65f) },
    },
    .floating = {
      .attachTo = CLAY_ATTACH_TO_ROOT,
      .attachPoints = { CLAY_ATTACH_POINT_CENTER_CENTER, CLAY_ATTACH_POINT_CENTER_CENTER },
      .zIndex = 10,
    },
    .backgroundColor = ui_theme.bg.panel,
    .cornerRadius = CLAY_CORNER_RADIUS(6),
    .border = { .color = ui_theme.accent, .width = CLAY_BORDER_OUTSIDE(1) },
  }) {
    ui_pick_preview(dbg);
    ui_pick_list(dbg);
    ui_pick_input(dbg);
  }
}

static void ui_search_bar(dbg_t* dbg) {
  if (!dbg->edit.open || dbg->edit.target != DBG_EDIT_SEARCH) return;

  CLAY(CLAY_ID("SearchBar"), {
    .layout = {
      .sizing = { CLAY_SIZING_FIT(0), CLAY_SIZING_FIXED(UI_ROW_HEIGHT) },
      .padding = { 10, 10, 0, 0 },
      .childAlignment = { .y = CLAY_ALIGN_Y_CENTER },
    },
    .floating = {
      .attachTo = CLAY_ATTACH_TO_ROOT,
      .attachPoints = { CLAY_ATTACH_POINT_LEFT_BOTTOM, CLAY_ATTACH_POINT_LEFT_BOTTOM },
      .zIndex = 10,
    },
    .backgroundColor = ui_theme.bg.panel,
    .border = { .color = ui_theme.accent, .width = CLAY_BORDER_OUTSIDE(1) },
  }) {
    CLAY_TEXT(CLAY_STRING("/"), CLAY_TEXT_CONFIG({
      .fontId = UI_FONT_CODE,
      .fontSize = 14,
      .textColor = ui_theme.accent,
    }));
    sp_str_t text = { .data = dbg->edit.text, .len = (u32)sp_da_size(dbg->edit.text) };
    if (!sp_str_empty(text)) {
      ui_code_text(text, ui_theme.fg.strong);
    }
    CLAY_AUTO_ID({
      .layout = { .sizing = { CLAY_SIZING_FIXED(8), CLAY_SIZING_FIXED(16) } },
      .backgroundColor = ui_theme.edit.cursor_bg,
    });
  }
}

static void ui_session(dbg_t* dbg) {
  CLAY(CLAY_ID("Session"), {
    .layout = {
      .layoutDirection = CLAY_TOP_TO_BOTTOM,
      .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIT(0) },
    },
    .backgroundColor = ui_theme.bg.panel,
  }) {
    ui_panel_header(CLAY_STRING("Session"));

    CLAY(CLAY_ID("SessionExe"), {
      .layout = {
        .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED(UI_ROW_HEIGHT) },
      },
      .border = { .color = ui_theme.border.subtle, .width = { .bottom = 1 } },
    }) {
      ui_cell(CLAY_SIZING_PERCENT(0.24f), sp_str_lit("Executable"), ui_theme.fg.muted, UI_FONT_UI);
      ui_cell(CLAY_SIZING_GROW(0), dbg_display_path(dbg, dbg->binary), ui_theme.fg.code, UI_FONT_CODE);
    }

    CLAY(CLAY_ID("SessionArgs"), {
      .layout = {
        .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED(UI_ROW_HEIGHT) },
      },
      .backgroundColor = Clay_Hovered() ? ui_theme.bg.hover : ui_theme.transparent,
      .border = { .color = ui_theme.border.subtle, .width = { .bottom = 1 } },
    }) {
      Clay_OnHover(ui_handle_hit, ui_hit(UI_HIT_ARGS, 0));
      ui_cell(CLAY_SIZING_PERCENT(0.24f), sp_str_lit("Arguments"), ui_theme.fg.muted, UI_FONT_UI);
      if (dbg->edit.open && dbg->edit.target == DBG_EDIT_ARGS) {
        ui_edit_inline(dbg, CLAY_ID("SessionArgsEdit"));
      }
      else {
        ui_cell(CLAY_SIZING_GROW(0), dbg->args, ui_theme.fg.code, UI_FONT_CODE);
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
    ui_session(dbg);
    ui_watches(dbg);
    ui_stack(dbg);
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
    ui_pick_modal(dbg);
    ui_search_bar(dbg);
  }

  return Clay_EndLayout();
}
