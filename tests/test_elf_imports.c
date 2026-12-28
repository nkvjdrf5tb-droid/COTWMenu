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
    eh->e_type = ET_EXEC;
    eh->e_machine = EM_X86_64;
    eh->e_phoff = 64;
    eh->e_phentsize = sizeof(Elf64_Phdr);
    eh->e_phnum = 1;

    ph->p_type = PT_DYNAMIC;
    ph->p_vaddr = (uintptr_t)dyn;
    ph->p_memsz = 8 * sizeof(Elf64_Dyn);

    dyn[0].d_tag = DT_SYMTAB; dyn[0].d_un.d_ptr = (uintptr_t)sym;
    dyn[1].d_tag = DT_STRTAB; dyn[1].d_un.d_ptr = (uintptr_t)str;
    dyn[2].d_tag = DT_STRSZ; dyn[2].d_un.d_val = 64;
    dyn[3].d_tag = DT_SYMENT; dyn[3].d_un.d_val = sizeof(Elf64_Sym);
    dyn[4].d_tag = DT_RELA; dyn[4].d_un.d_ptr = (uintptr_t)rela;
    dyn[5].d_tag = DT_RELASZ; dyn[5].d_un.d_val = sizeof(Elf64_Rela);
    dyn[6].d_tag = DT_RELAENT; dyn[6].d_un.d_val = sizeof(Elf64_Rela);
    dyn[7].d_tag = DT_NULL;
    ph->p_filesz = 8 * sizeof(Elf64_Dyn);

    strcpy(str + 1, "sceGnmSubmitAndFlipCommandBuffers");
    sym[1].st_name = 1;
    rela->r_offset = (uintptr_t)got;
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

    /* Retail SCE executable: NIDs are encoded as NID#module#library and
     * DT_SCE_* table offsets are relative to PT_SCE_DYNLIBDATA. */
    {
        uint8_t sce_image[0x6000];
        Elf64_Ehdr *se = (Elf64_Ehdr *)sce_image;
        Elf64_Phdr *sp = (Elf64_Phdr *)(sce_image + 64);
        Elf64_Dyn *sd = (Elf64_Dyn *)(sce_image + 256);
        char *ss = (char *)(sce_image + 0x1000 + 0x100);
        Elf64_Sym *sy = (Elf64_Sym *)(sce_image + 0x1000 + 0x200);
        Elf64_Rela *sr = (Elf64_Rela *)(sce_image + 0x1000 + 0x300);
        uintptr_t *sgot = (uintptr_t *)(sce_image + 0x5000);
        uintptr_t *s_slots[2] = {0};
        memory_range srng = {(uintptr_t)sce_image, sizeof(sce_image)};

        memset(sce_image, 0, sizeof(sce_image));
        memcpy(se->e_ident, ELFMAG, SELFMAG);
        se->e_ident[EI_CLASS] = ELFCLASS64;
        se->e_ident[EI_DATA] = ELFDATA2LSB;
        se->e_type = 0xFE10; /* ET_SCE_EXEC_ASLR */
        se->e_machine = EM_X86_64;
        se->e_phoff = 64;
        se->e_phentsize = sizeof(Elf64_Phdr);
        se->e_phnum = 2;

        sp[0].p_type = PT_DYNAMIC;
        sp[0].p_offset = 256;
        sp[0].p_filesz = 11 * sizeof(Elf64_Dyn);
        sp[1].p_type = 0x61000000; /* PT_SCE_DYNLIBDATA */
        sp[1].p_offset = 0x1000;
        sp[1].p_filesz = 0x1000;

        sd[0].d_tag = 0x61000035; sd[0].d_un.d_val = 0x100;
        sd[1].d_tag = 0x61000037; sd[1].d_un.d_val = 64;
        sd[2].d_tag = 0x61000039; sd[2].d_un.d_val = 0x200;
        sd[3].d_tag = 0x6100003b; sd[3].d_un.d_val = sizeof(Elf64_Sym);
        sd[4].d_tag = 0x6100003f; sd[4].d_un.d_val = 2 * sizeof(Elf64_Sym);
        sd[5].d_tag = 0x61000029; sd[5].d_un.d_val = 0x300;
        sd[6].d_tag = 0x6100002d; sd[6].d_un.d_val = sizeof(Elf64_Rela);
        sd[7].d_tag = 0x6100002b; sd[7].d_un.d_val = DT_RELA;
        sd[8].d_tag = 0x61000033; sd[8].d_un.d_val = sizeof(Elf64_Rela);
        sd[9].d_tag = DT_NULL;

        strcpy(ss + 1, "xbxNatawohc#I#J");
        sy[1].st_name = 1;
        sr->r_offset = 0x5000;
        sr->r_info = ELF64_R_INFO(1, R_X86_64_JUMP_SLOT);
        *sgot = (uintptr_t)0x8877665544332211ull;

        found = cotw_elf_find_import_slots(sce_image, sizeof(sce_image),
            "xbxNatawohc", s_slots, 2, readable, &srng);
        assert(found == 1);
        assert(s_slots[0] == sgot);
        assert(*s_slots[0] == (uintptr_t)0x8877665544332211ull);
    }

    return 0;
}
