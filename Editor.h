#pragma once
#include <ctime>
#include <string>
#include <vector>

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
		
private:
    struct Row {
        std::string chars;
        std::string render;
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
		std::string prompt(const std::string &prompt);
		void find();
		int rowRxToCx(Row row, int rx);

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
};
