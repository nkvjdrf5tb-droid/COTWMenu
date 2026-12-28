#include "profile_hook.h"

#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <unistd.h>
#include <orbis/libkernel.h>
#include <Common.h>

#include "pad_worker.h"
#include "profile_data.h"

#define COTW_TARGET_TITLE_ID "CUSA08661"
#define COTW_TARGET_VERSION "02.11"
#define COTW_PROFILE_COPY_RVA       0x0011900A0u
#define COTW_PROFILE_CALLSITE_RVA   0x00109DA7Fu
#define COTW_PROFILE_DISPATCH_RVA   0x001099459u
#define COTW_PATCH_BYTES 14u
#define COTW_TRAMPOLINE_BYTES 0x4000u
#define COTW_PROT_READ  0x01
#define COTW_PROT_WRITE 0x02
#define COTW_PROT_EXEC  0x04
#define COTW_MAP_PRIVATE 0x0002
#define COTW_MAP_ANON    0x1000

typedef void (*profile_copy_fn)(void *, const void *);

static const uint8_t g_expected_prologue[COTW_PATCH_BYTES] = {
    0x55, 0x48, 0x89, 0xE5, 0x41, 0x57, 0x41,
    0x56, 0x41, 0x55, 0x41, 0x54, 0x53, 0x50
};

static const uint8_t g_expected_type_dispatch[13] = {
    0x41, 0x81, 0xFE, 0x1F, 0x0B, 0x21, 0x94,
    0x0F, 0x84, 0x19, 0x46, 0x00, 0x00
};

static const uint8_t g_expected_callsite[20] = {
    0x49, 0x8B, 0x7F, 0x08, 0x4C, 0x89, 0xEE,
    0xE8, 0x15, 0x26, 0x0F, 0x00, 0x41, 0xB5,
    0x01, 0xE9, 0xA5, 0xA6, 0x00, 0x00
};

static uint8_t g_original_bytes[COTW_PATCH_BYTES];
static void *g_trampoline;
static profile_copy_fn g_original_copy;
static uintptr_t g_target_address;
static volatile uintptr_t g_profile_data;
static volatile uintptr_t g_weapons_unlocked_profile;
static volatile uint32_t g_active_calls;
static int g_hook_installed;

static int range_has_protection(const void *address, size_t bytes,
                                int required_protection)
{
    uintptr_t current = (uintptr_t)address;
    uintptr_t end;
    if (!address || !bytes || current > UINTPTR_MAX - bytes)
        return 0;
    end = current + bytes;

    for (unsigned i = 0; current < end && i < 64u; ++i) {
        void *region_start = 0;
        void *region_end = 0;
        int32_t protection = 0;
        if (sceKernelQueryMemoryProtection((void *)current, &region_start,
                                           &region_end, &protection) != 0)
            return 0;
        if ((uintptr_t)region_start > current ||
            (uintptr_t)region_end <= current ||
            (protection & required_protection) != required_protection)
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

static int write_code(uintptr_t address, const void *bytes, size_t size)
{
    void *region_start = 0;
    void *region_end = 0;
    int32_t old_protection = 0;
    long page_size = sysconf(_SC_PAGESIZE);
    uintptr_t page, last_page;
    size_t protect_size;

    if (!address || !bytes || !size || page_size <= 0 ||
        !range_has_protection((void *)address, size,
                              COTW_PROT_READ | COTW_PROT_EXEC) ||
        sceKernelQueryMemoryProtection((void *)address, &region_start,
                                       &region_end, &old_protection) != 0)
        return -1;

    page = address & ~((uintptr_t)page_size - 1u);
    last_page = (address + size - 1u) & ~((uintptr_t)page_size - 1u);
    protect_size = (size_t)(last_page - page) + (size_t)page_size;
    if (sceKernelMprotect((void *)page, protect_size,
                          old_protection | COTW_PROT_WRITE) != 0)
        return -2;

    memcpy((void *)address, bytes, size);
    __builtin___clear_cache((char *)address, (char *)(address + size));
    (void)sceKernelMprotect((void *)page, protect_size, old_protection);
    return 0;
}

static void apply_profile_boosts(void *profile)
{
    cotw_menu_state state;
    if (!profile ||
        !range_has_protection(profile, COTW_PROFILE_MIN_BYTES,
                              COTW_PROT_READ | COTW_PROT_WRITE) ||
        cotw_pad_worker_snapshot(&state) != 0)
        return;

    if (cotw_menu_get_toggle(&state, COTW_PAGE_PLAYER, 0))
        (void)cotw_profile_raise_to_minimum(
            profile, COTW_PROFILE_MONEY_OFFSET, COTW_PROFILE_MONEY_TARGET);
    if (cotw_menu_get_toggle(&state, COTW_PAGE_PLAYER, 1))
        (void)cotw_profile_raise_to_minimum(
            profile, COTW_PROFILE_EXPERIENCE_OFFSET,
            COTW_PROFILE_EXPERIENCE_TARGET);
    if (cotw_menu_get_toggle(&state, COTW_PAGE_PLAYER, 2))
        (void)cotw_profile_raise_to_minimum(
            profile, COTW_PROFILE_SKILL_POINTS_OFFSET,
            COTW_PROFILE_SKILL_POINTS_TARGET);

    if (cotw_menu_get_toggle(&state, COTW_PAGE_WEAPONS, 0) &&
        __atomic_load_n(&g_weapons_unlocked_profile, __ATOMIC_ACQUIRE) !=
            (uintptr_t)profile) {
        if (cotw_profile_unlock_all_weapons(profile, COTW_PROFILE_MIN_BYTES) >= 0)
            __atomic_store_n(&g_weapons_unlocked_profile, (uintptr_t)profile,
                             __ATOMIC_RELEASE);
    }
}

static void profile_copy_hook(void *out, const void *in)
{
    profile_copy_fn original = g_original_copy;
    __atomic_add_fetch(&g_active_calls, 1u, __ATOMIC_ACQ_REL);
    if (original)
        original(out, in);
    if (out && range_has_protection(out, COTW_PROFILE_MIN_BYTES,
                                    COTW_PROT_READ | COTW_PROT_WRITE)) {
        uintptr_t previous = __atomic_exchange_n(
            &g_profile_data, (uintptr_t)out, __ATOMIC_ACQ_REL);
        if (previous != (uintptr_t)out)
            __atomic_store_n(&g_weapons_unlocked_profile, (uintptr_t)0,
                             __ATOMIC_RELEASE);
        apply_profile_boosts(out);
    }
    __atomic_sub_fetch(&g_active_calls, 1u, __ATOMIC_ACQ_REL);
}

void cotw_profile_hook_poll(void)
{
    uintptr_t profile = __atomic_load_n(&g_profile_data, __ATOMIC_ACQUIRE);
    if (profile)
        apply_profile_boosts((void *)profile);
}

int cotw_profile_hook_install(void)
{
    struct proc_info info;
    uintptr_t target, callsite, dispatch;
    uint8_t trampoline_code[COTW_PATCH_BYTES + 14u];
    uint8_t jump[COTW_PATCH_BYTES];
    void *trampoline = 0;
    int32_t mmap_result;

    if (g_hook_installed)
        return 1;
    __atomic_store_n(&g_profile_data, (uintptr_t)0, __ATOMIC_RELEASE);
    __atomic_store_n(&g_weapons_unlocked_profile, (uintptr_t)0, __ATOMIC_RELEASE);

    memset(&info, 0, sizeof(info));
    if (sys_sdk_proc_info(&info) != 0 ||
        strcmp(info.titleid, COTW_TARGET_TITLE_ID) != 0 ||
        strcmp(info.version, COTW_TARGET_VERSION) != 0 ||
        !info.base_address)
        return -1;

    if (info.base_address > UINTPTR_MAX - COTW_PROFILE_COPY_RVA ||
        info.base_address > UINTPTR_MAX - COTW_PROFILE_CALLSITE_RVA ||
        info.base_address > UINTPTR_MAX - COTW_PROFILE_DISPATCH_RVA)
        return -2;
    target = (uintptr_t)info.base_address + COTW_PROFILE_COPY_RVA;
    callsite = (uintptr_t)info.base_address + COTW_PROFILE_CALLSITE_RVA;
    dispatch = (uintptr_t)info.base_address + COTW_PROFILE_DISPATCH_RVA;

    if (!range_has_protection((void *)target, sizeof(g_expected_prologue),
                              COTW_PROT_READ | COTW_PROT_EXEC) ||
        !range_has_protection((void *)callsite, sizeof(g_expected_callsite),
                              COTW_PROT_READ | COTW_PROT_EXEC) ||
        !range_has_protection((void *)dispatch, sizeof(g_expected_type_dispatch),
                              COTW_PROT_READ | COTW_PROT_EXEC) ||
        memcmp((const void *)target, g_expected_prologue,
               sizeof(g_expected_prologue)) != 0 ||
        memcmp((const void *)callsite, g_expected_callsite,
               sizeof(g_expected_callsite)) != 0 ||
        memcmp((const void *)dispatch, g_expected_type_dispatch,
               sizeof(g_expected_type_dispatch)) != 0)
        return -3;

    mmap_result = sceKernelMmap(0, COTW_TRAMPOLINE_BYTES,
                                COTW_PROT_READ | COTW_PROT_WRITE,
                                COTW_MAP_PRIVATE | COTW_MAP_ANON,
                                -1, 0, &trampoline);
    if (mmap_result != 0 || !trampoline)
        return -4;

    memcpy(trampoline_code, (const void *)target, COTW_PATCH_BYTES);
    write_absolute_jump(trampoline_code + COTW_PATCH_BYTES,
                        target + COTW_PATCH_BYTES);
    memcpy(trampoline, trampoline_code, sizeof(trampoline_code));
    __builtin___clear_cache((char *)trampoline,
                            (char *)trampoline + sizeof(trampoline_code));
    if (sceKernelMprotect(trampoline, COTW_TRAMPOLINE_BYTES,
                          COTW_PROT_READ | COTW_PROT_EXEC) != 0) {
        (void)sceKernelMunmap(trampoline, COTW_TRAMPOLINE_BYTES);
        return -5;
    }

    memcpy(g_original_bytes, (const void *)target, COTW_PATCH_BYTES);
    g_target_address = target;
    g_trampoline = trampoline;
    g_original_copy = (profile_copy_fn)trampoline;
    __atomic_store_n(&g_active_calls, 0u, __ATOMIC_RELEASE);
    write_absolute_jump(jump, (uintptr_t)profile_copy_hook);
    if (write_code(target, jump, sizeof(jump)) != 0) {
        g_target_address = 0;
        g_trampoline = 0;
        g_original_copy = 0;
        memset(g_original_bytes, 0, sizeof(g_original_bytes));
        (void)sceKernelMunmap(trampoline, COTW_TRAMPOLINE_BYTES);
        return -6;
    }

    g_hook_installed = 1;
    return 1;
}

void cotw_profile_hook_remove(void)
{
    if (!g_hook_installed)
        return;

    __atomic_store_n(&g_profile_data, (uintptr_t)0, __ATOMIC_RELEASE);
    __atomic_store_n(&g_weapons_unlocked_profile, (uintptr_t)0, __ATOMIC_RELEASE);
    if (range_has_protection((void *)g_target_address, COTW_PATCH_BYTES,
                             COTW_PROT_READ | COTW_PROT_EXEC)) {
        uint8_t installed_jump[COTW_PATCH_BYTES];
        write_absolute_jump(installed_jump, (uintptr_t)profile_copy_hook);
        if (memcmp((const void *)g_target_address, installed_jump,
                   sizeof(installed_jump)) == 0)
            (void)write_code(g_target_address, g_original_bytes,
                             COTW_PATCH_BYTES);
    }

    sceKernelUsleep(100000);
    while (__atomic_load_n(&g_active_calls, __ATOMIC_ACQUIRE) != 0u)
        sceKernelUsleep(1000);

    if (g_trampoline)
        (void)sceKernelMunmap(g_trampoline, COTW_TRAMPOLINE_BYTES);

    g_trampoline = 0;
    g_original_copy = 0;
    g_target_address = 0;
    g_hook_installed = 0;
    memset(g_original_bytes, 0, sizeof(g_original_bytes));
}
