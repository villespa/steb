#include <cstdlib>
#include <cctype>
#include <cstdio>
#include <iostream>
#include <termios.h>
#include <unistd.h>
#include <cerrno>
#include "RawMode.h"


int main() {
    RawMode raw;

    std::cout << "press a key\r\n";
    while (1) {
      char c = '\0';
      if (read(STDIN_FILENO, &c, 1) == -1 && errno != EAGAIN) die("read");
      if (iscntrl(c)) {
        std::cout << (int)c << "\r\n";
      } else {
        std::cout << (int)c << " ('" << c << "')\r\n";
      }
      if (c == 'q') break;
    }

    return 0;
}
