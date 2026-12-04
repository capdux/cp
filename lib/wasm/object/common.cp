// Source: crates.io/object (https://github.com/gimli-rs/object)
// Common architecture, binary format, endianness, section, symbol, COMDAT,
// compression, and relocation definitions mirroring `object::common`.

const FEATURE_OBJECT_READ: bool = true;
const FEATURE_OBJECT_WRITE: bool = true;
const FEATURE_OBJECT_ELF: bool = true;
const FEATURE_OBJECT_MACHO: bool = true;
const FEATURE_OBJECT_PE: bool = true;
const FEATURE_OBJECT_COFF: bool = true;
const FEATURE_OBJECT_XCOFF: bool = true;
const FEATURE_OBJECT_WASM: bool = true;
const FEATURE_OBJECT_COMPRESSION: bool = true;

/// Byte order (endianness) of a binary file.
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Endianness {
    /// Little-endian byte order (least significant byte first).
    Little,
    /// Big-endian byte order (most significant byte first).
    Big,

    /// Return true if this is little-endian byte order.
    pub fn isLittle(): bool {
        return _ == Endianness.Little;
    }

    /// Return true if this is big-endian byte order.
    pub fn isBig(): bool {
        return _ == Endianness.Big;
    }

    /// Return the native endianness of the host target.
    pub static fn native(): Endianness {
        return Endianness.Little;
    }
}

/// The size of an address value for an architecture.
///
/// This may differ from the address size supported by the file format (such as for COFF).
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum AddressSize {
    /// 8-bit address (1 byte).
    U8 = 1,
    /// 16-bit address (2 bytes).
    U16 = 2,
    /// 32-bit address (4 bytes).
    U32 = 4,
    /// 64-bit address (8 bytes).
    U64 = 8,

    /// The size in bytes of an address value.
    pub fn bytes(): u8 {
        match (_) {
            AddressSize.U8 => { return 1; }
            AddressSize.U16 => { return 2; }
            AddressSize.U32 => { return 4; }
            AddressSize.U64 => { return 8; }
        }
    }

    /// The size in bits of an address value.
    pub fn bits(): u8 {
        return _.bytes() * 8;
    }
}

/// A CPU architecture supported by binary object formats.
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Architecture {
    /// Unknown architecture.
    Unknown,
    /// ARM 64-bit (AArch64).
    Aarch64,
    /// ARM 64-bit with 32-bit pointers (ILP32).
    Aarch64Ilp32,
    /// DEC Alpha.
    Alpha,
    /// ARM 32-bit.
    Arm,
    /// Atmel AVR.
    Avr,
    /// Extended Berkeley Packet Filter (eBPF).
    Bpf,
    /// C-SKY.
    Csky,
    /// Elbrus 2000 32-bit.
    E2K32,
    /// Elbrus 2000 64-bit.
    E2K64,
    /// Intel x86 32-bit.
    I386,
    /// AMD64 / Intel x86-64.
    X86_64,
    /// x86-64 with 32-bit pointers (x32 ABI).
    X86_64X32,
    /// Qualcomm Hexagon DSP.
    Hexagon,
    /// HP PA-RISC.
    Hppa,
    /// LoongArch 32-bit.
    LoongArch32,
    /// LoongArch 64-bit.
    LoongArch64,
    /// Motorola 68000.
    M68k,
    /// MIPS 32-bit.
    Mips,
    /// MIPS 64-bit.
    Mips64,
    /// MIPS 64-bit with N32 ABI.
    Mips64N32,
    /// Texas Instruments MSP430.
    Msp430,
    /// PowerPC 32-bit.
    PowerPc,
    /// PowerPC 64-bit.
    PowerPc64,
    /// RISC-V 32-bit.
    Riscv32,
    /// RISC-V 64-bit.
    Riscv64,
    /// IBM System z / s390x.
    S390x,
    /// Solana Bytecode Format (SBF).
    Sbf,
    /// Analog Devices SHARC+.
    Sharc,
    /// SPARC 32-bit.
    Sparc,
    /// SPARC 32-bit V8+.
    Sparc32Plus,
    /// SPARC 64-bit.
    Sparc64,
    /// Hitachi / Renesas SuperH.
    SuperH,
    /// WebAssembly 32-bit.
    Wasm32,
    /// WebAssembly 64-bit.
    Wasm64,
    /// Tensilica Xtensa.
    Xtensa,

    /// The size of an address value for this architecture.
    ///
    /// Returns `null` for unknown architectures.
    pub fn addressSize(): AddressSize? {
        match (_) {
            Architecture.Unknown => { return null; }
            Architecture.Aarch64 => { return AddressSize.U64; }
            Architecture.Aarch64Ilp32 => { return AddressSize.U32; }
            Architecture.Alpha => { return AddressSize.U64; }
            Architecture.Arm => { return AddressSize.U32; }
            Architecture.Avr => { return AddressSize.U8; }
            Architecture.Bpf => { return AddressSize.U64; }
            Architecture.Csky => { return AddressSize.U32; }
            Architecture.E2K32 => { return AddressSize.U32; }
            Architecture.E2K64 => { return AddressSize.U64; }
            Architecture.I386 => { return AddressSize.U32; }
            Architecture.X86_64 => { return AddressSize.U64; }
            Architecture.X86_64X32 => { return AddressSize.U32; }
            Architecture.Hexagon => { return AddressSize.U32; }
            Architecture.Hppa => { return AddressSize.U32; }
            Architecture.LoongArch32 => { return AddressSize.U32; }
            Architecture.LoongArch64 => { return AddressSize.U64; }
            Architecture.M68k => { return AddressSize.U32; }
            Architecture.Mips => { return AddressSize.U32; }
            Architecture.Mips64 => { return AddressSize.U64; }
            Architecture.Mips64N32 => { return AddressSize.U32; }
            Architecture.Msp430 => { return AddressSize.U16; }
            Architecture.PowerPc => { return AddressSize.U32; }
            Architecture.PowerPc64 => { return AddressSize.U64; }
            Architecture.Riscv32 => { return AddressSize.U32; }
            Architecture.Riscv64 => { return AddressSize.U64; }
            Architecture.S390x => { return AddressSize.U64; }
            Architecture.Sbf => { return AddressSize.U64; }
            Architecture.Sharc => { return AddressSize.U32; }
            Architecture.Sparc => { return AddressSize.U32; }
            Architecture.Sparc32Plus => { return AddressSize.U32; }
            Architecture.Sparc64 => { return AddressSize.U64; }
            Architecture.SuperH => { return AddressSize.U32; }
            Architecture.Wasm32 => { return AddressSize.U32; }
            Architecture.Wasm64 => { return AddressSize.U64; }
            Architecture.Xtensa => { return AddressSize.U32; }
        }
    }

    /// Return the default endianness of this architecture.
    pub fn defaultEndianness(): Endianness {
        match (_) {
            Architecture.M68k => { return Endianness.Big; }
            Architecture.S390x => { return Endianness.Big; }
            Architecture.Sparc => { return Endianness.Big; }
            Architecture.Sparc32Plus => { return Endianness.Big; }
            Architecture.Sparc64 => { return Endianness.Big; }
            Architecture.Hppa => { return Endianness.Big; }
            _ => { return Endianness.Little; }
        }
    }
}

/// A CPU sub-architecture variant.
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum SubArchitecture {
    /// ARM64E (Pointer Authentication).
    Arm64E,
    /// ARM64EC (Emulation Compatible).
    Arm64EC,
}

/// A binary file format.
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum BinaryFormat {
    /// Common Object File Format (Windows).
    Coff,
    /// Executable and Linkable Format (Unix/Linux).
    Elf,
    /// Mach Object file format (macOS/iOS).
    MachO,
    /// Portable Executable format (Windows).
    Pe,
    /// WebAssembly binary format.
    Wasm,
    /// Extended Common Object File Format (AIX).
    Xcoff,

    /// The target's native binary format for relocatable object files.
    pub static fn nativeObject(): BinaryFormat {
        return BinaryFormat.Elf;
    }
}

/// The kind of a section in an object file.
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum SectionKindTag {
    /// The section kind is unknown.
    Unknown,
    /// An executable code section (e.g., `.text`, `__TEXT/__text`).
    Text,
    /// A writable data section (e.g., `.data`, `__DATA/__data`).
    Data,
    /// A read-only data section (e.g., `.rodata`, `__TEXT/__const`).
    ReadOnlyData,
    /// A read-only data section with relocations (write API only).
    ReadOnlyDataWithRel,
    /// A loadable string section (e.g., `.rodata.str`, `__TEXT/__cstring`).
    ReadOnlyString,
    /// An uninitialized data section (e.g., `.bss`, `__DATA/__bss`).
    UninitializedData,
    /// An uninitialized common data section (e.g., `__DATA/__common`).
    Common,
    /// A TLS data section (e.g., `.tdata`, `__DATA/__thread_data`).
    Tls,
    /// An uninitialized TLS data section (e.g., `.tbss`, `__DATA/__thread_bss`).
    UninitializedTls,
    /// A TLS variables section (e.g., `__DATA/__thread_vars`).
    TlsVariables,
    /// A non-loadable string section (e.g., `.comment`, `.debug_str`).
    OtherString,
    /// Some other non-loadable section (e.g., `.debug_info`).
    Other,
    /// Debug information (e.g., `__DWARF/__debug_info`).
    Debug,
    /// Debug strings (write API only).
    DebugString,
    /// Information for the linker (e.g., COFF `.drectve`).
    Linker,
    /// ELF note section.
    Note,
    /// Metadata such as symbols or relocations (e.g., `.symtab`, `.strtab`, `.group`).
    Metadata,
    /// Some other ELF section type (`sh_type`).
    Elf,
}

/// The kind of a section, optionally carrying an ELF `sh_type` value.
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct SectionKind {
    /// Discriminant tag for the section kind.
    pub tag: SectionKindTag = SectionKindTag.Unknown,
    /// Raw ELF `sh_type` when `tag == SectionKindTag.Elf`.
    pub elf_type: u32 = 0,

    /// Create a `SectionKind` from a standard tag.
    pub static fn fromTag(tag: SectionKindTag): SectionKind {
        return SectionKind { tag: tag, elf_type: 0 };
    }

    /// Create an ELF-specific `SectionKind` carrying a raw `sh_type`.
    pub static fn elf(sh_type: u32): SectionKind {
        return SectionKind { tag: SectionKindTag.Elf, elf_type: sh_type };
    }

    /// Unknown section kind.
    pub static fn unknown(): SectionKind { return SectionKind.fromTag(SectionKindTag.Unknown); }
    /// Executable code section.
    pub static fn text(): SectionKind { return SectionKind.fromTag(SectionKindTag.Text); }
    /// Initialized writable data section.
    pub static fn data(): SectionKind { return SectionKind.fromTag(SectionKindTag.Data); }
    /// Read-only data section.
    pub static fn readOnlyData(): SectionKind { return SectionKind.fromTag(SectionKindTag.ReadOnlyData); }
    /// Read-only data with relocations.
    pub static fn readOnlyDataWithRel(): SectionKind { return SectionKind.fromTag(SectionKindTag.ReadOnlyDataWithRel); }
    /// Loadable read-only string section.
    pub static fn readOnlyString(): SectionKind { return SectionKind.fromTag(SectionKindTag.ReadOnlyString); }
    /// Uninitialized data section (`.bss`).
    pub static fn uninitializedData(): SectionKind { return SectionKind.fromTag(SectionKindTag.UninitializedData); }
    /// Uninitialized common data section.
    pub static fn common(): SectionKind { return SectionKind.fromTag(SectionKindTag.Common); }
    /// Initialized TLS data section (`.tdata`).
    pub static fn tls(): SectionKind { return SectionKind.fromTag(SectionKindTag.Tls); }
    /// Uninitialized TLS data section (`.tbss`).
    pub static fn uninitializedTls(): SectionKind { return SectionKind.fromTag(SectionKindTag.UninitializedTls); }
    /// TLS variables section.
    pub static fn tlsVariables(): SectionKind { return SectionKind.fromTag(SectionKindTag.TlsVariables); }
    /// Non-loadable string section.
    pub static fn otherString(): SectionKind { return SectionKind.fromTag(SectionKindTag.OtherString); }
    /// Other non-loadable section.
    pub static fn other(): SectionKind { return SectionKind.fromTag(SectionKindTag.Other); }
    /// Debug information section.
    pub static fn debug(): SectionKind { return SectionKind.fromTag(SectionKindTag.Debug); }
    /// Debug string section.
    pub static fn debugString(): SectionKind { return SectionKind.fromTag(SectionKindTag.DebugString); }
    /// Linker directive section.
    pub static fn linker(): SectionKind { return SectionKind.fromTag(SectionKindTag.Linker); }
    /// ELF note section.
    pub static fn note(): SectionKind { return SectionKind.fromTag(SectionKindTag.Note); }
    /// Metadata section.
    pub static fn metadata(): SectionKind { return SectionKind.fromTag(SectionKindTag.Metadata); }

    /// Return true if this section contains zerofill data (`.bss`, `.tbss`, or common).
    pub fn isBss(): bool {
        return _.tag == SectionKindTag.UninitializedData
            || _.tag == SectionKindTag.UninitializedTls
            || _.tag == SectionKindTag.Common;
    }
}

/// The selection kind for a COMDAT section group.
///
/// This determines the way in which the linker resolves multiple definitions of the COMDAT
/// sections.
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum ComdatKind {
    /// The selection kind is unknown.
    Unknown,
    /// Multiple definitions are allowed; an arbitrary definition is selected.
    Any,
    /// Multiple definitions are not allowed.
    NoDuplicates,
    /// Multiple definitions must have the same size.
    SameSize,
    /// Multiple definitions must match exactly.
    ExactMatch,
    /// Multiple definitions are allowed, and the largest is selected.
    Largest,
    /// Multiple definitions are allowed, and the newest is selected.
    Newest,
}

/// The kind of a symbol.
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum SymbolKind {
    /// The symbol kind is unknown.
    Unknown,
    /// The symbol is for executable code.
    Text,
    /// The symbol is for a data object.
    Data,
    /// The symbol is for a section.
    Section,
    /// The symbol is the name of a file. It precedes symbols within that file.
    File,
    /// The symbol is for a code label.
    Label,
    /// The symbol is for a thread local storage entity.
    Tls,
}

/// A symbol scope.
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum SymbolScope {
    /// Unknown scope.
    Unknown,
    /// Symbol is visible to the compilation unit.
    Compilation,
    /// Symbol is visible to the static linkage unit.
    Linkage,
    /// Symbol is visible to dynamically linked objects.
    Dynamic,
}

/// The compression format of a compressed section.
@cfg(FEATURE_OBJECT_COMPRESSION)
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum CompressionFormat {
    /// No compression.
    None,
    /// Unknown compression format.
    Unknown,
    /// Zlib compression (DEFLATE with zlib header).
    Zlib,
    /// Zstandard compression.
    Zstd,
}

/// The operation used to calculate the result of a relocation.
///
/// * A - The value of the addend.
/// * G - The address of the symbol's entry within the global offset table.
/// * L - The address of the symbol's entry within the procedure linkage table.
/// * P - The address of the place of the relocation.
/// * S - The address of the symbol.
/// * GotBase - The address of the global offset table.
/// * Image - The base address of the image.
/// * Section - The address of the section containing the symbol.
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum RelocationKind {
    /// The operation is unknown.
    Unknown,
    /// S + A
    Absolute,
    /// S + A - P
    Relative,
    /// G + A - GotBase
    Got,
    /// G + A - P
    GotRelative,
    /// GotBase + A - P
    GotBaseRelative,
    /// S + A - GotBase
    GotBaseOffset,
    /// L + A - P
    PltRelative,
    /// S + A - Image
    ImageOffset,
    /// S + A - Section
    SectionOffset,
    /// The index of the section containing the symbol.
    SectionIndex,
}

/// Information about how the result of a relocation operation is encoded in the place.
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum RelocationEncoding {
    /// The relocation encoding is unknown.
    Unknown,
    /// Generic encoding.
    Generic,
    /// x86 sign extension at runtime.
    X86Signed,
    /// x86 rip-relative addressing.
    X86RipRelative,
    /// x86 rip-relative addressing in movq instruction.
    X86RipRelativeMovq,
    /// x86 branch instruction.
    X86Branch,
    /// s390x PC-relative offset shifted right by one bit.
    S390xDbl,
    /// AArch64 call target.
    AArch64Call,
    /// LoongArch branch offset with two trailing zeros.
    LoongArchBranch,
    /// SHARC+ 48-bit Type A instruction.
    SharcTypeA,
    /// SHARC+ 32-bit Type B instruction.
    SharcTypeB,
    /// E2K 64-bit value stored in two LTS.
    E2KLit,
    /// E2K 28-bit value stored in CS0.
    E2KDisp,
}

/// Discriminant for format-specific file flags.
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum FileFlagsKind {
    /// No file flags.
    None,
    /// ELF file flags.
    Elf,
    /// Mach-O file flags.
    MachO,
    /// COFF file flags.
    Coff,
    /// XCOFF file flags.
    Xcoff,
}

/// File flags that are specific to each file format.
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct FileFlags {
    /// Which file format these flags belong to.
    pub kind: FileFlagsKind = FileFlagsKind.None,
    /// `os_abi` field in the ELF file header.
    pub os_abi: u8 = 0,
    /// `abi_version` field in the ELF file header.
    pub abi_version: u8 = 0,
    /// `e_flags` (ELF) or `flags` (Mach-O).
    pub flags: u32 = 0,
    /// `Characteristics` (COFF) or `f_flags` (XCOFF).
    pub characteristics: u16 = 0,

    /// No file flags.
    pub static fn none(): FileFlags {
        return FileFlags { kind: FileFlagsKind.None, os_abi: 0, abi_version: 0, flags: 0, characteristics: 0 };
    }

    /// ELF file flags.
    pub static fn elf(os_abi: u8, abi_version: u8, e_flags: u32): FileFlags {
        return FileFlags { kind: FileFlagsKind.Elf, os_abi: os_abi, abi_version: abi_version, flags: e_flags, characteristics: 0 };
    }

    /// Mach-O file flags.
    pub static fn machO(flags: u32): FileFlags {
        return FileFlags { kind: FileFlagsKind.MachO, os_abi: 0, abi_version: 0, flags: flags, characteristics: 0 };
    }

    /// COFF file flags.
    pub static fn coff(characteristics: u16): FileFlags {
        return FileFlags { kind: FileFlagsKind.Coff, os_abi: 0, abi_version: 0, flags: 0, characteristics: characteristics };
    }

    /// XCOFF file flags.
    pub static fn xcoff(f_flags: u16): FileFlags {
        return FileFlags { kind: FileFlagsKind.Xcoff, os_abi: 0, abi_version: 0, flags: 0, characteristics: f_flags };
    }
}

/// Discriminant for format-specific segment flags.
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum SegmentFlagsKind {
    /// No segment flags.
    None,
    /// ELF segment flags.
    Elf,
    /// Mach-O segment flags.
    MachO,
    /// COFF segment flags.
    Coff,
}

/// Segment flags that are specific to each file format.
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct SegmentFlags {
    /// Which file format these flags belong to.
    pub kind: SegmentFlagsKind = SegmentFlagsKind.None,
    /// `p_flags` (ELF), `flags` (Mach-O), or `Characteristics` (COFF).
    pub flags: u32 = 0,
    /// `maxprot` field in Mach-O segment header.
    pub maxprot: u32 = 0,
    /// `initprot` field in Mach-O segment header.
    pub initprot: u32 = 0,

    /// No segment flags.
    pub static fn none(): SegmentFlags {
        return SegmentFlags { kind: SegmentFlagsKind.None, flags: 0, maxprot: 0, initprot: 0 };
    }

    /// ELF segment flags.
    pub static fn elf(p_flags: u32): SegmentFlags {
        return SegmentFlags { kind: SegmentFlagsKind.Elf, flags: p_flags, maxprot: 0, initprot: 0 };
    }

    /// Mach-O segment flags.
    pub static fn machO(flags: u32, maxprot: u32, initprot: u32): SegmentFlags {
        return SegmentFlags { kind: SegmentFlagsKind.MachO, flags: flags, maxprot: maxprot, initprot: initprot };
    }

    /// COFF segment flags.
    pub static fn coff(characteristics: u32): SegmentFlags {
        return SegmentFlags { kind: SegmentFlagsKind.Coff, flags: characteristics, maxprot: 0, initprot: 0 };
    }
}

/// Discriminant for format-specific section flags.
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum SectionFlagsKind {
    /// No section flags.
    None,
    /// ELF section flags.
    Elf,
    /// Mach-O section flags.
    MachO,
    /// COFF section flags.
    Coff,
    /// XCOFF section flags.
    Xcoff,
}

/// Section flags that are specific to each file format.
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct SectionFlags {
    /// Which file format these flags belong to.
    pub kind: SectionFlagsKind = SectionFlagsKind.None,
    /// `sh_flags` field in the ELF section header.
    pub sh_flags: u64 = 0,
    /// `flags` (Mach-O), `Characteristics` (COFF), or `s_flags` (XCOFF).
    pub flags32: u32 = 0,

    /// No section flags.
    pub static fn none(): SectionFlags {
        return SectionFlags { kind: SectionFlagsKind.None, sh_flags: 0, flags32: 0 };
    }

    /// ELF section flags.
    pub static fn elf(sh_flags: u64): SectionFlags {
        return SectionFlags { kind: SectionFlagsKind.Elf, sh_flags: sh_flags, flags32: 0 };
    }

    /// Mach-O section flags.
    pub static fn machO(flags: u32): SectionFlags {
        return SectionFlags { kind: SectionFlagsKind.MachO, sh_flags: 0, flags32: flags };
    }

    /// COFF section flags.
    pub static fn coff(characteristics: u32): SectionFlags {
        return SectionFlags { kind: SectionFlagsKind.Coff, sh_flags: 0, flags32: characteristics };
    }

    /// XCOFF section flags.
    pub static fn xcoff(s_flags: u32): SectionFlags {
        return SectionFlags { kind: SectionFlagsKind.Xcoff, sh_flags: 0, flags32: s_flags };
    }
}

/// Discriminant for format-specific symbol flags.
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum SymbolFlagsKind {
    /// No symbol flags.
    None,
    /// ELF symbol flags.
    Elf,
    /// Mach-O symbol flags.
    MachO,
    /// COFF flags for a section symbol.
    CoffSection,
    /// XCOFF symbol flags.
    Xcoff,
}

/// Symbol flags that are specific to each file format.
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct SymbolFlags {
    /// Which file format these flags belong to.
    pub kind: SymbolFlagsKind = SymbolFlagsKind.None,
    /// `st_info` (ELF), `selection` (COFF), or `n_sclass` (XCOFF).
    pub byte0: u8 = 0,
    /// `st_other` (ELF) or `x_smtyp` (XCOFF).
    pub byte1: u8 = 0,
    /// `x_smclas` (XCOFF).
    pub byte2: u8 = 0,
    /// `n_desc` (Mach-O).
    pub n_desc: u16 = 0,
    /// Optional associative section index (COFF) or containing csect symbol index (XCOFF).
    pub assoc_index: usize = 0,
    /// Whether `assoc_index` is present.
    pub has_assoc: bool = false,

    /// No symbol flags.
    pub static fn none(): SymbolFlags {
        return SymbolFlags { kind: SymbolFlagsKind.None, byte0: 0, byte1: 0, byte2: 0, n_desc: 0, assoc_index: 0, has_assoc: false };
    }

    /// ELF symbol flags (`st_info`, `st_other`).
    pub static fn elf(st_info: u8, st_other: u8): SymbolFlags {
        return SymbolFlags { kind: SymbolFlagsKind.Elf, byte0: st_info, byte1: st_other, byte2: 0, n_desc: 0, assoc_index: 0, has_assoc: false };
    }

    /// Mach-O symbol flags (`n_desc`).
    pub static fn machO(n_desc: u16): SymbolFlags {
        return SymbolFlags { kind: SymbolFlagsKind.MachO, byte0: 0, byte1: 0, byte2: 0, n_desc: n_desc, assoc_index: 0, has_assoc: false };
    }

    /// COFF section symbol flags (`selection`, optional `associative_section`).
    pub static fn coffSection(selection: u8, associative_section: usize?): SymbolFlags {
        if (associative_section != null) {
            return SymbolFlags { kind: SymbolFlagsKind.CoffSection, byte0: selection, byte1: 0, byte2: 0, n_desc: 0, assoc_index: associative_section ?? 0, has_assoc: true };
        }
        return SymbolFlags { kind: SymbolFlagsKind.CoffSection, byte0: selection, byte1: 0, byte2: 0, n_desc: 0, assoc_index: 0, has_assoc: false };
    }

    /// XCOFF symbol flags (`n_sclass`, `x_smtyp`, `x_smclas`, optional `containing_csect`).
    pub static fn xcoff(n_sclass: u8, x_smtyp: u8, x_smclas: u8, containing_csect: usize?): SymbolFlags {
        if (containing_csect != null) {
            return SymbolFlags { kind: SymbolFlagsKind.Xcoff, byte0: n_sclass, byte1: x_smtyp, byte2: x_smclas, n_desc: 0, assoc_index: containing_csect ?? 0, has_assoc: true };
        }
        return SymbolFlags { kind: SymbolFlagsKind.Xcoff, byte0: n_sclass, byte1: x_smtyp, byte2: x_smclas, n_desc: 0, assoc_index: 0, has_assoc: false };
    }
}

/// Discriminant for format-specific relocation flags.
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum RelocationFlagsKind {
    /// Format independent representation.
    Generic,
    /// ELF relocation fields.
    Elf,
    /// Mach-O relocation fields.
    MachO,
    /// COFF relocation fields.
    Coff,
    /// XCOFF relocation fields.
    Xcoff,
}

/// Relocation fields that are specific to each file format and architecture.
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct RelocationFlags {
    /// Which representation these flags hold.
    pub kind: RelocationFlagsKind = RelocationFlagsKind.Generic,
    /// Format-independent relocation kind (when `kind == Generic`).
    pub reloc_kind: RelocationKind = RelocationKind.Unknown,
    /// Format-independent relocation encoding (when `kind == Generic`).
    pub encoding: RelocationEncoding = RelocationEncoding.Unknown,
    /// Size in bits (Generic), `r_length` (Mach-O), or `r_rsize` (XCOFF).
    pub size: u8 = 0,
    /// Raw relocation type (`r_type` for ELF/Mach-O, `typ` for COFF, `r_rtype` for XCOFF).
    pub r_type: u32 = 0,
    /// Whether the Mach-O relocation is PC-relative (`r_pcrel`).
    pub r_pcrel: bool = false,

    /// Format-independent relocation flags.
    pub static fn generic(reloc_kind: RelocationKind, encoding: RelocationEncoding, size: u8): RelocationFlags {
        return RelocationFlags {
            kind: RelocationFlagsKind.Generic,
            reloc_kind: reloc_kind,
            encoding: encoding,
            size: size,
            r_type: 0,
            r_pcrel: false,
        };
    }

    /// ELF relocation flags (`r_type`).
    pub static fn elf(r_type: u32): RelocationFlags {
        return RelocationFlags {
            kind: RelocationFlagsKind.Elf,
            reloc_kind: RelocationKind.Unknown,
            encoding: RelocationEncoding.Unknown,
            size: 0,
            r_type: r_type,
            r_pcrel: false,
        };
    }

    /// Mach-O relocation flags (`r_type`, `r_pcrel`, `r_length`).
    pub static fn machO(r_type: u8, r_pcrel: bool, r_length: u8): RelocationFlags {
        return RelocationFlags {
            kind: RelocationFlagsKind.MachO,
            reloc_kind: RelocationKind.Unknown,
            encoding: RelocationEncoding.Unknown,
            size: r_length,
            r_type: r_type as u32,
            r_pcrel: r_pcrel,
        };
    }

    /// COFF relocation flags (`typ`).
    pub static fn coff(typ: u16): RelocationFlags {
        return RelocationFlags {
            kind: RelocationFlagsKind.Coff,
            reloc_kind: RelocationKind.Unknown,
            encoding: RelocationEncoding.Unknown,
            size: 0,
            r_type: typ as u32,
            r_pcrel: false,
        };
    }

    /// XCOFF relocation flags (`r_rtype`, `r_rsize`).
    pub static fn xcoff(r_rtype: u8, r_rsize: u8): RelocationFlags {
        return RelocationFlags {
            kind: RelocationFlagsKind.Xcoff,
            reloc_kind: RelocationKind.Unknown,
            encoding: RelocationEncoding.Unknown,
            size: r_rsize,
            r_type: r_rtype as u32,
            r_pcrel: false,
        };
    }
}
