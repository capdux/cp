// goblin/src/pe/clr.cp — PE .NET / CLR 2.0 Runtime Header (`IMAGE_COR20_HEADER`)

import { GoblinError } from "../error.cp";
import { LE, greadU16, greadU32, checkedAdd } from "../container.cp";
import { DataDirectory } from "./data_directories.cp";
import { SectionTable } from "./section_table.cp";
import { PeOptions } from "./options.cp";
import { findOffset } from "./utils.cp";

pub const SIZEOF_COR20_HEADER: usize = 72;

// CLR Runtime Header Flags (COMIMAGE_FLAGS_*)
pub const COMIMAGE_FLAGS_ILONLY: u32 = 0x0000_0001;
pub const COMIMAGE_FLAGS_32BITREQUIRED: u32 = 0x0000_0002;
pub const COMIMAGE_FLAGS_IL_LIBRARY: u32 = 0x0000_0004;
pub const COMIMAGE_FLAGS_STRONGNAMESIGNED: u32 = 0x0000_0008;
pub const COMIMAGE_FLAGS_NATIVE_ENTRYPOINT: u32 = 0x0000_0010;
pub const COMIMAGE_FLAGS_TRACKDEBUGDATA: u32 = 0x0001_0000;
pub const COMIMAGE_FLAGS_32BITPREFERRED: u32 = 0x0002_0000;

/// 72-byte .NET CLR 2.0 Runtime Header (`IMAGE_COR20_HEADER`).
pub struct Cor20Header {
    pub cb: u32;
    pub major_runtime_version: u16;
    pub minor_runtime_version: u16;
    pub meta_data: DataDirectory;
    pub flags: u32;
    pub entry_point_token_or_rva: u32;
    pub resources: DataDirectory;
    pub strong_name_signature: DataDirectory;
    pub code_manager_table: DataDirectory;
    pub vtable_fixups: DataDirectory;
    pub export_address_table_jumps: DataDirectory;
    pub managed_native_header: DataDirectory;

    pub static fn parse(
        bytes: []const u8,
        dd: DataDirectory,
        sections: []const SectionTable,
        file_alignment: u32,
        opts: PeOptions,
    ): !Cor20Header {
        const dir_off = findOffset(@as(usize, dd.virtual_address), sections, file_alignment, opts) orelse return GoblinError.Malformed;
        const end = try checkedAdd(dir_off, SIZEOF_COR20_HEADER);
        if (end > bytes.len) return GoblinError.BufferTooShort;

        let off: usize = dir_off + 0;
        const cb = try greadU32(bytes, *off, LE);
        const major = try greadU16(bytes, *off, LE);
        const minor = try greadU16(bytes, *off, LE);
        const meta_data = try DataDirectory.parse(bytes, *off);
        const flags = try greadU32(bytes, *off, LE);
        const entry_point = try greadU32(bytes, *off, LE);
        const resources = try DataDirectory.parse(bytes, *off);
        const strong_name = try DataDirectory.parse(bytes, *off);
        const code_mgr = try DataDirectory.parse(bytes, *off);
        const vtable = try DataDirectory.parse(bytes, *off);
        const eat_jumps = try DataDirectory.parse(bytes, *off);
        const managed_native = try DataDirectory.parse(bytes, *off);

        return Cor20Header{
            cb: cb,
            major_runtime_version: major,
            minor_runtime_version: minor,
            meta_data: meta_data,
            flags: flags,
            entry_point_token_or_rva: entry_point,
            resources: resources,
            strong_name_signature: strong_name,
            code_manager_table: code_mgr,
            vtable_fixups: vtable,
            export_address_table_jumps: eat_jumps,
            managed_native_header: managed_native,
        };
    }

    pub fn isIlOnly(): bool {
        return (_.flags & COMIMAGE_FLAGS_ILONLY) != 0;
    }

    pub fn isStrongNameSigned(): bool {
        return (_.flags & COMIMAGE_FLAGS_STRONGNAMESIGNED) != 0;
    }

    pub fn is32BitRequired(): bool {
        return (_.flags & COMIMAGE_FLAGS_32BITREQUIRED) != 0;
    }
}
