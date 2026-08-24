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
    void scroll();

private:
    struct Row {
        std::string chars;
        std::string render;
    };

    void drawRows(std::string &buf);
    int getWindowSize(int *rows, int *cols);
    int getCursorPosition(int *rows, int *cols);
    void moveCursor(int key);

    int screenrows;
    int screencols;
    int cx, cy;
    std::vector<Row> rows;
    int rowoff;
    int coloff;
};
