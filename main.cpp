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
int main(int argc, char *argv[]) {
  RawMode raw;
  Editor editor;
  if (argc >= 2) {
    editor.openFile(argv[1]);
  }

  editor.setStatusMessage(
					"HELP: Ctrl-s = save | Ctrl-q = quit | Ctrl-f = find");
  while (should_run == true) {
    editor.refreshScreen();
    editor.processKeypress();
  }
  return 0;
}
