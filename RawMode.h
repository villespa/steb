#pragma once
#include <termios.h>

class RawMode {

public:
    RawMode();
    ~RawMode();
    // Restaura la terminal. Idempotente y usable desde die().
    static void restore();
private:
    struct termios orig;
    static const RawMode *active;
};
