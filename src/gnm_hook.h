#ifndef COTW_GNM_HOOK_H
#define COTW_GNM_HOOK_H

#include "pm4_scan.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Install/remove a pass-through observer on the game's imported GNM flip call.
 * Installation is restricted to CUSA08661 v02.11. */
int cotw_gnm_hook_install(void);
void cotw_gnm_hook_remove(void);
int cotw_gnm_hook_get_target(cotw_pm4_target *out_target);

#ifdef __cplusplus
}
#endif

#endif
