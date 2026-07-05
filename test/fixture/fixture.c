#include <stdio.h>

typedef struct {
  char* data;
  unsigned int len;
} sp_str_t;

static int add(int a, int b) {
  int sum = a + b;
  return sum;
}

int main(int argc, char** argv) {
  char hello [16] = "hello, world!!!";
  sp_str_t str = { hello, 5 };
  sp_str_t* ptr = &str;
  int x = 3;
  int y = 4;
  int total = add(x, y);
  printf("%s %d %d %.*s %p\n", argv[0], total, argc, (int)str.len, str.data, (void*)ptr);
  return 0;
}
