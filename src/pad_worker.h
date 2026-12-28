#ifndef COTW_PAD_WORKER_H
#define COTW_PAD_WORKER_H

#include "menu_model.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Reads only the controller handle already opened by the game. */
int cotw_pad_worker_start(void);
void cotw_pad_worker_stop(void);

/* Thread-safe copy for the future renderer callback. */
int cotw_pad_worker_snapshot(cotw_menu_state *out_state);

#ifdef __cplusplus
}
#endif

#endif
