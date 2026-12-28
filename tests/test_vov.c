#include <assert.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include "vov.h"

int main(void)
{
    uint8_t *memory = (uint8_t *)calloc(1, 0x200000u);
    const uint8_t *palette = 0, *pixels = 0;
    unsigned width = 0, height = 0;
    VovMenu menu;
    size_t i;
    int visible = 0;

    assert(memory != 0);
    memset(&menu, 0, sizeof(menu));
    strcpy(menu.title, "COTW MENU");
    strcpy(menu.status, "ANIMALS");
    strcpy(menu.hints, "UP/DOWN SELECT   X APPLY   O CLOSE");
    menu.full_screen = 1;
    menu.nrows = 3;
    menu.sel = 1;
    strcpy(menu.rows[0].label, "Rare fur");
    menu.rows[0].kind = VOV_TOGGLE;
    menu.rows[0].on = 1;
    strcpy(menu.rows[1].label, "Spawn animal");
    menu.rows[1].kind = VOV_TEXT;
    strcpy(menu.rows[1].value, "WOLF");
    strcpy(menu.rows[2].label, "Great Ones");
    menu.rows[2].kind = VOV_TOGGLE;
    menu.rows[2].on = 0;

    vov_init_size(memory, 0x200000u);
    assert(vov_menu(&menu, &palette, &pixels, &width, &height) == 1);
    assert(width == VOV_W);
    assert(height == VOV_MAX_H);
    assert(palette == memory);
    assert(pixels == memory + VOV_PAL_SZ);
    for (i = 0; i < (size_t)width * height; ++i) {
        if (pixels[i] != 0) { visible = 1; break; }
    }
    assert(visible);
    free(memory);
    return 0;
}
