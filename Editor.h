#pragma once
#include <string>

class Editor {
public:
    Editor();
    int readKey();
    void processKeypress();
    void refreshScreen();
    void moveCursor(char key);

private:
    void drawRows(std::string &buf);
    int getWindowSize(int *rows, int *cols);
    int getCursorPosition(int *rows, int *cols);
    void moveCursor(int key);

    int screenrows;
    int screencols;
    int cx, cy;
};