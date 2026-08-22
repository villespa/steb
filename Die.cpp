#include "Die.h"
#include "RawMode.h"
#include <cstdio>
#include <cstdlib>
#include <unistd.h>

void die(const char *s) {
  write(STDOUT_FILENO, "\x1b[2J", 4);
  write(STDOUT_FILENO, "\x1b[H", 3);

  RawMode::restore();
  perror(s);
  exit(1);
}
