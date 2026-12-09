#define _DEFAULT_SOURCE
#define _BSD_SOURCE

#include "Die.h"
#include "Editor.h"
#include "RawMode.h"
#include <unistd.h>
#include <cerrno>
#include <cstdarg>
#include <cstdlib>
#include <cstdio>
#include <cctype>
#include <ctime>
#include <string>
#include <fstream>
#include <sys/ioctl.h>
#include <sys/types.h>
#include <system_error>
#include <functional>
#include <cstdint>
#include <cstring>

#define STEB_VERSION "0.0.1"
#define TAB_STOP 2
#define KILO_QUIT_TIMES 1

#define CTRL_KEY(k)  ((k) & 0x1f)
#define WRITE_SEQ(seq) write(STDOUT_FILENO, seq, sizeof(seq) - 1)
#define HL_HIGHLIGHT_NUMBERS (1<<0)
#define HL_HIGHLIGHT_STRINGS (1<<1)

/*** FILETYPES ***/
std::vector<std::string> C_HL_extensions = { ".c", ".h", ".cpp" };
std::vector<std::string> C_HL_keywords = {
  "switch", "if", "while", "for", "break", "continue", "return", "else",
  "struct", "union", "typedef", "static", "enum", "class", "case",
  "int|", "long|", "double|", "float|", "char|", "unsigned|", "signed|",
  "void|"
};
Editor::EditorSyntax HLDB[] = {
	{
		"c",
		C_HL_extensions,
		C_HL_keywords,
		"//", "/*", "*/",
		HL_HIGHLIGHT_NUMBERS | HL_HIGHLIGHT_STRINGS
	},
};
#define HLDB_ENTRIES (sizeof(HLDB) / sizeof(HLDB[0]))

/*** DATA ***/
enum Keys {
  BACKSPACE = 127,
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

enum highlight {
	HL_NORMAL = 0,
	HL_COMMENT,
	HL_MLCOMMENT,
	HL_KEYWORD1,
	HL_KEYWORD2,
	HL_STRING,
	HL_NUMBER,
	HL_MATCH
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

/*** TERMINAL ***/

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

/*** ROW OPERATIONS ***/

int Editor::rowCxToRx(Row &row, int cx) {
  int rx = 0;
  int j;
  for (j=0; j<cx; j++) {
    if (row.chars[j] == '\t') {
      rx += (TAB_STOP - 1) - (rx % TAB_STOP);
    }
    rx++;
  }
  return rx;
}

int Editor::rowRxToCx(Row row, int rx) {
	int cur_rx = 0;
	int cx;
	for (cx=0; cx<static_cast<int>(row.chars.size()); cx++) {
		if (row.chars[cx] == '\t') {
			cur_rx += (TAB_STOP - 1) - (cur_rx % TAB_STOP);}
		cur_rx++;
	
		if (cur_rx > rx) return cx;
	}
	return cx;
}

void Editor::updateRow(Row &row) {
  row.render = "";
  int idx = 0;
  for (int j = 0; j < static_cast<int>(row.chars.size()); j++) {
    if (row.chars[j] == '\t') {
      row.render += ' ';
      idx++;
      while (idx % TAB_STOP != 0) {
        row.render += ' ';
        idx++;
      }
    } else {
      row.render += row.chars[j];
      idx++;
    } 
	}
	
	row.hl.assign(row.render.size(), HL_NORMAL);
	
	updateSyntax(row);

}

void Editor::insertRow(int at, std::string s, int len) {
  if (at < 0 || at > (int)rows.size()) return;
	for (int j = at + 1; j < static_cast<int>(rows.size()); j++) rows[j].idx++;  

	rows.insert(rows.begin() + at, Row{at, s.substr(0, len), "", {}, 0});
  updateRow(rows[at]);
  dirty++;
}

void Editor::rowInsertChar(Row &row, int at, int c) {
  if (at < 0 || at > static_cast<int>(row.chars.size())) at = static_cast<int>(row.chars.size());
  row.chars.insert(row.chars.begin() + at, (char)c);
  updateRow(row);
}

void Editor::rowDelChar(Row &row, int at) {
  if (at < 0 || at >= static_cast<int>(row.chars.size())) return;
  row.chars.erase(row.chars.begin() + at);
  updateRow(row);
  dirty++;
}

void Editor::delChar() {
  if (cy == static_cast<int>(rows.size())) return;
  if (cx == 0 && cy == 0) return;
  Row &row = rows[cy];
  if (cx > 0) {
    rowDelChar(row, cx - 1);
    cx--;
  } else {
    cx = static_cast<int>(rows[cy-1].chars.size());
    rowAppendString(rows[cy-1], row.chars, row.chars.size());
    delRow(cy);
    cy--;
  }
}

void Editor::delRow(int at) {
  if (at < 0 || at >= static_cast<int>(rows.size())) return;
  rows.erase(rows.begin() + at);
  dirty++;
}

void Editor::rowAppendString(Row &row, std::string s, size_t len) {
  row.chars += s.substr(0, len);
  updateRow(row);
  dirty++;
}

/*** EDITOR OPERATIONS ***/

void Editor::insertChar(int c) {
  if (cy == static_cast<int>(rows.size())) {
    insertRow((int)rows.size(), "", 0);
  }
  rowInsertChar(rows[cy], cx, c);
  cx++;
  dirty++;
}

void Editor::insertNewline() {
  if (cx == 0) {
    insertRow(cy, "", 0);
  } else {
    std::string tail = rows[cy].chars.substr(cx);
    insertRow(cy + 1, tail, static_cast<int>(tail.size()));
    rows[cy].chars.resize(cx);
    updateRow(rows[cy]);
  }
  cy++;
  cx = 0;
}

/*** FILE I/O ***/

std::string Editor::rowsToString() {
  std::string buf;
  for (Row &row : rows) {
    buf += row.chars;
    buf += '\n';
  }
  return buf;
}

void Editor::openFile(std::string filename) {
  this->filename = filename;
	
	selectSyntaxHighlight();

  std::ifstream file(filename);

  std::string line;
  while (std::getline(file, line)) {
    if (!line.empty() && line.back() == '\r') line.pop_back();
    insertRow((int)rows.size(), line, (int)line.size());
  }
  file.close();
  dirty = 0;
}

void Editor::save() {
	if (filename.empty()) {
		filename = prompt("Save as :%s (ESC to cancel)");
		if (filename.empty()) { 
			setStatusMessage("Save aborted");
			return;
		}	
	}

  if (filename.empty()) return;
  std::string buf = rowsToString();

  std::ofstream file(filename, std::ios::trunc);
  if (file.is_open()) {
    file << buf;
    if (file) {
      dirty = 0;
      setStatusMessage("%d bytes written to disk", static_cast<int>(buf.size()));
	      return;
    }
  }
  std::string msg = std::system_category().message(errno);
  setStatusMessage("Can't save! I/O error: %s", msg.c_str());
}

/*** INPUT ***/

std::string Editor::prompt(const std::string& message, std::function<void(const std::string&, int)> callback) {
  std::string input;

  while (true) {
    setStatusMessage(message.c_str(), input.c_str());
    refreshScreen();

    const int key = readKey();

    switch (key) {
      case DEL_KEY:
      case CTRL_KEY('h'):
      case BACKSPACE:
        if (!input.empty())
          input.pop_back();
        break;

      case '\x1b':
        setStatusMessage("");
        if (callback) callback(input, key);
        return {};

      case '\r':
        if (!input.empty()) {
          setStatusMessage("");
          if (callback) callback(input, key);
          return input;
        }
        break;

      default:
        if (key >= 0 && key < 128 &&
          !std::iscntrl(static_cast<unsigned char>(key))) {
          input.push_back(static_cast<char>(key));
        }
        break;
    }

    if (callback)
        callback(input, key);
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
      if (cy < static_cast<int>(rows.size()) && cx < static_cast<int>(rows[cy].chars.size())) {
        cx++;
      } else if (cy < static_cast<int>(rows.size())) {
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
      if (cy < static_cast<int>(rows.size() - 1)) {
        cy++;
      }
      break;

    case PAGE_UP:
    case PAGE_DOWN:
      {
        if (key == PAGE_UP) {
          cy = rowoff;
        } else if (key == PAGE_DOWN) {
          cy = rowoff + screenrows - 1;
          if (cy > static_cast<int>(rows.size())) cy = static_cast<int>(rows.size());
        }

        int arrow = ARROW_DOWN;
        if (key == PAGE_UP) arrow = ARROW_UP;
        int times = screenrows;
        while (times--) {
          moveCursor(arrow);
        }
      }
      break;

    case HOME_KEY:
      cx=0;
      break;
    case END_KEY:
      if (cy < static_cast<int>(rows.size())) {
        cx = static_cast<int>(rows[cy].chars.size());
      }
      break;
  }

  int rowlen = 0;
  if (cy < static_cast<int>(rows.size())) {
    rowlen = static_cast<int>(rows[cy].chars.size());
  }
  if (cx > rowlen) {
    cx = rowlen;
  }
}

void Editor::processKeypress() {
  static int quit_times = KILO_QUIT_TIMES;

  int c = readKey();
  switch (c) {
    case '\r':
      insertNewline();
      break;
    case BACKSPACE:
    case CTRL_KEY('h'):
    case DEL_KEY:
      if (c == DEL_KEY) moveCursor(ARROW_RIGHT);
      delChar();
      break;

    case CTRL_KEY('q'):
			WRITE_SEQ("\x1b]112\x07");
      if (dirty && quit_times > 0) {
        setStatusMessage("WARNING!!! File has unsaved changes. "
          "Press Ctrl-Q %d more times to quit.", quit_times);
        quit_times--;
        WRITE_SEQ(CLEAR_SCREEN);
    		WRITE_SEQ("\x1b[m");    
				return;
      }

      WRITE_SEQ(CLEAR_SCREEN);
      WRITE_SEQ(CURSOR_HOME);
      RawMode::restore();
      exit(0);
      break;
    case ARROW_UP: case ARROW_DOWN: case ARROW_LEFT: case ARROW_RIGHT:
    case PAGE_UP: case PAGE_DOWN: case HOME_KEY: case END_KEY:
      moveCursor(c);
      break;
    case CTRL_KEY('l'):
    case '\x1b':
      break;
    case CTRL_KEY('s'):
      save();
      break;
		case CTRL_KEY('f'):
			find();
			break;
    default:
      insertChar(c);
      break;
  }
  quit_times = KILO_QUIT_TIMES;
}

/*** OUTPUT ***/

void Editor::scroll() {
  rx = 0;
  if (cy < static_cast<int>(rows.size())) {
    rx = rowCxToRx(rows[cy], cx);
  }

  rowoff = cy - screenrows / 2;
  if (rowoff < 0) rowoff = 0;
  int maxoff = static_cast<int>(rows.size()) - screenrows;
  if (maxoff < 0) maxoff = 0;
  if (rowoff > maxoff) rowoff = maxoff;

  if (rx<coloff) coloff = rx;
  if (rx >= coloff + screencols - 5) coloff = rx - screencols - 5 + 1;
	if (coloff < 0) coloff = 0;
}

void Editor::drawRows(std::string &buf) {
  int y;
  for (y = 0; y < screenrows; y++) {
    int filerow = y + rowoff;
    if (filerow >= static_cast<int>(rows.size())) {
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
			char lineNum[16];
			snprintf(lineNum, sizeof(lineNum), "%4d ", filerow + 1);
			buf += lineNum;
			
      int len = static_cast<int>(rows[filerow].render.size()) - coloff;
      if (len < 0) len = 0;
      if (len > screencols - 5) len = screencols - 5;

			int current_color = -1;
			int j;
			for (j=0; j < len; j++) {
        char cs = rows[filerow].render[coloff+j];
    		if (iscntrl(cs)) {
					char sym = (cs <= 26) ? '@' + cs : '?';
					buf += "\x1b[7m";
					buf += sym;
					buf += "\x1b[m";
					buf += "\x1b[48;2;30;30;30m";
					if (current_color != -1) {
						buf += "\x1b[" + std::to_string(current_color) + "m";
					}
				} else if (rows[filerow].hl[coloff+j] == HL_NORMAL) {
					if (current_color != -1) {
						buf += "\x1b[38;5;7m";
						current_color = -1;
					}
					buf += cs;
				} else {
					int color = syntaxToColor(rows[filerow].hl[coloff+j]);
					if (color != current_color) {
						current_color = color;
				 		buf += "\x1b[" + std::to_string(color) + "m";
					}
          buf += cs;
				}
			}
			buf += "\x1b[38;5;7m";
    }
    buf += CLEAR_LINE;
    buf += "\r\n";

  }
}

void Editor::drawStatusBar(std::string &buf) {
  buf += "\x1b[7m";
  char status[80], rstatus[80];
  int len = snprintf(status, sizeof(status), "%.20s - %d lines %s",
      filename.empty() ? "[No Name]" : filename.c_str(), static_cast<int>(rows.size()),
      dirty ? "(modified)" : "");
  int rlen = snprintf(rstatus, sizeof(rstatus), "%s | %d/%d",
      syntax==nullptr ? "no ft" : syntax->filetype.c_str(), cy + 1, static_cast<int>(rows.size()));
  if (len > screencols) len = screencols;
  buf.append(status, len);
  while (len<screencols) {
    if (screencols - len == rlen) {
      buf += rstatus;
      break;
    } else {
      buf += " ";
      len++;
    }
  }
  buf += "\x1b[m";
  buf += "\r\n";
}

void Editor::setStatusMessage(const char *fmt, ...) {
  char msg[80];
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(msg, sizeof(msg), fmt, ap);
  va_end(ap);
  statusmsg = msg;
  statusmsg_time = time(NULL);
}

void Editor::drawMessageBar(std::string &buf) {
  buf += "\x1b[K";
  int msglen = static_cast<int>(statusmsg.size());
  if (msglen > screencols) msglen = screencols;
  if (msglen && time(NULL) - statusmsg_time < 5)
    buf.append(statusmsg, 0, msglen);
}

void Editor::refreshScreen() {
  WRITE_SEQ("\x1b[48;2;30;30;30m");
	WRITE_SEQ("\x1b[38;5;7m");
  scroll();

  std::string buf;
  buf += HIDE_CURSOR;
  buf += CURSOR_HOME;

  drawRows(buf);
  drawStatusBar(buf);
  drawMessageBar(buf);

  char cursorPos[32];
  snprintf(cursorPos, sizeof(cursorPos), "\x1b[%d;%dH",
                                        cy - rowoff + 1,
                                        rx - coloff + 6);
  buf += cursorPos;

  buf += SHOW_CURSOR;

	buf += "\x1b[48;2;30;30;30m";
	buf += "\x1b[38;5;7";

  write(STDOUT_FILENO, buf.data(), buf.size());
}

/*** FIND ***/
void Editor::findCallback(const std::string &query, int key) {
	static int last_match = -1;
	static int direction = 1;

	static int saved_hl_line;
	static std::vector<std::uint8_t> saved_hl = {};

	if (!saved_hl.empty()) {
		rows[saved_hl_line].hl = saved_hl;
		saved_hl = {};
	}
		

  if (key == '\r' || key == '\x1b') {
		last_match = -1;
		direction = 1;
		return;
	} else if (key == ARROW_RIGHT || key == ARROW_DOWN) {
		direction = 1;
	} else if (key == ARROW_LEFT || key == ARROW_UP) {
		direction = -1;
	} else {
		last_match = -1;
		direction = 1;
	}

	

	if (last_match == -1) direction = 1;
	int current = last_match;
  for (int i = 0; i < static_cast<int>(rows.size()); i++) {
  	current += direction;
		if (current == -1) current = rows.size() - 1;
		else if (current == static_cast<int>(rows.size())) current = 0;
  
		size_t match = rows[current].render.find(query);
    if (match != std::string::npos) {			
			last_match = current;	
      cy = current;
      cx = rowRxToCx(rows[current], static_cast<int>(match));
   		
			saved_hl_line = current;
			saved_hl = rows[current].hl;

			for (size_t j = 0; j < query.size(); j++) {
  			rows[current].hl[match + j] = HL_MATCH;
			}   
			break;
    }
  }
}

void Editor::find() {
	int saved_cx = this->cx;
	int saved_cy = this->cy;
	int saved_coloff = this->coloff;
	int saved_rowoff = this->rowoff;

  std::string query = prompt("Search: %s (Use ESC/Arrows/Enter)",
    [this](const std::string &q, int k) { findCallback(q, k); });
	
	if (query.empty()) {
		this->cx = saved_cx;
    this->cy = saved_cy;
    this->coloff = saved_coloff;
    this->rowoff = saved_rowoff;
	}
}

/*** SYNTAX HIGHLIGTING ***/
void Editor::updateSyntax(Row &row) {
	long unsigned int i = 0;
	int prev_sep = 0;
	int in_string = 0;
	int in_comment = (row.idx > 0 && rows[row.idx - 1].hl_open_comment);

	row.hl.assign(row.hl.size(), HL_NORMAL);

	if (syntax == nullptr) return;

	std::vector<std::string> keywords = syntax->keywords;

	std::string scs = syntax->singleline_comment_start;
	std::string mcs = syntax->multiline_comment_start;
	std::string mce = syntax->multiline_comment_end;

	while (i<row.render.size()) {
		char c = row.render[i];
		unsigned char prev_hl = (i>0) ? row.hl[i-1] : static_cast<uint8_t>(HL_NORMAL);

		const std::string &scs = syntax->singleline_comment_start;

		if (!scs.empty() && !in_string && !in_comment) {
  		if (row.render.compare(i, scs.size(), scs) == 0) {
    		std::fill(row.hl.begin() + i, row.hl.end(), HL_COMMENT);
    		break;
  		}
		}

		if (!mcs.empty() && !mce.empty() && !in_string) {
			if (in_comment) {
				row.hl[i] = HL_MLCOMMENT;
				if (row.render.compare(i, mce.size(), mce) == 0) {
					std::fill(row.hl.begin() + i, row.hl.begin() + i + mce.size(), HL_MLCOMMENT);
  				i += mce.size();
  				in_comment = false;
  				prev_sep = 1;
  				continue;
				} else {
					i++;
					continue;
				}
			} else if (!row.render.compare(i, mcs.size(), mcs)) {
				std::fill(row.hl.begin() + i, row.hl.begin() + i + mcs.size(), HL_MLCOMMENT);
				i += mcs.size();
				in_comment = 1;
				continue;
			}
		}

		if (syntax->flags & HL_HIGHLIGHT_STRINGS) {
			if (in_string) {
				row.hl[i] = HL_STRING;
				
				if (c == '\\' && i+1 < row.hl.size()) {
					row.hl[i+1] = HL_STRING;
					i+=2;
					continue;
				}	

				if (c == in_string) in_string = 0;
				i++;
				prev_sep = 1;
				continue;
			} else {
				if (c == '"' || c == '\'') {
					in_string = c;
					row.hl[i] = HL_STRING;
					i++;
					continue;
				}
			}
		}

		if (syntax->flags & HL_HIGHLIGHT_NUMBERS) {
			if ((std::isdigit(static_cast<unsigned char>(c)) &&
    	(prev_sep || prev_hl == HL_NUMBER)) ||
    	(c == '.' && prev_hl == HL_NUMBER)) {
				row.hl[i] = HL_NUMBER;
				i++;
				prev_sep = 0;
				continue;
			}
		}

		if (prev_sep) {
      long unsigned int j;
      for (j = 0; j<keywords.size(); j++) {
        int klen = keywords[j].length();
        int kw2 = keywords[j][klen - 1] == '|';
        if (kw2) klen--;
        if (!strncmp(row.render.c_str()+i, keywords[j].c_str(), klen) &&
            is_separator(row.render[i + klen])) {
          memset(row.hl.data() + i, kw2 ? HL_KEYWORD2 : HL_KEYWORD1, klen);
          i += klen;
          break;
        }
      }
      if (j < keywords.size()) {
        prev_sep = 0;
        continue;
      }
    }

		prev_sep = is_separator(c);
		i++;
	}
	int changed = (row.hl_open_comment != in_comment);
	row.hl_open_comment = in_comment;
	if (changed && row.idx+1< static_cast<int>(rows.size())) 
		updateSyntax(rows[row.idx+1]);

}

int Editor::syntaxToColor(uint8_t hl) {
	switch(hl) {
		case HL_COMMENT: return 36;
		case HL_MLCOMMENT: return 36;
		case HL_KEYWORD1: return 33;
		case HL_KEYWORD2: return 32;
		case HL_STRING: return 35;
		case HL_NUMBER: return 31;
		case HL_MATCH: return 34;
		default: return 37;
	}
}

void Editor::selectSyntaxHighlight() {
  syntax = nullptr;
  if (filename.empty()) return;

  size_t dot = filename.rfind('.');
  if (dot == std::string::npos) return;
  std::string ext = filename.substr(dot);

  for (const EditorSyntax &s : HLDB) {
    for (const std::string &m : s.filematch) {
      if (m == ext) {
        syntax = &s;
    		for (Row &r : rows) updateRow(r);    
				return;
      }
    }
  }
}

int Editor::is_separator(int c) {
	return isspace(c) || c == '\0' ||  std::strchr("\"\',.()+-/*=~%<>[];", c) != nullptr;
}


/*** INIT ***/
Editor::Editor() {
  cx = 0;
  cy = 0;
  rowoff = 0;
  coloff = 0;
  rx = 0;
  filename = "";
  statusmsg = "\0";
  statusmsg_time = 0;
  dirty = 0;
	WRITE_SEQ("\x1b[6 q");
 	WRITE_SEQ("\x1b]12;white\x07"); 
	WRITE_SEQ("\x1b[38;5;7m");
	syntax = {};
	if (getWindowSize(&screenrows, &screencols) == -1) die("getWindowSize");
  screenrows -= 2;
}
