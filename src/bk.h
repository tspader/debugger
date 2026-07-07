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

// Handle to a live SBValue; 0 is invalid. Valid until the process resumes.
typedef uint32_t bk_val_t;

// Handle to an SBType; 0 is invalid. Valid until the process resumes.
typedef uint32_t bk_type_t;

// Keep in sync with viz_kind_t in viz/viz.h.
typedef enum {
  BK_TYPE_OTHER,
  BK_TYPE_INT,
  BK_TYPE_FLOAT,
  BK_TYPE_PTR,
  BK_TYPE_ARRAY,
  BK_TYPE_STRUCT,
  BK_TYPE_ENUM,
} bk_type_kind_t;

bk_t*       bk_new(void);
void        bk_free(bk_t* bk);
bool        bk_load(bk_t* bk, const char* binary);
uint32_t    bk_bp_add(bk_t* bk, const char* file, uint32_t line);
void        bk_bp_remove(bk_t* bk, uint32_t id);
void        bk_bp_enable(bk_t* bk, uint32_t id, bool enabled);
uint32_t    bk_bp_hits(bk_t* bk, uint32_t id);
bool        bk_launch(bk_t* bk, const char** argv, const char* cwd);
void        bk_kill(bk_t* bk);
int32_t     bk_exit_code(bk_t* bk);
bool        bk_next(bk_t* bk);
bool        bk_step_in(bk_t* bk);
bool        bk_step_out(bk_t* bk);
bool        bk_continue(bk_t* bk);
bool        bk_pause(bk_t* bk);
bk_state_t  bk_state(bk_t* bk);
bool        bk_poll(bk_t* bk);
const char* bk_stop_file(bk_t* bk);
uint32_t    bk_stop_line(bk_t* bk);
uint32_t    bk_num_frames(bk_t* bk);
const char* bk_frame_function(bk_t* bk, uint32_t index);
const char* bk_frame_file(bk_t* bk, uint32_t index);
uint32_t    bk_frame_line(bk_t* bk, uint32_t index);
uint32_t    bk_frame_selected(bk_t* bk);
bool        bk_frame_select(bk_t* bk, uint32_t index);
uint32_t    bk_num_locals(bk_t* bk);
bk_var_t    bk_local(bk_t* bk, uint32_t index);
bk_val_t    bk_local_val(bk_t* bk, uint32_t index);
bk_val_t    bk_val_member(bk_t* bk, bk_val_t val, const char* name);
uint32_t    bk_val_num_children(bk_t* bk, bk_val_t val);
bk_val_t    bk_val_child(bk_t* bk, bk_val_t val, uint32_t index);
bk_val_t    bk_val_deref(bk_t* bk, bk_val_t val);
uint64_t    bk_val_uint(bk_t* bk, bk_val_t val);

// Exact numeric value of a scalar, tagged with its representation so no
// precision is lost (pointers and 64-bit integers do not fit in a double).
typedef enum {
  BK_NUM_NONE,
  BK_NUM_F64,
  BK_NUM_U64,  // unsigned integers, bools, pointers
  BK_NUM_S64,  // signed integers, enums
} bk_num_kind_t;

typedef struct {
  bk_num_kind_t kind;
  union {
    double f;
    uint64_t u;
    int64_t s;
  };
} bk_num_t;

bk_num_t    bk_val_num(bk_t* bk, bk_val_t val);
bk_var_t    bk_val_var(bk_t* bk, bk_val_t val);
uint32_t    bk_read_mem(bk_t* bk, uint64_t addr, void* buf, uint32_t len);
bk_val_t    bk_eval(bk_t* bk, const char* expr);
bk_type_t      bk_val_type(bk_t* bk, bk_val_t val);
bk_type_kind_t bk_type_kind(bk_t* bk, bk_type_t type);
bk_type_t      bk_type_elem(bk_t* bk, bk_type_t type);
uint64_t       bk_type_size(bk_t* bk, bk_type_t type);
const char*    bk_type_name(bk_t* bk, bk_type_t type);
bk_type_t      bk_type_find(bk_t* bk, const char* name);
bk_val_t       bk_val_at(bk_t* bk, uint64_t addr, bk_type_t type);

#ifdef __cplusplus
}
#endif

#endif
