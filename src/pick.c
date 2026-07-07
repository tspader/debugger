#include "pick.h"

#define PICK_SCORE_START       16
#define PICK_SCORE_CONSECUTIVE 8
#define PICK_SCORE_SEPARATOR   4

void pick_init(pick_t* pick, sp_mem_t mem) {
  *pick = sp_zero_s(pick_t);
  pick->mem = mem;
  pick->entries = sp_da_new(mem, pick_entry_t);
  pick->matches = sp_da_new(mem, pick_match_t);
}

static bool pick_is_separator(c8 ch) {
  return ch == '_' || ch == '-' || ch == '.' || ch == ' ' || ch == '/';
}

bool pick_fuzzy(sp_str_t query, sp_str_t label, s32* score) {
  if (query.len > label.len) return false;

  s32 total = 0;
  u32 qt = 0;
  s32 last = -1;
  sp_for(it, label.len) {
    if (qt >= query.len) break;
    if (sp_c8_to_lower(label.data[it]) != sp_c8_to_lower(query.data[qt])) continue;

    total += 1;
    if (it == 0) {
      total += PICK_SCORE_START;
    }
    else if (last == (s32)it - 1 && qt > 0) {
      total += PICK_SCORE_CONSECUTIVE;
    }
    else if (pick_is_separator(label.data[it - 1])) {
      total += PICK_SCORE_SEPARATOR;
    }
    if (last >= 0) {
      total -= (s32)it - last - 1;
    }
    last = (s32)it;
    qt++;
  }
  if (qt < query.len) return false;

  *score = total - (s32)label.len;
  return true;
}

static s32 pick_match_compare(const void* a, const void* b) {
  const pick_match_t* ma = (const pick_match_t*)a;
  const pick_match_t* mb = (const pick_match_t*)b;
  if (ma->score != mb->score) return ma->score - mb->score;
  return (s32)ma->entry - (s32)mb->entry;
}

static void pick_filter(pick_t* pick) {
  sp_da_clear(pick->matches);
  sp_da_for(pick->entries, it) {
    s32 score = 0;
    if (pick_fuzzy(pick_query(pick), pick->entries[it].label, &score)) {
      sp_da_push(pick->matches, ((pick_match_t) { .entry = (u32)it, .score = score }));
    }
  }
  sp_da_sort(pick->matches, pick_match_compare);
  u64 num_matches = sp_da_size(pick->matches);
  pick->cursor = num_matches ? (u32)num_matches - 1 : 0;
  pick->dirty = false;
}

void pick_open(pick_t* pick) {
  sp_da_clear(pick->entries);
  sp_da_clear(pick->matches);
  pick->query_len = 0;
  pick->cursor = 0;
  pick->dirty = false;
  pick->open = true;
}

// Adds are deferred: entries pile up dirty and one pick_refresh folds them
// in, so bulk population costs one filter pass instead of one per entry.
void pick_add(pick_t* pick, pick_entry_t entry) {
  if (!pick->open) return;
  sp_da_push(pick->entries, entry);
  pick->dirty = true;
}

void pick_refresh(pick_t* pick) {
  if (!pick->open) return;
  if (!pick->dirty) return;

  // A cursor at the bottom keeps following the best match; anywhere else it
  // stays on the same entry as new matches stream in around it.
  u64 num_matches = sp_da_size(pick->matches);
  bool bottom = !num_matches || pick->cursor == num_matches - 1;
  u32 entry = bottom ? 0 : pick->matches[pick->cursor].entry;

  pick_filter(pick);

  if (!bottom) {
    sp_da_for(pick->matches, it) {
      if (pick->matches[it].entry == entry) {
        pick->cursor = (u32)it;
        break;
      }
    }
  }
}

void pick_close(pick_t* pick) {
  sp_da_clear(pick->entries);
  sp_da_clear(pick->matches);
  pick->query_len = 0;
  pick->cursor = 0;
  pick->dirty = false;
  pick->open = false;
}

void pick_text(pick_t* pick, c8 ch) {
  if (!pick->open) return;
  if (pick->query_len >= PICK_QUERY_CAP) return;
  pick->query[pick->query_len++] = ch;
  pick_filter(pick);
}

void pick_backspace(pick_t* pick) {
  if (!pick->open) return;
  if (!pick->query_len) return;
  pick->query_len--;
  pick_filter(pick);
}

void pick_next(pick_t* pick) {
  if (!pick->open) return;
  if (!sp_da_size(pick->matches)) return;
  if (pick->cursor + 1 < sp_da_size(pick->matches)) {
    pick->cursor++;
  }
}

void pick_prev(pick_t* pick) {
  if (!pick->open) return;
  if (!sp_da_size(pick->matches)) return;
  if (pick->cursor) {
    pick->cursor--;
  }
}

sp_str_t pick_query(pick_t* pick) {
  return (sp_str_t) { .data = pick->query, .len = pick->query_len };
}

pick_entry_t* pick_selected(pick_t* pick) {
  if (!pick->open) return SP_NULLPTR;
  if (!sp_da_size(pick->matches)) return SP_NULLPTR;
  return &pick->entries[pick->matches[pick->cursor].entry];
}
