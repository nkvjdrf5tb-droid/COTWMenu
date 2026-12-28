#include "Common.h"
#include <fcntl.h>
#include <stdint.h>

/*
 * COTWMenu bootstrap/load test.
 * GoldHEN's plugin loader requires exported plugin_load/plugin_unload
 * symbols plus plugin metadata. This remains a load test only:
 * no menu, game hooks, or animal-data changes are active.
 */

__attribute__((visibility("default")))
const char *g_pluginName = "COTWMenu";

__attribute__((visibility("default")))
const char *g_pluginDesc = "COTWMenu bootstrap load test";

__attribute__((visibility("default")))
const char *g_pluginAuth = "COTWMenu project";

__attribute__((visibility("default")))
uint32_t g_pluginVersion = 0x00000100;

static void write_load_marker(void)
{
    const char marker[] =
        "COTWMenu loaded successfully.\n"
        "Target: CUSA08661 / game build 01.06\n"
        "GoldHEN plugin_load entry point executed.\n"
        "This is a bootstrap test; no in-game menu is active yet.\n";

    int fd = open("/data/GoldHEN/COTWMenu_loaded.txt",
                  O_WRONLY | O_CREAT | O_TRUNC, 0777);
    if (fd >= 0) {
        (void)write(fd, marker, sizeof(marker) - 1);
        close(fd);
        klog("[COTWMenu] plugin_load marker written.\n");
    } else {
        klog("[COTWMenu] plugin_load could not write marker.\n");
    }
}

/* GoldHEN explicitly looks up and calls this exported symbol. */
__attribute__((visibility("default")))
int32_t plugin_load(int32_t argc, const char *argv[])
{
    (void)argc;
    (void)argv;
    write_load_marker();
    klog("[COTWMenu] plugin_load executed.\n");
    return 0;
}

/* GoldHEN requires this exported symbol alongside plugin_load. */
__attribute__((visibility("default")))
int32_t plugin_unload(int32_t argc, const char *argv[])
{
    (void)argc;
    (void)argv;
    klog("[COTWMenu] plugin_unload executed.\n");
    return 0;
}

int module_start(size_t args, const void *argp)
{
    (void)args;
    (void)argp;
    return 0;
}

int module_stop(size_t args, const void *argp)
{
    (void)args;
    (void)argp;
    return 0;
}
