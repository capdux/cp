// goblin/src/pe/header.cp — DOS Header, PE Signature, and COFF File Header

import { GoblinError } from "../error.cp";
import { LE, preadU16, preadU32, greadU16, greadU32, checkedAdd } from "../container.cp";
import { OptionalHeader } from "./optional_header.cp";

pub const DOS_MAGIC: u16 = 0x5a4d; // "MZ"
pub const PE_MAGIC: u32 = 0x0000_4550; // "PE\0\0"
pub const TE_MAGIC: u16 = 0x5a56; // "VZ"
pub const PE_POINTER_OFFSET: usize = 0x3c;
pub const SIZEOF_DOS_HEADER: usize = 64;
pub const SIZEOF_PE_MAGIC: usize = 4;
pub const SIZEOF_COFF_HEADER: usize = 20;

// COFF Machine Types
pub const COFF_MACHINE_UNKNOWN: u16 = 0x0000;
pub const COFF_MACHINE_ALPHA: u16 = 0x0184;
pub const COFF_MACHINE_ALPHA64: u16 = 0x0284;
pub const COFF_MACHINE_AM33: u16 = 0x01d3;
pub const COFF_MACHINE_X86_64: u16 = 0x8664;
pub const COFF_MACHINE_ARM: u16 = 0x01c0;
pub const COFF_MACHINE_ARM64: u16 = 0xaa64;
pub const COFF_MACHINE_ARM64EC: u16 = 0xa641;
pub const COFF_MACHINE_ARM64X: u16 = 0xa64e;
pub const COFF_MACHINE_ARMNT: u16 = 0x01c4;
pub const COFF_MACHINE_EBC: u16 = 0x0ebc;
pub const COFF_MACHINE_X86: u16 = 0x014c;
pub const COFF_MACHINE_IA64: u16 = 0x0200;
pub const COFF_MACHINE_LOONGARCH32: u16 = 0x6232;
pub const COFF_MACHINE_LOONGARCH64: u16 = 0x6264;
pub const COFF_MACHINE_M32R: u16 = 0x9041;
pub const COFF_MACHINE_MIPS16: u16 = 0x0266;
pub const COFF_MACHINE_MIPSFPU: u16 = 0x0366;
pub const COFF_MACHINE_MIPSFPU16: u16 = 0x0466;
pub const COFF_MACHINE_POWERPC: u16 = 0x01f0;
pub const COFF_MACHINE_POWERPCFP: u16 = 0x01f1;
pub const COFF_MACHINE_R4000: u16 = 0x0166;
pub const COFF_MACHINE_RISCV32: u16 = 0x5032;
pub const COFF_MACHINE_RISCV64: u16 = 0x5064;
pub const COFF_MACHINE_RISCV128: u16 = 0x5128;
pub const COFF_MACHINE_SH3: u16 = 0x01a2;
pub const COFF_MACHINE_SH3DSP: u16 = 0x01a3;
pub const COFF_MACHINE_SH4: u16 = 0x01a6;
pub const COFF_MACHINE_SH5: u16 = 0x01a8;
pub const COFF_MACHINE_THUMB: u16 = 0x01c2;
pub const COFF_MACHINE_WCEMIPSV2: u16 = 0x0169;

pub fn machineToStr(machine: u16): []const u8 {
    switch (machine) {
        COFF_MACHINE_UNKNOWN => return "UNKNOWN",
        COFF_MACHINE_ALPHA => return "ALPHA",
        COFF_MACHINE_ALPHA64 => return "ALPHA64",
        COFF_MACHINE_AM33 => return "AM33",
        COFF_MACHINE_X86_64 => return "X86_64",
        COFF_MACHINE_ARM => return "ARM",
        COFF_MACHINE_ARM64 => return "ARM64",
        COFF_MACHINE_ARM64EC => return "ARM64EC",
        COFF_MACHINE_ARM64X => return "ARM64X",
        COFF_MACHINE_ARMNT => return "ARMNT",
        COFF_MACHINE_EBC => return "EBC",
        COFF_MACHINE_X86 => return "X86",
        COFF_MACHINE_IA64 => return "IA64",
        COFF_MACHINE_LOONGARCH32 => return "LOONGARCH32",
        COFF_MACHINE_LOONGARCH64 => return "LOONGARCH64",
        COFF_MACHINE_M32R => return "M32R",
        COFF_MACHINE_MIPS16 => return "MIPS16",
        COFF_MACHINE_MIPSFPU => return "MIPSFPU",
        COFF_MACHINE_MIPSFPU16 => return "MIPSFPU16",
        COFF_MACHINE_POWERPC => return "POWERPC",
        COFF_MACHINE_POWERPCFP => return "POWERPCFP",
        COFF_MACHINE_R4000 => return "R4000",
        COFF_MACHINE_RISCV32 => return "RISCV32",
        COFF_MACHINE_RISCV64 => return "RISCV64",
        COFF_MACHINE_RISCV128 => return "RISCV128",
        COFF_MACHINE_SH3 => return "SH3",
        COFF_MACHINE_SH3DSP => return "SH3DSP",
        COFF_MACHINE_SH4 => return "SH4",
        COFF_MACHINE_SH5 => return "SH5",
        COFF_MACHINE_THUMB => return "THUMB",
        COFF_MACHINE_WCEMIPSV2 => return "WCEMIPSV2",
        else => return "UNKNOWN_MACHINE",
    }
}

/// MS-DOS Stub Header (`IMAGE_DOS_HEADER`, 64 bytes).
pub struct DosHeader {
    pub signature: u16;
    pub bytes_on_last_page: u16;
    pub pages_in_file: u16;
    pub relocations: u16;
    pub size_of_header_in_paragraphs: u16;
    pub minimum_extra_paragraphs_needed: u16;
    pub maximum_extra_paragraphs_needed: u16;
    pub initial_relative_ss: u16;
    pub initial_sp: u16;
    pub checksum: u16;
    pub initial_ip: u16;
    pub initial_relative_cs: u16;
    pub file_address_of_relocation_table: u16;
    pub overlay_number: u16;
    pub reserved: [4]u16;
    pub oem_id: u16;
    pub oem_information: u16;
    pub reserved2: [10]u16;
    pub pe_pointer: u32;

    pub static fn parse(bytes: []const u8): !DosHeader {
        if (bytes.len < SIZEOF_DOS_HEADER) return GoblinError.BufferTooShort;
        let off: usize = 0;
        const signature = try greadU16(bytes, *off, LE);
        if (signature != DOS_MAGIC) return GoblinError.BadMagic;
        const bytes_on_last_page = try greadU16(bytes, *off, LE);
        const pages_in_file = try greadU16(bytes, *off, LE);
        const relocations = try greadU16(bytes, *off, LE);
        const size_of_header_in_paragraphs = try greadU16(bytes, *off, LE);
        const minimum_extra_paragraphs_needed = try greadU16(bytes, *off, LE);
        const maximum_extra_paragraphs_needed = try greadU16(bytes, *off, LE);
        const initial_relative_ss = try greadU16(bytes, *off, LE);
        const initial_sp = try greadU16(bytes, *off, LE);
        const checksum = try greadU16(bytes, *off, LE);
        const initial_ip = try greadU16(bytes, *off, LE);
        const initial_relative_cs = try greadU16(bytes, *off, LE);
        const file_address_of_relocation_table = try greadU16(bytes, *off, LE);
        const overlay_number = try greadU16(bytes, *off, LE);
        let reserved: [4]u16 = [0; 4];
        let i: usize = 0;
        while (i < 4) {
            reserved[i] = try greadU16(bytes, *off, LE);
            i += 1;
        }
        const oem_id = try greadU16(bytes, *off, LE);
        const oem_information = try greadU16(bytes, *off, LE);
        let reserved2: [10]u16 = [0; 10];
        let j: usize = 0;
        while (j < 10) {
            reserved2[j] = try greadU16(bytes, *off, LE);
            j += 1;
        }
        const pe_pointer = try greadU32(bytes, *off, LE);
        return DosHeader{
            signature: signature,
            bytes_on_last_page: bytes_on_last_page,
            pages_in_file: pages_in_file,
            relocations: relocations,
            size_of_header_in_paragraphs: size_of_header_in_paragraphs,
            minimum_extra_paragraphs_needed: minimum_extra_paragraphs_needed,
            maximum_extra_paragraphs_needed: maximum_extra_paragraphs_needed,
            initial_relative_ss: initial_relative_ss,
            initial_sp: initial_sp,
            checksum: checksum,
            initial_ip: initial_ip,
            initial_relative_cs: initial_relative_cs,
            file_address_of_relocation_table: file_address_of_relocation_table,
            overlay_number: overlay_number,
            reserved: reserved,
            oem_id: oem_id,
            oem_information: oem_information,
            reserved2: reserved2,
            pe_pointer: pe_pointer,
        };
    }
}

/// COFF File Header (`IMAGE_FILE_HEADER`, 20 bytes).
pub struct CoffHeader {
    pub machine: u16;
    pub number_of_sections: u16;
    pub time_date_stamp: u32;
    pub pointer_to_symbol_table: u32;
    pub number_of_symbols: u32;
    pub size_of_optional_header: u16;
    pub characteristics: u16;

    pub static fn parse(bytes: []const u8, offset: *usize): !CoffHeader {
        const end = try checkedAdd(offset.*, SIZEOF_COFF_HEADER);
        if (end > bytes.len) return GoblinError.BufferTooShort;
        const machine = try greadU16(bytes, offset, LE);
        const number_of_sections = try greadU16(bytes, offset, LE);
        const time_date_stamp = try greadU32(bytes, offset, LE);
        const pointer_to_symbol_table = try greadU32(bytes, offset, LE);
        const number_of_symbols = try greadU32(bytes, offset, LE);
        const size_of_optional_header = try greadU16(bytes, offset, LE);
        const characteristics = try greadU16(bytes, offset, LE);
        return CoffHeader{
            machine: machine,
            number_of_sections: number_of_sections,
            time_date_stamp: time_date_stamp,
            pointer_to_symbol_table: pointer_to_symbol_table,
            number_of_symbols: number_of_symbols,
            size_of_optional_header: size_of_optional_header,
            characteristics: characteristics,
        };
    }

    pub fn machineStr(): []const u8 {
        return machineToStr(_.machine);
    }
}

/// Combined PE Header (DOS header + PE signature + COFF header + optional header).
pub struct PeHeader {
    pub dos_header: DosHeader;
    pub signature: u32;
    pub coff_header: CoffHeader;
    pub optional_header: OptionalHeader?;
    pub sections_offset: usize;

    pub static fn parse(bytes: []const u8): !PeHeader {
        const dos_header = try DosHeader.parse(bytes);
        let off: usize = @as(usize, dos_header.pe_pointer);
        if (off + SIZEOF_PE_MAGIC > bytes.len) return GoblinError.BufferTooShort;
        const signature = try greadU32(bytes, *off, LE);
        if (signature != PE_MAGIC) return GoblinError.BadMagic;
        const coff_header = try CoffHeader.parse(bytes, *off);
        const opt_start = off;
        let optional_header: OptionalHeader? = null;
        if (coff_header.size_of_optional_header > 0) {
            optional_header = try OptionalHeader.parse(bytes, *off);
        }
        const sections_offset = try checkedAdd(opt_start, @as(usize, coff_header.size_of_optional_header));
        return PeHeader{
            dos_header: dos_header,
            signature: signature,
            coff_header: coff_header,
            optional_header: optional_header,
            sections_offset: sections_offset,
        };
    }
}
