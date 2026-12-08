// goblin/src/pe/utils.cp — PE RVA-to-file-offset translation and alignment utilities

import { GoblinError } from "../error.cp";
import { preadCStr, checkedAdd } from "../container.cp";
import { SectionTable } from "./section_table.cp";
import { PeOptions } from "./options.cp";

pub fn isInRange(rva: usize, r1: usize, r2: usize): bool {
    return r1 <= rva and rva < r2;
}

pub fn alignDown(value: usize, alignment: usize): usize {
    if (alignment == 0) return value;
    return value & ~(alignment - 1);
}

pub fn alignUp(value: usize, alignment: usize): usize {
    if (alignment == 0) return value;
    return (value + alignment - 1) & ~(alignment - 1);
}

/// Computes the effective virtual range of a section according to PE loader rules.
pub fn rva2offset(rva: usize, section: SectionTable, file_alignment: u32): usize? {
    const vaddr: usize = @as(usize, section.virtual_address);
    const vsize: usize = @as(usize, section.virtual_size);
    const raw_size: usize = @as(usize, section.size_of_raw_data);
    const raw_ptr: usize = @as(usize, section.pointer_to_raw_data);
    const effective_size = if (vsize > 0) vsize else raw_size;
    if (!isInRange(rva, vaddr, vaddr +| effective_size)) {
        return null;
    }
    const delta = rva - vaddr;
    const aligned_ptr = if (file_alignment > 0 and file_alignment < 512)
        raw_ptr
    else
        alignDown(raw_ptr, 512);
    * = aligned_ptr;
    if (delta >= raw_size and raw_size > 0) {
        return null;
    }
    return raw_ptr + delta;
}

/// Translates an RVA to a file offset across all PE sections.
pub fn findOffset(
    rva: usize,
    sections: []const SectionTable,
    file_alignment: u32,
    opts: PeOptions,
): usize? {
    if (!opts.resolve_rva) {
        return rva;
    }
    let i: usize = 0;
    while (i < sections.len) {
        if (off := rva2offset(rva, sections[i], file_alignment)) {
            return off;
        }
        i += 1;
    }
    return null;
}

/// Translates an RVA to a file offset or returns `GoblinError.Malformed`.
pub fn tryFindOffset(
    rva: usize,
    sections: []const SectionTable,
    file_alignment: u32,
    opts: PeOptions,
): !usize {
    if (off := findOffset(rva, sections, file_alignment, opts)) {
        return off;
    }
    return GoblinError.Malformed;
}

/// Reads a NUL-terminated string at a given RVA.
pub fn parseRvaCStr(
    bytes: []const u8,
    rva: usize,
    sections: []const SectionTable,
    file_alignment: u32,
    opts: PeOptions,
): ![]const u8 {
    const off = try tryFindOffset(rva, sections, file_alignment, opts);
    return preadCStr(bytes, off);
}

/// Returns a byte slice at a given RVA and length.
pub fn getDataAtRva(
    bytes: []const u8,
    rva: usize,
    length: usize,
    sections: []const SectionTable,
    file_alignment: u32,
    opts: PeOptions,
): ![]const u8 {
    const off = try tryFindOffset(rva, sections, file_alignment, opts);
    const end = try checkedAdd(off, length);
    if (end > bytes.len) return GoblinError.BufferTooShort;
    return bytes[off..end];
}
