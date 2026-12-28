#include <stdio.h>
#include <stddef.h>
#include <stdint.h>
#include <Common.h>

#define attr_public __attribute__((visibility("default")))
#define attr_module_hidden __attribute__((weak)) __attribute__((visibility("hidden")))
#define final_printf(fmt, ...) klog("[COTWMenu] " fmt, ##__VA_ARGS__)

attr_public const char *g_pluginName = "COTWMenu";
attr_public const char *g_pluginDesc = "COTWMenu bootstrap load test";
attr_public const char *g_pluginAuth = "COTWMenu project";
attr_public uint32_t g_pluginVersion = 0x00000100;

static void write_load_marker(void)
{
    static const char marker[] =
        "COTWMenu loaded successfully.\n"
        "Target: CUSA08661 / game build 01.06\n"
        "GoldHEN plugin_load entry point executed.\n"
        "This is a bootstrap test; no in-game menu is active yet.\n";

    /* Match GoldHEN's own loader: use sceKernel file APIs on /data. */
    int32_t fd = sceKernelOpen("/data/GoldHEN/COTWMenu_loaded.txt",
                               0x200 | 0x001, 0777);
    if (fd >= 0) {
        (void)sceKernelWrite(fd, marker, sizeof(marker) - 1);
        sceKernelClose(fd);
        final_printf("[COTWMenu] marker written.\n");
    } else {
        final_printf("[COTWMenu] sceKernelOpen marker failed: 0x%08x\n", fd);
    }
}

int32_t attr_public plugin_load(int32_t argc, const char *argv[])
{
    (void)argc;
    (void)argv;
    final_printf("[COTWMenu] plugin_load executed.\n");
    write_load_marker();
    return 0;
}

int32_t attr_public plugin_unload(int32_t argc, const char *argv[])
{
    (void)argc;
    (void)argv;
    final_printf("[COTWMenu] plugin_unload executed.\n");
    return 0;
}

int32_t attr_module_hidden module_start(int64_t argc, const void *args)
{
    (void)argc;
    (void)args;
    return 0;
}

int32_t attr_module_hidden module_stop(int64_t argc, const void *args)
{
    (void)argc;
    (void)args;
    return 0;
}
