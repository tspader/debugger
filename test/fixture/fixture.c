#include <stdio.h>

typedef struct {
  char* data;
  unsigned int len;
} sp_str_t;

typedef struct {
  unsigned long long size;
  unsigned long long capacity;
} sp_da_header_t;

static struct {
  sp_da_header_t header;
  int elems [8];
} nums_storage = { { 5, 8 }, { 10, 20, 30, 40, 50 } };

static int add(int a, int b) {
  int sum = a + b;
  return sum;
}

int main(int argc, char** argv) {
  char hello [16] = "hello, world!!!";
  sp_str_t str = { hello, 5 };
  sp_str_t* ptr = &str;
  int* nums = nums_storage.elems;
  int x = 3;
  int y = 4;
  int total = add(x, y);
  printf("%s %d %d %.*s %p %d\n", argv[0], total, argc, (int)str.len, str.data, (void*)ptr, nums[0]);
  if (argc > 1 && argv[1][0] == 's') {
    for (volatile int spin = 1; spin; ) {}
  }
  return 0;
}
