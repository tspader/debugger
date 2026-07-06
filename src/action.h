#ifndef ACTION_H
#define ACTION_H

#include "sp.h"

typedef enum {
  ACT_NONE,
  ACT_CURSOR_MOVE,
  ACT_SCROLL,
  ACT_BP_TOGGLE,
  ACT_RUN,
  ACT_NEXT,
  ACT_CONTINUE,
  ACT_FILE_CLOSE,
  ACT_ARGS_EDIT,
  ACT_WATCH_EDIT,
  ACT_WATCH_TOGGLE,
  ACT_WATCH_EXPAND,
  ACT_WATCH_VIZ,
  ACT_EDIT_TEXT,
  ACT_EDIT_BACKSPACE,
  ACT_EDIT_CONFIRM,
  ACT_EDIT_CANCEL,
  ACT_PICK_FILES,
  ACT_PICK_PATHS,
  ACT_PICK_BINARIES,
  ACT_PICK_PROJECTS,
  ACT_PICK_NEXT,
  ACT_PICK_PREV,
  ACT_PICK_TEXT,
  ACT_PICK_BACKSPACE,
  ACT_PICK_CONFIRM,
  ACT_PICK_CANCEL,
} act_kind_t;

typedef struct {
  act_kind_t kind;
  union {
    struct { s32 dx; s32 dy; } move;
    struct { s32 lines; } scroll;
    struct { u32 index; } watch;
    c8 ch;
  };
} act_t;

#endif
