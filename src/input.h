#ifndef INPUT_H
#define INPUT_H

#include "sp.h"
#include "action.h"

typedef enum {
  IN_KEY_ESCAPE = 256,
  IN_KEY_ENTER,
  IN_KEY_BACKSPACE,
  IN_KEY_UP,
  IN_KEY_DOWN,
  IN_KEY_TAB,
} in_key_code_t;

typedef struct {
  u32 code;
  bool ctrl;
  bool alt;
} in_key_t;

typedef enum {
  IN_MODE_NORMAL,
  IN_MODE_LEADER,
} in_mode_t;

typedef enum {
  IN_FOCUS_NORMAL,
  IN_FOCUS_PICK,
  IN_FOCUS_EDIT,
} in_focus_t;

#define IN_SEQ_CAP 8

typedef struct {
  in_mode_t mode;
  u32 leader;
  c8 seq [IN_SEQ_CAP];
  u32 seq_len;
  c8 pending;
} in_t;

void  in_init(in_t* in);
act_t in_key(in_t* in, in_key_t key, in_focus_t focus);
u32   in_shifted(u32 code);

#endif
