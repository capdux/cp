// Source: crates.io/object (https://github.com/gimli-rs/object)
// Mach-O section, symbol (`Nlist32`/`Nlist64`), symbol table, and relocation
// readers mirroring `object::read::macho::{section, symbol, relocation}`.

import {
    Architecture,
    Endianness,
    RelocationEncoding,
    RelocationFlags,
    RelocationKind,
    SectionFlags,
    SectionKind,
    SymbolFlags,
    SymbolKind,
    SymbolScope,
} from "../common.cp";
import {
    SECTION_TYPE,
    S_REGULAR,
    S_ZEROFILL,
    S_CSTRING_LITERALS,
    S_4BYTE_LITERALS,
    S_8BYTE_LITERALS,
    S_16BYTE_LITERALS,
    S_THREAD_LOCAL_REGULAR,
    S_THREAD_LOCAL_ZEROFILL,
    S_THREAD_LOCAL_VARIABLES,
    S_ATTR_PURE_INSTRUCTIONS,
    S_ATTR_DEBUG,
    N_STAB,
    N_PEXT,
    N_TYPE,
    N_EXT,
    N_UNDF,
    N_ABS,
    N_SECT,
    N_WEAK_DEF,
    N_WEAK_REF,
    X86_64_RELOC_UNSIGNED,
    X86_64_RELOC_SIGNED,
    X86_64_RELOC_BRANCH,
    X86_64_RELOC_GOT_LOAD,
    X86_64_RELOC_GOT,
    ARM64_RELOC_UNSIGNED,
    ARM64_RELOC_BRANCH26,
} from "../macho.cp";
import {
    CompressedData,
    CompressedFileRange,
    FileRange,
    ReadObjError,
    Relocation,
    RelocationTarget,
    SectionIndex,
    StringTable,
    SymbolIndex,
    SymbolSection,
    trimNulBytes,
} from "./mod.cp";
import { ObjectSection, ObjectSymbol, ObjectSymbolTable } from "./traits.cp";
import { machoReadU32, machoReadU64 } from "./macho_file.cp";

const FEATURE_OBJECT_MACHO: bool = true;

// ============================================================================
// Mach-O Section & Symbol Traits (`MachOSectionTrait`, `Nlist`)
// ============================================================================

/// A trait for generic access to `MachOSection32` and `MachOSection64`
/// mirroring `object::read::macho::Section`.
@cfg(FEATURE_OBJECT_MACHO)
pub trait MachOSectionTrait {
    /// 16-byte section name (`__text`, `__data`, etc.).
    fn sectname(): [16]u8;
    /// 16-byte owning segment name (`__TEXT`, `__DATA`, etc.).
    fn segname(): [16]u8;
    /// Virtual memory address.
    fn addr(): u64;
    /// Section size in bytes.
    fn sectSize(): u64;
    /// File offset.
    fn offset(): u32;
    /// Alignment exponent (`2^align`).
    fn sectAlign(): u32;
    /// File offset of relocation entries.
    fn reloff(): u32;
    /// Number of relocation entries.
    fn nreloc(): u32;
    /// Section flags (`S_*`).
    fn sectFlags(): u32;
}

/// A trait for generic access to `MachONlist32` and `MachONlist64`
/// mirroring `object::read::macho::Nlist`.
@cfg(FEATURE_OBJECT_MACHO)
pub trait Nlist {
    /// String table byte offset (`n_strx`).
    fn nStrx(): u32;
    /// Symbol type byte (`n_type`).
    fn nType(): u8;
    /// 1-based section index (`n_sect`).
    fn nSect(): u8;
    /// Symbol description flags (`n_desc`).
    fn nDesc(): u16;
    /// Symbol value / virtual address (`n_value`).
    fn nValue(): u64;
    /// Return true if this is a STAB debugging symbol (`n_type & N_STAB != 0`).
    fn isStab(): bool;
}

// ============================================================================
// MachOSection, ParsedNlist, MachOSymbolTable, MachORelocationIterator
// ============================================================================

/// Decoded Mach-O 32/64 section implementing `MachOSectionTrait` and `ObjectSection`.
@cfg(FEATURE_OBJECT_MACHO)
@[derive(Clone, Copy, Debug)]
pub struct MachOSection {
    /// Complete Mach-O file bytes.
    pub file_data: []const u8,
    /// 1-based section index.
    pub section_index: SectionIndex = SectionIndex { index: 0 },
    /// 16-byte section name.
    pub sect_name: [16]u8,
    /// 16-byte segment name.
    pub seg_name: [16]u8,
    /// Virtual address.
    pub sect_addr: u64 = 0,
    /// Section size in bytes.
    pub sect_size: u64 = 0,
    /// File offset.
    pub file_off: u32 = 0,
    /// Alignment power-of-two exponent.
    pub align_exp: u32 = 0,
    /// Relocation file offset.
    pub reloc_off: u32 = 0,
    /// Number of relocations.
    pub num_relocs: u32 = 0,
    /// Section flags.
    pub sect_flags: u32 = 0,

    /// Parse a Mach-O 32-bit (68-byte) or 64-bit (80-byte) section header at `off`.
    pub static fn parse(file_data: []const u8, off: usize, sec_idx: usize, is_64: bool, endian: Endianness): ReadObjError!MachOSection {
        const sz: usize = if (is_64) 80 else 68;
        if (off + sz > file_data.len) { return ReadObjError.UnexpectedEof; }
        let sn: [16]u8 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
        let gn: [16]u8 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
        let i: usize = 0;
        while (i < 16) {
            sn[i] = file_data[off + i];
            gn[i] = file_data[off + 16 + i];
            i += 1;
        }
        if (is_64) {
            return MachOSection {
                file_data: file_data,
                section_index: SectionIndex.new(sec_idx),
                sect_name: sn,
                seg_name: gn,
                sect_addr: machoReadU64(file_data, off + 32, endian)?,
                sect_size: machoReadU64(file_data, off + 40, endian)?,
                file_off: machoReadU32(file_data, off + 48, endian)?,
                align_exp: machoReadU32(file_data, off + 52, endian)?,
                reloc_off: machoReadU32(file_data, off + 56, endian)?,
                num_relocs: machoReadU32(file_data, off + 60, endian)?,
                sect_flags: machoReadU32(file_data, off + 64, endian)?,
            };
        }
        return MachOSection {
            file_data: file_data,
            section_index: SectionIndex.new(sec_idx),
            sect_name: sn,
            seg_name: gn,
            sect_addr: (machoReadU32(file_data, off + 32, endian)?) as u64,
            sect_size: (machoReadU32(file_data, off + 36, endian)?) as u64,
            file_off: machoReadU32(file_data, off + 40, endian)?,
            align_exp: machoReadU32(file_data, off + 44, endian)?,
            reloc_off: machoReadU32(file_data, off + 48, endian)?,
            num_relocs: machoReadU32(file_data, off + 52, endian)?,
            sect_flags: machoReadU32(file_data, off + 56, endian)?,
        };
    }

    /// Classify this Mach-O section into a format-independent `SectionKind`.
    pub fn classifyKind(): SectionKind {
        if ((_.sect_flags & S_ATTR_DEBUG) != 0) {
            return SectionKind.debug();
        }
        const stype = _.sect_flags & SECTION_TYPE;
        if (stype == S_ZEROFILL) { return SectionKind.uninitializedData(); }
        if (stype == S_CSTRING_LITERALS) { return SectionKind.readOnlyString(); }
        if (stype == S_4BYTE_LITERALS || stype == S_8BYTE_LITERALS || stype == S_16BYTE_LITERALS) {
            return SectionKind.readOnlyData();
        }
        if (stype == S_THREAD_LOCAL_REGULAR) { return SectionKind.tls(); }
        if (stype == S_THREAD_LOCAL_ZEROFILL) { return SectionKind.uninitializedTls(); }
        if (stype == S_THREAD_LOCAL_VARIABLES) { return SectionKind.tlsVariables(); }
        if ((_.sect_flags & S_ATTR_PURE_INSTRUCTIONS) != 0) {
            return SectionKind.text();
        }
        return SectionKind.data();
    }
}

impl MachOSectionTrait for MachOSection {
    fn sectname(): [16]u8 { return _.sect_name; }
    fn segname(): [16]u8 { return _.seg_name; }
    fn addr(): u64 { return _.sect_addr; }
    fn sectSize(): u64 { return _.sect_size; }
    fn offset(): u32 { return _.file_off; }
    fn sectAlign(): u32 { return _.align_exp; }
    fn reloff(): u32 { return _.reloc_off; }
    fn nreloc(): u32 { return _.num_relocs; }
    fn sectFlags(): u32 { return _.sect_flags; }
}

impl ObjectSection for MachOSection {
    fn index(): SectionIndex { return _.section_index; }
    fn address(): u64 { return _.sect_addr; }
    fn size(): u64 { return _.sect_size; }
    fn alignment(): u64 {
        if (_.align_exp >= 63) { return 1; }
        return (1 as u64) << (_.align_exp as u6);
    }
    fn fileRange(): FileRange? {
        const stype = _.sect_flags & SECTION_TYPE;
        if (stype == S_ZEROFILL || stype == S_THREAD_LOCAL_ZEROFILL) { return null; }
        return FileRange { offset: _.file_off as u64, size: _.sect_size };
    }
    fn data(): ReadObjError![]const u8 {
        const stype = _.sect_flags & SECTION_TYPE;
        if (stype == S_ZEROFILL || stype == S_THREAD_LOCAL_ZEROFILL) {
            return _.file_data[0..0];
        }
        const start = _.file_off as usize;
        const byte_len = _.sect_size as usize;
        if (start > _.file_data.len || byte_len > _.file_data.len - start) {
            return ReadObjError.UnexpectedEof;
        }
        return _.file_data[start..(start + byte_len)];
    }
    fn dataRange(range_addr: u64, range_size: u64): ReadObjError!([]const u8)? {
        if (range_addr < _.sect_addr) { return null; }
        const rel = range_addr - _.sect_addr;
        const raw = _.data()?;
        if ((rel as usize) > raw.len || (range_size as usize) > raw.len - (rel as usize)) {
            return null;
        }
        return raw[(rel as usize)..((rel + range_size) as usize)];
    }
    fn compressedFileRange(): ReadObjError!CompressedFileRange {
        return CompressedFileRange.none(_.file_off as u64, _.sect_size);
    }
    fn compressedData(): ReadObjError!CompressedData {
        const raw = _.data()?;
        return CompressedData.none(raw);
    }
    fn nameBytes(): ReadObjError![]const u8 { return trimNulBytes(_.sect_name[0..16]); }
    fn segmentNameBytes(): ReadObjError!([]const u8)? { return trimNulBytes(_.seg_name[0..16]); }
    fn kind(): SectionKind { return _.classifyKind(); }
    fn relocationCount(): usize { return _.num_relocs as usize; }
    fn flags(): SectionFlags { return SectionFlags.machO(_.sect_flags); }
}

/// Decoded Mach-O `Nlist32` or `Nlist64` symbol implementing `Nlist` and `ObjectSymbol`.
@cfg(FEATURE_OBJECT_MACHO)
@[derive(Clone, Copy, Debug)]
pub struct ParsedNlist {
    /// Symbol index in `LC_SYMTAB`.
    pub sym_index: SymbolIndex = SymbolIndex { index: 0 },
    /// String table byte offset.
    pub n_strx: u32 = 0,
    /// Type byte.
    pub n_type: u8 = 0,
    /// 1-based section index.
    pub n_sect: u8 = 0,
    /// Description flags.
    pub n_desc: u16 = 0,
    /// Symbol value / virtual address.
    pub n_value: u64 = 0,
    /// Resolved name bytes.
    pub name: []const u8,

    /// Parse an `Nlist32` (12 bytes) or `Nlist64` (16 bytes) at `off`.
    pub static fn parse(data: []const u8, off: usize, sym_idx: usize, strings: StringTable, is_64: bool, endian: Endianness): ReadObjError!ParsedNlist {
        const esz: usize = if (is_64) 16 else 12;
        if (off + esz > data.len) { return ReadObjError.UnexpectedEof; }
        const strx = machoReadU32(data, off, endian)?;
        const ntype = data[off + 4];
        const nsect = data[off + 5];
        let ndesc: u16 = 0;
        if (endian == Endianness.Big) {
            ndesc = ((data[off + 6] as u16) << 8) | (data[off + 7] as u16);
        } else {
            ndesc = (data[off + 6] as u16) | ((data[off + 7] as u16) << 8);
        }
        let nval: u64 = 0;
        if (is_64) {
            nval = machoReadU64(data, off + 8, endian)?;
        } else {
            nval = (machoReadU32(data, off + 8, endian)?) as u64;
        }
        const sname = strings.get(strx) catch data[0..0];
        return ParsedNlist {
            sym_index: SymbolIndex.new(sym_idx),
            n_strx: strx,
            n_type: ntype,
            n_sect: nsect,
            n_desc: ndesc,
            n_value: nval,
            name: sname,
        };
    }
}

impl Nlist for ParsedNlist {
    fn nStrx(): u32 { return _.n_strx; }
    fn nType(): u8 { return _.n_type; }
    fn nSect(): u8 { return _.n_sect; }
    fn nDesc(): u16 { return _.n_desc; }
    fn nValue(): u64 { return _.n_value; }
    fn isStab(): bool { return (_.n_type & N_STAB) != 0; }
}

impl ObjectSymbol for ParsedNlist {
    fn index(): SymbolIndex { return _.sym_index; }
    fn nameBytes(): ReadObjError![]const u8 { return _.name; }
    fn address(): u64 { return _.n_value; }
    fn size(): u64 { return 0; }
    fn kind(): SymbolKind {
        if ((_.n_type & N_STAB) != 0) { return SymbolKind.Unknown; }
        if ((_.n_type & N_TYPE) == N_SECT) { return SymbolKind.Text; }
        return SymbolKind.Unknown;
    }
    fn section(): SymbolSection {
        if ((_.n_type & N_STAB) != 0) { return SymbolSection.none(); }
        const t = _.n_type & N_TYPE;
        if (t == N_UNDF) {
            if (_.n_value != 0) { return SymbolSection.common(); }
            return SymbolSection.undefinedSection();
        }
        if (t == N_ABS) { return SymbolSection.absolute(); }
        if (t == N_SECT && _.n_sect != 0) {
            return SymbolSection.inSection(SectionIndex.new(_.n_sect as usize));
        }
        return SymbolSection.unknown();
    }
    fn sectionIndex(): SectionIndex? { return _.section().index(); }
    fn isUndefined(): bool { return (_.n_type & N_TYPE) == N_UNDF && _.n_value == 0; }
    fn isDefinition(): bool { return (_.n_type & N_TYPE) == N_SECT || (_.n_type & N_TYPE) == N_ABS; }
    fn isCommon(): bool { return (_.n_type & N_TYPE) == N_UNDF && _.n_value != 0; }
    fn isWeak(): bool { return (_.n_desc & (N_WEAK_DEF | N_WEAK_REF)) != 0; }
    fn scope(): SymbolScope {
        if ((_.n_type & N_EXT) == 0) { return SymbolScope.Compilation; }
        if ((_.n_type & N_PEXT) != 0) { return SymbolScope.Linkage; }
        return SymbolScope.Dynamic;
    }
    fn isGlobal(): bool { return (_.n_type & N_EXT) != 0; }
    fn isLocal(): bool { return (_.n_type & N_EXT) == 0; }
    fn flags(): SymbolFlags { return SymbolFlags.machO(_.n_desc); }
}

/// Mach-O symbol table view implementing `ObjectSymbolTable`.
@cfg(FEATURE_OBJECT_MACHO)
@[derive(Clone, Copy, Debug)]
pub struct MachOSymbolTable {
    /// Raw symbol table bytes.
    pub data: []const u8,
    /// Associated string table.
    pub strings: StringTable,
    /// True if 64-bit (`Nlist64`).
    pub is_64: bool = true,
    /// Endianness.
    pub endian: Endianness = Endianness.Little,

    /// Parse symbol at `idx`.
    pub fn symbolByIndex(idx: SymbolIndex): ReadObjError!ParsedNlist {
        const esz: usize = if (_.is_64) 16 else 12;
        return ParsedNlist.parse(_.data, idx.index * esz, idx.index, _.strings, _.is_64, _.endian);
    }
}

impl ObjectSymbolTable for MachOSymbolTable {
    fn len(): usize {
        const esz: usize = if (_.is_64) 16 else 12;
        return _.data.len / esz;
    }
    fn isEmpty(): bool { return _.len() == 0; }
    fn hasSymbol(idx: SymbolIndex): bool { return idx.index < _.len(); }
}

/// Iterator over 8-byte Mach-O relocation entries (`object::read::macho::MachORelocationIterator`).
@cfg(FEATURE_OBJECT_MACHO)
@[derive(Clone, Copy, Debug)]
pub struct MachORelocationIterator {
    /// Raw relocation bytes.
    pub data: []const u8,
    /// Architecture.
    pub arch: Architecture = Architecture.Aarch64,
    /// Endianness.
    pub endian: Endianness = Endianness.Little,
    /// Current byte offset.
    pub offset: usize = 0,

    /// Return the next decoded `Relocation`, or `null` at end.
    pub fn next(*_): ReadObjError!Relocation? {
        if (_.offset + 8 > _.data.len) { return null; }
        const r_addr = machoReadU32(_.data, _.offset, _.endian)?;
        const r_info = machoReadU32(_.data, _.offset + 4, _.endian)?;
        _.offset += 8;
        const r_symnum = r_info & 0x00FFFFFF;
        const r_pcrel = ((r_info >> 24) & 1) != 0;
        const r_length = ((r_info >> 25) & 3) as u8;
        const r_extern = ((r_info >> 27) & 1) != 0;
        const r_type = ((r_info >> 28) & 0x0F) as u8;
        const target = if (r_extern) RelocationTarget.symbol(SymbolIndex.new(r_symnum as usize)) else RelocationTarget.section(SectionIndex.new(r_symnum as usize));
        return Relocation {
            offset: r_addr as u64,
            target: target,
            addend: 0,
            implicit_addend: true,
            flags: RelocationFlags.machO(r_type, r_pcrel, r_length),
        };
    }
}
