#include <stdint.h>
#include <string.h>
#include <orbis/libkernel.h>
#include <orbis/Pad.h>
#include <orbis/UserService.h>
#include "pad_worker.h"
#include "menu_model.h"
#include "pad_input.h"

/* The worker observes the game's existing pad handle; it does not claim a
 * second controller port or detour the game's input functions. */
typedef int32_t (*get_user_fn)(int32_t *);
typedef int32_t (*get_pad_handle_fn)(int32_t, uint32_t, uint32_t);
typedef int32_t (*read_pad_fn)(int32_t, OrbisPadData *);

static get_user_fn p_get_foreground_user;
static get_user_fn p_get_initial_user;
static get_pad_handle_fn p_get_pad_handle;
static read_pad_fn p_read_pad_state;

static OrbisPthread g_pad_thread;
static volatile int g_pad_run;
static volatile int g_pad_done = 1;
static int g_pad_thread_started;
static cotw_menu_state g_pad_menu;
static uint32_t g_previous_buttons;

static int resolve_pad_api(void)
{
    int32_t result = 0;
    int32_t user_module, pad_module;

    user_module = (int32_t)sceKernelLoadStartModule(
        "libSceUserService.sprx", 0, 0, 0, 0, &result);
    if (user_module < 0) return -1;

    pad_module = (int32_t)sceKernelLoadStartModule(
        "libScePad.sprx", 0, 0, 0, 0, &result);
    if (pad_module < 0) return -2;

    if (sceKernelDlsym(user_module, "sceUserServiceGetForegroundUser",
                       (void **)&p_get_foreground_user) < 0)
        p_get_foreground_user = 0;
    if (sceKernelDlsym(user_module, "sceUserServiceGetInitialUser",
                       (void **)&p_get_initial_user) < 0)
        p_get_initial_user = 0;
    if (sceKernelDlsym(pad_module, "scePadGetHandle",
                       (void **)&p_get_pad_handle) < 0)
        p_get_pad_handle = 0;
    if (sceKernelDlsym(pad_module, "scePadReadState",
                       (void **)&p_read_pad_state) < 0)
        p_read_pad_state = 0;

    return (p_get_initial_user && p_get_pad_handle && p_read_pad_state) ? 0 : -3;
}

static int acquire_game_pad(void)
{
    int32_t user = 0;
    int32_t handle = -1;

    if (p_get_foreground_user && p_get_foreground_user(&user) == 0 && user > 0)
        handle = p_get_pad_handle(user, ORBIS_PAD_PORT_TYPE_STANDARD, 0);

    if (handle < 0 && p_get_initial_user &&
        p_get_initial_user(&user) == 0 && user > 0)
        handle = p_get_pad_handle(user, ORBIS_PAD_PORT_TYPE_STANDARD, 0);

    return handle;
}

static void *pad_worker_main(void *arg)
{
    int32_t pad_handle = -1;
    unsigned read_failures = 0;
    uint64_t next_resolve = 0;
    (void)arg;

    /* Let the game initialize UserService and open its own controller first. */
    for (unsigned waited = 0; waited < 10000 && g_pad_run; waited += 100)
        sceKernelUsleep(100000);

    while (g_pad_run) {
        uint64_t now = sceKernelGetProcessTime();

        if ((!p_get_pad_handle || !p_read_pad_state ||
             (pad_handle < 0 && now >= next_resolve))) {
            if (resolve_pad_api() == 0)
                pad_handle = acquire_game_pad();
            next_resolve = now + 1000000;
        }

        if (pad_handle >= 0 && p_read_pad_state) {
            OrbisPadData data;
            memset(&data, 0, sizeof(data));
            if (p_read_pad_state(pad_handle, &data) == 0 && data.connected) {
                cotw_input input;
                read_failures = 0;
                input = cotw_pad_translate(&data, &g_previous_buttons,
                                           g_pad_menu.visible);
                if (input != COTW_INPUT_NONE)
                    (void)cotw_menu_input(&g_pad_menu, input);
            } else if (++read_failures > 375) {
                pad_handle = -1;
                read_failures = 0;
                next_resolve = 0;
            }
        }

        sceKernelUsleep(8000);
    }

    g_pad_done = 1;
    scePthreadExit(0);
    return 0;
}

int cotw_pad_worker_start(void)
{
    int rc;
    if (g_pad_thread_started) return 0;

    cotw_menu_init(&g_pad_menu);
    g_previous_buttons = 0;
    g_pad_done = 0;
    g_pad_run = 1;

    rc = scePthreadCreate(&g_pad_thread, 0, pad_worker_main, 0, "COTWMenuPad");
    if (rc != 0) {
        g_pad_run = 0;
        g_pad_done = 1;
        return rc;
    }
    g_pad_thread_started = 1;
    return 0;
}

void cotw_pad_worker_stop(void)
{
    if (!g_pad_thread_started) return;
    g_pad_run = 0;
    (void)scePthreadJoin(g_pad_thread, 0);
    g_pad_thread_started = 0;
    g_pad_done = 1;
}
