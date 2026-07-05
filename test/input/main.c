#define SP_IMPLEMENTATION
#include "sp.h"

#define UTEST_IMPLEMENTATION
#include "utest.h"

#include "input.h"
#include "script.h"

#define ur (*utest_result)

UTEST_STATE();

static sp_mem_t tmem;

s32 main(s32 argc, const c8** argv) {
  sp_mem_heap_t* heap = sp_mem_heap_new();
  tmem = sp_mem_heap_as_allocator(heap);
  return utest_main(argc, argv);
}

#include "parse.c"
#include "keys.c"
