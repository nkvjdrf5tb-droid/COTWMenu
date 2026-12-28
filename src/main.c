#include "Common.h"

/*
 * COTWMenu bootstrap.
 *
 * This first build validates the GoldHEN PRX entry point and logging path.
 * It deliberately does not install game hooks or write game memory.
 * The in-game renderer/input layer will be added only after a verified
 * PS4-side rendering and controller path is established.
 */

int module_start(size_t args, const void *argp)
{
    (void)args;
    (void)argp;

    klog("[COTWMenu] module_start: GoldHEN plugin loaded.\n");
    klog("[COTWMenu] target title: CUSA08661 / game build 01.06\n");
    klog("[COTWMenu] UI and game hooks are not active in this bootstrap.\n");

    return 0;
}

int module_stop(size_t args, const void *argp)
{
    (void)args;
    (void)argp;

    klog("[COTWMenu] module_stop: plugin unloading.\n");
    return 0;
}
