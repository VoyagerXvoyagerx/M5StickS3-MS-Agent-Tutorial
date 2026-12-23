// Native reference. Each input digit encodes the buttons pressed on that tick.
#include <stdio.h>
#include "catmail_pixel.h"
using namespace catmail;
static FrameBuffer fb;

int main() {
    Game g{};
    initGame(g);
    render(fb, g); // The firmware pushes the title screen in setup().
    int c;
    while ((c = getchar()) != EOF) {
        if (c < '0' || c > '3') continue;
        int buttons = c - '0';
        if (buttons & 1) pressA(g);
        if (buttons & 2) pressB(g);
        update(g);
        render(fb, g);
        uint32_t hash = 2166136261u;
        for (uint16_t pixel : fb.buf) hash = (hash ^ pixel) * 16777619u;
        printf("%d %d %d %d %d %d %u\n", int(g.state), int(g.frame), int(g.camX),
               int(g.catY), int(g.fishCount), int(g.score), unsigned(hash));
    }
}
