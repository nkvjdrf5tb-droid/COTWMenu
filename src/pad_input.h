#ifndef COTW_PAD_INPUT_H
#define COTW_PAD_INPUT_H

#include <stdint.h>
#include <orbis/Pad.h>
#include "menu_model.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Converts a sampled DualShock 4 state into one edge-triggered menu event. */
cotw_input cotw_pad_translate(const OrbisPadData *pad,
                              uint32_t *previous_buttons,
                              uint8_t menu_visible);

/* Neutralize all gameplay controls after the menu has consumed the sample. */
void cotw_pad_neutralize(OrbisPadData *pad);

#ifdef __cplusplus
}
#endif

#endif
