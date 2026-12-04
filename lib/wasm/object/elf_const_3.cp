// Source: crates.io/object (https://github.com/gimli-rs/object)
// ELF32/ELF64 format constants part 3 mirroring `object::elf`.

import { STT_LOOS, PT_LOOS } from "./elf_const_1.cp";
import { DT_LOPROC } from "./elf_const_2.cp";

const FEATURE_OBJECT_ELF: bool = true;

/// Allocated common symbols.
pub const SHN_MIPS_ACOMMON: u16 = 0xff00;

/// Allocated test symbols.
pub const SHN_MIPS_TEXT: u16 = 0xff01;

/// Allocated data symbols.
pub const SHN_MIPS_DATA: u16 = 0xff02;

/// Small common symbols.
pub const SHN_MIPS_SCOMMON: u16 = 0xff03;

/// Small undefined symbols.
pub const SHN_MIPS_SUNDEFINED: u16 = 0xff04;

/// Shared objects used in link.
pub const SHT_MIPS_LIBLIST: u32 = 0x7000_0000;

pub const SHT_MIPS_MSYM: u32 = 0x7000_0001;

/// Conflicting symbols.
pub const SHT_MIPS_CONFLICT: u32 = 0x7000_0002;

/// Global data area sizes.
pub const SHT_MIPS_GPTAB: u32 = 0x7000_0003;

/// Reserved for SGI/MIPS compilers
pub const SHT_MIPS_UCODE: u32 = 0x7000_0004;

/// MIPS ECOFF debugging info.
pub const SHT_MIPS_DEBUG: u32 = 0x7000_0005;

/// Register usage information.
pub const SHT_MIPS_REGINFO: u32 = 0x7000_0006;

pub const SHT_MIPS_PACKAGE: u32 = 0x7000_0007;

pub const SHT_MIPS_PACKSYM: u32 = 0x7000_0008;

pub const SHT_MIPS_RELD: u32 = 0x7000_0009;

pub const SHT_MIPS_IFACE: u32 = 0x7000_000b;

pub const SHT_MIPS_CONTENT: u32 = 0x7000_000c;

/// Miscellaneous options.
pub const SHT_MIPS_OPTIONS: u32 = 0x7000_000d;

pub const SHT_MIPS_SHDR: u32 = 0x7000_0010;

pub const SHT_MIPS_FDESC: u32 = 0x7000_0011;

pub const SHT_MIPS_EXTSYM: u32 = 0x7000_0012;

pub const SHT_MIPS_DENSE: u32 = 0x7000_0013;

pub const SHT_MIPS_PDESC: u32 = 0x7000_0014;

pub const SHT_MIPS_LOCSYM: u32 = 0x7000_0015;

pub const SHT_MIPS_AUXSYM: u32 = 0x7000_0016;

pub const SHT_MIPS_OPTSYM: u32 = 0x7000_0017;

pub const SHT_MIPS_LOCSTR: u32 = 0x7000_0018;

pub const SHT_MIPS_LINE: u32 = 0x7000_0019;

pub const SHT_MIPS_RFDESC: u32 = 0x7000_001a;

pub const SHT_MIPS_DELTASYM: u32 = 0x7000_001b;

pub const SHT_MIPS_DELTAINST: u32 = 0x7000_001c;

pub const SHT_MIPS_DELTACLASS: u32 = 0x7000_001d;

/// DWARF debugging information.
pub const SHT_MIPS_DWARF: u32 = 0x7000_001e;

pub const SHT_MIPS_DELTADECL: u32 = 0x7000_001f;

pub const SHT_MIPS_SYMBOL_LIB: u32 = 0x7000_0020;

/// Event section.
pub const SHT_MIPS_EVENTS: u32 = 0x7000_0021;

pub const SHT_MIPS_TRANSLATE: u32 = 0x7000_0022;

pub const SHT_MIPS_PIXIE: u32 = 0x7000_0023;

pub const SHT_MIPS_XLATE: u32 = 0x7000_0024;

pub const SHT_MIPS_XLATE_DEBUG: u32 = 0x7000_0025;

pub const SHT_MIPS_WHIRL: u32 = 0x7000_0026;

pub const SHT_MIPS_EH_REGION: u32 = 0x7000_0027;

pub const SHT_MIPS_XLATE_OLD: u32 = 0x7000_0028;

pub const SHT_MIPS_PDR_EXCEPTION: u32 = 0x7000_0029;

/// Must be in global data area.
pub const SHF_MIPS_GPREL: u32 = 0x1000_0000;

pub const SHF_MIPS_MERGE: u32 = 0x2000_0000;

pub const SHF_MIPS_ADDR: u32 = 0x4000_0000;

pub const SHF_MIPS_STRINGS: u32 = 0x8000_0000;

pub const SHF_MIPS_NOSTRIP: u32 = 0x0800_0000;

pub const SHF_MIPS_LOCAL: u32 = 0x0400_0000;

pub const SHF_MIPS_NAMES: u32 = 0x0200_0000;

pub const SHF_MIPS_NODUPE: u32 = 0x0100_0000;

pub const STO_MIPS_PLT: u8 = 0x8;

/// Only valid for `STB_MIPS_SPLIT_COMMON`.
pub const STO_MIPS_SC_ALIGN_UNUSED: u8 = 0xff;

pub const STB_MIPS_SPLIT_COMMON: u8 = 13;

/// Undefined.
pub const ODK_NULL: u32 = 0;

/// Register usage information.
pub const ODK_REGINFO: u32 = 1;

/// Exception processing options.
pub const ODK_EXCEPTIONS: u32 = 2;

/// Section padding options.
pub const ODK_PAD: u32 = 3;

/// Hardware workarounds performed
pub const ODK_HWPATCH: u32 = 4;

/// record the fill value used by the linker.
pub const ODK_FILL: u32 = 5;

/// reserve space for desktop tools to write.
pub const ODK_TAGS: u32 = 6;

/// HW workarounds.  'AND' bits when merging.
pub const ODK_HWAND: u32 = 7;

/// HW workarounds.  'OR' bits when merging.
pub const ODK_HWOR: u32 = 8;

/// FPE's which MUST be enabled.
pub const OEX_FPU_MIN: u32 = 0x1f;

/// FPE's which MAY be enabled.
pub const OEX_FPU_MAX: u32 = 0x1f00;

/// page zero must be mapped.
pub const OEX_PAGE0: u32 = 0x10000;

/// Force sequential memory mode?
pub const OEX_SMM: u32 = 0x20000;

/// Force floating point debug mode?
pub const OEX_FPDBUG: u32 = 0x40000;

pub const OEX_PRECISEFP: u32 = OEX_FPDBUG;

/// Dismiss invalid address faults?
pub const OEX_DISMISS: u32 = 0x80000;

pub const OEX_FPU_INVAL: u32 = 0x10;

pub const OEX_FPU_DIV0: u32 = 0x08;

pub const OEX_FPU_OFLO: u32 = 0x04;

pub const OEX_FPU_UFLO: u32 = 0x02;

pub const OEX_FPU_INEX: u32 = 0x01;

/// R4000 end-of-page patch.
pub const OHW_R4KEOP: u32 = 0x1;

/// may need R8000 prefetch patch.
pub const OHW_R8KPFETCH: u32 = 0x2;

/// R5000 end-of-page patch.
pub const OHW_R5KEOP: u32 = 0x4;

/// R5000 cvt.\[ds\].l bug.  clean=1.
pub const OHW_R5KCVTL: u32 = 0x8;

pub const OPAD_PREFIX: u32 = 0x1;

pub const OPAD_POSTFIX: u32 = 0x2;

pub const OPAD_SYMBOL: u32 = 0x4;

pub const OHWA0_R4KEOP_CHECKED: u32 = 0x0000_0001;

pub const OHWA1_R4KEOP_CLEAN: u32 = 0x0000_0002;

/// No reloc
pub const R_MIPS_NONE: u32 = 0;

/// Direct 16 bit
pub const R_MIPS_16: u32 = 1;

/// Direct 32 bit
pub const R_MIPS_32: u32 = 2;

/// PC relative 32 bit
pub const R_MIPS_REL32: u32 = 3;

/// Direct 26 bit shifted
pub const R_MIPS_26: u32 = 4;

/// High 16 bit
pub const R_MIPS_HI16: u32 = 5;

/// Low 16 bit
pub const R_MIPS_LO16: u32 = 6;

/// GP relative 16 bit
pub const R_MIPS_GPREL16: u32 = 7;

/// 16 bit literal entry
pub const R_MIPS_LITERAL: u32 = 8;

/// 16 bit GOT entry
pub const R_MIPS_GOT16: u32 = 9;

/// PC relative 16 bit
pub const R_MIPS_PC16: u32 = 10;

/// 16 bit GOT entry for function
pub const R_MIPS_CALL16: u32 = 11;

/// GP relative 32 bit
pub const R_MIPS_GPREL32: u32 = 12;

pub const R_MIPS_SHIFT5: u32 = 16;

pub const R_MIPS_SHIFT6: u32 = 17;

pub const R_MIPS_64: u32 = 18;

pub const R_MIPS_GOT_DISP: u32 = 19;

pub const R_MIPS_GOT_PAGE: u32 = 20;

pub const R_MIPS_GOT_OFST: u32 = 21;

pub const R_MIPS_GOT_HI16: u32 = 22;

pub const R_MIPS_GOT_LO16: u32 = 23;

pub const R_MIPS_SUB: u32 = 24;

pub const R_MIPS_INSERT_A: u32 = 25;

pub const R_MIPS_INSERT_B: u32 = 26;

pub const R_MIPS_DELETE: u32 = 27;

pub const R_MIPS_HIGHER: u32 = 28;

pub const R_MIPS_HIGHEST: u32 = 29;

pub const R_MIPS_CALL_HI16: u32 = 30;

pub const R_MIPS_CALL_LO16: u32 = 31;

pub const R_MIPS_SCN_DISP: u32 = 32;

pub const R_MIPS_REL16: u32 = 33;

pub const R_MIPS_ADD_IMMEDIATE: u32 = 34;

pub const R_MIPS_PJUMP: u32 = 35;

pub const R_MIPS_RELGOT: u32 = 36;

pub const R_MIPS_JALR: u32 = 37;

/// Module number 32 bit
pub const R_MIPS_TLS_DTPMOD32: u32 = 38;

/// Module-relative offset 32 bit
pub const R_MIPS_TLS_DTPREL32: u32 = 39;

/// Module number 64 bit
pub const R_MIPS_TLS_DTPMOD64: u32 = 40;

/// Module-relative offset 64 bit
pub const R_MIPS_TLS_DTPREL64: u32 = 41;

/// 16 bit GOT offset for GD
pub const R_MIPS_TLS_GD: u32 = 42;

/// 16 bit GOT offset for LDM
pub const R_MIPS_TLS_LDM: u32 = 43;

/// Module-relative offset, high 16 bits
pub const R_MIPS_TLS_DTPREL_HI16: u32 = 44;

/// Module-relative offset, low 16 bits
pub const R_MIPS_TLS_DTPREL_LO16: u32 = 45;

/// 16 bit GOT offset for IE
pub const R_MIPS_TLS_GOTTPREL: u32 = 46;

/// TP-relative offset, 32 bit
pub const R_MIPS_TLS_TPREL32: u32 = 47;

/// TP-relative offset, 64 bit
pub const R_MIPS_TLS_TPREL64: u32 = 48;

/// TP-relative offset, high 16 bits
pub const R_MIPS_TLS_TPREL_HI16: u32 = 49;

/// TP-relative offset, low 16 bits
pub const R_MIPS_TLS_TPREL_LO16: u32 = 50;

pub const R_MIPS_GLOB_DAT: u32 = 51;

pub const R_MIPS_COPY: u32 = 126;

pub const R_MIPS_JUMP_SLOT: u32 = 127;

/// Register usage information.
pub const PT_MIPS_REGINFO: u32 = 0x7000_0000;

/// Runtime procedure table.
pub const PT_MIPS_RTPROC: u32 = 0x7000_0001;

pub const PT_MIPS_OPTIONS: u32 = 0x7000_0002;

/// FP mode requirement.
pub const PT_MIPS_ABIFLAGS: u32 = 0x7000_0003;

pub const PF_MIPS_LOCAL: u32 = 0x1000_0000;

/// Runtime linker interface version
pub const DT_MIPS_RLD_VERSION: u32 = 0x7000_0001;

/// Timestamp
pub const DT_MIPS_TIME_STAMP: u32 = 0x7000_0002;

/// Checksum
pub const DT_MIPS_ICHECKSUM: u32 = 0x7000_0003;

/// Version string (string tbl index)
pub const DT_MIPS_IVERSION: u32 = 0x7000_0004;

/// Flags
pub const DT_MIPS_FLAGS: u32 = 0x7000_0005;

/// Base address
pub const DT_MIPS_BASE_ADDRESS: u32 = 0x7000_0006;

pub const DT_MIPS_MSYM: u32 = 0x7000_0007;

/// Address of CONFLICT section
pub const DT_MIPS_CONFLICT: u32 = 0x7000_0008;

/// Address of LIBLIST section
pub const DT_MIPS_LIBLIST: u32 = 0x7000_0009;

/// Number of local GOT entries
pub const DT_MIPS_LOCAL_GOTNO: u32 = 0x7000_000a;

/// Number of CONFLICT entries
pub const DT_MIPS_CONFLICTNO: u32 = 0x7000_000b;

/// Number of LIBLIST entries
pub const DT_MIPS_LIBLISTNO: u32 = 0x7000_0010;

/// Number of DYNSYM entries
pub const DT_MIPS_SYMTABNO: u32 = 0x7000_0011;

/// First external DYNSYM
pub const DT_MIPS_UNREFEXTNO: u32 = 0x7000_0012;

/// First GOT entry in DYNSYM
pub const DT_MIPS_GOTSYM: u32 = 0x7000_0013;

/// Number of GOT page table entries
pub const DT_MIPS_HIPAGENO: u32 = 0x7000_0014;

/// Address of run time loader map.
pub const DT_MIPS_RLD_MAP: u32 = 0x7000_0016;

/// Delta C++ class definition.
pub const DT_MIPS_DELTA_CLASS: u32 = 0x7000_0017;

/// Number of entries in DT_MIPS_DELTA_CLASS.
pub const DT_MIPS_DELTA_CLASS_NO: u32 = 0x7000_0018;

/// Delta C++ class instances.
pub const DT_MIPS_DELTA_INSTANCE: u32 = 0x7000_0019;

/// Number of entries in DT_MIPS_DELTA_INSTANCE.
pub const DT_MIPS_DELTA_INSTANCE_NO: u32 = 0x7000_001a;

/// Delta relocations.
pub const DT_MIPS_DELTA_RELOC: u32 = 0x7000_001b;

/// Number of entries in DT_MIPS_DELTA_RELOC.
pub const DT_MIPS_DELTA_RELOC_NO: u32 = 0x7000_001c;

/// Delta symbols that Delta relocations refer to.
pub const DT_MIPS_DELTA_SYM: u32 = 0x7000_001d;

/// Number of entries in DT_MIPS_DELTA_SYM.
pub const DT_MIPS_DELTA_SYM_NO: u32 = 0x7000_001e;

/// Delta symbols that hold the class declaration.
pub const DT_MIPS_DELTA_CLASSSYM: u32 = 0x7000_0020;

/// Number of entries in DT_MIPS_DELTA_CLASSSYM.
pub const DT_MIPS_DELTA_CLASSSYM_NO: u32 = 0x7000_0021;

/// Flags indicating for C++ flavor.
pub const DT_MIPS_CXX_FLAGS: u32 = 0x7000_0022;

pub const DT_MIPS_PIXIE_INIT: u32 = 0x7000_0023;

pub const DT_MIPS_SYMBOL_LIB: u32 = 0x7000_0024;

pub const DT_MIPS_LOCALPAGE_GOTIDX: u32 = 0x7000_0025;

pub const DT_MIPS_LOCAL_GOTIDX: u32 = 0x7000_0026;

pub const DT_MIPS_HIDDEN_GOTIDX: u32 = 0x7000_0027;

pub const DT_MIPS_PROTECTED_GOTIDX: u32 = 0x7000_0028;

/// Address of .options.
pub const DT_MIPS_OPTIONS: u32 = 0x7000_0029;

/// Address of .interface.
pub const DT_MIPS_INTERFACE: u32 = 0x7000_002a;

pub const DT_MIPS_DYNSTR_ALIGN: u32 = 0x7000_002b;

/// Size of the .interface section.
pub const DT_MIPS_INTERFACE_SIZE: u32 = 0x7000_002c;

/// Address of rld_text_rsolve function stored in GOT.
pub const DT_MIPS_RLD_TEXT_RESOLVE_ADDR: u32 = 0x7000_002d;

/// Default suffix of dso to be added by rld on dlopen() calls.
pub const DT_MIPS_PERF_SUFFIX: u32 = 0x7000_002e;

/// (O32)Size of compact rel section.
pub const DT_MIPS_COMPACT_SIZE: u32 = 0x7000_002f;

/// GP value for aux GOTs.
pub const DT_MIPS_GP_VALUE: u32 = 0x7000_0030;

/// Address of aux .dynamic.
pub const DT_MIPS_AUX_DYNAMIC: u32 = 0x7000_0031;

/// The address of .got.plt in an executable using the new non-PIC ABI.
pub const DT_MIPS_PLTGOT: u32 = 0x7000_0032;

/// The base of the PLT in an executable using the new non-PIC ABI if that PLT is writable.  For a non-writable PLT, this is omitted or has a zero value.
pub const DT_MIPS_RWPLT: u32 = 0x7000_0034;

/// An alternative description of the classic MIPS RLD_MAP that is usable in a PIE as it stores a relative offset from the address of the tag rather than an absolute address.
pub const DT_MIPS_RLD_MAP_REL: u32 = 0x7000_0035;

/// No flags
pub const RHF_NONE: u32 = 0;

/// Use quickstart
pub const RHF_QUICKSTART: u32 = 1 << 0;

/// Hash size not power of 2
pub const RHF_NOTPOT: u32 = 1 << 1;

/// Ignore LD_LIBRARY_PATH
pub const RHF_NO_LIBRARY_REPLACEMENT: u32 = 1 << 2;

pub const RHF_NO_MOVE: u32 = 1 << 3;

pub const RHF_SGI_ONLY: u32 = 1 << 4;

pub const RHF_GUARANTEE_INIT: u32 = 1 << 5;

pub const RHF_DELTA_C_PLUS_PLUS: u32 = 1 << 6;

pub const RHF_GUARANTEE_START_INIT: u32 = 1 << 7;

pub const RHF_PIXIE: u32 = 1 << 8;

pub const RHF_DEFAULT_DELAY_LOAD: u32 = 1 << 9;

pub const RHF_REQUICKSTART: u32 = 1 << 10;

pub const RHF_REQUICKSTARTED: u32 = 1 << 11;

pub const RHF_CORD: u32 = 1 << 12;

pub const RHF_NO_UNRES_UNDEF: u32 = 1 << 13;

pub const RHF_RLD_ORDER_SAFE: u32 = 1 << 14;

pub const LL_NONE: u32 = 0;

/// Require exact match
pub const LL_EXACT_MATCH: u32 = 1 << 0;

/// Ignore interface version
pub const LL_IGNORE_INT_VER: u32 = 1 << 1;

pub const LL_REQUIRE_MINOR: u32 = 1 << 2;

pub const LL_EXPORTS: u32 = 1 << 3;

pub const LL_DELAY_LOAD: u32 = 1 << 4;

pub const LL_DELTA: u32 = 1 << 5;

/// Trap nil pointer dereference.
pub const EF_PARISC_TRAPNIL: u32 = 0x0001_0000;

/// Program uses arch. extensions.
pub const EF_PARISC_EXT: u32 = 0x0002_0000;

/// Program expects little endian.
pub const EF_PARISC_LSB: u32 = 0x0004_0000;

/// Program expects wide mode.
pub const EF_PARISC_WIDE: u32 = 0x0008_0000;

/// No kernel assisted branch prediction.
pub const EF_PARISC_NO_KABP: u32 = 0x0010_0000;

/// Allow lazy swapping.
pub const EF_PARISC_LAZYSWAP: u32 = 0x0040_0000;

/// Architecture version.
pub const EF_PARISC_ARCH: u32 = 0x0000_ffff;

/// PA-RISC 1.0 big-endian.
pub const EFA_PARISC_1_0: u32 = 0x020b;

/// PA-RISC 1.1 big-endian.
pub const EFA_PARISC_1_1: u32 = 0x0210;

/// PA-RISC 2.0 big-endian.
pub const EFA_PARISC_2_0: u32 = 0x0214;

/// Section for tentatively declared symbols in ANSI C.
pub const SHN_PARISC_ANSI_COMMON: u16 = 0xff00;

/// Common blocks in huge model.
pub const SHN_PARISC_HUGE_COMMON: u16 = 0xff01;

/// Contains product specific ext.
pub const SHT_PARISC_EXT: u32 = 0x7000_0000;

/// Unwind information.
pub const SHT_PARISC_UNWIND: u32 = 0x7000_0001;

/// Debug info for optimized code.
pub const SHT_PARISC_DOC: u32 = 0x7000_0002;

/// Section with short addressing.
pub const SHF_PARISC_SHORT: u32 = 0x2000_0000;

/// Section far from gp.
pub const SHF_PARISC_HUGE: u32 = 0x4000_0000;

/// Static branch prediction code.
pub const SHF_PARISC_SBP: u32 = 0x8000_0000;

/// Millicode function entry point.
pub const STT_PARISC_MILLICODE: u8 = 13;

pub const STT_HP_OPAQUE: u8 = STT_LOOS + 0x1;

pub const STT_HP_STUB: u8 = STT_LOOS + 0x2;

/// No reloc.
pub const R_PARISC_NONE: u32 = 0;

/// Direct 32-bit reference.
pub const R_PARISC_DIR32: u32 = 1;

/// Left 21 bits of eff. address.
pub const R_PARISC_DIR21L: u32 = 2;

/// Right 17 bits of eff. address.
pub const R_PARISC_DIR17R: u32 = 3;

/// 17 bits of eff. address.
pub const R_PARISC_DIR17F: u32 = 4;

/// Right 14 bits of eff. address.
pub const R_PARISC_DIR14R: u32 = 6;

/// 32-bit rel. address.
pub const R_PARISC_PCREL32: u32 = 9;

/// Left 21 bits of rel. address.
pub const R_PARISC_PCREL21L: u32 = 10;

/// Right 17 bits of rel. address.
pub const R_PARISC_PCREL17R: u32 = 11;

/// 17 bits of rel. address.
pub const R_PARISC_PCREL17F: u32 = 12;

/// Right 14 bits of rel. address.
pub const R_PARISC_PCREL14R: u32 = 14;

/// Left 21 bits of rel. address.
pub const R_PARISC_DPREL21L: u32 = 18;

/// Right 14 bits of rel. address.
pub const R_PARISC_DPREL14R: u32 = 22;

/// GP-relative, left 21 bits.
pub const R_PARISC_GPREL21L: u32 = 26;

/// GP-relative, right 14 bits.
pub const R_PARISC_GPREL14R: u32 = 30;

/// LT-relative, left 21 bits.
pub const R_PARISC_LTOFF21L: u32 = 34;

/// LT-relative, right 14 bits.
pub const R_PARISC_LTOFF14R: u32 = 38;

/// 32 bits section rel. address.
pub const R_PARISC_SECREL32: u32 = 41;

/// No relocation, set segment base.
pub const R_PARISC_SEGBASE: u32 = 48;

/// 32 bits segment rel. address.
pub const R_PARISC_SEGREL32: u32 = 49;

/// PLT rel. address, left 21 bits.
pub const R_PARISC_PLTOFF21L: u32 = 50;

/// PLT rel. address, right 14 bits.
pub const R_PARISC_PLTOFF14R: u32 = 54;

/// 32 bits LT-rel. function pointer.
pub const R_PARISC_LTOFF_FPTR32: u32 = 57;

/// LT-rel. fct ptr, left 21 bits.
pub const R_PARISC_LTOFF_FPTR21L: u32 = 58;

/// LT-rel. fct ptr, right 14 bits.
pub const R_PARISC_LTOFF_FPTR14R: u32 = 62;

/// 64 bits function address.
pub const R_PARISC_FPTR64: u32 = 64;

/// 32 bits function address.
pub const R_PARISC_PLABEL32: u32 = 65;

/// Left 21 bits of fdesc address.
pub const R_PARISC_PLABEL21L: u32 = 66;

/// Right 14 bits of fdesc address.
pub const R_PARISC_PLABEL14R: u32 = 70;

/// 64 bits PC-rel. address.
pub const R_PARISC_PCREL64: u32 = 72;

/// 22 bits PC-rel. address.
pub const R_PARISC_PCREL22F: u32 = 74;

/// PC-rel. address, right 14 bits.
pub const R_PARISC_PCREL14WR: u32 = 75;

/// PC rel. address, right 14 bits.
pub const R_PARISC_PCREL14DR: u32 = 76;

/// 16 bits PC-rel. address.
pub const R_PARISC_PCREL16F: u32 = 77;

/// 16 bits PC-rel. address.
pub const R_PARISC_PCREL16WF: u32 = 78;

/// 16 bits PC-rel. address.
pub const R_PARISC_PCREL16DF: u32 = 79;

/// 64 bits of eff. address.
pub const R_PARISC_DIR64: u32 = 80;

/// 14 bits of eff. address.
pub const R_PARISC_DIR14WR: u32 = 83;

/// 14 bits of eff. address.
pub const R_PARISC_DIR14DR: u32 = 84;

/// 16 bits of eff. address.
pub const R_PARISC_DIR16F: u32 = 85;

/// 16 bits of eff. address.
pub const R_PARISC_DIR16WF: u32 = 86;

/// 16 bits of eff. address.
pub const R_PARISC_DIR16DF: u32 = 87;

/// 64 bits of GP-rel. address.
pub const R_PARISC_GPREL64: u32 = 88;

/// GP-rel. address, right 14 bits.
pub const R_PARISC_GPREL14WR: u32 = 91;

/// GP-rel. address, right 14 bits.
pub const R_PARISC_GPREL14DR: u32 = 92;

/// 16 bits GP-rel. address.
pub const R_PARISC_GPREL16F: u32 = 93;

/// 16 bits GP-rel. address.
pub const R_PARISC_GPREL16WF: u32 = 94;

/// 16 bits GP-rel. address.
pub const R_PARISC_GPREL16DF: u32 = 95;

/// 64 bits LT-rel. address.
pub const R_PARISC_LTOFF64: u32 = 96;

/// LT-rel. address, right 14 bits.
pub const R_PARISC_LTOFF14WR: u32 = 99;

/// LT-rel. address, right 14 bits.
pub const R_PARISC_LTOFF14DR: u32 = 100;

/// 16 bits LT-rel. address.
pub const R_PARISC_LTOFF16F: u32 = 101;

/// 16 bits LT-rel. address.
pub const R_PARISC_LTOFF16WF: u32 = 102;

/// 16 bits LT-rel. address.
pub const R_PARISC_LTOFF16DF: u32 = 103;

/// 64 bits section rel. address.
pub const R_PARISC_SECREL64: u32 = 104;

/// 64 bits segment rel. address.
pub const R_PARISC_SEGREL64: u32 = 112;

/// PLT-rel. address, right 14 bits.
pub const R_PARISC_PLTOFF14WR: u32 = 115;

/// PLT-rel. address, right 14 bits.
pub const R_PARISC_PLTOFF14DR: u32 = 116;

/// 16 bits LT-rel. address.
pub const R_PARISC_PLTOFF16F: u32 = 117;

/// 16 bits PLT-rel. address.
pub const R_PARISC_PLTOFF16WF: u32 = 118;

/// 16 bits PLT-rel. address.
pub const R_PARISC_PLTOFF16DF: u32 = 119;

/// 64 bits LT-rel. function ptr.
pub const R_PARISC_LTOFF_FPTR64: u32 = 120;

/// LT-rel. fct. ptr., right 14 bits.
pub const R_PARISC_LTOFF_FPTR14WR: u32 = 123;

/// LT-rel. fct. ptr., right 14 bits.
pub const R_PARISC_LTOFF_FPTR14DR: u32 = 124;

/// 16 bits LT-rel. function ptr.
pub const R_PARISC_LTOFF_FPTR16F: u32 = 125;

/// 16 bits LT-rel. function ptr.
pub const R_PARISC_LTOFF_FPTR16WF: u32 = 126;

/// 16 bits LT-rel. function ptr.
pub const R_PARISC_LTOFF_FPTR16DF: u32 = 127;

pub const R_PARISC_LORESERVE: u32 = 128;

/// Copy relocation.
pub const R_PARISC_COPY: u32 = 128;

/// Dynamic reloc, imported PLT
pub const R_PARISC_IPLT: u32 = 129;

/// Dynamic reloc, exported PLT
pub const R_PARISC_EPLT: u32 = 130;

/// 32 bits TP-rel. address.
pub const R_PARISC_TPREL32: u32 = 153;

/// TP-rel. address, left 21 bits.
pub const R_PARISC_TPREL21L: u32 = 154;

/// TP-rel. address, right 14 bits.
pub const R_PARISC_TPREL14R: u32 = 158;

/// LT-TP-rel. address, left 21 bits.
pub const R_PARISC_LTOFF_TP21L: u32 = 162;

/// LT-TP-rel. address, right 14 bits.
pub const R_PARISC_LTOFF_TP14R: u32 = 166;

/// 14 bits LT-TP-rel. address.
pub const R_PARISC_LTOFF_TP14F: u32 = 167;

/// 64 bits TP-rel. address.
pub const R_PARISC_TPREL64: u32 = 216;

/// TP-rel. address, right 14 bits.
pub const R_PARISC_TPREL14WR: u32 = 219;

/// TP-rel. address, right 14 bits.
pub const R_PARISC_TPREL14DR: u32 = 220;

/// 16 bits TP-rel. address.
pub const R_PARISC_TPREL16F: u32 = 221;

/// 16 bits TP-rel. address.
pub const R_PARISC_TPREL16WF: u32 = 222;

/// 16 bits TP-rel. address.
pub const R_PARISC_TPREL16DF: u32 = 223;

/// 64 bits LT-TP-rel. address.
pub const R_PARISC_LTOFF_TP64: u32 = 224;

/// LT-TP-rel. address, right 14 bits.
pub const R_PARISC_LTOFF_TP14WR: u32 = 227;

/// LT-TP-rel. address, right 14 bits.
pub const R_PARISC_LTOFF_TP14DR: u32 = 228;

/// 16 bits LT-TP-rel. address.
pub const R_PARISC_LTOFF_TP16F: u32 = 229;

/// 16 bits LT-TP-rel. address.
pub const R_PARISC_LTOFF_TP16WF: u32 = 230;

/// 16 bits LT-TP-rel. address.
pub const R_PARISC_LTOFF_TP16DF: u32 = 231;

pub const R_PARISC_GNU_VTENTRY: u32 = 232;

pub const R_PARISC_GNU_VTINHERIT: u32 = 233;

/// GD 21-bit left.
pub const R_PARISC_TLS_GD21L: u32 = 234;

/// GD 14-bit right.
pub const R_PARISC_TLS_GD14R: u32 = 235;

/// GD call to __t_g_a.
pub const R_PARISC_TLS_GDCALL: u32 = 236;

/// LD module 21-bit left.
pub const R_PARISC_TLS_LDM21L: u32 = 237;

/// LD module 14-bit right.
pub const R_PARISC_TLS_LDM14R: u32 = 238;

/// LD module call to __t_g_a.
pub const R_PARISC_TLS_LDMCALL: u32 = 239;

/// LD offset 21-bit left.
pub const R_PARISC_TLS_LDO21L: u32 = 240;

/// LD offset 14-bit right.
pub const R_PARISC_TLS_LDO14R: u32 = 241;

/// DTP module 32-bit.
pub const R_PARISC_TLS_DTPMOD32: u32 = 242;

/// DTP module 64-bit.
pub const R_PARISC_TLS_DTPMOD64: u32 = 243;

/// DTP offset 32-bit.
pub const R_PARISC_TLS_DTPOFF32: u32 = 244;

/// DTP offset 32-bit.
pub const R_PARISC_TLS_DTPOFF64: u32 = 245;

pub const R_PARISC_TLS_LE21L: u32 = R_PARISC_TPREL21L;

pub const R_PARISC_TLS_LE14R: u32 = R_PARISC_TPREL14R;

pub const R_PARISC_TLS_IE21L: u32 = R_PARISC_LTOFF_TP21L;

pub const R_PARISC_TLS_IE14R: u32 = R_PARISC_LTOFF_TP14R;

pub const R_PARISC_TLS_TPREL32: u32 = R_PARISC_TPREL32;

pub const R_PARISC_TLS_TPREL64: u32 = R_PARISC_TPREL64;

pub const R_PARISC_HIRESERVE: u32 = 255;

pub const PT_HP_TLS: u32 = PT_LOOS + 0x0;

pub const PT_HP_CORE_NONE: u32 = PT_LOOS + 0x1;

pub const PT_HP_CORE_VERSION: u32 = PT_LOOS + 0x2;

pub const PT_HP_CORE_KERNEL: u32 = PT_LOOS + 0x3;

pub const PT_HP_CORE_COMM: u32 = PT_LOOS + 0x4;

pub const PT_HP_CORE_PROC: u32 = PT_LOOS + 0x5;

pub const PT_HP_CORE_LOADABLE: u32 = PT_LOOS + 0x6;

pub const PT_HP_CORE_STACK: u32 = PT_LOOS + 0x7;

pub const PT_HP_CORE_SHM: u32 = PT_LOOS + 0x8;

pub const PT_HP_CORE_MMF: u32 = PT_LOOS + 0x9;

pub const PT_HP_PARALLEL: u32 = PT_LOOS + 0x10;

pub const PT_HP_FASTBIND: u32 = PT_LOOS + 0x11;

pub const PT_HP_OPT_ANNOT: u32 = PT_LOOS + 0x12;

pub const PT_HP_HSL_ANNOT: u32 = PT_LOOS + 0x13;

pub const PT_HP_STACK: u32 = PT_LOOS + 0x14;

pub const PT_PARISC_ARCHEXT: u32 = 0x7000_0000;

pub const PT_PARISC_UNWIND: u32 = 0x7000_0001;

pub const PF_PARISC_SBP: u32 = 0x0800_0000;

pub const PF_HP_PAGE_SIZE: u32 = 0x0010_0000;

pub const PF_HP_FAR_SHARED: u32 = 0x0020_0000;

pub const PF_HP_NEAR_SHARED: u32 = 0x0040_0000;

pub const PF_HP_CODE: u32 = 0x0100_0000;

pub const PF_HP_MODIFY: u32 = 0x0200_0000;

pub const PF_HP_LAZYSWAP: u32 = 0x0400_0000;

pub const PF_HP_SBP: u32 = 0x0800_0000;

/// All addresses must be < 2GB.
pub const EF_ALPHA_32BIT: u32 = 1;

/// Relocations for relaxing exist.
pub const EF_ALPHA_CANRELAX: u32 = 2;

pub const SHT_ALPHA_DEBUG: u32 = 0x7000_0001;

pub const SHT_ALPHA_REGINFO: u32 = 0x7000_0002;

pub const SHF_ALPHA_GPREL: u32 = 0x1000_0000;

/// No PV required.
pub const STO_ALPHA_NOPV: u8 = 0x80;

/// PV only used for initial ldgp.
pub const STO_ALPHA_STD_GPLOAD: u8 = 0x88;

/// No reloc
pub const R_ALPHA_NONE: u32 = 0;

/// Direct 32 bit
pub const R_ALPHA_REFLONG: u32 = 1;

/// Direct 64 bit
pub const R_ALPHA_REFQUAD: u32 = 2;

/// GP relative 32 bit
pub const R_ALPHA_GPREL32: u32 = 3;

/// GP relative 16 bit w/optimization
pub const R_ALPHA_LITERAL: u32 = 4;

/// Optimization hint for LITERAL
pub const R_ALPHA_LITUSE: u32 = 5;

/// Add displacement to GP
pub const R_ALPHA_GPDISP: u32 = 6;

/// PC+4 relative 23 bit shifted
pub const R_ALPHA_BRADDR: u32 = 7;

/// PC+4 relative 16 bit shifted
pub const R_ALPHA_HINT: u32 = 8;

/// PC relative 16 bit
pub const R_ALPHA_SREL16: u32 = 9;

/// PC relative 32 bit
pub const R_ALPHA_SREL32: u32 = 10;

/// PC relative 64 bit
pub const R_ALPHA_SREL64: u32 = 11;

/// GP relative 32 bit, high 16 bits
pub const R_ALPHA_GPRELHIGH: u32 = 17;

/// GP relative 32 bit, low 16 bits
pub const R_ALPHA_GPRELLOW: u32 = 18;

/// GP relative 16 bit
pub const R_ALPHA_GPREL16: u32 = 19;

/// Copy symbol at runtime
pub const R_ALPHA_COPY: u32 = 24;

/// Create GOT entry
pub const R_ALPHA_GLOB_DAT: u32 = 25;

/// Create PLT entry
pub const R_ALPHA_JMP_SLOT: u32 = 26;

/// Adjust by program base
pub const R_ALPHA_RELATIVE: u32 = 27;

pub const R_ALPHA_TLS_GD_HI: u32 = 28;

pub const R_ALPHA_TLSGD: u32 = 29;

pub const R_ALPHA_TLS_LDM: u32 = 30;

pub const R_ALPHA_DTPMOD64: u32 = 31;

pub const R_ALPHA_GOTDTPREL: u32 = 32;

pub const R_ALPHA_DTPREL64: u32 = 33;

pub const R_ALPHA_DTPRELHI: u32 = 34;

pub const R_ALPHA_DTPRELLO: u32 = 35;

pub const R_ALPHA_DTPREL16: u32 = 36;

pub const R_ALPHA_GOTTPREL: u32 = 37;

pub const R_ALPHA_TPREL64: u32 = 38;

pub const R_ALPHA_TPRELHI: u32 = 39;

pub const R_ALPHA_TPRELLO: u32 = 40;

pub const R_ALPHA_TPREL16: u32 = 41;

pub const LITUSE_ALPHA_ADDR: u32 = 0;

pub const LITUSE_ALPHA_BASE: u32 = 1;

pub const LITUSE_ALPHA_BYTOFF: u32 = 2;

pub const LITUSE_ALPHA_JSR: u32 = 3;

pub const LITUSE_ALPHA_TLS_GD: u32 = 4;

pub const LITUSE_ALPHA_TLS_LDM: u32 = 5;

pub const DT_ALPHA_PLTRO: u32 = DT_LOPROC + 0;

/// PowerPC embedded flag
pub const EF_PPC_EMB: u32 = 0x8000_0000;

/// PowerPC -mrelocatable flag
pub const EF_PPC_RELOCATABLE: u32 = 0x0001_0000;

/// PowerPC -mrelocatable-lib flag
pub const EF_PPC_RELOCATABLE_LIB: u32 = 0x0000_8000;

pub const R_PPC_NONE: u32 = 0;

/// 32bit absolute address
pub const R_PPC_ADDR32: u32 = 1;

/// 26bit address, 2 bits ignored.
pub const R_PPC_ADDR24: u32 = 2;

/// 16bit absolute address
pub const R_PPC_ADDR16: u32 = 3;

/// lower 16bit of absolute address
pub const R_PPC_ADDR16_LO: u32 = 4;

/// high 16bit of absolute address
pub const R_PPC_ADDR16_HI: u32 = 5;

/// adjusted high 16bit
pub const R_PPC_ADDR16_HA: u32 = 6;

/// 16bit address, 2 bits ignored
pub const R_PPC_ADDR14: u32 = 7;

pub const R_PPC_ADDR14_BRTAKEN: u32 = 8;

pub const R_PPC_ADDR14_BRNTAKEN: u32 = 9;

/// PC relative 26 bit
pub const R_PPC_REL24: u32 = 10;

/// PC relative 16 bit
pub const R_PPC_REL14: u32 = 11;

pub const R_PPC_REL14_BRTAKEN: u32 = 12;

pub const R_PPC_REL14_BRNTAKEN: u32 = 13;

pub const R_PPC_GOT16: u32 = 14;

pub const R_PPC_GOT16_LO: u32 = 15;

pub const R_PPC_GOT16_HI: u32 = 16;

pub const R_PPC_GOT16_HA: u32 = 17;

pub const R_PPC_PLTREL24: u32 = 18;

pub const R_PPC_COPY: u32 = 19;

pub const R_PPC_GLOB_DAT: u32 = 20;

pub const R_PPC_JMP_SLOT: u32 = 21;

pub const R_PPC_RELATIVE: u32 = 22;

pub const R_PPC_LOCAL24PC: u32 = 23;

pub const R_PPC_UADDR32: u32 = 24;

pub const R_PPC_UADDR16: u32 = 25;

pub const R_PPC_REL32: u32 = 26;

pub const R_PPC_PLT32: u32 = 27;

pub const R_PPC_PLTREL32: u32 = 28;

pub const R_PPC_PLT16_LO: u32 = 29;

pub const R_PPC_PLT16_HI: u32 = 30;

pub const R_PPC_PLT16_HA: u32 = 31;

pub const R_PPC_SDAREL16: u32 = 32;

pub const R_PPC_SECTOFF: u32 = 33;

pub const R_PPC_SECTOFF_LO: u32 = 34;

pub const R_PPC_SECTOFF_HI: u32 = 35;

pub const R_PPC_SECTOFF_HA: u32 = 36;

/// none    (sym+add)@tls
pub const R_PPC_TLS: u32 = 67;

/// word32  (sym+add)@dtpmod
pub const R_PPC_DTPMOD32: u32 = 68;

/// half16* (sym+add)@tprel
pub const R_PPC_TPREL16: u32 = 69;

/// half16  (sym+add)@tprel@l
pub const R_PPC_TPREL16_LO: u32 = 70;

/// half16  (sym+add)@tprel@h
pub const R_PPC_TPREL16_HI: u32 = 71;

/// half16  (sym+add)@tprel@ha
pub const R_PPC_TPREL16_HA: u32 = 72;

/// word32  (sym+add)@tprel
pub const R_PPC_TPREL32: u32 = 73;

/// half16*(sym+add)@dtprel
pub const R_PPC_DTPREL16: u32 = 74;

/// half16  (sym+add)@dtprel@l
pub const R_PPC_DTPREL16_LO: u32 = 75;

/// half16  (sym+add)@dtprel@h
pub const R_PPC_DTPREL16_HI: u32 = 76;

/// half16  (sym+add)@dtprel@ha
pub const R_PPC_DTPREL16_HA: u32 = 77;

/// word32  (sym+add)@dtprel
pub const R_PPC_DTPREL32: u32 = 78;

/// half16* (sym+add)@got@tlsgd
pub const R_PPC_GOT_TLSGD16: u32 = 79;

/// half16  (sym+add)@got@tlsgd@l
pub const R_PPC_GOT_TLSGD16_LO: u32 = 80;

/// half16  (sym+add)@got@tlsgd@h
pub const R_PPC_GOT_TLSGD16_HI: u32 = 81;

/// half16  (sym+add)@got@tlsgd@ha
pub const R_PPC_GOT_TLSGD16_HA: u32 = 82;

/// half16* (sym+add)@got@tlsld
pub const R_PPC_GOT_TLSLD16: u32 = 83;

/// half16  (sym+add)@got@tlsld@l
pub const R_PPC_GOT_TLSLD16_LO: u32 = 84;

/// half16  (sym+add)@got@tlsld@h
pub const R_PPC_GOT_TLSLD16_HI: u32 = 85;

/// half16  (sym+add)@got@tlsld@ha
pub const R_PPC_GOT_TLSLD16_HA: u32 = 86;
