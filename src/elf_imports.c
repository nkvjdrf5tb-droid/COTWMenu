#include "elf_imports.h"

#include <elf.h>
#include <string.h>
#include <limits.h>

typedef struct elf_scan {
    uintptr_t base;
    size_t size;
    const char *name;
    uintptr_t **slots;
    size_t max_slots;
    size_t found;
    cotw_elf_readable_fn readable;
    void *userdata;
    const Elf64_Sym *symtab;
    const char *strtab;
    size_t strsz;
    int is_et_exec;
} elf_scan;

static int checked_range(const elf_scan *s, uintptr_t address, size_t bytes)
{
    if (!address || bytes == 0 || s->base > UINTPTR_MAX - s->size ||
        address < s->base || address > s->base + s->size ||
        bytes > s->base + s->size - address)
        return 0;
    return !s->readable || s->readable((const void *)address, bytes, s->userdata);
}

static uintptr_t resolve_vaddr(const elf_scan *s, uint64_t value)
{
    uintptr_t p;
    if (s->base > UINTPTR_MAX - s->size) return 0;
    if (s->is_et_exec && value >= s->base && value < s->base + s->size) {
        p = (uintptr_t)value;
    } else if (value < s->size && s->base <= UINTPTR_MAX - (uintptr_t)value) {
        p = s->base + (uintptr_t)value;
    } else if (!s->is_et_exec &&
               value >= s->base && value < s->base + s->size) {
        p = (uintptr_t)value;
    } else {
        return 0;
    }
    return p;
}

static void add_slot(elf_scan *s, uint64_t r_offset, uint64_t r_info,
                     size_t sym_count)
{
    uint32_t type = (uint32_t)ELF64_R_TYPE(r_info);
    uint32_t sym_index = (uint32_t)ELF64_R_SYM(r_info);
    const Elf64_Sym *sym;
    const char *name;
    uintptr_t slot;

    if (type != R_X86_64_JUMP_SLOT && type != R_X86_64_GLOB_DAT)
        return;
    if (sym_index >= sym_count ||
        !checked_range(s, (uintptr_t)&s->symtab[sym_index], sizeof(Elf64_Sym)))
        return;

    sym = &s->symtab[sym_index];
    if (sym->st_name >= s->strsz) return;
    name = s->strtab + sym->st_name;
    if (!memchr(name, '\0', s->strsz - sym->st_name) ||
        strcmp(name, s->name) != 0)
        return;

    slot = resolve_vaddr(s, r_offset);
    if (!slot || !checked_range(s, slot, sizeof(uintptr_t)) ||
        (slot & (sizeof(uintptr_t) - 1u)))
        return;

    for (size_t i = 0; i < s->found; ++i)
        if ((uintptr_t)s->slots[i] == slot) return;

    if (s->found < s->max_slots)
        s->slots[s->found++] = (uintptr_t *)slot;
}

static void scan_rela(elf_scan *s, uintptr_t table, size_t bytes,
                      size_t entry_size, size_t sym_count)
{
    if (!table || entry_size != sizeof(Elf64_Rela) ||
        bytes < entry_size || bytes % entry_size ||
        !checked_range(s, table, bytes))
        return;

    const Elf64_Rela *relas = (const Elf64_Rela *)table;
    size_t count = bytes / entry_size;
    for (size_t i = 0; i < count && s->found < s->max_slots; ++i)
        add_slot(s, relas[i].r_offset, relas[i].r_info, sym_count);
}

static void scan_rel(elf_scan *s, uintptr_t table, size_t bytes,
                     size_t entry_size, size_t sym_count)
{
    if (!table || entry_size != sizeof(Elf64_Rel) ||
        bytes < entry_size || bytes % entry_size ||
        !checked_range(s, table, bytes))
        return;

    const Elf64_Rel *rels = (const Elf64_Rel *)table;
    size_t count = bytes / entry_size;
    for (size_t i = 0; i < count && s->found < s->max_slots; ++i)
        add_slot(s, rels[i].r_offset, rels[i].r_info, sym_count);
}

size_t cotw_elf_find_import_slots(void *image_base, size_t image_size,
                                  const char *symbol_name,
                                  uintptr_t **slots, size_t max_slots,
                                  cotw_elf_readable_fn readable,
                                  void *userdata)
{
    elf_scan scan;
    const Elf64_Ehdr *eh;
    const Elf64_Phdr *ph;
    const Elf64_Dyn *dyn = 0;
    size_t dyn_count = 0;
    uintptr_t symtab_addr = 0, strtab_addr = 0;
    uintptr_t rela_addr = 0, jmprel_addr = 0, rel_addr = 0;
    size_t strsz = 0, syment = sizeof(Elf64_Sym);
    size_t relaent = sizeof(Elf64_Rela), relent = sizeof(Elf64_Rel);
    size_t relasz = 0, pltrelsz = 0, relsz = 0;
    int pltrel = DT_RELA;
    uintptr_t base = (uintptr_t)image_base;

    if (!image_base || !image_size || !symbol_name || !*symbol_name ||
        !slots || !max_slots || image_size > 256u * 1024u * 1024u)
        return 0;

    memset(&scan, 0, sizeof(scan));
    scan.base = base;
    scan.size = image_size;
    scan.name = symbol_name;
    scan.slots = slots;
    scan.max_slots = max_slots;
    scan.readable = readable;
    scan.userdata = userdata;

    if (!checked_range(&scan, base, sizeof(Elf64_Ehdr))) return 0;
    eh = (const Elf64_Ehdr *)base;
    if (memcmp(eh->e_ident, ELFMAG, SELFMAG) != 0 ||
        eh->e_ident[EI_CLASS] != ELFCLASS64 ||
        eh->e_ident[EI_DATA] != ELFDATA2LSB ||
        eh->e_machine != EM_X86_64 ||
        eh->e_phentsize != sizeof(Elf64_Phdr) ||
        !eh->e_phnum || eh->e_phnum > 256)
        return 0;

    if (eh->e_phoff > image_size ||
        (size_t)eh->e_phnum > (image_size - eh->e_phoff) / sizeof(Elf64_Phdr))
        return 0;
    if (!checked_range(&scan, base + eh->e_phoff,
                       (size_t)eh->e_phnum * sizeof(Elf64_Phdr)))
        return 0;
    scan.is_et_exec = (eh->e_type == ET_EXEC);
    ph = (const Elf64_Phdr *)(base + eh->e_phoff);

    for (uint16_t i = 0; i < eh->e_phnum; ++i) {
        if (ph[i].p_type == PT_DYNAMIC) {
            uintptr_t address = resolve_vaddr(&scan, ph[i].p_vaddr);
            if (!address || ph[i].p_memsz < sizeof(Elf64_Dyn) ||
                !checked_range(&scan, address, (size_t)ph[i].p_memsz))
                return 0;
            dyn = (const Elf64_Dyn *)address;
            dyn_count = (size_t)ph[i].p_memsz / sizeof(Elf64_Dyn);
            break;
        }
    }
    if (!dyn || !dyn_count) return 0;

    for (size_t i = 0; i < dyn_count; ++i) {
        uint64_t value = dyn[i].d_un.d_val;
        switch (dyn[i].d_tag) {
        case DT_SYMTAB:   symtab_addr = resolve_vaddr(&scan, dyn[i].d_un.d_ptr); break;
        case DT_STRTAB:   strtab_addr = resolve_vaddr(&scan, dyn[i].d_un.d_ptr); break;
        case DT_STRSZ:    strsz = (size_t)value; break;
        case DT_SYMENT:   syment = (size_t)value; break;
        case DT_RELA:     rela_addr = resolve_vaddr(&scan, dyn[i].d_un.d_ptr); break;
        case DT_RELASZ:   relasz = (size_t)value; break;
        case DT_RELAENT:  relaent = (size_t)value; break;
        case DT_REL:      rel_addr = resolve_vaddr(&scan, dyn[i].d_un.d_ptr); break;
        case DT_RELSZ:    relsz = (size_t)value; break;
        case DT_RELENT:   relent = (size_t)value; break;
        case DT_JMPREL:   jmprel_addr = resolve_vaddr(&scan, dyn[i].d_un.d_ptr); break;
        case DT_PLTRELSZ: pltrelsz = (size_t)value; break;
        case DT_PLTREL:   pltrel = (int)value; break;
        case DT_NULL:     i = dyn_count; break;
        default: break;
        }
    }

    if (!symtab_addr || !strtab_addr || !strsz ||
        syment != sizeof(Elf64_Sym) ||
        !checked_range(&scan, strtab_addr, strsz) ||
        !checked_range(&scan, symtab_addr, sizeof(Elf64_Sym)))
        return 0;

    scan.symtab = (const Elf64_Sym *)symtab_addr;
    scan.strtab = (const char *)strtab_addr;
    scan.strsz = strsz;

    /* Bound the symbol index conservatively by the mapped image size. */
    size_t sym_count = (scan.base + scan.size - symtab_addr) / sizeof(Elf64_Sym);
    if (!sym_count) return 0;

    if (rela_addr && relasz)
        scan_rela(&scan, rela_addr, relasz, relaent, sym_count);
    if (rel_addr && relsz && scan.found < max_slots)
        scan_rel(&scan, rel_addr, relsz, relent, sym_count);
    if (jmprel_addr && pltrelsz && scan.found < max_slots) {
        if (pltrel == DT_RELA)
            scan_rela(&scan, jmprel_addr, pltrelsz, relaent, sym_count);
        else if (pltrel == DT_REL)
            scan_rel(&scan, jmprel_addr, pltrelsz, relent, sym_count);
    }

    return scan.found;
}
