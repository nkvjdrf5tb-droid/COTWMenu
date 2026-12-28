#ifndef COTW_PAD_WORKER_H
#define COTW_PAD_WORKER_H

#include "menu_model.h"
#include <orbis/Pad.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Reads only the controller handle already opened by the game. */
int cotw_pad_worker_start(void);
int cotw_pad_worker_resolve_read_state(void **out_function);
void cotw_pad_worker_stop(void);

/* Thread-safe copy for the future renderer callback. */
int cotw_pad_worker_snapshot(cotw_menu_state *out_state);
void cotw_pad_worker_set_hook_active(int active);
void cotw_pad_worker_set_animal_hook_ready(int ready);
void cotw_pad_worker_set_profile_hook_ready(int ready);
void cotw_pad_worker_process(OrbisPadData *data);

#ifdef __cplusplus
}
#endif

#endif
