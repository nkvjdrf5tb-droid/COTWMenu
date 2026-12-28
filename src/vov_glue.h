#ifndef COTW_VOV_GLUE_H
#define COTW_VOV_GLUE_H

#include "menu_model.h"
#include "vov.h"

#ifdef __cplusplus
extern "C" {
#endif

void cotw_vov_build_menu(const cotw_menu_state *state, VovMenu *out_menu);

#ifdef __cplusplus
}
#endif

#endif
