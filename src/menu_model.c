#include "menu_model.h"

#define ENTRY_TOGGLE(name, value) { name, COTW_ENTRY_TOGGLE, value, 1 }
#define ENTRY_ACTION(name)       { name, COTW_ENTRY_ACTION, 0, 0 }
#define ENTRY_INFO(name)         { name, COTW_ENTRY_READONLY, 0, 1 }

/*
 * This is deliberately a presentation/state model only. Entries marked
 * unavailable are placeholders until a verified COTW 02.11 game binding
 * exists; the menu must never report an unsupported cheat as successful.
 */
static const cotw_menu_entry animal_entries[] = {
    ENTRY_TOGGLE("Rare fur preference", 0),
    ENTRY_ACTION("Spawn animal"),
    ENTRY_ACTION("Great One controls"),
    ENTRY_INFO("Population data: not connected")
};

static const cotw_menu_entry player_entries[] = {
    ENTRY_ACTION("Add money"),
    ENTRY_ACTION("Add XP"),
    ENTRY_INFO("Player bindings: not verified")
};

static const cotw_menu_entry weapon_entries[] = {
    ENTRY_ACTION("Unlock weapons"),
    ENTRY_INFO("Weapon bindings: not verified")
};

static const cotw_menu_entry settings_entries[] = {
    ENTRY_TOGGLE("Menu sounds", 1),
    ENTRY_TOGGLE("Show control hints", 1),
    ENTRY_INFO("Open: R1 + Square")
};

static const cotw_menu_page pages[COTW_MENU_PAGE_COUNT] = {
    { "ANIMALS", animal_entries, sizeof(animal_entries) / sizeof(animal_entries[0]) },
    { "PLAYER", player_entries, sizeof(player_entries) / sizeof(player_entries[0]) },
    { "WEAPONS", weapon_entries, sizeof(weapon_entries) / sizeof(weapon_entries[0]) },
    { "SETTINGS", settings_entries, sizeof(settings_entries) / sizeof(settings_entries[0]) }
};

static uint8_t clamp_page(uint8_t page)
{
    return (uint8_t)(page % COTW_MENU_PAGE_COUNT);
}

static void normalize_selection(cotw_menu_state *state)
{
    const cotw_menu_page *page = cotw_menu_get_page(state->page);
    if (!page || page->entry_count == 0) {
        state->selected = 0;
    } else if (state->selected >= page->entry_count) {
        state->selected = (uint8_t)(page->entry_count - 1);
    }
}

void cotw_menu_init(cotw_menu_state *state)
{
    if (!state) return;
    state->page = COTW_PAGE_ANIMALS;
    state->selected = 0;
    state->visible = 0;
    state->reserved = 0;
    state->revision = 1;
}

const cotw_menu_page *cotw_menu_get_page(uint8_t page)
{
    if (page >= COTW_MENU_PAGE_COUNT) return 0;
    return &pages[page];
}

const cotw_menu_entry *cotw_menu_get_selected(const cotw_menu_state *state)
{
    const cotw_menu_page *page;
    if (!state) return 0;
    page = cotw_menu_get_page(state->page);
    if (!page || page->entry_count == 0 || state->selected >= page->entry_count)
        return 0;
    return &page->entries[state->selected];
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
    case COTW_INPUT_BACK:
        state->visible = 0;
        break;
    case COTW_INPUT_NEXT_PAGE:
        state->page = clamp_page((uint8_t)(state->page + 1));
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
            if (input == COTW_INPUT_UP) {
                state->selected = (uint8_t)((state->selected +
                    page->entry_count - 1) % page->entry_count);
            } else {
                state->selected = (uint8_t)((state->selected + 1) %
                                             page->entry_count);
            }
        }
        break;
    case COTW_INPUT_LEFT:
    case COTW_INPUT_RIGHT:
        entry = cotw_menu_get_selected(state);
        if (entry && entry->kind == COTW_ENTRY_TOGGLE && entry->available) {
            /* Page metadata is immutable; toggle values are held in state by
             * the renderer/controller integration, not written here. */
        }
        break;
    case COTW_INPUT_CONFIRM:
        /* Action dispatch is intentionally deferred until game functions
         * are identified and validated for CUSA08661 v02.11. */
        break;
    case COTW_INPUT_NONE:
    default:
        break;
    }

    changed = (old_page != state->page ||
               old_selected != state->selected ||
               old_visible != state->visible);
    if (changed) state->revision++;
    normalize_selection(state);
    return changed;
}
