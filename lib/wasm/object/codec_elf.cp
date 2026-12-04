// Source: crates.io/object (https://github.com/gimli-rs/object)
// Safe binary decode/encode codecs for ELF format structures (part 1).

import { Endianness } from "./common.cp";
import { U16, U32, U64, I16, I32, I64, U16Bytes, U32Bytes, U64Bytes, I16Bytes, I32Bytes, I64Bytes } from "./endian.cp";
import { ReadObjError } from "./read/mod.cp";
import { SliceWriter, WriteObjError } from "./write/mod.cp";
import { ElfFileHeader32, ElfFileHeader64, ElfIdent, ElfSectionHeader32, ElfSectionHeader64, ElfCompressionHeader32, ElfCompressionHeader64, ElfSym32, ElfSym64, ElfSyminfo32, ElfSyminfo64, ElfRel32, ElfRela32, ElfRel64, ElfRela64, ElfRelr32, ElfRelr64, ElfProgramHeader32, ElfProgramHeader64, ElfDyn32, ElfDyn64, ElfVersym, ElfVerdef, ElfVerdaux, ElfVerneed, ElfVernaux, ElfNoteHeader32, ElfNoteHeader64, ElfHashHeader, ElfGnuHashHeader } from "./elf_struct.cp";

const FEATURE_OBJECT_CODEC: bool = true;

/// Decode a `ElfFileHeader32` (`40` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeElfFileHeader32(data: []const u8, off: usize, endian: Endianness): ReadObjError!ElfFileHeader32 {
    if (off + 40 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_e_ident: ElfIdent = decodeElfIdent(data, pos, endian)?;
    pos += 16;
    const f_e_type_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_e_type: U16 = U16 { bytes: f_e_type_b };
    pos += 2;
    const f_e_machine_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_e_machine: U16 = U16 { bytes: f_e_machine_b };
    pos += 2;
    const f_e_version_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_e_version: U32 = U32 { bytes: f_e_version_b };
    pos += 4;
    const f_e_entry_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_e_entry: U32 = U32 { bytes: f_e_entry_b };
    pos += 4;
    const f_e_phoff_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_e_phoff: U32 = U32 { bytes: f_e_phoff_b };
    pos += 4;
    const f_e_shoff_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_e_shoff: U32 = U32 { bytes: f_e_shoff_b };
    pos += 4;
    const f_e_flags_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_e_flags: U32 = U32 { bytes: f_e_flags_b };
    pos += 4;
    const f_e_ehsize_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_e_ehsize: U16 = U16 { bytes: f_e_ehsize_b };
    pos += 2;
    const f_e_phentsize_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_e_phentsize: U16 = U16 { bytes: f_e_phentsize_b };
    pos += 2;
    const f_e_phnum_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_e_phnum: U16 = U16 { bytes: f_e_phnum_b };
    pos += 2;
    const f_e_shentsize_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_e_shentsize: U16 = U16 { bytes: f_e_shentsize_b };
    pos += 2;
    const f_e_shnum_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_e_shnum: U16 = U16 { bytes: f_e_shnum_b };
    pos += 2;
    const f_e_shstrndx_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_e_shstrndx: U16 = U16 { bytes: f_e_shstrndx_b };
    pos += 2;
    return ElfFileHeader32 {
        e_ident: f_e_ident,
        e_type: f_e_type,
        e_machine: f_e_machine,
        e_version: f_e_version,
        e_entry: f_e_entry,
        e_phoff: f_e_phoff,
        e_shoff: f_e_shoff,
        e_flags: f_e_flags,
        e_ehsize: f_e_ehsize,
        e_phentsize: f_e_phentsize,
        e_phnum: f_e_phnum,
        e_shentsize: f_e_shentsize,
        e_shnum: f_e_shnum,
        e_shstrndx: f_e_shstrndx,
    };
}

/// Encode a `ElfFileHeader32` (`40` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeElfFileHeader32(out: *SliceWriter, v: ElfFileHeader32, endian: Endianness): WriteObjError!void {
    const _e = endian;
    encodeElfIdent(out, v.e_ident, endian)?;
    out.writeBytes(v.e_type.bytes[0..2])?;
    out.writeBytes(v.e_machine.bytes[0..2])?;
    out.writeBytes(v.e_version.bytes[0..4])?;
    out.writeBytes(v.e_entry.bytes[0..4])?;
    out.writeBytes(v.e_phoff.bytes[0..4])?;
    out.writeBytes(v.e_shoff.bytes[0..4])?;
    out.writeBytes(v.e_flags.bytes[0..4])?;
    out.writeBytes(v.e_ehsize.bytes[0..2])?;
    out.writeBytes(v.e_phentsize.bytes[0..2])?;
    out.writeBytes(v.e_phnum.bytes[0..2])?;
    out.writeBytes(v.e_shentsize.bytes[0..2])?;
    out.writeBytes(v.e_shnum.bytes[0..2])?;
    out.writeBytes(v.e_shstrndx.bytes[0..2])?;
}

/// Decode a `ElfFileHeader64` (`52` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeElfFileHeader64(data: []const u8, off: usize, endian: Endianness): ReadObjError!ElfFileHeader64 {
    if (off + 52 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_e_ident: ElfIdent = decodeElfIdent(data, pos, endian)?;
    pos += 16;
    const f_e_type_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_e_type: U16 = U16 { bytes: f_e_type_b };
    pos += 2;
    const f_e_machine_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_e_machine: U16 = U16 { bytes: f_e_machine_b };
    pos += 2;
    const f_e_version_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_e_version: U32 = U32 { bytes: f_e_version_b };
    pos += 4;
    const f_e_entry_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_e_entry: U64 = U64 { bytes: f_e_entry_b };
    pos += 8;
    const f_e_phoff_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_e_phoff: U64 = U64 { bytes: f_e_phoff_b };
    pos += 8;
    const f_e_shoff_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_e_shoff: U64 = U64 { bytes: f_e_shoff_b };
    pos += 8;
    const f_e_flags_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_e_flags: U32 = U32 { bytes: f_e_flags_b };
    pos += 4;
    const f_e_ehsize_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_e_ehsize: U16 = U16 { bytes: f_e_ehsize_b };
    pos += 2;
    const f_e_phentsize_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_e_phentsize: U16 = U16 { bytes: f_e_phentsize_b };
    pos += 2;
    const f_e_phnum_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_e_phnum: U16 = U16 { bytes: f_e_phnum_b };
    pos += 2;
    const f_e_shentsize_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_e_shentsize: U16 = U16 { bytes: f_e_shentsize_b };
    pos += 2;
    const f_e_shnum_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_e_shnum: U16 = U16 { bytes: f_e_shnum_b };
    pos += 2;
    const f_e_shstrndx_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_e_shstrndx: U16 = U16 { bytes: f_e_shstrndx_b };
    pos += 2;
    return ElfFileHeader64 {
        e_ident: f_e_ident,
        e_type: f_e_type,
        e_machine: f_e_machine,
        e_version: f_e_version,
        e_entry: f_e_entry,
        e_phoff: f_e_phoff,
        e_shoff: f_e_shoff,
        e_flags: f_e_flags,
        e_ehsize: f_e_ehsize,
        e_phentsize: f_e_phentsize,
        e_phnum: f_e_phnum,
        e_shentsize: f_e_shentsize,
        e_shnum: f_e_shnum,
        e_shstrndx: f_e_shstrndx,
    };
}

/// Encode a `ElfFileHeader64` (`52` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeElfFileHeader64(out: *SliceWriter, v: ElfFileHeader64, endian: Endianness): WriteObjError!void {
    const _e = endian;
    encodeElfIdent(out, v.e_ident, endian)?;
    out.writeBytes(v.e_type.bytes[0..2])?;
    out.writeBytes(v.e_machine.bytes[0..2])?;
    out.writeBytes(v.e_version.bytes[0..4])?;
    out.writeBytes(v.e_entry.bytes[0..8])?;
    out.writeBytes(v.e_phoff.bytes[0..8])?;
    out.writeBytes(v.e_shoff.bytes[0..8])?;
    out.writeBytes(v.e_flags.bytes[0..4])?;
    out.writeBytes(v.e_ehsize.bytes[0..2])?;
    out.writeBytes(v.e_phentsize.bytes[0..2])?;
    out.writeBytes(v.e_phnum.bytes[0..2])?;
    out.writeBytes(v.e_shentsize.bytes[0..2])?;
    out.writeBytes(v.e_shnum.bytes[0..2])?;
    out.writeBytes(v.e_shstrndx.bytes[0..2])?;
}

/// Decode a `ElfIdent` (`16` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeElfIdent(data: []const u8, off: usize, endian: Endianness): ReadObjError!ElfIdent {
    if (off + 16 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    let f_magic: [4]u8 = [0; 4];
    let f_magic_i: usize = 0;
    while (f_magic_i < 4) {
        f_magic[f_magic_i] = data[pos + f_magic_i];
        f_magic_i += 1;
    }
    pos += 4;
    const f_class_: u8 = data[pos];
    pos += 1;
    const f_data: u8 = data[pos];
    pos += 1;
    const f_version: u8 = data[pos];
    pos += 1;
    const f_os_abi: u8 = data[pos];
    pos += 1;
    const f_abi_version: u8 = data[pos];
    pos += 1;
    let f_padding: [7]u8 = [0; 7];
    let f_padding_i: usize = 0;
    while (f_padding_i < 7) {
        f_padding[f_padding_i] = data[pos + f_padding_i];
        f_padding_i += 1;
    }
    pos += 7;
    return ElfIdent {
        magic: f_magic,
        class_: f_class_,
        data: f_data,
        version: f_version,
        os_abi: f_os_abi,
        abi_version: f_abi_version,
        padding: f_padding,
    };
}

/// Encode a `ElfIdent` (`16` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeElfIdent(out: *SliceWriter, v: ElfIdent, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.magic[0..4])?;
    out.writeU8(v.class_)?;
    out.writeU8(v.data)?;
    out.writeU8(v.version)?;
    out.writeU8(v.os_abi)?;
    out.writeU8(v.abi_version)?;
    out.writeBytes(v.padding[0..7])?;
}

/// Decode a `ElfSectionHeader32` (`40` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeElfSectionHeader32(data: []const u8, off: usize, endian: Endianness): ReadObjError!ElfSectionHeader32 {
    if (off + 40 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_sh_name_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_sh_name: U32 = U32 { bytes: f_sh_name_b };
    pos += 4;
    const f_sh_type_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_sh_type: U32 = U32 { bytes: f_sh_type_b };
    pos += 4;
    const f_sh_flags_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_sh_flags: U32 = U32 { bytes: f_sh_flags_b };
    pos += 4;
    const f_sh_addr_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_sh_addr: U32 = U32 { bytes: f_sh_addr_b };
    pos += 4;
    const f_sh_offset_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_sh_offset: U32 = U32 { bytes: f_sh_offset_b };
    pos += 4;
    const f_sh_size_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_sh_size: U32 = U32 { bytes: f_sh_size_b };
    pos += 4;
    const f_sh_link_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_sh_link: U32 = U32 { bytes: f_sh_link_b };
    pos += 4;
    const f_sh_info_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_sh_info: U32 = U32 { bytes: f_sh_info_b };
    pos += 4;
    const f_sh_addralign_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_sh_addralign: U32 = U32 { bytes: f_sh_addralign_b };
    pos += 4;
    const f_sh_entsize_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_sh_entsize: U32 = U32 { bytes: f_sh_entsize_b };
    pos += 4;
    return ElfSectionHeader32 {
        sh_name: f_sh_name,
        sh_type: f_sh_type,
        sh_flags: f_sh_flags,
        sh_addr: f_sh_addr,
        sh_offset: f_sh_offset,
        sh_size: f_sh_size,
        sh_link: f_sh_link,
        sh_info: f_sh_info,
        sh_addralign: f_sh_addralign,
        sh_entsize: f_sh_entsize,
    };
}

/// Encode a `ElfSectionHeader32` (`40` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeElfSectionHeader32(out: *SliceWriter, v: ElfSectionHeader32, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.sh_name.bytes[0..4])?;
    out.writeBytes(v.sh_type.bytes[0..4])?;
    out.writeBytes(v.sh_flags.bytes[0..4])?;
    out.writeBytes(v.sh_addr.bytes[0..4])?;
    out.writeBytes(v.sh_offset.bytes[0..4])?;
    out.writeBytes(v.sh_size.bytes[0..4])?;
    out.writeBytes(v.sh_link.bytes[0..4])?;
    out.writeBytes(v.sh_info.bytes[0..4])?;
    out.writeBytes(v.sh_addralign.bytes[0..4])?;
    out.writeBytes(v.sh_entsize.bytes[0..4])?;
}

/// Decode a `ElfSectionHeader64` (`64` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeElfSectionHeader64(data: []const u8, off: usize, endian: Endianness): ReadObjError!ElfSectionHeader64 {
    if (off + 64 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_sh_name_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_sh_name: U32 = U32 { bytes: f_sh_name_b };
    pos += 4;
    const f_sh_type_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_sh_type: U32 = U32 { bytes: f_sh_type_b };
    pos += 4;
    const f_sh_flags_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_sh_flags: U64 = U64 { bytes: f_sh_flags_b };
    pos += 8;
    const f_sh_addr_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_sh_addr: U64 = U64 { bytes: f_sh_addr_b };
    pos += 8;
    const f_sh_offset_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_sh_offset: U64 = U64 { bytes: f_sh_offset_b };
    pos += 8;
    const f_sh_size_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_sh_size: U64 = U64 { bytes: f_sh_size_b };
    pos += 8;
    const f_sh_link_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_sh_link: U32 = U32 { bytes: f_sh_link_b };
    pos += 4;
    const f_sh_info_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_sh_info: U32 = U32 { bytes: f_sh_info_b };
    pos += 4;
    const f_sh_addralign_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_sh_addralign: U64 = U64 { bytes: f_sh_addralign_b };
    pos += 8;
    const f_sh_entsize_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_sh_entsize: U64 = U64 { bytes: f_sh_entsize_b };
    pos += 8;
    return ElfSectionHeader64 {
        sh_name: f_sh_name,
        sh_type: f_sh_type,
        sh_flags: f_sh_flags,
        sh_addr: f_sh_addr,
        sh_offset: f_sh_offset,
        sh_size: f_sh_size,
        sh_link: f_sh_link,
        sh_info: f_sh_info,
        sh_addralign: f_sh_addralign,
        sh_entsize: f_sh_entsize,
    };
}

/// Encode a `ElfSectionHeader64` (`64` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeElfSectionHeader64(out: *SliceWriter, v: ElfSectionHeader64, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.sh_name.bytes[0..4])?;
    out.writeBytes(v.sh_type.bytes[0..4])?;
    out.writeBytes(v.sh_flags.bytes[0..8])?;
    out.writeBytes(v.sh_addr.bytes[0..8])?;
    out.writeBytes(v.sh_offset.bytes[0..8])?;
    out.writeBytes(v.sh_size.bytes[0..8])?;
    out.writeBytes(v.sh_link.bytes[0..4])?;
    out.writeBytes(v.sh_info.bytes[0..4])?;
    out.writeBytes(v.sh_addralign.bytes[0..8])?;
    out.writeBytes(v.sh_entsize.bytes[0..8])?;
}

/// Decode a `ElfCompressionHeader32` (`12` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeElfCompressionHeader32(data: []const u8, off: usize, endian: Endianness): ReadObjError!ElfCompressionHeader32 {
    if (off + 12 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_ch_type_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_ch_type: U32Bytes = U32Bytes { bytes: f_ch_type_b };
    pos += 4;
    const f_ch_size_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_ch_size: U32Bytes = U32Bytes { bytes: f_ch_size_b };
    pos += 4;
    const f_ch_addralign_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_ch_addralign: U32Bytes = U32Bytes { bytes: f_ch_addralign_b };
    pos += 4;
    return ElfCompressionHeader32 {
        ch_type: f_ch_type,
        ch_size: f_ch_size,
        ch_addralign: f_ch_addralign,
    };
}

/// Encode a `ElfCompressionHeader32` (`12` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeElfCompressionHeader32(out: *SliceWriter, v: ElfCompressionHeader32, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.ch_type.bytes[0..4])?;
    out.writeBytes(v.ch_size.bytes[0..4])?;
    out.writeBytes(v.ch_addralign.bytes[0..4])?;
}

/// Decode a `ElfCompressionHeader64` (`24` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeElfCompressionHeader64(data: []const u8, off: usize, endian: Endianness): ReadObjError!ElfCompressionHeader64 {
    if (off + 24 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_ch_type_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_ch_type: U32Bytes = U32Bytes { bytes: f_ch_type_b };
    pos += 4;
    const f_ch_reserved_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_ch_reserved: U32Bytes = U32Bytes { bytes: f_ch_reserved_b };
    pos += 4;
    const f_ch_size_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_ch_size: U64Bytes = U64Bytes { bytes: f_ch_size_b };
    pos += 8;
    const f_ch_addralign_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_ch_addralign: U64Bytes = U64Bytes { bytes: f_ch_addralign_b };
    pos += 8;
    return ElfCompressionHeader64 {
        ch_type: f_ch_type,
        ch_reserved: f_ch_reserved,
        ch_size: f_ch_size,
        ch_addralign: f_ch_addralign,
    };
}

/// Encode a `ElfCompressionHeader64` (`24` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeElfCompressionHeader64(out: *SliceWriter, v: ElfCompressionHeader64, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.ch_type.bytes[0..4])?;
    out.writeBytes(v.ch_reserved.bytes[0..4])?;
    out.writeBytes(v.ch_size.bytes[0..8])?;
    out.writeBytes(v.ch_addralign.bytes[0..8])?;
}

/// Decode a `ElfSym32` (`16` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeElfSym32(data: []const u8, off: usize, endian: Endianness): ReadObjError!ElfSym32 {
    if (off + 16 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_st_name_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_st_name: U32 = U32 { bytes: f_st_name_b };
    pos += 4;
    const f_st_value_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_st_value: U32 = U32 { bytes: f_st_value_b };
    pos += 4;
    const f_st_size_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_st_size: U32 = U32 { bytes: f_st_size_b };
    pos += 4;
    const f_st_info: u8 = data[pos];
    pos += 1;
    const f_st_other: u8 = data[pos];
    pos += 1;
    const f_st_shndx_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_st_shndx: U16 = U16 { bytes: f_st_shndx_b };
    pos += 2;
    return ElfSym32 {
        st_name: f_st_name,
        st_value: f_st_value,
        st_size: f_st_size,
        st_info: f_st_info,
        st_other: f_st_other,
        st_shndx: f_st_shndx,
    };
}

/// Encode a `ElfSym32` (`16` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeElfSym32(out: *SliceWriter, v: ElfSym32, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.st_name.bytes[0..4])?;
    out.writeBytes(v.st_value.bytes[0..4])?;
    out.writeBytes(v.st_size.bytes[0..4])?;
    out.writeU8(v.st_info)?;
    out.writeU8(v.st_other)?;
    out.writeBytes(v.st_shndx.bytes[0..2])?;
}

/// Decode a `ElfSym64` (`24` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeElfSym64(data: []const u8, off: usize, endian: Endianness): ReadObjError!ElfSym64 {
    if (off + 24 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_st_name_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_st_name: U32 = U32 { bytes: f_st_name_b };
    pos += 4;
    const f_st_info: u8 = data[pos];
    pos += 1;
    const f_st_other: u8 = data[pos];
    pos += 1;
    const f_st_shndx_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_st_shndx: U16 = U16 { bytes: f_st_shndx_b };
    pos += 2;
    const f_st_value_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_st_value: U64 = U64 { bytes: f_st_value_b };
    pos += 8;
    const f_st_size_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_st_size: U64 = U64 { bytes: f_st_size_b };
    pos += 8;
    return ElfSym64 {
        st_name: f_st_name,
        st_info: f_st_info,
        st_other: f_st_other,
        st_shndx: f_st_shndx,
        st_value: f_st_value,
        st_size: f_st_size,
    };
}

/// Encode a `ElfSym64` (`24` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeElfSym64(out: *SliceWriter, v: ElfSym64, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.st_name.bytes[0..4])?;
    out.writeU8(v.st_info)?;
    out.writeU8(v.st_other)?;
    out.writeBytes(v.st_shndx.bytes[0..2])?;
    out.writeBytes(v.st_value.bytes[0..8])?;
    out.writeBytes(v.st_size.bytes[0..8])?;
}

/// Decode a `ElfSyminfo32` (`4` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeElfSyminfo32(data: []const u8, off: usize, endian: Endianness): ReadObjError!ElfSyminfo32 {
    if (off + 4 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_si_boundto_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_si_boundto: U16 = U16 { bytes: f_si_boundto_b };
    pos += 2;
    const f_si_flags_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_si_flags: U16 = U16 { bytes: f_si_flags_b };
    pos += 2;
    return ElfSyminfo32 {
        si_boundto: f_si_boundto,
        si_flags: f_si_flags,
    };
}

/// Encode a `ElfSyminfo32` (`4` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeElfSyminfo32(out: *SliceWriter, v: ElfSyminfo32, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.si_boundto.bytes[0..2])?;
    out.writeBytes(v.si_flags.bytes[0..2])?;
}

/// Decode a `ElfSyminfo64` (`4` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeElfSyminfo64(data: []const u8, off: usize, endian: Endianness): ReadObjError!ElfSyminfo64 {
    if (off + 4 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_si_boundto_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_si_boundto: U16 = U16 { bytes: f_si_boundto_b };
    pos += 2;
    const f_si_flags_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_si_flags: U16 = U16 { bytes: f_si_flags_b };
    pos += 2;
    return ElfSyminfo64 {
        si_boundto: f_si_boundto,
        si_flags: f_si_flags,
    };
}

/// Encode a `ElfSyminfo64` (`4` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeElfSyminfo64(out: *SliceWriter, v: ElfSyminfo64, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.si_boundto.bytes[0..2])?;
    out.writeBytes(v.si_flags.bytes[0..2])?;
}

/// Decode a `ElfRel32` (`8` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeElfRel32(data: []const u8, off: usize, endian: Endianness): ReadObjError!ElfRel32 {
    if (off + 8 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_r_offset_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_r_offset: U32 = U32 { bytes: f_r_offset_b };
    pos += 4;
    const f_r_info_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_r_info: U32 = U32 { bytes: f_r_info_b };
    pos += 4;
    return ElfRel32 {
        r_offset: f_r_offset,
        r_info: f_r_info,
    };
}

/// Encode a `ElfRel32` (`8` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeElfRel32(out: *SliceWriter, v: ElfRel32, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.r_offset.bytes[0..4])?;
    out.writeBytes(v.r_info.bytes[0..4])?;
}

/// Decode a `ElfRela32` (`12` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeElfRela32(data: []const u8, off: usize, endian: Endianness): ReadObjError!ElfRela32 {
    if (off + 12 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_r_offset_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_r_offset: U32 = U32 { bytes: f_r_offset_b };
    pos += 4;
    const f_r_info_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_r_info: U32 = U32 { bytes: f_r_info_b };
    pos += 4;
    const f_r_addend_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_r_addend: I32 = I32 { bytes: f_r_addend_b };
    pos += 4;
    return ElfRela32 {
        r_offset: f_r_offset,
        r_info: f_r_info,
        r_addend: f_r_addend,
    };
}

/// Encode a `ElfRela32` (`12` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeElfRela32(out: *SliceWriter, v: ElfRela32, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.r_offset.bytes[0..4])?;
    out.writeBytes(v.r_info.bytes[0..4])?;
    out.writeBytes(v.r_addend.bytes[0..4])?;
}

/// Decode a `ElfRel64` (`16` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeElfRel64(data: []const u8, off: usize, endian: Endianness): ReadObjError!ElfRel64 {
    if (off + 16 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_r_offset_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_r_offset: U64 = U64 { bytes: f_r_offset_b };
    pos += 8;
    const f_r_info_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_r_info: U64 = U64 { bytes: f_r_info_b };
    pos += 8;
    return ElfRel64 {
        r_offset: f_r_offset,
        r_info: f_r_info,
    };
}

/// Encode a `ElfRel64` (`16` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeElfRel64(out: *SliceWriter, v: ElfRel64, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.r_offset.bytes[0..8])?;
    out.writeBytes(v.r_info.bytes[0..8])?;
}

/// Decode a `ElfRela64` (`24` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeElfRela64(data: []const u8, off: usize, endian: Endianness): ReadObjError!ElfRela64 {
    if (off + 24 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_r_offset_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_r_offset: U64 = U64 { bytes: f_r_offset_b };
    pos += 8;
    const f_r_info_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_r_info: U64 = U64 { bytes: f_r_info_b };
    pos += 8;
    const f_r_addend_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_r_addend: I64 = I64 { bytes: f_r_addend_b };
    pos += 8;
    return ElfRela64 {
        r_offset: f_r_offset,
        r_info: f_r_info,
        r_addend: f_r_addend,
    };
}

/// Encode a `ElfRela64` (`24` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeElfRela64(out: *SliceWriter, v: ElfRela64, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.r_offset.bytes[0..8])?;
    out.writeBytes(v.r_info.bytes[0..8])?;
    out.writeBytes(v.r_addend.bytes[0..8])?;
}

/// Decode a `ElfRelr32` (`4` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeElfRelr32(data: []const u8, off: usize, endian: Endianness): ReadObjError!ElfRelr32 {
    if (off + 4 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_value_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_value: U32 = U32 { bytes: f_value_b };
    pos += 4;
    return ElfRelr32 {
        value: f_value,
    };
}

/// Encode a `ElfRelr32` (`4` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeElfRelr32(out: *SliceWriter, v: ElfRelr32, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.value.bytes[0..4])?;
}

/// Decode a `ElfRelr64` (`8` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeElfRelr64(data: []const u8, off: usize, endian: Endianness): ReadObjError!ElfRelr64 {
    if (off + 8 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_value_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_value: U64 = U64 { bytes: f_value_b };
    pos += 8;
    return ElfRelr64 {
        value: f_value,
    };
}

/// Encode a `ElfRelr64` (`8` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeElfRelr64(out: *SliceWriter, v: ElfRelr64, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.value.bytes[0..8])?;
}

/// Decode a `ElfProgramHeader32` (`32` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeElfProgramHeader32(data: []const u8, off: usize, endian: Endianness): ReadObjError!ElfProgramHeader32 {
    if (off + 32 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_p_type_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_p_type: U32 = U32 { bytes: f_p_type_b };
    pos += 4;
    const f_p_offset_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_p_offset: U32 = U32 { bytes: f_p_offset_b };
    pos += 4;
    const f_p_vaddr_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_p_vaddr: U32 = U32 { bytes: f_p_vaddr_b };
    pos += 4;
    const f_p_paddr_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_p_paddr: U32 = U32 { bytes: f_p_paddr_b };
    pos += 4;
    const f_p_filesz_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_p_filesz: U32 = U32 { bytes: f_p_filesz_b };
    pos += 4;
    const f_p_memsz_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_p_memsz: U32 = U32 { bytes: f_p_memsz_b };
    pos += 4;
    const f_p_flags_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_p_flags: U32 = U32 { bytes: f_p_flags_b };
    pos += 4;
    const f_p_align_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_p_align: U32 = U32 { bytes: f_p_align_b };
    pos += 4;
    return ElfProgramHeader32 {
        p_type: f_p_type,
        p_offset: f_p_offset,
        p_vaddr: f_p_vaddr,
        p_paddr: f_p_paddr,
        p_filesz: f_p_filesz,
        p_memsz: f_p_memsz,
        p_flags: f_p_flags,
        p_align: f_p_align,
    };
}

/// Encode a `ElfProgramHeader32` (`32` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeElfProgramHeader32(out: *SliceWriter, v: ElfProgramHeader32, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.p_type.bytes[0..4])?;
    out.writeBytes(v.p_offset.bytes[0..4])?;
    out.writeBytes(v.p_vaddr.bytes[0..4])?;
    out.writeBytes(v.p_paddr.bytes[0..4])?;
    out.writeBytes(v.p_filesz.bytes[0..4])?;
    out.writeBytes(v.p_memsz.bytes[0..4])?;
    out.writeBytes(v.p_flags.bytes[0..4])?;
    out.writeBytes(v.p_align.bytes[0..4])?;
}

/// Decode a `ElfProgramHeader64` (`56` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeElfProgramHeader64(data: []const u8, off: usize, endian: Endianness): ReadObjError!ElfProgramHeader64 {
    if (off + 56 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_p_type_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_p_type: U32 = U32 { bytes: f_p_type_b };
    pos += 4;
    const f_p_flags_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_p_flags: U32 = U32 { bytes: f_p_flags_b };
    pos += 4;
    const f_p_offset_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_p_offset: U64 = U64 { bytes: f_p_offset_b };
    pos += 8;
    const f_p_vaddr_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_p_vaddr: U64 = U64 { bytes: f_p_vaddr_b };
    pos += 8;
    const f_p_paddr_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_p_paddr: U64 = U64 { bytes: f_p_paddr_b };
    pos += 8;
    const f_p_filesz_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_p_filesz: U64 = U64 { bytes: f_p_filesz_b };
    pos += 8;
    const f_p_memsz_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_p_memsz: U64 = U64 { bytes: f_p_memsz_b };
    pos += 8;
    const f_p_align_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_p_align: U64 = U64 { bytes: f_p_align_b };
    pos += 8;
    return ElfProgramHeader64 {
        p_type: f_p_type,
        p_flags: f_p_flags,
        p_offset: f_p_offset,
        p_vaddr: f_p_vaddr,
        p_paddr: f_p_paddr,
        p_filesz: f_p_filesz,
        p_memsz: f_p_memsz,
        p_align: f_p_align,
    };
}

/// Encode a `ElfProgramHeader64` (`56` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeElfProgramHeader64(out: *SliceWriter, v: ElfProgramHeader64, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.p_type.bytes[0..4])?;
    out.writeBytes(v.p_flags.bytes[0..4])?;
    out.writeBytes(v.p_offset.bytes[0..8])?;
    out.writeBytes(v.p_vaddr.bytes[0..8])?;
    out.writeBytes(v.p_paddr.bytes[0..8])?;
    out.writeBytes(v.p_filesz.bytes[0..8])?;
    out.writeBytes(v.p_memsz.bytes[0..8])?;
    out.writeBytes(v.p_align.bytes[0..8])?;
}

/// Decode a `ElfDyn32` (`8` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeElfDyn32(data: []const u8, off: usize, endian: Endianness): ReadObjError!ElfDyn32 {
    if (off + 8 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_d_tag_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_d_tag: U32 = U32 { bytes: f_d_tag_b };
    pos += 4;
    const f_d_val_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_d_val: U32 = U32 { bytes: f_d_val_b };
    pos += 4;
    return ElfDyn32 {
        d_tag: f_d_tag,
        d_val: f_d_val,
    };
}

/// Encode a `ElfDyn32` (`8` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeElfDyn32(out: *SliceWriter, v: ElfDyn32, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.d_tag.bytes[0..4])?;
    out.writeBytes(v.d_val.bytes[0..4])?;
}

/// Decode a `ElfDyn64` (`16` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeElfDyn64(data: []const u8, off: usize, endian: Endianness): ReadObjError!ElfDyn64 {
    if (off + 16 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_d_tag_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_d_tag: U64 = U64 { bytes: f_d_tag_b };
    pos += 8;
    const f_d_val_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_d_val: U64 = U64 { bytes: f_d_val_b };
    pos += 8;
    return ElfDyn64 {
        d_tag: f_d_tag,
        d_val: f_d_val,
    };
}

/// Encode a `ElfDyn64` (`16` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeElfDyn64(out: *SliceWriter, v: ElfDyn64, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.d_tag.bytes[0..8])?;
    out.writeBytes(v.d_val.bytes[0..8])?;
}

/// Decode a `ElfVersym` (`2` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeElfVersym(data: []const u8, off: usize, endian: Endianness): ReadObjError!ElfVersym {
    if (off + 2 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_value_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_value: U16 = U16 { bytes: f_value_b };
    pos += 2;
    return ElfVersym {
        value: f_value,
    };
}

/// Encode a `ElfVersym` (`2` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeElfVersym(out: *SliceWriter, v: ElfVersym, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.value.bytes[0..2])?;
}

/// Decode a `ElfVerdef` (`20` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeElfVerdef(data: []const u8, off: usize, endian: Endianness): ReadObjError!ElfVerdef {
    if (off + 20 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_vd_version_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_vd_version: U16 = U16 { bytes: f_vd_version_b };
    pos += 2;
    const f_vd_flags_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_vd_flags: U16 = U16 { bytes: f_vd_flags_b };
    pos += 2;
    const f_vd_ndx_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_vd_ndx: U16 = U16 { bytes: f_vd_ndx_b };
    pos += 2;
    const f_vd_cnt_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_vd_cnt: U16 = U16 { bytes: f_vd_cnt_b };
    pos += 2;
    const f_vd_hash_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_vd_hash: U32 = U32 { bytes: f_vd_hash_b };
    pos += 4;
    const f_vd_aux_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_vd_aux: U32 = U32 { bytes: f_vd_aux_b };
    pos += 4;
    const f_vd_next_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_vd_next: U32 = U32 { bytes: f_vd_next_b };
    pos += 4;
    return ElfVerdef {
        vd_version: f_vd_version,
        vd_flags: f_vd_flags,
        vd_ndx: f_vd_ndx,
        vd_cnt: f_vd_cnt,
        vd_hash: f_vd_hash,
        vd_aux: f_vd_aux,
        vd_next: f_vd_next,
    };
}

/// Encode a `ElfVerdef` (`20` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeElfVerdef(out: *SliceWriter, v: ElfVerdef, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.vd_version.bytes[0..2])?;
    out.writeBytes(v.vd_flags.bytes[0..2])?;
    out.writeBytes(v.vd_ndx.bytes[0..2])?;
    out.writeBytes(v.vd_cnt.bytes[0..2])?;
    out.writeBytes(v.vd_hash.bytes[0..4])?;
    out.writeBytes(v.vd_aux.bytes[0..4])?;
    out.writeBytes(v.vd_next.bytes[0..4])?;
}

/// Decode a `ElfVerdaux` (`8` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeElfVerdaux(data: []const u8, off: usize, endian: Endianness): ReadObjError!ElfVerdaux {
    if (off + 8 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_vda_name_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_vda_name: U32 = U32 { bytes: f_vda_name_b };
    pos += 4;
    const f_vda_next_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_vda_next: U32 = U32 { bytes: f_vda_next_b };
    pos += 4;
    return ElfVerdaux {
        vda_name: f_vda_name,
        vda_next: f_vda_next,
    };
}

/// Encode a `ElfVerdaux` (`8` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeElfVerdaux(out: *SliceWriter, v: ElfVerdaux, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.vda_name.bytes[0..4])?;
    out.writeBytes(v.vda_next.bytes[0..4])?;
}

/// Decode a `ElfVerneed` (`16` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeElfVerneed(data: []const u8, off: usize, endian: Endianness): ReadObjError!ElfVerneed {
    if (off + 16 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_vn_version_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_vn_version: U16 = U16 { bytes: f_vn_version_b };
    pos += 2;
    const f_vn_cnt_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_vn_cnt: U16 = U16 { bytes: f_vn_cnt_b };
    pos += 2;
    const f_vn_file_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_vn_file: U32 = U32 { bytes: f_vn_file_b };
    pos += 4;
    const f_vn_aux_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_vn_aux: U32 = U32 { bytes: f_vn_aux_b };
    pos += 4;
    const f_vn_next_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_vn_next: U32 = U32 { bytes: f_vn_next_b };
    pos += 4;
    return ElfVerneed {
        vn_version: f_vn_version,
        vn_cnt: f_vn_cnt,
        vn_file: f_vn_file,
        vn_aux: f_vn_aux,
        vn_next: f_vn_next,
    };
}

/// Encode a `ElfVerneed` (`16` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeElfVerneed(out: *SliceWriter, v: ElfVerneed, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.vn_version.bytes[0..2])?;
    out.writeBytes(v.vn_cnt.bytes[0..2])?;
    out.writeBytes(v.vn_file.bytes[0..4])?;
    out.writeBytes(v.vn_aux.bytes[0..4])?;
    out.writeBytes(v.vn_next.bytes[0..4])?;
}

/// Decode a `ElfVernaux` (`16` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeElfVernaux(data: []const u8, off: usize, endian: Endianness): ReadObjError!ElfVernaux {
    if (off + 16 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_vna_hash_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_vna_hash: U32 = U32 { bytes: f_vna_hash_b };
    pos += 4;
    const f_vna_flags_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_vna_flags: U16 = U16 { bytes: f_vna_flags_b };
    pos += 2;
    const f_vna_other_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_vna_other: U16 = U16 { bytes: f_vna_other_b };
    pos += 2;
    const f_vna_name_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_vna_name: U32 = U32 { bytes: f_vna_name_b };
    pos += 4;
    const f_vna_next_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_vna_next: U32 = U32 { bytes: f_vna_next_b };
    pos += 4;
    return ElfVernaux {
        vna_hash: f_vna_hash,
        vna_flags: f_vna_flags,
        vna_other: f_vna_other,
        vna_name: f_vna_name,
        vna_next: f_vna_next,
    };
}

/// Encode a `ElfVernaux` (`16` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeElfVernaux(out: *SliceWriter, v: ElfVernaux, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.vna_hash.bytes[0..4])?;
    out.writeBytes(v.vna_flags.bytes[0..2])?;
    out.writeBytes(v.vna_other.bytes[0..2])?;
    out.writeBytes(v.vna_name.bytes[0..4])?;
    out.writeBytes(v.vna_next.bytes[0..4])?;
}

/// Decode a `ElfNoteHeader32` (`12` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeElfNoteHeader32(data: []const u8, off: usize, endian: Endianness): ReadObjError!ElfNoteHeader32 {
    if (off + 12 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_n_namesz_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_n_namesz: U32 = U32 { bytes: f_n_namesz_b };
    pos += 4;
    const f_n_descsz_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_n_descsz: U32 = U32 { bytes: f_n_descsz_b };
    pos += 4;
    const f_n_type_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_n_type: U32 = U32 { bytes: f_n_type_b };
    pos += 4;
    return ElfNoteHeader32 {
        n_namesz: f_n_namesz,
        n_descsz: f_n_descsz,
        n_type: f_n_type,
    };
}

/// Encode a `ElfNoteHeader32` (`12` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeElfNoteHeader32(out: *SliceWriter, v: ElfNoteHeader32, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.n_namesz.bytes[0..4])?;
    out.writeBytes(v.n_descsz.bytes[0..4])?;
    out.writeBytes(v.n_type.bytes[0..4])?;
}

/// Decode a `ElfNoteHeader64` (`12` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeElfNoteHeader64(data: []const u8, off: usize, endian: Endianness): ReadObjError!ElfNoteHeader64 {
    if (off + 12 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_n_namesz_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_n_namesz: U32 = U32 { bytes: f_n_namesz_b };
    pos += 4;
    const f_n_descsz_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_n_descsz: U32 = U32 { bytes: f_n_descsz_b };
    pos += 4;
    const f_n_type_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_n_type: U32 = U32 { bytes: f_n_type_b };
    pos += 4;
    return ElfNoteHeader64 {
        n_namesz: f_n_namesz,
        n_descsz: f_n_descsz,
        n_type: f_n_type,
    };
}

/// Encode a `ElfNoteHeader64` (`12` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeElfNoteHeader64(out: *SliceWriter, v: ElfNoteHeader64, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.n_namesz.bytes[0..4])?;
    out.writeBytes(v.n_descsz.bytes[0..4])?;
    out.writeBytes(v.n_type.bytes[0..4])?;
}

/// Decode a `ElfHashHeader` (`8` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeElfHashHeader(data: []const u8, off: usize, endian: Endianness): ReadObjError!ElfHashHeader {
    if (off + 8 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_bucket_count_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_bucket_count: U32 = U32 { bytes: f_bucket_count_b };
    pos += 4;
    const f_chain_count_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_chain_count: U32 = U32 { bytes: f_chain_count_b };
    pos += 4;
    return ElfHashHeader {
        bucket_count: f_bucket_count,
        chain_count: f_chain_count,
    };
}

/// Encode a `ElfHashHeader` (`8` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeElfHashHeader(out: *SliceWriter, v: ElfHashHeader, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.bucket_count.bytes[0..4])?;
    out.writeBytes(v.chain_count.bytes[0..4])?;
}

/// Decode a `ElfGnuHashHeader` (`16` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeElfGnuHashHeader(data: []const u8, off: usize, endian: Endianness): ReadObjError!ElfGnuHashHeader {
    if (off + 16 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_bucket_count_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_bucket_count: U32 = U32 { bytes: f_bucket_count_b };
    pos += 4;
    const f_symbol_base_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_symbol_base: U32 = U32 { bytes: f_symbol_base_b };
    pos += 4;
    const f_bloom_count_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_bloom_count: U32 = U32 { bytes: f_bloom_count_b };
    pos += 4;
    const f_bloom_shift_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_bloom_shift: U32 = U32 { bytes: f_bloom_shift_b };
    pos += 4;
    return ElfGnuHashHeader {
        bucket_count: f_bucket_count,
        symbol_base: f_symbol_base,
        bloom_count: f_bloom_count,
        bloom_shift: f_bloom_shift,
    };
}

/// Encode a `ElfGnuHashHeader` (`16` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeElfGnuHashHeader(out: *SliceWriter, v: ElfGnuHashHeader, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.bucket_count.bytes[0..4])?;
    out.writeBytes(v.symbol_base.bytes[0..4])?;
    out.writeBytes(v.bloom_count.bytes[0..4])?;
    out.writeBytes(v.bloom_shift.bytes[0..4])?;
}
