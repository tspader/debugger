#ifndef BK_H
#define BK_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct bk_t bk_t;

typedef enum {
  BK_STATE_IDLE,
  BK_STATE_LOADED,
  BK_STATE_RUNNING,
  BK_STATE_STOPPED,
  BK_STATE_EXITED,
} bk_state_t;

typedef struct {
  const char* name;
  const char* type;
  const char* value;
} bk_var_t;

bk_t*       bk_new(void);
void        bk_free(bk_t* bk);
bool        bk_load(bk_t* bk, const char* binary);
uint32_t    bk_bp_add(bk_t* bk, const char* file, uint32_t line);
void        bk_bp_remove(bk_t* bk, uint32_t id);
void        bk_bp_enable(bk_t* bk, uint32_t id, bool enabled);
uint32_t    bk_bp_hits(bk_t* bk, uint32_t id);
bool        bk_launch(bk_t* bk, const char** argv);
void        bk_kill(bk_t* bk);
bool        bk_next(bk_t* bk);
bool        bk_continue(bk_t* bk);
bk_state_t  bk_state(bk_t* bk);
bool        bk_poll(bk_t* bk);
const char* bk_stop_file(bk_t* bk);
uint32_t    bk_stop_line(bk_t* bk);
uint32_t    bk_num_locals(bk_t* bk);
bk_var_t    bk_local(bk_t* bk, uint32_t index);

#ifdef __cplusplus
}
#endif

#endif
