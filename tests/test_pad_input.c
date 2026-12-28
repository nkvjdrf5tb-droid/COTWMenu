#include <assert.h>
#include <string.h>
#include <orbis/Pad.h>
#include "pad_input.h"

static cotw_input sample(uint32_t buttons, uint32_t *previous, int visible)
{
    OrbisPadData pad;
    memset(&pad, 0, sizeof(pad));
    pad.buttons = buttons;
    return cotw_pad_translate(&pad, previous, (uint8_t)visible);
}

int main(void)
{
    uint32_t previous = 0;
    const uint32_t chord = ORBIS_PAD_BUTTON_R1 | ORBIS_PAD_BUTTON_SQUARE;

    /* R1 alone is not the menu chord. Adding Square while held opens it. */
    assert(sample(ORBIS_PAD_BUTTON_R1, &previous, 0) == COTW_INPUT_NONE);
    assert(sample(chord, &previous, 0) == COTW_INPUT_MENU_TOGGLE);

    /* Holding the chord does not retrigger; release then press to close. */
    assert(sample(chord, &previous, 1) == COTW_INPUT_NONE);
    assert(sample(0, &previous, 1) == COTW_INPUT_NONE);
    assert(sample(chord, &previous, 1) == COTW_INPUT_MENU_TOGGLE);

    /* Menu navigation is edge-triggered and ignored while closed. */
    assert(sample(ORBIS_PAD_BUTTON_UP, &previous, 0) == COTW_INPUT_NONE);
    assert(sample(0, &previous, 1) == COTW_INPUT_NONE);
    assert(sample(ORBIS_PAD_BUTTON_UP, &previous, 1) == COTW_INPUT_UP);
    assert(sample(ORBIS_PAD_BUTTON_UP, &previous, 1) == COTW_INPUT_NONE);

    /* Shoulder page navigation and confirm/back mappings. */
    assert(sample(0, &previous, 1) == COTW_INPUT_NONE);
    assert(sample(ORBIS_PAD_BUTTON_R1, &previous, 1) == COTW_INPUT_NEXT_PAGE);
    assert(sample(0, &previous, 1) == COTW_INPUT_NONE);
    assert(sample(ORBIS_PAD_BUTTON_L1, &previous, 1) == COTW_INPUT_PREV_PAGE);
    assert(sample(0, &previous, 1) == COTW_INPUT_NONE);
    assert(sample(ORBIS_PAD_BUTTON_CROSS, &previous, 1) == COTW_INPUT_CONFIRM);
    assert(sample(0, &previous, 1) == COTW_INPUT_NONE);
    assert(sample(ORBIS_PAD_BUTTON_CIRCLE, &previous, 1) == COTW_INPUT_BACK);
    OrbisPadData neutral;
    memset(&neutral, 0xFF, sizeof(neutral));
    cotw_pad_neutralize(&neutral);
    assert(neutral.buttons == 0);
    assert(neutral.leftStick.x == 128 && neutral.leftStick.y == 128);
    assert(neutral.rightStick.x == 128 && neutral.rightStick.y == 128);
    assert(neutral.analogButtons.l2 == 0 && neutral.analogButtons.r2 == 0);
    assert(neutral.orientation.x == 0.0f && neutral.orientation.y == 0.0f &&
           neutral.orientation.z == 0.0f && neutral.orientation.w == 1.0f);
    assert(neutral.acceleration.x == 0.0f && neutral.angularVelocity.x == 0.0f);
    assert(neutral.touch.fingers == 0);
    return 0;
}
