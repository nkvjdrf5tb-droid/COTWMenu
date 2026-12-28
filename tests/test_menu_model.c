#include <assert.h>
#include "menu_model.h"

int main(void)
{
    cotw_menu_state state;
    const cotw_menu_page *page;

    cotw_menu_init(&state);
    assert(state.visible == 0);
    assert(state.page == COTW_PAGE_ANIMALS);
    assert(COTW_MENU_PAGE_COUNT == 5);
    page = cotw_menu_get_page(COTW_PAGE_ANIMALS);
    assert(page && page->entry_count == 7);
    assert(cotw_menu_get_toggle(&state, COTW_PAGE_ANIMALS, 1) == 0);
    assert(cotw_menu_get_toggle(&state, COTW_PAGE_SETTINGS, 1) == 1);
    assert(cotw_menu_get_toggle(&state, COTW_PAGE_PLAYER, 0) == 0);
    assert(cotw_menu_get_toggle(&state, COTW_PAGE_PLAYER, 1) == 0);
    assert(cotw_menu_get_toggle(&state, COTW_PAGE_PLAYER, 2) == 0);

    assert(cotw_menu_input(&state, COTW_INPUT_MENU_TOGGLE) == 1);
    assert(state.visible == 1);
    assert(cotw_menu_input(&state, COTW_INPUT_DOWN) == 1);
    assert(state.selected == 1);
    /* Experimental Great One wolf toggle is opt-in. */
    assert(cotw_menu_input(&state, COTW_INPUT_CONFIRM) == 1);
    assert(cotw_menu_get_toggle(&state, COTW_PAGE_ANIMALS, 1) == 1);

    state.selected = 2;
    assert(cotw_menu_input(&state, COTW_INPUT_CONFIRM) == 0);
    assert(cotw_menu_input(&state, COTW_INPUT_PREV_PAGE) == 1);
    assert(state.page == COTW_PAGE_EXTRAS);
    assert(cotw_menu_input(&state, COTW_INPUT_NEXT_PAGE) == 1);
    assert(state.page == COTW_PAGE_ANIMALS);

    state.page = COTW_PAGE_SETTINGS;
    state.selected = 1;
    assert(cotw_menu_input(&state, COTW_INPUT_CONFIRM) == 1);
    assert(cotw_menu_get_toggle(&state, COTW_PAGE_SETTINGS, 1) == 0);
    assert(cotw_menu_input(&state, COTW_INPUT_BACK) == 1);
    assert(state.visible == 0);

    state.visible = 1;
    state.page = COTW_PAGE_PLAYER;
    state.selected = 0;
    assert(cotw_menu_input(&state, COTW_INPUT_CONFIRM) == 1);
    assert(cotw_menu_get_toggle(&state, COTW_PAGE_PLAYER, 0) == 1);
    state.selected = 1;
    assert(cotw_menu_input(&state, COTW_INPUT_CONFIRM) == 1);
    assert(cotw_menu_get_toggle(&state, COTW_PAGE_PLAYER, 1) == 1);
    state.selected = 2;
    assert(cotw_menu_input(&state, COTW_INPUT_CONFIRM) == 1);
    assert(cotw_menu_get_toggle(&state, COTW_PAGE_PLAYER, 2) == 1);

    page = cotw_menu_get_page(COTW_PAGE_WEAPONS);
    assert(page && page->entry_count == 5);
    assert(cotw_menu_get_toggle(&state, COTW_PAGE_WEAPONS, 0) == 0);
    state.page = COTW_PAGE_WEAPONS;
    state.selected = 0;
    assert(cotw_menu_input(&state, COTW_INPUT_CONFIRM) == 1);
    assert(cotw_menu_get_toggle(&state, COTW_PAGE_WEAPONS, 0) == 1);
    return 0;
}
