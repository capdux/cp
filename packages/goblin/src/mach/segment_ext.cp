// goblin/src/mach/segment_ext.cp — Mach-O Address Translation, Section/Segment Lookup, and Symbol Queries

import { bytesEqual } from "../container.cp";
import { MachSegment, MachSection } from "./segment.cp";
import { MachSymbols, NamedNlist } from "./symbols.cp";
import { VM_PROT_READ, VM_PROT_WRITE, VM_PROT_EXECUTE } from "./constants.cp";

/// Formats Mach-O VM protection flags (`VM_PROT_*`) into a 3-character string (`"rwx"`, `"r-x"`).
pub fn vmProtStr(prot: u32, buf: *[3]u8): []const u8 {
    buf.*[0] = if ((prot & VM_PROT_READ) != 0) 'r' else '-';
    buf.*[1] = if ((prot & VM_PROT_WRITE) != 0) 'w' else '-';
    buf.*[2] = if ((prot & VM_PROT_EXECUTE) != 0) 'x' else '-';
    return buf.*[0..3];
}

/// Translates a Mach-O virtual address to a file offset using segments.
pub fn machVmToFileOffset(segments: []const MachSegment, vaddr: u64): usize? {
    let i: usize = 0;
    while (i < segments.len) {
        const seg = segments[i];
        if (seg.filesize > 0 and vaddr >= seg.vmaddr and vaddr < seg.vmaddr +| seg.vmsize) {
            const delta = vaddr - seg.vmaddr;
            if (delta < seg.filesize) {
                return @intCast(seg.fileoff + delta);
            }
        }
        i += 1;
    }
    return null;
}

/// Translates a Mach-O file offset to a virtual address using segments.
pub fn machFileOffsetToVm(segments: []const MachSegment, file_offset: u64): u64? {
    let i: usize = 0;
    while (i < segments.len) {
        const seg = segments[i];
        if (seg.filesize > 0 and file_offset >= seg.fileoff and file_offset < seg.fileoff +| seg.filesize) {
            return seg.vmaddr + (file_offset - seg.fileoff);
        }
        i += 1;
    }
    return null;
}

/// Finds a Mach-O segment by name (e.g. `"__TEXT"`, `"__DATA"`).
pub fn findMachSegmentByName(segments: []MachSegment, seg_name: []const u8): MachSegment? {
    let i: usize = 0;
    while (i < segments.len) {
        if (bytesEqual(segments[i].name(), seg_name)) {
            return segments[i];
        }
        i += 1;
    }
    return null;
}

/// Finds a Mach-O section by segment and section name (e.g. `"__TEXT"`, `"__text"`).
pub fn findMachSectionByName(
    allocator: std.mem.Allocator,
    bytes: []const u8,
    segments: []MachSegment,
    seg_name: []const u8,
    sect_name: []const u8,
): !MachSection? {
    let i: usize = 0;
    while (i < segments.len) {
        if (bytesEqual(segments[i].name(), seg_name)) {
            let secs = try segments[i].sections(allocator, bytes);
            defer secs.deinit(allocator);
            let j: usize = 0;
            while (j < secs.items.len) {
                if (bytesEqual(secs.items[j].name(), sect_name)) {
                    return secs.items[j];
                }
                j += 1;
            }
        }
        i += 1;
    }
    return null;
}

/// Finds a Mach-O symbol by exact name.
pub fn findMachSymbolByName(symbols: MachSymbols, name: []const u8): NamedNlist? {
    let i: usize = 0;
    while (i < symbols.len()) {
        if (sym := symbols.get(i)) {
            if (bytesEqual(sym.name, name)) {
                return sym;
            }
        }
        i += 1;
    }
    return null;
}

/// Counts external (`N_EXT`) symbols in a Mach-O symbol table.
pub fn countExternalMachSymbols(symbols: MachSymbols): usize {
    let count: usize = 0;
    let i: usize = 0;
    while (i < symbols.len()) {
        if (sym := symbols.get(i)) {
            if (sym.nlist.isGlobal()) {
                count += 1;
            }
        }
        i += 1;
    }
    return count;
}

/// Counts undefined (`N_UNDF`) symbols in a Mach-O symbol table.
pub fn countUndefinedMachSymbols(symbols: MachSymbols): usize {
    let count: usize = 0;
    let i: usize = 0;
    while (i < symbols.len()) {
        if (sym := symbols.get(i)) {
            if (sym.nlist.isUndefined()) {
                count += 1;
            }
        }
        i += 1;
    }
    return count;
}
