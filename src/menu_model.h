#ifndef COTW_MENU_MODEL_H
#define COTW_MENU_MODEL_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define COTW_MENU_TITLE_MAX 32
#define COTW_MENU_PAGE_COUNT 4

typedef enum {
    COTW_PAGE_ANIMALS = 0,
    COTW_PAGE_PLAYER,
    COTW_PAGE_WEAPONS,
    COTW_PAGE_SETTINGS
} cotw_page_id;

typedef enum {
    COTW_ENTRY_TOGGLE = 0,
    COTW_ENTRY_ACTION,
    COTW_ENTRY_READONLY
} cotw_entry_kind;

typedef enum {
    COTW_INPUT_NONE = 0,
    COTW_INPUT_UP,
    COTW_INPUT_DOWN,
    COTW_INPUT_LEFT,
    COTW_INPUT_RIGHT,
    COTW_INPUT_CONFIRM,
    COTW_INPUT_BACK,
    COTW_INPUT_NEXT_PAGE,
    COTW_INPUT_PREV_PAGE
} cotw_input;

typedef struct {
    const char *label;
    cotw_entry_kind kind;
    int enabled;
    int available;
} cotw_menu_entry;

typedef struct {
    const char *title;
    const cotw_menu_entry *entries;
    size_t entry_count;
} cotw_menu_page;

typedef struct {
    uint8_t page;
    uint8_t selected;
    uint8_t visible;
    uint8_t reserved;
    uint32_t revision;
} cotw_menu_state;

/* Initializes a closed menu on the Animals page. */
void cotw_menu_init(cotw_menu_state *state);

/* Applies one abstract input event. Returns nonzero if state changed. */
int cotw_menu_input(cotw_menu_state *state, cotw_input input);

/* Read-only page metadata for the renderer. */
const cotw_menu_page *cotw_menu_get_page(uint8_t page);

/* Current entry, or NULL when the page has no entries. */
const cotw_menu_entry *cotw_menu_get_selected(const cotw_menu_state *state);

#ifdef __cplusplus
}
#endif

#endif
