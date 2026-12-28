#include "Common.h"
#include <fcntl.h>

/*
 * COTWMenu bootstrap.
 * Writes a marker to the GoldHEN data directory when module_start runs.
 * This is a load test only; no menu, game hooks, or memory writes are active.
 */

int module_start(size_t args, const void *argp)
{
    (void)args;
    (void)argp;

    const char marker[] =
        "COTWMenu loaded successfully.\n"
        "Target: CUSA08661 / game build 01.06\n"
        "This is a bootstrap test; no in-game menu is active yet.\n";

    int fd = open("/data/GoldHEN/COTWMenu_loaded.txt",
                  O_WRONLY | O_CREAT | O_TRUNC, 0777);
    if (fd >= 0) {
        (void)write(fd, marker, sizeof(marker) - 1);
        close(fd);
        klog("[COTWMenu] Load marker written.\n");
    } else {
        klog("[COTWMenu] Could not write load marker.\n");
    }

    return 0;
}

int module_stop(size_t args, const void *argp)
{
    (void)args;
    (void)argp;
    klog("[COTWMenu] module_stop: plugin unloading.\n");
    return 0;
}
