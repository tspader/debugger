#include "script.h"

typedef struct {
  const c8* name;
  u32 code;
} script_token_t;

static const script_token_t script_tokens [] = {
  { "space", ' ' },
  { "esc",   IN_KEY_ESCAPE },
  { "cr",    IN_KEY_ENTER },
  { "bs",    IN_KEY_BACKSPACE },
  { "up",    IN_KEY_UP },
  { "down",  IN_KEY_DOWN },
  { "tab",   IN_KEY_TAB },
  { "lt",    '<' },
};

static bool script_parse_token(script_t* script, sp_str_t token) {
  if (token.len == 3 && token.data[1] == '-' && (token.data[0] == 'c' || token.data[0] == 'a')) {
    in_key_t key = {
      .code = (u32)sp_c8_to_lower(token.data[2]),
      .ctrl = token.data[0] == 'c',
      .alt = token.data[0] == 'a',
    };
    sp_da_push(script->keys, key);
    return true;
  }

  sp_carr_for(script_tokens, it) {
    if (sp_str_equal_cstr(token, script_tokens[it].name)) {
      sp_da_push(script->keys, ((in_key_t) { .code = script_tokens[it].code }));
      return true;
    }
  }
  return false;
}

bool script_parse(script_t* script, sp_mem_t mem, sp_str_t text) {
  *script = sp_zero_s(script_t);
  script->keys = sp_da_new(mem, in_key_t);

  u32 it = 0;
  while (it < text.len) {
    c8 ch = text.data[it];
    if (ch != '<') {
      sp_da_push(script->keys, ((in_key_t) { .code = (u32)ch }));
      it++;
      continue;
    }

    sp_str_t rest = sp_str_sub(text, (s32)it + 1, (s32)(text.len - it - 1));
    s32 close = sp_str_find_c8(rest, '>');
    if (close < 0) return false;
    if (!script_parse_token(script, sp_str_prefix(rest, close))) return false;
    it += (u32)close + 2;
  }
  return true;
}

bool script_next(script_t* script, in_key_t* key) {
  if (script->cursor >= sp_da_size(script->keys)) return false;
  *key = script->keys[script->cursor];
  script->cursor++;
  return true;
}
