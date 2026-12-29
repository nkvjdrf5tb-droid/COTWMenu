#include "pad_input.h"
#include <string.h>

cotw_input cotw_pad_translate(const OrbisPadData *pad,
                              uint32_t *previous_buttons,
                              uint8_t menu_visible)
{
    uint32_t current, previous, pressed;
    if (!pad || !previous_buttons) return COTW_INPUT_NONE;

    current = pad->buttons;
    previous = *previous_buttons;
    pressed = current & ~previous;
    *previous_buttons = current;

    /* The requested open/close chord is R1 + D-pad Right. */
    if ((current & (ORBIS_PAD_BUTTON_R1 | ORBIS_PAD_BUTTON_RIGHT)) ==
        (ORBIS_PAD_BUTTON_R1 | ORBIS_PAD_BUTTON_RIGHT) &&
        (pressed & (ORBIS_PAD_BUTTON_R1 | ORBIS_PAD_BUTTON_RIGHT))) {
        return COTW_INPUT_MENU_TOGGLE;
    }

    if (!menu_visible) return COTW_INPUT_NONE;

    if (pressed & ORBIS_PAD_BUTTON_UP) return COTW_INPUT_UP;
    if (pressed & ORBIS_PAD_BUTTON_DOWN) return COTW_INPUT_DOWN;
    if (pressed & ORBIS_PAD_BUTTON_LEFT) return COTW_INPUT_LEFT;
    if (pressed & ORBIS_PAD_BUTTON_RIGHT) return COTW_INPUT_RIGHT;
    if (pressed & ORBIS_PAD_BUTTON_CROSS) return COTW_INPUT_CONFIRM;
    if (pressed & ORBIS_PAD_BUTTON_CIRCLE) return COTW_INPUT_BACK;
    if (pressed & ORBIS_PAD_BUTTON_R1) return COTW_INPUT_NEXT_PAGE;
    if (pressed & ORBIS_PAD_BUTTON_L1) return COTW_INPUT_PREV_PAGE;
    return COTW_INPUT_NONE;
}

void cotw_pad_neutralize(OrbisPadData *pad)
{
    if (!pad) return;
    pad->buttons = 0;
    pad->leftStick.x = 128;
    pad->leftStick.y = 128;
    pad->rightStick.x = 128;
    pad->rightStick.y = 128;
    pad->analogButtons.l2 = 0;
    pad->analogButtons.r2 = 0;
    pad->orientation.x = 0.0f;
    pad->orientation.y = 0.0f;
    pad->orientation.z = 0.0f;
    pad->orientation.w = 1.0f;
    pad->acceleration.x = 0.0f;
    pad->acceleration.y = 0.0f;
    pad->acceleration.z = 0.0f;
    pad->angularVelocity.x = 0.0f;
    pad->angularVelocity.y = 0.0f;
    pad->angularVelocity.z = 0.0f;
    memset(&pad->touch, 0, sizeof(pad->touch));
}
