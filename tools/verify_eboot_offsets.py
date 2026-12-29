#!/usr/bin/env python3
"""Verify CUSA08661 v02.11 GOT slots from a decrypted PS4 EBOOT."""
from __future__ import annotations

import hashlib
import struct
import sys
from pathlib import Path

EXPECTED_SHA256 = "9458bfd028032daad7939c024908321e7120359cf9231a0fea2c5a476c997eb2"
EXPECTED = {
    "sceGnmSubmitAndFlipCommandBuffers": ("xbxNatawohc#I#J", 0x2B36738),
    "scePadReadState": ("YndgXqQVV7c#P#P", 0x2B35368),
    "sceVideoOutRegisterBuffers": ("w3BY+tAEiQY#J#K", 0x2B35F60),
}

PT_DYNAMIC = 2
PT_SCE_DYNLIBDATA = 0x61000000
PT_SCE_RELRO = 0x61000010
DT_NULL = 0
DT_SCE_JMPREL = 0x61000029
DT_SCE_PLTRELSZ = 0x6100002D
DT_SCE_PLTREL = 0x6100002B
DT_SCE_STRTAB = 0x61000035
DT_SCE_STRSZ = 0x61000037
DT_SCE_SYMTAB = 0x61000039
DT_SCE_SYMTABSZ = 0x6100003F
R_X86_64_JUMP_SLOT = 7


def main(path: str) -> int:
    data = Path(path).read_bytes()
    digest = hashlib.sha256(data).hexdigest()
    if digest != EXPECTED_SHA256:
        raise SystemExit(f"EBOOT SHA-256 mismatch: {digest}")
    if data[:4] != b"\x7fELF" or data[4:6] != b"\x02\x01":
        raise SystemExit("Not a little-endian ELF64 EBOOT")

    e_phoff = struct.unpack_from("<Q", data, 32)[0]
    e_phentsize, e_phnum = struct.unpack_from("<HH", data, 54)
    if e_phentsize != 56:
        raise SystemExit(f"Unexpected program-header size: {e_phentsize}")

    relro = None
    dyn = None
    dynlib = None
    for i in range(e_phnum):
        p = e_phoff + i * e_phentsize
        p_type, _, p_offset, p_vaddr, _, p_filesz, p_memsz, _ = struct.unpack_from(
            "<IIQQQQQQ", data, p
        )
        entry = (p_offset, p_vaddr, p_filesz, p_memsz)
        if p_type == PT_DYNAMIC:
            dyn = entry
        elif p_type == PT_SCE_DYNLIBDATA:
            dynlib = entry
        elif p_type == PT_SCE_RELRO:
            relro = entry
    if not dyn or not dynlib or not relro:
        raise SystemExit("Missing PT_DYNAMIC, PT_SCE_DYNLIBDATA, or PT_SCE_RELRO")

    dyn_off, _, dyn_size, _ = dyn
    tags = {}
    for off in range(dyn_off, dyn_off + dyn_size, 16):
        tag, value = struct.unpack_from("<QQ", data, off)
        if tag == DT_NULL:
            break
        tags[tag] = value

    required = (
        DT_SCE_JMPREL, DT_SCE_PLTRELSZ, DT_SCE_PLTREL,
        DT_SCE_STRTAB, DT_SCE_STRSZ, DT_SCE_SYMTAB, DT_SCE_SYMTABSZ,
    )
    if any(tag not in tags for tag in required):
        raise SystemExit("Missing required SCE dynamic tags")

    lib_off = dynlib[0]
    lib_size = dynlib[2]
    str_off = lib_off + tags[DT_SCE_STRTAB]
    str_size = tags[DT_SCE_STRSZ]
    sym_off = lib_off + tags[DT_SCE_SYMTAB]
    sym_size = tags[DT_SCE_SYMTABSZ]
    jmp_off = lib_off + tags[DT_SCE_JMPREL]
    jmp_size = tags[DT_SCE_PLTRELSZ]
    if (
        tags[DT_SCE_PLTREL] != 7
        or jmp_size % 24
        or sym_size % 24
        or max(
            tags[DT_SCE_STRTAB] + str_size,
            tags[DT_SCE_SYMTAB] + sym_size,
            tags[DT_SCE_JMPREL] + jmp_size,
        ) > lib_size
    ):
        raise SystemExit("Unexpected or out-of-bounds SCE relocation/symbol table format")

    strings = data[str_off:str_off + str_size]
    symbols = {}
    for idx in range(sym_size // 24):
        st_name = struct.unpack_from("<I", data, sym_off + idx * 24)[0]
        if st_name >= len(strings):
            continue
        end = strings.find(b"\0", st_name)
        name = strings[st_name:end].decode("ascii", errors="replace")
        if name:
            symbols[name] = idx

    relocs = []
    for i in range(jmp_size // 24):
        r_offset, r_info, _ = struct.unpack_from("<QQq", data, jmp_off + i * 24)
        relocs.append((r_offset, r_info >> 32, r_info & 0xFFFFFFFF))

    p_offset, p_vaddr, p_filesz, _ = relro
    for api, (nid, expected_offset) in EXPECTED.items():
        if nid not in symbols:
            raise SystemExit(f"{api}: NID {nid} not found")
        sym_idx = symbols[nid]
        matches = [
            r_offset for r_offset, idx, typ in relocs
            if idx == sym_idx and typ == R_X86_64_JUMP_SLOT
        ]
        if len(matches) != 1:
            raise SystemExit(f"{api}: expected one JUMP_SLOT, found {matches}")
        actual = matches[0]
        if actual != expected_offset:
            raise SystemExit(f"{api}: offset mismatch {actual:#x} != {expected_offset:#x}")
        if not (p_vaddr <= actual < p_vaddr + p_filesz):
            raise SystemExit(f"{api}: relocation target is outside PT_SCE_RELRO")
        file_off = p_offset + (actual - p_vaddr)
        if actual - p_vaddr + 8 > p_filesz:
            raise SystemExit(f"{api}: relocation slot is not file-backed")
        print(f"{api}: {actual:#x} (file offset {file_off:#x}), NID {nid} [OK]")

    print(f"Verified CUSA08661 v02.11 EBOOT SHA-256: {digest}")
    return 0


if __name__ == "__main__":
    if len(sys.argv) != 2:
        raise SystemExit(f"usage: {sys.argv[0]} /path/to/decrypted/eboot.bin")
    raise SystemExit(main(sys.argv[1]))
