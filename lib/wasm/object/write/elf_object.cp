// Source: crates.io/object (https://github.com/gimli-rs/object)
// Extended ELF32/ELF64 writer utilities: dynamic tables, notes, SysV/GNU hash tables,
// GNU symbol versioning, COMDAT groups, compression headers, RELR tables, and
// complete 2-pass relocatable ELF emission mirroring `object::write::elf::{writer, object}`.

import { Architecture, Endianness } from "../common.cp";
import {
    ET_REL,
    SHT_NULL,
    SHT_PROGBITS,
    SHT_SYMTAB,
    SHT_STRTAB,
    SHT_RELA,
    SHT_HASH,
    SHT_DYNAMIC,
    SHT_NOTE,
    SHT_GROUP,
    SHT_GNU_HASH,
    SHT_GNU_VERDEF,
    SHT_GNU_VERNEED,
    SHT_GNU_VERSYM,
    SHF_ALLOC,
    SHF_EXECINSTR,
    SHF_COMPRESSED,
    GRP_COMDAT,
    DT_NULL,
    ELFCOMPRESS_ZLIB,
    ELFCOMPRESS_ZSTD,
    NT_GNU_BUILD_ID,
} from "../elf.cp";
import { alignUp } from "../read/mod.cp";
import { elfSysvHash, elfGnuHash } from "../read/elf_file.cp";
import { SliceWriter, WriteObjError, WriteStringTable } from "./mod.cp";
import {
    ElfWriteFileHeader,
    ElfWriteRel,
    ElfWriteSectionHeader,
    ElfWriteSym,
    ElfWriter,
    elfMachineForArch,
} from "./elf.cp";

const FEATURE_OBJECT_WRITE_ELF_OBJ: bool = true;

// ============================================================================
// Dynamic, Note, Compression, COMDAT, Version & Hash Writers
// ============================================================================

/// Write an ELF32 or ELF64 dynamic entry (`d_tag`, `d_val`).
@cfg(FEATURE_OBJECT_WRITE_ELF_OBJ)
pub fn elfWriteDynamicEntry(out: *SliceWriter, is_64: bool, endian: Endianness, tag: u64, val: u64): WriteObjError!void {
    if (is_64) {
        out.writeU64(tag, endian)?;
        out.writeU64(val, endian)?;
    } else {
        out.writeU32(tag as u32, endian)?;
        out.writeU32(val as u32, endian)?;
    }
}

/// Write a terminating `DT_NULL` dynamic entry.
@cfg(FEATURE_OBJECT_WRITE_ELF_OBJ)
pub fn elfWriteDynamicNull(out: *SliceWriter, is_64: bool, endian: Endianness): WriteObjError!void {
    return elfWriteDynamicEntry(out, is_64, endian, DT_NULL as u64, 0);
}

/// Write an ELF note (`n_namesz`, `n_descsz`, `n_type`, padded NUL-terminated name, padded descriptor).
@cfg(FEATURE_OBJECT_WRITE_ELF_OBJ)
pub fn elfWriteNote(out: *SliceWriter, endian: Endianness, note_align: usize, note_type: u32, name: []const u8, desc: []const u8): WriteObjError!void {
    const namesz = (name.len + 1) as u32;
    const descsz = desc.len as u32;
    out.writeU32(namesz, endian)?;
    out.writeU32(descsz, endian)?;
    out.writeU32(note_type, endian)?;
    out.writeBytes(name)?;
    out.writeU8(0)?;
    out.padToAlign(note_align)?;
    out.writeBytes(desc)?;
    out.padToAlign(note_align)?;
}

/// Write a standard `NT_GNU_BUILD_ID` note (`"GNU"`, `build_id`).
@cfg(FEATURE_OBJECT_WRITE_ELF_OBJ)
pub fn elfWriteGnuBuildIdNote(out: *SliceWriter, endian: Endianness, build_id: []const u8): WriteObjError!void {
    const gnu: [3]u8 = [0x47, 0x4E, 0x55];
    return elfWriteNote(out, endian, 4, NT_GNU_BUILD_ID, gnu[0..3], build_id);
}

/// Write an ELF32 (12-byte) or ELF64 (24-byte) `SHF_COMPRESSED` header.
@cfg(FEATURE_OBJECT_WRITE_ELF_OBJ)
pub fn elfWriteCompressionHeader(out: *SliceWriter, is_64: bool, endian: Endianness, ch_type: u32, ch_size: u64, ch_addralign: u64): WriteObjError!void {
    if (is_64) {
        out.writeU32(ch_type, endian)?;
        out.writeU32(0, endian)?; // ch_reserved
        out.writeU64(ch_size, endian)?;
        out.writeU64(ch_addralign, endian)?;
    } else {
        out.writeU32(ch_type, endian)?;
        out.writeU32(ch_size as u32, endian)?;
        out.writeU32(ch_addralign as u32, endian)?;
    }
}

/// Write an ELF `SHT_GROUP` COMDAT section payload (`GRP_COMDAT` followed by member section indices).
@cfg(FEATURE_OBJECT_WRITE_ELF_OBJ)
pub fn elfWriteComdatGroup(out: *SliceWriter, endian: Endianness, member_sections: []const u32): WriteObjError!void {
    out.writeU32(GRP_COMDAT, endian)?;
    let i: usize = 0;
    while (i < member_sections.len) {
        out.writeU32(member_sections[i], endian)?;
        i += 1;
    }
}

/// Write an ELF `Verdef` record (20 bytes).
@cfg(FEATURE_OBJECT_WRITE_ELF_OBJ)
pub fn elfWriteVerdef(out: *SliceWriter, endian: Endianness, flags: u16, ndx: u16, cnt: u16, hash_val: u32, aux: u32, next_off: u32): WriteObjError!void {
    out.writeU16(1, endian)?; // vd_version = VER_DEF_CURRENT
    out.writeU16(flags, endian)?;
    out.writeU16(ndx, endian)?;
    out.writeU16(cnt, endian)?;
    out.writeU32(hash_val, endian)?;
    out.writeU32(aux, endian)?;
    out.writeU32(next_off, endian)?;
}

/// Write an ELF `Verdaux` record (8 bytes).
@cfg(FEATURE_OBJECT_WRITE_ELF_OBJ)
pub fn elfWriteVerdaux(out: *SliceWriter, endian: Endianness, name_off: u32, next_off: u32): WriteObjError!void {
    out.writeU32(name_off, endian)?;
    out.writeU32(next_off, endian)?;
}

/// Write an ELF `Verneed` record (16 bytes).
@cfg(FEATURE_OBJECT_WRITE_ELF_OBJ)
pub fn elfWriteVerneed(out: *SliceWriter, endian: Endianness, cnt: u16, file_off: u32, aux: u32, next_off: u32): WriteObjError!void {
    out.writeU16(1, endian)?; // vn_version = VER_NEED_CURRENT
    out.writeU16(cnt, endian)?;
    out.writeU32(file_off, endian)?;
    out.writeU32(aux, endian)?;
    out.writeU32(next_off, endian)?;
}

/// Write an ELF `Vernaux` record (16 bytes).
@cfg(FEATURE_OBJECT_WRITE_ELF_OBJ)
pub fn elfWriteVernaux(out: *SliceWriter, endian: Endianness, hash_val: u32, flags: u16, other: u16, name_off: u32, next_off: u32): WriteObjError!void {
    out.writeU32(hash_val, endian)?;
    out.writeU16(flags, endian)?;
    out.writeU16(other, endian)?;
    out.writeU32(name_off, endian)?;
    out.writeU32(next_off, endian)?;
}

/// Write an ELF SysV `SHT_HASH` header and bucket/chain arrays.
@cfg(FEATURE_OBJECT_WRITE_ELF_OBJ)
pub fn elfWriteSysvHashTable(out: *SliceWriter, endian: Endianness, buckets: []const u32, chains: []const u32): WriteObjError!void {
    out.writeU32(buckets.len as u32, endian)?;
    out.writeU32(chains.len as u32, endian)?;
    let i: usize = 0;
    while (i < buckets.len) {
        out.writeU32(buckets[i], endian)?;
        i += 1;
    }
    let j: usize = 0;
    while (j < chains.len) {
        out.writeU32(chains[j], endian)?;
        j += 1;
    }
}

/// Write an ELF `SHT_GNU_HASH` header (16 bytes).
@cfg(FEATURE_OBJECT_WRITE_ELF_OBJ)
pub fn elfWriteGnuHashHeader(out: *SliceWriter, endian: Endianness, nbuckets: u32, symoffset: u32, bloom_size: u32, bloom_shift: u32): WriteObjError!void {
    out.writeU32(nbuckets, endian)?;
    out.writeU32(symoffset, endian)?;
    out.writeU32(bloom_size, endian)?;
    out.writeU32(bloom_shift, endian)?;
}

/// Emit a complete minimal relocatable ELF64 object file containing `.text`, `.shstrtab`, `.strtab`, and `.symtab`.
@cfg(FEATURE_OBJECT_WRITE_ELF_OBJ)
pub fn emitMinimalElfObject(
    out_buf: []u8,
    arch: Architecture,
    endian: Endianness,
    is_64: bool,
    text_bytes: []const u8,
    symbols: []const ElfWriteSym,
    strtab_bytes: []const u8,
): WriteObjError!usize {
    const machine = elfMachineForArch(arch)?;
    let shstr_storage: [128]u8 = [0; 128];
    let shstr = WriteStringTable.newElf(shstr_storage[0..128])?;
    const text_name_bytes: [5]u8 = [0x2E, 0x74, 0x65, 0x78, 0x74];
    const shstr_name_bytes: [9]u8 = [0x2E, 0x73, 0x68, 0x73, 0x74, 0x72, 0x74, 0x61, 0x62];
    const strtab_name_bytes: [7]u8 = [0x2E, 0x73, 0x74, 0x72, 0x74, 0x61, 0x62];
    const symtab_name_bytes: [7]u8 = [0x2E, 0x73, 0x79, 0x6D, 0x74, 0x61, 0x62];

    const text_name_id = shstr.add(text_name_bytes[0..5])?;
    const symtab_name_id = shstr.add(symtab_name_bytes[0..7])?;
    const strtab_name_id = shstr.add(strtab_name_bytes[0..7])?;
    const shstr_name_id = shstr.add(shstr_name_bytes[0..9])?;
    const shstr_bytes = shstr.asBytes();

    // Pass 1: Reserve all offsets
    let w = ElfWriter.new(endian, is_64);
    w.reserveFileHeader();
    const text_off = w.reserve(text_bytes.len, 16);
    const sym_esz = w.symSize();
    const symtab_size = (symbols.len + 1) * sym_esz;
    const symtab_off = w.reserve(symtab_size, if (is_64) 8 else 4);
    const strtab_off = w.reserve(strtab_bytes.len, 1);
    const shstr_off = w.reserve(shstr_bytes.len, 1);
    // 5 sections: 0=NULL, 1=.text, 2=.symtab, 3=.strtab, 4=.shstrtab
    w.shstrtab_index = 4;
    const _shdr_off = w.reserveSectionHeaders(5);

    // Pass 2: Emit binary bytes
    let sw = SliceWriter.new(out_buf);
    w.writeFileHeader(&sw, ElfWriteFileHeader {
        os_abi: 0,
        abi_version: 0,
        e_type: ET_REL,
        e_machine: machine,
        e_entry: 0,
        e_flags: 0,
    })?;
    sw.padToAlign(16)?;
    sw.writeBytes(text_bytes)?;
    sw.padToAlign(if (is_64) 8 else 4)?;
    // Null symbol 0
    sw.writeZeros(sym_esz)?;
    let i: usize = 0;
    while (i < symbols.len) {
        w.writeSym(&sw, symbols[i])?;
        i += 1;
    }
    sw.writeBytes(strtab_bytes)?;
    sw.writeBytes(shstr_bytes)?;
    sw.padToAlign(if (is_64) 8 else 4)?;

    // Section headers 0..4
    w.writeNullSectionHeader(&sw)?;
    w.writeSectionHeader(&sw, ElfWriteSectionHeader {
        name: text_name_id.offset,
        sh_type: SHT_PROGBITS,
        sh_flags: (SHF_ALLOC | SHF_EXECINSTR) as u64,
        sh_addr: 0,
        sh_offset: text_off as u64,
        sh_size: text_bytes.len as u64,
        sh_link: 0,
        sh_info: 0,
        sh_addralign: 16,
        sh_entsize: 0,
    })?;
    w.writeSectionHeader(&sw, ElfWriteSectionHeader {
        name: symtab_name_id.offset,
        sh_type: SHT_SYMTAB,
        sh_flags: 0,
        sh_addr: 0,
        sh_offset: symtab_off as u64,
        sh_size: symtab_size as u64,
        sh_link: 3, // .strtab
        sh_info: 1, // first non-local symbol index
        sh_addralign: if (is_64) 8 else 4,
        sh_entsize: sym_esz as u64,
    })?;
    w.writeSectionHeader(&sw, ElfWriteSectionHeader {
        name: strtab_name_id.offset,
        sh_type: SHT_STRTAB,
        sh_flags: 0,
        sh_addr: 0,
        sh_offset: strtab_off as u64,
        sh_size: strtab_bytes.len as u64,
        sh_link: 0,
        sh_info: 0,
        sh_addralign: 1,
        sh_entsize: 0,
    })?;
    w.writeSectionHeader(&sw, ElfWriteSectionHeader {
        name: shstr_name_id.offset,
        sh_type: SHT_STRTAB,
        sh_flags: 0,
        sh_addr: 0,
        sh_offset: shstr_off as u64,
        sh_size: shstr_bytes.len as u64,
        sh_link: 0,
        sh_info: 0,
        sh_addralign: 1,
        sh_entsize: 0,
    })?;
    return sw.pos;
}
