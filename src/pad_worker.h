#ifndef COTW_PAD_WORKER_H
#define COTW_PAD_WORKER_H

#ifdef __cplusplus
extern "C" {
#endif

/* Starts a low-priority observer that reads only the controller handle
 * already opened by the game. It never calls scePadInit or scePadOpen. */
int cotw_pad_worker_start(void);
void cotw_pad_worker_stop(void);

#ifdef __cplusplus
}
#endif

#endif
