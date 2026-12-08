// goblin/src/elf/dwarf_sections.cp — ELF/DWARF Debug Link, Alt Link, and .eh_frame_hdr Parser

import { GoblinError } from "../error.cp";
import { Endian, preadU32, greadU8, greadU16, greadI16, greadU32, greadI32, greadU64, greadI64, greadUleb128, greadSleb128, preadCStr } from "../container.cp";

// DWARF Exception Header Pointer Encoding (DW_EH_PE_*)
pub const DW_EH_PE_OMIT: u8 = 0xff;
pub const DW_EH_PE_ABSPTR: u8 = 0x00;
pub const DW_EH_PE_ULEB128: u8 = 0x01;
pub const DW_EH_PE_UDATA2: u8 = 0x02;
pub const DW_EH_PE_UDATA4: u8 = 0x03;
pub const DW_EH_PE_UDATA8: u8 = 0x04;
pub const DW_EH_PE_SLEB128: u8 = 0x09;
pub const DW_EH_PE_SDATA2: u8 = 0x0a;
pub const DW_EH_PE_SDATA4: u8 = 0x0b;
pub const DW_EH_PE_SDATA8: u8 = 0x0c;

// Pointer encoding application modifiers (upper 4 bits)
pub const DW_EH_PE_PCREL: u8 = 0x10;
pub const DW_EH_PE_TEXTREL: u8 = 0x20;
pub const DW_EH_PE_DATAREL: u8 = 0x30;
pub const DW_EH_PE_FUNCREL: u8 = 0x40;
pub const DW_EH_PE_ALIGNED: u8 = 0x50;
pub const DW_EH_PE_INDIRECT: u8 = 0x80;

pub fn ehPeFormatStr(enc: u8): []const u8 {
    if (enc == DW_EH_PE_OMIT) return "DW_EH_PE_omit";
    switch (enc & 0x0f) {
        DW_EH_PE_ABSPTR => return "DW_EH_PE_absptr",
        DW_EH_PE_ULEB128 => return "DW_EH_PE_uleb128",
        DW_EH_PE_UDATA2 => return "DW_EH_PE_udata2",
        DW_EH_PE_UDATA4 => return "DW_EH_PE_udata4",
        DW_EH_PE_UDATA8 => return "DW_EH_PE_udata8",
        DW_EH_PE_SLEB128 => return "DW_EH_PE_sleb128",
        DW_EH_PE_SDATA2 => return "DW_EH_PE_sdata2",
        DW_EH_PE_SDATA4 => return "DW_EH_PE_sdata4",
        DW_EH_PE_SDATA8 => return "DW_EH_PE_sdata8",
        else => return "DW_EH_PE_unknown",
    }
}

/// Decodes a DWARF EH pointer encoded with `enc` from `bytes` at `offset`.
pub fn readEhPointer(
    bytes: []const u8,
    offset: *usize,
    enc: u8,
    base_addr: u64,
    is_64: bool,
    endian: Endian,
): !u64? {
    if (enc == DW_EH_PE_OMIT) return null;
    const pos = offset.*;
    const fmt = enc & 0x0f;
    const app = enc & 0x70;

    let raw: i64 = 0;
    switch (fmt) {
        DW_EH_PE_ABSPTR => {
            if (is_64) {
                raw = @bitCast(try greadU64(bytes, offset, endian));
            } else {
                raw = @as(i64, try greadU32(bytes, offset, endian));
            }
        },
        DW_EH_PE_ULEB128 => raw = @bitCast(try greadUleb128(bytes, offset)),
        DW_EH_PE_UDATA2 => raw = @as(i64, try greadU16(bytes, offset, endian)),
        DW_EH_PE_UDATA4 => raw = @as(i64, try greadU32(bytes, offset, endian)),
        DW_EH_PE_UDATA8 => raw = @bitCast(try greadU64(bytes, offset, endian)),
        DW_EH_PE_SLEB128 => raw = try greadSleb128(bytes, offset),
        DW_EH_PE_SDATA2 => raw = @as(i64, try greadI16(bytes, offset, endian)),
        DW_EH_PE_SDATA4 => raw = @as(i64, try greadI32(bytes, offset, endian)),
        DW_EH_PE_SDATA8 => raw = try greadI64(bytes, offset, endian),
        else => return GoblinError.Malformed,
    }

    const raw_u: u64 = @bitCast(raw);
    if (app == DW_EH_PE_PCREL) {
        return (base_addr +% @as(u64, pos)) +% raw_u;
    }
    if (app == DW_EH_PE_DATAREL) {
        return base_addr +% raw_u;
    }
    return raw_u;
}

/// Parsed `.gnu_debuglink` section (filename + 4-byte aligned CRC32).
pub struct GnuDebugLink {
    pub filename: []const u8;
    pub crc32: u32;

    pub static fn parse(bytes: []const u8, endian: Endian): !GnuDebugLink {
        const filename = try preadCStr(bytes, 0);
        let crc_off = filename.len + 1;
        const rem = crc_off & 3;
        if (rem != 0) {
            crc_off += 4 - rem;
        }
        if (crc_off + 4 > bytes.len) return GoblinError.BufferTooShort;
        const crc = try preadU32(bytes, crc_off, endian);
        return GnuDebugLink{ filename: filename, crc32: crc };
    }
}

/// Parsed `.gnu_debugaltlink` section (filename + build ID bytes).
pub struct GnuDebugAltLink {
    pub filename: []const u8;
    pub build_id: []const u8;

    pub static fn parse(bytes: []const u8): !GnuDebugAltLink {
        const filename = try preadCStr(bytes, 0);
        const id_off = filename.len + 1;
        if (id_off > bytes.len) return GoblinError.BufferTooShort;
        return GnuDebugAltLink{
            filename: filename,
            build_id: bytes[id_off..],
        };
    }
}

/// Parsed `.eh_frame_hdr` header.
pub struct EhFrameHdr {
    pub version: u8;
    pub eh_frame_ptr_enc: u8;
    pub fde_count_enc: u8;
    pub table_enc: u8;
    pub eh_frame_ptr: u64?;
    pub fde_count: u64?;
    pub table_offset: usize;

    pub static fn parse(bytes: []const u8, hdr_vaddr: u64, is_64: bool, endian: Endian): !EhFrameHdr {
        if (bytes.len < 4) return GoblinError.BufferTooShort;
        let off: usize = 0;
        const version = try greadU8(bytes, *off);
        const eh_frame_ptr_enc = try greadU8(bytes, *off);
        const fde_count_enc = try greadU8(bytes, *off);
        const table_enc = try greadU8(bytes, *off);

        const eh_frame_ptr = try readEhPointer(bytes, *off, eh_frame_ptr_enc, hdr_vaddr, is_64, endian);
        const fde_count = try readEhPointer(bytes, *off, fde_count_enc, hdr_vaddr, is_64, endian);

        return EhFrameHdr{
            version: version,
            eh_frame_ptr_enc: eh_frame_ptr_enc,
            fde_count_enc: fde_count_enc,
            table_enc: table_enc,
            eh_frame_ptr: eh_frame_ptr,
            fde_count: fde_count,
            table_offset: off,
        };
    }
}
