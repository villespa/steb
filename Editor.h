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
    void moveCursor(int key);
    void drawRows(std::string &buf);
    void drawStatusBar(std::string &buf);
    void drawMessageBar(std::string &buf);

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
    
};
