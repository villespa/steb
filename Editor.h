#pragma once
#include <string>
#include <vector>

class Editor {
public:
    Editor();
    int readKey();
    void processKeypress();
    void refreshScreen();
    void moveCursor(char key);
    void openFile(std::string filename);

private:
    void drawRows(std::string &buf);
    int getWindowSize(int *rows, int *cols);
    int getCursorPosition(int *rows, int *cols);
    void moveCursor(int key);

    int screenrows;
    int screencols;
    int cx, cy;
    std::vector<std::string> rows;
};