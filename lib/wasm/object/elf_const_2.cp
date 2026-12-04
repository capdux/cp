// Source: crates.io/object (https://github.com/gimli-rs/object)
// ELF32/ELF64 format constants part 2 mirroring `object::elf`.

import { SHT_LOPROC } from "./elf_const_1.cp";

const FEATURE_OBJECT_ELF: bool = true;

/// ARM VFP/NEON registers.
pub const NT_ARM_VFP: u32 = 0x400;

/// ARM TLS register.
pub const NT_ARM_TLS: u32 = 0x401;

/// ARM hardware breakpoint registers.
pub const NT_ARM_HW_BREAK: u32 = 0x402;

/// ARM hardware watchpoint registers.
pub const NT_ARM_HW_WATCH: u32 = 0x403;

/// ARM system call number.
pub const NT_ARM_SYSTEM_CALL: u32 = 0x404;

/// ARM Scalable Vector Extension registers.
pub const NT_ARM_SVE: u32 = 0x405;

/// Vmcore Device Dump Note.
pub const NT_VMCOREDD: u32 = 0x700;

/// MIPS DSP ASE registers.
pub const NT_MIPS_DSP: u32 = 0x800;

/// MIPS floating-point mode.
pub const NT_MIPS_FP_MODE: u32 = 0x801;

/// Note type for version string.
///
/// This note may appear in object files.
///
/// It must be handled as a special case because it has no descriptor, and instead
/// uses the note name as the version string.
pub const NT_VERSION: u32 = 1;

/// Marks end of dynamic section
pub const DT_NULL: u32 = 0;

/// Name of needed library
pub const DT_NEEDED: u32 = 1;

/// Size in bytes of PLT relocs
pub const DT_PLTRELSZ: u32 = 2;

/// Processor defined value
pub const DT_PLTGOT: u32 = 3;

/// Address of symbol hash table
pub const DT_HASH: u32 = 4;

/// Address of string table
pub const DT_STRTAB: u32 = 5;

/// Address of symbol table
pub const DT_SYMTAB: u32 = 6;

/// Address of Rela relocs
pub const DT_RELA: u32 = 7;

/// Total size of Rela relocs
pub const DT_RELASZ: u32 = 8;

/// Size of one Rela reloc
pub const DT_RELAENT: u32 = 9;

/// Size of string table
pub const DT_STRSZ: u32 = 10;

/// Size of one symbol table entry
pub const DT_SYMENT: u32 = 11;

/// Address of init function
pub const DT_INIT: u32 = 12;

/// Address of termination function
pub const DT_FINI: u32 = 13;

/// Name of shared object
pub const DT_SONAME: u32 = 14;

/// Library search path (deprecated)
pub const DT_RPATH: u32 = 15;

/// Start symbol search here
pub const DT_SYMBOLIC: u32 = 16;

/// Address of Rel relocs
pub const DT_REL: u32 = 17;

/// Total size of Rel relocs
pub const DT_RELSZ: u32 = 18;

/// Size of one Rel reloc
pub const DT_RELENT: u32 = 19;

/// Type of reloc in PLT
pub const DT_PLTREL: u32 = 20;

/// For debugging; unspecified
pub const DT_DEBUG: u32 = 21;

/// Reloc might modify .text
pub const DT_TEXTREL: u32 = 22;

/// Address of PLT relocs
pub const DT_JMPREL: u32 = 23;

/// Process relocations of object
pub const DT_BIND_NOW: u32 = 24;

/// Array with addresses of init fct
pub const DT_INIT_ARRAY: u32 = 25;

/// Array with addresses of fini fct
pub const DT_FINI_ARRAY: u32 = 26;

/// Size in bytes of DT_INIT_ARRAY
pub const DT_INIT_ARRAYSZ: u32 = 27;

/// Size in bytes of DT_FINI_ARRAY
pub const DT_FINI_ARRAYSZ: u32 = 28;

/// Library search path
pub const DT_RUNPATH: u32 = 29;

/// Flags for the object being loaded
pub const DT_FLAGS: u32 = 30;

/// Start of encoded range
pub const DT_ENCODING: u32 = 32;

/// Array with addresses of preinit fct
pub const DT_PREINIT_ARRAY: u32 = 32;

/// size in bytes of DT_PREINIT_ARRAY
pub const DT_PREINIT_ARRAYSZ: u32 = 33;

/// Address of SYMTAB_SHNDX section
pub const DT_SYMTAB_SHNDX: u32 = 34;

/// Start of OS-specific
pub const DT_LOOS: u32 = 0x6000_000d;

/// End of OS-specific
pub const DT_HIOS: u32 = 0x6fff_f000;

/// Start of processor-specific
pub const DT_LOPROC: u32 = 0x7000_0000;

/// End of processor-specific
pub const DT_HIPROC: u32 = 0x7fff_ffff;

pub const DT_VALRNGLO: u32 = 0x6fff_fd00;

/// Prelinking timestamp
pub const DT_GNU_PRELINKED: u32 = 0x6fff_fdf5;

/// Size of conflict section
pub const DT_GNU_CONFLICTSZ: u32 = 0x6fff_fdf6;

/// Size of library list
pub const DT_GNU_LIBLISTSZ: u32 = 0x6fff_fdf7;

pub const DT_CHECKSUM: u32 = 0x6fff_fdf8;

pub const DT_PLTPADSZ: u32 = 0x6fff_fdf9;

pub const DT_MOVEENT: u32 = 0x6fff_fdfa;

pub const DT_MOVESZ: u32 = 0x6fff_fdfb;

/// Feature selection (DTF_*).
pub const DT_FEATURE_1: u32 = 0x6fff_fdfc;

/// Flags for DT_* entries, affecting the following DT_* entry.
pub const DT_POSFLAG_1: u32 = 0x6fff_fdfd;

/// Size of syminfo table (in bytes)
pub const DT_SYMINSZ: u32 = 0x6fff_fdfe;

/// Entry size of syminfo
pub const DT_SYMINENT: u32 = 0x6fff_fdff;

pub const DT_VALRNGHI: u32 = 0x6fff_fdff;

pub const DT_ADDRRNGLO: u32 = 0x6fff_fe00;

/// GNU-style hash table.
pub const DT_GNU_HASH: u32 = 0x6fff_fef5;

pub const DT_TLSDESC_PLT: u32 = 0x6fff_fef6;

pub const DT_TLSDESC_GOT: u32 = 0x6fff_fef7;

/// Start of conflict section
pub const DT_GNU_CONFLICT: u32 = 0x6fff_fef8;

/// Library list
pub const DT_GNU_LIBLIST: u32 = 0x6fff_fef9;

/// Configuration information.
pub const DT_CONFIG: u32 = 0x6fff_fefa;

/// Dependency auditing.
pub const DT_DEPAUDIT: u32 = 0x6fff_fefb;

/// Object auditing.
pub const DT_AUDIT: u32 = 0x6fff_fefc;

/// PLT padding.
pub const DT_PLTPAD: u32 = 0x6fff_fefd;

/// Move table.
pub const DT_MOVETAB: u32 = 0x6fff_fefe;

/// Syminfo table.
pub const DT_SYMINFO: u32 = 0x6fff_feff;

pub const DT_ADDRRNGHI: u32 = 0x6fff_feff;

pub const DT_VERSYM: u32 = 0x6fff_fff0;

pub const DT_RELACOUNT: u32 = 0x6fff_fff9;

pub const DT_RELCOUNT: u32 = 0x6fff_fffa;

/// State flags, see DF_1_* below.
pub const DT_FLAGS_1: u32 = 0x6fff_fffb;

/// Address of version definition table
pub const DT_VERDEF: u32 = 0x6fff_fffc;

/// Number of version definitions
pub const DT_VERDEFNUM: u32 = 0x6fff_fffd;

/// Address of table with needed versions
pub const DT_VERNEED: u32 = 0x6fff_fffe;

/// Number of needed versions
pub const DT_VERNEEDNUM: u32 = 0x6fff_ffff;

/// Shared object to load before self
pub const DT_AUXILIARY: u32 = 0x7fff_fffd;

/// Shared object to get values from
pub const DT_FILTER: u32 = 0x7fff_ffff;

/// Object may use DF_ORIGIN
pub const DF_ORIGIN: u32 = 0x0000_0001;

/// Symbol resolutions starts here
pub const DF_SYMBOLIC: u32 = 0x0000_0002;

/// Object contains text relocations
pub const DF_TEXTREL: u32 = 0x0000_0004;

/// No lazy binding for this object
pub const DF_BIND_NOW: u32 = 0x0000_0008;

/// Module uses the static TLS model
pub const DF_STATIC_TLS: u32 = 0x0000_0010;

/// Set RTLD_NOW for this object.
pub const DF_1_NOW: u32 = 0x0000_0001;

/// Set RTLD_GLOBAL for this object.
pub const DF_1_GLOBAL: u32 = 0x0000_0002;

/// Set RTLD_GROUP for this object.
pub const DF_1_GROUP: u32 = 0x0000_0004;

/// Set RTLD_NODELETE for this object.
pub const DF_1_NODELETE: u32 = 0x0000_0008;

/// Trigger filtee loading at runtime.
pub const DF_1_LOADFLTR: u32 = 0x0000_0010;

/// Set RTLD_INITFIRST for this object.
pub const DF_1_INITFIRST: u32 = 0x0000_0020;

/// Set RTLD_NOOPEN for this object.
pub const DF_1_NOOPEN: u32 = 0x0000_0040;

/// $ORIGIN must be handled.
pub const DF_1_ORIGIN: u32 = 0x0000_0080;

/// Direct binding enabled.
pub const DF_1_DIRECT: u32 = 0x0000_0100;

pub const DF_1_TRANS: u32 = 0x0000_0200;

/// Object is used to interpose.
pub const DF_1_INTERPOSE: u32 = 0x0000_0400;

/// Ignore default lib search path.
pub const DF_1_NODEFLIB: u32 = 0x0000_0800;

/// Object can't be dldump'ed.
pub const DF_1_NODUMP: u32 = 0x0000_1000;

/// Configuration alternative created.
pub const DF_1_CONFALT: u32 = 0x0000_2000;

/// Filtee terminates filters search.
pub const DF_1_ENDFILTEE: u32 = 0x0000_4000;

/// Disp reloc applied at build time.
pub const DF_1_DISPRELDNE: u32 = 0x0000_8000;

/// Disp reloc applied at run-time.
pub const DF_1_DISPRELPND: u32 = 0x0001_0000;

/// Object has no-direct binding.
pub const DF_1_NODIRECT: u32 = 0x0002_0000;

pub const DF_1_IGNMULDEF: u32 = 0x0004_0000;

pub const DF_1_NOKSYMS: u32 = 0x0008_0000;

pub const DF_1_NOHDR: u32 = 0x0010_0000;

/// Object is modified after built.
pub const DF_1_EDITED: u32 = 0x0020_0000;

pub const DF_1_NORELOC: u32 = 0x0040_0000;

/// Object has individual interposers.
pub const DF_1_SYMINTPOSE: u32 = 0x0080_0000;

/// Global auditing required.
pub const DF_1_GLOBAUDIT: u32 = 0x0100_0000;

/// Singleton symbols are used.
pub const DF_1_SINGLETON: u32 = 0x0200_0000;

pub const DF_1_STUB: u32 = 0x0400_0000;

pub const DF_1_PIE: u32 = 0x0800_0000;

/// Symbol is hidden.
pub const VERSYM_HIDDEN: u16 = 0x8000;

/// Symbol version index.
pub const VERSYM_VERSION: u16 = 0x7fff;

/// No version
pub const VER_DEF_NONE: u16 = 0;

/// Current version
pub const VER_DEF_CURRENT: u16 = 1;

/// Version definition of file itself
pub const VER_FLG_BASE: u16 = 0x1;

/// Weak version identifier
pub const VER_FLG_WEAK: u16 = 0x2;

/// Symbol is local.
pub const VER_NDX_LOCAL: u16 = 0;

/// Symbol is global.
pub const VER_NDX_GLOBAL: u16 = 1;

/// No version
pub const VER_NEED_NONE: u16 = 0;

/// Current version
pub const VER_NEED_CURRENT: u16 = 1;

/// Solaris entries in the note section have this name.
pub const ELF_NOTE_SOLARIS: string = "SUNW Solaris";

/// Desired pagesize for the binary.
pub const NT_SOLARIS_PAGESIZE_HINT: u32 = 1;

/// GNU entries in the note section have this name.
pub const ELF_NOTE_GNU: string = "GNU";

/// Go entries in the note section have this name.
pub const ELF_NOTE_GO: string = "Go";

/// ABI information.
///
/// The descriptor consists of words:
/// - word 0: OS descriptor
/// - word 1: major version of the ABI
/// - word 2: minor version of the ABI
/// - word 3: subminor version of the ABI
pub const NT_GNU_ABI_TAG: u32 = 1;

/// OS descriptor for `NT_GNU_ABI_TAG`.
pub const ELF_NOTE_OS_LINUX: u32 = 0;

/// OS descriptor for `NT_GNU_ABI_TAG`.
pub const ELF_NOTE_OS_GNU: u32 = 1;

/// OS descriptor for `NT_GNU_ABI_TAG`.
pub const ELF_NOTE_OS_SOLARIS2: u32 = 2;

/// OS descriptor for `NT_GNU_ABI_TAG`.
pub const ELF_NOTE_OS_FREEBSD: u32 = 3;

/// Synthetic hwcap information.
///
/// The descriptor begins with two words:
/// - word 0: number of entries
/// - word 1: bitmask of enabled entries
///
/// Then follow variable-length entries, one byte followed by a
/// '\0'-terminated hwcap name string.  The byte gives the bit
/// number to test if enabled, (1U << bit) & bitmask.  */
pub const NT_GNU_HWCAP: u32 = 2;

/// Build ID bits as generated by `ld --build-id`.
///
/// The descriptor consists of any nonzero number of bytes.
pub const NT_GNU_BUILD_ID: u32 = 3;

/// Build ID bits as generated by Go's gc compiler.
///
/// The descriptor consists of any nonzero number of bytes.
pub const NT_GO_BUILD_ID: u32 = 4;

/// Version note generated by GNU gold containing a version string.
pub const NT_GNU_GOLD_VERSION: u32 = 4;

/// Program property.
pub const NT_GNU_PROPERTY_TYPE_0: u32 = 5;

/// Stack size.
pub const GNU_PROPERTY_STACK_SIZE: u32 = 1;

/// No copy relocation on protected data symbol.
pub const GNU_PROPERTY_NO_COPY_ON_PROTECTED: u32 = 2;

pub const GNU_PROPERTY_UINT32_AND_LO: u32 = 0xb0000000;

pub const GNU_PROPERTY_UINT32_AND_HI: u32 = 0xb0007fff;

pub const GNU_PROPERTY_UINT32_OR_LO: u32 = 0xb0008000;

pub const GNU_PROPERTY_UINT32_OR_HI: u32 = 0xb000ffff;

/// The needed properties by the object file.  */
pub const GNU_PROPERTY_1_NEEDED: u32 = GNU_PROPERTY_UINT32_OR_LO;

/// Set if the object file requires canonical function pointers and
/// cannot be used with copy relocation.
pub const GNU_PROPERTY_1_NEEDED_INDIRECT_EXTERN_ACCESS: u32 = 1 << 0;

/// Processor-specific semantics, lo
pub const GNU_PROPERTY_LOPROC: u32 = 0xc0000000;

/// Processor-specific semantics, hi
pub const GNU_PROPERTY_HIPROC: u32 = 0xdfffffff;

/// Application-specific semantics, lo
pub const GNU_PROPERTY_LOUSER: u32 = 0xe0000000;

/// Application-specific semantics, hi
pub const GNU_PROPERTY_HIUSER: u32 = 0xffffffff;

/// AArch64 specific GNU properties.
pub const GNU_PROPERTY_AARCH64_FEATURE_1_AND: u32 = 0xc0000000;

pub const GNU_PROPERTY_AARCH64_FEATURE_PAUTH: u32 = 0xc0000001;

pub const GNU_PROPERTY_AARCH64_FEATURE_1_BTI: u32 = 1 << 0;

pub const GNU_PROPERTY_AARCH64_FEATURE_1_PAC: u32 = 1 << 1;

pub const GNU_PROPERTY_X86_UINT32_AND_LO: u32 = 0xc0000002;

pub const GNU_PROPERTY_X86_UINT32_AND_HI: u32 = 0xc0007fff;

pub const GNU_PROPERTY_X86_UINT32_OR_LO: u32 = 0xc0008000;

pub const GNU_PROPERTY_X86_UINT32_OR_HI: u32 = 0xc000ffff;

pub const GNU_PROPERTY_X86_UINT32_OR_AND_LO: u32 = 0xc0010000;

pub const GNU_PROPERTY_X86_UINT32_OR_AND_HI: u32 = 0xc0017fff;

/// The x86 instruction sets indicated by the corresponding bits are
/// used in program.  Their support in the hardware is optional.
pub const GNU_PROPERTY_X86_ISA_1_USED: u32 = 0xc0010002;

/// The x86 instruction sets indicated by the corresponding bits are
/// used in program and they must be supported by the hardware.
pub const GNU_PROPERTY_X86_ISA_1_NEEDED: u32 = 0xc0008002;

/// X86 processor-specific features used in program.
pub const GNU_PROPERTY_X86_FEATURE_1_AND: u32 = 0xc0000002;

/// GNU_PROPERTY_X86_ISA_1_BASELINE: CMOV, CX8 (cmpxchg8b), FPU (fld),
/// MMX, OSFXSR (fxsave), SCE (syscall), SSE and SSE2.
pub const GNU_PROPERTY_X86_ISA_1_BASELINE: u32 = 1 << 0;

/// GNU_PROPERTY_X86_ISA_1_V2: GNU_PROPERTY_X86_ISA_1_BASELINE,
/// CMPXCHG16B (cmpxchg16b), LAHF-SAHF (lahf), POPCNT (popcnt), SSE3,
/// SSSE3, SSE4.1 and SSE4.2.
pub const GNU_PROPERTY_X86_ISA_1_V2: u32 = 1 << 1;

/// GNU_PROPERTY_X86_ISA_1_V3: GNU_PROPERTY_X86_ISA_1_V2, AVX, AVX2, BMI1,
/// BMI2, F16C, FMA, LZCNT, MOVBE, XSAVE.
pub const GNU_PROPERTY_X86_ISA_1_V3: u32 = 1 << 2;

/// GNU_PROPERTY_X86_ISA_1_V4: GNU_PROPERTY_X86_ISA_1_V3, AVX512F,
/// AVX512BW, AVX512CD, AVX512DQ and AVX512VL.
pub const GNU_PROPERTY_X86_ISA_1_V4: u32 = 1 << 3;

/// This indicates that all executable sections are compatible with IBT.
pub const GNU_PROPERTY_X86_FEATURE_1_IBT: u32 = 1 << 0;

/// This indicates that all executable sections are compatible with SHSTK.
pub const GNU_PROPERTY_X86_FEATURE_1_SHSTK: u32 = 1 << 1;

/// No reloc
pub const R_68K_NONE: u32 = 0;

/// Direct 32 bit
pub const R_68K_32: u32 = 1;

/// Direct 16 bit
pub const R_68K_16: u32 = 2;

/// Direct 8 bit
pub const R_68K_8: u32 = 3;

/// PC relative 32 bit
pub const R_68K_PC32: u32 = 4;

/// PC relative 16 bit
pub const R_68K_PC16: u32 = 5;

/// PC relative 8 bit
pub const R_68K_PC8: u32 = 6;

/// 32 bit PC relative GOT entry
pub const R_68K_GOT32: u32 = 7;

/// 16 bit PC relative GOT entry
pub const R_68K_GOT16: u32 = 8;

/// 8 bit PC relative GOT entry
pub const R_68K_GOT8: u32 = 9;

/// 32 bit GOT offset
pub const R_68K_GOT32O: u32 = 10;

/// 16 bit GOT offset
pub const R_68K_GOT16O: u32 = 11;

/// 8 bit GOT offset
pub const R_68K_GOT8O: u32 = 12;

/// 32 bit PC relative PLT address
pub const R_68K_PLT32: u32 = 13;

/// 16 bit PC relative PLT address
pub const R_68K_PLT16: u32 = 14;

/// 8 bit PC relative PLT address
pub const R_68K_PLT8: u32 = 15;

/// 32 bit PLT offset
pub const R_68K_PLT32O: u32 = 16;

/// 16 bit PLT offset
pub const R_68K_PLT16O: u32 = 17;

/// 8 bit PLT offset
pub const R_68K_PLT8O: u32 = 18;

/// Copy symbol at runtime
pub const R_68K_COPY: u32 = 19;

/// Create GOT entry
pub const R_68K_GLOB_DAT: u32 = 20;

/// Create PLT entry
pub const R_68K_JMP_SLOT: u32 = 21;

/// Adjust by program base
pub const R_68K_RELATIVE: u32 = 22;

/// 32 bit GOT offset for GD
pub const R_68K_TLS_GD32: u32 = 25;

/// 16 bit GOT offset for GD
pub const R_68K_TLS_GD16: u32 = 26;

/// 8 bit GOT offset for GD
pub const R_68K_TLS_GD8: u32 = 27;

/// 32 bit GOT offset for LDM
pub const R_68K_TLS_LDM32: u32 = 28;

/// 16 bit GOT offset for LDM
pub const R_68K_TLS_LDM16: u32 = 29;

/// 8 bit GOT offset for LDM
pub const R_68K_TLS_LDM8: u32 = 30;

/// 32 bit module-relative offset
pub const R_68K_TLS_LDO32: u32 = 31;

/// 16 bit module-relative offset
pub const R_68K_TLS_LDO16: u32 = 32;

/// 8 bit module-relative offset
pub const R_68K_TLS_LDO8: u32 = 33;

/// 32 bit GOT offset for IE
pub const R_68K_TLS_IE32: u32 = 34;

/// 16 bit GOT offset for IE
pub const R_68K_TLS_IE16: u32 = 35;

/// 8 bit GOT offset for IE
pub const R_68K_TLS_IE8: u32 = 36;

/// 32 bit offset relative to static TLS block
pub const R_68K_TLS_LE32: u32 = 37;

/// 16 bit offset relative to static TLS block
pub const R_68K_TLS_LE16: u32 = 38;

/// 8 bit offset relative to static TLS block
pub const R_68K_TLS_LE8: u32 = 39;

/// 32 bit module number
pub const R_68K_TLS_DTPMOD32: u32 = 40;

/// 32 bit module-relative offset
pub const R_68K_TLS_DTPREL32: u32 = 41;

/// 32 bit TP-relative offset
pub const R_68K_TLS_TPREL32: u32 = 42;

/// No reloc
pub const R_386_NONE: u32 = 0;

/// Direct 32 bit
pub const R_386_32: u32 = 1;

/// PC relative 32 bit
pub const R_386_PC32: u32 = 2;

/// 32 bit GOT entry
pub const R_386_GOT32: u32 = 3;

/// 32 bit PLT address
pub const R_386_PLT32: u32 = 4;

/// Copy symbol at runtime
pub const R_386_COPY: u32 = 5;

/// Create GOT entry
pub const R_386_GLOB_DAT: u32 = 6;

/// Create PLT entry
pub const R_386_JMP_SLOT: u32 = 7;

/// Adjust by program base
pub const R_386_RELATIVE: u32 = 8;

/// 32 bit offset to GOT
pub const R_386_GOTOFF: u32 = 9;

/// 32 bit PC relative offset to GOT
pub const R_386_GOTPC: u32 = 10;

/// Direct 32 bit PLT address
pub const R_386_32PLT: u32 = 11;

/// Offset in static TLS block
pub const R_386_TLS_TPOFF: u32 = 14;

/// Address of GOT entry for static TLS block offset
pub const R_386_TLS_IE: u32 = 15;

/// GOT entry for static TLS block offset
pub const R_386_TLS_GOTIE: u32 = 16;

/// Offset relative to static TLS block
pub const R_386_TLS_LE: u32 = 17;

/// Direct 32 bit for GNU version of general dynamic thread local data
pub const R_386_TLS_GD: u32 = 18;

/// Direct 32 bit for GNU version of local dynamic thread local data in LE code
pub const R_386_TLS_LDM: u32 = 19;

/// Direct 16 bit
pub const R_386_16: u32 = 20;

/// PC relative 16 bit
pub const R_386_PC16: u32 = 21;

/// Direct 8 bit
pub const R_386_8: u32 = 22;

/// PC relative 8 bit
pub const R_386_PC8: u32 = 23;

/// Direct 32 bit for general dynamic thread local data
pub const R_386_TLS_GD_32: u32 = 24;

/// Tag for pushl in GD TLS code
pub const R_386_TLS_GD_PUSH: u32 = 25;

/// Relocation for call to __tls_get_addr()
pub const R_386_TLS_GD_CALL: u32 = 26;

/// Tag for popl in GD TLS code
pub const R_386_TLS_GD_POP: u32 = 27;

/// Direct 32 bit for local dynamic thread local data in LE code
pub const R_386_TLS_LDM_32: u32 = 28;

/// Tag for pushl in LDM TLS code
pub const R_386_TLS_LDM_PUSH: u32 = 29;

/// Relocation for call to __tls_get_addr() in LDM code
pub const R_386_TLS_LDM_CALL: u32 = 30;

/// Tag for popl in LDM TLS code
pub const R_386_TLS_LDM_POP: u32 = 31;

/// Offset relative to TLS block
pub const R_386_TLS_LDO_32: u32 = 32;

/// GOT entry for negated static TLS block offset
pub const R_386_TLS_IE_32: u32 = 33;

/// Negated offset relative to static TLS block
pub const R_386_TLS_LE_32: u32 = 34;

/// ID of module containing symbol
pub const R_386_TLS_DTPMOD32: u32 = 35;

/// Offset in TLS block
pub const R_386_TLS_DTPOFF32: u32 = 36;

/// Negated offset in static TLS block
pub const R_386_TLS_TPOFF32: u32 = 37;

/// 32-bit symbol size
pub const R_386_SIZE32: u32 = 38;

/// GOT offset for TLS descriptor.
pub const R_386_TLS_GOTDESC: u32 = 39;

/// Marker of call through TLS descriptor for relaxation.
pub const R_386_TLS_DESC_CALL: u32 = 40;

/// TLS descriptor containing pointer to code and to argument, returning the TLS offset for the symbol.
pub const R_386_TLS_DESC: u32 = 41;

/// Adjust indirectly by program base
pub const R_386_IRELATIVE: u32 = 42;

/// Load from 32 bit GOT entry, relaxable.
pub const R_386_GOT32X: u32 = 43;

/// 24-bit absolute address in bits 23:0 of a 48-bit instr
///
/// Targets:
///
/// * Type 25a (PC_DIRECT)
pub const R_SHARC_ADDR24_V3: u32 = 0x0b;

/// 32-bit absolute address in bits 31:0 of a 48-bit instr
///
/// Targets:
///
/// * Type 14a
/// * Type 14d
/// * Type 15a
/// * Type 16a
/// * Type 17a
/// * Type 18a
/// * Type 19a
pub const R_SHARC_ADDR32_V3: u32 = 0x0c;

/// 32-bit absolute address in bits 31:0 of a 32-bit data location
///
/// Represented with `RelocationEncoding::Generic`
pub const R_SHARC_ADDR_VAR_V3: u32 = 0x0d;

/// 6-bit PC-relative address in bits 32:27 of a 48-bit instr
///
/// Targets:
///
/// * Type 9a
/// * Type 10a
pub const R_SHARC_PCRSHORT_V3: u32 = 0x0e;

/// 24-bit PC-relative address in bits 23:0 of a 48-bit instr
///
/// Targets:
///
/// * Type 8a
/// * Type 12a (truncated to 23 bits after relocation)
/// * Type 13a (truncated to 23 bits after relocation)
/// * Type 25a (PC Relative)
pub const R_SHARC_PCRLONG_V3: u32 = 0x0f;

/// 6-bit absolute address in bits 32:27 of a 48-bit instr
///
/// Targets:
///
/// * Type 4a
/// * Type 4b
/// * Type 4d
pub const R_SHARC_DATA6_V3: u32 = 0x10;

/// 16-bit absolute address in bits 39:24 of a 48-bit instr
///
/// Targets:
///
/// * Type 12a
pub const R_SHARC_DATA16_V3: u32 = 0x11;

/// 6-bit absolute address into bits 16:11 of a 32-bit instr
///
/// Targets:
///
/// * Type 4b
pub const R_SHARC_DATA6_VISA_V3: u32 = 0x12;

/// 7-bit absolute address into bits 6:0 of a 32-bit instr
pub const R_SHARC_DATA7_VISA_V3: u32 = 0x13;

/// 16-bit absolute address into bits 15:0 of a 32-bit instr
pub const R_SHARC_DATA16_VISA_V3: u32 = 0x14;

/// 6-bit PC-relative address into bits 16:11 of a Type B
///
/// Targets:
///
/// * Type 9b
pub const R_SHARC_PCR6_VISA_V3: u32 = 0x17;

/// 16-bit absolute address into bits 15:0 of a 16-bit location.
///
/// Represented with `RelocationEncoding::Generic`
pub const R_SHARC_ADDR_VAR16_V3: u32 = 0x19;

pub const R_SHARC_CALC_PUSH_ADDR: u32 = 0xe0;

pub const R_SHARC_CALC_PUSH_ADDEND: u32 = 0xe1;

pub const R_SHARC_CALC_ADD: u32 = 0xe2;

pub const R_SHARC_CALC_SUB: u32 = 0xe3;

pub const R_SHARC_CALC_MUL: u32 = 0xe4;

pub const R_SHARC_CALC_DIV: u32 = 0xe5;

pub const R_SHARC_CALC_MOD: u32 = 0xe6;

pub const R_SHARC_CALC_LSHIFT: u32 = 0xe7;

pub const R_SHARC_CALC_RSHIFT: u32 = 0xe8;

pub const R_SHARC_CALC_AND: u32 = 0xe9;

pub const R_SHARC_CALC_OR: u32 = 0xea;

pub const R_SHARC_CALC_XOR: u32 = 0xeb;

pub const R_SHARC_CALC_PUSH_LEN: u32 = 0xec;

pub const R_SHARC_CALC_NOT: u32 = 0xf6;

/// .adi.attributes
pub const SHT_SHARC_ADI_ATTRIBUTES: u32 = SHT_LOPROC + 0x2;

/// Global register reserved to app.
pub const STT_SPARC_REGISTER: u8 = 13;

pub const EF_SPARCV9_MM: u32 = 3;

pub const EF_SPARCV9_TSO: u32 = 0;

pub const EF_SPARCV9_PSO: u32 = 1;

pub const EF_SPARCV9_RMO: u32 = 2;

/// little endian data
pub const EF_SPARC_LEDATA: u32 = 0x80_0000;

pub const EF_SPARC_EXT_MASK: u32 = 0xFF_FF00;

/// generic V8+ features
pub const EF_SPARC_32PLUS: u32 = 0x00_0100;

/// Sun UltraSPARC1 extensions
pub const EF_SPARC_SUN_US1: u32 = 0x00_0200;

/// HAL R1 extensions
pub const EF_SPARC_HAL_R1: u32 = 0x00_0400;

/// Sun UltraSPARCIII extensions
pub const EF_SPARC_SUN_US3: u32 = 0x00_0800;

/// No reloc
pub const R_SPARC_NONE: u32 = 0;

/// Direct 8 bit
pub const R_SPARC_8: u32 = 1;

/// Direct 16 bit
pub const R_SPARC_16: u32 = 2;

/// Direct 32 bit
pub const R_SPARC_32: u32 = 3;

/// PC relative 8 bit
pub const R_SPARC_DISP8: u32 = 4;

/// PC relative 16 bit
pub const R_SPARC_DISP16: u32 = 5;

/// PC relative 32 bit
pub const R_SPARC_DISP32: u32 = 6;

/// PC relative 30 bit shifted
pub const R_SPARC_WDISP30: u32 = 7;

/// PC relative 22 bit shifted
pub const R_SPARC_WDISP22: u32 = 8;

/// High 22 bit
pub const R_SPARC_HI22: u32 = 9;

/// Direct 22 bit
pub const R_SPARC_22: u32 = 10;

/// Direct 13 bit
pub const R_SPARC_13: u32 = 11;

/// Truncated 10 bit
pub const R_SPARC_LO10: u32 = 12;

/// Truncated 10 bit GOT entry
pub const R_SPARC_GOT10: u32 = 13;

/// 13 bit GOT entry
pub const R_SPARC_GOT13: u32 = 14;

/// 22 bit GOT entry shifted
pub const R_SPARC_GOT22: u32 = 15;

/// PC relative 10 bit truncated
pub const R_SPARC_PC10: u32 = 16;

/// PC relative 22 bit shifted
pub const R_SPARC_PC22: u32 = 17;

/// 30 bit PC relative PLT address
pub const R_SPARC_WPLT30: u32 = 18;

/// Copy symbol at runtime
pub const R_SPARC_COPY: u32 = 19;

/// Create GOT entry
pub const R_SPARC_GLOB_DAT: u32 = 20;

/// Create PLT entry
pub const R_SPARC_JMP_SLOT: u32 = 21;

/// Adjust by program base
pub const R_SPARC_RELATIVE: u32 = 22;

/// Direct 32 bit unaligned
pub const R_SPARC_UA32: u32 = 23;

/// Direct 32 bit ref to PLT entry
pub const R_SPARC_PLT32: u32 = 24;

/// High 22 bit PLT entry
pub const R_SPARC_HIPLT22: u32 = 25;

/// Truncated 10 bit PLT entry
pub const R_SPARC_LOPLT10: u32 = 26;

/// PC rel 32 bit ref to PLT entry
pub const R_SPARC_PCPLT32: u32 = 27;

/// PC rel high 22 bit PLT entry
pub const R_SPARC_PCPLT22: u32 = 28;

/// PC rel trunc 10 bit PLT entry
pub const R_SPARC_PCPLT10: u32 = 29;

/// Direct 10 bit
pub const R_SPARC_10: u32 = 30;

/// Direct 11 bit
pub const R_SPARC_11: u32 = 31;

/// Direct 64 bit
pub const R_SPARC_64: u32 = 32;

/// 10bit with secondary 13bit addend
pub const R_SPARC_OLO10: u32 = 33;

/// Top 22 bits of direct 64 bit
pub const R_SPARC_HH22: u32 = 34;

/// High middle 10 bits of ...
pub const R_SPARC_HM10: u32 = 35;

/// Low middle 22 bits of ...
pub const R_SPARC_LM22: u32 = 36;

/// Top 22 bits of pc rel 64 bit
pub const R_SPARC_PC_HH22: u32 = 37;

/// High middle 10 bit of ...
pub const R_SPARC_PC_HM10: u32 = 38;

/// Low miggle 22 bits of ...
pub const R_SPARC_PC_LM22: u32 = 39;

/// PC relative 16 bit shifted
pub const R_SPARC_WDISP16: u32 = 40;

/// PC relative 19 bit shifted
pub const R_SPARC_WDISP19: u32 = 41;

/// was part of v9 ABI but was removed
pub const R_SPARC_GLOB_JMP: u32 = 42;

/// Direct 7 bit
pub const R_SPARC_7: u32 = 43;

/// Direct 5 bit
pub const R_SPARC_5: u32 = 44;

/// Direct 6 bit
pub const R_SPARC_6: u32 = 45;

/// PC relative 64 bit
pub const R_SPARC_DISP64: u32 = 46;

/// Direct 64 bit ref to PLT entry
pub const R_SPARC_PLT64: u32 = 47;

/// High 22 bit complemented
pub const R_SPARC_HIX22: u32 = 48;

/// Truncated 11 bit complemented
pub const R_SPARC_LOX10: u32 = 49;

/// Direct high 12 of 44 bit
pub const R_SPARC_H44: u32 = 50;

/// Direct mid 22 of 44 bit
pub const R_SPARC_M44: u32 = 51;

/// Direct low 10 of 44 bit
pub const R_SPARC_L44: u32 = 52;

/// Global register usage
pub const R_SPARC_REGISTER: u32 = 53;

/// Direct 64 bit unaligned
pub const R_SPARC_UA64: u32 = 54;

/// Direct 16 bit unaligned
pub const R_SPARC_UA16: u32 = 55;

pub const R_SPARC_TLS_GD_HI22: u32 = 56;

pub const R_SPARC_TLS_GD_LO10: u32 = 57;

pub const R_SPARC_TLS_GD_ADD: u32 = 58;

pub const R_SPARC_TLS_GD_CALL: u32 = 59;

pub const R_SPARC_TLS_LDM_HI22: u32 = 60;

pub const R_SPARC_TLS_LDM_LO10: u32 = 61;

pub const R_SPARC_TLS_LDM_ADD: u32 = 62;

pub const R_SPARC_TLS_LDM_CALL: u32 = 63;

pub const R_SPARC_TLS_LDO_HIX22: u32 = 64;

pub const R_SPARC_TLS_LDO_LOX10: u32 = 65;

pub const R_SPARC_TLS_LDO_ADD: u32 = 66;

pub const R_SPARC_TLS_IE_HI22: u32 = 67;

pub const R_SPARC_TLS_IE_LO10: u32 = 68;

pub const R_SPARC_TLS_IE_LD: u32 = 69;

pub const R_SPARC_TLS_IE_LDX: u32 = 70;

pub const R_SPARC_TLS_IE_ADD: u32 = 71;

pub const R_SPARC_TLS_LE_HIX22: u32 = 72;

pub const R_SPARC_TLS_LE_LOX10: u32 = 73;

pub const R_SPARC_TLS_DTPMOD32: u32 = 74;

pub const R_SPARC_TLS_DTPMOD64: u32 = 75;

pub const R_SPARC_TLS_DTPOFF32: u32 = 76;

pub const R_SPARC_TLS_DTPOFF64: u32 = 77;

pub const R_SPARC_TLS_TPOFF32: u32 = 78;

pub const R_SPARC_TLS_TPOFF64: u32 = 79;

pub const R_SPARC_GOTDATA_HIX22: u32 = 80;

pub const R_SPARC_GOTDATA_LOX10: u32 = 81;

pub const R_SPARC_GOTDATA_OP_HIX22: u32 = 82;

pub const R_SPARC_GOTDATA_OP_LOX10: u32 = 83;

pub const R_SPARC_GOTDATA_OP: u32 = 84;

pub const R_SPARC_H34: u32 = 85;

pub const R_SPARC_SIZE32: u32 = 86;

pub const R_SPARC_SIZE64: u32 = 87;

pub const R_SPARC_WDISP10: u32 = 88;

pub const R_SPARC_JMP_IREL: u32 = 248;

pub const R_SPARC_IRELATIVE: u32 = 249;

pub const R_SPARC_GNU_VTINHERIT: u32 = 250;

pub const R_SPARC_GNU_VTENTRY: u32 = 251;

pub const R_SPARC_REV32: u32 = 252;

pub const DT_SPARC_REGISTER: u32 = 0x7000_0001;

/// A .noreorder directive was used.
pub const EF_MIPS_NOREORDER: u32 = 1;

/// Contains PIC code.
pub const EF_MIPS_PIC: u32 = 2;

/// Uses PIC calling sequence.
pub const EF_MIPS_CPIC: u32 = 4;

pub const EF_MIPS_XGOT: u32 = 8;

pub const EF_MIPS_64BIT_WHIRL: u32 = 16;

pub const EF_MIPS_ABI2: u32 = 32;

pub const EF_MIPS_ABI_ON32: u32 = 64;

/// Uses FP64 (12 callee-saved).
pub const EF_MIPS_FP64: u32 = 512;

/// Uses IEEE 754-2008 NaN encoding.
pub const EF_MIPS_NAN2008: u32 = 1024;

/// MIPS architecture level.
pub const EF_MIPS_ARCH: u32 = 0xf000_0000;

/// The first MIPS 32 bit ABI
pub const EF_MIPS_ABI_O32: u32 = 0x0000_1000;

/// O32 ABI extended for 64-bit architectures
pub const EF_MIPS_ABI_O64: u32 = 0x0000_2000;

/// EABI in 32-bit mode
pub const EF_MIPS_ABI_EABI32: u32 = 0x0000_3000;

/// EABI in 64-bit mode
pub const EF_MIPS_ABI_EABI64: u32 = 0x0000_4000;

/// Mask for selecting EF_MIPS_ABI_ variant
pub const EF_MIPS_ABI: u32 = 0x0000_f000;

/// -mips1 code.
pub const EF_MIPS_ARCH_1: u32 = 0x0000_0000;

/// -mips2 code.
pub const EF_MIPS_ARCH_2: u32 = 0x1000_0000;

/// -mips3 code.
pub const EF_MIPS_ARCH_3: u32 = 0x2000_0000;

/// -mips4 code.
pub const EF_MIPS_ARCH_4: u32 = 0x3000_0000;

/// -mips5 code.
pub const EF_MIPS_ARCH_5: u32 = 0x4000_0000;

/// MIPS32 code.
pub const EF_MIPS_ARCH_32: u32 = 0x5000_0000;

/// MIPS64 code.
pub const EF_MIPS_ARCH_64: u32 = 0x6000_0000;

/// MIPS32r2 code.
pub const EF_MIPS_ARCH_32R2: u32 = 0x7000_0000;

/// MIPS64r2 code.
pub const EF_MIPS_ARCH_64R2: u32 = 0x8000_0000;

/// MIPS32r6 code
pub const EF_MIPS_ARCH_32R6: u32 = 0x9000_0000;

/// MIPS64r6 code
pub const EF_MIPS_ARCH_64R6: u32 = 0xa000_0000;
