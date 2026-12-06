#!/usr/bin/env python3
"""Validate a Flux native-module ELF without needing the Xtensa toolchain.

Checks:
- ELF32, little-endian, Xtensa, shared object;
- only the SolarOS host symbol is imported;
- the exported manifest has the expected magic, lifecycle, class and flags;
- the manifest id is "flux".
"""

from __future__ import annotations

import struct
import sys
from pathlib import Path

HOST_SYMBOL = "solar_os_native_host_v1"
MANIFEST_SYMBOL = "solar_os_native_app_manifest"
MANIFEST_MAGIC = 0x32505041  # "APP2"
MANIFEST_STRUCT_SIZE = 232
LIFECYCLE_ABI = 2
APP_CLASS_GUI = 3
FLAG_RESUMABLE = 1 << 0
FLAG_POINTER_EVENTS = 1 << 1
ELF_MACHINE_XTENSA = 94
ELF_TYPE_SHARED = 3
SHT_NOBITS = 8
SHT_DYNSYM = 11
STB_GLOBAL = 1
STB_WEAK = 2


def fail(message: str) -> None:
    print(f"check_elf: {message}", file=sys.stderr)
    raise SystemExit(1)


def c_string(data: bytes, offset: int) -> str:
    if offset < 0 or offset >= len(data):
        fail("string offset outside the ELF")
    end = data.find(b"\0", offset)
    if end < 0:
        fail("unterminated string in the ELF")
    try:
        return data[offset:end].decode("utf-8")
    except UnicodeDecodeError:
        fail("non-UTF-8 string in the ELF")


def main() -> None:
    path = Path(sys.argv[1] if len(sys.argv) > 1 else "build/solaros_native_flux.app.elf")
    if not path.is_file():
        fail(f"{path} does not exist")
    data = path.read_bytes()
    if len(data) < 52 or data[:4] != b"\x7fELF" or data[4] != 1 or data[5] != 1:
        fail("not an ELF32 little-endian file")

    (elf_type, machine, _version, entry, _phoff, shoff, _flags, ehsize,
     _phentsize, _phnum, shentsize, shnum, shstrndx) = struct.unpack_from(
        "<HHIIIIIHHHHHH", data, 16
    )
    if elf_type != ELF_TYPE_SHARED:
        fail(f"expected a shared object, got ELF type {elf_type}")
    if machine != ELF_MACHINE_XTENSA:
        fail(f"expected Xtensa machine, got {machine}")
    if ehsize != 52 or shentsize != 40 or shnum == 0 or shstrndx >= shnum:
        fail("invalid ELF header sizes")
    if shoff + shnum * shentsize > len(data):
        fail("section table outside the file")
    if entry == 0:
        fail("entry point is zero")

    sections = []
    for index in range(shnum):
        sections.append(struct.unpack_from("<IIIIIIIIII", data, shoff + index * shentsize))
    names_section = sections[shstrndx]
    names_data = data[names_section[4]:names_section[4] + names_section[5]]
    names = []
    for section in sections:
        name_offset = section[0]
        end = names_data.find(b"\0", name_offset)
        names.append(names_data[name_offset:end].decode("ascii", errors="replace"))

    def section_index(name: str) -> int:
        try:
            return names.index(name)
        except ValueError:
            fail(f"missing section {name}")

    dynsym_index = section_index(".dynsym")
    dynstr_index = section_index(".dynstr")
    dynsym = sections[dynsym_index]
    dynstr = sections[dynstr_index]
    if dynsym[1] != SHT_DYNSYM or dynstr[1] != 3:
        fail("invalid dynamic symbol/string sections")
    strings = data[dynstr[4]:dynstr[4] + dynstr[5]]
    imports: set[str] = set()
    manifest: tuple[int, int] | None = None
    for offset in range(dynsym[4], dynsym[4] + dynsym[5], 16):
        st_name, st_value, _st_size, st_info, _st_other, st_shndx = struct.unpack_from(
            "<IIIBBH", data, offset
        )
        name = c_string(strings, st_name)
        binding = st_info >> 4
        if st_shndx == 0 and binding in (STB_GLOBAL, STB_WEAK):
            imports.add(name)
        if name == MANIFEST_SYMBOL and st_shndx != 0:
            manifest = (st_value, st_shndx)

    if imports != {HOST_SYMBOL}:
        fail(f"unexpected imports: {sorted(imports)}")
    if manifest is None:
        fail("manifest symbol is not exported")
    address, section_index_value = manifest
    section = sections[section_index_value]
    if section[1] == SHT_NOBITS:
        fail("manifest points into zero-filled memory")
    offset = section[4] + (address - section[3])
    if offset < 0 or offset + MANIFEST_STRUCT_SIZE > len(data):
        fail("manifest is outside the file")
    (magic, lifecycle, struct_size, app_class, flags) = struct.unpack_from(
        "<IIIII", data, offset
    )
    if magic != MANIFEST_MAGIC:
        fail(f"bad manifest magic 0x{magic:08x}")
    if lifecycle != LIFECYCLE_ABI:
        fail(f"bad lifecycle ABI {lifecycle}")
    if struct_size != MANIFEST_STRUCT_SIZE:
        fail(f"bad manifest size {struct_size}")
    if app_class != APP_CLASS_GUI:
        fail(f"bad app class {app_class}")
    if flags & (FLAG_RESUMABLE | FLAG_POINTER_EVENTS) != (
        FLAG_RESUMABLE | FLAG_POINTER_EVENTS
    ):
        fail(f"manifest is missing resumable/pointer flags (0x{flags:x})")
    app_id = data[offset + 40:offset + 72].split(b"\0", 1)[0]
    if app_id != b"flux":
        fail(f"unexpected app id {app_id!r}")

    print(
        f"ELF ok: id=flux lifecycle={lifecycle} class={app_class} "
        f"flags=0x{flags:x} entry=0x{entry:08x} imports={sorted(imports)}"
    )


if __name__ == "__main__":
    main()
