#include <cstdlib>
#include <cctype>
#include <cstdio>
#include <iostream>
#include <termios.h>
#include <unistd.h>
#include <cerrno>
#include "RawMode.h"
#include "Die.h"
#include "Editor.h"


/*** DEFINES ***/
#define CTRL_KEY(k)  ((k) & 0x1f)


bool should_run = true;
int main() {
    RawMode raw;
    Editor editor;

    std::cout << "press ctrl-q to quit\r\n" << std::flush;
    while (should_run == true) {
      if (editor.processKeypress()) {
        should_run = false;
      }
    }

    return 0;
}
