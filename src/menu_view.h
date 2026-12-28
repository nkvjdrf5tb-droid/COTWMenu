#ifndef COTW_MENU_VIEW_H
#define COTW_MENU_VIEW_H

#include "menu_model.h"
#include "vov.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Convert a consistent menu-model snapshot into the renderer's immutable view. */
int cotw_menu_build_view(const cotw_menu_state *state, VovMenu *out_view);

#ifdef __cplusplus
}
#endif

#endif
