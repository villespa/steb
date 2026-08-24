#define _DEFAULT_SOURCE
#define _BSD_SOURCE

#include "Die.h"
#include "Editor.h"
#include "RawMode.h"
#include <unistd.h>
#include <cerrno>
#include <cstdlib>
#include <cstdio>
#include <cctype>
#include <string>
#include <fstream>
#include <sys/ioctl.h>
#include <sys/types.h>

#define STEB_VERSION "0.0.1"

#define CTRL_KEY(k)  ((k) & 0x1f)
#define WRITE_SEQ(seq) write(STDOUT_FILENO, seq, sizeof(seq) - 1)

enum Keys {
  ARROW_LEFT = 1000,
  ARROW_RIGHT,
  ARROW_UP,
  ARROW_DOWN,
  PAGE_UP,
  PAGE_DOWN,
  HOME_KEY,
  END_KEY,
  DEL_KEY
};


namespace {
  constexpr const char CLEAR_LINE[] = "\x1b[K";
  constexpr const char CLEAR_SCREEN[] = "\x1b[2J";
  constexpr const char CURSOR_HOME[] = "\x1b[H";
  constexpr const char EMPTY_LINE[] = "~";
  constexpr const char CURSOR_TO_BOTTOM_RIGHT[] = "\x1b[999C\x1b[999B";
  constexpr const char QUERY_CURSOR_POSITION[] = "\x1b[6n";
  constexpr const char HIDE_CURSOR[] = "\x1b[?25l";
  constexpr const char SHOW_CURSOR[] = "\x1b[?25h";
}


Editor::Editor() {
  cx = 0;
  cy = 0;
  rowoff = 0;
  coloff = 0;
  if (getWindowSize(&screenrows, &screencols) == -1) die("getWindowSize");
}

void Editor::scroll() {
  rowoff = cy - screenrows / 2;
  if (rowoff < 0) rowoff = 0;
  int maxoff = (int)rows.size() - screenrows;
  if (maxoff < 0) maxoff = 0;
  if (rowoff > maxoff) rowoff = maxoff;
  
  if (cx<coloff) coloff = cx;
  if (cx >= coloff + screencols) coloff = cx - screencols + 1;
}

int Editor::readKey() {
  int nread;
  char c;
  while ((nread = read(STDIN_FILENO, &c, 1)) != 1) {
    if (nread == -1 && errno != EAGAIN) die("read");
  }
  if (c=='\x1b') {
    char seq[3];

    if (read(STDIN_FILENO, &seq[0], 1)!=1) return '\x1b';
    if (read(STDIN_FILENO, &seq[1], 1)!=1) return '\x1b';
    if (seq[0] == '[') {
      if (seq[1] >= '0' && seq[1] <= '9') {
        if (read(STDIN_FILENO, &seq[2], 1) != 1) return '\x1b';
        if (seq[2] == '~') {
          switch (seq[1]) {
            case '1': return HOME_KEY;
            case '4': return END_KEY;
            case '3': return DEL_KEY;
            case '5': return PAGE_UP;
            case '6': return PAGE_DOWN;
            case '7': return HOME_KEY;
            case '8': return END_KEY;
          }
        }
      } else {
        switch (seq[1]) {
          case 'A': return ARROW_UP;
          case 'B': return ARROW_DOWN;
          case 'C': return ARROW_RIGHT;
          case 'D': return ARROW_LEFT;
          case 'H': return HOME_KEY;
          case 'F': return END_KEY;
        }
      }
    } else if (seq[0] == 'O') {
      switch (seq[1]) {
        case 'H': return HOME_KEY;
        case 'F': return END_KEY;
      }
    }
    return '\x1b';
  } else {
    return c;
  }
}

int Editor::getWindowSize(int *rows, int *cols) {
  struct winsize ws;

  if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &ws) == -1 || ws.ws_col == 0) {
    if (WRITE_SEQ(CURSOR_TO_BOTTOM_RIGHT) != sizeof(CURSOR_TO_BOTTOM_RIGHT) - 1) return -1;
    return getCursorPosition(rows, cols);
  } else {
    *cols = ws.ws_col;
    *rows = ws.ws_row;
    return 0;
  }
}

int Editor::getCursorPosition(int *rows, int *cols) {
  char buf[32];
  unsigned int i = 0;
  
  if (WRITE_SEQ(QUERY_CURSOR_POSITION) != sizeof(QUERY_CURSOR_POSITION) - 1) return -1;
  
  while (i<sizeof(buf)-1) {
    if (read(STDIN_FILENO, &buf[i], 1) != 1) break;
    if (buf[i] == 'R') break;
    i++;
  }
  buf[i] = '\0';
  if (buf[0] != '\x1b' || buf[1] != '[') return -1;
  if (sscanf(&buf[2], "%d;%d", rows, cols) != 2) return -1;
  return 0;
}

/*** INPUT ***/
void Editor::processKeypress() {
  int c = readKey();
  switch (c) {
    case CTRL_KEY('q'):
      WRITE_SEQ(CLEAR_SCREEN);
      WRITE_SEQ(CURSOR_HOME);
      RawMode::restore();
      exit(0);
      break;
    case ARROW_UP: case ARROW_DOWN: case ARROW_LEFT: case ARROW_RIGHT:
    case PAGE_UP: case PAGE_DOWN: case HOME_KEY: case END_KEY:
      moveCursor(c);
      break;
  }
}

void Editor::moveCursor(int key) {
  switch (key) {
    case ARROW_LEFT:
      if (cx != 0) {
        cx--;
      } else if (cy > 0) {
        cy--;
        cx = rows[cy].chars.size();
      }
      break;
    case ARROW_RIGHT:
      if (cy < (int)rows.size() && cx < (int)rows[cy].chars.size()) {
        cx++;
      } else if (cy < (int)rows.size()) {
        cy++;
        cx = 0;
      }
      break;
    case ARROW_UP:
      if (cy != 0) {
        cy--;
      }
      break;
    case ARROW_DOWN:
      if (cy < static_cast<int>(rows.size())) {
        cy++;
      }
      break;

    case PAGE_UP:
    case PAGE_DOWN:
      {
        int times = screenrows;
        while (times--)
          moveCursor(key == PAGE_UP ? ARROW_UP : ARROW_DOWN);
      }
      break;
    case HOME_KEY:
      cx=0;
      break;
    case END_KEY:
      cx = screencols-1;
      break;
  }

  if (cx > static_cast<int>(rows[cy].chars.size())) {
    cx = static_cast<int>(rows[cy].chars.size());
  }
}

/*** OUTPUT ***/

void Editor::drawRows(std::string &buf) {
  int y;
  for (y = 0; y < screenrows; y++) {
    int filerow = y + rowoff;
    if (filerow >= (int)rows.size()) {
      if (rows.size() == 0 && y==screenrows / 3) {
        char welcome[80];
        int welcomelen = snprintf(welcome, sizeof(welcome),
          "steb editor | version %s", STEB_VERSION);
        if (welcomelen > this->screencols) welcomelen=this->screencols;
        int padding = (this->screencols - welcomelen) / 2;
        if (padding) {
          buf += EMPTY_LINE;
          padding--;
        }
        while (padding--) buf += ' ';
        buf.append(welcome, welcomelen);
      } else {
        buf += EMPTY_LINE;
      }
    } else {
      int len = rows[filerow].chars.size() - coloff;
      if (len < 0) len = 0;
      if (len > screencols) len = screencols;
      if (len > 0) {
        buf.append(rows[filerow].chars, coloff, len);
      }
    }
    buf += CLEAR_LINE;
    if (y < screenrows - 1) {
      buf += "\r\n";
    }
  }
}

void Editor::refreshScreen() {
  scroll();

  std::string buf;
  buf += HIDE_CURSOR;
  buf += CURSOR_HOME;

  drawRows(buf);

  char cursorPos[32];
  snprintf(cursorPos, sizeof(cursorPos), "\x1b[%d;%dH", 
                                        cy - rowoff + 1, 
                                        cx - coloff + 1);
  buf += cursorPos;

  buf += SHOW_CURSOR;

  write(STDOUT_FILENO, buf.data(), buf.size());
}

/*** FILE I/O ***/
void Editor::openFile(std::string filename) {
  std::fstream file(filename);
  if (!file.is_open()) die("fopen");

  std::string line;
  while (std::getline(file, line)) {
    if (!line.empty() && line.back() == '\r') line.pop_back();
    rows.push_back(Row{line, ""});
  }
  file.close();
}
