#include "RawMode.h"
#include "Die.h"
#include <unistd.h>

// Definicion del miembro static: existe una sola, compartida por la clase.
const RawMode *RawMode::active = nullptr;

RawMode::RawMode() {
    if (tcgetattr(STDIN_FILENO, &orig) == -1) die("tcgetattr");
    struct termios raw = orig;
    cfmakeraw(&raw);
    raw.c_cc[VMIN] = 0;
    raw.c_cc[VTIME] = 1;
    if (tcsetattr(STDIN_FILENO, TCSAFLUSH, &raw) == -1) die("tcsetattr");
    active = this;
}

RawMode::~RawMode() {
    restore();
}

void RawMode::restore() {
    if (active == nullptr) return;
    // Sin die() aqui: die() llama a restore() y se haria recursivo.
    tcsetattr(STDIN_FILENO, TCSAFLUSH, &active->orig);
    active = nullptr;
}
