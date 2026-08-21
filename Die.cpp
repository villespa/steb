#include "Die.h"
#include "RawMode.h"
#include <cstdio>
#include <cstdlib>

void die(const char *s) {
    // exit() no ejecuta destructores locales, hay que restaurar a mano.
    RawMode::restore();
    perror(s);
    exit(1);
}
