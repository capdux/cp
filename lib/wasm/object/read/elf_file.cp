// Source: crates.io/object (https://github.com/gimli-rs/object)
// ELF32/ELF64 file header, program header, segment, dynamic table, note,
// and SysV/GNU hash table readers mirroring `object::read::elf::{file, segment, dynamic, note, hash}`.

import {
    Architecture,
    BinaryFormat,
    Endianness,
    FileFlags,
    SegmentFlags,
    SubArchitecture,
} from "../common.cp";
import {
    u16FromBeBytes,
    u16FromLeBytes,
    u32FromBeBytes,
    u32FromLeBytes,
    u64FromBeBytes,
    u64FromLeBytes,
} from "../endian.cp";
import {
    ELFMAG,
    ELFCLASS32,
    ELFCLASS64,
    ELFDATA2LSB,
    ELFDATA2MSB,
    ET_REL,
    ET_EXEC,
    ET_DYN,
    ET_CORE,
    EM_386,
    EM_X86_64,
    EM_ARM,
    EM_AARCH64,
    EM_RISCV,
    EM_MIPS,
    EM_PPC,
    EM_PPC64,
    EM_S390,
    EM_SPARC,
    EM_SPARC32PLUS,
    EM_SPARCV9,
    EM_AVR,
    EM_BPF,
    EM_CSKY,
    EM_HEXAGON,
    EM_LOONGARCH,
    EM_68K,
    EM_MSP430,
    EM_PARISC,
    EM_SH,
    EM_XTENSA,
    EM_ALPHA,
    EM_SBF,
    PT_LOAD,
    PT_DYNAMIC,
    PT_NOTE,
    PT_GNU_RELRO,
    PT_GNU_STACK,
    PT_TLS,
    DT_NULL,
    DT_NEEDED,
    DT_STRTAB,
    DT_SYMTAB,
    DT_HASH,
    DT_GNU_HASH,
    DT_SONAME,
    DT_RPATH,
    DT_RUNPATH,
    NT_GNU_BUILD_ID,
    SHN_XINDEX,
} from "../elf.cp";
import {
    CodeView,
    FileRange,
    ObjectKind,
    ReadObjError,
    StringTable,
    alignUp,
    bytesEqual,
} from "./mod.cp";
import { Object, ObjectSegment } from "./traits.cp";

const FEATURE_OBJECT_ELF: bool = true;

// ============================================================================
// ELF Reader Traits (FileHeader, ProgramHeader, NoteHeader, Dyn)
// ============================================================================

/// A trait for generic access to `ElfFileHeader32` and `ElfFileHeader64`
/// mirroring `object::read::elf::FileHeader`.
@cfg(FEATURE_OBJECT_ELF)
pub trait ElfFileHeader {
    /// Return true if this is a 64-bit ELF header.
    fn isType64(): bool;
    /// Return true if this is a 32-bit ELF header.
    fn isType32(): bool;
    /// Return the ELF class byte (`ELFCLASS32` or `ELFCLASS64`).
    fn eIdentClass(): u8;
    /// Return the ELF data encoding (`ELFDATA2LSB` or `ELFDATA2MSB`).
    fn eIdentData(): u8;
    /// Return the ELF OS/ABI byte.
    fn eIdentOsabi(): u8;
    /// Return the ELF ABI version byte.
    fn eIdentAbiversion(): u8;
    /// Return the file type (`ET_REL`, `ET_EXEC`, `ET_DYN`, `ET_CORE`).
    fn eType(): u16;
    /// Return the target machine architecture (`EM_*`).
    fn eMachine(): u16;
    /// Return the ELF version field.
    fn eVersion(): u32;
    /// Return the virtual address of the entry point.
    fn eEntry(): u64;
    /// Return the file offset of the program header table.
    fn ePhoff(): u64;
    /// Return the file offset of the section header table.
    fn eShoff(): u64;
    /// Return processor-specific flags.
    fn eFlags(): u32;
    /// Return the size of the ELF header in bytes.
    fn eEhsize(): u16;
    /// Return the size of one program header table entry.
    fn ePhentsize(): u16;
    /// Return the number of program header table entries.
    fn ePhnum(): u16;
    /// Return the size of one section header table entry.
    fn eShentsize(): u16;
    /// Return the number of section header table entries.
    fn eShnum(): u16;
    /// Return the section header string table index.
    fn eShstrndx(): u16;
}

/// A trait for generic access to `ElfProgramHeader32` and `ElfProgramHeader64`
/// mirroring `object::read::elf::ProgramHeader`.
@cfg(FEATURE_OBJECT_ELF)
pub trait ElfProgramHeader {
    /// Segment type (`PT_*`).
    fn pType(): u32;
    /// Segment permission flags (`PF_*`).
    fn pFlags(): u32;
    /// Offset of the segment in the file.
    fn pOffset(): u64;
    /// Virtual address of the segment in memory.
    fn pVaddr(): u64;
    /// Physical address of the segment.
    fn pPaddr(): u64;
    /// Size of the segment in the file.
    fn pFilesz(): u64;
    /// Size of the segment in memory.
    fn pMemsz(): u64;
    /// Alignment of the segment in file and memory.
    fn pAlign(): u64;
}

/// A trait for generic access to ELF note headers (`object::read::elf::NoteHeader`).
@cfg(FEATURE_OBJECT_ELF)
pub trait ElfNoteHeader {
    /// Length of the note name field in bytes.
    fn nNamesz(): u32;
    /// Length of the note descriptor field in bytes.
    fn nDescsz(): u32;
    /// Note type (`NT_*`).
    fn nType(): u32;
}

/// A trait for generic access to `ElfDyn32` and `ElfDyn64` (`object::read::elf::Dyn`).
@cfg(FEATURE_OBJECT_ELF)
pub trait ElfDyn {
    /// Dynamic entry tag (`DT_*`).
    fn dTag(): u64;
    /// Dynamic entry integer value or pointer (`d_val` / `d_ptr`).
    fn dVal(): u64;
    /// Return true if this entry's value is a string table offset (`DT_NEEDED`, `DT_SONAME`, etc.).
    fn isString(): bool;
}

// ============================================================================
// Parsed ELF Header, Program Header, Note, Dynamic, and Hash Types
// ============================================================================

/// Read a 16-bit integer from `data` at `off` with explicit endianness.
pub fn elfReadU16(data: []const u8, off: usize, endian: Endianness): ReadObjError!u16 {
    if (off + 2 > data.len) { return ReadObjError.UnexpectedEof; }
    const b: [2]u8 = [data[off], data[off + 1]];
    if (endian == Endianness.Big) { return u16FromBeBytes(b); }
    return u16FromLeBytes(b);
}

/// Read a 32-bit integer from `data` at `off` with explicit endianness.
pub fn elfReadU32(data: []const u8, off: usize, endian: Endianness): ReadObjError!u32 {
    if (off + 4 > data.len) { return ReadObjError.UnexpectedEof; }
    const b: [4]u8 = [data[off], data[off + 1], data[off + 2], data[off + 3]];
    if (endian == Endianness.Big) { return u32FromBeBytes(b); }
    return u32FromLeBytes(b);
}

/// Read a 64-bit integer from `data` at `off` with explicit endianness.
pub fn elfReadU64(data: []const u8, off: usize, endian: Endianness): ReadObjError!u64 {
    if (off + 8 > data.len) { return ReadObjError.UnexpectedEof; }
    const b: [8]u8 = [
        data[off], data[off + 1], data[off + 2], data[off + 3],
        data[off + 4], data[off + 5], data[off + 6], data[off + 7],
    ];
    if (endian == Endianness.Big) { return u64FromBeBytes(b); }
    return u64FromLeBytes(b);
}

/// Decoded ELF32 or ELF64 file header implementing `ElfFileHeader`.
@cfg(FEATURE_OBJECT_ELF)
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ParsedElfHeader {
    /// True if ELF64, false if ELF32.
    pub is_64: bool = true,
    /// Detected byte order.
    pub endian: Endianness = Endianness.Little,
    /// `e_ident[EI_CLASS]`.
    pub class_byte: u8 = ELFCLASS64,
    /// `e_ident[EI_DATA]`.
    pub data_byte: u8 = ELFDATA2LSB,
    /// `e_ident[EI_OSABI]`.
    pub os_abi: u8 = 0,
    /// `e_ident[EI_ABIVERSION]`.
    pub abi_version: u8 = 0,
    /// Object file type (`ET_*`).
    pub elf_type: u16 = 0,
    /// Machine architecture (`EM_*`).
    pub machine: u16 = 0,
    /// Format version.
    pub version: u32 = 1,
    /// Entry point virtual address.
    pub entry_addr: u64 = 0,
    /// Program header table file offset.
    pub phoff: u64 = 0,
    /// Section header table file offset.
    pub shoff: u64 = 0,
    /// Architecture-specific flags.
    pub e_flags: u32 = 0,
    /// ELF header size in bytes.
    pub ehsize: u16 = 64,
    /// Program header entry size.
    pub phentsize: u16 = 56,
    /// Program header count.
    pub phnum: u16 = 0,
    /// Section header entry size.
    pub shentsize: u16 = 64,
    /// Section header count.
    pub shnum: u16 = 0,
    /// Section header string table index.
    pub shstrndx: u16 = 0,

    /// Parse an ELF32 or ELF64 header from the start of `data`.
    pub static fn parse(data: []const u8): ReadObjError!ParsedElfHeader {
        if (data.len < 52) {
            return ReadObjError.UnexpectedEof;
        }
        if (data[0] != ELFMAG[0] || data[1] != ELFMAG[1] || data[2] != ELFMAG[2] || data[3] != ELFMAG[3]) {
            return ReadObjError.InvalidMagic;
        }
        const cls = data[4];
        const dat = data[5];
        let end = Endianness.Little;
        if (dat == ELFDATA2LSB) {
            end = Endianness.Little;
        } else if (dat == ELFDATA2MSB) {
            end = Endianness.Big;
        } else {
            return ReadObjError.InvalidHeader;
        }

        if (cls == ELFCLASS64) {
            if (data.len < 64) {
                return ReadObjError.UnexpectedEof;
            }
            return ParsedElfHeader {
                is_64: true,
                endian: end,
                class_byte: cls,
                data_byte: dat,
                os_abi: data[7],
                abi_version: data[8],
                elf_type: elfReadU16(data, 16, end)?,
                machine: elfReadU16(data, 18, end)?,
                version: elfReadU32(data, 20, end)?,
                entry_addr: elfReadU64(data, 24, end)?,
                phoff: elfReadU64(data, 32, end)?,
                shoff: elfReadU64(data, 40, end)?,
                e_flags: elfReadU32(data, 48, end)?,
                ehsize: elfReadU16(data, 52, end)?,
                phentsize: elfReadU16(data, 54, end)?,
                phnum: elfReadU16(data, 56, end)?,
                shentsize: elfReadU16(data, 58, end)?,
                shnum: elfReadU16(data, 60, end)?,
                shstrndx: elfReadU16(data, 62, end)?,
            };
        } else if (cls == ELFCLASS32) {
            return ParsedElfHeader {
                is_64: false,
                endian: end,
                class_byte: cls,
                data_byte: dat,
                os_abi: data[7],
                abi_version: data[8],
                elf_type: elfReadU16(data, 16, end)?,
                machine: elfReadU16(data, 18, end)?,
                version: elfReadU32(data, 20, end)?,
                entry_addr: (elfReadU32(data, 24, end)?) as u64,
                phoff: (elfReadU32(data, 28, end)?) as u64,
                shoff: (elfReadU32(data, 32, end)?) as u64,
                e_flags: elfReadU32(data, 36, end)?,
                ehsize: elfReadU16(data, 40, end)?,
                phentsize: elfReadU16(data, 42, end)?,
                phnum: elfReadU16(data, 44, end)?,
                shentsize: elfReadU16(data, 46, end)?,
                shnum: elfReadU16(data, 48, end)?,
                shstrndx: elfReadU16(data, 50, end)?,
            };
        }
        return ReadObjError.InvalidHeader;
    }

    /// Map `e_machine` and `is_64` to an `Architecture`.
    pub fn architecture(): Architecture {
        match (_.machine) {
            EM_AARCH64 => {
                if (_.is_64) { return Architecture.Aarch64; }
                return Architecture.Aarch64Ilp32;
            }
            EM_ALPHA => { return Architecture.Alpha; }
            EM_ARM => { return Architecture.Arm; }
            EM_AVR => { return Architecture.Avr; }
            EM_BPF => { return Architecture.Bpf; }
            EM_CSKY => { return Architecture.Csky; }
            EM_386 => { return Architecture.I386; }
            EM_X86_64 => {
                if (_.is_64) { return Architecture.X86_64; }
                return Architecture.X86_64X32;
            }
            EM_HEXAGON => { return Architecture.Hexagon; }
            EM_PARISC => { return Architecture.Hppa; }
            EM_LOONGARCH => {
                if (_.is_64) { return Architecture.LoongArch64; }
                return Architecture.LoongArch32;
            }
            EM_68K => { return Architecture.M68k; }
            EM_MIPS => {
                if (_.is_64) { return Architecture.Mips64; }
                return Architecture.Mips;
            }
            EM_MSP430 => { return Architecture.Msp430; }
            EM_PPC => { return Architecture.PowerPc; }
            EM_PPC64 => { return Architecture.PowerPc64; }
            EM_RISCV => {
                if (_.is_64) { return Architecture.Riscv64; }
                return Architecture.Riscv32;
            }
            EM_S390 => { return Architecture.S390x; }
            EM_SBF => { return Architecture.Sbf; }
            EM_SPARC => { return Architecture.Sparc; }
            EM_SPARC32PLUS => { return Architecture.Sparc32Plus; }
            EM_SPARCV9 => { return Architecture.Sparc64; }
            EM_SH => { return Architecture.SuperH; }
            EM_XTENSA => { return Architecture.Xtensa; }
            _ => { return Architecture.Unknown; }
        }
    }

    /// Map `e_type` to an `ObjectKind`.
    pub fn objectKind(): ObjectKind {
        match (_.elf_type) {
            ET_REL => { return ObjectKind.Relocatable; }
            ET_EXEC => { return ObjectKind.Executable; }
            ET_DYN => { return ObjectKind.Dynamic; }
            ET_CORE => { return ObjectKind.Core; }
            _ => { return ObjectKind.Unknown; }
        }
    }
}

impl ElfFileHeader for ParsedElfHeader {
    fn isType64(): bool { return _.is_64; }
    fn isType32(): bool { return !_.is_64; }
    fn eIdentClass(): u8 { return _.class_byte; }
    fn eIdentData(): u8 { return _.data_byte; }
    fn eIdentOsabi(): u8 { return _.os_abi; }
    fn eIdentAbiversion(): u8 { return _.abi_version; }
    fn eType(): u16 { return _.elf_type; }
    fn eMachine(): u16 { return _.machine; }
    fn eVersion(): u32 { return _.version; }
    fn eEntry(): u64 { return _.entry_addr; }
    fn ePhoff(): u64 { return _.phoff; }
    fn eShoff(): u64 { return _.shoff; }
    fn eFlags(): u32 { return _.e_flags; }
    fn eEhsize(): u16 { return _.ehsize; }
    fn ePhentsize(): u16 { return _.phentsize; }
    fn ePhnum(): u16 { return _.phnum; }
    fn eShentsize(): u16 { return _.shentsize; }
    fn eShnum(): u16 { return _.shnum; }
    fn eShstrndx(): u16 { return _.shstrndx; }
}

/// Decoded ELF32/ELF64 program header implementing `ElfProgramHeader`.
@cfg(FEATURE_OBJECT_ELF)
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ParsedElfProgramHeader {
    /// Segment type (`PT_*`).
    pub seg_type: u32 = 0,
    /// Segment flags (`PF_*`).
    pub seg_flags: u32 = 0,
    /// File offset.
    pub offset: u64 = 0,
    /// Virtual address.
    pub vaddr: u64 = 0,
    /// Physical address.
    pub paddr: u64 = 0,
    /// File size in bytes.
    pub filesz: u64 = 0,
    /// Memory size in bytes.
    pub memsz: u64 = 0,
    /// Alignment.
    pub seg_align: u64 = 0,

    /// Parse a program header at `off` from `data`.
    pub static fn parse(data: []const u8, off: usize, is_64: bool, endian: Endianness): ReadObjError!ParsedElfProgramHeader {
        if (is_64) {
            if (off + 56 > data.len) { return ReadObjError.UnexpectedEof; }
            return ParsedElfProgramHeader {
                seg_type: elfReadU32(data, off, endian)?,
                seg_flags: elfReadU32(data, off + 4, endian)?,
                offset: elfReadU64(data, off + 8, endian)?,
                vaddr: elfReadU64(data, off + 16, endian)?,
                paddr: elfReadU64(data, off + 24, endian)?,
                filesz: elfReadU64(data, off + 32, endian)?,
                memsz: elfReadU64(data, off + 40, endian)?,
                seg_align: elfReadU64(data, off + 48, endian)?,
            };
        }
        if (off + 32 > data.len) { return ReadObjError.UnexpectedEof; }
        return ParsedElfProgramHeader {
            seg_type: elfReadU32(data, off, endian)?,
            offset: (elfReadU32(data, off + 4, endian)?) as u64,
            vaddr: (elfReadU32(data, off + 8, endian)?) as u64,
            paddr: (elfReadU32(data, off + 12, endian)?) as u64,
            filesz: (elfReadU32(data, off + 16, endian)?) as u64,
            memsz: (elfReadU32(data, off + 20, endian)?) as u64,
            seg_flags: elfReadU32(data, off + 24, endian)?,
            seg_align: (elfReadU32(data, off + 28, endian)?) as u64,
        };
    }
}

impl ElfProgramHeader for ParsedElfProgramHeader {
    fn pType(): u32 { return _.seg_type; }
    fn pFlags(): u32 { return _.seg_flags; }
    fn pOffset(): u64 { return _.offset; }
    fn pVaddr(): u64 { return _.vaddr; }
    fn pPaddr(): u64 { return _.paddr; }
    fn pFilesz(): u64 { return _.filesz; }
    fn pMemsz(): u64 { return _.memsz; }
    fn pAlign(): u64 { return _.seg_align; }
}

/// An ELF loadable segment implementing `ObjectSegment` (`object::read::elf::ElfSegment`).
@cfg(FEATURE_OBJECT_ELF)
@[derive(Clone, Copy, Debug)]
pub struct ElfSegment {
    /// Complete file data slice.
    pub file_data: []const u8,
    /// Decoded program header.
    pub header: ParsedElfProgramHeader,
}

impl ObjectSegment for ElfSegment {
    fn address(): u64 { return _.header.vaddr; }
    fn size(): u64 { return _.header.memsz; }
    fn alignment(): u64 { return _.header.seg_align; }
    fn fileRange(): FileRange {
        return FileRange { offset: _.header.offset, size: _.header.filesz };
    }
    fn data(): ReadObjError![]const u8 {
        const start = _.header.offset as usize;
        const byte_len = _.header.filesz as usize;
        if (start > _.file_data.len || byte_len > _.file_data.len - start) {
            return ReadObjError.UnexpectedEof;
        }
        return _.file_data[start..(start + byte_len)];
    }
    fn dataRange(range_addr: u64, range_size: u64): ReadObjError!([]const u8)? {
        if (range_addr < _.header.vaddr) { return null; }
        const rel = range_addr - _.header.vaddr;
        if (rel > _.header.filesz || range_size > _.header.filesz - rel) {
            return null;
        }
        const start = (_.header.offset + rel) as usize;
        const byte_len = range_size as usize;
        if (start > _.file_data.len || byte_len > _.file_data.len - start) {
            return ReadObjError.UnexpectedEof;
        }
        return _.file_data[start..(start + byte_len)];
    }
    fn nameBytes(): ReadObjError!([]const u8)? { return null; }
    fn flags(): SegmentFlags { return SegmentFlags.elf(_.header.seg_flags); }
}

/// Decoded ELF note entry (`object::read::elf::Note`).
@cfg(FEATURE_OBJECT_ELF)
@[derive(Clone, Copy, Debug)]
pub struct ParsedElfNote {
    /// Name length in bytes (including NUL).
    pub namesz: u32 = 0,
    /// Descriptor length in bytes.
    pub descsz: u32 = 0,
    /// Note type (`NT_*`).
    pub note_type: u32 = 0,
    /// Note name bytes (excluding trailing NUL).
    pub name: []const u8,
    /// Note descriptor payload bytes.
    pub desc: []const u8,
}

impl ElfNoteHeader for ParsedElfNote {
    fn nNamesz(): u32 { return _.namesz; }
    fn nDescsz(): u32 { return _.descsz; }
    fn nType(): u32 { return _.note_type; }
}

/// Iterator over ELF notes inside a `PT_NOTE` segment or `SHT_NOTE` section.
@cfg(FEATURE_OBJECT_ELF)
@[derive(Clone, Copy, Debug)]
pub struct ElfNoteIterator {
    /// Raw note section/segment bytes.
    pub data: []const u8,
    /// Endianness.
    pub endian: Endianness = Endianness.Little,
    /// Note alignment (4 or 8).
    pub note_align: u64 = 4,
    /// Current byte cursor.
    pub offset: usize = 0,

    /// Return the next parsed note, or `null` at end.
    pub fn next(*_): ReadObjError!ParsedElfNote? {
        if (_.offset + 12 > _.data.len) {
            return null;
        }
        const namesz = elfReadU32(_.data, _.offset, _.endian)?;
        const descsz = elfReadU32(_.data, _.offset + 4, _.endian)?;
        const ntype = elfReadU32(_.data, _.offset + 8, _.endian)?;
        let pos = _.offset + 12;
        const nlen = namesz as usize;
        if (nlen > _.data.len - pos) {
            return ReadObjError.UnexpectedEof;
        }
        let name_end = pos + nlen;
        if (nlen > 0 && _.data[name_end - 1] == 0) {
            name_end -= 1;
        }
        const name_slice = _.data[pos..name_end];
        pos = alignUp((pos + nlen) as u64, _.note_align) as usize;
        const dlen = descsz as usize;
        if (pos > _.data.len || dlen > _.data.len - pos) {
            return ReadObjError.UnexpectedEof;
        }
        const desc_slice = _.data[pos..(pos + dlen)];
        _.offset = alignUp((pos + dlen) as u64, _.note_align) as usize;
        return ParsedElfNote {
            namesz: namesz,
            descsz: descsz,
            note_type: ntype,
            name: name_slice,
            desc: desc_slice,
        };
    }
}

/// Decoded ELF dynamic table entry (`ElfDyn32`/`ElfDyn64`) implementing `ElfDyn`.
@cfg(FEATURE_OBJECT_ELF)
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ParsedElfDyn {
    /// Dynamic tag (`DT_*`).
    pub tag: u64 = 0,
    /// Dynamic value/pointer.
    pub val: u64 = 0,

    /// Parse a dynamic entry at `off`.
    pub static fn parse(data: []const u8, off: usize, is_64: bool, endian: Endianness): ReadObjError!ParsedElfDyn {
        if (is_64) {
            return ParsedElfDyn {
                tag: elfReadU64(data, off, endian)?,
                val: elfReadU64(data, off + 8, endian)?,
            };
        }
        return ParsedElfDyn {
            tag: (elfReadU32(data, off, endian)?) as u64,
            val: (elfReadU32(data, off + 4, endian)?) as u64,
        };
    }
}

impl ElfDyn for ParsedElfDyn {
    fn dTag(): u64 { return _.tag; }
    fn dVal(): u64 { return _.val; }
    fn isString(): bool {
        return _.tag == (DT_NEEDED as u64)
            || _.tag == (DT_SONAME as u64)
            || _.tag == (DT_RPATH as u64)
            || _.tag == (DT_RUNPATH as u64);
    }
}

/// Compute the classic SysV ELF symbol hash (`elf_hash`).
@cfg(FEATURE_OBJECT_ELF)
pub fn elfSysvHash(name: []const u8): u32 {
    let h: u32 = 0;
    let i: usize = 0;
    while (i < name.len) {
        h = (h << 4) + (name[i] as u32);
        const g = h & 0xF0000000;
        if (g != 0) {
            h ^= g >> 24;
        }
        h &= (0xFFFFFFFF - g);
        i += 1;
    }
    return h;
}

/// Compute the GNU ELF symbol hash (`gnu_hash`, DJB2 variant).
@cfg(FEATURE_OBJECT_ELF)
pub fn elfGnuHash(name: []const u8): u32 {
    let h: u32 = 5381;
    let i: usize = 0;
    while (i < name.len) {
        h = ((h << 5) + h) + (name[i] as u32);
        i += 1;
    }
    return h;
}

/// Parsed SysV `SHT_HASH` table header (`object::read::elf::HashTable`).
@cfg(FEATURE_OBJECT_ELF)
@[derive(Clone, Copy, Debug)]
pub struct ElfHashTable {
    /// Number of hash buckets.
    pub nbucket: u32 = 0,
    /// Number of chain entries.
    pub nchain: u32 = 0,
    /// Raw table bytes after the 8-byte header.
    pub data: []const u8,
    /// Endianness.
    pub endian: Endianness = Endianness.Little,

    /// Parse a SysV hash table from `data`.
    pub static fn parse(data: []const u8, endian: Endianness): ReadObjError!ElfHashTable {
        if (data.len < 8) { return ReadObjError.UnexpectedEof; }
        const nb = elfReadU32(data, 0, endian)?;
        const nc = elfReadU32(data, 4, endian)?;
        const needed = 8 + ((nb as usize) + (nc as usize)) * 4;
        if (needed > data.len) { return ReadObjError.UnexpectedEof; }
        return ElfHashTable {
            nbucket: nb,
            nchain: nc,
            data: data[8..needed],
            endian: endian,
        };
    }

    /// Return the starting symbol index for `hash`.
    pub fn bucket(hash_val: u32): ReadObjError!u32 {
        if (_.nbucket == 0) { return 0; }
        const idx = (hash_val % _.nbucket) as usize;
        return elfReadU32(_.data, idx * 4, _.endian);
    }

    /// Return the next symbol index in the chain after `sym_idx`.
    pub fn chain(sym_idx: u32): ReadObjError!u32 {
        if (sym_idx >= _.nchain) { return 0; }
        const off = ((_.nbucket as usize) + (sym_idx as usize)) * 4;
        return elfReadU32(_.data, off, _.endian);
    }
}

/// Parsed `SHT_GNU_HASH` table header (`object::read::elf::GnuHashTable`).
@cfg(FEATURE_OBJECT_ELF)
@[derive(Clone, Copy, Debug)]
pub struct ElfGnuHashTable {
    /// Number of hash buckets.
    pub nbuckets: u32 = 0,
    /// Index of the first hashed symbol in `.dynsym`.
    pub symoffset: u32 = 0,
    /// Number of Bloom filter words.
    pub bloom_size: u32 = 0,
    /// Shift count used by the Bloom filter.
    pub bloom_shift: u32 = 0,
    /// True if 64-bit Bloom words.
    pub is_64: bool = true,
    /// Endianness.
    pub endian: Endianness = Endianness.Little,
    /// Raw table bytes.
    pub data: []const u8,

    /// Parse a GNU hash table header from `data`.
    pub static fn parse(data: []const u8, is_64: bool, endian: Endianness): ReadObjError!ElfGnuHashTable {
        if (data.len < 16) { return ReadObjError.UnexpectedEof; }
        return ElfGnuHashTable {
            nbuckets: elfReadU32(data, 0, endian)?,
            symoffset: elfReadU32(data, 4, endian)?,
            bloom_size: elfReadU32(data, 8, endian)?,
            bloom_shift: elfReadU32(data, 12, endian)?,
            is_64: is_64,
            endian: endian,
            data: data,
        };
    }

    /// Test the Bloom filter for a given `hash_val`.
    pub fn bloomCheck(hash_val: u32): ReadObjError!bool {
        if (_.bloom_size == 0) { return true; }
        const word_bits: u64 = if (_.is_64) 64 else 32;
        const word_size: usize = if (_.is_64) 8 else 4;
        const idx = (((hash_val as u64) / word_bits) % (_.bloom_size as u64)) as usize;
        const off = 16 + idx * word_size;
        let word: u64 = 0;
        if (_.is_64) {
            word = elfReadU64(_.data, off, _.endian)?;
        } else {
            word = (elfReadU32(_.data, off, _.endian)?) as u64;
        }
        const bit1 = (hash_val as u64) % word_bits;
        const bit2 = ((hash_val >> (_.bloom_shift as u5)) as u64) % word_bits;
        const mask = ((1 as u64) << (bit1 as u6)) | ((1 as u64) << (bit2 as u6));
        return (word & mask) == mask;
    }
}

/// A parsed ELF32 or ELF64 object file implementing `Object` (`object::read::elf::ElfFile`).
@cfg(FEATURE_OBJECT_ELF)
@[derive(Clone, Copy, Debug)]
pub struct ElfFile {
    /// Complete raw ELF file bytes.
    pub data: []const u8,
    /// Decoded ELF file header.
    pub header: ParsedElfHeader,
    /// Effective section count (resolving `SHN_XINDEX` if needed).
    pub num_sections: usize = 0,
    /// Effective program header count.
    pub num_segments: usize = 0,
    /// Effective section header string table index.
    pub shstr_index: usize = 0,

    /// Parse an ELF32 or ELF64 file from `data`.
    pub static fn parse(data: []const u8): ReadObjError!ElfFile {
        const hdr = ParsedElfHeader.parse(data)?;
        let shnum = hdr.shnum as usize;
        let phnum = hdr.phnum as usize;
        let shstr = hdr.shstrndx as usize;

        // Resolve extended section/program header counts from section header 0
        if (hdr.shoff != 0 && (shnum == 0 || shstr == (SHN_XINDEX as usize))) {
            const sh0 = hdr.shoff as usize;
            if (hdr.is_64 && sh0 + 64 <= data.len) {
                if (shnum == 0) {
                    shnum = (elfReadU64(data, sh0 + 32, hdr.endian)?) as usize;
                }
                if (shstr == (SHN_XINDEX as usize)) {
                    shstr = (elfReadU32(data, sh0 + 40, hdr.endian)?) as usize;
                }
            } else if (!hdr.is_64 && sh0 + 40 <= data.len) {
                if (shnum == 0) {
                    shnum = (elfReadU32(data, sh0 + 20, hdr.endian)?) as usize;
                }
                if (shstr == (SHN_XINDEX as usize)) {
                    shstr = (elfReadU32(data, sh0 + 24, hdr.endian)?) as usize;
                }
            }
        }

        return ElfFile {
            data: data,
            header: hdr,
            num_sections: shnum,
            num_segments: phnum,
            shstr_index: shstr,
        };
    }

    /// Return the `idx`-th program header (segment).
    pub fn segmentAt(idx: usize): ReadObjError!ElfSegment? {
        if (idx >= _.num_segments || _.header.phoff == 0) {
            return null;
        }
        const entry_sz = _.header.phentsize as usize;
        const off = (_.header.phoff as usize) + idx * entry_sz;
        const phdr = ParsedElfProgramHeader.parse(_.data, off, _.header.is_64, _.header.endian)?;
        return ElfSegment {
            file_data: _.data,
            header: phdr,
        };
    }

    /// Search `PT_NOTE` segments for a GNU Build ID (`NT_GNU_BUILD_ID`).
    pub fn findGnuBuildId(): ReadObjError!([]const u8)? {
        const gnu_name: [3]u8 = [0x47, 0x4E, 0x55];
        let i: usize = 0;
        while (i < _.num_segments) {
            const seg_opt = _.segmentAt(i)?;
            if (seg_opt != null) {
                const seg = seg_opt ?? ElfSegment { file_data: _.data[0..0], header: ParsedElfProgramHeader {} };
                if (seg.header.seg_type == PT_NOTE) {
                    const note_bytes = seg.data()?;
                    let iter = ElfNoteIterator {
                        data: note_bytes,
                        endian: _.header.endian,
                        note_align: if (seg.header.seg_align == 8) 8 else 4,
                        offset: 0,
                    };
                    while (true) {
                        const n_opt = iter.next()?;
                        if (n_opt == null) { break; }
                        const note = n_opt ?? ParsedElfNote { name: _.data[0..0], desc: _.data[0..0] };
                        if (note.note_type == NT_GNU_BUILD_ID && bytesEqual(note.name, gnu_name[0..3])) {
                            return note.desc;
                        }
                    }
                }
            }
            i += 1;
        }
        return null;
    }
}

impl Object for ElfFile {
    fn architecture(): Architecture { return _.header.architecture(); }
    fn subArchitecture(): SubArchitecture? { return null; }
    fn endianness(): Endianness { return _.header.endian; }
    fn isLittleEndian(): bool { return _.header.endian == Endianness.Little; }
    fn is64(): bool { return _.header.is_64; }
    fn format(): BinaryFormat { return BinaryFormat.Elf; }
    fn kind(): ObjectKind { return _.header.objectKind(); }
    fn hasDebugSymbols(): bool { return false; }
    fn machUuid(): ReadObjError!([16]u8)? { return null; }
    fn buildId(): ReadObjError!([]const u8)? { return _.findGnuBuildId(); }
    fn gnuDebuglink(): ReadObjError!([]const u8)? { return null; }
    fn pdbInfo(): ReadObjError!CodeView? { return null; }
    fn entry(): u64 { return _.header.entry_addr; }
    fn relativeAddressBase(): u64 { return 0; }
    fn flags(): FileFlags {
        return FileFlags.elf(_.header.os_abi, _.header.abi_version, _.header.e_flags);
    }
    fn segmentCount(): usize { return _.num_segments; }
    fn sectionCount(): usize { return _.num_sections; }
    fn symbolCount(): usize { return 0; }
    fn dynamicSymbolCount(): usize { return 0; }
    fn comdatCount(): usize { return 0; }
}
