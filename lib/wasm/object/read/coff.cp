// Source: crates.io/object (https://github.com/gimli-rs/object)
// Windows COFF object file, bigobj, section, symbol, COMDAT, relocation,
// and short import library readers mirroring `object::read::coff::*`.

import {
    Architecture,
    BinaryFormat,
    ComdatKind,
    Endianness,
    FileFlags,
    RelocationEncoding,
    RelocationFlags,
    RelocationKind,
    SectionFlags,
    SectionKind,
    SubArchitecture,
    SymbolFlags,
    SymbolKind,
    SymbolScope,
} from "../common.cp";
import { u16FromLeBytes, u32FromLeBytes } from "../endian.cp";
import {
    IMAGE_FILE_MACHINE_I386,
    IMAGE_FILE_MACHINE_AMD64,
    IMAGE_FILE_MACHINE_ARM64,
    IMAGE_FILE_MACHINE_ARM64EC,
    IMAGE_FILE_MACHINE_ARMNT,
    IMAGE_FILE_MACHINE_RISCV32,
    IMAGE_FILE_MACHINE_RISCV64,
    IMAGE_FILE_MACHINE_LOONGARCH32,
    IMAGE_FILE_MACHINE_LOONGARCH64,
    IMAGE_SCN_CNT_CODE,
    IMAGE_SCN_CNT_INITIALIZED_DATA,
    IMAGE_SCN_CNT_UNINITIALIZED_DATA,
    IMAGE_SCN_LNK_INFO,
    IMAGE_SCN_LNK_COMDAT,
    IMAGE_SCN_MEM_DISCARDABLE,
    IMAGE_SCN_MEM_EXECUTE,
    IMAGE_SCN_MEM_READ,
    IMAGE_SCN_MEM_WRITE,
    IMAGE_SYM_UNDEFINED,
    IMAGE_SYM_ABSOLUTE,
    IMAGE_SYM_DEBUG,
    IMAGE_SYM_CLASS_EXTERNAL,
    IMAGE_SYM_CLASS_STATIC,
    IMAGE_SYM_CLASS_LABEL,
    IMAGE_SYM_CLASS_FILE,
    IMAGE_SYM_CLASS_WEAK_EXTERNAL,
    IMAGE_SYM_CLASS_SECTION,
    IMAGE_COMDAT_SELECT_NODUPLICATES,
    IMAGE_COMDAT_SELECT_ANY,
    IMAGE_COMDAT_SELECT_SAME_SIZE,
    IMAGE_COMDAT_SELECT_EXACT_MATCH,
    IMAGE_COMDAT_SELECT_ASSOCIATIVE,
    IMAGE_COMDAT_SELECT_LARGEST,
    IMAGE_COMDAT_SELECT_NEWEST,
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
    IMAGE_REL_ARM64_ADDR32,
    IMAGE_REL_ARM64_ADDR32NB,
    IMAGE_REL_ARM64_BRANCH26,
    IMAGE_REL_ARM64_SECREL,
    IMAGE_REL_ARM64_SECTION,
    IMAGE_REL_ARM64_ADDR64,
    IMAGE_REL_ARM64_REL32,
    IMPORT_OBJECT_HDR_SIG2,
} from "../pe.cp";
import {
    CodeView,
    CompressedData,
    CompressedFileRange,
    FileRange,
    ObjectKind,
    ReadObjError,
    Relocation,
    RelocationTarget,
    SectionIndex,
    StringTable,
    SymbolIndex,
    SymbolSection,
    parseDecimalU64,
    trimNulBytes,
} from "./mod.cp";
import {
    Object,
    ObjectComdat,
    ObjectSection,
    ObjectSymbol,
    ObjectSymbolTable,
} from "./traits.cp";

const FEATURE_OBJECT_COFF: bool = true;

// ============================================================================
// COFF Reader Traits (`CoffHeader`, `ImageSymbol`)
// ============================================================================

/// A trait for generic access to `ImageFileHeader` and `AnonObjectHeaderBigobj`
/// mirroring `object::read::coff::CoffHeader`.
@cfg(FEATURE_OBJECT_COFF)
pub trait CoffHeader {
    /// Return true if this is a COFF bigobj header.
    fn isBigobj(): bool;
    /// Target machine identifier (`IMAGE_FILE_MACHINE_*`).
    fn machine(): u16;
    /// Number of sections in the file.
    fn numberOfSections(): u32;
    /// Timestamp of file creation.
    fn timeDateStamp(): u32;
    /// File offset of the COFF symbol table.
    fn pointerToSymbolTable(): u32;
    /// Number of entries in the COFF symbol table.
    fn numberOfSymbols(): u32;
    /// Size of the optional header (0 for relocatable COFF objects).
    fn sizeOfOptionalHeader(): u16;
    /// COFF characteristics flags.
    fn characteristics(): u16;
}

/// A trait for generic access to `ImageSymbol` and `ImageSymbolEx`
/// mirroring `object::read::coff::ImageSymbol`.
@cfg(FEATURE_OBJECT_COFF)
pub trait ImageSymbol {
    /// Raw 8-byte short name field.
    fn rawName(): [8]u8;
    /// Symbol value (offset within section or absolute value).
    fn value(): u32;
    /// Signed 1-based section number (`0` = undefined, `-1` = absolute, `-2` = debug).
    fn sectionNumber(): i32;
    /// Symbol type word.
    fn typ(): u16;
    /// Symbol storage class (`IMAGE_SYM_CLASS_*`).
    fn storageClass(): u8;
    /// Number of auxiliary symbol records following this symbol.
    fn numberOfAuxSymbols(): u8;
}

// ============================================================================
// COFF Little-Endian Helpers & Architecture Mapping
// ============================================================================

/// Read a little-endian `u16` from `data` at `off`.
pub fn coffReadU16(data: []const u8, off: usize): ReadObjError!u16 {
    if (off + 2 > data.len) { return ReadObjError.UnexpectedEof; }
    const b: [2]u8 = [data[off], data[off + 1]];
    return u16FromLeBytes(b);
}

/// Read a little-endian `u32` from `data` at `off`.
pub fn coffReadU32(data: []const u8, off: usize): ReadObjError!u32 {
    if (off + 4 > data.len) { return ReadObjError.UnexpectedEof; }
    const b: [4]u8 = [data[off], data[off + 1], data[off + 2], data[off + 3]];
    return u32FromLeBytes(b);
}

/// Map a COFF/PE `Machine` constant to an `Architecture`.
@cfg(FEATURE_OBJECT_COFF)
pub fn coffMachineArchitecture(machine: u16): Architecture {
    match (machine) {
        IMAGE_FILE_MACHINE_I386 => { return Architecture.I386; }
        IMAGE_FILE_MACHINE_AMD64 => { return Architecture.X86_64; }
        IMAGE_FILE_MACHINE_ARM64 => { return Architecture.Aarch64; }
        IMAGE_FILE_MACHINE_ARM64EC => { return Architecture.Aarch64; }
        IMAGE_FILE_MACHINE_ARMNT => { return Architecture.Arm; }
        IMAGE_FILE_MACHINE_RISCV32 => { return Architecture.Riscv32; }
        IMAGE_FILE_MACHINE_RISCV64 => { return Architecture.Riscv64; }
        IMAGE_FILE_MACHINE_LOONGARCH32 => { return Architecture.LoongArch32; }
        IMAGE_FILE_MACHINE_LOONGARCH64 => { return Architecture.LoongArch64; }
        _ => { return Architecture.Unknown; }
    }
}

/// Map a COFF/PE `Machine` constant to an optional `SubArchitecture`.
@cfg(FEATURE_OBJECT_COFF)
pub fn coffMachineSubArchitecture(machine: u16): SubArchitecture? {
    if (machine == IMAGE_FILE_MACHINE_ARM64EC) {
        return SubArchitecture.Arm64EC;
    }
    return null;
}

/// Return true if the COFF/PE `Machine` is a 64-bit architecture.
@cfg(FEATURE_OBJECT_COFF)
pub fn coffMachineIs64(machine: u16): bool {
    return machine == IMAGE_FILE_MACHINE_AMD64
        || machine == IMAGE_FILE_MACHINE_ARM64
        || machine == IMAGE_FILE_MACHINE_ARM64EC
        || machine == IMAGE_FILE_MACHINE_RISCV64
        || machine == IMAGE_FILE_MACHINE_LOONGARCH64;
}

// ============================================================================
// Parsed COFF Header, Section, Symbol, COMDAT, and ImportFile
// ============================================================================

/// Decoded standard COFF or COFF bigobj file header implementing `CoffHeader`.
@cfg(FEATURE_OBJECT_COFF)
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ParsedCoffHeader {
    /// True if bigobj format (`AnonObjectHeaderBigobj`).
    pub is_bigobj: bool = false,
    /// Machine type.
    pub machine_id: u16 = 0,
    /// Number of sections.
    pub num_sections: u32 = 0,
    /// Timestamp.
    pub timestamp: u32 = 0,
    /// Symbol table file offset.
    pub symtab_offset: u32 = 0,
    /// Number of symbols.
    pub num_symbols: u32 = 0,
    /// Optional header size.
    pub opt_header_size: u16 = 0,
    /// File characteristics.
    pub file_characteristics: u16 = 0,
    /// Header size in bytes (20 for standard COFF, 56 for bigobj).
    pub header_size: usize = 20,

    /// Parse a standard COFF or bigobj header from `data` at `offset`.
    pub static fn parse(data: []const u8, offset: usize): ReadObjError!ParsedCoffHeader {
        if (offset + 20 > data.len) {
            return ReadObjError.UnexpectedEof;
        }
        const sig1 = coffReadU16(data, offset)?;
        const sig2 = coffReadU16(data, offset + 2)?;
        if (sig1 == 0 && sig2 == IMPORT_OBJECT_HDR_SIG2) {
            // Bigobj header (56 bytes)
            if (offset + 56 > data.len) {
                return ReadObjError.UnexpectedEof;
            }
            const ver = coffReadU16(data, offset + 4)?;
            if (ver < 2) {
                return ReadObjError.InvalidHeader;
            }
            return ParsedCoffHeader {
                is_bigobj: true,
                machine_id: coffReadU16(data, offset + 6)?,
                timestamp: coffReadU32(data, offset + 8)?,
                num_sections: coffReadU32(data, offset + 44)?,
                symtab_offset: coffReadU32(data, offset + 48)?,
                num_symbols: coffReadU32(data, offset + 52)?,
                opt_header_size: 0,
                file_characteristics: 0,
                header_size: 56,
            };
        }
        return ParsedCoffHeader {
            is_bigobj: false,
            machine_id: sig1,
            num_sections: sig2 as u32,
            timestamp: coffReadU32(data, offset + 4)?,
            symtab_offset: coffReadU32(data, offset + 8)?,
            num_symbols: coffReadU32(data, offset + 12)?,
            opt_header_size: coffReadU16(data, offset + 16)?,
            file_characteristics: coffReadU16(data, offset + 18)?,
            header_size: 20,
        };
    }
}

impl CoffHeader for ParsedCoffHeader {
    fn isBigobj(): bool { return _.is_bigobj; }
    fn machine(): u16 { return _.machine_id; }
    fn numberOfSections(): u32 { return _.num_sections; }
    fn timeDateStamp(): u32 { return _.timestamp; }
    fn pointerToSymbolTable(): u32 { return _.symtab_offset; }
    fn numberOfSymbols(): u32 { return _.num_symbols; }
    fn sizeOfOptionalHeader(): u16 { return _.opt_header_size; }
    fn characteristics(): u16 { return _.file_characteristics; }
}

/// Decoded 40-byte COFF/PE `ImageSectionHeader`.
@cfg(FEATURE_OBJECT_COFF)
@[derive(Clone, Copy, Debug)]
pub struct ParsedCoffSectionHeader {
    /// Raw 8-byte section name field.
    pub raw_name: [8]u8,
    /// Virtual size in memory.
    pub virtual_size: u32 = 0,
    /// Virtual address (RVA in PE).
    pub virtual_address: u32 = 0,
    /// Size of raw data in file.
    pub size_of_raw_data: u32 = 0,
    /// File pointer to raw data.
    pub pointer_to_raw_data: u32 = 0,
    /// File pointer to relocations.
    pub pointer_to_relocations: u32 = 0,
    /// File pointer to line numbers.
    pub pointer_to_linenumbers: u32 = 0,
    /// Number of relocations.
    pub number_of_relocations: u16 = 0,
    /// Number of line numbers.
    pub number_of_linenumbers: u16 = 0,
    /// Section characteristics (`IMAGE_SCN_*`).
    pub characteristics: u32 = 0,

    /// Parse a 40-byte COFF/PE section header from `data` at `off`.
    pub static fn parse(data: []const u8, off: usize): ReadObjError!ParsedCoffSectionHeader {
        if (off + 40 > data.len) {
            return ReadObjError.UnexpectedEof;
        }
        const rn: [8]u8 = [
            data[off], data[off + 1], data[off + 2], data[off + 3],
            data[off + 4], data[off + 5], data[off + 6], data[off + 7],
        ];
        return ParsedCoffSectionHeader {
            raw_name: rn,
            virtual_size: coffReadU32(data, off + 8)?,
            virtual_address: coffReadU32(data, off + 12)?,
            size_of_raw_data: coffReadU32(data, off + 16)?,
            pointer_to_raw_data: coffReadU32(data, off + 20)?,
            pointer_to_relocations: coffReadU32(data, off + 24)?,
            pointer_to_linenumbers: coffReadU32(data, off + 28)?,
            number_of_relocations: coffReadU16(data, off + 32)?,
            number_of_linenumbers: coffReadU16(data, off + 34)?,
            characteristics: coffReadU32(data, off + 36)?,
        };
    }

    /// Resolve the section name, expanding `/<decimal>` offsets from the COFF string table.
    pub fn resolveName(strings: StringTable): ReadObjError![]const u8 {
        const trimmed = trimNulBytes(_.raw_name[0..8]);
        if (trimmed.len > 1 && trimmed[0] == 0x2F && trimmed[1] >= 0x30 && trimmed[1] <= 0x39) {
            const str_off = (parseDecimalU64(trimmed[1..trimmed.len])?) as u32;
            return strings.get(str_off);
        }
        return trimmed;
    }

    /// Classify COFF/PE section characteristics into a `SectionKind`.
    pub fn classifyKind(): SectionKind {
        if ((_.characteristics & IMAGE_SCN_LNK_INFO) != 0) {
            return SectionKind.linker();
        }
        if ((_.characteristics & IMAGE_SCN_CNT_CODE) != 0 || (_.characteristics & IMAGE_SCN_MEM_EXECUTE) != 0) {
            return SectionKind.text();
        }
        if ((_.characteristics & IMAGE_SCN_CNT_UNINITIALIZED_DATA) != 0) {
            return SectionKind.uninitializedData();
        }
        if ((_.characteristics & IMAGE_SCN_MEM_DISCARDABLE) != 0) {
            return SectionKind.debug();
        }
        if ((_.characteristics & IMAGE_SCN_CNT_INITIALIZED_DATA) != 0) {
            if ((_.characteristics & IMAGE_SCN_MEM_WRITE) != 0) {
                return SectionKind.data();
            }
            return SectionKind.readOnlyData();
        }
        return SectionKind.other();
    }

    /// Extract section alignment in bytes from `IMAGE_SCN_ALIGN_*` bits.
    pub fn sectionAlign(): u64 {
        const bits = (_.characteristics >> 20) & 0x0F;
        if (bits == 0) { return 1; }
        return (1 as u64) << ((bits - 1) as u6);
    }
}

/// A COFF section implementing `ObjectSection` (`object::read::coff::CoffSection`).
@cfg(FEATURE_OBJECT_COFF)
@[derive(Clone, Copy, Debug)]
pub struct CoffSection {
    /// Complete COFF file bytes.
    pub file_data: []const u8,
    /// 1-based section index.
    pub section_index: SectionIndex = SectionIndex { index: 0 },
    /// Decoded section header.
    pub header: ParsedCoffSectionHeader,
    /// Resolved section name.
    pub name: []const u8,
}

impl ObjectSection for CoffSection {
    fn index(): SectionIndex { return _.section_index; }
    fn address(): u64 { return _.header.virtual_address as u64; }
    fn size(): u64 { return _.header.size_of_raw_data as u64; }
    fn alignment(): u64 { return _.header.sectionAlign(); }
    fn fileRange(): FileRange? {
        if (_.header.pointer_to_raw_data == 0) { return null; }
        return FileRange {
            offset: _.header.pointer_to_raw_data as u64,
            size: _.header.size_of_raw_data as u64,
        };
    }
    fn data(): ReadObjError![]const u8 {
        if (_.header.pointer_to_raw_data == 0) {
            return _.file_data[0..0];
        }
        const start = _.header.pointer_to_raw_data as usize;
        const byte_len = _.header.size_of_raw_data as usize;
        if (start > _.file_data.len || byte_len > _.file_data.len - start) {
            return ReadObjError.UnexpectedEof;
        }
        return _.file_data[start..(start + byte_len)];
    }
    fn dataRange(range_addr: u64, range_size: u64): ReadObjError!([]const u8)? {
        const base = _.header.virtual_address as u64;
        if (range_addr < base) { return null; }
        const rel = range_addr - base;
        const raw = _.data()?;
        if ((rel as usize) > raw.len || (range_size as usize) > raw.len - (rel as usize)) {
            return null;
        }
        return raw[(rel as usize)..((rel + range_size) as usize)];
    }
    fn compressedFileRange(): ReadObjError!CompressedFileRange {
        if (_.header.pointer_to_raw_data == 0) {
            return CompressedFileRange.none(0, 0);
        }
        return CompressedFileRange.none(_.header.pointer_to_raw_data as u64, _.header.size_of_raw_data as u64);
    }
    fn compressedData(): ReadObjError!CompressedData {
        const raw = _.data()?;
        return CompressedData.none(raw);
    }
    fn nameBytes(): ReadObjError![]const u8 { return _.name; }
    fn segmentNameBytes(): ReadObjError!([]const u8)? { return null; }
    fn kind(): SectionKind { return _.header.classifyKind(); }
    fn relocationCount(): usize { return _.header.number_of_relocations as usize; }
    fn flags(): SectionFlags { return SectionFlags.coff(_.header.characteristics); }
}

/// Decoded COFF symbol (18-byte standard or 20-byte bigobj) implementing `ImageSymbol` and `ObjectSymbol`.
@cfg(FEATURE_OBJECT_COFF)
@[derive(Clone, Copy, Debug)]
pub struct ParsedCoffSymbol {
    /// Symbol table index.
    pub sym_index: SymbolIndex = SymbolIndex { index: 0 },
    /// Raw 8-byte name field.
    pub raw_name: [8]u8,
    /// Resolved symbol name bytes.
    pub name: []const u8,
    /// Symbol value.
    pub sym_value: u32 = 0,
    /// Signed section number.
    pub sec_num: i32 = 0,
    /// Symbol type word.
    pub sym_type: u16 = 0,
    /// Storage class.
    pub storage_class: u8 = 0,
    /// Number of auxiliary symbols.
    pub num_aux: u8 = 0,

    /// Parse a standard 18-byte or bigobj 20-byte COFF symbol at `off`.
    pub static fn parse(data: []const u8, off: usize, sym_idx: usize, strings: StringTable, is_bigobj: bool): ReadObjError!ParsedCoffSymbol {
        const entry_sz: usize = if (is_bigobj) 20 else 18;
        if (off + entry_sz > data.len) {
            return ReadObjError.UnexpectedEof;
        }
        const rn: [8]u8 = [
            data[off], data[off + 1], data[off + 2], data[off + 3],
            data[off + 4], data[off + 5], data[off + 6], data[off + 7],
        ];
        const val = coffReadU32(data, off + 8)?;
        let sec: i32 = 0;
        let ty: u16 = 0;
        let sc: u8 = 0;
        let aux: u8 = 0;
        if (is_bigobj) {
            sec = (coffReadU32(data, off + 12)?) as i32;
            ty = coffReadU16(data, off + 16)?;
            sc = data[off + 18];
            aux = data[off + 19];
        } else {
            sec = ((coffReadU16(data, off + 12)?) as i16) as i32;
            ty = coffReadU16(data, off + 14)?;
            sc = data[off + 16];
            aux = data[off + 17];
        }
        let sname = trimNulBytes(rn[0..8]);
        if (rn[0] == 0 && rn[1] == 0 && rn[2] == 0 && rn[3] == 0) {
            const str_off = coffReadU32(data, off + 4)?;
            sname = strings.get(str_off) catch data[0..0];
        }
        return ParsedCoffSymbol {
            sym_index: SymbolIndex.new(sym_idx),
            raw_name: rn,
            name: sname,
            sym_value: val,
            sec_num: sec,
            sym_type: ty,
            storage_class: sc,
            num_aux: aux,
        };
    }
}

impl ImageSymbol for ParsedCoffSymbol {
    fn rawName(): [8]u8 { return _.raw_name; }
    fn value(): u32 { return _.sym_value; }
    fn sectionNumber(): i32 { return _.sec_num; }
    fn typ(): u16 { return _.sym_type; }
    fn storageClass(): u8 { return _.storage_class; }
    fn numberOfAuxSymbols(): u8 { return _.num_aux; }
}

impl ObjectSymbol for ParsedCoffSymbol {
    fn index(): SymbolIndex { return _.sym_index; }
    fn nameBytes(): ReadObjError![]const u8 { return _.name; }
    fn address(): u64 { return _.sym_value as u64; }
    fn size(): u64 { return 0; }
    fn kind(): SymbolKind {
        if (_.storage_class == IMAGE_SYM_CLASS_FILE) { return SymbolKind.File; }
        if (_.storage_class == IMAGE_SYM_CLASS_LABEL) { return SymbolKind.Label; }
        if (_.storage_class == IMAGE_SYM_CLASS_SECTION) { return SymbolKind.Section; }
        if (((_.sym_type >> 4) & 0x0F) == 2) { return SymbolKind.Text; }
        return SymbolKind.Data;
    }
    fn section(): SymbolSection {
        if (_.sec_num == 0) {
            if (_.sym_value != 0) { return SymbolSection.common(); }
            return SymbolSection.undefinedSection();
        }
        if (_.sec_num == -1) { return SymbolSection.absolute(); }
        if (_.sec_num == -2) { return SymbolSection.none(); }
        if (_.sec_num > 0) { return SymbolSection.inSection(SectionIndex.new(_.sec_num as usize)); }
        return SymbolSection.unknown();
    }
    fn sectionIndex(): SectionIndex? { return _.section().index(); }
    fn isUndefined(): bool { return _.sec_num == 0 && _.sym_value == 0; }
    fn isDefinition(): bool { return _.sec_num > 0 || _.sec_num == -1; }
    fn isCommon(): bool { return _.sec_num == 0 && _.sym_value != 0; }
    fn isWeak(): bool { return _.storage_class == IMAGE_SYM_CLASS_WEAK_EXTERNAL; }
    fn scope(): SymbolScope {
        if (_.storage_class == IMAGE_SYM_CLASS_EXTERNAL || _.storage_class == IMAGE_SYM_CLASS_WEAK_EXTERNAL) {
            return SymbolScope.Linkage;
        }
        if (_.storage_class == IMAGE_SYM_CLASS_STATIC || _.storage_class == IMAGE_SYM_CLASS_LABEL) {
            return SymbolScope.Compilation;
        }
        return SymbolScope.Unknown;
    }
    fn isGlobal(): bool {
        return _.storage_class == IMAGE_SYM_CLASS_EXTERNAL || _.storage_class == IMAGE_SYM_CLASS_WEAK_EXTERNAL;
    }
    fn isLocal(): bool {
        return _.storage_class == IMAGE_SYM_CLASS_STATIC || _.storage_class == IMAGE_SYM_CLASS_LABEL;
    }
    fn flags(): SymbolFlags { return SymbolFlags.none(); }
}

/// COFF symbol table view implementing `ObjectSymbolTable`.
@cfg(FEATURE_OBJECT_COFF)
@[derive(Clone, Copy, Debug)]
pub struct CoffSymbolTable {
    /// Raw symbol table bytes.
    pub data: []const u8,
    /// Associated COFF string table.
    pub strings: StringTable,
    /// Number of symbol entries.
    pub count: usize = 0,
    /// True for bigobj (20-byte entries), false for standard COFF (18-byte entries).
    pub is_bigobj: bool = false,

    /// Parse symbol at `idx`.
    pub fn symbolByIndex(idx: SymbolIndex): ReadObjError!ParsedCoffSymbol {
        const esz: usize = if (_.is_bigobj) 20 else 18;
        return ParsedCoffSymbol.parse(_.data, idx.index * esz, idx.index, _.strings, _.is_bigobj);
    }
}

impl ObjectSymbolTable for CoffSymbolTable {
    fn len(): usize { return _.count; }
    fn isEmpty(): bool { return _.count == 0; }
    fn hasSymbol(idx: SymbolIndex): bool { return idx.index < _.count; }
}

/// COFF COMDAT section group implementing `ObjectComdat`.
@cfg(FEATURE_OBJECT_COFF)
@[derive(Clone, Copy, Debug)]
pub struct CoffComdat {
    /// Selection byte (`IMAGE_COMDAT_SELECT_*`).
    pub selection: u8 = 0,
    /// Defining symbol index.
    pub sym_index: SymbolIndex = SymbolIndex { index: 0 },
    /// Symbol name bytes.
    pub name: []const u8,
    /// Number of grouped sections.
    pub sec_count: usize = 1,
}

impl ObjectComdat for CoffComdat {
    fn kind(): ComdatKind {
        match (_.selection) {
            IMAGE_COMDAT_SELECT_NODUPLICATES => { return ComdatKind.NoDuplicates; }
            IMAGE_COMDAT_SELECT_ANY => { return ComdatKind.Any; }
            IMAGE_COMDAT_SELECT_SAME_SIZE => { return ComdatKind.SameSize; }
            IMAGE_COMDAT_SELECT_EXACT_MATCH => { return ComdatKind.ExactMatch; }
            IMAGE_COMDAT_SELECT_LARGEST => { return ComdatKind.Largest; }
            IMAGE_COMDAT_SELECT_NEWEST => { return ComdatKind.Newest; }
            _ => { return ComdatKind.Unknown; }
        }
    }
    fn symbol(): SymbolIndex { return _.sym_index; }
    fn nameBytes(): ReadObjError![]const u8 { return _.name; }
    fn sectionCount(): usize { return _.sec_count; }
}

/// Decode a COFF relocation type for `machine` into generic `RelocationFlags`.
@cfg(FEATURE_OBJECT_COFF)
pub fn decodeCoffRelocationFlags(machine: u16, typ: u16): RelocationFlags {
    if (machine == IMAGE_FILE_MACHINE_AMD64) {
        match (typ) {
            IMAGE_REL_AMD64_ADDR64 => { return RelocationFlags.generic(RelocationKind.Absolute, RelocationEncoding.Generic, 64); }
            IMAGE_REL_AMD64_ADDR32 => { return RelocationFlags.generic(RelocationKind.Absolute, RelocationEncoding.Generic, 32); }
            IMAGE_REL_AMD64_ADDR32NB => { return RelocationFlags.generic(RelocationKind.ImageOffset, RelocationEncoding.Generic, 32); }
            IMAGE_REL_AMD64_REL32 => { return RelocationFlags.generic(RelocationKind.Relative, RelocationEncoding.Generic, 32); }
            IMAGE_REL_AMD64_SECTION => { return RelocationFlags.generic(RelocationKind.SectionIndex, RelocationEncoding.Generic, 16); }
            IMAGE_REL_AMD64_SECREL => { return RelocationFlags.generic(RelocationKind.SectionOffset, RelocationEncoding.Generic, 32); }
            _ => { return RelocationFlags.coff(typ); }
        }
    }
    if (machine == IMAGE_FILE_MACHINE_I386) {
        match (typ) {
            IMAGE_REL_I386_DIR32 => { return RelocationFlags.generic(RelocationKind.Absolute, RelocationEncoding.Generic, 32); }
            IMAGE_REL_I386_DIR32NB => { return RelocationFlags.generic(RelocationKind.ImageOffset, RelocationEncoding.Generic, 32); }
            IMAGE_REL_I386_SECTION => { return RelocationFlags.generic(RelocationKind.SectionIndex, RelocationEncoding.Generic, 16); }
            IMAGE_REL_I386_SECREL => { return RelocationFlags.generic(RelocationKind.SectionOffset, RelocationEncoding.Generic, 32); }
            IMAGE_REL_I386_REL32 => { return RelocationFlags.generic(RelocationKind.Relative, RelocationEncoding.Generic, 32); }
            _ => { return RelocationFlags.coff(typ); }
        }
    }
    if (machine == IMAGE_FILE_MACHINE_ARM64 || machine == IMAGE_FILE_MACHINE_ARM64EC) {
        match (typ) {
            IMAGE_REL_ARM64_ADDR64 => { return RelocationFlags.generic(RelocationKind.Absolute, RelocationEncoding.Generic, 64); }
            IMAGE_REL_ARM64_ADDR32 => { return RelocationFlags.generic(RelocationKind.Absolute, RelocationEncoding.Generic, 32); }
            IMAGE_REL_ARM64_ADDR32NB => { return RelocationFlags.generic(RelocationKind.ImageOffset, RelocationEncoding.Generic, 32); }
            IMAGE_REL_ARM64_BRANCH26 => { return RelocationFlags.generic(RelocationKind.PltRelative, RelocationEncoding.AArch64Call, 26); }
            IMAGE_REL_ARM64_SECREL => { return RelocationFlags.generic(RelocationKind.SectionOffset, RelocationEncoding.Generic, 32); }
            IMAGE_REL_ARM64_SECTION => { return RelocationFlags.generic(RelocationKind.SectionIndex, RelocationEncoding.Generic, 16); }
            IMAGE_REL_ARM64_REL32 => { return RelocationFlags.generic(RelocationKind.Relative, RelocationEncoding.Generic, 32); }
            _ => { return RelocationFlags.coff(typ); }
        }
    }
    return RelocationFlags.coff(typ);
}

/// Iterator over 10-byte COFF relocations in a section.
@cfg(FEATURE_OBJECT_COFF)
@[derive(Clone, Copy, Debug)]
pub struct CoffRelocationIterator {
    /// Raw relocation table bytes.
    pub data: []const u8,
    /// Target COFF machine type.
    pub machine: u16 = IMAGE_FILE_MACHINE_AMD64,
    /// Current byte offset.
    pub offset: usize = 0,

    /// Return the next decoded `Relocation`, or `null` when done.
    pub fn next(*_): ReadObjError!Relocation? {
        if (_.offset + 10 > _.data.len) {
            return null;
        }
        const vaddr = coffReadU32(_.data, _.offset)?;
        const sym_idx = coffReadU32(_.data, _.offset + 4)?;
        const typ = coffReadU16(_.data, _.offset + 8)?;
        _.offset += 10;
        return Relocation {
            offset: vaddr as u64,
            target: RelocationTarget.symbol(SymbolIndex.new(sym_idx as usize)),
            addend: 0,
            implicit_addend: true,
            flags: decodeCoffRelocationFlags(_.machine, typ),
        };
    }
}

/// A parsed COFF relocatable object file implementing `Object` (`object::read::coff::CoffFile`).
@cfg(FEATURE_OBJECT_COFF)
@[derive(Clone, Copy, Debug)]
pub struct CoffFile {
    /// Complete file bytes.
    pub data: []const u8,
    /// Decoded COFF or bigobj header.
    pub header: ParsedCoffHeader,
    /// Section table start offset.
    pub sections_offset: usize = 20,
    /// COFF string table.
    pub strings: StringTable,

    /// Parse a COFF or bigobj file from `data`.
    pub static fn parse(data: []const u8): ReadObjError!CoffFile {
        const hdr = ParsedCoffHeader.parse(data, 0)?;
        const sec_off = hdr.header_size + (hdr.opt_header_size as usize);
        let strtab = StringTable.new(data[0..0]);
        if (hdr.symtab_offset != 0) {
            const sym_esz: usize = if (hdr.is_bigobj) 20 else 18;
            const str_start = (hdr.symtab_offset as usize) + (hdr.num_symbols as usize) * sym_esz;
            if (str_start + 4 <= data.len) {
                const str_len = (coffReadU32(data, str_start)?) as usize;
                const str_end = if (str_start + str_len <= data.len) (str_start + str_len) else data.len;
                strtab = StringTable.new(data[str_start..str_end]);
            }
        }
        return CoffFile {
            data: data,
            header: hdr,
            sections_offset: sec_off,
            strings: strtab,
        };
    }

    /// Parse the `idx`-th COFF section (0-based).
    pub fn sectionAt(idx: usize): ReadObjError!CoffSection? {
        if (idx >= (_.header.num_sections as usize)) {
            return null;
        }
        const sh = ParsedCoffSectionHeader.parse(_.data, _.sections_offset + idx * 40)?;
        const sname = sh.resolveName(_.strings) catch _.data[0..0];
        return CoffSection {
            file_data: _.data,
            section_index: SectionIndex.new(idx + 1),
            header: sh,
            name: sname,
        };
    }

    /// Return the COFF symbol table view.
    pub fn symbolTable(): CoffSymbolTable {
        const sym_esz: usize = if (_.header.is_bigobj) 20 else 18;
        const start = _.header.symtab_offset as usize;
        const total = (_.header.num_symbols as usize) * sym_esz;
        if (start == 0 || start > _.data.len || total > _.data.len - start) {
            return CoffSymbolTable { data: _.data[0..0], strings: _.strings, count: 0, is_bigobj: _.header.is_bigobj };
        }
        return CoffSymbolTable {
            data: _.data[start..(start + total)],
            strings: _.strings,
            count: _.header.num_symbols as usize,
            is_bigobj: _.header.is_bigobj,
        };
    }
}

impl Object for CoffFile {
    fn architecture(): Architecture { return coffMachineArchitecture(_.header.machine_id); }
    fn subArchitecture(): SubArchitecture? { return coffMachineSubArchitecture(_.header.machine_id); }
    fn endianness(): Endianness { return Endianness.Little; }
    fn isLittleEndian(): bool { return true; }
    fn is64(): bool { return coffMachineIs64(_.header.machine_id); }
    fn format(): BinaryFormat { return BinaryFormat.Coff; }
    fn kind(): ObjectKind { return ObjectKind.Relocatable; }
    fn hasDebugSymbols(): bool { return false; }
    fn machUuid(): ReadObjError!([16]u8)? { return null; }
    fn buildId(): ReadObjError!([]const u8)? { return null; }
    fn gnuDebuglink(): ReadObjError!([]const u8)? { return null; }
    fn pdbInfo(): ReadObjError!CodeView? { return null; }
    fn entry(): u64 { return 0; }
    fn relativeAddressBase(): u64 { return 0; }
    fn flags(): FileFlags { return FileFlags.coff(_.header.file_characteristics); }
    fn segmentCount(): usize { return 0; }
    fn sectionCount(): usize { return _.header.num_sections as usize; }
    fn symbolCount(): usize { return _.header.num_symbols as usize; }
    fn dynamicSymbolCount(): usize { return 0; }
    fn comdatCount(): usize { return 0; }
}

/// Windows COFF short import library file (`object::read::coff::ImportFile`).
@cfg(FEATURE_OBJECT_COFF)
@[derive(Clone, Copy, Debug)]
pub struct CoffImportFile {
    /// Target machine ID.
    pub machine: u16 = 0,
    /// Import type (code, data, const).
    pub import_type: u16 = 0,
    /// Import name type (ordinal, name, no-prefix, undecorate).
    pub name_type: u16 = 0,
    /// Ordinal or hint value.
    pub ordinal_or_hint: u16 = 0,
    /// Symbol name bytes.
    pub symbol_name: []const u8,
    /// DLL name bytes.
    pub dll_name: []const u8,

    /// Parse a 20-byte COFF short import object header and trailing symbol/DLL strings.
    pub static fn parse(data: []const u8): ReadObjError!CoffImportFile {
        if (data.len < 20) { return ReadObjError.UnexpectedEof; }
        const sig1 = coffReadU16(data, 0)?;
        const sig2 = coffReadU16(data, 2)?;
        const ver = coffReadU16(data, 4)?;
        if (sig1 != 0 || sig2 != IMPORT_OBJECT_HDR_SIG2 || ver != 0) {
            return ReadObjError.InvalidHeader;
        }
        const mach = coffReadU16(data, 6)?;
        const ord = coffReadU16(data, 16)?;
        const flags_w = coffReadU16(data, 18)?;
        let pos: usize = 20;
        let s_end = pos;
        while (s_end < data.len && data[s_end] != 0) { s_end += 1; }
        const sym = data[pos..s_end];
        pos = if (s_end < data.len) (s_end + 1) else data.len;
        let d_end = pos;
        while (d_end < data.len && data[d_end] != 0) { d_end += 1; }
        const dll = data[pos..d_end];
        return CoffImportFile {
            machine: mach,
            import_type: flags_w & 0x03,
            name_type: (flags_w >> 2) & 0x07,
            ordinal_or_hint: ord,
            symbol_name: sym,
            dll_name: dll,
        };
    }

    /// Return the target `Architecture` of this import file.
    pub fn architecture(): Architecture {
        return coffMachineArchitecture(_.machine);
    }
}
