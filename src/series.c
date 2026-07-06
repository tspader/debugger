#include "series.h"

typedef struct {
  series_sample_t samples [SERIES_CAP];
  u32 head;  // oldest sample
  u32 len;
} series_ring_t;

struct series_store_t {
  sp_mem_t mem;
  u32 tick;
  sp_ht(wid_t, series_ring_t*) rings;
};

series_store_t* series_new(sp_mem_t mem) {
  series_store_t* store = sp_alloc_type(mem, series_store_t);
  store->mem = mem;
  sp_ht_init(mem, store->rings);
  return store;
}

void series_clear(series_store_t* store) {
  store->tick = 0;
  sp_ht_for_kv(store->rings, it) {
    (*it.val)->head = 0;
    (*it.val)->len = 0;
  }
}

u32 series_advance(series_store_t* store) {
  return ++store->tick;
}

u32 series_tick(series_store_t* store) {
  return store->tick;
}

void series_push(series_store_t* store, wid_t id, bk_num_t num) {
  if (!id || num.kind == BK_NUM_NONE) return;

  series_ring_t** found = sp_ht_getp(store->rings, id);
  series_ring_t* ring = found ? *found : SP_NULLPTR;
  if (!ring) {
    ring = sp_alloc_type(store->mem, series_ring_t);
    sp_ht_insert(store->rings, id, ring);
  }

  series_sample_t sample = { .tick = store->tick, .num = num };
  if (ring->len < SERIES_CAP) {
    ring->samples[(ring->head + ring->len) % SERIES_CAP] = sample;
    ring->len++;
  }
  else {
    ring->samples[ring->head] = sample;
    ring->head = (ring->head + 1) % SERIES_CAP;
  }
}

u32 series_count(series_store_t* store, wid_t id) {
  series_ring_t** ring = sp_ht_getp(store->rings, id);
  return ring ? (*ring)->len : 0;
}

series_sample_t series_at(series_store_t* store, wid_t id, u32 index) {
  series_ring_t** found = sp_ht_getp(store->rings, id);
  if (!found || index >= (*found)->len) return sp_zero_s(series_sample_t);
  return (*found)->samples[((*found)->head + index) % SERIES_CAP];
}

f64 series_sample_f64(series_sample_t sample) {
  switch (sample.num.kind) {
    case BK_NUM_F64: return sample.num.f;
    case BK_NUM_U64: return (f64)sample.num.u;
    case BK_NUM_S64: return (f64)sample.num.s;
    case BK_NUM_NONE: break;
  }
  return 0;
}
