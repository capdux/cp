// Source: crates.io/object (https://github.com/gimli-rs/object)
// PE/COFF format constants part 1 mirroring `object::pe`.

const FEATURE_OBJECT_PE: bool = true;

/// MZ
pub const IMAGE_DOS_SIGNATURE: u16 = 0x5A4D;

/// NE
pub const IMAGE_OS2_SIGNATURE: u16 = 0x454E;

/// LE
pub const IMAGE_OS2_SIGNATURE_LE: u16 = 0x454C;

/// LE
pub const IMAGE_VXD_SIGNATURE: u16 = 0x454C;

/// PE00
pub const IMAGE_NT_SIGNATURE: u32 = 0x0000_4550;

pub const IMAGE_SIZEOF_FILE_HEADER: usize = 20;

/// Relocation info stripped from file.
pub const IMAGE_FILE_RELOCS_STRIPPED: u16 = 0x0001;

/// File is executable  (i.e. no unresolved external references).
pub const IMAGE_FILE_EXECUTABLE_IMAGE: u16 = 0x0002;

/// Line numbers stripped from file.
pub const IMAGE_FILE_LINE_NUMS_STRIPPED: u16 = 0x0004;

/// Local symbols stripped from file.
pub const IMAGE_FILE_LOCAL_SYMS_STRIPPED: u16 = 0x0008;

/// Aggressively trim working set
pub const IMAGE_FILE_AGGRESIVE_WS_TRIM: u16 = 0x0010;

/// App can handle >2gb addresses
pub const IMAGE_FILE_LARGE_ADDRESS_AWARE: u16 = 0x0020;

/// Bytes of machine word are reversed.
pub const IMAGE_FILE_BYTES_REVERSED_LO: u16 = 0x0080;

/// 32 bit word machine.
pub const IMAGE_FILE_32BIT_MACHINE: u16 = 0x0100;

/// Debugging info stripped from file in .DBG file
pub const IMAGE_FILE_DEBUG_STRIPPED: u16 = 0x0200;

/// If Image is on removable media, copy and run from the swap file.
pub const IMAGE_FILE_REMOVABLE_RUN_FROM_SWAP: u16 = 0x0400;

/// If Image is on Net, copy and run from the swap file.
pub const IMAGE_FILE_NET_RUN_FROM_SWAP: u16 = 0x0800;

/// System File.
pub const IMAGE_FILE_SYSTEM: u16 = 0x1000;

/// File is a DLL.
pub const IMAGE_FILE_DLL: u16 = 0x2000;

/// File should only be run on a UP machine
pub const IMAGE_FILE_UP_SYSTEM_ONLY: u16 = 0x4000;

/// Bytes of machine word are reversed.
pub const IMAGE_FILE_BYTES_REVERSED_HI: u16 = 0x8000;

pub const IMAGE_FILE_MACHINE_UNKNOWN: u16 = 0;

/// Useful for indicating we want to interact with the host and not a WoW guest.
pub const IMAGE_FILE_MACHINE_TARGET_HOST: u16 = 0x0001;

/// Intel 386.
pub const IMAGE_FILE_MACHINE_I386: u16 = 0x014c;

/// MIPS little-endian, 0x160 big-endian
pub const IMAGE_FILE_MACHINE_R3000: u16 = 0x0162;

/// MIPS little-endian
pub const IMAGE_FILE_MACHINE_R4000: u16 = 0x0166;

/// MIPS little-endian
pub const IMAGE_FILE_MACHINE_R10000: u16 = 0x0168;

/// MIPS little-endian WCE v2
pub const IMAGE_FILE_MACHINE_WCEMIPSV2: u16 = 0x0169;

/// Alpha_AXP
pub const IMAGE_FILE_MACHINE_ALPHA: u16 = 0x0184;

/// SH3 little-endian
pub const IMAGE_FILE_MACHINE_SH3: u16 = 0x01a2;

pub const IMAGE_FILE_MACHINE_SH3DSP: u16 = 0x01a3;

/// SH3E little-endian
pub const IMAGE_FILE_MACHINE_SH3E: u16 = 0x01a4;

/// SH4 little-endian
pub const IMAGE_FILE_MACHINE_SH4: u16 = 0x01a6;

/// SH5
pub const IMAGE_FILE_MACHINE_SH5: u16 = 0x01a8;

/// ARM Little-Endian
pub const IMAGE_FILE_MACHINE_ARM: u16 = 0x01c0;

/// ARM Thumb/Thumb-2 Little-Endian
pub const IMAGE_FILE_MACHINE_THUMB: u16 = 0x01c2;

/// ARM Thumb-2 Little-Endian
pub const IMAGE_FILE_MACHINE_ARMNT: u16 = 0x01c4;

pub const IMAGE_FILE_MACHINE_AM33: u16 = 0x01d3;

/// IBM PowerPC Little-Endian
pub const IMAGE_FILE_MACHINE_POWERPC: u16 = 0x01F0;

pub const IMAGE_FILE_MACHINE_POWERPCFP: u16 = 0x01f1;

/// IBM PowerPC Big-Endian
pub const IMAGE_FILE_MACHINE_POWERPCBE: u16 = 0x01f2;

/// Intel 64
pub const IMAGE_FILE_MACHINE_IA64: u16 = 0x0200;

/// MIPS
pub const IMAGE_FILE_MACHINE_MIPS16: u16 = 0x0266;

/// ALPHA64
pub const IMAGE_FILE_MACHINE_ALPHA64: u16 = 0x0284;

/// MIPS
pub const IMAGE_FILE_MACHINE_MIPSFPU: u16 = 0x0366;

/// MIPS
pub const IMAGE_FILE_MACHINE_MIPSFPU16: u16 = 0x0466;

pub const IMAGE_FILE_MACHINE_AXP64: u16 = IMAGE_FILE_MACHINE_ALPHA64;

/// Infineon
pub const IMAGE_FILE_MACHINE_TRICORE: u16 = 0x0520;

pub const IMAGE_FILE_MACHINE_CEF: u16 = 0x0CEF;

/// EFI Byte Code
pub const IMAGE_FILE_MACHINE_EBC: u16 = 0x0EBC;

/// AMD64 (K8)
pub const IMAGE_FILE_MACHINE_AMD64: u16 = 0x8664;

/// M32R little-endian
pub const IMAGE_FILE_MACHINE_M32R: u16 = 0x9041;

/// ARM64 Little-Endian
pub const IMAGE_FILE_MACHINE_ARM64: u16 = 0xAA64;

/// ARM64EC ("Emulation Compatible")
pub const IMAGE_FILE_MACHINE_ARM64EC: u16 = 0xA641;

pub const IMAGE_FILE_MACHINE_CEE: u16 = 0xC0EE;

/// RISCV32
pub const IMAGE_FILE_MACHINE_RISCV32: u16 = 0x5032;

/// RISCV64
pub const IMAGE_FILE_MACHINE_RISCV64: u16 = 0x5064;

/// RISCV128
pub const IMAGE_FILE_MACHINE_RISCV128: u16 = 0x5128;

/// ARM64X (Mixed ARM64 and ARM64EC)
pub const IMAGE_FILE_MACHINE_ARM64X: u16 = 0xA64E;

/// CHPE x86 ("Compiled Hybrid Portable Executable")
pub const IMAGE_FILE_MACHINE_CHPE_X86: u16 = 0x3A64;

pub const IMAGE_NUMBEROF_DIRECTORY_ENTRIES: usize = 16;

pub const IMAGE_NT_OPTIONAL_HDR32_MAGIC: u16 = 0x10b;

pub const IMAGE_NT_OPTIONAL_HDR64_MAGIC: u16 = 0x20b;

pub const IMAGE_ROM_OPTIONAL_HDR_MAGIC: u16 = 0x107;

/// Unknown subsystem.
pub const IMAGE_SUBSYSTEM_UNKNOWN: u16 = 0;

/// Image doesn't require a subsystem.
pub const IMAGE_SUBSYSTEM_NATIVE: u16 = 1;

/// Image runs in the Windows GUI subsystem.
pub const IMAGE_SUBSYSTEM_WINDOWS_GUI: u16 = 2;

/// Image runs in the Windows character subsystem.
pub const IMAGE_SUBSYSTEM_WINDOWS_CUI: u16 = 3;

/// image runs in the OS/2 character subsystem.
pub const IMAGE_SUBSYSTEM_OS2_CUI: u16 = 5;

/// image runs in the Posix character subsystem.
pub const IMAGE_SUBSYSTEM_POSIX_CUI: u16 = 7;

/// image is a native Win9x driver.
pub const IMAGE_SUBSYSTEM_NATIVE_WINDOWS: u16 = 8;

/// Image runs in the Windows CE subsystem.
pub const IMAGE_SUBSYSTEM_WINDOWS_CE_GUI: u16 = 9;

pub const IMAGE_SUBSYSTEM_EFI_APPLICATION: u16 = 10;

pub const IMAGE_SUBSYSTEM_EFI_BOOT_SERVICE_DRIVER: u16 = 11;

pub const IMAGE_SUBSYSTEM_EFI_RUNTIME_DRIVER: u16 = 12;

pub const IMAGE_SUBSYSTEM_EFI_ROM: u16 = 13;

pub const IMAGE_SUBSYSTEM_XBOX: u16 = 14;

pub const IMAGE_SUBSYSTEM_WINDOWS_BOOT_APPLICATION: u16 = 16;

pub const IMAGE_SUBSYSTEM_XBOX_CODE_CATALOG: u16 = 17;

/// Image can handle a high entropy 64-bit virtual address space.
pub const IMAGE_DLLCHARACTERISTICS_HIGH_ENTROPY_VA: u16 = 0x0020;

/// DLL can move.
pub const IMAGE_DLLCHARACTERISTICS_DYNAMIC_BASE: u16 = 0x0040;

/// Code Integrity Image
pub const IMAGE_DLLCHARACTERISTICS_FORCE_INTEGRITY: u16 = 0x0080;

/// Image is NX compatible
pub const IMAGE_DLLCHARACTERISTICS_NX_COMPAT: u16 = 0x0100;

/// Image understands isolation and doesn't want it
pub const IMAGE_DLLCHARACTERISTICS_NO_ISOLATION: u16 = 0x0200;

/// Image does not use SEH.  No SE handler may reside in this image
pub const IMAGE_DLLCHARACTERISTICS_NO_SEH: u16 = 0x0400;

/// Do not bind this image.
pub const IMAGE_DLLCHARACTERISTICS_NO_BIND: u16 = 0x0800;

/// Image should execute in an AppContainer
pub const IMAGE_DLLCHARACTERISTICS_APPCONTAINER: u16 = 0x1000;

/// Driver uses WDM model
pub const IMAGE_DLLCHARACTERISTICS_WDM_DRIVER: u16 = 0x2000;

/// Image supports Control Flow Guard.
pub const IMAGE_DLLCHARACTERISTICS_GUARD_CF: u16 = 0x4000;

pub const IMAGE_DLLCHARACTERISTICS_TERMINAL_SERVER_AWARE: u16 = 0x8000;

/// Export Directory
pub const IMAGE_DIRECTORY_ENTRY_EXPORT: usize = 0;

/// Import Directory
pub const IMAGE_DIRECTORY_ENTRY_IMPORT: usize = 1;

/// Resource Directory
pub const IMAGE_DIRECTORY_ENTRY_RESOURCE: usize = 2;

/// Exception Directory
pub const IMAGE_DIRECTORY_ENTRY_EXCEPTION: usize = 3;

/// Security Directory
pub const IMAGE_DIRECTORY_ENTRY_SECURITY: usize = 4;

/// Base Relocation Table
pub const IMAGE_DIRECTORY_ENTRY_BASERELOC: usize = 5;

/// Debug Directory
pub const IMAGE_DIRECTORY_ENTRY_DEBUG: usize = 6;

/// Architecture Specific Data
pub const IMAGE_DIRECTORY_ENTRY_ARCHITECTURE: usize = 7;

/// RVA of GP
pub const IMAGE_DIRECTORY_ENTRY_GLOBALPTR: usize = 8;

/// TLS Directory
pub const IMAGE_DIRECTORY_ENTRY_TLS: usize = 9;

/// Load Configuration Directory
pub const IMAGE_DIRECTORY_ENTRY_LOAD_CONFIG: usize = 10;

/// Bound Import Directory in headers
pub const IMAGE_DIRECTORY_ENTRY_BOUND_IMPORT: usize = 11;

/// Import Address Table
pub const IMAGE_DIRECTORY_ENTRY_IAT: usize = 12;

/// Delay Load Import Descriptors
pub const IMAGE_DIRECTORY_ENTRY_DELAY_IMPORT: usize = 13;

/// COM Runtime descriptor
pub const IMAGE_DIRECTORY_ENTRY_COM_DESCRIPTOR: usize = 14;

/// The required value of `AnonObjectHeaderBigobj::class_id`.
pub const ANON_OBJECT_HEADER_BIGOBJ_CLASS_ID: [16]u8 = [ 0xC7, 0xA1, 0xBA, 0xD1, 0xEE, 0xBA, 0xA9, 0x4B, 0xAF, 0x20, 0xFA, 0xF6, 0x6A, 0xA4, 0xDC, 0xB8, ];

pub const IMAGE_SIZEOF_SHORT_NAME: usize = 8;

pub const IMAGE_SIZEOF_SECTION_HEADER: usize = 40;

/// Reserved.
pub const IMAGE_SCN_TYPE_NO_PAD: u32 = 0x0000_0008;

/// Section contains code.
pub const IMAGE_SCN_CNT_CODE: u32 = 0x0000_0020;

/// Section contains initialized data.
pub const IMAGE_SCN_CNT_INITIALIZED_DATA: u32 = 0x0000_0040;

/// Section contains uninitialized data.
pub const IMAGE_SCN_CNT_UNINITIALIZED_DATA: u32 = 0x0000_0080;

/// Reserved.
pub const IMAGE_SCN_LNK_OTHER: u32 = 0x0000_0100;

/// Section contains comments or some other type of information.
pub const IMAGE_SCN_LNK_INFO: u32 = 0x0000_0200;

/// Section contents will not become part of image.
pub const IMAGE_SCN_LNK_REMOVE: u32 = 0x0000_0800;

/// Section contents comdat.
pub const IMAGE_SCN_LNK_COMDAT: u32 = 0x0000_1000;

/// Reset speculative exceptions handling bits in the TLB entries for this section.
pub const IMAGE_SCN_NO_DEFER_SPEC_EXC: u32 = 0x0000_4000;

/// Section content can be accessed relative to GP
pub const IMAGE_SCN_GPREL: u32 = 0x0000_8000;

pub const IMAGE_SCN_MEM_FARDATA: u32 = 0x0000_8000;

pub const IMAGE_SCN_MEM_PURGEABLE: u32 = 0x0002_0000;

pub const IMAGE_SCN_MEM_16BIT: u32 = 0x0002_0000;

pub const IMAGE_SCN_MEM_LOCKED: u32 = 0x0004_0000;

pub const IMAGE_SCN_MEM_PRELOAD: u32 = 0x0008_0000;

pub const IMAGE_SCN_ALIGN_1BYTES: u32 = 0x0010_0000;

pub const IMAGE_SCN_ALIGN_2BYTES: u32 = 0x0020_0000;

pub const IMAGE_SCN_ALIGN_4BYTES: u32 = 0x0030_0000;

pub const IMAGE_SCN_ALIGN_8BYTES: u32 = 0x0040_0000;

/// Default alignment if no others are specified.
pub const IMAGE_SCN_ALIGN_16BYTES: u32 = 0x0050_0000;

pub const IMAGE_SCN_ALIGN_32BYTES: u32 = 0x0060_0000;

pub const IMAGE_SCN_ALIGN_64BYTES: u32 = 0x0070_0000;

pub const IMAGE_SCN_ALIGN_128BYTES: u32 = 0x0080_0000;

pub const IMAGE_SCN_ALIGN_256BYTES: u32 = 0x0090_0000;

pub const IMAGE_SCN_ALIGN_512BYTES: u32 = 0x00A0_0000;

pub const IMAGE_SCN_ALIGN_1024BYTES: u32 = 0x00B0_0000;

pub const IMAGE_SCN_ALIGN_2048BYTES: u32 = 0x00C0_0000;

pub const IMAGE_SCN_ALIGN_4096BYTES: u32 = 0x00D0_0000;

pub const IMAGE_SCN_ALIGN_8192BYTES: u32 = 0x00E0_0000;

pub const IMAGE_SCN_ALIGN_MASK: u32 = 0x00F0_0000;

/// Section contains extended relocations.
pub const IMAGE_SCN_LNK_NRELOC_OVFL: u32 = 0x0100_0000;

/// Section can be discarded.
pub const IMAGE_SCN_MEM_DISCARDABLE: u32 = 0x0200_0000;

/// Section is not cacheable.
pub const IMAGE_SCN_MEM_NOT_CACHED: u32 = 0x0400_0000;

/// Section is not pageable.
pub const IMAGE_SCN_MEM_NOT_PAGED: u32 = 0x0800_0000;

/// Section is shareable.
pub const IMAGE_SCN_MEM_SHARED: u32 = 0x1000_0000;

/// Section is executable.
pub const IMAGE_SCN_MEM_EXECUTE: u32 = 0x2000_0000;

/// Section is readable.
pub const IMAGE_SCN_MEM_READ: u32 = 0x4000_0000;

/// Section is writeable.
pub const IMAGE_SCN_MEM_WRITE: u32 = 0x8000_0000;

/// Tls index is scaled
pub const IMAGE_SCN_SCALE_INDEX: u32 = 0x0000_0001;

pub const IMAGE_SIZEOF_SYMBOL: usize = 18;

pub const IMAGE_SIZEOF_SYMBOL_EX: usize = 20;

/// Symbol is undefined or is common.
pub const IMAGE_SYM_UNDEFINED: i32 = 0;

/// Symbol is an absolute value.
pub const IMAGE_SYM_ABSOLUTE: i32 = -1;

/// Symbol is a special debug item.
pub const IMAGE_SYM_DEBUG: i32 = -2;

/// Values 0xFF00-0xFFFF are special
pub const IMAGE_SYM_SECTION_MAX: u16 = 0xFEFF;

pub const IMAGE_SYM_SECTION_MAX_EX: u32 = 0x7fff_ffff;

/// no type.
pub const IMAGE_SYM_TYPE_NULL: u16 = 0x0000;

pub const IMAGE_SYM_TYPE_VOID: u16 = 0x0001;

/// type character.
pub const IMAGE_SYM_TYPE_CHAR: u16 = 0x0002;

/// type short integer.
pub const IMAGE_SYM_TYPE_SHORT: u16 = 0x0003;

pub const IMAGE_SYM_TYPE_INT: u16 = 0x0004;

pub const IMAGE_SYM_TYPE_LONG: u16 = 0x0005;

pub const IMAGE_SYM_TYPE_FLOAT: u16 = 0x0006;

pub const IMAGE_SYM_TYPE_DOUBLE: u16 = 0x0007;

pub const IMAGE_SYM_TYPE_STRUCT: u16 = 0x0008;

pub const IMAGE_SYM_TYPE_UNION: u16 = 0x0009;

/// enumeration.
pub const IMAGE_SYM_TYPE_ENUM: u16 = 0x000A;

/// member of enumeration.
pub const IMAGE_SYM_TYPE_MOE: u16 = 0x000B;

pub const IMAGE_SYM_TYPE_BYTE: u16 = 0x000C;

pub const IMAGE_SYM_TYPE_WORD: u16 = 0x000D;

pub const IMAGE_SYM_TYPE_UINT: u16 = 0x000E;

pub const IMAGE_SYM_TYPE_DWORD: u16 = 0x000F;

pub const IMAGE_SYM_TYPE_PCODE: u16 = 0x8000;

/// no derived type.
pub const IMAGE_SYM_DTYPE_NULL: u16 = 0;

/// pointer.
pub const IMAGE_SYM_DTYPE_POINTER: u16 = 1;

/// function.
pub const IMAGE_SYM_DTYPE_FUNCTION: u16 = 2;

/// array.
pub const IMAGE_SYM_DTYPE_ARRAY: u16 = 3;

pub const IMAGE_SYM_CLASS_END_OF_FUNCTION: u8 = 0xff;

pub const IMAGE_SYM_CLASS_NULL: u8 = 0x00;

pub const IMAGE_SYM_CLASS_AUTOMATIC: u8 = 0x01;

pub const IMAGE_SYM_CLASS_EXTERNAL: u8 = 0x02;

pub const IMAGE_SYM_CLASS_STATIC: u8 = 0x03;

pub const IMAGE_SYM_CLASS_REGISTER: u8 = 0x04;

pub const IMAGE_SYM_CLASS_EXTERNAL_DEF: u8 = 0x05;

pub const IMAGE_SYM_CLASS_LABEL: u8 = 0x06;

pub const IMAGE_SYM_CLASS_UNDEFINED_LABEL: u8 = 0x07;

pub const IMAGE_SYM_CLASS_MEMBER_OF_STRUCT: u8 = 0x08;

pub const IMAGE_SYM_CLASS_ARGUMENT: u8 = 0x09;

pub const IMAGE_SYM_CLASS_STRUCT_TAG: u8 = 0x0A;

pub const IMAGE_SYM_CLASS_MEMBER_OF_UNION: u8 = 0x0B;

pub const IMAGE_SYM_CLASS_UNION_TAG: u8 = 0x0C;

pub const IMAGE_SYM_CLASS_TYPE_DEFINITION: u8 = 0x0D;

pub const IMAGE_SYM_CLASS_UNDEFINED_STATIC: u8 = 0x0E;

pub const IMAGE_SYM_CLASS_ENUM_TAG: u8 = 0x0F;

pub const IMAGE_SYM_CLASS_MEMBER_OF_ENUM: u8 = 0x10;

pub const IMAGE_SYM_CLASS_REGISTER_PARAM: u8 = 0x11;

pub const IMAGE_SYM_CLASS_BIT_FIELD: u8 = 0x12;

pub const IMAGE_SYM_CLASS_FAR_EXTERNAL: u8 = 0x44;

pub const IMAGE_SYM_CLASS_BLOCK: u8 = 0x64;

pub const IMAGE_SYM_CLASS_FUNCTION: u8 = 0x65;

pub const IMAGE_SYM_CLASS_END_OF_STRUCT: u8 = 0x66;

pub const IMAGE_SYM_CLASS_FILE: u8 = 0x67;

pub const IMAGE_SYM_CLASS_SECTION: u8 = 0x68;

pub const IMAGE_SYM_CLASS_WEAK_EXTERNAL: u8 = 0x69;

pub const IMAGE_SYM_CLASS_CLR_TOKEN: u8 = 0x6B;

pub const N_BTMASK: u16 = 0x000F;

pub const N_TMASK: u16 = 0x0030;

pub const N_TMASK1: u16 = 0x00C0;

pub const N_TMASK2: u16 = 0x00F0;

pub const N_BTSHFT: usize = 4;

pub const N_TSHIFT: usize = 2;

pub const IMAGE_SYM_DTYPE_SHIFT: usize = N_BTSHFT;

pub const IMAGE_AUX_SYMBOL_TYPE_TOKEN_DEF: u16 = 1;

pub const IMAGE_COMDAT_SELECT_NODUPLICATES: u8 = 1;

pub const IMAGE_COMDAT_SELECT_ANY: u8 = 2;

pub const IMAGE_COMDAT_SELECT_SAME_SIZE: u8 = 3;

pub const IMAGE_COMDAT_SELECT_EXACT_MATCH: u8 = 4;

pub const IMAGE_COMDAT_SELECT_ASSOCIATIVE: u8 = 5;

pub const IMAGE_COMDAT_SELECT_LARGEST: u8 = 6;

pub const IMAGE_COMDAT_SELECT_NEWEST: u8 = 7;

pub const IMAGE_WEAK_EXTERN_SEARCH_NOLIBRARY: u32 = 1;

pub const IMAGE_WEAK_EXTERN_SEARCH_LIBRARY: u32 = 2;

pub const IMAGE_WEAK_EXTERN_SEARCH_ALIAS: u32 = 3;

pub const IMAGE_WEAK_EXTERN_ANTI_DEPENDENCY: u32 = 4;

/// Reference is absolute, no relocation is necessary
pub const IMAGE_REL_I386_ABSOLUTE: u16 = 0x0000;

/// Direct 16-bit reference to the symbols virtual address
pub const IMAGE_REL_I386_DIR16: u16 = 0x0001;

/// PC-relative 16-bit reference to the symbols virtual address
pub const IMAGE_REL_I386_REL16: u16 = 0x0002;

/// Direct 32-bit reference to the symbols virtual address
pub const IMAGE_REL_I386_DIR32: u16 = 0x0006;

/// Direct 32-bit reference to the symbols virtual address, base not included
pub const IMAGE_REL_I386_DIR32NB: u16 = 0x0007;

/// Direct 16-bit reference to the segment-selector bits of a 32-bit virtual address
pub const IMAGE_REL_I386_SEG12: u16 = 0x0009;

pub const IMAGE_REL_I386_SECTION: u16 = 0x000A;

pub const IMAGE_REL_I386_SECREL: u16 = 0x000B;

/// clr token
pub const IMAGE_REL_I386_TOKEN: u16 = 0x000C;

/// 7 bit offset from base of section containing target
pub const IMAGE_REL_I386_SECREL7: u16 = 0x000D;

/// PC-relative 32-bit reference to the symbols virtual address
pub const IMAGE_REL_I386_REL32: u16 = 0x0014;

/// Reference is absolute, no relocation is necessary
pub const IMAGE_REL_MIPS_ABSOLUTE: u16 = 0x0000;

pub const IMAGE_REL_MIPS_REFHALF: u16 = 0x0001;

pub const IMAGE_REL_MIPS_REFWORD: u16 = 0x0002;

pub const IMAGE_REL_MIPS_JMPADDR: u16 = 0x0003;

pub const IMAGE_REL_MIPS_REFHI: u16 = 0x0004;

pub const IMAGE_REL_MIPS_REFLO: u16 = 0x0005;

pub const IMAGE_REL_MIPS_GPREL: u16 = 0x0006;

pub const IMAGE_REL_MIPS_LITERAL: u16 = 0x0007;

pub const IMAGE_REL_MIPS_SECTION: u16 = 0x000A;

pub const IMAGE_REL_MIPS_SECREL: u16 = 0x000B;

/// Low 16-bit section relative reference (used for >32k TLS)
pub const IMAGE_REL_MIPS_SECRELLO: u16 = 0x000C;

/// High 16-bit section relative reference (used for >32k TLS)
pub const IMAGE_REL_MIPS_SECRELHI: u16 = 0x000D;

/// clr token
pub const IMAGE_REL_MIPS_TOKEN: u16 = 0x000E;

pub const IMAGE_REL_MIPS_JMPADDR16: u16 = 0x0010;

pub const IMAGE_REL_MIPS_REFWORDNB: u16 = 0x0022;

pub const IMAGE_REL_MIPS_PAIR: u16 = 0x0025;

pub const IMAGE_REL_ALPHA_ABSOLUTE: u16 = 0x0000;

pub const IMAGE_REL_ALPHA_REFLONG: u16 = 0x0001;

pub const IMAGE_REL_ALPHA_REFQUAD: u16 = 0x0002;

pub const IMAGE_REL_ALPHA_GPREL32: u16 = 0x0003;

pub const IMAGE_REL_ALPHA_LITERAL: u16 = 0x0004;

pub const IMAGE_REL_ALPHA_LITUSE: u16 = 0x0005;

pub const IMAGE_REL_ALPHA_GPDISP: u16 = 0x0006;

pub const IMAGE_REL_ALPHA_BRADDR: u16 = 0x0007;

pub const IMAGE_REL_ALPHA_HINT: u16 = 0x0008;

pub const IMAGE_REL_ALPHA_INLINE_REFLONG: u16 = 0x0009;

pub const IMAGE_REL_ALPHA_REFHI: u16 = 0x000A;

pub const IMAGE_REL_ALPHA_REFLO: u16 = 0x000B;

pub const IMAGE_REL_ALPHA_PAIR: u16 = 0x000C;

pub const IMAGE_REL_ALPHA_MATCH: u16 = 0x000D;

pub const IMAGE_REL_ALPHA_SECTION: u16 = 0x000E;

pub const IMAGE_REL_ALPHA_SECREL: u16 = 0x000F;

pub const IMAGE_REL_ALPHA_REFLONGNB: u16 = 0x0010;

/// Low 16-bit section relative reference
pub const IMAGE_REL_ALPHA_SECRELLO: u16 = 0x0011;

/// High 16-bit section relative reference
pub const IMAGE_REL_ALPHA_SECRELHI: u16 = 0x0012;

/// High 16 bits of 48 bit reference
pub const IMAGE_REL_ALPHA_REFQ3: u16 = 0x0013;

/// Middle 16 bits of 48 bit reference
pub const IMAGE_REL_ALPHA_REFQ2: u16 = 0x0014;

/// Low 16 bits of 48 bit reference
pub const IMAGE_REL_ALPHA_REFQ1: u16 = 0x0015;

/// Low 16-bit GP relative reference
pub const IMAGE_REL_ALPHA_GPRELLO: u16 = 0x0016;

/// High 16-bit GP relative reference
pub const IMAGE_REL_ALPHA_GPRELHI: u16 = 0x0017;

/// NOP
pub const IMAGE_REL_PPC_ABSOLUTE: u16 = 0x0000;

/// 64-bit address
pub const IMAGE_REL_PPC_ADDR64: u16 = 0x0001;

/// 32-bit address
pub const IMAGE_REL_PPC_ADDR32: u16 = 0x0002;

/// 26-bit address, shifted left 2 (branch absolute)
pub const IMAGE_REL_PPC_ADDR24: u16 = 0x0003;

/// 16-bit address
pub const IMAGE_REL_PPC_ADDR16: u16 = 0x0004;

/// 16-bit address, shifted left 2 (load doubleword)
pub const IMAGE_REL_PPC_ADDR14: u16 = 0x0005;

/// 26-bit PC-relative offset, shifted left 2 (branch relative)
pub const IMAGE_REL_PPC_REL24: u16 = 0x0006;

/// 16-bit PC-relative offset, shifted left 2 (br cond relative)
pub const IMAGE_REL_PPC_REL14: u16 = 0x0007;

/// 16-bit offset from TOC base
pub const IMAGE_REL_PPC_TOCREL16: u16 = 0x0008;

/// 16-bit offset from TOC base, shifted left 2 (load doubleword)
pub const IMAGE_REL_PPC_TOCREL14: u16 = 0x0009;

/// 32-bit addr w/o image base
pub const IMAGE_REL_PPC_ADDR32NB: u16 = 0x000A;

/// va of containing section (as in an image sectionhdr)
pub const IMAGE_REL_PPC_SECREL: u16 = 0x000B;

/// sectionheader number
pub const IMAGE_REL_PPC_SECTION: u16 = 0x000C;

/// substitute TOC restore instruction iff symbol is glue code
pub const IMAGE_REL_PPC_IFGLUE: u16 = 0x000D;

/// symbol is glue code; virtual address is TOC restore instruction
pub const IMAGE_REL_PPC_IMGLUE: u16 = 0x000E;

/// va of containing section (limited to 16 bits)
pub const IMAGE_REL_PPC_SECREL16: u16 = 0x000F;

pub const IMAGE_REL_PPC_REFHI: u16 = 0x0010;

pub const IMAGE_REL_PPC_REFLO: u16 = 0x0011;

pub const IMAGE_REL_PPC_PAIR: u16 = 0x0012;

/// Low 16-bit section relative reference (used for >32k TLS)
pub const IMAGE_REL_PPC_SECRELLO: u16 = 0x0013;

/// High 16-bit section relative reference (used for >32k TLS)
pub const IMAGE_REL_PPC_SECRELHI: u16 = 0x0014;

pub const IMAGE_REL_PPC_GPREL: u16 = 0x0015;

/// clr token
pub const IMAGE_REL_PPC_TOKEN: u16 = 0x0016;

/// mask to isolate above values in IMAGE_RELOCATION.Type
pub const IMAGE_REL_PPC_TYPEMASK: u16 = 0x00FF;

/// subtract reloc value rather than adding it
pub const IMAGE_REL_PPC_NEG: u16 = 0x0100;

/// fix branch prediction bit to predict branch taken
pub const IMAGE_REL_PPC_BRTAKEN: u16 = 0x0200;

/// fix branch prediction bit to predict branch not taken
pub const IMAGE_REL_PPC_BRNTAKEN: u16 = 0x0400;

/// toc slot defined in file (or, data in toc)
pub const IMAGE_REL_PPC_TOCDEFN: u16 = 0x0800;

/// No relocation
pub const IMAGE_REL_SH3_ABSOLUTE: u16 = 0x0000;

/// 16 bit direct
pub const IMAGE_REL_SH3_DIRECT16: u16 = 0x0001;

/// 32 bit direct
pub const IMAGE_REL_SH3_DIRECT32: u16 = 0x0002;

/// 8 bit direct, -128..255
pub const IMAGE_REL_SH3_DIRECT8: u16 = 0x0003;

/// 8 bit direct .W (0 ext.)
pub const IMAGE_REL_SH3_DIRECT8_WORD: u16 = 0x0004;

/// 8 bit direct .L (0 ext.)
pub const IMAGE_REL_SH3_DIRECT8_LONG: u16 = 0x0005;

/// 4 bit direct (0 ext.)
pub const IMAGE_REL_SH3_DIRECT4: u16 = 0x0006;

/// 4 bit direct .W (0 ext.)
pub const IMAGE_REL_SH3_DIRECT4_WORD: u16 = 0x0007;

/// 4 bit direct .L (0 ext.)
pub const IMAGE_REL_SH3_DIRECT4_LONG: u16 = 0x0008;

/// 8 bit PC relative .W
pub const IMAGE_REL_SH3_PCREL8_WORD: u16 = 0x0009;

/// 8 bit PC relative .L
pub const IMAGE_REL_SH3_PCREL8_LONG: u16 = 0x000A;

/// 12 LSB PC relative .W
pub const IMAGE_REL_SH3_PCREL12_WORD: u16 = 0x000B;

/// Start of EXE section
pub const IMAGE_REL_SH3_STARTOF_SECTION: u16 = 0x000C;

/// Size of EXE section
pub const IMAGE_REL_SH3_SIZEOF_SECTION: u16 = 0x000D;

/// Section table index
pub const IMAGE_REL_SH3_SECTION: u16 = 0x000E;

/// Offset within section
pub const IMAGE_REL_SH3_SECREL: u16 = 0x000F;

/// 32 bit direct not based
pub const IMAGE_REL_SH3_DIRECT32_NB: u16 = 0x0010;

/// GP-relative addressing
pub const IMAGE_REL_SH3_GPREL4_LONG: u16 = 0x0011;

/// clr token
pub const IMAGE_REL_SH3_TOKEN: u16 = 0x0012;

/// Offset from current instruction in longwords
/// if not NOMODE, insert the inverse of the low bit at bit 32 to select PTA/PTB
pub const IMAGE_REL_SHM_PCRELPT: u16 = 0x0013;

/// Low bits of 32-bit address
pub const IMAGE_REL_SHM_REFLO: u16 = 0x0014;

/// High bits of 32-bit address
pub const IMAGE_REL_SHM_REFHALF: u16 = 0x0015;

/// Low bits of relative reference
pub const IMAGE_REL_SHM_RELLO: u16 = 0x0016;

/// High bits of relative reference
pub const IMAGE_REL_SHM_RELHALF: u16 = 0x0017;

/// offset operand for relocation
pub const IMAGE_REL_SHM_PAIR: u16 = 0x0018;

/// relocation ignores section mode
pub const IMAGE_REL_SH_NOMODE: u16 = 0x8000;

/// No relocation required
pub const IMAGE_REL_ARM_ABSOLUTE: u16 = 0x0000;

/// 32 bit address
pub const IMAGE_REL_ARM_ADDR32: u16 = 0x0001;

/// 32 bit address w/o image base
pub const IMAGE_REL_ARM_ADDR32NB: u16 = 0x0002;

/// 24 bit offset << 2 & sign ext.
pub const IMAGE_REL_ARM_BRANCH24: u16 = 0x0003;

/// Thumb: 2 11 bit offsets
pub const IMAGE_REL_ARM_BRANCH11: u16 = 0x0004;

/// clr token
pub const IMAGE_REL_ARM_TOKEN: u16 = 0x0005;

/// GP-relative addressing (ARM)
pub const IMAGE_REL_ARM_GPREL12: u16 = 0x0006;

/// GP-relative addressing (Thumb)
pub const IMAGE_REL_ARM_GPREL7: u16 = 0x0007;

pub const IMAGE_REL_ARM_BLX24: u16 = 0x0008;

pub const IMAGE_REL_ARM_BLX11: u16 = 0x0009;

/// 32-bit relative address from byte following reloc
pub const IMAGE_REL_ARM_REL32: u16 = 0x000A;

/// Section table index
pub const IMAGE_REL_ARM_SECTION: u16 = 0x000E;

/// Offset within section
pub const IMAGE_REL_ARM_SECREL: u16 = 0x000F;

/// ARM: MOVW/MOVT
pub const IMAGE_REL_ARM_MOV32A: u16 = 0x0010;

/// ARM: MOVW/MOVT (deprecated)
pub const IMAGE_REL_ARM_MOV32: u16 = 0x0010;

/// Thumb: MOVW/MOVT
pub const IMAGE_REL_ARM_MOV32T: u16 = 0x0011;

/// Thumb: MOVW/MOVT (deprecated)
pub const IMAGE_REL_THUMB_MOV32: u16 = 0x0011;

/// Thumb: 32-bit conditional B
pub const IMAGE_REL_ARM_BRANCH20T: u16 = 0x0012;

/// Thumb: 32-bit conditional B (deprecated)
pub const IMAGE_REL_THUMB_BRANCH20: u16 = 0x0012;

/// Thumb: 32-bit B or BL
pub const IMAGE_REL_ARM_BRANCH24T: u16 = 0x0014;

/// Thumb: 32-bit B or BL (deprecated)
pub const IMAGE_REL_THUMB_BRANCH24: u16 = 0x0014;

/// Thumb: BLX immediate
pub const IMAGE_REL_ARM_BLX23T: u16 = 0x0015;

/// Thumb: BLX immediate (deprecated)
pub const IMAGE_REL_THUMB_BLX23: u16 = 0x0015;

pub const IMAGE_REL_AM_ABSOLUTE: u16 = 0x0000;

pub const IMAGE_REL_AM_ADDR32: u16 = 0x0001;

pub const IMAGE_REL_AM_ADDR32NB: u16 = 0x0002;

pub const IMAGE_REL_AM_CALL32: u16 = 0x0003;

pub const IMAGE_REL_AM_FUNCINFO: u16 = 0x0004;

pub const IMAGE_REL_AM_REL32_1: u16 = 0x0005;

pub const IMAGE_REL_AM_REL32_2: u16 = 0x0006;

pub const IMAGE_REL_AM_SECREL: u16 = 0x0007;

pub const IMAGE_REL_AM_SECTION: u16 = 0x0008;

pub const IMAGE_REL_AM_TOKEN: u16 = 0x0009;

/// No relocation required
pub const IMAGE_REL_ARM64_ABSOLUTE: u16 = 0x0000;

/// 32 bit address. Review! do we need it?
pub const IMAGE_REL_ARM64_ADDR32: u16 = 0x0001;

/// 32 bit address w/o image base (RVA: for Data/PData/XData)
pub const IMAGE_REL_ARM64_ADDR32NB: u16 = 0x0002;

/// 26 bit offset << 2 & sign ext. for B & BL
pub const IMAGE_REL_ARM64_BRANCH26: u16 = 0x0003;

/// ADRP
pub const IMAGE_REL_ARM64_PAGEBASE_REL21: u16 = 0x0004;

/// ADR
pub const IMAGE_REL_ARM64_REL21: u16 = 0x0005;

/// ADD/ADDS (immediate) with zero shift, for page offset
pub const IMAGE_REL_ARM64_PAGEOFFSET_12A: u16 = 0x0006;

/// LDR (indexed, unsigned immediate), for page offset
pub const IMAGE_REL_ARM64_PAGEOFFSET_12L: u16 = 0x0007;

/// Offset within section
pub const IMAGE_REL_ARM64_SECREL: u16 = 0x0008;

/// ADD/ADDS (immediate) with zero shift, for bit 0:11 of section offset
pub const IMAGE_REL_ARM64_SECREL_LOW12A: u16 = 0x0009;

/// ADD/ADDS (immediate) with zero shift, for bit 12:23 of section offset
pub const IMAGE_REL_ARM64_SECREL_HIGH12A: u16 = 0x000A;

/// LDR (indexed, unsigned immediate), for bit 0:11 of section offset
pub const IMAGE_REL_ARM64_SECREL_LOW12L: u16 = 0x000B;

pub const IMAGE_REL_ARM64_TOKEN: u16 = 0x000C;

/// Section table index
pub const IMAGE_REL_ARM64_SECTION: u16 = 0x000D;

/// 64 bit address
pub const IMAGE_REL_ARM64_ADDR64: u16 = 0x000E;

/// 19 bit offset << 2 & sign ext. for conditional B
pub const IMAGE_REL_ARM64_BRANCH19: u16 = 0x000F;

/// TBZ/TBNZ
pub const IMAGE_REL_ARM64_BRANCH14: u16 = 0x0010;

/// 32-bit relative address from byte following reloc
pub const IMAGE_REL_ARM64_REL32: u16 = 0x0011;

/// Reference is absolute, no relocation is necessary
pub const IMAGE_REL_AMD64_ABSOLUTE: u16 = 0x0000;

/// 64-bit address (VA).
pub const IMAGE_REL_AMD64_ADDR64: u16 = 0x0001;

/// 32-bit address (VA).
pub const IMAGE_REL_AMD64_ADDR32: u16 = 0x0002;

/// 32-bit address w/o image base (RVA).
pub const IMAGE_REL_AMD64_ADDR32NB: u16 = 0x0003;

/// 32-bit relative address from byte following reloc
pub const IMAGE_REL_AMD64_REL32: u16 = 0x0004;

/// 32-bit relative address from byte distance 1 from reloc
pub const IMAGE_REL_AMD64_REL32_1: u16 = 0x0005;

/// 32-bit relative address from byte distance 2 from reloc
pub const IMAGE_REL_AMD64_REL32_2: u16 = 0x0006;

/// 32-bit relative address from byte distance 3 from reloc
pub const IMAGE_REL_AMD64_REL32_3: u16 = 0x0007;

/// 32-bit relative address from byte distance 4 from reloc
pub const IMAGE_REL_AMD64_REL32_4: u16 = 0x0008;

/// 32-bit relative address from byte distance 5 from reloc
pub const IMAGE_REL_AMD64_REL32_5: u16 = 0x0009;

/// Section index
pub const IMAGE_REL_AMD64_SECTION: u16 = 0x000A;

/// 32 bit offset from base of section containing target
pub const IMAGE_REL_AMD64_SECREL: u16 = 0x000B;

/// 7 bit unsigned offset from base of section containing target
pub const IMAGE_REL_AMD64_SECREL7: u16 = 0x000C;

/// 32 bit metadata token
pub const IMAGE_REL_AMD64_TOKEN: u16 = 0x000D;

/// 32 bit signed span-dependent value emitted into object
pub const IMAGE_REL_AMD64_SREL32: u16 = 0x000E;

pub const IMAGE_REL_AMD64_PAIR: u16 = 0x000F;

/// 32 bit signed span-dependent value applied at link time
pub const IMAGE_REL_AMD64_SSPAN32: u16 = 0x0010;

pub const IMAGE_REL_AMD64_EHANDLER: u16 = 0x0011;

/// Indirect branch to an import
pub const IMAGE_REL_AMD64_IMPORT_BR: u16 = 0x0012;

/// Indirect call to an import
pub const IMAGE_REL_AMD64_IMPORT_CALL: u16 = 0x0013;

/// Indirect branch to a CFG check
pub const IMAGE_REL_AMD64_CFG_BR: u16 = 0x0014;

/// Indirect branch to a CFG check, with REX.W prefix
pub const IMAGE_REL_AMD64_CFG_BR_REX: u16 = 0x0015;

/// Indirect call to a CFG check
pub const IMAGE_REL_AMD64_CFG_CALL: u16 = 0x0016;

/// Indirect branch to a target in RAX (no CFG)
pub const IMAGE_REL_AMD64_INDIR_BR: u16 = 0x0017;

/// Indirect branch to a target in RAX, with REX.W prefix (no CFG)
pub const IMAGE_REL_AMD64_INDIR_BR_REX: u16 = 0x0018;

/// Indirect call to a target in RAX (no CFG)
pub const IMAGE_REL_AMD64_INDIR_CALL: u16 = 0x0019;

/// Indirect branch for a switch table using Reg 0 (RAX)
pub const IMAGE_REL_AMD64_INDIR_BR_SWITCHTABLE_FIRST: u16 = 0x0020;

/// Indirect branch for a switch table using Reg 15 (R15)
pub const IMAGE_REL_AMD64_INDIR_BR_SWITCHTABLE_LAST: u16 = 0x002F;

pub const IMAGE_REL_IA64_ABSOLUTE: u16 = 0x0000;

pub const IMAGE_REL_IA64_IMM14: u16 = 0x0001;

pub const IMAGE_REL_IA64_IMM22: u16 = 0x0002;

pub const IMAGE_REL_IA64_IMM64: u16 = 0x0003;

pub const IMAGE_REL_IA64_DIR32: u16 = 0x0004;

pub const IMAGE_REL_IA64_DIR64: u16 = 0x0005;

pub const IMAGE_REL_IA64_PCREL21B: u16 = 0x0006;

pub const IMAGE_REL_IA64_PCREL21M: u16 = 0x0007;

pub const IMAGE_REL_IA64_PCREL21F: u16 = 0x0008;

pub const IMAGE_REL_IA64_GPREL22: u16 = 0x0009;

pub const IMAGE_REL_IA64_LTOFF22: u16 = 0x000A;

pub const IMAGE_REL_IA64_SECTION: u16 = 0x000B;

pub const IMAGE_REL_IA64_SECREL22: u16 = 0x000C;

pub const IMAGE_REL_IA64_SECREL64I: u16 = 0x000D;

pub const IMAGE_REL_IA64_SECREL32: u16 = 0x000E;

pub const IMAGE_REL_IA64_DIR32NB: u16 = 0x0010;

pub const IMAGE_REL_IA64_SREL14: u16 = 0x0011;

pub const IMAGE_REL_IA64_SREL22: u16 = 0x0012;

pub const IMAGE_REL_IA64_SREL32: u16 = 0x0013;

pub const IMAGE_REL_IA64_UREL32: u16 = 0x0014;

/// This is always a BRL and never converted
pub const IMAGE_REL_IA64_PCREL60X: u16 = 0x0015;

/// If possible, convert to MBB bundle with NOP.B in slot 1
pub const IMAGE_REL_IA64_PCREL60B: u16 = 0x0016;

/// If possible, convert to MFB bundle with NOP.F in slot 1
pub const IMAGE_REL_IA64_PCREL60F: u16 = 0x0017;

/// If possible, convert to MIB bundle with NOP.I in slot 1
pub const IMAGE_REL_IA64_PCREL60I: u16 = 0x0018;

/// If possible, convert to MMB bundle with NOP.M in slot 1
pub const IMAGE_REL_IA64_PCREL60M: u16 = 0x0019;

pub const IMAGE_REL_IA64_IMMGPREL64: u16 = 0x001A;

/// clr token
pub const IMAGE_REL_IA64_TOKEN: u16 = 0x001B;

pub const IMAGE_REL_IA64_GPREL32: u16 = 0x001C;

pub const IMAGE_REL_IA64_ADDEND: u16 = 0x001F;

/// Reference is absolute, no relocation is necessary
pub const IMAGE_REL_CEF_ABSOLUTE: u16 = 0x0000;

/// 32-bit address (VA).
pub const IMAGE_REL_CEF_ADDR32: u16 = 0x0001;

/// 64-bit address (VA).
pub const IMAGE_REL_CEF_ADDR64: u16 = 0x0002;

/// 32-bit address w/o image base (RVA).
pub const IMAGE_REL_CEF_ADDR32NB: u16 = 0x0003;

/// Section index
pub const IMAGE_REL_CEF_SECTION: u16 = 0x0004;

/// 32 bit offset from base of section containing target
pub const IMAGE_REL_CEF_SECREL: u16 = 0x0005;

/// 32 bit metadata token
pub const IMAGE_REL_CEF_TOKEN: u16 = 0x0006;

/// Reference is absolute, no relocation is necessary
pub const IMAGE_REL_CEE_ABSOLUTE: u16 = 0x0000;

/// 32-bit address (VA).
pub const IMAGE_REL_CEE_ADDR32: u16 = 0x0001;

/// 64-bit address (VA).
pub const IMAGE_REL_CEE_ADDR64: u16 = 0x0002;

/// 32-bit address w/o image base (RVA).
pub const IMAGE_REL_CEE_ADDR32NB: u16 = 0x0003;

/// Section index
pub const IMAGE_REL_CEE_SECTION: u16 = 0x0004;

/// 32 bit offset from base of section containing target
pub const IMAGE_REL_CEE_SECREL: u16 = 0x0005;

/// 32 bit metadata token
pub const IMAGE_REL_CEE_TOKEN: u16 = 0x0006;

/// No relocation required
pub const IMAGE_REL_M32R_ABSOLUTE: u16 = 0x0000;

/// 32 bit address
pub const IMAGE_REL_M32R_ADDR32: u16 = 0x0001;

/// 32 bit address w/o image base
pub const IMAGE_REL_M32R_ADDR32NB: u16 = 0x0002;

/// 24 bit address
pub const IMAGE_REL_M32R_ADDR24: u16 = 0x0003;

/// GP relative addressing
pub const IMAGE_REL_M32R_GPREL16: u16 = 0x0004;

/// 24 bit offset << 2 & sign ext.
pub const IMAGE_REL_M32R_PCREL24: u16 = 0x0005;

/// 16 bit offset << 2 & sign ext.
pub const IMAGE_REL_M32R_PCREL16: u16 = 0x0006;

/// 8 bit offset << 2 & sign ext.
pub const IMAGE_REL_M32R_PCREL8: u16 = 0x0007;

/// 16 MSBs
pub const IMAGE_REL_M32R_REFHALF: u16 = 0x0008;

/// 16 MSBs; adj for LSB sign ext.
pub const IMAGE_REL_M32R_REFHI: u16 = 0x0009;

/// 16 LSBs
pub const IMAGE_REL_M32R_REFLO: u16 = 0x000A;

/// Link HI and LO
pub const IMAGE_REL_M32R_PAIR: u16 = 0x000B;

/// Section table index
pub const IMAGE_REL_M32R_SECTION: u16 = 0x000C;

/// 32 bit section relative reference
pub const IMAGE_REL_M32R_SECREL32: u16 = 0x000D;

/// clr token
pub const IMAGE_REL_M32R_TOKEN: u16 = 0x000E;

/// No relocation required
pub const IMAGE_REL_EBC_ABSOLUTE: u16 = 0x0000;

/// 32 bit address w/o image base
pub const IMAGE_REL_EBC_ADDR32NB: u16 = 0x0001;

/// 32-bit relative address from byte following reloc
pub const IMAGE_REL_EBC_REL32: u16 = 0x0002;

/// Section table index
pub const IMAGE_REL_EBC_SECTION: u16 = 0x0003;
