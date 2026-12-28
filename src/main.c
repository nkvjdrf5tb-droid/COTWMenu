#include <stdio.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <Common.h>
#include "menu_model.h"
#include "pad_worker.h"
#include "gnm_hook.h"
#include "overlay_gpu.h"
#include "population_hook.h"
#include "profile_hook.h"

#define attr_public __attribute__((visibility("default")))
#define attr_module_hidden __attribute__((weak)) __attribute__((visibility("hidden")))
#define final_printf(fmt, ...) klog("[COTWMenu] " fmt, ##__VA_ARGS__)

attr_public const char *g_pluginName = "COTWMenu";
attr_public const char *g_pluginDesc = "COTWMenu full-screen menu foundation";
attr_public const char *g_pluginAuth = "COTWMenu project";
attr_public uint32_t g_pluginVersion = 0x00000200;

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

int32_t attr_public plugin_load(int32_t argc, const char *argv[])
{
    int pad_rc, gpu_rc = -1, hook_rc = -1;
    int population_rc = -1, profile_rc = -1;
    (void)argc;
    (void)argv;
    pad_rc = cotw_pad_worker_start();
    if (pad_rc == 0) {
        gpu_rc = cotw_overlay_gpu_init();
        if (gpu_rc == 0)
            hook_rc = cotw_gnm_hook_install();
        if (hook_rc == 7) {
            population_rc = cotw_population_hook_install();
            profile_rc = cotw_profile_hook_install();
        }
        cotw_pad_worker_set_animal_hook_ready(population_rc == 1);
        cotw_pad_worker_set_profile_hook_ready(profile_rc == 1);
        if (hook_rc != 7) {
            cotw_profile_hook_remove();
            cotw_population_hook_remove();
            cotw_gnm_hook_remove();
            if (gpu_rc == 0)
                cotw_overlay_gpu_shutdown();
            cotw_pad_worker_stop();
        }
    }
    final_printf("pad=%d overlay_memory=%d hooks=%d (GNM=1 PAD=2 VIDEOOUT=4) animal_hook=%d profile_hook=%d; open chord R1 + Square\n",
                 pad_rc, gpu_rc, hook_rc, population_rc, profile_rc);
    write_marker("/data/GoldHEN/COTWMenu_loaded.txt",
                 hook_rc == 7
                    ? (population_rc == 1 && profile_rc == 1
                        ? "COTWMenu loaded; overlay, experimental reserve, and verified profile hooks installed.\n"
                        : (population_rc == 1
                            ? "COTWMenu loaded; experimental reserve hook installed; profile boosts offline.\n"
                            : (profile_rc == 1
                                ? "COTWMenu loaded; verified profile hook installed; reserve options offline.\n"
                                : "COTWMenu loaded; overlay active; reserve and profile options offline.\n")))
                    : "COTWMenu loaded; required overlay hooks incomplete; no in-game menu is active.\n");
    return 0;
}

int32_t attr_public plugin_unload(int32_t argc, const char *argv[])
{
    (void)argc;
    (void)argv;
    cotw_profile_hook_remove();
    cotw_population_hook_remove();
    cotw_gnm_hook_remove();
    cotw_overlay_gpu_shutdown();
    cotw_pad_worker_stop();
    final_printf("plugin_unload executed; overlay hook and controller observer stopped.\n");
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
    cotw_profile_hook_remove();
    cotw_population_hook_remove();
    cotw_gnm_hook_remove();
    cotw_overlay_gpu_shutdown();
    cotw_pad_worker_stop();
    return 0;
}
