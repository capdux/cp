// goblin/src/pe/bigobj_import_lib.cp — COFF BigObj, Windows Import Library Short Objects, PE Checksum & Writers

import { GoblinError } from "../error.cp";
import { LE, preadU16, preadU32, greadU16, greadU32, greadSlice, pwriteU16, pwriteU32, preadCStr, checkedAdd, bytesEqual } from "../container.cp";
import { DosHeader, CoffHeader, SIZEOF_DOS_HEADER, SIZEOF_COFF_HEADER } from "./header.cp";
import { SectionTable, SIZEOF_SECTION_TABLE } from "./section_table.cp";

pub const ANON_OBJECT_HEADER_SIG1: u16 = 0x0000;
pub const ANON_OBJECT_HEADER_SIG2: u16 = 0xffff;
pub const SIZEOF_ANON_OBJECT_HEADER_BIGOBJ: usize = 56;
pub const SIZEOF_BIGOBJ_SYMBOL: usize = 20;
pub const SIZEOF_IMPORT_OBJECT_HEADER: usize = 20;

/// Microsoft COFF BigObj ClassID GUID: `{D1BAA1C7-BAEE-4ba9-AF20-FAF66AA4DCB8}`
pub const BIGOBJ_CLASS_ID: [16]u8 = [
    0xc7, 0xa1, 0xba, 0xd1, 0xee, 0xba, 0xa9, 0x4b,
    0xaf, 0x20, 0xfa, 0xf6, 0x6a, 0xa4, 0xdc, 0xb8,
];

// Import object types
pub const IMPORT_OBJECT_CODE: u16 = 0;
pub const IMPORT_OBJECT_DATA: u16 = 1;
pub const IMPORT_OBJECT_CONST: u16 = 2;

// Import object name types
pub const IMPORT_OBJECT_ORDINAL: u16 = 0;
pub const IMPORT_OBJECT_NAME: u16 = 1;
pub const IMPORT_OBJECT_NAME_NO_PREFIX: u16 = 2;
pub const IMPORT_OBJECT_NAME_UNDECORATE: u16 = 3;
pub const IMPORT_OBJECT_NAME_EXPORTAS: u16 = 4;

/// 56-byte COFF BigObj Header (`ANON_OBJECT_HEADER_BIGOBJ`) supporting > 65,535 sections.
pub struct AnonObjectHeaderBigObj {
    pub sig1: u16;
    pub sig2: u16;
    pub version: u16;
    pub machine: u16;
    pub time_date_stamp: u32;
    pub class_id: [16]u8;
    pub size_of_data: u32;
    pub flags: u32;
    pub meta_data_size: u32;
    pub meta_data_offset: u32;
    pub number_of_sections: u32;
    pub pointer_to_symbol_table: u32;
    pub number_of_symbols: u32;

    pub static fn parse(bytes: []const u8): !AnonObjectHeaderBigObj {
        if (bytes.len < SIZEOF_ANON_OBJECT_HEADER_BIGOBJ) return GoblinError.BufferTooShort;
        let off: usize = 0;
        const sig1 = try greadU16(bytes, *off, LE);
        const sig2 = try greadU16(bytes, *off, LE);
        if (sig1 != ANON_OBJECT_HEADER_SIG1 or sig2 != ANON_OBJECT_HEADER_SIG2) {
            return GoblinError.BadMagic;
        }
        const version = try greadU16(bytes, *off, LE);
        const machine = try greadU16(bytes, *off, LE);
        const time_date_stamp = try greadU32(bytes, *off, LE);
        const raw_cid = try greadSlice(bytes, *off, 16);
        let class_id: [16]u8 = [0; 16];
        @memcpy(class_id[0..16], raw_cid);
        if (!bytesEqual(class_id[0..16], BIGOBJ_CLASS_ID[0..16])) {
            return GoblinError.BadMagic;
        }
        const size_of_data = try greadU32(bytes, *off, LE);
        const flags = try greadU32(bytes, *off, LE);
        const meta_data_size = try greadU32(bytes, *off, LE);
        const meta_data_offset = try greadU32(bytes, *off, LE);
        const number_of_sections = try greadU32(bytes, *off, LE);
        const pointer_to_symbol_table = try greadU32(bytes, *off, LE);
        const number_of_symbols = try greadU32(bytes, *off, LE);
        return AnonObjectHeaderBigObj{
            sig1: sig1,
            sig2: sig2,
            version: version,
            machine: machine,
            time_date_stamp: time_date_stamp,
            class_id: class_id,
            size_of_data: size_of_data,
            flags: flags,
            meta_data_size: meta_data_size,
            meta_data_offset: meta_data_offset,
            number_of_sections: number_of_sections,
            pointer_to_symbol_table: pointer_to_symbol_table,
            number_of_symbols: number_of_symbols,
        };
    }
}

/// 20-byte COFF BigObj Symbol Table Entry (`IMAGE_SYMBOL_EX`).
pub struct BigObjSymbol {
    pub name: [8]u8;
    pub value: u32;
    pub section_number: i32;
    pub typ: u16;
    pub storage_class: u8;
    pub number_of_aux_symbols: u8;

    pub static fn parse(bytes: []const u8, offset: *usize): !BigObjSymbol {
        const end = try checkedAdd(offset.*, SIZEOF_BIGOBJ_SYMBOL);
        if (end > bytes.len) return GoblinError.BufferTooShort;
        const raw_name = try greadSlice(bytes, offset, 8);
        let name: [8]u8 = [0; 8];
        @memcpy(name[0..8], raw_name);
        const value = try greadU32(bytes, offset, LE);
        const raw_sec = try greadU32(bytes, offset, LE);
        const section_number: i32 = @bitCast(raw_sec);
        const typ = try greadU16(bytes, offset, LE);
        const sc_raw = try greadSlice(bytes, offset, 2);
        return BigObjSymbol{
            name: name,
            value: value,
            section_number: section_number,
            typ: typ,
            storage_class: sc_raw[0],
            number_of_aux_symbols: sc_raw[1],
        };
    }
}

/// Windows Short Import Library Member (`IMPORT_OBJECT_HEADER`, 20 bytes + symbol/DLL names).
pub struct ImportObjectHeader {
    pub sig1: u16;
    pub sig2: u16;
    pub version: u16;
    pub machine: u16;
    pub time_date_stamp: u32;
    pub size_of_data: u32;
    pub ordinal_or_hint: u16;
    pub type_flags: u16;
    pub symbol_name: []const u8;
    pub dll_name: []const u8;

    pub static fn parse(bytes: []const u8): !ImportObjectHeader {
        if (bytes.len < SIZEOF_IMPORT_OBJECT_HEADER) return GoblinError.BufferTooShort;
        let off: usize = 0;
        const sig1 = try greadU16(bytes, *off, LE);
        const sig2 = try greadU16(bytes, *off, LE);
        if (sig1 != ANON_OBJECT_HEADER_SIG1 or sig2 != ANON_OBJECT_HEADER_SIG2) {
            return GoblinError.BadMagic;
        }
        const version = try greadU16(bytes, *off, LE);
        const machine = try greadU16(bytes, *off, LE);
        const time_date_stamp = try greadU32(bytes, *off, LE);
        const size_of_data = try greadU32(bytes, *off, LE);
        const ordinal_or_hint = try greadU16(bytes, *off, LE);
        const type_flags = try greadU16(bytes, *off, LE);

        const sym_name = preadCStr(bytes, off) catch "";
        const dll_off = off + sym_name.len + 1;
        const dll_name = if (dll_off < bytes.len) preadCStr(bytes, dll_off) catch "" else "";

        return ImportObjectHeader{
            sig1: sig1,
            sig2: sig2,
            version: version,
            machine: machine,
            time_date_stamp: time_date_stamp,
            size_of_data: size_of_data,
            ordinal_or_hint: ordinal_or_hint,
            type_flags: type_flags,
            symbol_name: sym_name,
            dll_name: dll_name,
        };
    }

    pub fn importType(): u16 {
        return _.type_flags & 0x3;
    }

    pub fn nameType(): u16 {
        return (_.type_flags >> 2) & 0x7;
    }

    pub fn isByOrdinal(): bool {
        return _.nameType() == IMPORT_OBJECT_ORDINAL;
    }
}

/// Computes the standard Windows PE CheckSum (16-bit carry-folding sum + file length, skipping CheckSum field).
pub fn computePeChecksum(bytes: []const u8, checksum_offset: usize): u32 {
    let sum: u64 = 0;
    let i: usize = 0;
    while (i < bytes.len) {
        if (i == checksum_offset or i == checksum_offset + 2) {
            i += 2;
            continue;
        }
        const lo: u64 = @as(u64, bytes[i]);
        const hi: u64 = if (i + 1 < bytes.len) @as(u64, bytes[i + 1]) else 0;
        const word = lo | (hi << 8);
        sum += word;
        sum = (sum & 0xffff) + (sum >> 16);
        i += 2;
    }
    sum = (sum & 0xffff) + (sum >> 16);
    sum += @as(u64, bytes.len);
    return @truncate(sum);
}

/// Serializes a 64-byte `DosHeader` into `buf` at `offset`.
pub fn pwriteDosHeader(buf: []u8, offset: usize, hdr: DosHeader): !usize {
    const end = try checkedAdd(offset, SIZEOF_DOS_HEADER);
    if (end > buf.len) return GoblinError.BufferTooShort;
    try pwriteU16(buf, offset + 0, hdr.signature, LE);
    try pwriteU16(buf, offset + 2, hdr.bytes_on_last_page, LE);
    try pwriteU16(buf, offset + 4, hdr.pages_in_file, LE);
    try pwriteU16(buf, offset + 6, hdr.relocations, LE);
    try pwriteU16(buf, offset + 8, hdr.size_of_header_in_paragraphs, LE);
    try pwriteU16(buf, offset + 10, hdr.minimum_extra_paragraphs_needed, LE);
    try pwriteU16(buf, offset + 12, hdr.maximum_extra_paragraphs_needed, LE);
    try pwriteU16(buf, offset + 14, hdr.initial_relative_ss, LE);
    try pwriteU16(buf, offset + 16, hdr.initial_sp, LE);
    try pwriteU16(buf, offset + 18, hdr.checksum, LE);
    try pwriteU16(buf, offset + 20, hdr.initial_ip, LE);
    try pwriteU16(buf, offset + 22, hdr.initial_relative_cs, LE);
    try pwriteU16(buf, offset + 24, hdr.file_address_of_relocation_table, LE);
    try pwriteU16(buf, offset + 26, hdr.overlay_number, LE);
    let i: usize = 0;
    while (i < 4) {
        try pwriteU16(buf, offset + 28 + i * 2, hdr.reserved[i], LE);
        i += 1;
    }
    try pwriteU16(buf, offset + 36, hdr.oem_id, LE);
    try pwriteU16(buf, offset + 38, hdr.oem_information, LE);
    let j: usize = 0;
    while (j < 10) {
        try pwriteU16(buf, offset + 40 + j * 2, hdr.reserved2[j], LE);
        j += 1;
    }
    try pwriteU32(buf, offset + 60, hdr.pe_pointer, LE);
    return SIZEOF_DOS_HEADER;
}

/// Serializes a 20-byte `CoffHeader` into `buf` at `offset`.
pub fn pwriteCoffHeader(buf: []u8, offset: usize, hdr: CoffHeader): !usize {
    const end = try checkedAdd(offset, SIZEOF_COFF_HEADER);
    if (end > buf.len) return GoblinError.BufferTooShort;
    try pwriteU16(buf, offset + 0, hdr.machine, LE);
    try pwriteU16(buf, offset + 2, hdr.number_of_sections, LE);
    try pwriteU32(buf, offset + 4, hdr.time_date_stamp, LE);
    try pwriteU32(buf, offset + 8, hdr.pointer_to_symbol_table, LE);
    try pwriteU32(buf, offset + 12, hdr.number_of_symbols, LE);
    try pwriteU16(buf, offset + 16, hdr.size_of_optional_header, LE);
    try pwriteU16(buf, offset + 18, hdr.characteristics, LE);
    return SIZEOF_COFF_HEADER;
}

/// Serializes a 40-byte `SectionTable` entry into `buf` at `offset`.
pub fn pwriteSectionTable(buf: []u8, offset: usize, sec: SectionTable): !usize {
    const end = try checkedAdd(offset, SIZEOF_SECTION_TABLE);
    if (end > buf.len) return GoblinError.BufferTooShort;
    @memcpy(buf[offset .. offset + 8], sec.name[0..8]);
    try pwriteU32(buf, offset + 8, sec.virtual_size, LE);
    try pwriteU32(buf, offset + 12, sec.virtual_address, LE);
    try pwriteU32(buf, offset + 16, sec.size_of_raw_data, LE);
    try pwriteU32(buf, offset + 20, sec.pointer_to_raw_data, LE);
    try pwriteU32(buf, offset + 24, sec.pointer_to_relocations, LE);
    try pwriteU32(buf, offset + 28, sec.pointer_to_linenumbers, LE);
    try pwriteU16(buf, offset + 32, sec.number_of_relocations, LE);
    try pwriteU16(buf, offset + 34, sec.number_of_linenumbers, LE);
    try pwriteU32(buf, offset + 36, sec.characteristics, LE);
    return SIZEOF_SECTION_TABLE;
}
