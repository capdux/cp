// goblin/src/elf/program_header_ext.cp — ELF Program Header OS/Arch Constants & Segment/Address Helpers

import { ProgramHeader, PT_LOAD, PT_TLS, PF_R, PF_W, PF_X } from "./program_header.cp";
import { SectionHeader, SHT_NOBITS, SHF_ALLOC, SHF_TLS } from "./section_header.cp";

// Additional OS / Arch Program Header types
pub const PT_PAX_FLAGS: u32 = 0x6504_1580;
pub const PT_OPENBSD_RANDOMIZE: u32 = 0x65a3_dbe6;
pub const PT_OPENBSD_WXNEEDED: u32 = 0x65a3_dbe7;
pub const PT_OPENBSD_NOBTCFI: u32 = 0x65a3_dbe8;
pub const PT_OPENBSD_BOOTDATA: u32 = 0x65a4_1be6;
pub const PT_PARISC_ARCHEXT: u32 = 0x7000_0000;
pub const PT_PARISC_UNWIND: u32 = 0x7000_0001;
pub const PT_AARCH64_ARCHEXT: u32 = 0x7000_0000;
pub const PT_AARCH64_UNWIND: u32 = 0x7000_0001;
pub const PT_AARCH64_MEMTAG_MTE: u32 = 0x7000_0002;
pub const PT_S390_PGSTE: u32 = 0x7000_0000;

/// Formats ELF program header permission flags as a 3-character string (`"RWE"`, `"R E"`, `"RW "`).
pub fn phdrFlagsStr(flags: u32, buf: *[3]u8): []const u8 {
    buf.*[0] = if ((flags & PF_R) != 0) 'R' else ' ';
    buf.*[1] = if ((flags & PF_W) != 0) 'W' else ' ';
    buf.*[2] = if ((flags & PF_X) != 0) 'E' else ' ';
    return buf.*[0..3];
}

/// Finds the first `PT_LOAD` program header covering virtual address `vaddr`.
pub fn findSegmentForVaddr(phdrs: []const ProgramHeader, vaddr: u64): ProgramHeader? {
    let i: usize = 0;
    while (i < phdrs.len) {
        const ph = phdrs[i];
        if (ph.p_type == PT_LOAD) {
            if (vaddr >= ph.p_vaddr and vaddr < ph.p_vaddr +| ph.p_memsz) {
                return ph;
            }
        }
        i += 1;
    }
    return null;
}

/// Finds the first `PT_LOAD` program header covering file offset `file_off`.
pub fn findSegmentForOffset(phdrs: []const ProgramHeader, file_off: u64): ProgramHeader? {
    let i: usize = 0;
    while (i < phdrs.len) {
        const ph = phdrs[i];
        if (ph.p_type == PT_LOAD) {
            if (file_off >= ph.p_offset and file_off < ph.p_offset +| ph.p_filesz) {
                return ph;
            }
        }
        i += 1;
    }
    return null;
}

/// Translates a file offset to a virtual address using `PT_LOAD` segments.
pub fn fileOffsetToVaddr(phdrs: []const ProgramHeader, file_off: u64): u64? {
    if (ph := findSegmentForOffset(phdrs, file_off)) {
        return ph.p_vaddr + (file_off - ph.p_offset);
    }
    return null;
}

/// Checks whether an ELF section falls inside a given program header segment (binutils `ELF_SECTION_IN_SEGMENT`).
pub fn sectionInSegment(sh: SectionHeader, ph: ProgramHeader): bool {
    // Only SHF_TLS sections can be in PT_TLS
    if ((sh.sh_flags & SHF_TLS) != 0) {
        if (ph.p_type != PT_TLS and ph.p_type != PT_LOAD) return false;
    } else {
        if (ph.p_type == PT_TLS) return false;
    }

    if (sh.sh_type != SHT_NOBITS) {
        if (sh.sh_offset < ph.p_offset) return false;
        if (sh.sh_offset +| sh.sh_size > ph.p_offset +| ph.p_filesz) return false;
    }

    if ((sh.sh_flags & SHF_ALLOC) != 0) {
        if (sh.sh_addr < ph.p_vaddr) return false;
        if (sh.sh_addr +| sh.sh_size > ph.p_vaddr +| ph.p_memsz) return false;
    }

    return true;
}

/// Computes the total virtual memory footprint (max_end - min_start) of all `PT_LOAD` segments.
pub fn totalLoadVmSize(phdrs: []const ProgramHeader): u64 {
    let found = false;
    let min_vaddr: u64 = 0xffff_ffff_ffff_ffff;
    let max_vaddr: u64 = 0;
    let i: usize = 0;
    while (i < phdrs.len) {
        const ph = phdrs[i];
        if (ph.p_type == PT_LOAD and ph.p_memsz > 0) {
            found = true;
            if (ph.p_vaddr < min_vaddr) min_vaddr = ph.p_vaddr;
            const end = ph.p_vaddr +| ph.p_memsz;
            if (end > max_vaddr) max_vaddr = end;
        }
        i += 1;
    }
    if (!found or max_vaddr <= min_vaddr) return 0;
    return max_vaddr - min_vaddr;
}

/// Counts program headers matching a given `p_type`.
pub fn countPhdrsByType(phdrs: []const ProgramHeader, p_type: u32): usize {
    let count: usize = 0;
    let i: usize = 0;
    while (i < phdrs.len) {
        if (phdrs[i].p_type == p_type) {
            count += 1;
        }
        i += 1;
    }
    return count;
}
