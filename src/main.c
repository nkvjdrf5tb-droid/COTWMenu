#include <stdio.h>
#include <stddef.h>
#include <stdint.h>
#include <Common.h>
#include "menu_model.h"
#include "pad_input.h"

#define attr_public __attribute__((visibility("default")))
#define attr_module_hidden __attribute__((weak)) __attribute__((visibility("hidden")))
#define final_printf(fmt, ...) klog("[COTWMenu] " fmt, ##__VA_ARGS__)

attr_public const char *g_pluginName = "COTWMenu";
attr_public const char *g_pluginDesc = "COTWMenu full-screen menu foundation";
attr_public const char *g_pluginAuth = "COTWMenu project";
attr_public uint32_t g_pluginVersion = 0x00000200;

/* Shared model state for the future controller and renderer layers. */
static cotw_menu_state g_menu;
static uint32_t g_previous_buttons;

/* Called by the game-frame/input hook after sampling the DS4 state. */
attr_public void cotw_menu_on_pad_sample(const OrbisPadData *pad)
{
    cotw_input input = cotw_pad_translate(pad, &g_previous_buttons, g_menu.visible);
    if (input != COTW_INPUT_NONE) (void)cotw_menu_input(&g_menu, input);
}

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
    (void)argc;
    (void)argv;
    cotw_menu_init(&g_menu);
    g_previous_buttons = 0;
    final_printf("menu model initialized: %u pages; open chord R1 + Square\n",
                 (unsigned)COTW_MENU_PAGE_COUNT);
    write_marker("/data/GoldHEN/COTWMenu_loaded.txt",
                 "COTWMenu plugin loaded; menu model initialized.\n");
    return 0;
}

int32_t attr_public plugin_unload(int32_t argc, const char *argv[])
{
    (void)argc;
    (void)argv;
    g_menu.visible = 0;
    final_printf("plugin_unload executed.\n");
    return 0;
}

int32_t attr_module_hidden module_start(int64_t argc, const void *args)
{
    (void)argc;
    (void)args;
    cotw_menu_init(&g_menu);
    write_marker("/data/GoldHEN/COTWMenu_module_started.txt",
                 "COTWMenu module_start executed.\n");
    return 0;
}

int32_t attr_module_hidden module_stop(int64_t argc, const void *args)
{
    (void)argc;
    (void)args;
    g_menu.visible = 0;
    return 0;
}
