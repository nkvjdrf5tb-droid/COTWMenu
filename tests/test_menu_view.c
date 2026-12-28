#include <assert.h>
#include <string.h>
#include "menu_view.h"

int main(void)
{
    cotw_menu_state state;
    VovMenu view;

    cotw_menu_init(&state);
    assert(cotw_menu_build_view(&state, &view) == 0);

    state.visible = 1;
    assert(cotw_menu_build_view(&state, &view) == 1);
    assert(strcmp(view.title, "THE HUNTER") == 0);
    assert(strcmp(view.section, "ANIMALS") == 0);
    assert(strcmp(view.status, "R1 + SQUARE TO CLOSE") == 0);
    assert(view.show_fps == 0);
    assert(view.full_screen == 1);
    assert(view.nrows == 7);
    assert(strcmp(view.rows[0].label, "Rare fur on reserve load") == 0);
    assert(strcmp(view.rows[1].label, "Great One wolf (experimental)") == 0);
    assert(strstr(view.note, "RESERVE HOOK NOT READY") != 0);
    assert(view.rows[0].kind == VOV_TOGGLE);
    assert(view.rows[2].tag == VOV_TAG_INERT);
    assert(strcmp(view.rows[2].value, "LOCKED") == 0);
    state.animal_hook_ready = 1;
    assert(cotw_menu_build_view(&state, &view) == 1);
    assert(strstr(view.note, "EXPERIMENTAL RESERVE HOOK READY") != 0);

    state.page = COTW_PAGE_PLAYER;
    state.selected = 1;
    assert(cotw_menu_build_view(&state, &view) == 1);
    assert(strcmp(view.section, "PLAYER") == 0);
    assert(view.sel == 1);
    assert(view.nrows == 5);
    assert(strcmp(view.rows[0].label, "Money boost (1M)") == 0);
    assert(strcmp(view.rows[1].label, "XP boost (1M)") == 0);
    assert(strcmp(view.rows[2].label, "Skill points (99)") == 0);
    assert(strstr(view.note, "PROFILE HOOK NOT READY") != 0);
    state.profile_hook_ready = 1;
    assert(cotw_menu_build_view(&state, &view) == 1);
    assert(strstr(view.note, "PROFILE HOOK READY") != 0);

    state.page = COTW_PAGE_WEAPONS;
    state.selected = 0;
    assert(cotw_menu_build_view(&state, &view) == 1);
    assert(strcmp(view.section, "WEAPONS") == 0);
    assert(view.nrows == 5);
    assert(strcmp(view.rows[0].label, "Unlock all weapons (shop)") == 0);
    assert(view.rows[0].kind == VOV_TOGGLE);
    return 0;
}
