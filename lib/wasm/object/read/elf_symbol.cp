// Source: crates.io/object (https://github.com/gimli-rs/object)
// ELF32/ELF64 symbol tables, symbols, and relocation decoding across
// x86, x86_64, ARM, AArch64, RISC-V, MIPS, PowerPC, s390x, LoongArch, and SPARC
// mirroring `object::read::elf::{symbol, relocation}`.

import {
    Architecture,
    Endianness,
    RelocationEncoding,
    RelocationFlags,
    RelocationKind,
    SymbolFlags,
    SymbolKind,
    SymbolScope,
} from "../common.cp";
import {
    STB_LOCAL,
    STB_GLOBAL,
    STB_WEAK,
    STT_NOTYPE,
    STT_OBJECT,
    STT_FUNC,
    STT_SECTION,
    STT_FILE,
    STT_COMMON,
    STT_TLS,
    STV_DEFAULT,
    STV_INTERNAL,
    STV_HIDDEN,
    STV_PROTECTED,
    SHN_UNDEF,
    SHN_ABS,
    SHN_COMMON,
    SHN_XINDEX,
    R_386_32,
    R_386_PC32,
    R_386_GOT32,
    R_386_PLT32,
    R_386_GOTOFF,
    R_386_GOTPC,
    R_X86_64_64,
    R_X86_64_PC32,
    R_X86_64_GOT32,
    R_X86_64_PLT32,
    R_X86_64_GOTPCREL,
    R_X86_64_32,
    R_X86_64_32S,
    R_X86_64_16,
    R_X86_64_PC16,
    R_X86_64_8,
    R_X86_64_PC8,
    R_X86_64_PC64,
    R_X86_64_GOTOFF64,
    R_X86_64_GOTPC32,
    R_X86_64_GOTPCRELX,
    R_X86_64_REX_GOTPCRELX,
    R_AARCH64_ABS64,
    R_AARCH64_ABS32,
    R_AARCH64_ABS16,
    R_AARCH64_PREL64,
    R_AARCH64_PREL32,
    R_AARCH64_PREL16,
    R_AARCH64_CALL26,
    R_AARCH64_JUMP26,
    R_ARM_ABS32,
    R_ARM_REL32,
    R_ARM_PC24,
    R_ARM_CALL,
    R_ARM_JUMP24,
    R_RISCV_32,
    R_RISCV_64,
    R_RISCV_32_PCREL,
    R_PPC_ADDR32,
    R_PPC_REL32,
    R_PPC64_ADDR64,
    R_PPC64_REL32,
    R_PPC64_REL64,
    R_390_32,
    R_390_64,
    R_390_PC32,
    R_390_PC32DBL,
    R_390_PC64,
    R_LARCH_32,
    R_LARCH_64,
    R_LARCH_32_PCREL,
    R_LARCH_B26,
} from "../elf.cp";
import {
    ReadObjError,
    Relocation,
    RelocationTarget,
    SectionIndex,
    StringTable,
    SymbolIndex,
    SymbolSection,
} from "./mod.cp";
import { ObjectSymbol, ObjectSymbolTable } from "./traits.cp";
import { elfReadU16, elfReadU32, elfReadU64 } from "./elf_file.cp";

const FEATURE_OBJECT_ELF: bool = true;

// ============================================================================
// ELF Symbol & Relocation Traits (Sym, Rel, Rela, Relr)
// ============================================================================

/// A trait for generic access to `ElfSym32` and `ElfSym64` (`object::read::elf::Sym`).
@cfg(FEATURE_OBJECT_ELF)
pub trait ElfSym {
    /// String table offset of symbol name (`st_name`).
    fn stName(): u32;
    /// Symbol type and binding attributes (`st_info`).
    fn stInfo(): u8;
    /// Symbol binding (`st_info >> 4`).
    fn stBind(): u8;
    /// Symbol type (`st_info & 0x0F`).
    fn stType(): u8;
    /// Symbol visibility (`st_other`).
    fn stOther(): u8;
    /// Section header table index (`st_shndx`).
    fn stShndx(): u16;
    /// Symbol value / virtual address (`st_value`).
    fn stValue(): u64;
    /// Symbol size in bytes (`st_size`).
    fn stSize(): u64;
}

/// A trait for generic access to `ElfRel32` and `ElfRel64` (`object::read::elf::Rel`).
@cfg(FEATURE_OBJECT_ELF)
pub trait ElfRel {
    /// Relocation offset (`r_offset`).
    fn rOffset(): u64;
    /// Combined symbol + type field (`r_info`).
    fn rInfo(): u64;
    /// Symbol index extracted from `r_info`.
    fn rSym(): u32;
    /// Relocation type extracted from `r_info`.
    fn rType(): u32;
}

/// A trait for generic access to `ElfRela32` and `ElfRela64` (`object::read::elf::Rela`).
@cfg(FEATURE_OBJECT_ELF)
pub trait ElfRela {
    /// Relocation offset (`r_offset`).
    fn rOffset(): u64;
    /// Combined symbol + type field (`r_info`).
    fn rInfo(): u64;
    /// Explicit signed addend (`r_addend`).
    fn rAddend(): i64;
    /// Symbol index extracted from `r_info`.
    fn rSym(): u32;
    /// Relocation type extracted from `r_info`.
    fn rType(): u32;
}

/// A trait for generic access to `ElfRelr32` and `ElfRelr64` (`object::read::elf::Relr`).
@cfg(FEATURE_OBJECT_ELF)
pub trait ElfRelr {
    /// Raw RELR entry word.
    fn getValue(): u64;
    /// Return true if this RELR entry is a bitmap (odd value), false if it is an address.
    fn isBitmap(): bool;
}

// ============================================================================
// Parsed ELF Symbol & Symbol Table
// ============================================================================

/// Decoded ELF32 or ELF64 symbol entry implementing `ElfSym` and `ObjectSymbol`.
@cfg(FEATURE_OBJECT_ELF)
@[derive(Clone, Copy, Debug)]
pub struct ParsedElfSym {
    /// Index of this symbol in its symbol table.
    pub sym_index: SymbolIndex = SymbolIndex { index: 0 },
    /// String table offset.
    pub st_name: u32 = 0,
    /// `st_info` byte.
    pub st_info: u8 = 0,
    /// `st_other` byte.
    pub st_other: u8 = 0,
    /// Section header index (`st_shndx`).
    pub st_shndx: u16 = 0,
    /// Resolved extended section index (when `st_shndx == SHN_XINDEX`).
    pub ext_shndx: u32 = 0,
    /// Virtual address / value.
    pub st_value: u64 = 0,
    /// Size in bytes.
    pub st_size: u64 = 0,
    /// Resolved name bytes from the string table.
    pub name: []const u8,

    /// Parse an ELF32 or ELF64 symbol entry at `off`.
    pub static fn parse(data: []const u8, off: usize, sym_idx: usize, strtab: StringTable, is_64: bool, endian: Endianness): ReadObjError!ParsedElfSym {
        if (is_64) {
            if (off + 24 > data.len) { return ReadObjError.UnexpectedEof; }
            const name_off = elfReadU32(data, off, endian)?;
            const info = data[off + 4];
            const other = data[off + 5];
            const shndx = elfReadU16(data, off + 6, endian)?;
            const val = elfReadU64(data, off + 8, endian)?;
            const sz = elfReadU64(data, off + 16, endian)?;
            const sname = strtab.get(name_off) catch data[0..0];
            return ParsedElfSym {
                sym_index: SymbolIndex.new(sym_idx),
                st_name: name_off,
                st_info: info,
                st_other: other,
                st_shndx: shndx,
                ext_shndx: shndx as u32,
                st_value: val,
                st_size: sz,
                name: sname,
            };
        }
        if (off + 16 > data.len) { return ReadObjError.UnexpectedEof; }
        const name_off = elfReadU32(data, off, endian)?;
        const val = (elfReadU32(data, off + 4, endian)?) as u64;
        const sz = (elfReadU32(data, off + 8, endian)?) as u64;
        const info = data[off + 12];
        const other = data[off + 13];
        const shndx = elfReadU16(data, off + 14, endian)?;
        const sname = strtab.get(name_off) catch data[0..0];
        return ParsedElfSym {
            sym_index: SymbolIndex.new(sym_idx),
            st_name: name_off,
            st_info: info,
            st_other: other,
            st_shndx: shndx,
            ext_shndx: shndx as u32,
            st_value: val,
            st_size: sz,
            name: sname,
        };
    }
}

impl ElfSym for ParsedElfSym {
    fn stName(): u32 { return _.st_name; }
    fn stInfo(): u8 { return _.st_info; }
    fn stBind(): u8 { return _.st_info >> 4; }
    fn stType(): u8 { return _.st_info & 0x0F; }
    fn stOther(): u8 { return _.st_other; }
    fn stShndx(): u16 { return _.st_shndx; }
    fn stValue(): u64 { return _.st_value; }
    fn stSize(): u64 { return _.st_size; }
}

impl ObjectSymbol for ParsedElfSym {
    fn index(): SymbolIndex { return _.sym_index; }
    fn nameBytes(): ReadObjError![]const u8 { return _.name; }
    fn address(): u64 { return _.st_value; }
    fn size(): u64 { return _.st_size; }
    fn kind(): SymbolKind {
        match (_.st_info & 0x0F) {
            STT_NOTYPE => { return SymbolKind.Unknown; }
            STT_OBJECT => { return SymbolKind.Data; }
            STT_FUNC => { return SymbolKind.Text; }
            STT_SECTION => { return SymbolKind.Section; }
            STT_FILE => { return SymbolKind.File; }
            STT_COMMON => { return SymbolKind.Data; }
            STT_TLS => { return SymbolKind.Tls; }
            _ => { return SymbolKind.Unknown; }
        }
    }
    fn section(): SymbolSection {
        if (_.st_shndx == SHN_UNDEF) { return SymbolSection.undefinedSection(); }
        if (_.st_shndx == SHN_ABS) { return SymbolSection.absolute(); }
        if (_.st_shndx == SHN_COMMON) { return SymbolSection.common(); }
        if (_.st_shndx == SHN_XINDEX) { return SymbolSection.inSection(SectionIndex.new(_.ext_shndx as usize)); }
        return SymbolSection.inSection(SectionIndex.new(_.st_shndx as usize));
    }
    fn sectionIndex(): SectionIndex? {
        return _.section().index();
    }
    fn isUndefined(): bool { return _.st_shndx == SHN_UNDEF; }
    fn isDefinition(): bool {
        return _.st_shndx != SHN_UNDEF && _.st_shndx != SHN_COMMON;
    }
    fn isCommon(): bool { return _.st_shndx == SHN_COMMON; }
    fn isWeak(): bool { return (_.st_info >> 4) == STB_WEAK; }
    fn scope(): SymbolScope {
        if (_.st_shndx == SHN_UNDEF) { return SymbolScope.Unknown; }
        if ((_.st_info >> 4) == STB_LOCAL) { return SymbolScope.Compilation; }
        const vis = _.st_other & 0x03;
        if (vis == STV_HIDDEN || vis == STV_INTERNAL) { return SymbolScope.Linkage; }
        return SymbolScope.Dynamic;
    }
    fn isGlobal(): bool { return (_.st_info >> 4) != STB_LOCAL; }
    fn isLocal(): bool { return (_.st_info >> 4) == STB_LOCAL; }
    fn flags(): SymbolFlags { return SymbolFlags.elf(_.st_info, _.st_other); }
}

/// ELF symbol table view implementing `ObjectSymbolTable` (`object::read::elf::SymbolTable`).
@cfg(FEATURE_OBJECT_ELF)
@[derive(Clone, Copy, Debug)]
pub struct ElfSymbolTable {
    /// Raw `.symtab` or `.dynsym` bytes.
    pub data: []const u8,
    /// Associated string table (`.strtab` or `.dynstr`).
    pub strings: StringTable,
    /// True if ELF64 (24-byte entries), false if ELF32 (16-byte entries).
    pub is_64: bool = true,
    /// Endianness.
    pub endian: Endianness = Endianness.Little,

    /// Return the byte size of one symbol entry.
    pub fn entrySize(): usize {
        if (_.is_64) { return 24; }
        return 16;
    }

    /// Parse the symbol at `idx`.
    pub fn symbolByIndex(idx: SymbolIndex): ReadObjError!ParsedElfSym {
        const esz = _.entrySize();
        const off = idx.index * esz;
        return ParsedElfSym.parse(_.data, off, idx.index, _.strings, _.is_64, _.endian);
    }
}

impl ObjectSymbolTable for ElfSymbolTable {
    fn len(): usize {
        return _.data.len / _.entrySize();
    }
    fn isEmpty(): bool {
        return _.len() == 0;
    }
    fn hasSymbol(idx: SymbolIndex): bool {
        return idx.index < _.len();
    }
}

// ============================================================================
// Parsed ELF Relocations (Rel, Rela, Relr) & Architecture Decoding
// ============================================================================

/// Decoded ELF `Rel` entry implementing `ElfRel`.
@cfg(FEATURE_OBJECT_ELF)
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ParsedElfRel {
    /// Relocation offset.
    pub offset: u64 = 0,
    /// Raw `r_info`.
    pub info: u64 = 0,
    /// True if ELF64.
    pub is_64: bool = true,

    /// Parse a `Rel` entry at `off`.
    pub static fn parse(data: []const u8, off: usize, is_64: bool, endian: Endianness): ReadObjError!ParsedElfRel {
        if (is_64) {
            return ParsedElfRel {
                offset: elfReadU64(data, off, endian)?,
                info: elfReadU64(data, off + 8, endian)?,
                is_64: true,
            };
        }
        return ParsedElfRel {
            offset: (elfReadU32(data, off, endian)?) as u64,
            info: (elfReadU32(data, off + 4, endian)?) as u64,
            is_64: false,
        };
    }
}

impl ElfRel for ParsedElfRel {
    fn rOffset(): u64 { return _.offset; }
    fn rInfo(): u64 { return _.info; }
    fn rSym(): u32 {
        if (_.is_64) { return (_.info >> 32) as u32; }
        return ((_.info as u32) >> 8);
    }
    fn rType(): u32 {
        if (_.is_64) { return (_.info & 0xFFFFFFFF) as u32; }
        return ((_.info as u32) & 0xFF);
    }
}

/// Decoded ELF `Rela` entry implementing `ElfRela`.
@cfg(FEATURE_OBJECT_ELF)
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ParsedElfRela {
    /// Relocation offset.
    pub offset: u64 = 0,
    /// Raw `r_info`.
    pub info: u64 = 0,
    /// Signed addend.
    pub addend: i64 = 0,
    /// True if ELF64.
    pub is_64: bool = true,

    /// Parse a `Rela` entry at `off`.
    pub static fn parse(data: []const u8, off: usize, is_64: bool, endian: Endianness): ReadObjError!ParsedElfRela {
        if (is_64) {
            return ParsedElfRela {
                offset: elfReadU64(data, off, endian)?,
                info: elfReadU64(data, off + 8, endian)?,
                addend: (elfReadU64(data, off + 16, endian)?) as i64,
                is_64: true,
            };
        }
        return ParsedElfRela {
            offset: (elfReadU32(data, off, endian)?) as u64,
            info: (elfReadU32(data, off + 4, endian)?) as u64,
            addend: ((elfReadU32(data, off + 8, endian)?) as i32) as i64,
            is_64: false,
        };
    }
}

impl ElfRela for ParsedElfRela {
    fn rOffset(): u64 { return _.offset; }
    fn rInfo(): u64 { return _.info; }
    fn rAddend(): i64 { return _.addend; }
    fn rSym(): u32 {
        if (_.is_64) { return (_.info >> 32) as u32; }
        return ((_.info as u32) >> 8);
    }
    fn rType(): u32 {
        if (_.is_64) { return (_.info & 0xFFFFFFFF) as u32; }
        return ((_.info as u32) & 0xFF);
    }
}

/// Decoded ELF `Relr` entry implementing `ElfRelr`.
@cfg(FEATURE_OBJECT_ELF)
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ParsedElfRelr {
    /// Raw RELR entry word.
    pub raw: u64 = 0,
}

impl ElfRelr for ParsedElfRelr {
    fn getValue(): u64 { return _.raw; }
    fn isBitmap(): bool { return (_.raw & 1) != 0; }
}

/// Decode an ELF architecture-specific `r_type` into a generic `RelocationFlags`.
@cfg(FEATURE_OBJECT_ELF)
pub fn decodeElfRelocationFlags(arch: Architecture, r_type: u32): RelocationFlags {
    match (arch) {
        Architecture.X86_64 => {
            match (r_type) {
                R_X86_64_64 => { return RelocationFlags.generic(RelocationKind.Absolute, RelocationEncoding.Generic, 64); }
                R_X86_64_PC32 => { return RelocationFlags.generic(RelocationKind.Relative, RelocationEncoding.Generic, 32); }
                R_X86_64_GOT32 => { return RelocationFlags.generic(RelocationKind.Got, RelocationEncoding.Generic, 32); }
                R_X86_64_PLT32 => { return RelocationFlags.generic(RelocationKind.PltRelative, RelocationEncoding.X86Branch, 32); }
                R_X86_64_GOTPCREL => { return RelocationFlags.generic(RelocationKind.GotRelative, RelocationEncoding.Generic, 32); }
                R_X86_64_32 => { return RelocationFlags.generic(RelocationKind.Absolute, RelocationEncoding.Generic, 32); }
                R_X86_64_32S => { return RelocationFlags.generic(RelocationKind.Absolute, RelocationEncoding.X86Signed, 32); }
                R_X86_64_16 => { return RelocationFlags.generic(RelocationKind.Absolute, RelocationEncoding.Generic, 16); }
                R_X86_64_PC16 => { return RelocationFlags.generic(RelocationKind.Relative, RelocationEncoding.Generic, 16); }
                R_X86_64_8 => { return RelocationFlags.generic(RelocationKind.Absolute, RelocationEncoding.Generic, 8); }
                R_X86_64_PC8 => { return RelocationFlags.generic(RelocationKind.Relative, RelocationEncoding.Generic, 8); }
                R_X86_64_PC64 => { return RelocationFlags.generic(RelocationKind.Relative, RelocationEncoding.Generic, 64); }
                R_X86_64_GOTOFF64 => { return RelocationFlags.generic(RelocationKind.GotBaseOffset, RelocationEncoding.Generic, 64); }
                R_X86_64_GOTPC32 => { return RelocationFlags.generic(RelocationKind.GotBaseRelative, RelocationEncoding.Generic, 32); }
                R_X86_64_GOTPCRELX => { return RelocationFlags.generic(RelocationKind.GotRelative, RelocationEncoding.X86RipRelative, 32); }
                R_X86_64_REX_GOTPCRELX => { return RelocationFlags.generic(RelocationKind.GotRelative, RelocationEncoding.X86RipRelativeMovq, 32); }
                _ => { return RelocationFlags.elf(r_type); }
            }
        }
        Architecture.I386 => {
            match (r_type) {
                R_386_32 => { return RelocationFlags.generic(RelocationKind.Absolute, RelocationEncoding.Generic, 32); }
                R_386_PC32 => { return RelocationFlags.generic(RelocationKind.Relative, RelocationEncoding.Generic, 32); }
                R_386_GOT32 => { return RelocationFlags.generic(RelocationKind.Got, RelocationEncoding.Generic, 32); }
                R_386_PLT32 => { return RelocationFlags.generic(RelocationKind.PltRelative, RelocationEncoding.Generic, 32); }
                R_386_GOTOFF => { return RelocationFlags.generic(RelocationKind.GotBaseOffset, RelocationEncoding.Generic, 32); }
                R_386_GOTPC => { return RelocationFlags.generic(RelocationKind.GotBaseRelative, RelocationEncoding.Generic, 32); }
                _ => { return RelocationFlags.elf(r_type); }
            }
        }
        Architecture.Aarch64 => {
            match (r_type) {
                R_AARCH64_ABS64 => { return RelocationFlags.generic(RelocationKind.Absolute, RelocationEncoding.Generic, 64); }
                R_AARCH64_ABS32 => { return RelocationFlags.generic(RelocationKind.Absolute, RelocationEncoding.Generic, 32); }
                R_AARCH64_ABS16 => { return RelocationFlags.generic(RelocationKind.Absolute, RelocationEncoding.Generic, 16); }
                R_AARCH64_PREL64 => { return RelocationFlags.generic(RelocationKind.Relative, RelocationEncoding.Generic, 64); }
                R_AARCH64_PREL32 => { return RelocationFlags.generic(RelocationKind.Relative, RelocationEncoding.Generic, 32); }
                R_AARCH64_PREL16 => { return RelocationFlags.generic(RelocationKind.Relative, RelocationEncoding.Generic, 16); }
                R_AARCH64_CALL26 => { return RelocationFlags.generic(RelocationKind.PltRelative, RelocationEncoding.AArch64Call, 26); }
                R_AARCH64_JUMP26 => { return RelocationFlags.generic(RelocationKind.PltRelative, RelocationEncoding.AArch64Call, 26); }
                _ => { return RelocationFlags.elf(r_type); }
            }
        }
        Architecture.Arm => {
            match (r_type) {
                R_ARM_ABS32 => { return RelocationFlags.generic(RelocationKind.Absolute, RelocationEncoding.Generic, 32); }
                R_ARM_REL32 => { return RelocationFlags.generic(RelocationKind.Relative, RelocationEncoding.Generic, 32); }
                R_ARM_PC24 => { return RelocationFlags.generic(RelocationKind.Relative, RelocationEncoding.Generic, 24); }
                R_ARM_CALL => { return RelocationFlags.generic(RelocationKind.PltRelative, RelocationEncoding.Generic, 24); }
                R_ARM_JUMP24 => { return RelocationFlags.generic(RelocationKind.PltRelative, RelocationEncoding.Generic, 24); }
                _ => { return RelocationFlags.elf(r_type); }
            }
        }
        Architecture.Riscv64 => {
            match (r_type) {
                R_RISCV_64 => { return RelocationFlags.generic(RelocationKind.Absolute, RelocationEncoding.Generic, 64); }
                R_RISCV_32 => { return RelocationFlags.generic(RelocationKind.Absolute, RelocationEncoding.Generic, 32); }
                R_RISCV_32_PCREL => { return RelocationFlags.generic(RelocationKind.Relative, RelocationEncoding.Generic, 32); }
                _ => { return RelocationFlags.elf(r_type); }
            }
        }
        Architecture.Riscv32 => {
            match (r_type) {
                R_RISCV_32 => { return RelocationFlags.generic(RelocationKind.Absolute, RelocationEncoding.Generic, 32); }
                R_RISCV_32_PCREL => { return RelocationFlags.generic(RelocationKind.Relative, RelocationEncoding.Generic, 32); }
                _ => { return RelocationFlags.elf(r_type); }
            }
        }
        Architecture.PowerPc => {
            match (r_type) {
                R_PPC_ADDR32 => { return RelocationFlags.generic(RelocationKind.Absolute, RelocationEncoding.Generic, 32); }
                R_PPC_REL32 => { return RelocationFlags.generic(RelocationKind.Relative, RelocationEncoding.Generic, 32); }
                _ => { return RelocationFlags.elf(r_type); }
            }
        }
        Architecture.PowerPc64 => {
            match (r_type) {
                R_PPC64_ADDR64 => { return RelocationFlags.generic(RelocationKind.Absolute, RelocationEncoding.Generic, 64); }
                R_PPC64_REL32 => { return RelocationFlags.generic(RelocationKind.Relative, RelocationEncoding.Generic, 32); }
                R_PPC64_REL64 => { return RelocationFlags.generic(RelocationKind.Relative, RelocationEncoding.Generic, 64); }
                _ => { return RelocationFlags.elf(r_type); }
            }
        }
        Architecture.S390x => {
            match (r_type) {
                R_390_32 => { return RelocationFlags.generic(RelocationKind.Absolute, RelocationEncoding.Generic, 32); }
                R_390_64 => { return RelocationFlags.generic(RelocationKind.Absolute, RelocationEncoding.Generic, 64); }
                R_390_PC32 => { return RelocationFlags.generic(RelocationKind.Relative, RelocationEncoding.Generic, 32); }
                R_390_PC32DBL => { return RelocationFlags.generic(RelocationKind.Relative, RelocationEncoding.S390xDbl, 32); }
                R_390_PC64 => { return RelocationFlags.generic(RelocationKind.Relative, RelocationEncoding.Generic, 64); }
                _ => { return RelocationFlags.elf(r_type); }
            }
        }
        Architecture.LoongArch64 => {
            match (r_type) {
                R_LARCH_32 => { return RelocationFlags.generic(RelocationKind.Absolute, RelocationEncoding.Generic, 32); }
                R_LARCH_64 => { return RelocationFlags.generic(RelocationKind.Absolute, RelocationEncoding.Generic, 64); }
                R_LARCH_32_PCREL => { return RelocationFlags.generic(RelocationKind.Relative, RelocationEncoding.Generic, 32); }
                R_LARCH_B26 => { return RelocationFlags.generic(RelocationKind.Relative, RelocationEncoding.LoongArchBranch, 26); }
                _ => { return RelocationFlags.elf(r_type); }
            }
        }
        _ => { return RelocationFlags.elf(r_type); }
    }
}

/// Iterator over ELF `Rel` or `Rela` relocation entries (`object::read::elf::ElfSectionRelocationIterator`).
@cfg(FEATURE_OBJECT_ELF)
@[derive(Clone, Copy, Debug)]
pub struct ElfRelocationIterator {
    /// Raw relocation section bytes.
    pub data: []const u8,
    /// True for `SHT_RELA`, false for `SHT_REL`.
    pub is_rela: bool = true,
    /// True for ELF64, false for ELF32.
    pub is_64: bool = true,
    /// Endianness.
    pub endian: Endianness = Endianness.Little,
    /// Target architecture.
    pub arch: Architecture = Architecture.X86_64,
    /// Current byte offset.
    pub offset: usize = 0,

    /// Return the next decoded `Relocation`, or `null` when exhausted.
    pub fn next(*_): ReadObjError!Relocation? {
        let entry_sz: usize = 0;
        if (_.is_64) {
            entry_sz = if (_.is_rela) 24 else 16;
        } else {
            entry_sz = if (_.is_rela) 12 else 8;
        }
        if (_.offset + entry_sz > _.data.len) {
            return null;
        }
        if (_.is_rela) {
            const rela = ParsedElfRela.parse(_.data, _.offset, _.is_64, _.endian)?;
            _.offset += entry_sz;
            const sym = rela.rSym();
            const target = if (sym == 0) RelocationTarget.absolute() else RelocationTarget.symbol(SymbolIndex.new(sym as usize));
            return Relocation {
                offset: rela.offset,
                target: target,
                addend: rela.addend,
                implicit_addend: false,
                flags: decodeElfRelocationFlags(_.arch, rela.rType()),
            };
        }
        const rel = ParsedElfRel.parse(_.data, _.offset, _.is_64, _.endian)?;
        _.offset += entry_sz;
        const sym = rel.rSym();
        const target = if (sym == 0) RelocationTarget.absolute() else RelocationTarget.symbol(SymbolIndex.new(sym as usize));
        return Relocation {
            offset: rel.offset,
            target: target,
            addend: 0,
            implicit_addend: true,
            flags: decodeElfRelocationFlags(_.arch, rel.rType()),
        };
    }
}
