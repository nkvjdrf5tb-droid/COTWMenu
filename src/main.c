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

static void write_marker(const char *path, const char *message)
{
    int32_t fd = sceKernelOpen(path, 0x200 | 0x001 | 0x400, 0777);
    if (fd >= 0) {
        (void)sceKernelWrite(fd, message, strlen(message));
        sceKernelClose(fd);
        final_printf("wrote marker: %s\\n", path);
    } else {
        final_printf("marker open failed: %s (0x%08x)\\n", path, fd);
    }
}

int32_t attr_public plugin_load(int32_t argc, const char *argv[])
{
    (void)argc;
    (void)argv;
    final_printf("[COTWMenu] plugin_load executed.\n");
    write_marker("/data/GoldHEN/COTWMenu_loaded.txt",
                 "COTWMenu plugin_load executed.\\n");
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
    write_marker("/data/GoldHEN/COTWMenu_module_started.txt",
                 "COTWMenu module_start executed.\\n");
    return 0;
}

int32_t attr_module_hidden module_stop(int64_t argc, const void *args)
{
    (void)argc;
    (void)args;
    return 0;
}
