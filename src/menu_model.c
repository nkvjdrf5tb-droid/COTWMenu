#include "menu_model.h"

#define ENTRY_TOGGLE(name, value) { name, COTW_ENTRY_TOGGLE, value, 1 }
#define ENTRY_ACTION(name)       { name, COTW_ENTRY_ACTION, 0, 0 }
#define ENTRY_INFO(name)         { name, COTW_ENTRY_READONLY, 0, 1 }

/* These two experimental animal toggles are applied by the v02.11 reserve hook when its exact signatures match. */
static const cotw_menu_entry animal_entries[] = {
    ENTRY_TOGGLE("Rare fur on reserve load", 0),
    ENTRY_TOGGLE("Great One wolf (experimental)", 0),
    ENTRY_ACTION("Spawn animal"),
    ENTRY_ACTION("Great One controls"),
    ENTRY_ACTION("Species selection"),
    ENTRY_ACTION("Fur selection"),
    ENTRY_INFO("Reserve hook: version-gated")
};

static const cotw_menu_entry player_entries[] = {
    ENTRY_INFO("Money boost: not wired"),
    ENTRY_INFO("XP boost: not wired"),
    ENTRY_INFO("Skill points: not wired"),
    ENTRY_INFO("Perk points: not wired"),
    ENTRY_INFO("Profile layout needs runtime proof")
};

static const cotw_menu_entry weapon_entries[] = {
    ENTRY_INFO("Weapon unlocks: not wired"),
    ENTRY_INFO("Ammo unlocks: not wired"),
    ENTRY_INFO("Equipment unlocks: not wired"),
    ENTRY_INFO("Shop item IDs need PS4 proof"),
    ENTRY_INFO("No profile changes are applied")
};

static const cotw_menu_entry settings_entries[] = {
    ENTRY_TOGGLE("Menu sounds (local)", 0),
    ENTRY_TOGGLE("Show control hints", 1),
    ENTRY_TOGGLE("Close on pause (local)", 0),
    ENTRY_INFO("Open: R1 + Square")
};

static const cotw_menu_entry extras_entries[] = {
    ENTRY_ACTION("Quick travel"),
    ENTRY_ACTION("Trophy finder"),
    ENTRY_ACTION("Animal tracker"),
    ENTRY_INFO("More features reserved")
};

static const cotw_menu_page pages[COTW_MENU_PAGE_COUNT] = {
    { "ANIMALS", animal_entries, sizeof(animal_entries) / sizeof(animal_entries[0]) },
    { "PLAYER", player_entries, sizeof(player_entries) / sizeof(player_entries[0]) },
    { "WEAPONS", weapon_entries, sizeof(weapon_entries) / sizeof(weapon_entries[0]) },
    { "SETTINGS", settings_entries, sizeof(settings_entries) / sizeof(settings_entries[0]) },
    { "EXTRAS", extras_entries, sizeof(extras_entries) / sizeof(extras_entries[0]) }
};

void cotw_menu_init(cotw_menu_state *state)
{
    size_t p, i;
    if (!state) return;
    state->page = COTW_PAGE_ANIMALS;
    state->selected = 0;
    state->visible = 0;
    state->animal_hook_ready = 0;
    state->profile_hook_ready = 0;
    state->revision = 1;
    for (p = 0; p < COTW_MENU_PAGE_COUNT; ++p) {
        for (i = 0; i < COTW_MENU_MAX_ENTRIES; ++i) {
            state->toggles[p][i] = (i < pages[p].entry_count &&
                pages[p].entries[i].kind == COTW_ENTRY_TOGGLE)
                ? pages[p].entries[i].default_value : 0;
        }
    }
}

const cotw_menu_page *cotw_menu_get_page(uint8_t page)
{
    return page < COTW_MENU_PAGE_COUNT ? &pages[page] : 0;
}

const cotw_menu_entry *cotw_menu_get_selected(const cotw_menu_state *state)
{
    const cotw_menu_page *page;
    if (!state) return 0;
    page = cotw_menu_get_page(state->page);
    if (!page || state->selected >= page->entry_count) return 0;
    return &page->entries[state->selected];
}

int cotw_menu_get_toggle(const cotw_menu_state *state, uint8_t page,
                         uint8_t entry)
{
    const cotw_menu_page *metadata = cotw_menu_get_page(page);
    if (!state || !metadata || entry >= metadata->entry_count ||
        metadata->entries[entry].kind != COTW_ENTRY_TOGGLE) return 0;
    return state->toggles[page][entry] != 0;
}

int cotw_menu_input(cotw_menu_state *state, cotw_input input)
{
    const cotw_menu_page *page;
    const cotw_menu_entry *entry;
    uint8_t old_page, old_selected, old_visible;
    int changed = 0;
    if (!state) return 0;
    old_page = state->page;
    old_selected = state->selected;
    old_visible = state->visible;

    switch (input) {
    case COTW_INPUT_MENU_TOGGLE:
        state->visible = (uint8_t)!state->visible;
        break;
    case COTW_INPUT_BACK:
        state->visible = 0;
        break;
    case COTW_INPUT_NEXT_PAGE:
        state->page = (uint8_t)((state->page + 1) % COTW_MENU_PAGE_COUNT);
        state->selected = 0;
        break;
    case COTW_INPUT_PREV_PAGE:
        state->page = (uint8_t)((state->page + COTW_MENU_PAGE_COUNT - 1) %
                                COTW_MENU_PAGE_COUNT);
        state->selected = 0;
        break;
    case COTW_INPUT_UP:
    case COTW_INPUT_DOWN:
        page = cotw_menu_get_page(state->page);
        if (page && page->entry_count) {
            state->selected = input == COTW_INPUT_UP
                ? (uint8_t)((state->selected + page->entry_count - 1) %
                            page->entry_count)
                : (uint8_t)((state->selected + 1) % page->entry_count);
        }
        break;
    case COTW_INPUT_LEFT:
    case COTW_INPUT_RIGHT:
    case COTW_INPUT_CONFIRM:
        entry = cotw_menu_get_selected(state);
        if (state->visible && entry && entry->kind == COTW_ENTRY_TOGGLE &&
            entry->available) {
            state->toggles[state->page][state->selected] =
                (uint8_t)!state->toggles[state->page][state->selected];
            changed = 1;
        }
        /* Action entries remain inert; version-gated toggles are applied by hooks. */
        break;
    case COTW_INPUT_NONE:
    default:
        break;
    }
    if (old_page != state->page || old_selected != state->selected ||
        old_visible != state->visible) changed = 1;
    if (changed) state->revision++;
    return changed;
}
