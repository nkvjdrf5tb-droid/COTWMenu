#include "vov_glue.h"

#include <string.h>

static void copy_text(char *dst, size_t capacity, const char *src)
{
    size_t i = 0;
    if (!capacity) return;
    while (src && src[i] && i + 1 < capacity) {
        dst[i] = src[i];
        ++i;
    }
    dst[i] = 0;
}

void cotw_vov_build_menu(const cotw_menu_state *state, VovMenu *out_menu)
{
    const cotw_menu_page *page;
    if (!out_menu) return;
    memset(out_menu, 0, sizeof(*out_menu));
    if (!state) return;

    page = cotw_menu_get_page(state->page);
    if (!page) return;

    copy_text(out_menu->title, sizeof(out_menu->title), "THE HUNTER");
    copy_text(out_menu->section, sizeof(out_menu->section), page->title);
    copy_text(out_menu->status, sizeof(out_menu->status),
              "R1 + SQUARE CLOSES MENU");
    copy_text(out_menu->hints, sizeof(out_menu->hints),
              "UP/DOWN SELECT | LEFT/RIGHT CHANGE");
    copy_text(out_menu->note, sizeof(out_menu->note),
              "L1/R1 PAGE | O CLOSE | GAME ACTIONS PENDING");

    out_menu->full_screen = 1;
    out_menu->show_fps = 0;
    out_menu->sel = state->selected;
    out_menu->nrows = (int)page->entry_count;
    if (out_menu->nrows > 16) out_menu->nrows = 16;

    for (int i = 0; i < out_menu->nrows; ++i) {
        const cotw_menu_entry *entry = &page->entries[i];
        VovRow *row = &out_menu->rows[i];
        copy_text(row->label, sizeof(row->label), entry->label);

        if (entry->kind == COTW_ENTRY_TOGGLE) {
            row->kind = VOV_TOGGLE;
            row->on = cotw_menu_get_toggle(state, state->page, (uint8_t)i);
            row->tag = row->on ? VOV_TAG_ACTIVE : VOV_TAG_READY;
        } else if (entry->kind == COTW_ENTRY_ACTION) {
            row->kind = VOV_TEXT;
            copy_text(row->value, sizeof(row->value),
                      entry->available ? "READY" : "LOCKED");
            row->tag = entry->available ? VOV_TAG_READY : VOV_TAG_INERT;
        } else {
            row->kind = VOV_TEXT;
            copy_text(row->value, sizeof(row->value), "INFO");
            row->tag = VOV_TAG_LIMITED;
        }
    }
}
