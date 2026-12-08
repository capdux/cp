// goblin/src/elf/section_header_ext.cp — ELF Arch Section Constants & Section Lookup Helpers

import { SectionHeader, SHF_WRITE, SHF_ALLOC, SHF_EXECINSTR, SHF_MERGE, SHF_STRINGS, SHF_INFO_LINK, SHF_GROUP, SHF_TLS, SHF_COMPRESSED } from "./section_header.cp";

// Architecture-specific Section Types
pub const SHT_MIPS_LIBLIST: u32 = 0x7000_0000;
pub const SHT_MIPS_MSYM: u32 = 0x7000_0001;
pub const SHT_MIPS_CONFLICT: u32 = 0x7000_0002;
pub const SHT_MIPS_GPTAB: u32 = 0x7000_0003;
pub const SHT_MIPS_UCODE: u32 = 0x7000_0004;
pub const SHT_MIPS_DEBUG: u32 = 0x7000_0005;
pub const SHT_MIPS_REGINFO: u32 = 0x7000_0006;
pub const SHT_MIPS_OPTIONS: u32 = 0x7000_000d;
pub const SHT_MIPS_DWARF: u32 = 0x7000_001e;
pub const SHT_MIPS_ABIFLAGS: u32 = 0x7000_002a;
pub const SHT_PARISC_EXT: u32 = 0x7000_0000;
pub const SHT_PARISC_UNWIND: u32 = 0x7000_0001;
pub const SHT_PARISC_DOC: u32 = 0x7000_0002;
pub const SHT_AARCH64_ATTRIBUTES: u32 = 0x7000_0003;
pub const SHT_RISCV_ATTRIBUTES: u32 = 0x7000_0003;
pub const SHT_CSKY_ATTRIBUTES: u32 = 0x7000_0001;
pub const SHT_LLVM_ODRTAB: u32 = 0x6fff_4c00;
pub const SHT_LLVM_LINKER_OPTIONS: u32 = 0x6fff_4c01;
pub const SHT_LLVM_ADDRSIG: u32 = 0x6fff_4c03;
pub const SHT_LLVM_DEPENDENT_LIBRARIES: u32 = 0x6fff_4c04;
pub const SHT_LLVM_SYMPART: u32 = 0x6fff_4c05;
pub const SHT_LLVM_PART_EHDR: u32 = 0x6fff_4c06;
pub const SHT_LLVM_PART_PHDR: u32 = 0x6fff_4c07;

// Architecture-specific Section Flags
pub const SHF_X86_64_LARGE: u64 = 0x1000_0000;
pub const SHF_ARM_PURECODE: u64 = 0x2000_0000;
pub const SHF_MIPS_GPREL: u64 = 0x1000_0000;
pub const SHF_MIPS_MERGE: u64 = 0x2000_0000;
pub const SHF_MIPS_ADDR: u64 = 0x4000_0000;
pub const SHF_MIPS_STRINGS: u64 = 0x8000_0000;
pub const SHF_MIPS_NOSTRIP: u64 = 0x0800_0000;
pub const SHF_MIPS_LOCAL: u64 = 0x0400_0000;
pub const SHF_MIPS_NAMES: u64 = 0x0200_0000;
pub const SHF_MIPS_NODUPE: u64 = 0x0100_0000;

/// Formats ELF section flags in `readelf -S` style (e.g. `"WAXMSIGTC"`).
pub fn shdrFlagsStr(flags: u64, buf: *[12]u8): []const u8 {
    let n: usize = 0;
    if ((flags & SHF_WRITE) != 0) { buf.*[n] = 'W'; n += 1; }
    if ((flags & SHF_ALLOC) != 0) { buf.*[n] = 'A'; n += 1; }
    if ((flags & SHF_EXECINSTR) != 0) { buf.*[n] = 'X'; n += 1; }
    if ((flags & SHF_MERGE) != 0) { buf.*[n] = 'M'; n += 1; }
    if ((flags & SHF_STRINGS) != 0) { buf.*[n] = 'S'; n += 1; }
    if ((flags & SHF_INFO_LINK) != 0) { buf.*[n] = 'I'; n += 1; }
    if ((flags & SHF_GROUP) != 0) { buf.*[n] = 'G'; n += 1; }
    if ((flags & SHF_TLS) != 0) { buf.*[n] = 'T'; n += 1; }
    if ((flags & SHF_COMPRESSED) != 0) { buf.*[n] = 'C'; n += 1; }
    return buf.*[0..n];
}

/// Finds the first section header covering virtual address `vaddr`.
pub fn findSectionByVaddr(shdrs: []const SectionHeader, vaddr: u64): usize? {
    let i: usize = 0;
    while (i < shdrs.len) {
        const sh = shdrs[i];
        if (sh.isAlloc() and sh.sh_size > 0) {
            if (vaddr >= sh.sh_addr and vaddr < sh.sh_addr +| sh.sh_size) {
                return i;
            }
        }
        i += 1;
    }
    return null;
}

/// Finds the first section header matching `sh_type`.
pub fn findSectionByType(shdrs: []const SectionHeader, sh_type: u32): usize? {
    let i: usize = 0;
    while (i < shdrs.len) {
        if (shdrs[i].sh_type == sh_type) {
            return i;
        }
        i += 1;
    }
    return null;
}

/// Counts sections matching `sh_type`.
pub fn countSectionsByType(shdrs: []const SectionHeader, sh_type: u32): usize {
    let count: usize = 0;
    let i: usize = 0;
    while (i < shdrs.len) {
        if (shdrs[i].sh_type == sh_type) {
            count += 1;
        }
        i += 1;
    }
    return count;
}

/// Sums the `sh_size` of all allocatable (`SHF_ALLOC`) sections.
pub fn totalAllocSectionSize(shdrs: []const SectionHeader): u64 {
    let total: u64 = 0;
    let i: usize = 0;
    while (i < shdrs.len) {
        if (shdrs[i].isAlloc()) {
            total = total +| shdrs[i].sh_size;
        }
        i += 1;
    }
    return total;
}
