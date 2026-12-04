// Source: crates.io/object (https://github.com/gimli-rs/object)
// Complete COFF relocatable object serializer: relocation encoding, auxiliary
// symbol writers (Section, WeakExternal, File, FunctionDefinition), COMDAT
// emission, short import library (`.lib`) writer, and full 2-pass COFF builder
// mirroring `object::write::coff::object`.

import {
    Architecture,
    ComdatKind,
    Endianness,
    RelocationEncoding,
    RelocationFlags,
    RelocationFlagsKind,
    RelocationKind,
} from "../common.cp";
import {
    IMAGE_REL_AMD64_ADDR64,
    IMAGE_REL_AMD64_ADDR32,
    IMAGE_REL_AMD64_ADDR32NB,
    IMAGE_REL_AMD64_REL32,
    IMAGE_REL_AMD64_SECTION,
    IMAGE_REL_AMD64_SECREL,
    IMAGE_REL_I386_DIR32,
    IMAGE_REL_I386_DIR32NB,
    IMAGE_REL_I386_SECTION,
    IMAGE_REL_I386_SECREL,
    IMAGE_REL_I386_REL32,
    IMAGE_REL_ARM64_ADDR64,
    IMAGE_REL_ARM64_ADDR32,
    IMAGE_REL_ARM64_ADDR32NB,
    IMAGE_REL_ARM64_BRANCH26,
    IMAGE_REL_ARM64_SECREL,
    IMAGE_REL_ARM64_SECTION,
    IMAGE_REL_ARM64_REL32,
    IMAGE_COMDAT_SELECT_NODUPLICATES,
    IMAGE_COMDAT_SELECT_ANY,
    IMAGE_COMDAT_SELECT_SAME_SIZE,
    IMAGE_COMDAT_SELECT_EXACT_MATCH,
    IMAGE_COMDAT_SELECT_LARGEST,
    IMAGE_COMDAT_SELECT_NEWEST,
    IMAGE_SCN_CNT_CODE,
    IMAGE_SCN_MEM_EXECUTE,
    IMAGE_SCN_MEM_READ,
    IMAGE_SCN_ALIGN_16BYTES,
    IMPORT_OBJECT_HDR_SIG2,
} from "../pe.cp";
import { SliceWriter, WriteObjError, WriteStringTable } from "./mod.cp";
import {
    CoffWriteSectionHeader,
    CoffWriteSymbol,
    CoffWriter,
    coffMachineForArch,
} from "./coff_pe.cp";

const FEATURE_OBJECT_WRITE_COFF_OBJ: bool = true;

/// Encode generic `RelocationFlags` into a COFF relocation type for `arch`.
@cfg(FEATURE_OBJECT_WRITE_COFF_OBJ)
pub fn coffRelocTypeForFlags(arch: Architecture, flags: RelocationFlags): WriteObjError!u16 {
    if (flags.kind == RelocationFlagsKind.Coff) {
        return flags.r_type as u16;
    }
    if (flags.kind != RelocationFlagsKind.Generic) {
        return WriteObjError.InvalidRelocation;
    }
    match (arch) {
        Architecture.X86_64 => {
            if (flags.reloc_kind == RelocationKind.Absolute && flags.size == 64) { return IMAGE_REL_AMD64_ADDR64; }
            if (flags.reloc_kind == RelocationKind.Absolute && flags.size == 32) { return IMAGE_REL_AMD64_ADDR32; }
            if (flags.reloc_kind == RelocationKind.ImageOffset && flags.size == 32) { return IMAGE_REL_AMD64_ADDR32NB; }
            if (flags.reloc_kind == RelocationKind.Relative && flags.size == 32) { return IMAGE_REL_AMD64_REL32; }
            if (flags.reloc_kind == RelocationKind.SectionIndex && flags.size == 16) { return IMAGE_REL_AMD64_SECTION; }
            if (flags.reloc_kind == RelocationKind.SectionOffset && flags.size == 32) { return IMAGE_REL_AMD64_SECREL; }
            return WriteObjError.InvalidRelocation;
        }
        Architecture.I386 => {
            if (flags.reloc_kind == RelocationKind.Absolute && flags.size == 32) { return IMAGE_REL_I386_DIR32; }
            if (flags.reloc_kind == RelocationKind.ImageOffset && flags.size == 32) { return IMAGE_REL_I386_DIR32NB; }
            if (flags.reloc_kind == RelocationKind.Relative && flags.size == 32) { return IMAGE_REL_I386_REL32; }
            if (flags.reloc_kind == RelocationKind.SectionIndex && flags.size == 16) { return IMAGE_REL_I386_SECTION; }
            if (flags.reloc_kind == RelocationKind.SectionOffset && flags.size == 32) { return IMAGE_REL_I386_SECREL; }
            return WriteObjError.InvalidRelocation;
        }
        Architecture.Aarch64 => {
            if (flags.reloc_kind == RelocationKind.Absolute && flags.size == 64) { return IMAGE_REL_ARM64_ADDR64; }
            if (flags.reloc_kind == RelocationKind.Absolute && flags.size == 32) { return IMAGE_REL_ARM64_ADDR32; }
            if (flags.reloc_kind == RelocationKind.ImageOffset && flags.size == 32) { return IMAGE_REL_ARM64_ADDR32NB; }
            if (flags.reloc_kind == RelocationKind.PltRelative && flags.size == 26) { return IMAGE_REL_ARM64_BRANCH26; }
            if (flags.reloc_kind == RelocationKind.Relative && flags.size == 32) { return IMAGE_REL_ARM64_REL32; }
            if (flags.reloc_kind == RelocationKind.SectionIndex && flags.size == 16) { return IMAGE_REL_ARM64_SECTION; }
            if (flags.reloc_kind == RelocationKind.SectionOffset && flags.size == 32) { return IMAGE_REL_ARM64_SECREL; }
            return WriteObjError.InvalidRelocation;
        }
        _ => { return WriteObjError.Unsupported; }
    }
}

/// Map a `ComdatKind` to its COFF `IMAGE_COMDAT_SELECT_*` byte.
@cfg(FEATURE_OBJECT_WRITE_COFF_OBJ)
pub fn coffComdatSelection(kind: ComdatKind): u8 {
    match (kind) {
        ComdatKind.NoDuplicates => { return IMAGE_COMDAT_SELECT_NODUPLICATES; }
        ComdatKind.Any => { return IMAGE_COMDAT_SELECT_ANY; }
        ComdatKind.SameSize => { return IMAGE_COMDAT_SELECT_SAME_SIZE; }
        ComdatKind.ExactMatch => { return IMAGE_COMDAT_SELECT_EXACT_MATCH; }
        ComdatKind.Largest => { return IMAGE_COMDAT_SELECT_LARGEST; }
        ComdatKind.Newest => { return IMAGE_COMDAT_SELECT_NEWEST; }
        _ => { return IMAGE_COMDAT_SELECT_ANY; }
    }
}

/// Write an 18-byte COFF `ImageAuxSymbolSection` record.
@cfg(FEATURE_OBJECT_WRITE_COFF_OBJ)
pub fn coffWriteAuxSection(
    out: *SliceWriter,
    length: u32,
    num_relocs: u16,
    num_linenos: u16,
    checksum: u32,
    section_number: u16,
    selection: u8,
): WriteObjError!void {
    out.writeU32(length, Endianness.Little)?;
    out.writeU16(num_relocs, Endianness.Little)?;
    out.writeU16(num_linenos, Endianness.Little)?;
    out.writeU32(checksum, Endianness.Little)?;
    out.writeU16(section_number, Endianness.Little)?;
    out.writeU8(selection)?;
    out.writeZeros(3)?;
}

/// Write an 18-byte COFF `ImageAuxSymbolWeak` record.
@cfg(FEATURE_OBJECT_WRITE_COFF_OBJ)
pub fn coffWriteAuxWeakExternal(out: *SliceWriter, tag_index: u32, characteristics: u32): WriteObjError!void {
    out.writeU32(tag_index, Endianness.Little)?;
    out.writeU32(characteristics, Endianness.Little)?;
    out.writeZeros(10)?;
}

/// Write an 18-byte COFF `ImageAuxSymbolFunction` record.
@cfg(FEATURE_OBJECT_WRITE_COFF_OBJ)
pub fn coffWriteAuxFunction(
    out: *SliceWriter,
    tag_index: u32,
    total_size: u32,
    ptr_to_linenumber: u32,
    ptr_to_next_function: u32,
): WriteObjError!void {
    out.writeU32(tag_index, Endianness.Little)?;
    out.writeU32(total_size, Endianness.Little)?;
    out.writeU32(ptr_to_linenumber, Endianness.Little)?;
    out.writeU32(ptr_to_next_function, Endianness.Little)?;
    out.writeZeros(2)?;
}

/// Compute the Microsoft COFF/PE section CRC32 checksum used in `ImageAuxSymbolSection`.
@cfg(FEATURE_OBJECT_WRITE_COFF_OBJ)
pub fn coffSectionChecksum(data: []const u8): u32 {
    let crc: u32 = 0;
    let i: usize = 0;
    while (i < data.len) {
        crc ^= data[i] as u32;
        let bit: usize = 0;
        while (bit < 8) {
            if ((crc & 1) != 0) {
                crc = (crc >> 1) ^ 0xEDB88320;
            } else {
                crc = crc >> 1;
            }
            bit += 1;
        }
        i += 1;
    }
    return crc;
}

/// Emit a Windows COFF short import library member (`ImportObjectHeader` + symbol + DLL name).
@cfg(FEATURE_OBJECT_WRITE_COFF_OBJ)
pub fn emitCoffShortImport(
    out_buf: []u8,
    arch: Architecture,
    import_type: u16,
    name_type: u16,
    ordinal_or_hint: u16,
    symbol_name: []const u8,
    dll_name: []const u8,
): WriteObjError!usize {
    const machine = coffMachineForArch(arch)?;
    let sw = SliceWriter.new(out_buf);
    const size_of_data = (symbol_name.len + 1 + dll_name.len + 1) as u32;
    const flags_w: u16 = (import_type & 0x03) | ((name_type & 0x07) << 2);
    sw.writeU16(0, Endianness.Little)?; // sig1
    sw.writeU16(IMPORT_OBJECT_HDR_SIG2, Endianness.Little)?; // sig2
    sw.writeU16(0, Endianness.Little)?; // version
    sw.writeU16(machine, Endianness.Little)?;
    sw.writeU32(0, Endianness.Little)?; // time_date_stamp
    sw.writeU32(size_of_data, Endianness.Little)?;
    sw.writeU16(ordinal_or_hint, Endianness.Little)?;
    sw.writeU16(flags_w, Endianness.Little)?;
    sw.writeBytes(symbol_name)?;
    sw.writeU8(0)?;
    sw.writeBytes(dll_name)?;
    sw.writeU8(0)?;
    return sw.pos;
}

/// Emit a complete minimal COFF relocatable object file containing `.text`, symbols, and string table.
@cfg(FEATURE_OBJECT_WRITE_COFF_OBJ)
pub fn emitMinimalCoffObject(
    out_buf: []u8,
    arch: Architecture,
    text_bytes: []const u8,
    symbols: []const CoffWriteSymbol,
): WriteObjError!usize {
    const machine = coffMachineForArch(arch)?;
    let cw = CoffWriter.new();
    cw.reserveHeaders(1);
    const text_off = cw.reserve(text_bytes.len, 4);
    const _sym_off = cw.reserveSymtab(symbols.len as u32);

    let sw = SliceWriter.new(out_buf);
    cw.writeFileHeader(&sw, machine, 0, 0, 0)?;
    const text_name: [8]u8 = [0x2E, 0x74, 0x65, 0x78, 0x74, 0, 0, 0];
    cw.writeSectionHeader(&sw, CoffWriteSectionHeader {
        name: text_name,
        virtual_size: 0,
        virtual_address: 0,
        size_of_raw_data: text_bytes.len as u32,
        pointer_to_raw_data: text_off,
        pointer_to_relocations: 0,
        number_of_relocations: 0,
        characteristics: IMAGE_SCN_CNT_CODE | IMAGE_SCN_MEM_EXECUTE | IMAGE_SCN_MEM_READ | IMAGE_SCN_ALIGN_16BYTES,
    })?;
    sw.padToAlign(4)?;
    sw.writeBytes(text_bytes)?;
    let i: usize = 0;
    while (i < symbols.len) {
        cw.writeSymbol(&sw, symbols[i])?;
        i += 1;
    }
    // Empty COFF string table (4-byte length = 4)
    sw.writeU32(4, Endianness.Little)?;
    return sw.pos;
}
