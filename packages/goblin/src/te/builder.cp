// goblin/src/te/builder.cp — UEFI Terse Executable (TE) Serializer & Builder

import { GoblinError } from "../error.cp";
import { LE, pwriteU16, pwriteU32, pwriteU64, checkedAdd } from "../container.cp";
import { TeHeader, TE_MAGIC, SIZEOF_TE_HEADER } from "./header.cp";
import { DataDirectory } from "../pe/data_directories.cp";
import { SectionTable, SIZEOF_SECTION_TABLE } from "../pe/section_table.cp";
import { pwriteSectionTable } from "../pe/bigobj_import_lib.cp";
import { machineToStr } from "../pe/header.cp";

/// Serializes a 40-byte `TeHeader` into `buf` at `offset`.
pub fn pwriteTeHeader(buf: []u8, offset: usize, hdr: TeHeader): !usize {
    const end = try checkedAdd(offset, SIZEOF_TE_HEADER);
    if (end > buf.len) return GoblinError.BufferTooShort;
    try pwriteU16(buf, offset + 0, hdr.signature, LE);
    try pwriteU16(buf, offset + 2, hdr.machine, LE);
    buf[offset + 4] = hdr.number_of_sections;
    buf[offset + 5] = hdr.subsystem;
    try pwriteU16(buf, offset + 6, hdr.stripped_size, LE);
    try pwriteU32(buf, offset + 8, hdr.address_of_entry_point, LE);
    try pwriteU32(buf, offset + 12, hdr.base_of_code, LE);
    try pwriteU64(buf, offset + 16, hdr.image_base, LE);
    try pwriteU32(buf, offset + 24, hdr.relocation_directory.virtual_address, LE);
    try pwriteU32(buf, offset + 28, hdr.relocation_directory.size, LE);
    try pwriteU32(buf, offset + 32, hdr.debug_directory.virtual_address, LE);
    try pwriteU32(buf, offset + 36, hdr.debug_directory.size, LE);
    return SIZEOF_TE_HEADER;
}

/// Formats a TE header into a human-readable summary string.
pub fn formatTeHeaderSummary(hdr: TeHeader, buf: []u8): ![]const u8 {
    return std.fmt.bufPrint(
        buf,
        "TE {s} sections={d} entry=0x{x} image_base=0x{x} stripped={d}",
        .{ machineToStr(hdr.machine), hdr.number_of_sections, hdr.address_of_entry_point, hdr.image_base, hdr.stripped_size },
    ) catch return GoblinError.BufferTooShort;
}

/// Builds a minimal valid UEFI TE binary in memory with optional section headers.
pub fn buildTeBinary(
    allocator: std.mem.Allocator,
    machine: u16,
    subsystem: u8,
    entry_point: u32,
    image_base: u64,
    sections: []const SectionTable,
): ![]u8 {
    const total = SIZEOF_TE_HEADER + sections.len * SIZEOF_SECTION_TABLE;
    const out = unsafe { allocator.alloc(u8, total) } catch return GoblinError.OutOfMemory;
    @memset(out, 0);

    const hdr = TeHeader{
        signature: TE_MAGIC,
        machine: machine,
        number_of_sections: @intCast(sections.len),
        subsystem: subsystem,
        stripped_size: 0x200,
        address_of_entry_point: entry_point,
        base_of_code: 0x1000,
        image_base: image_base,
        relocation_directory: DataDirectory{ virtual_address: 0, size: 0 },
        debug_directory: DataDirectory{ virtual_address: 0, size: 0 },
    };
    * = try pwriteTeHeader(out, 0, hdr);

    let i: usize = 0;
    while (i < sections.len) {
        * = try pwriteSectionTable(out, SIZEOF_TE_HEADER + i * SIZEOF_SECTION_TABLE, sections[i]);
        i += 1;
    }
    return out;
}
