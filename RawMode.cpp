#include "RawMode.h"
#include <unistd.h>
#include <cstdlib>
#include <iostream>

void die(const char *s) {
    std::cerr << "ERROR\r\n" << s;
    exit(1);
}

RawMode::RawMode() {
    if (tcgetattr(STDIN_FILENO, &orig) == -1) die("tcgetattr");
    struct termios raw = orig;
    cfmakeraw(&raw);
    raw.c_cc[VMIN] = 0;
    raw.c_cc[VTIME] = 1;
    if (tcsetattr(STDIN_FILENO, TCSAFLUSH, &raw) == -1) die("tcsetattr");
}

RawMode::~RawMode() {
    if (tcsetattr(STDIN_FILENO, TCSAFLUSH, &orig) == -1) die("tcsetattr");
}
