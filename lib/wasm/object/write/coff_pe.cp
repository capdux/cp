// Source: crates.io/object (https://github.com/gimli-rs/object)
// Windows COFF and Portable Executable (PE32 / PE32+) binary writers mirroring
// `object::write::coff::{writer, object}` and `object::write::pe`.

import {
    Architecture,
    Endianness,
    SectionKindTag,
} from "../common.cp";
import {
    IMAGE_DOS_SIGNATURE,
    IMAGE_NT_SIGNATURE,
    IMAGE_NT_OPTIONAL_HDR32_MAGIC,
    IMAGE_NT_OPTIONAL_HDR64_MAGIC,
    IMAGE_FILE_MACHINE_I386,
    IMAGE_FILE_MACHINE_AMD64,
    IMAGE_FILE_MACHINE_ARM64,
    IMAGE_FILE_MACHINE_ARM64EC,
    IMAGE_FILE_MACHINE_ARMNT,
    IMAGE_FILE_MACHINE_RISCV32,
    IMAGE_FILE_MACHINE_RISCV64,
    IMAGE_SCN_CNT_CODE,
    IMAGE_SCN_CNT_INITIALIZED_DATA,
    IMAGE_SCN_CNT_UNINITIALIZED_DATA,
    IMAGE_SCN_MEM_EXECUTE,
    IMAGE_SCN_MEM_READ,
    IMAGE_SCN_MEM_WRITE,
    IMAGE_SCN_MEM_DISCARDABLE,
    IMAGE_SCN_LNK_INFO,
} from "../pe.cp";
import { alignUp } from "../read/mod.cp";
import { SliceWriter, WriteObjError, WriteSectionSpec } from "./mod.cp";

const FEATURE_OBJECT_WRITE_COFF: bool = true;
const FEATURE_OBJECT_WRITE_PE: bool = true;

/// Map an `Architecture` to a COFF/PE `IMAGE_FILE_MACHINE_*` constant.
@cfg(FEATURE_OBJECT_WRITE_COFF)
pub fn coffMachineForArch(arch: Architecture): WriteObjError!u16 {
    match (arch) {
        Architecture.I386 => { return IMAGE_FILE_MACHINE_I386; }
        Architecture.X86_64 => { return IMAGE_FILE_MACHINE_AMD64; }
        Architecture.Aarch64 => { return IMAGE_FILE_MACHINE_ARM64; }
        Architecture.Arm => { return IMAGE_FILE_MACHINE_ARMNT; }
        Architecture.Riscv32 => { return IMAGE_FILE_MACHINE_RISCV32; }
        Architecture.Riscv64 => { return IMAGE_FILE_MACHINE_RISCV64; }
        _ => { return WriteObjError.Unsupported; }
    }
}

/// Derive COFF/PE section characteristics flags from a `WriteSectionSpec`.
@cfg(FEATURE_OBJECT_WRITE_COFF)
pub fn coffSectionCharacteristics(spec: WriteSectionSpec): u32 {
    match (spec.kind.tag) {
        SectionKindTag.Text => { return IMAGE_SCN_CNT_CODE | IMAGE_SCN_MEM_EXECUTE | IMAGE_SCN_MEM_READ; }
        SectionKindTag.Data => { return IMAGE_SCN_CNT_INITIALIZED_DATA | IMAGE_SCN_MEM_READ | IMAGE_SCN_MEM_WRITE; }
        SectionKindTag.ReadOnlyData => { return IMAGE_SCN_CNT_INITIALIZED_DATA | IMAGE_SCN_MEM_READ; }
        SectionKindTag.ReadOnlyString => { return IMAGE_SCN_CNT_INITIALIZED_DATA | IMAGE_SCN_MEM_READ; }
        SectionKindTag.UninitializedData => { return IMAGE_SCN_CNT_UNINITIALIZED_DATA | IMAGE_SCN_MEM_READ | IMAGE_SCN_MEM_WRITE; }
        SectionKindTag.Debug => { return IMAGE_SCN_CNT_INITIALIZED_DATA | IMAGE_SCN_MEM_READ | IMAGE_SCN_MEM_DISCARDABLE; }
        SectionKindTag.Linker => { return IMAGE_SCN_LNK_INFO; }
        _ => { return IMAGE_SCN_CNT_INITIALIZED_DATA | IMAGE_SCN_MEM_READ; }
    }
}

/// Parameters for writing a COFF/PE `ImageSectionHeader` (40 bytes).
@cfg(FEATURE_OBJECT_WRITE_COFF)
@[derive(Clone, Copy, Debug)]
pub struct CoffWriteSectionHeader {
    /// 8-byte short name (or `/<offset>` into COFF string table).
    pub name: [8]u8,
    /// Virtual size in memory (0 for COFF objects).
    pub virtual_size: u32 = 0,
    /// Virtual address / RVA.
    pub virtual_address: u32 = 0,
    /// Size of raw data on disk.
    pub size_of_raw_data: u32 = 0,
    /// File offset of raw data.
    pub pointer_to_raw_data: u32 = 0,
    /// File offset of relocation table.
    pub pointer_to_relocations: u32 = 0,
    /// Number of relocation entries.
    pub number_of_relocations: u16 = 0,
    /// Section characteristics (`IMAGE_SCN_*`).
    pub characteristics: u32 = 0,
}

/// Parameters for writing a standard 18-byte COFF `ImageSymbol`.
@cfg(FEATURE_OBJECT_WRITE_COFF)
@[derive(Clone, Copy, Debug)]
pub struct CoffWriteSymbol {
    /// 8-byte short name (or `[0,0,0,0, off0..off3]` for string table reference).
    pub name: [8]u8,
    /// Symbol value.
    pub value: u32 = 0,
    /// 1-based section number (`0` = undefined, `-1` = absolute, `-2` = debug).
    pub section_number: i16 = 0,
    /// Type word.
    pub typ: u16 = 0,
    /// Storage class (`IMAGE_SYM_CLASS_*`).
    pub storage_class: u8 = 0,
    /// Number of auxiliary symbols.
    pub number_of_aux_symbols: u8 = 0,
}

/// Two-pass COFF binary writer (`object::write::coff::Writer`).
@cfg(FEATURE_OBJECT_WRITE_COFF)
@[derive(Clone, Copy, Debug)]
pub struct CoffWriter {
    /// Current reserved byte length.
    pub reserved_len: usize = 0,
    /// Number of sections.
    pub section_count: u16 = 0,
    /// Reserved symbol table file offset.
    pub symtab_offset: u32 = 0,
    /// Number of symbol entries.
    pub symbol_count: u32 = 0,

    /// Create a new `CoffWriter`.
    pub static fn new(): CoffWriter {
        return CoffWriter { reserved_len: 0, section_count: 0, symtab_offset: 0, symbol_count: 0 };
    }

    /// Pass 1: reserve the 20-byte COFF file header and `num_sections` 40-byte section headers.
    pub fn reserveHeaders(*_, num_sections: u16) {
        _.section_count = num_sections;
        _.reserved_len = 20 + (num_sections as usize) * 40;
    }

    /// Pass 1: reserve `size` bytes aligned to `align_to` and return the file offset.
    pub fn reserve(*_, size: usize, align_to: usize): u32 {
        const aligned = alignUp(_.reserved_len as u64, align_to as u64) as usize;
        _.reserved_len = aligned + size;
        return aligned as u32;
    }

    /// Pass 1: reserve the symbol table for `num_symbols` 18-byte entries.
    pub fn reserveSymtab(*_, num_symbols: u32): u32 {
        _.symbol_count = num_symbols;
        _.symtab_offset = _.reserve((num_symbols as usize) * 18, 1);
        return _.symtab_offset;
    }

    /// Pass 2: write the 20-byte COFF `ImageFileHeader`.
    pub fn writeFileHeader(out: *SliceWriter, machine: u16, timestamp: u32, opt_hdr_size: u16, characteristics: u16): WriteObjError!void {
        out.writeU16(machine, Endianness.Little)?;
        out.writeU16(_.section_count, Endianness.Little)?;
        out.writeU32(timestamp, Endianness.Little)?;
        out.writeU32(_.symtab_offset, Endianness.Little)?;
        out.writeU32(_.symbol_count, Endianness.Little)?;
        out.writeU16(opt_hdr_size, Endianness.Little)?;
        out.writeU16(characteristics, Endianness.Little)?;
    }

    /// Pass 2: write one 40-byte `ImageSectionHeader`.
    pub fn writeSectionHeader(out: *SliceWriter, sh: CoffWriteSectionHeader): WriteObjError!void {
        out.writeBytes(sh.name[0..8])?;
        out.writeU32(sh.virtual_size, Endianness.Little)?;
        out.writeU32(sh.virtual_address, Endianness.Little)?;
        out.writeU32(sh.size_of_raw_data, Endianness.Little)?;
        out.writeU32(sh.pointer_to_raw_data, Endianness.Little)?;
        out.writeU32(sh.pointer_to_relocations, Endianness.Little)?;
        out.writeU32(0, Endianness.Little)?;
        out.writeU16(sh.number_of_relocations, Endianness.Little)?;
        out.writeU16(0, Endianness.Little)?;
        out.writeU32(sh.characteristics, Endianness.Little)?;
    }

    /// Pass 2: write one 18-byte COFF `ImageSymbol`.
    pub fn writeSymbol(out: *SliceWriter, sym: CoffWriteSymbol): WriteObjError!void {
        out.writeBytes(sym.name[0..8])?;
        out.writeU32(sym.value, Endianness.Little)?;
        out.writeU16(sym.section_number as u16, Endianness.Little)?;
        out.writeU16(sym.typ, Endianness.Little)?;
        out.writeU8(sym.storage_class)?;
        out.writeU8(sym.number_of_aux_symbols)?;
    }

    /// Pass 2: write one 10-byte COFF `ImageRelocation`.
    pub fn writeRelocation(out: *SliceWriter, virtual_address: u32, symbol_index: u32, typ: u16): WriteObjError!void {
        out.writeU32(virtual_address, Endianness.Little)?;
        out.writeU32(symbol_index, Endianness.Little)?;
        out.writeU16(typ, Endianness.Little)?;
    }
}

/// Parameters for writing a PE32 or PE32+ optional header (`object::write::pe::NtHeaders`).
@cfg(FEATURE_OBJECT_WRITE_PE)
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct PeWriteNtHeaders {
    /// Target machine (`IMAGE_FILE_MACHINE_*`).
    pub machine: u16 = IMAGE_FILE_MACHINE_AMD64,
    /// Timestamp.
    pub time_date_stamp: u32 = 0,
    /// COFF characteristics.
    pub characteristics: u16 = 0,
    /// Major linker version.
    pub major_linker_version: u8 = 14,
    /// Minor linker version.
    pub minor_linker_version: u8 = 0,
    /// Entry point RVA.
    pub address_of_entry_point: u32 = 0,
    /// Preferred image base.
    pub image_base: u64 = 0x0000000140000000,
    /// Section alignment in memory (typically `0x1000`).
    pub section_alignment: u32 = 0x1000,
    /// File alignment on disk (typically `0x200`).
    pub file_alignment: u32 = 0x200,
    /// Subsystem (`IMAGE_SUBSYSTEM_*`).
    pub subsystem: u16 = 3,
    /// DLL characteristics.
    pub dll_characteristics: u16 = 0,
}

/// Portable Executable (PE32 / PE32+) binary writer (`object::write::pe::Writer`).
@cfg(FEATURE_OBJECT_WRITE_PE)
@[derive(Clone, Copy, Debug)]
pub struct PeWriter {
    /// True for PE32+ (64-bit), false for PE32 (32-bit).
    pub is_64: bool = true,
    /// Section alignment in memory.
    pub section_alignment: u32 = 0x1000,
    /// File alignment on disk.
    pub file_alignment: u32 = 0x200,
    /// Current file offset reservation.
    pub file_len: u32 = 0,
    /// Current virtual address reservation.
    pub virtual_len: u32 = 0,
    /// File offset of the NT headers (`e_lfanew`).
    pub nt_headers_offset: u32 = 0x40,
    /// Total header size rounded to `file_alignment`.
    pub size_of_headers: u32 = 0,

    /// Create a new `PeWriter`.
    pub static fn new(is_64: bool, section_alignment: u32, file_alignment: u32): PeWriter {
        return PeWriter {
            is_64: is_64,
            section_alignment: section_alignment,
            file_alignment: file_alignment,
            file_len: 0,
            virtual_len: 0,
            nt_headers_offset: 0x40,
            size_of_headers: 0,
        };
    }

    /// Return the optional header byte size (excluding data directories).
    pub fn optionalHeaderBaseSize(): u32 {
        if (_.is_64) { return 112; }
        return 96;
    }

    /// Pass 1: reserve DOS header, NT headers, `num_data_dirs` data directories, and `num_sections` section headers.
    pub fn reserveHeaders(*_, num_data_dirs: u32, num_sections: u16) {
        const nt_sz = 4 + 20 + _.optionalHeaderBaseSize() + num_data_dirs * 8;
        const total = _.nt_headers_offset + nt_sz + (num_sections as u32) * 40;
        _.size_of_headers = alignUp(total as u64, _.file_alignment as u64) as u32;
        _.file_len = _.size_of_headers;
        _.virtual_len = alignUp(_.size_of_headers as u64, _.section_alignment as u64) as u32;
    }

    /// Pass 2: write a minimal 64-byte DOS header pointing `e_lfanew` at `_.nt_headers_offset`.
    pub fn writeDosHeader(out: *SliceWriter): WriteObjError!void {
        out.writeU16(IMAGE_DOS_SIGNATURE, Endianness.Little)?;
        out.writeZeros(58)?;
        out.writeU32(_.nt_headers_offset, Endianness.Little)?;
    }

    /// Pass 2: write the PE NT signature, COFF header, and optional header (before data directories).
    pub fn writeNtHeaders(out: *SliceWriter, hdr: PeWriteNtHeaders, num_sections: u16, num_data_dirs: u32): WriteObjError!void {
        const opt_sz = (_.optionalHeaderBaseSize() + num_data_dirs * 8) as u16;
        out.writeU32(IMAGE_NT_SIGNATURE, Endianness.Little)?;
        out.writeU16(hdr.machine, Endianness.Little)?;
        out.writeU16(num_sections, Endianness.Little)?;
        out.writeU32(hdr.time_date_stamp, Endianness.Little)?;
        out.writeU32(0, Endianness.Little)?;
        out.writeU32(0, Endianness.Little)?;
        out.writeU16(opt_sz, Endianness.Little)?;
        out.writeU16(hdr.characteristics, Endianness.Little)?;

        out.writeU16(if (_.is_64) IMAGE_NT_OPTIONAL_HDR64_MAGIC else IMAGE_NT_OPTIONAL_HDR32_MAGIC, Endianness.Little)?;
        out.writeU8(hdr.major_linker_version)?;
        out.writeU8(hdr.minor_linker_version)?;
        out.writeU32(0, Endianness.Little)?; // size_of_code
        out.writeU32(0, Endianness.Little)?; // size_of_initialized_data
        out.writeU32(0, Endianness.Little)?; // size_of_uninitialized_data
        out.writeU32(hdr.address_of_entry_point, Endianness.Little)?;
        out.writeU32(0, Endianness.Little)?; // base_of_code
        if (_.is_64) {
            out.writeU64(hdr.image_base, Endianness.Little)?;
        } else {
            out.writeU32(0, Endianness.Little)?; // base_of_data
            out.writeU32(hdr.image_base as u32, Endianness.Little)?;
        }
        out.writeU32(hdr.section_alignment, Endianness.Little)?;
        out.writeU32(hdr.file_alignment, Endianness.Little)?;
        out.writeU16(6, Endianness.Little)?; // major_os_version
        out.writeU16(0, Endianness.Little)?; // minor_os_version
        out.writeU16(0, Endianness.Little)?; // major_image_version
        out.writeU16(0, Endianness.Little)?; // minor_image_version
        out.writeU16(6, Endianness.Little)?; // major_subsystem_version
        out.writeU16(0, Endianness.Little)?; // minor_subsystem_version
        out.writeU32(0, Endianness.Little)?; // win32_version_value
        out.writeU32(_.virtual_len, Endianness.Little)?; // size_of_image
        out.writeU32(_.size_of_headers, Endianness.Little)?; // size_of_headers
        out.writeU32(0, Endianness.Little)?; // check_sum
        out.writeU16(hdr.subsystem, Endianness.Little)?;
        out.writeU16(hdr.dll_characteristics, Endianness.Little)?;
        if (_.is_64) {
            out.writeU64(0x100000, Endianness.Little)?;
            out.writeU64(0x1000, Endianness.Little)?;
            out.writeU64(0x100000, Endianness.Little)?;
            out.writeU64(0x1000, Endianness.Little)?;
        } else {
            out.writeU32(0x100000, Endianness.Little)?;
            out.writeU32(0x1000, Endianness.Little)?;
            out.writeU32(0x100000, Endianness.Little)?;
            out.writeU32(0x1000, Endianness.Little)?;
        }
        out.writeU32(0, Endianness.Little)?; // loader_flags
        out.writeU32(num_data_dirs, Endianness.Little)?;
    }

    /// Pass 2: write one 8-byte `ImageDataDirectory` entry.
    pub fn writeDataDirectory(out: *SliceWriter, virtual_address: u32, size: u32): WriteObjError!void {
        out.writeU32(virtual_address, Endianness.Little)?;
        out.writeU32(size, Endianness.Little)?;
    }
}
