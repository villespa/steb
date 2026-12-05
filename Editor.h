#pragma once
#include <ctime>
#include <string>
#include <vector>
#include <functional>
#include <cstdint>

class Editor {
public:
    Editor();
    int readKey();
    void processKeypress();
    void refreshScreen();
    void openFile(std::string filename);
    void save();
    void scroll();
    void setStatusMessage(const char *fmt, ...);

    struct EditorSyntax {
			std::string filetype;
			std::vector<std::string> filematch;
			std::string singleline_comment_start;
			int flags;
    };
		void selectSyntaxHighlight();
			
private:
    struct Row {
      std::string chars;
      std::string render;
			std::vector<std::uint8_t> hl;
    };

    int getWindowSize(int *rows, int *cols);
    int getCursorPosition(int *rows, int *cols);
    void updateRow(Row &row);
    int rowCxToRx(Row &row, int cx);
    void rowInsertChar(Row &row, int at, int c);
    void rowDelChar(Row &row, int at);
    void rowAppendString(Row &row, std::string s, size_t len);
    void delRow(int at);
    void moveCursor(int key);
    void insertRow(int at, std::string s, int len);
    std::string rowsToString();
    void insertChar(int c);
    void insertNewline();
    void delChar();
    void drawRows(std::string &buf);
    void drawStatusBar(std::string &buf);
    void drawMessageBar(std::string &buf);
    std::string prompt(const std::string &message, std::function<void(const std::string&, int)> callback = nullptr);
    void findCallback(const std::string &query, int key);
    void find();
    int rowRxToCx(Row row, int rx);
 		void updateSyntax(Row &row);
		int syntaxToColor(uint8_t);
    int is_separator(int c);


    int screenrows;
    int screencols;
    int cx, cy;
    std::vector<Row> rows;
    int rowoff;
    int coloff;
    int rx;
    std::string filename;
    std::string statusmsg;
    time_t statusmsg_time;
    int dirty;
 		const EditorSyntax *syntax = nullptr;
};
