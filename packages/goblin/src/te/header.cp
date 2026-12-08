// goblin/src/te/header.cp — UEFI Terse Executable (TE) Header (`EFI_TE_IMAGE_HEADER`)

import { GoblinError } from "../error.cp";
import { LE, greadU8, greadU16, greadU32, greadU64, checkedAdd } from "../container.cp";
import { DataDirectory } from "../pe/data_directories.cp";
import { machineToStr } from "../pe/header.cp";

pub const TE_MAGIC: u16 = 0x5a56; // "VZ"
pub const SIZEOF_TE_HEADER: usize = 40;

/// 40-byte UEFI Terse Executable (TE) Header (`EFI_TE_IMAGE_HEADER`).
pub struct TeHeader {
    pub signature: u16;
    pub machine: u16;
    pub number_of_sections: u8;
    pub subsystem: u8;
    pub stripped_size: u16;
    pub address_of_entry_point: u32;
    pub base_of_code: u32;
    pub image_base: u64;
    pub relocation_directory: DataDirectory;
    pub debug_directory: DataDirectory;

    pub static fn parse(bytes: []const u8): !TeHeader {
        if (bytes.len < SIZEOF_TE_HEADER) return GoblinError.BufferTooShort;
        let off: usize = 0;
        const signature = try greadU16(bytes, *off, LE);
        if (signature != TE_MAGIC) return GoblinError.BadMagic;
        const machine = try greadU16(bytes, *off, LE);
        const number_of_sections = try greadU8(bytes, *off);
        const subsystem = try greadU8(bytes, *off);
        const stripped_size = try greadU16(bytes, *off, LE);
        const entry_point = try greadU32(bytes, *off, LE);
        const base_of_code = try greadU32(bytes, *off, LE);
        const image_base = try greadU64(bytes, *off, LE);
        const reloc_dir = try DataDirectory.parse(bytes, *off);
        const debug_dir = try DataDirectory.parse(bytes, *off);
        return TeHeader{
            signature: signature,
            machine: machine,
            number_of_sections: number_of_sections,
            subsystem: subsystem,
            stripped_size: stripped_size,
            address_of_entry_point: entry_point,
            base_of_code: base_of_code,
            image_base: image_base,
            relocation_directory: reloc_dir,
            debug_directory: debug_dir,
        };
    }

    /// Computes the TE adjustment delta (`stripped_size - SIZEOF_TE_HEADER`).
    pub fn fixupDelta(): usize {
        if (@as(usize, _.stripped_size) >= SIZEOF_TE_HEADER) {
            return @as(usize, _.stripped_size) - SIZEOF_TE_HEADER;
        }
        return 0;
    }

    pub fn machineStr(): []const u8 {
        return machineToStr(_.machine);
    }
}
