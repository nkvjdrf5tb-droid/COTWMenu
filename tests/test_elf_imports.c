#include <assert.h>
#include <stdint.h>
#include <string.h>
#include <elf.h>
#include "elf_imports.h"

typedef struct {
    uintptr_t base;
    size_t size;
} memory_range;

static int readable(const void *address, size_t bytes, void *userdata)
{
    memory_range *range = (memory_range *)userdata;
    uintptr_t p = (uintptr_t)address;
    return p >= range->base && p <= range->base + range->size &&
           bytes <= range->base + range->size - p;
}

int main(void)
{
    uint8_t image[4096];
    Elf64_Ehdr *eh = (Elf64_Ehdr *)image;
    Elf64_Phdr *ph = (Elf64_Phdr *)(image + 64);
    Elf64_Dyn *dyn = (Elf64_Dyn *)(image + 256);
    Elf64_Sym *sym = (Elf64_Sym *)(image + 512);
    char *str = (char *)(image + 1024);
    Elf64_Rela *rela = (Elf64_Rela *)(image + 1280);
    uintptr_t *got = (uintptr_t *)(image + 1536);
    uintptr_t *slots[4] = {0};
    memory_range range = {(uintptr_t)image, sizeof(image)};
    size_t found;

    memset(image, 0, sizeof(image));
    memcpy(eh->e_ident, ELFMAG, SELFMAG);
    eh->e_ident[EI_CLASS] = ELFCLASS64;
    eh->e_ident[EI_DATA] = ELFDATA2LSB;
    eh->e_type = ET_DYN;
    eh->e_machine = EM_X86_64;
    eh->e_phoff = 64;
    eh->e_phentsize = sizeof(Elf64_Phdr);
    eh->e_phnum = 1;

    ph->p_type = PT_DYNAMIC;
    ph->p_vaddr = 256;
    ph->p_memsz = 8 * sizeof(Elf64_Dyn);

    dyn[0].d_tag = DT_SYMTAB; dyn[0].d_un.d_ptr = 512;
    dyn[1].d_tag = DT_STRTAB; dyn[1].d_un.d_ptr = 1024;
    dyn[2].d_tag = DT_STRSZ; dyn[2].d_un.d_val = 64;
    dyn[3].d_tag = DT_SYMENT; dyn[3].d_un.d_val = sizeof(Elf64_Sym);
    dyn[4].d_tag = DT_RELA; dyn[4].d_un.d_ptr = 1280;
    dyn[5].d_tag = DT_RELASZ; dyn[5].d_un.d_val = sizeof(Elf64_Rela);
    dyn[6].d_tag = DT_RELAENT; dyn[6].d_un.d_val = sizeof(Elf64_Rela);
    dyn[7].d_tag = DT_NULL;

    strcpy(str + 1, "sceGnmSubmitAndFlipCommandBuffers");
    sym[1].st_name = 1;
    rela->r_offset = 1536;
    rela->r_info = ELF64_R_INFO(1, R_X86_64_JUMP_SLOT);
    *got = (uintptr_t)0x1122334455667788ull;

    found = cotw_elf_find_import_slots(image, sizeof(image),
        "sceGnmSubmitAndFlipCommandBuffers", slots, 4, readable, &range);
    assert(found == 1);
    assert(slots[0] == got);
    assert(*slots[0] == (uintptr_t)0x1122334455667788ull);

    memset(slots, 0, sizeof(slots));
    found = cotw_elf_find_import_slots(image, sizeof(image),
        "sceVideoOutSubmitFlip", slots, 4, readable, &range);
    assert(found == 0);

    eh->e_ident[EI_CLASS] = ELFCLASS32;
    found = cotw_elf_find_import_slots(image, sizeof(image),
        "sceGnmSubmitAndFlipCommandBuffers", slots, 4, readable, &range);
    assert(found == 0);
    /* ET_EXEC relocation pointers are absolute virtual addresses. */
    {
        eh->e_ident[EI_CLASS] = ELFCLASS64;
        eh->e_type = ET_EXEC;
        ph->p_vaddr = (uintptr_t)dyn;
        dyn[0].d_un.d_ptr = (uintptr_t)sym;
        dyn[1].d_un.d_ptr = (uintptr_t)str;
        dyn[4].d_un.d_ptr = (uintptr_t)rela;
        rela->r_offset = (uintptr_t)got;
        memset(slots, 0, sizeof(slots));
        found = cotw_elf_find_import_slots(image, sizeof(image),
            "sceGnmSubmitAndFlipCommandBuffers", slots, 4, readable, &range);
        assert(found == 1);
        assert(slots[0] == got);
    }

    return 0;
}
