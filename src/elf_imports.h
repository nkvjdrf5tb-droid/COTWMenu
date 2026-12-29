#ifndef COTW_ELF_IMPORTS_H
#define COTW_ELF_IMPORTS_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef int (*cotw_elf_readable_fn)(const void *address, size_t bytes,
                                    void *userdata);

/* Finds the writable relocation slots for one imported ELF64 symbol.
 * image_base is the mapped ELF header address; image_size bounds every read.
 * Returns the number of slots found (zero on malformed/unmatched images). */
size_t cotw_elf_find_import_slots(void *image_base, size_t image_size,
                                  const char *symbol_name,
                                  uintptr_t **slots, size_t max_slots,
                                  cotw_elf_readable_fn readable,
                                  void *userdata);

#ifdef __cplusplus
}
#endif

#endif
