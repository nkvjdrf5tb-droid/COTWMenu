#include "population_hook.h"

#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <unistd.h>
#include <orbis/libkernel.h>
#include <Common.h>

#include "GoldHEN.h"
#include "menu_model.h"
#include "pad_worker.h"
#include "population_data.h"

#define COTW_POPULATION_RVA 0x00118F790u
#define COTW_POPULATION_CALLSITE_RVA 0x001099C14u
#define COTW_POPULATION_PROLOGUE_SIZE 14u
#define COTW_PROT_READ 0x01
#define COTW_PROT_WRITE 0x02
#define COTW_PROT_EXEC 0x04
#define COTW_TARGET_TITLE_ID "CUSA08661"
#define COTW_TARGET_VERSION "02.11"

typedef void (*population_deserialize_fn)(void *out, const void *in);

static const uint8_t g_expected_prologue[COTW_POPULATION_PROLOGUE_SIZE] = {
    0x55, 0x48, 0x89, 0xE5, 0x41, 0x57, 0x41,
    0x56, 0x41, 0x55, 0x41, 0x54, 0x53, 0x50
};
static const uint8_t g_expected_callsite[25] = {
    0x41, 0x81, 0xFE, 0x71, 0x51, 0x0C, 0x48, 0x0F, 0x85,
    0x59, 0x78, 0x00, 0x00, 0x49, 0x8B, 0x7F, 0x08, 0x4C,
    0x89, 0xEE, 0xE8, 0x63, 0x5B, 0x0F, 0x00
};

static uint8_t g_original_bytes[COTW_POPULATION_PROLOGUE_SIZE];
static uintptr_t g_target_address;
static void *g_trampoline;
static size_t g_trampoline_size;
static population_deserialize_fn g_original_population;
static int g_hook_installed;
static volatile uint32_t g_active_calls;
static volatile int g_population_unloading;
static int32_t g_target_old_protection;

static int readable_range(const void *address, size_t bytes)
{
    uintptr_t current = (uintptr_t)address;
    uintptr_t end;
    if (!address || !bytes || current > UINTPTR_MAX - bytes) return 0;
    end = current + bytes;
    for (unsigned i = 0; current < end && i < 64u; ++i) {
        void *region_start = 0, *region_end = 0;
        int32_t protection = 0;
        if (sceKernelQueryMemoryProtection((void *)current, &region_start,
                                           &region_end, &protection) != 0)
            return 0;
        if ((uintptr_t)region_start > current ||
            (uintptr_t)region_end <= current ||
            !(protection & COTW_PROT_READ))
            return 0;
        current = (uintptr_t)region_end;
    }
    return current >= end;
}

static void write_absolute_jump(uint8_t *destination, uintptr_t target)
{
    static const uint8_t opcode[6] = {0xFF, 0x25, 0, 0, 0, 0};
    memcpy(destination, opcode, sizeof(opcode));
    memcpy(destination + sizeof(opcode), &target, sizeof(target));
}

static int write_code(uintptr_t address, const void *bytes, size_t length,
                      int32_t desired_protection)
{
    void *region_start = 0, *region_end = 0;
    int32_t old_protection = 0;
    long page_size = sysconf(_SC_PAGESIZE);
    uintptr_t page;
    int32_t writable;

    if (!address || !bytes || !length || page_size <= 0 ||
        sceKernelQueryMemoryProtection((void *)address, &region_start,
                                       &region_end, &old_protection) != 0)
        return -1;
    if ((uintptr_t)region_start > address ||
        (uintptr_t)region_end < address + length ||
        !(old_protection & COTW_PROT_READ) ||
        !(old_protection & COTW_PROT_EXEC))
        return -2;

    page = address & ~((uintptr_t)page_size - 1u);
    writable = old_protection | COTW_PROT_WRITE;
    if (sceKernelMprotect((void *)page, (size_t)page_size, writable) != 0)
        return -3;
    memcpy((void *)address, bytes, length);
    __builtin___clear_cache((char *)address, (char *)(address + length));
    if (sceKernelMprotect((void *)page, (size_t)page_size,
                          desired_protection) != 0)
        klog("[COTWMenu] population hook page protection restore failed\\n");
    return 0;
}

static int rare_fur_enabled(void)
{
    cotw_menu_state state;
    if (cotw_pad_worker_snapshot(&state) != 0) return 0;
    return cotw_menu_get_toggle(&state, COTW_PAGE_ANIMALS, 0);
}

static void population_deserialize_hook(void *out, const void *in)
{
    population_deserialize_fn original = g_original_population;
    __atomic_add_fetch(&g_active_calls, 1u, __ATOMIC_ACQ_REL);
    if (original) original(out, in);

    if (original && out && !__atomic_load_n(&g_population_unloading, __ATOMIC_ACQUIRE) &&
        rare_fur_enabled()) {
        size_t changed = cotw_population_apply_rare_fur(
            (cotw_population_reserve_runtime *)out);
        if (changed)
            klog("[COTWMenu] rare-fur mode changed %zu population seeds\n",
                 changed);
    }
    __atomic_sub_fetch(&g_active_calls, 1u, __ATOMIC_ACQ_REL);
}

int cotw_population_hook_install(void)
{
    struct proc_info info;
    uintptr_t target, callsite;
    void *trampoline = 0;
    long page_size = sysconf(_SC_PAGESIZE);
    int32_t rc;

    if (g_hook_installed) return 0;
    if (page_size <= 0) return -1;
    memset(&info, 0, sizeof(info));
    if (sys_sdk_proc_info(&info) != 0 ||
        strcmp(info.titleid, COTW_TARGET_TITLE_ID) != 0 ||
        strcmp(info.version, COTW_TARGET_VERSION) != 0 ||
        !info.base_address)
        return -2;

    target = (uintptr_t)info.base_address + COTW_POPULATION_RVA;
    callsite = (uintptr_t)info.base_address + COTW_POPULATION_CALLSITE_RVA;
    void *region_start = 0, *region_end = 0;
    if (sceKernelQueryMemoryProtection((void *)target, &region_start,
                                       &region_end, &g_target_old_protection) != 0 ||
        !(g_target_old_protection & COTW_PROT_EXEC) ||
        !readable_range((void *)target, sizeof(g_expected_prologue)) ||
        !readable_range((void *)callsite, sizeof(g_expected_callsite)) ||
        memcmp((void *)target, g_expected_prologue,
               sizeof(g_expected_prologue)) != 0 ||
        memcmp((void *)callsite, g_expected_callsite,
               sizeof(g_expected_callsite)) != 0)
        return -3;

    rc = sceKernelMmap(0, (size_t)page_size, VM_PROT_ALL,
                       0x1000 | 0x2, -1, 0, &trampoline);
    if (rc < 0 || !trampoline) return -4;

    memcpy(g_original_bytes, (void *)target, sizeof(g_original_bytes));
    memcpy(trampoline, g_original_bytes, sizeof(g_original_bytes));
    write_absolute_jump((uint8_t *)trampoline + COTW_POPULATION_PROLOGUE_SIZE,
                        target + COTW_POPULATION_PROLOGUE_SIZE);
    __builtin___clear_cache((char *)trampoline,
                            (char *)trampoline + COTW_POPULATION_PROLOGUE_SIZE + 14u);

    /* Publish the original trampoline before the entry point can reach the hook. */
    g_trampoline = trampoline;
    g_trampoline_size = (size_t)page_size;
    g_original_population = (population_deserialize_fn)trampoline;

    uint8_t patch[COTW_POPULATION_PROLOGUE_SIZE];
    write_absolute_jump(patch, (uintptr_t)population_deserialize_hook);
    rc = write_code(target, patch, sizeof(patch), g_target_old_protection);
    if (rc != 0) {
        g_original_population = 0;
        g_trampoline = 0;
        g_trampoline_size = 0;
        (void)sceKernelMunmap(trampoline, (size_t)page_size);
        return -5;
    }

    g_target_address = target;
    g_population_unloading = 0;
    g_hook_installed = 1;
    (void)sceKernelMprotect(trampoline, (size_t)page_size,
                            COTW_PROT_READ | COTW_PROT_EXEC);
    klog("[COTWMenu] v02.11 population deserializer hook installed at %p\n",
         (void *)target);
    return 0;
}

void cotw_population_hook_remove(void)
{
    if (!g_hook_installed) return;

    __atomic_store_n(&g_population_unloading, 1, __ATOMIC_RELEASE);
    if (write_code(g_target_address, g_original_bytes,
                   sizeof(g_original_bytes), g_target_old_protection) != 0) {
        klog("[COTWMenu] population hook restore failed; retaining trampoline\\n");
        return;
    }
    g_hook_installed = 0;

    /* Let any thread that already fetched the entry jump reach the hook. */
    sceKernelUsleep(10000);
    while (__atomic_load_n(&g_active_calls, __ATOMIC_ACQUIRE) != 0u)
        sceKernelUsleep(1000);

    if (g_trampoline && g_trampoline_size) {
        (void)sceKernelMunmap(g_trampoline, g_trampoline_size);
        g_trampoline = 0;
        g_trampoline_size = 0;
        g_original_population = 0;
    }
    g_target_address = 0;
    g_target_old_protection = 0;
}
