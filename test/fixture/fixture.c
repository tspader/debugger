#include <stdio.h>

static int add(int a, int b) {
  int sum = a + b;
  return sum;
}

int main(int argc, char** argv) {
  int x = 3;
  int y = 4;
  int total = add(x, y);
  printf("%s %d %d\n", argv[0], total, argc);
  return 0;
}
