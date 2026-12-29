#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <Common.h>
#include "menu_model.h"
#include "pad_worker.h"
#include "gnm_hook.h"
#include "overlay_gpu.h"
#include "population_hook.h"

#define attr_public __attribute__((visibility("default")))
#define attr_module_hidden __attribute__((weak)) __attribute__((visibility("hidden")))
#define final_printf(fmt, ...) klog("[COTWMenu] " fmt, ##__VA_ARGS__)

attr_public const char *g_pluginName = "COTWMenu";
attr_public const char *g_pluginDesc = "COTWMenu full-screen menu foundation";
attr_public const char *g_pluginAuth = "COTWMenu project";
attr_public uint32_t g_pluginVersion = 0x00000201;

static OrbisPthread g_hook_thread;
static volatile int g_hook_worker_run;
static int g_hook_worker_started;
static volatile int g_hooks_ready;

static void write_marker(const char *path, const char *message)
{
    int32_t fd = sceKernelOpen(path, 0x200 | 0x001 | 0x400, 0777);
    if (fd >= 0) {
        (void)sceKernelWrite(fd, message, strlen(message));
        sceKernelClose(fd);
        final_printf("wrote marker: %s\n", path);
    } else {
        final_printf("marker open failed: %s (0x%08x)\n", path, fd);
    }
}

static void write_hook_status(unsigned attempts, int gpu_rc, int hook_rc,
                              const struct proc_info *info)
{
    char status[512];
    (void)snprintf(status, sizeof(status),
        "COTWMenu diagnostic\nattempt=%u\ngpu_rc=%d\nhook_rc=%d\n"
        "titleid=%s\nversion=%s\nbase=0x%llx\n"
        "hook_bits: GNM=%d PAD=%d VIDEOOUT=%d\n",
        attempts, gpu_rc, hook_rc,
        info ? info->titleid : "(null)",
        info ? info->version : "(null)",
        (unsigned long long)(info ? info->base_address : 0),
        hook_rc >= 0 ? (hook_rc & 1) != 0 : 0,
        hook_rc >= 0 ? (hook_rc & 2) != 0 : 0,
        hook_rc >= 0 ? (hook_rc & 4) != 0 : 0);
    write_marker("/data/GoldHEN/COTWMenu_status.txt", status);
}

/*
 * GoldHEN may invoke plugin_load before the target game has finished
 * publishing proc_info and its import table. A one-shot hook attempt at
 * plugin_load time permanently misses that window. Keep the controller
 * observer alive and retry until the exact game build is ready or the
 * plugin is unloaded.
 */
static void *hook_worker_main(void *arg)
{
    unsigned attempts = 0;
    (void)arg;

    while (__atomic_load_n(&g_hook_worker_run, __ATOMIC_ACQUIRE)) {
        struct proc_info info;
        int gpu_rc = -1;
        int hook_rc = -1;
        int population_rc = -1;

        memset(&info, 0, sizeof(info));
        if (sys_sdk_proc_info(&info) == 0 &&
            strcmp(info.titleid, "CUSA08661") == 0 &&
            strcmp(info.version, "02.11") == 0 &&
            info.base_address != 0) {
            gpu_rc = cotw_overlay_gpu_init();
            if (gpu_rc == 0)
                hook_rc = cotw_gnm_hook_install();

            /* GNM submit, VideoOut registration, and the pad-read hook
             * are all required for a usable full-screen menu. Without the
             * pad hook, polling can display the menu but cannot consume input
             * from the game. Tear down partial hooks and retry later. */
            /* GNM submit (bit 0) and VideoOut registration (bit 2) are
             * required for rendering. The imported pad-read hook (bit 1) is
             * optional: when absent, pad_worker keeps its own scePadReadState
             * polling path active. Requiring all three bits prevented the
             * menu from ever becoming ready on builds without that GOT slot. */
            if (hook_rc >= 0 && (hook_rc & 5) == 5) {
                if (hook_rc & 1)
                    population_rc = cotw_population_hook_install();
                cotw_pad_worker_set_animal_hook_ready(population_rc == 1);
                __atomic_store_n(&g_hooks_ready, 1, __ATOMIC_RELEASE);
                final_printf("overlay hooks ready: hooks=%d animal_hook=%d after %u retries\n",
                             hook_rc, (hook_rc & 2) != 0, population_rc, attempts);
                char runtime_status[256];
                (void)snprintf(runtime_status, sizeof(runtime_status),
                    "COTWMenu active; GNM and VideoOut hooks ready.\\n"
                    "PAD import hook=%s; independent controller polling active.\\n"
                    "hook_bits=%d; animal_hook=%d; retries=%u\\n",
                    (hook_rc & 2) ? "installed" : "not-installed",
                    hook_rc, population_rc, attempts);
                write_marker("/data/GoldHEN/COTWMenu_loaded.txt", runtime_status);
                break;
            }

            if (hook_rc >= 0)
                cotw_gnm_hook_remove();
            if (gpu_rc == 0)
                cotw_overlay_gpu_shutdown();
        }

        ++attempts;
        if ((attempts % 10u) == 1u) {
            final_printf("waiting for CUSA08661 v02.11: attempt=%u gpu=%d hooks=%d title=%s version=%s base=0x%llx\n",
                         attempts, gpu_rc, hook_rc, info.titleid, info.version,
                         (unsigned long long)info.base_address);
            write_hook_status(attempts, gpu_rc, hook_rc, &info);
        }
        sceKernelUsleep(1000000);
    }

    scePthreadExit(0);
    return 0;
}

static void stop_workers_and_hooks(void)
{
    __atomic_store_n(&g_hook_worker_run, 0, __ATOMIC_RELEASE);
    if (g_hook_worker_started) {
        (void)scePthreadJoin(g_hook_thread, 0);
        g_hook_worker_started = 0;
    }
    cotw_population_hook_remove();
    cotw_gnm_hook_remove();
    cotw_overlay_gpu_shutdown();
    cotw_pad_worker_stop();
    __atomic_store_n(&g_hooks_ready, 0, __ATOMIC_RELEASE);
}

int32_t attr_public plugin_load(int32_t argc, const char *argv[])
{
    int pad_rc;
    int thread_rc;
    (void)argc;
    (void)argv;

    pad_rc = cotw_pad_worker_start();
    if (pad_rc != 0) {
        final_printf("controller worker start failed: %d\n", pad_rc);
        write_marker("/data/GoldHEN/COTWMenu_loaded.txt",
                     "COTWMenu plugin entry ran, but controller worker startup failed.\n");
        return 0;
    }

    __atomic_store_n(&g_hook_worker_run, 1, __ATOMIC_RELEASE);
    thread_rc = scePthreadCreate(&g_hook_thread, 0, hook_worker_main, 0,
                                 "COTWMenuHooks");
    if (thread_rc != 0) {
        __atomic_store_n(&g_hook_worker_run, 0, __ATOMIC_RELEASE);
        cotw_pad_worker_stop();
        final_printf("hook retry worker start failed: %d\n", thread_rc);
        write_marker("/data/GoldHEN/COTWMenu_loaded.txt",
                     "COTWMenu plugin entry ran, but hook worker startup failed.\n");
        return 0;
    }
    g_hook_worker_started = 1;
    final_printf("plugin entry accepted; waiting for exact game process and retrying hook setup. Open chord R1 + Square.\n");
    write_marker("/data/GoldHEN/COTWMenu_loaded.txt",
                 "COTWMenu plugin entry active; waiting for CUSA08661 v02.11 hooks.\n");
    return 0;
}

int32_t attr_public plugin_unload(int32_t argc, const char *argv[])
{
    (void)argc;
    (void)argv;
    stop_workers_and_hooks();
    final_printf("plugin_unload executed; overlay hooks and controller observer stopped.\n");
    return 0;
}

int32_t attr_module_hidden module_start(int64_t argc, const void *args)
{
    (void)argc;
    (void)args;
    write_marker("/data/GoldHEN/COTWMenu_module_started.txt",
                 "COTWMenu module_start executed.\n");
    return 0;
}

int32_t attr_module_hidden module_stop(int64_t argc, const void *args)
{
    (void)argc;
    (void)args;
    stop_workers_and_hooks();
    return 0;
}
