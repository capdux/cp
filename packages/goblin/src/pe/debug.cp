// goblin/src/pe/debug.cp — PE Debug Directory, CodeView PDB 7.0/2.0, Repro, and Extended DLL Characteristics

import { GoblinError } from "../error.cp";
import { LE, preadU32, greadU16, greadU32, greadSlice, preadCStr, checkedAdd } from "../container.cp";
import { DataDirectory } from "./data_directories.cp";
import { SectionTable } from "./section_table.cp";
import { PeOptions } from "./options.cp";
import { findOffset } from "./utils.cp";

pub const SIZEOF_IMAGE_DEBUG_DIRECTORY: usize = 28;

// Debug directory types
pub const IMAGE_DEBUG_TYPE_UNKNOWN: u32 = 0;
pub const IMAGE_DEBUG_TYPE_COFF: u32 = 1;
pub const IMAGE_DEBUG_TYPE_CODEVIEW: u32 = 2;
pub const IMAGE_DEBUG_TYPE_FPO: u32 = 3;
pub const IMAGE_DEBUG_TYPE_MISC: u32 = 4;
pub const IMAGE_DEBUG_TYPE_EXCEPTION: u32 = 5;
pub const IMAGE_DEBUG_TYPE_FIXUP: u32 = 6;
pub const IMAGE_DEBUG_TYPE_OMAP_TO_SRC: u32 = 7;
pub const IMAGE_DEBUG_TYPE_OMAP_FROM_SRC: u32 = 8;
pub const IMAGE_DEBUG_TYPE_BORLAND: u32 = 9;
pub const IMAGE_DEBUG_TYPE_RESERVED10: u32 = 10;
pub const IMAGE_DEBUG_TYPE_CLSID: u32 = 11;
pub const IMAGE_DEBUG_TYPE_VC_FEATURE: u32 = 12;
pub const IMAGE_DEBUG_TYPE_POGO: u32 = 13;
pub const IMAGE_DEBUG_TYPE_ILTCG: u32 = 14;
pub const IMAGE_DEBUG_TYPE_MPX: u32 = 15;
pub const IMAGE_DEBUG_TYPE_REPRO: u32 = 16;
pub const IMAGE_DEBUG_TYPE_EX_DLLCHARACTERISTICS: u32 = 20;

// CodeView magic signatures
pub const CODEVIEW_PDB70_MAGIC: u32 = 0x5344_5352; // "RSDS"
pub const CODEVIEW_PDB20_MAGIC: u32 = 0x3031_424e; // "NB10"

// Extended DLL characteristics flags
pub const IMAGE_DLLCHARACTERISTICS_EX_CET_COMPAT: u32 = 0x0001;
pub const IMAGE_DLLCHARACTERISTICS_EX_CET_COMPAT_STRICT_MODE: u32 = 0x0002;
pub const IMAGE_DLLCHARACTERISTICS_EX_CET_SET_CONTEXT_IP_VALIDATION_RELAXED_MODE: u32 = 0x0004;
pub const IMAGE_DLLCHARACTERISTICS_EX_CET_DYNAMIC_APIS_ALLOW_IN_PROC: u32 = 0x0008;
pub const IMAGE_DLLCHARACTERISTICS_EX_CET_RESERVED_1: u32 = 0x0010;
pub const IMAGE_DLLCHARACTERISTICS_EX_CET_RESERVED_2: u32 = 0x0020;
pub const IMAGE_DLLCHARACTERISTICS_EX_FORWARD_CFI_COMPAT: u32 = 0x0040;
pub const IMAGE_DLLCHARACTERISTICS_EX_HOTPATCH_COMPATIBLE: u32 = 0x0080;

pub fn debugTypeToStr(data_type: u32): []const u8 {
    switch (data_type) {
        IMAGE_DEBUG_TYPE_UNKNOWN => return "UNKNOWN",
        IMAGE_DEBUG_TYPE_COFF => return "COFF",
        IMAGE_DEBUG_TYPE_CODEVIEW => return "CODEVIEW",
        IMAGE_DEBUG_TYPE_FPO => return "FPO",
        IMAGE_DEBUG_TYPE_MISC => return "MISC",
        IMAGE_DEBUG_TYPE_EXCEPTION => return "EXCEPTION",
        IMAGE_DEBUG_TYPE_FIXUP => return "FIXUP",
        IMAGE_DEBUG_TYPE_OMAP_TO_SRC => return "OMAP_TO_SRC",
        IMAGE_DEBUG_TYPE_OMAP_FROM_SRC => return "OMAP_FROM_SRC",
        IMAGE_DEBUG_TYPE_BORLAND => return "BORLAND",
        IMAGE_DEBUG_TYPE_CLSID => return "CLSID",
        IMAGE_DEBUG_TYPE_VC_FEATURE => return "VC_FEATURE",
        IMAGE_DEBUG_TYPE_POGO => return "POGO",
        IMAGE_DEBUG_TYPE_ILTCG => return "ILTCG",
        IMAGE_DEBUG_TYPE_MPX => return "MPX",
        IMAGE_DEBUG_TYPE_REPRO => return "REPRO",
        IMAGE_DEBUG_TYPE_EX_DLLCHARACTERISTICS => return "EX_DLLCHARACTERISTICS",
        else => return "OTHER",
    }
}

/// Raw 28-byte PE Debug Directory entry (`IMAGE_DEBUG_DIRECTORY`).
pub struct ImageDebugDirectory {
    pub characteristics: u32;
    pub time_date_stamp: u32;
    pub major_version: u16;
    pub minor_version: u16;
    pub data_type: u32;
    pub size_of_data: u32;
    pub address_of_raw_data: u32;
    pub pointer_to_raw_data: u32;

    pub static fn parse(bytes: []const u8, offset: *usize): !ImageDebugDirectory {
        const end = try checkedAdd(offset.*, SIZEOF_IMAGE_DEBUG_DIRECTORY);
        if (end > bytes.len) return GoblinError.BufferTooShort;
        const characteristics = try greadU32(bytes, offset, LE);
        const time_date_stamp = try greadU32(bytes, offset, LE);
        const major_version = try greadU16(bytes, offset, LE);
        const minor_version = try greadU16(bytes, offset, LE);
        const data_type = try greadU32(bytes, offset, LE);
        const size_of_data = try greadU32(bytes, offset, LE);
        const address_of_raw_data = try greadU32(bytes, offset, LE);
        const pointer_to_raw_data = try greadU32(bytes, offset, LE);
        return ImageDebugDirectory{
            characteristics: characteristics,
            time_date_stamp: time_date_stamp,
            major_version: major_version,
            minor_version: minor_version,
            data_type: data_type,
            size_of_data: size_of_data,
            address_of_raw_data: address_of_raw_data,
            pointer_to_raw_data: pointer_to_raw_data,
        };
    }

    pub fn typeStr(): []const u8 {
        return debugTypeToStr(_.data_type);
    }
}

/// CodeView PDB 7.0 (`RSDS`) debug record.
pub struct CodeviewPDB70DebugInfo {
    pub codeview_signature: u32;
    pub signature: [16]u8;
    pub age: u32;
    pub filename: []const u8;

    pub static fn parse(bytes: []const u8, offset: usize, size: usize): !CodeviewPDB70DebugInfo {
        if (size < 24) return GoblinError.Malformed;
        const end = try checkedAdd(offset, size);
        if (end > bytes.len) return GoblinError.BufferTooShort;
        let off: usize = offset + 0;
        const magic = try greadU32(bytes, *off, LE);
        if (magic != CODEVIEW_PDB70_MAGIC) return GoblinError.BadMagic;
        const raw_guid = try greadSlice(bytes, *off, 16);
        let sig: [16]u8 = [0; 16];
        @memcpy(sig[0..16], raw_guid);
        const age = try greadU32(bytes, *off, LE);
        const filename = preadCStr(bytes[off..end], 0) catch "";
        return CodeviewPDB70DebugInfo{
            codeview_signature: magic,
            signature: sig,
            age: age,
            filename: filename,
        };
    }
}

/// CodeView PDB 2.0 (`NB10`) debug record.
pub struct CodeviewPDB20DebugInfo {
    pub codeview_signature: u32;
    pub codeview_offset: u32;
    pub signature: u32;
    pub age: u32;
    pub filename: []const u8;

    pub static fn parse(bytes: []const u8, offset: usize, size: usize): !CodeviewPDB20DebugInfo {
        if (size < 16) return GoblinError.Malformed;
        const end = try checkedAdd(offset, size);
        if (end > bytes.len) return GoblinError.BufferTooShort;
        let off: usize = offset + 0;
        const magic = try greadU32(bytes, *off, LE);
        if (magic != CODEVIEW_PDB20_MAGIC) return GoblinError.BadMagic;
        const cv_off = try greadU32(bytes, *off, LE);
        const sig = try greadU32(bytes, *off, LE);
        const age = try greadU32(bytes, *off, LE);
        const filename = preadCStr(bytes[off..end], 0) catch "";
        return CodeviewPDB20DebugInfo{
            codeview_signature: magic,
            codeview_offset: cv_off,
            signature: sig,
            age: age,
            filename: filename,
        };
    }
}

/// Reproducible build hash info (`IMAGE_DEBUG_TYPE_REPRO`).
pub struct ReproInfo {
    pub hash: []const u8;
}

/// Aggregated PE Debug Directory information.
pub struct DebugData {
    pub image_debug_directory: ImageDebugDirectory;
    pub codeview_pdb70_debug_info: CodeviewPDB70DebugInfo?;
    pub codeview_pdb20_debug_info: CodeviewPDB20DebugInfo?;
    pub repro_info: ReproInfo?;
    pub ex_dll_characteristics: u32?;

    pub static fn parse(
        bytes: []const u8,
        dd: DataDirectory,
        sections: []const SectionTable,
        file_alignment: u32,
        opts: PeOptions,
    ): !DebugData {
        const dir_off = findOffset(@as(usize, dd.virtual_address), sections, file_alignment, opts) orelse return GoblinError.Malformed;
        const dir_end = try checkedAdd(dir_off, @as(usize, dd.size));
        if (dir_end > bytes.len) return GoblinError.BufferTooShort;

        let cur: usize = dir_off + 0;
        let first_dir: ImageDebugDirectory? = null;
        let pdb70: CodeviewPDB70DebugInfo? = null;
        let pdb20: CodeviewPDB20DebugInfo? = null;
        let repro: ReproInfo? = null;
        let ex_dll: u32? = null;

        while (cur + SIZEOF_IMAGE_DEBUG_DIRECTORY <= dir_end) {
            const entry = try ImageDebugDirectory.parse(bytes, *cur);
            if (first_dir == null) {
                first_dir = entry;
            }
            const data_off: usize = if (opts.resolve_rva)
                @as(usize, entry.pointer_to_raw_data)
            else
                @as(usize, entry.address_of_raw_data);
            const data_sz: usize = @as(usize, entry.size_of_data);

            if (entry.data_type == IMAGE_DEBUG_TYPE_CODEVIEW and data_sz >= 4 and data_off + data_sz <= bytes.len) {
                const sig = preadU32(bytes, data_off, LE) catch 0;
                if (sig == CODEVIEW_PDB70_MAGIC) {
                    pdb70 = CodeviewPDB70DebugInfo.parse(bytes, data_off, data_sz) catch null;
                } else if (sig == CODEVIEW_PDB20_MAGIC) {
                    pdb20 = CodeviewPDB20DebugInfo.parse(bytes, data_off, data_sz) catch null;
                }
            } else if (entry.data_type == IMAGE_DEBUG_TYPE_REPRO and data_off + data_sz <= bytes.len) {
                if (data_sz >= 4) {
                    const hash_len = preadU32(bytes, data_off, LE) catch 0;
                    if (4 + @as(usize, hash_len) <= data_sz) {
                        repro = ReproInfo{ hash: bytes[data_off + 4 .. data_off + 4 + @as(usize, hash_len)] };
                    }
                } else {
                    repro = ReproInfo{ hash: bytes[data_off .. data_off + data_sz] };
                }
            } else if (entry.data_type == IMAGE_DEBUG_TYPE_EX_DLLCHARACTERISTICS and data_sz >= 4 and data_off + 4 <= bytes.len) {
                ex_dll = preadU32(bytes, data_off, LE) catch null;
            }
        }

        if (first := first_dir) {
            return DebugData{
                image_debug_directory: first,
                codeview_pdb70_debug_info: pdb70,
                codeview_pdb20_debug_info: pdb20,
                repro_info: repro,
                ex_dll_characteristics: ex_dll,
            };
        }
        return GoblinError.Malformed;
    }
}
