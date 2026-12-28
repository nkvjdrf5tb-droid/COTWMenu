#include <assert.h>
#include "menu_model.h"

int main(void)
{
    cotw_menu_state state;
    const cotw_menu_page *page;

    cotw_menu_init(&state);
    assert(state.visible == 0);
    assert(state.page == COTW_PAGE_ANIMALS);
    assert(cotw_menu_get_toggle(&state, COTW_PAGE_SETTINGS, 0) == 1);

    assert(cotw_menu_input(&state, COTW_INPUT_MENU_TOGGLE) == 1);
    assert(state.visible == 1);
    assert(cotw_menu_input(&state, COTW_INPUT_DOWN) == 1);
    assert(state.selected == 1);

    /* Unsupported game actions are inert; the toggle itself is local state. */
    assert(cotw_menu_input(&state, COTW_INPUT_CONFIRM) == 0);
    assert(cotw_menu_input(&state, COTW_INPUT_PREV_PAGE) == 1);
    assert(state.page == COTW_PAGE_SETTINGS);
    page = cotw_menu_get_page(state.page);
    assert(page && page->entry_count == 3);
    assert(cotw_menu_get_toggle(&state, COTW_PAGE_SETTINGS, 0) == 1);

    state.selected = 0;
    assert(cotw_menu_input(&state, COTW_INPUT_CONFIRM) == 1);
    assert(cotw_menu_get_toggle(&state, COTW_PAGE_SETTINGS, 0) == 0);
    assert(cotw_menu_input(&state, COTW_INPUT_BACK) == 1);
    assert(state.visible == 0);
    return 0;
}
