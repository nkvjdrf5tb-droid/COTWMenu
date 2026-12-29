#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <orbis/libkernel.h>
#include <orbis/Pad.h>
#include <orbis/UserService.h>
#include "pad_worker.h"
#include "pad_input.h"
#include "overlay_gpu.h"

typedef int32_t (*get_user_fn)(int32_t *);
typedef int32_t (*get_pad_handle_fn)(int32_t, uint32_t, uint32_t);
typedef int32_t (*read_pad_fn)(int32_t, OrbisPadData *);

static get_user_fn p_get_foreground_user;
static get_user_fn p_get_initial_user;
static get_pad_handle_fn p_get_pad_handle;
static read_pad_fn p_read_pad_state;
static int32_t g_user_module = -1;
static int32_t g_pad_module = -1;

static OrbisPthread g_pad_thread;
static OrbisPthreadMutex g_menu_mutex;
static volatile int g_pad_run;
static int g_pad_thread_started;
static int g_menu_mutex_ready;
static volatile int g_pad_hook_active;
static volatile int g_menu_visible;
static cotw_menu_state g_pad_menu;
static uint32_t g_previous_buttons;

/* One-shot evidence that the physical open chord reached either input path. */
static void write_input_marker(const char *source, uint32_t buttons, int visible)
{
    char message[192];
    int n = snprintf(message, sizeof(message),
        "source=%s\\nbuttons=0x%08x\\nmenu_visible=%d\\npad_got_hook=%d\\n",
        source, buttons, visible,
        __atomic_load_n(&g_pad_hook_active, __ATOMIC_ACQUIRE));
    int32_t fd = sceKernelOpen("/data/GoldHEN/COTWMenu_input.txt",
                               0x200 | 0x001 | 0x400, 0777);
    if (fd >= 0) {
        if (n > 0) (void)sceKernelWrite(fd, message,
            (size_t)(n < (int)sizeof(message) ? n : (int)sizeof(message)));
        sceKernelClose(fd);
    }
}

static int resolve_pad_api(void)
{
    int32_t result = 0;

    if (g_user_module < 0) {
        g_user_module = (int32_t)sceKernelLoadStartModule(
            "libSceUserService.sprx", 0, 0, 0, 0, &result);
        if (g_user_module < 0) return -1;
    }
    if (g_pad_module < 0) {
        g_pad_module = (int32_t)sceKernelLoadStartModule(
            "libScePad.sprx", 0, 0, 0, 0, &result);
        if (g_pad_module < 0) return -2;
    }

    if (!p_get_foreground_user &&
        sceKernelDlsym(g_user_module, "sceUserServiceGetForegroundUser",
                       (void **)&p_get_foreground_user) < 0)
        p_get_foreground_user = 0;
    if (!p_get_initial_user &&
        sceKernelDlsym(g_user_module, "sceUserServiceGetInitialUser",
                       (void **)&p_get_initial_user) < 0)
        p_get_initial_user = 0;
    if (!p_get_pad_handle &&
        sceKernelDlsym(g_pad_module, "scePadGetHandle",
                       (void **)&p_get_pad_handle) < 0)
        p_get_pad_handle = 0;
    if (!p_read_pad_state &&
        sceKernelDlsym(g_pad_module, "scePadReadState",
                       (void **)&p_read_pad_state) < 0)
        p_read_pad_state = 0;

    return (p_get_initial_user && p_get_pad_handle && p_read_pad_state) ? 0 : -3;
}


int cotw_pad_worker_resolve_read_state(void **out_function)
{
    int32_t result = 0;
    if (!out_function) return -1;
    if (g_pad_module < 0) {
        g_pad_module = (int32_t)sceKernelLoadStartModule(
            "libScePad.sprx", 0, 0, 0, 0, &result);
        if (g_pad_module < 0) return -2;
    }
    if (!p_read_pad_state &&
        sceKernelDlsym(g_pad_module, "scePadReadState",
                       (void **)&p_read_pad_state) < 0)
        p_read_pad_state = 0;
    if (!p_read_pad_state) return -3;
    *out_function = (void *)p_read_pad_state;
    return 0;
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

    /* Give the game time to initialize UserService and open its own pad. */
    for (unsigned waited = 0; waited < 10000 &&
         __atomic_load_n(&g_pad_run, __ATOMIC_ACQUIRE); waited += 100)
        sceKernelUsleep(100000);

    while (__atomic_load_n(&g_pad_run, __ATOMIC_ACQUIRE)) {
        uint64_t now = sceKernelGetProcessTime();

        if ((!p_get_pad_handle || !p_read_pad_state ||
             (pad_handle < 0 && now >= next_resolve))) {
            if (resolve_pad_api() == 0)
                pad_handle = acquire_game_pad();
            next_resolve = now + 1000000;
        }

        /* Keep independent controller polling active even when the game's
         * scePadReadState import is hooked. Some game paths can bypass that
         * executable GOT slot; polling provides a second route to menu input.
         * Both routes share g_previous_buttons and g_menu_mutex, so the same
         * button edge is handled only once. The hook still neutralizes the
         * sample delivered to the game whenever it observes an open menu. */

        if (pad_handle >= 0 && p_read_pad_state) {
            OrbisPadData data;
            memset(&data, 0, sizeof(data));
            if (p_read_pad_state(pad_handle, &data) == 0 && data.connected) {
                cotw_input input;
                read_failures = 0;
                (void)scePthreadMutexLock(&g_menu_mutex);
                input = cotw_pad_translate(&data, &g_previous_buttons,
                                           g_pad_menu.visible);
                if (input != COTW_INPUT_NONE)
                    (void)cotw_menu_input(&g_pad_menu, input);
                int menu_visible = g_pad_menu.visible;
                __atomic_store_n(&g_menu_visible, menu_visible, __ATOMIC_RELEASE);
                (void)scePthreadMutexUnlock(&g_menu_mutex);
                if (input == COTW_INPUT_MENU_TOGGLE)
                    write_input_marker("worker_poll", data.buttons, menu_visible);
            } else if (++read_failures > 375) {
                pad_handle = -1;
                read_failures = 0;
                next_resolve = 0;
            }
        }

        sceKernelUsleep(8000);
    }

    scePthreadExit(0);
    return 0;
}

int cotw_pad_worker_start(void)
{
    int rc;
    if (g_pad_thread_started) return 0;

    if (!g_menu_mutex_ready) {
        rc = scePthreadMutexInit(&g_menu_mutex, 0, "COTWMenuState");
        if (rc != 0) return rc;
        g_menu_mutex_ready = 1;
    }

    cotw_menu_init(&g_pad_menu);
    __atomic_store_n(&g_menu_visible, 0, __ATOMIC_RELEASE);
    g_previous_buttons = 0;
    __atomic_store_n(&g_pad_run, 1, __ATOMIC_RELEASE);

    rc = scePthreadCreate(&g_pad_thread, 0, pad_worker_main, 0, "COTWMenuPad");
    if (rc != 0) {
        __atomic_store_n(&g_pad_run, 0, __ATOMIC_RELEASE);
        return rc;
    }
    g_pad_thread_started = 1;
    return 0;
}


void cotw_pad_worker_set_hook_active(int active)
{
    if (g_menu_mutex_ready)
        (void)scePthreadMutexLock(&g_menu_mutex);
    g_previous_buttons = 0;
    __atomic_store_n(&g_pad_hook_active, active ? 1 : 0, __ATOMIC_RELEASE);
    if (g_menu_mutex_ready)
        (void)scePthreadMutexUnlock(&g_menu_mutex);
}

void cotw_pad_worker_set_animal_hook_ready(int ready)
{
    if (!g_menu_mutex_ready)
        return;
    (void)scePthreadMutexLock(&g_menu_mutex);
    g_pad_menu.animal_hook_ready = ready ? 1u : 0u;
    (void)scePthreadMutexUnlock(&g_menu_mutex);
}

void cotw_pad_worker_process(OrbisPadData *data)
{
    cotw_input input;
    int was_visible;

    if (!data || !data->connected || !g_menu_mutex_ready)
        return;

    (void)scePthreadMutexLock(&g_menu_mutex);
    was_visible = g_pad_menu.visible != 0;
    input = cotw_pad_translate(data, &g_previous_buttons,
                               g_pad_menu.visible);
    if (input != COTW_INPUT_NONE)
        (void)cotw_menu_input(&g_pad_menu, input);
    int menu_visible = g_pad_menu.visible;
    __atomic_store_n(&g_menu_visible, menu_visible, __ATOMIC_RELEASE);
    (void)scePthreadMutexUnlock(&g_menu_mutex);
    if (input == COTW_INPUT_MENU_TOGGLE)
        write_input_marker("game_pad_hook", data->buttons, menu_visible);
    /* Fail open if the overlay is not actually reaching scanout. This avoids
     * trapping the player in an invisible menu when the GPU target/flip path
     * is not rendering. The R1+Square chord frame is still consumed. */
    if ((was_visible && cotw_overlay_gpu_is_presented_recently()) ||
        input == COTW_INPUT_MENU_TOGGLE) {
        cotw_pad_neutralize(data);
    }
}

int cotw_pad_worker_menu_visible(void)
{
    return __atomic_load_n(&g_menu_visible, __ATOMIC_ACQUIRE) != 0;
}

int cotw_pad_worker_snapshot(cotw_menu_state *out_state)
{
    if (!out_state || !g_menu_mutex_ready) return -1;
    (void)scePthreadMutexLock(&g_menu_mutex);
    *out_state = g_pad_menu;
    (void)scePthreadMutexUnlock(&g_menu_mutex);
    return 0;
}

void cotw_pad_worker_stop(void)
{
    if (!g_pad_thread_started) return;
    __atomic_store_n(&g_pad_run, 0, __ATOMIC_RELEASE);
    (void)scePthreadJoin(g_pad_thread, 0);
    g_pad_thread_started = 0;
    if (g_menu_mutex_ready) {
        (void)scePthreadMutexDestroy(&g_menu_mutex);
        g_menu_mutex_ready = 0;
    }
}
