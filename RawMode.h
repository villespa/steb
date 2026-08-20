#pragma once
#include <termios.h>

void die(const char *s);

class RawMode {

public:
    RawMode();
    ~RawMode();
private:
    struct termios orig;
};
