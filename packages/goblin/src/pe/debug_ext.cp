// goblin/src/pe/debug_ext.cp — Extended PE Debug Records (FPO, Misc, POGO, VC Feature, OMAP, GUID)

import { GoblinError } from "../error.cp";
import { LE, greadU8, greadU16, greadU32, preadCStr, checkedAdd } from "../container.cp";

pub const SIZEOF_FPO_DATA: usize = 16;
pub const SIZEOF_OMAP_ENTRY: usize = 8;
pub const SIZEOF_VC_FEATURE_INFO: usize = 20;

pub const FPO_FRAME_FPO: u8 = 0;
pub const FPO_FRAME_TRAP: u8 = 1;
pub const FPO_FRAME_TSS: u8 = 2;
pub const FPO_FRAME_NONFPO: u8 = 3;

pub const IMAGE_DEBUG_MISC_EXENAME: u32 = 1;

pub const POGO_SIGNATURE_LTCG: u32 = 0x4c54_4347; // "LTCG"
pub const POGO_SIGNATURE_PGI: u32 = 0x5047_4900;  // "PGI\0"
pub const POGO_SIGNATURE_PGO: u32 = 0x5047_4f00;  // "PGO\0"
pub const POGO_SIGNATURE_PGU: u32 = 0x5047_5500;  // "PGU\0"

/// Frame Pointer Omission (`FPO_DATA`, 16 bytes) record.
pub struct FpoData {
    pub ul_off_start: u32;
    pub cb_proc_size: u32;
    pub cdw_locals: u32;
    pub cdw_params: u16;
    pub bitfield: u16;

    pub static fn parse(bytes: []const u8, offset: *usize): !FpoData {
        const end = try checkedAdd(offset.*, SIZEOF_FPO_DATA);
        if (end > bytes.len) return GoblinError.BufferTooShort;
        const ul_off_start = try greadU32(bytes, offset, LE);
        const cb_proc_size = try greadU32(bytes, offset, LE);
        const cdw_locals = try greadU32(bytes, offset, LE);
        const cdw_params = try greadU16(bytes, offset, LE);
        const bitfield = try greadU16(bytes, offset, LE);
        return FpoData{
            ul_off_start: ul_off_start,
            cb_proc_size: cb_proc_size,
            cdw_locals: cdw_locals,
            cdw_params: cdw_params,
            bitfield: bitfield,
        };
    }

    pub fn cbProlog(): u8 {
        return @truncate(_.bitfield & 0x00ff);
    }

    pub fn cbRegs(): u8 {
        return @truncate((_.bitfield >> 8) & 0x07);
    }

    pub fn hasSeh(): bool {
        return ((_.bitfield >> 11) & 1) != 0;
    }

    pub fn useBp(): bool {
        return ((_.bitfield >> 12) & 1) != 0;
    }

    pub fn cbFrame(): u8 {
        return @truncate((_.bitfield >> 14) & 0x03);
    }
}

/// Miscellaneous Debug Information (`IMAGE_DEBUG_MISC`).
pub struct ImageDebugMisc {
    pub data_type: u32;
    pub length: u32;
    pub unicode: bool;
    pub data: []const u8;

    pub static fn parse(bytes: []const u8, offset: usize, size: usize): !ImageDebugMisc {
        if (size < 12) return GoblinError.Malformed;
        const end = try checkedAdd(offset, size);
        if (end > bytes.len) return GoblinError.BufferTooShort;
        let off: usize = offset + 0;
        const data_type = try greadU32(bytes, *off, LE);
        const length = try greadU32(bytes, *off, LE);
        const unicode_byte = try greadU8(bytes, *off);
        off += 3; // reserved[3]
        const data_end = if (offset + @as(usize, length) <= end) offset + @as(usize, length) else end;
        return ImageDebugMisc{
            data_type: data_type,
            length: length,
            unicode: unicode_byte != 0,
            data: bytes[off..data_end],
        };
    }
}

/// Visual C++ Feature counts (`IMAGE_DEBUG_TYPE_VC_FEATURE`, 20 bytes).
pub struct VcFeatureInfo {
    pub pre_vc_plus_plus_11_count: u32;
    pub c_and_cpp_count: u32;
    pub gs_count: u32;
    pub sdl_count: u32;
    pub guard_n_count: u32;

    pub static fn parse(bytes: []const u8, offset: usize): !VcFeatureInfo {
        const end = try checkedAdd(offset, SIZEOF_VC_FEATURE_INFO);
        if (end > bytes.len) return GoblinError.BufferTooShort;
        let off: usize = offset + 0;
        const pre11 = try greadU32(bytes, *off, LE);
        const cc = try greadU32(bytes, *off, LE);
        const gs = try greadU32(bytes, *off, LE);
        const sdl = try greadU32(bytes, *off, LE);
        const guard_n = try greadU32(bytes, *off, LE);
        return VcFeatureInfo{
            pre_vc_plus_plus_11_count: pre11,
            c_and_cpp_count: cc,
            gs_count: gs,
            sdl_count: sdl,
            guard_n_count: guard_n,
        };
    }
}

/// OMAP address translation entry (`IMAGE_DEBUG_TYPE_OMAP_TO_SRC` / `OMAP_FROM_SRC`).
pub struct OmapEntry {
    pub rva: u32;
    pub rva_to: u32;

    pub static fn parse(bytes: []const u8, offset: *usize): !OmapEntry {
        const rva = try greadU32(bytes, offset, LE);
        const rva_to = try greadU32(bytes, offset, LE);
        return OmapEntry{ rva: rva, rva_to: rva_to };
    }
}

/// Profile-Guided Optimization (POGO) section record.
pub struct PogoSection {
    pub start_rva: u32;
    pub size: u32;
    pub name: []const u8;
}

/// Parsed POGO Debug Directory payload (`IMAGE_DEBUG_TYPE_POGO`).
pub struct PogoInfo {
    pub signature: u32;
    pub sections: std.ArrayListUnmanaged(PogoSection);
    pub allocator: std.mem.Allocator;

    pub static fn parse(allocator: std.mem.Allocator, bytes: []const u8, offset: usize, size: usize): !PogoInfo {
        if (size < 4) return GoblinError.Malformed;
        const end = try checkedAdd(offset, size);
        if (end > bytes.len) return GoblinError.BufferTooShort;
        let off: usize = offset + 0;
        const sig = try greadU32(bytes, *off, LE);

        let sections = std.ArrayListUnmanaged(PogoSection).empty;
        errdefer sections.deinit(allocator);

        while (off + 8 < end) {
            const start_rva = try greadU32(bytes, *off, LE);
            const sz = try greadU32(bytes, *off, LE);
            const name = preadCStr(bytes[off..end], 0) catch break;
            off += name.len + 1;
            // 4-byte align
            const rem = off & 3;
            if (rem != 0) {
                off += 4 - rem;
            }
            sections.append(allocator, PogoSection{
                start_rva: start_rva,
                size: sz,
                name: name,
            }) catch return GoblinError.OutOfMemory;
        }

        return PogoInfo{
            signature: sig,
            sections: sections,
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        _.sections.deinit(_.allocator);
    }
}

/// Formats a 16-byte Microsoft GUID in canonical `XXXXXXXX-XXXX-XXXX-XXXX-XXXXXXXXXXXX` uppercase hex.
pub fn formatGuid(guid: [16]u8, buf: []u8): ![]const u8 {
    if (buf.len < 36) return GoblinError.BufferTooShort;
    const d1: u32 = (@as(u32, guid[0])) | (@as(u32, guid[1]) << 8) | (@as(u32, guid[2]) << 16) | (@as(u32, guid[3]) << 24);
    const d2: u16 = (@as(u16, guid[4])) | (@as(u16, guid[5]) << 8);
    const d3: u16 = (@as(u16, guid[6])) | (@as(u16, guid[7]) << 8);
    return std.fmt.bufPrint(
        buf,
        "{X:0>8}-{X:0>4}-{X:0>4}-{X:0>2}{X:0>2}-{X:0>2}{X:0>2}{X:0>2}{X:0>2}{X:0>2}{X:0>2}",
        .{ d1, d2, d3, guid[8], guid[9], guid[10], guid[11], guid[12], guid[13], guid[14], guid[15] },
    ) catch return GoblinError.BufferTooShort;
}
