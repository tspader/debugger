#ifndef SERIES_H
#define SERIES_H

#include "sp.h"
#include "wid.h"
#include "bk.h"

#define SERIES_CAP 512

typedef struct {
  u32 tick;
  bk_num_t num;
} series_sample_t;

typedef struct series_store_t series_store_t;

series_store_t* series_new(sp_mem_t mem);
void            series_clear(series_store_t* store);
u32             series_advance(series_store_t* store);
u32             series_tick(series_store_t* store);
void            series_push(series_store_t* store, wid_t id, bk_num_t num);
u32             series_count(series_store_t* store, wid_t id);
series_sample_t series_at(series_store_t* store, wid_t id, u32 index);  // oldest first
f64             series_sample_f64(series_sample_t sample);  // widened, for plotting

#endif
