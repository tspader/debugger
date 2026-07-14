#include "input.h"

typedef struct {
  const c8* seq;
  act_kind_t action;
} in_binding_t;

static const in_binding_t in_bindings [] = {
  { "ff", ACT_PICK_PATHS },
  { "fb", ACT_PICK_FILES },
  { "fo", ACT_PICK_BINARIES },
  { "fp", ACT_PICK_PROJECTS },
  { "fd", ACT_FILE_CLOSE },
};

void in_init(in_t* in) {
  *in = sp_zero_s(in_t);
  in->leader = ' ';
}

static void in_reset(in_t* in) {
  in->mode = IN_MODE_NORMAL;
  in->seq_len = 0;
  in->pending = 0;
}

static bool in_printable(in_key_t key) {
  return key.code >= 0x20 && key.code <= 0x7e && !key.ctrl && !key.alt;
}

static act_t in_key_pick(in_key_t key) {
  act_t act = sp_zero;

  if (key.ctrl && key.code == 'n') {
    act.kind = ACT_PICK_NEXT;
  }
  else if (key.ctrl && key.code == 'p') {
    act.kind = ACT_PICK_PREV;
  }
  else if (key.code == IN_KEY_DOWN) {
    act.kind = ACT_PICK_NEXT;
  }
  else if (key.code == IN_KEY_UP) {
    act.kind = ACT_PICK_PREV;
  }
  else if (key.code == IN_KEY_ENTER) {
    act.kind = ACT_PICK_CONFIRM;
  }
  else if (key.code == IN_KEY_ESCAPE) {
    act.kind = ACT_PICK_CANCEL;
  }
  else if (key.code == IN_KEY_BACKSPACE) {
    act.kind = ACT_PICK_BACKSPACE;
  }
  else if (in_printable(key)) {
    act.kind = ACT_PICK_TEXT;
    act.ch = (c8)key.code;
  }
  return act;
}

static act_t in_key_leader(in_t* in, in_key_t key) {
  act_t act = sp_zero;

  if (!in_printable(key) || in->seq_len >= IN_SEQ_CAP) {
    in_reset(in);
    return act;
  }
  in->seq[in->seq_len++] = (c8)key.code;

  bool prefix = false;
  sp_carr_for(in_bindings, it) {
    const c8* seq = in_bindings[it].seq;
    u32 len = sp_cstr_len(seq);
    if (in->seq_len > len) continue;
    if (!sp_str_starts_with(sp_cstr_as_str(seq), (sp_str_t) { .data = in->seq, .len = in->seq_len })) continue;
    if (in->seq_len == len) {
      act.kind = in_bindings[it].action;
      in_reset(in);
      return act;
    }
    prefix = true;
  }

  if (!prefix) {
    in_reset(in);
  }
  return act;
}

static act_t in_key_normal(in_t* in, in_key_t key) {
  act_t act = sp_zero;

  c8 pending = in->pending;
  in->pending = 0;

  if (key.code == in->leader && !key.ctrl && !key.alt) {
    in->mode = IN_MODE_LEADER;
    in->seq_len = 0;
    return act;
  }

  if (key.code == IN_KEY_TAB && !key.ctrl && !key.alt) {
    act.kind = ACT_PANEL_NEXT;
    return act;
  }
  if (key.code == IN_KEY_ENTER && !key.ctrl && !key.alt) {
    act.kind = ACT_CONFIRM;
    return act;
  }

  if (!in_printable(key)) return act;

  if (pending == 'g') {
    if ((c8)key.code == 'g') {
      act.kind = ACT_CURSOR_TOP;
    }
    return act;
  }

  switch ((c8)key.code) {
    case 'h': {
      act.kind = ACT_CURSOR_MOVE;
      act.move.dx = -1;
    } break;
    case 'j': {
      act.kind = ACT_CURSOR_MOVE;
      act.move.dy = 1;
    } break;
    case 'k': {
      act.kind = ACT_CURSOR_MOVE;
      act.move.dy = -1;
    } break;
    case 'l': {
      act.kind = ACT_CURSOR_MOVE;
      act.move.dx = 1;
    } break;
    case 'b': {
      act.kind = ACT_BP_TOGGLE;
    } break;
    case 'r': {
      act.kind = ACT_RUN;
    } break;
    case 'n': {
      act.kind = ACT_NEXT;
    } break;
    case 's': {
      act.kind = ACT_STEP_IN;
    } break;
    case 'S': {
      act.kind = ACT_STEP_OUT;
    } break;
    case 'c': {
      act.kind = ACT_CONTINUE;
    } break;
    case 'p': {
      act.kind = ACT_PAUSE;
    } break;
    case 'w': {
      act.kind = ACT_WATCH_EDIT;
    } break;
    case 'g': {
      in->pending = 'g';
    } break;
    case 'G': {
      act.kind = ACT_CURSOR_BOTTOM;
    } break;
    case '/': {
      act.kind = ACT_SEARCH;
    } break;
    case ';': {
      act.kind = ACT_SEARCH_NEXT;
    } break;
    case ',': {
      act.kind = ACT_SEARCH_PREV;
    } break;
  }
  return act;
}

static act_t in_key_edit(in_key_t key) {
  act_t act = sp_zero;

  if (key.code == IN_KEY_ENTER) {
    act.kind = ACT_EDIT_CONFIRM;
  }
  else if (key.code == IN_KEY_ESCAPE) {
    act.kind = ACT_EDIT_CANCEL;
  }
  else if (key.code == IN_KEY_BACKSPACE) {
    act.kind = ACT_EDIT_BACKSPACE;
  }
  else if (in_printable(key)) {
    act.kind = ACT_EDIT_TEXT;
    act.ch = (c8)key.code;
  }
  return act;
}

u32 in_shifted(u32 code) {
  if (code >= 'a' && code <= 'z') return code - 'a' + 'A';
  switch (code) {
    case '`':  return '~';
    case '1':  return '!';
    case '2':  return '@';
    case '3':  return '#';
    case '4':  return '$';
    case '5':  return '%';
    case '6':  return '^';
    case '7':  return '&';
    case '8':  return '*';
    case '9':  return '(';
    case '0':  return ')';
    case '-':  return '_';
    case '=':  return '+';
    case '[':  return '{';
    case ']':  return '}';
    case '\\': return '|';
    case ';':  return ':';
    case '\'': return '"';
    case ',':  return '<';
    case '.':  return '>';
    case '/':  return '?';
  }
  return code;
}

act_t in_key(in_t* in, in_key_t key, in_focus_t focus) {
  if (focus == IN_FOCUS_PICK) {
    in_reset(in);
    return in_key_pick(key);
  }
  if (focus == IN_FOCUS_EDIT) {
    in_reset(in);
    return in_key_edit(key);
  }

  switch (in->mode) {
    case IN_MODE_NORMAL: {
      return in_key_normal(in, key);
    }
    case IN_MODE_LEADER: {
      return in_key_leader(in, key);
    }
  }
  return sp_zero_s(act_t);
}
