#include "Die.h"
#include "Editor.h"
#include <unistd.h>
#include <cerrno>
#include <cstdlib>

#define CTRL_KEY(k)  ((k) & 0x1f)

char Editor::readKey() {
  int nread;
  char c;
  while ((nread = read(STDIN_FILENO, &c, 1)) != 1) {
    if (nread == -1 && errno != EAGAIN) die("read");
  }
  return c;
}

/*** INPUT ***/
bool Editor::processKeypress() {
  char c = readKey();
  switch (c) {
    case CTRL_KEY('q'):
      return true;
  }
  return false;
}
