#include "menu_view.h"

#include <stdio.h>
#include <string.h>

int cotw_menu_build_view(const cotw_menu_state *state, VovMenu *out_view)
{
    const cotw_menu_page *page;
    if (!state || !out_view || !state->visible ||
        state->page >= COTW_MENU_PAGE_COUNT)
        return 0;

    page = cotw_menu_get_page(state->page);
    if (!page || !page->entries || page->entry_count > 16)
        return 0;

    memset(out_view, 0, sizeof(*out_view));
    (void)snprintf(out_view->title, sizeof(out_view->title), "THE HUNTER");
    out_view->full_screen = 1;
    (void)snprintf(out_view->section, sizeof(out_view->section), "%s", page->title);
    (void)snprintf(out_view->status, sizeof(out_view->status), "R1 + SQUARE TO CLOSE");
    out_view->sel = state->selected < page->entry_count ? state->selected : 0;
    out_view->nrows = (int)page->entry_count;

    for (size_t i = 0; i < page->entry_count; ++i) {
        const cotw_menu_entry *entry = &page->entries[i];
        VovRow *row = &out_view->rows[i];
        (void)snprintf(row->label, sizeof(row->label), "%s", entry->label);

        if (entry->kind == COTW_ENTRY_TOGGLE) {
            row->kind = VOV_TOGGLE;
            row->on = cotw_menu_get_toggle(state, state->page, (uint8_t)i);
            row->tag = row->on ? VOV_TAG_ACTIVE : VOV_TAG_READY;
        } else {
            row->kind = VOV_TEXT;
            if (entry->kind == COTW_ENTRY_ACTION) {
                (void)snprintf(row->value, sizeof(row->value), "%s",
                               entry->available ? "READY" : "LOCKED");
                row->tag = entry->available ? VOV_TAG_READY : VOV_TAG_INERT;
            } else {
                (void)snprintf(row->value, sizeof(row->value), "INFO");
                row->tag = VOV_TAG_LIMITED;
            }
        }
    }

    if (state->page == COTW_PAGE_PLAYER) {
        (void)snprintf(out_view->note, sizeof(out_view->note),
                       state->profile_hook_ready
                           ? "PROFILE HOOK READY"
                           : "PROFILE HOOK NOT READY");
    } else if (state->page == COTW_PAGE_ANIMALS) {
        (void)snprintf(out_view->note, sizeof(out_view->note),
                       state->animal_hook_ready
                           ? "EXPERIMENTAL RESERVE HOOK READY"
                           : "RESERVE HOOK NOT READY");
    } else {
        (void)snprintf(out_view->note, sizeof(out_view->note),
                       "MORE GAME HOOKS NOT READY");
    }
    if (cotw_menu_get_toggle(state, COTW_PAGE_SETTINGS, 1)) {
        (void)snprintf(out_view->hints, sizeof(out_view->hints),
                       "UP/DOWN SELECT | LEFT/RIGHT CHANGE");
    }
    return 1;
}
