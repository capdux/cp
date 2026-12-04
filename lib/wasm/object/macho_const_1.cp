// Source: crates.io/object (https://github.com/gimli-rs/object)
// Mach-O format constants part 1 mirroring `object::macho`.

const FEATURE_OBJECT_MACHO: bool = true;

/// mask for architecture bits
pub const CPU_ARCH_MASK: u32 = 0xff00_0000;

/// 64 bit ABI
pub const CPU_ARCH_ABI64: u32 = 0x0100_0000;

/// ABI for 64-bit hardware with 32-bit types; LP32
pub const CPU_ARCH_ABI64_32: u32 = 0x0200_0000;

pub const CPU_TYPE_ANY: u32 = !0;

pub const CPU_TYPE_VAX: u32 = 1;

pub const CPU_TYPE_MC680X0: u32 = 6;

pub const CPU_TYPE_X86: u32 = 7;

pub const CPU_TYPE_X86_64: u32 = CPU_TYPE_X86 | CPU_ARCH_ABI64;

pub const CPU_TYPE_MIPS: u32 = 8;

pub const CPU_TYPE_MC98000: u32 = 10;

pub const CPU_TYPE_HPPA: u32 = 11;

pub const CPU_TYPE_ARM: u32 = 12;

pub const CPU_TYPE_ARM64: u32 = CPU_TYPE_ARM | CPU_ARCH_ABI64;

pub const CPU_TYPE_ARM64_32: u32 = CPU_TYPE_ARM | CPU_ARCH_ABI64_32;

pub const CPU_TYPE_MC88000: u32 = 13;

pub const CPU_TYPE_SPARC: u32 = 14;

pub const CPU_TYPE_I860: u32 = 15;

pub const CPU_TYPE_ALPHA: u32 = 16;

pub const CPU_TYPE_POWERPC: u32 = 18;

pub const CPU_TYPE_POWERPC64: u32 = CPU_TYPE_POWERPC | CPU_ARCH_ABI64;

/// mask for feature flags
pub const CPU_SUBTYPE_MASK: u32 = 0xff00_0000;

/// 64 bit libraries
pub const CPU_SUBTYPE_LIB64: u32 = 0x8000_0000;

/// pointer authentication with versioned ABI
pub const CPU_SUBTYPE_PTRAUTH_ABI: u32 = 0x8000_0000;

/// When selecting a slice, ANY will pick the slice with the best
/// grading for the selected cpu_type_t, unlike the "ALL" subtypes,
/// which are the slices that can run on any hardware for that cpu type.
pub const CPU_SUBTYPE_ANY: u32 = !0;

pub const CPU_SUBTYPE_MULTIPLE: u32 = !0;

pub const CPU_SUBTYPE_LITTLE_ENDIAN: u32 = 0;

pub const CPU_SUBTYPE_BIG_ENDIAN: u32 = 1;

pub const CPU_SUBTYPE_VAX_ALL: u32 = 0;

pub const CPU_SUBTYPE_VAX780: u32 = 1;

pub const CPU_SUBTYPE_VAX785: u32 = 2;

pub const CPU_SUBTYPE_VAX750: u32 = 3;

pub const CPU_SUBTYPE_VAX730: u32 = 4;

pub const CPU_SUBTYPE_UVAXI: u32 = 5;

pub const CPU_SUBTYPE_UVAXII: u32 = 6;

pub const CPU_SUBTYPE_VAX8200: u32 = 7;

pub const CPU_SUBTYPE_VAX8500: u32 = 8;

pub const CPU_SUBTYPE_VAX8600: u32 = 9;

pub const CPU_SUBTYPE_VAX8650: u32 = 10;

pub const CPU_SUBTYPE_VAX8800: u32 = 11;

pub const CPU_SUBTYPE_UVAXIII: u32 = 12;

pub const CPU_SUBTYPE_MC680X0_ALL: u32 = 1;

pub const CPU_SUBTYPE_MC68030: u32 = 1;

pub const CPU_SUBTYPE_MC68040: u32 = 2;

pub const CPU_SUBTYPE_MC68030_ONLY: u32 = 3;

pub const CPU_SUBTYPE_386: u32 = ((3) + ((0) << 4));

pub const CPU_SUBTYPE_486: u32 = ((4) + ((0) << 4));

pub const CPU_SUBTYPE_486SX: u32 = ((4) + ((8) << 4));

pub const CPU_SUBTYPE_586: u32 = ((5) + ((0) << 4));

pub const CPU_SUBTYPE_PENT: u32 = ((5) + ((0) << 4));

pub const CPU_SUBTYPE_PENTPRO: u32 = ((6) + ((1) << 4));

pub const CPU_SUBTYPE_PENTII_M3: u32 = ((6) + ((3) << 4));

pub const CPU_SUBTYPE_PENTII_M5: u32 = ((6) + ((5) << 4));

pub const CPU_SUBTYPE_CELERON: u32 = ((7) + ((6) << 4));

pub const CPU_SUBTYPE_CELERON_MOBILE: u32 = ((7) + ((7) << 4));

pub const CPU_SUBTYPE_PENTIUM_3: u32 = ((8) + ((0) << 4));

pub const CPU_SUBTYPE_PENTIUM_3_M: u32 = ((8) + ((1) << 4));

pub const CPU_SUBTYPE_PENTIUM_3_XEON: u32 = ((8) + ((2) << 4));

pub const CPU_SUBTYPE_PENTIUM_M: u32 = ((9) + ((0) << 4));

pub const CPU_SUBTYPE_PENTIUM_4: u32 = ((10) + ((0) << 4));

pub const CPU_SUBTYPE_PENTIUM_4_M: u32 = ((10) + ((1) << 4));

pub const CPU_SUBTYPE_ITANIUM: u32 = ((11) + ((0) << 4));

pub const CPU_SUBTYPE_ITANIUM_2: u32 = ((11) + ((1) << 4));

pub const CPU_SUBTYPE_XEON: u32 = ((12) + ((0) << 4));

pub const CPU_SUBTYPE_XEON_MP: u32 = ((12) + ((1) << 4));

pub const CPU_SUBTYPE_X86_ALL: u32 = 3;

pub const CPU_SUBTYPE_X86_64_ALL: u32 = 3;

pub const CPU_SUBTYPE_X86_ARCH1: u32 = 4;

/// Haswell feature subset
pub const CPU_SUBTYPE_X86_64_H: u32 = 8;

pub const CPU_SUBTYPE_MIPS_ALL: u32 = 0;

pub const CPU_SUBTYPE_MIPS_R2300: u32 = 1;

pub const CPU_SUBTYPE_MIPS_R2600: u32 = 2;

pub const CPU_SUBTYPE_MIPS_R2800: u32 = 3;

/// pmax
pub const CPU_SUBTYPE_MIPS_R2000A: u32 = 4;

pub const CPU_SUBTYPE_MIPS_R2000: u32 = 5;

/// 3max
pub const CPU_SUBTYPE_MIPS_R3000A: u32 = 6;

pub const CPU_SUBTYPE_MIPS_R3000: u32 = 7;

pub const CPU_SUBTYPE_MC98000_ALL: u32 = 0;

pub const CPU_SUBTYPE_MC98601: u32 = 1;

pub const CPU_SUBTYPE_HPPA_ALL: u32 = 0;

pub const CPU_SUBTYPE_HPPA_7100LC: u32 = 1;

pub const CPU_SUBTYPE_MC88000_ALL: u32 = 0;

pub const CPU_SUBTYPE_MC88100: u32 = 1;

pub const CPU_SUBTYPE_MC88110: u32 = 2;

pub const CPU_SUBTYPE_SPARC_ALL: u32 = 0;

pub const CPU_SUBTYPE_I860_ALL: u32 = 0;

pub const CPU_SUBTYPE_I860_860: u32 = 1;

pub const CPU_SUBTYPE_POWERPC_ALL: u32 = 0;

pub const CPU_SUBTYPE_POWERPC_601: u32 = 1;

pub const CPU_SUBTYPE_POWERPC_602: u32 = 2;

pub const CPU_SUBTYPE_POWERPC_603: u32 = 3;

pub const CPU_SUBTYPE_POWERPC_603E: u32 = 4;

pub const CPU_SUBTYPE_POWERPC_603EV: u32 = 5;

pub const CPU_SUBTYPE_POWERPC_604: u32 = 6;

pub const CPU_SUBTYPE_POWERPC_604E: u32 = 7;

pub const CPU_SUBTYPE_POWERPC_620: u32 = 8;

pub const CPU_SUBTYPE_POWERPC_750: u32 = 9;

pub const CPU_SUBTYPE_POWERPC_7400: u32 = 10;

pub const CPU_SUBTYPE_POWERPC_7450: u32 = 11;

pub const CPU_SUBTYPE_POWERPC_970: u32 = 100;

pub const CPU_SUBTYPE_ARM_ALL: u32 = 0;

pub const CPU_SUBTYPE_ARM_V4T: u32 = 5;

pub const CPU_SUBTYPE_ARM_V6: u32 = 6;

pub const CPU_SUBTYPE_ARM_V5TEJ: u32 = 7;

pub const CPU_SUBTYPE_ARM_XSCALE: u32 = 8;

/// ARMv7-A and ARMv7-R
pub const CPU_SUBTYPE_ARM_V7: u32 = 9;

/// Cortex A9
pub const CPU_SUBTYPE_ARM_V7F: u32 = 10;

/// Swift
pub const CPU_SUBTYPE_ARM_V7S: u32 = 11;

pub const CPU_SUBTYPE_ARM_V7K: u32 = 12;

pub const CPU_SUBTYPE_ARM_V8: u32 = 13;

/// Not meant to be run under xnu
pub const CPU_SUBTYPE_ARM_V6M: u32 = 14;

/// Not meant to be run under xnu
pub const CPU_SUBTYPE_ARM_V7M: u32 = 15;

/// Not meant to be run under xnu
pub const CPU_SUBTYPE_ARM_V7EM: u32 = 16;

/// Not meant to be run under xnu
pub const CPU_SUBTYPE_ARM_V8M: u32 = 17;

pub const CPU_SUBTYPE_ARM64_ALL: u32 = 0;

pub const CPU_SUBTYPE_ARM64_V8: u32 = 1;

pub const CPU_SUBTYPE_ARM64E: u32 = 2;

pub const CPU_SUBTYPE_ARM64_32_ALL: u32 = 0;

pub const CPU_SUBTYPE_ARM64_32_V8: u32 = 1;

/// read permission
pub const VM_PROT_READ: u32 = 0x01;

/// write permission
pub const VM_PROT_WRITE: u32 = 0x02;

/// execute permission
pub const VM_PROT_EXECUTE: u32 = 0x04;

pub const DYLD_CACHE_MAPPING_AUTH_DATA: u64 = 1 << 0;

pub const DYLD_CACHE_MAPPING_DIRTY_DATA: u64 = 1 << 1;

pub const DYLD_CACHE_MAPPING_CONST_DATA: u64 = 1 << 2;

pub const DYLD_CACHE_MAPPING_TEXT_STUBS: u64 = 1 << 3;

pub const DYLD_CACHE_DYNAMIC_CONFIG_DATA: u64 = 1 << 4;

pub const DYLD_CACHE_SLIDE_PAGE_ATTRS: u16 = 0xC000;

pub const DYLD_CACHE_SLIDE_PAGE_ATTR_EXTRA: u16 = 0x8000;

pub const DYLD_CACHE_SLIDE_PAGE_ATTR_NO_REBASE: u16 = 0x4000;

pub const DYLD_CACHE_SLIDE_PAGE_ATTR_END: u16 = 0x8000;

/// Page has no rebasing.
pub const DYLD_CACHE_SLIDE_V3_PAGE_ATTR_NO_REBASE: u16 = 0xFFFF;

/// Page has no rebasing.
pub const DYLD_CACHE_SLIDE_V5_PAGE_ATTR_NO_REBASE: u16 = 0xFFFF;

pub const FAT_MAGIC: u32 = 0xcafe_babe;

/// NXSwapLong(FAT_MAGIC)
pub const FAT_CIGAM: u32 = 0xbeba_feca;

pub const FAT_MAGIC_64: u32 = 0xcafe_babf;

/// NXSwapLong(FAT_MAGIC_64)
pub const FAT_CIGAM_64: u32 = 0xbfba_feca;

/// the mach magic number
pub const MH_MAGIC: u32 = 0xfeed_face;

/// NXSwapInt(MH_MAGIC)
pub const MH_CIGAM: u32 = 0xcefa_edfe;

/// the 64-bit mach magic number
pub const MH_MAGIC_64: u32 = 0xfeed_facf;

/// NXSwapInt(MH_MAGIC_64)
pub const MH_CIGAM_64: u32 = 0xcffa_edfe;

/// relocatable object file
pub const MH_OBJECT: u32 = 0x1;

/// demand paged executable file
pub const MH_EXECUTE: u32 = 0x2;

/// fixed VM shared library file
pub const MH_FVMLIB: u32 = 0x3;

/// core file
pub const MH_CORE: u32 = 0x4;

/// preloaded executable file
pub const MH_PRELOAD: u32 = 0x5;

/// dynamically bound shared library
pub const MH_DYLIB: u32 = 0x6;

/// dynamic link editor
pub const MH_DYLINKER: u32 = 0x7;

/// dynamically bound bundle file
pub const MH_BUNDLE: u32 = 0x8;

/// shared library stub for static linking only, no section contents
pub const MH_DYLIB_STUB: u32 = 0x9;

/// companion file with only debug sections
pub const MH_DSYM: u32 = 0xa;

/// x86_64 kexts
pub const MH_KEXT_BUNDLE: u32 = 0xb;

/// set of mach-o's
pub const MH_FILESET: u32 = 0xc;

/// the object file has no undefined references
pub const MH_NOUNDEFS: u32 = 0x1;

/// the object file is the output of an incremental link against a base file and can't be link edited again
pub const MH_INCRLINK: u32 = 0x2;

/// the object file is input for the dynamic linker and can't be statically link edited again
pub const MH_DYLDLINK: u32 = 0x4;

/// the object file's undefined references are bound by the dynamic linker when loaded.
pub const MH_BINDATLOAD: u32 = 0x8;

/// the file has its dynamic undefined references prebound.
pub const MH_PREBOUND: u32 = 0x10;

/// the file has its read-only and read-write segments split
pub const MH_SPLIT_SEGS: u32 = 0x20;

/// the shared library init routine is to be run lazily via catching memory faults to its writeable segments (obsolete)
pub const MH_LAZY_INIT: u32 = 0x40;

/// the image is using two-level name space bindings
pub const MH_TWOLEVEL: u32 = 0x80;

/// the executable is forcing all images to use flat name space bindings
pub const MH_FORCE_FLAT: u32 = 0x100;

/// this umbrella guarantees no multiple definitions of symbols in its sub-images so the two-level namespace hints can always be used.
pub const MH_NOMULTIDEFS: u32 = 0x200;

/// do not have dyld notify the prebinding agent about this executable
pub const MH_NOFIXPREBINDING: u32 = 0x400;

/// the binary is not prebound but can have its prebinding redone. only used when MH_PREBOUND is not set.
pub const MH_PREBINDABLE: u32 = 0x800;

/// indicates that this binary binds to all two-level namespace modules of its dependent libraries. only used when MH_PREBINDABLE and MH_TWOLEVEL are both set.
pub const MH_ALLMODSBOUND: u32 = 0x1000;

/// safe to divide up the sections into sub-sections via symbols for dead code stripping
pub const MH_SUBSECTIONS_VIA_SYMBOLS: u32 = 0x2000;

/// the binary has been canonicalized via the unprebind operation
pub const MH_CANONICAL: u32 = 0x4000;

/// the final linked image contains external weak symbols
pub const MH_WEAK_DEFINES: u32 = 0x8000;

/// the final linked image uses weak symbols
pub const MH_BINDS_TO_WEAK: u32 = 0x10000;

/// When this bit is set, all stacks in the task will be given stack execution privilege.  Only used in MH_EXECUTE filetypes.
pub const MH_ALLOW_STACK_EXECUTION: u32 = 0x20000;

/// When this bit is set, the binary declares it is safe for use in processes with uid zero
pub const MH_ROOT_SAFE: u32 = 0x40000;

/// When this bit is set, the binary declares it is safe for use in processes when issetugid() is true
pub const MH_SETUID_SAFE: u32 = 0x80000;

/// When this bit is set on a dylib, the static linker does not need to examine dependent dylibs to see if any are re-exported
pub const MH_NO_REEXPORTED_DYLIBS: u32 = 0x10_0000;

/// When this bit is set, the OS will load the main executable at a random address.  Only used in MH_EXECUTE filetypes.
pub const MH_PIE: u32 = 0x20_0000;

/// Only for use on dylibs.  When linking against a dylib that has this bit set, the static linker will automatically not create a LC_LOAD_DYLIB load command to the dylib if no symbols are being referenced from the dylib.
pub const MH_DEAD_STRIPPABLE_DYLIB: u32 = 0x40_0000;

/// Contains a section of type S_THREAD_LOCAL_VARIABLES
pub const MH_HAS_TLV_DESCRIPTORS: u32 = 0x80_0000;

/// When this bit is set, the OS will run the main executable with a non-executable heap even on platforms (e.g. i386) that don't require it. Only used in MH_EXECUTE filetypes.
pub const MH_NO_HEAP_EXECUTION: u32 = 0x100_0000;

/// The code was linked for use in an application extension.
pub const MH_APP_EXTENSION_SAFE: u32 = 0x0200_0000;

/// The external symbols listed in the nlist symbol table do not include all the symbols listed in the dyld info.
pub const MH_NLIST_OUTOFSYNC_WITH_DYLDINFO: u32 = 0x0400_0000;

/// Allow LC_MIN_VERSION_MACOS and LC_BUILD_VERSION load commands with
/// the platforms macOS, iOSMac, iOSSimulator, tvOSSimulator and watchOSSimulator.
pub const MH_SIM_SUPPORT: u32 = 0x0800_0000;

/// Only for use on dylibs. When this bit is set, the dylib is part of the dyld
/// shared cache, rather than loose in the filesystem.
pub const MH_DYLIB_IN_CACHE: u32 = 0x8000_0000;

pub const LC_REQ_DYLD: u32 = 0x8000_0000;

/// segment of this file to be mapped
pub const LC_SEGMENT: u32 = 0x1;

/// link-edit stab symbol table info
pub const LC_SYMTAB: u32 = 0x2;

/// link-edit gdb symbol table info (obsolete)
pub const LC_SYMSEG: u32 = 0x3;

/// thread
pub const LC_THREAD: u32 = 0x4;

/// unix thread (includes a stack)
pub const LC_UNIXTHREAD: u32 = 0x5;

/// load a specified fixed VM shared library
pub const LC_LOADFVMLIB: u32 = 0x6;

/// fixed VM shared library identification
pub const LC_IDFVMLIB: u32 = 0x7;

/// object identification info (obsolete)
pub const LC_IDENT: u32 = 0x8;

/// fixed VM file inclusion (internal use)
pub const LC_FVMFILE: u32 = 0x9;

/// prepage command (internal use)
pub const LC_PREPAGE: u32 = 0xa;

/// dynamic link-edit symbol table info
pub const LC_DYSYMTAB: u32 = 0xb;

/// load a dynamically linked shared library
pub const LC_LOAD_DYLIB: u32 = 0xc;

/// dynamically linked shared lib ident
pub const LC_ID_DYLIB: u32 = 0xd;

/// load a dynamic linker
pub const LC_LOAD_DYLINKER: u32 = 0xe;

/// dynamic linker identification
pub const LC_ID_DYLINKER: u32 = 0xf;

/// modules prebound for a dynamically linked shared library
pub const LC_PREBOUND_DYLIB: u32 = 0x10;

/// image routines
pub const LC_ROUTINES: u32 = 0x11;

/// sub framework
pub const LC_SUB_FRAMEWORK: u32 = 0x12;

/// sub umbrella
pub const LC_SUB_UMBRELLA: u32 = 0x13;

/// sub client
pub const LC_SUB_CLIENT: u32 = 0x14;

/// sub library
pub const LC_SUB_LIBRARY: u32 = 0x15;

/// two-level namespace lookup hints
pub const LC_TWOLEVEL_HINTS: u32 = 0x16;

/// prebind checksum
pub const LC_PREBIND_CKSUM: u32 = 0x17;

/// load a dynamically linked shared library that is allowed to be missing
/// (all symbols are weak imported).
pub const LC_LOAD_WEAK_DYLIB: u32 = 0x18 | LC_REQ_DYLD;

/// 64-bit segment of this file to be mapped
pub const LC_SEGMENT_64: u32 = 0x19;

/// 64-bit image routines
pub const LC_ROUTINES_64: u32 = 0x1a;

/// the uuid
pub const LC_UUID: u32 = 0x1b;

/// runpath additions
pub const LC_RPATH: u32 = 0x1c | LC_REQ_DYLD;

/// local of code signature
pub const LC_CODE_SIGNATURE: u32 = 0x1d;

/// local of info to split segments
pub const LC_SEGMENT_SPLIT_INFO: u32 = 0x1e;

/// load and re-export dylib
pub const LC_REEXPORT_DYLIB: u32 = 0x1f | LC_REQ_DYLD;

/// delay load of dylib until first use
pub const LC_LAZY_LOAD_DYLIB: u32 = 0x20;

/// encrypted segment information
pub const LC_ENCRYPTION_INFO: u32 = 0x21;

/// compressed dyld information
pub const LC_DYLD_INFO: u32 = 0x22;

/// compressed dyld information only
pub const LC_DYLD_INFO_ONLY: u32 = 0x22 | LC_REQ_DYLD;

/// load upward dylib
pub const LC_LOAD_UPWARD_DYLIB: u32 = 0x23 | LC_REQ_DYLD;

/// build for MacOSX min OS version
pub const LC_VERSION_MIN_MACOSX: u32 = 0x24;

/// build for iPhoneOS min OS version
pub const LC_VERSION_MIN_IPHONEOS: u32 = 0x25;

/// compressed table of function start addresses
pub const LC_FUNCTION_STARTS: u32 = 0x26;

/// string for dyld to treat like environment variable
pub const LC_DYLD_ENVIRONMENT: u32 = 0x27;

/// replacement for LC_UNIXTHREAD
pub const LC_MAIN: u32 = 0x28 | LC_REQ_DYLD;

/// table of non-instructions in __text
pub const LC_DATA_IN_CODE: u32 = 0x29;

/// source version used to build binary
pub const LC_SOURCE_VERSION: u32 = 0x2A;

/// Code signing DRs copied from linked dylibs
pub const LC_DYLIB_CODE_SIGN_DRS: u32 = 0x2B;

/// 64-bit encrypted segment information
pub const LC_ENCRYPTION_INFO_64: u32 = 0x2C;

/// linker options in MH_OBJECT files
pub const LC_LINKER_OPTION: u32 = 0x2D;

/// optimization hints in MH_OBJECT files
pub const LC_LINKER_OPTIMIZATION_HINT: u32 = 0x2E;

/// build for AppleTV min OS version
pub const LC_VERSION_MIN_TVOS: u32 = 0x2F;

/// build for Watch min OS version
pub const LC_VERSION_MIN_WATCHOS: u32 = 0x30;

/// arbitrary data included within a Mach-O file
pub const LC_NOTE: u32 = 0x31;

/// build for platform min OS version
pub const LC_BUILD_VERSION: u32 = 0x32;

/// used with `LinkeditDataCommand`, payload is trie
pub const LC_DYLD_EXPORTS_TRIE: u32 = 0x33 | LC_REQ_DYLD;

/// used with `LinkeditDataCommand`
pub const LC_DYLD_CHAINED_FIXUPS: u32 = 0x34 | LC_REQ_DYLD;

/// used with `FilesetEntryCommand`
pub const LC_FILESET_ENTRY: u32 = 0x35 | LC_REQ_DYLD;

/// the file contents for this segment is for the high part of the VM space, the low part is zero filled (for stacks in core files)
pub const SG_HIGHVM: u32 = 0x1;

/// this segment is the VM that is allocated by a fixed VM library, for overlap checking in the link editor
pub const SG_FVMLIB: u32 = 0x2;

/// this segment has nothing that was relocated in it and nothing relocated to it, that is it maybe safely replaced without relocation
pub const SG_NORELOC: u32 = 0x4;

/// This segment is protected.  If the segment starts at file offset 0, the first page of the segment is not protected.  All other pages of the segment are protected.
pub const SG_PROTECTED_VERSION_1: u32 = 0x8;

/// This segment is made read-only after fixups
pub const SG_READ_ONLY: u32 = 0x10;

/// 256 section types
pub const SECTION_TYPE: u32 = 0x0000_00ff;

/// 24 section attributes
pub const SECTION_ATTRIBUTES: u32 = 0xffff_ff00;

/// regular section
pub const S_REGULAR: u32 = 0x0;

/// zero fill on demand section
pub const S_ZEROFILL: u32 = 0x1;

/// section with only literal C strings
pub const S_CSTRING_LITERALS: u32 = 0x2;

/// section with only 4 byte literals
pub const S_4BYTE_LITERALS: u32 = 0x3;

/// section with only 8 byte literals
pub const S_8BYTE_LITERALS: u32 = 0x4;

/// section with only pointers to literals
pub const S_LITERAL_POINTERS: u32 = 0x5;

/// section with only non-lazy symbol pointers
pub const S_NON_LAZY_SYMBOL_POINTERS: u32 = 0x6;

/// section with only lazy symbol pointers
pub const S_LAZY_SYMBOL_POINTERS: u32 = 0x7;

/// section with only symbol stubs, byte size of stub in the reserved2 field
pub const S_SYMBOL_STUBS: u32 = 0x8;

/// section with only function pointers for initialization
pub const S_MOD_INIT_FUNC_POINTERS: u32 = 0x9;

/// section with only function pointers for termination
pub const S_MOD_TERM_FUNC_POINTERS: u32 = 0xa;

/// section contains symbols that are to be coalesced
pub const S_COALESCED: u32 = 0xb;

/// zero fill on demand section (that can be larger than 4 gigabytes)
pub const S_GB_ZEROFILL: u32 = 0xc;

/// section with only pairs of function pointers for interposing
pub const S_INTERPOSING: u32 = 0xd;

/// section with only 16 byte literals
pub const S_16BYTE_LITERALS: u32 = 0xe;

/// section contains DTrace Object Format
pub const S_DTRACE_DOF: u32 = 0xf;

/// section with only lazy symbol pointers to lazy loaded dylibs
pub const S_LAZY_DYLIB_SYMBOL_POINTERS: u32 = 0x10;

/// template of initial values for TLVs
pub const S_THREAD_LOCAL_REGULAR: u32 = 0x11;

/// template of initial values for TLVs
pub const S_THREAD_LOCAL_ZEROFILL: u32 = 0x12;

/// TLV descriptors
pub const S_THREAD_LOCAL_VARIABLES: u32 = 0x13;

/// pointers to TLV descriptors
pub const S_THREAD_LOCAL_VARIABLE_POINTERS: u32 = 0x14;

/// functions to call to initialize TLV values
pub const S_THREAD_LOCAL_INIT_FUNCTION_POINTERS: u32 = 0x15;

/// 32-bit offsets to initializers
pub const S_INIT_FUNC_OFFSETS: u32 = 0x16;

/// User setable attributes
pub const SECTION_ATTRIBUTES_USR: u32 = 0xff00_0000;

/// section contains only true machine instructions
pub const S_ATTR_PURE_INSTRUCTIONS: u32 = 0x8000_0000;

/// section contains coalesced symbols that are not to be in a ranlib table of contents
pub const S_ATTR_NO_TOC: u32 = 0x4000_0000;

/// ok to strip static symbols in this section in files with the MH_DYLDLINK flag
pub const S_ATTR_STRIP_STATIC_SYMS: u32 = 0x2000_0000;

/// no dead stripping
pub const S_ATTR_NO_DEAD_STRIP: u32 = 0x1000_0000;

/// blocks are live if they reference live blocks
pub const S_ATTR_LIVE_SUPPORT: u32 = 0x0800_0000;

/// Used with i386 code stubs written on by dyld
pub const S_ATTR_SELF_MODIFYING_CODE: u32 = 0x0400_0000;

/// a debug section
pub const S_ATTR_DEBUG: u32 = 0x0200_0000;

/// system setable attributes
pub const SECTION_ATTRIBUTES_SYS: u32 = 0x00ff_ff00;

/// section contains some machine instructions
pub const S_ATTR_SOME_INSTRUCTIONS: u32 = 0x0000_0400;

/// section has external relocation entries
pub const S_ATTR_EXT_RELOC: u32 = 0x0000_0200;

/// section has local relocation entries
pub const S_ATTR_LOC_RELOC: u32 = 0x0000_0100;

/// the pagezero segment which has no protections and catches NULL references for MH_EXECUTE files
pub const SEG_PAGEZERO: string = "__PAGEZERO";

/// the tradition UNIX text segment
pub const SEG_TEXT: string = "__TEXT";

/// the real text part of the text section no headers, and no padding
pub const SECT_TEXT: string = "__text";

/// the fvmlib initialization section
pub const SECT_FVMLIB_INIT0: string = "__fvmlib_init0";

/// the section following the fvmlib initialization section
pub const SECT_FVMLIB_INIT1: string = "__fvmlib_init1";

/// the tradition UNIX data segment
pub const SEG_DATA: string = "__DATA";

/// the real initialized data section no padding, no bss overlap
pub const SECT_DATA: string = "__data";

/// the real uninitialized data section no padding
pub const SECT_BSS: string = "__bss";

/// the section common symbols are allocated in by the link editor
pub const SECT_COMMON: string = "__common";

/// objective-C runtime segment
pub const SEG_OBJC: string = "__OBJC";

/// symbol table
pub const SECT_OBJC_SYMBOLS: string = "__symbol_table";

/// module information
pub const SECT_OBJC_MODULES: string = "__module_info";

/// string table
pub const SECT_OBJC_STRINGS: string = "__selector_strs";

/// string table
pub const SECT_OBJC_REFS: string = "__selector_refs";

/// the icon segment
pub const SEG_ICON: string = "__ICON";

/// the icon headers
pub const SECT_ICON_HEADER: string = "__header";

/// the icons in tiff format
pub const SECT_ICON_TIFF: string = "__tiff";

/// the segment containing all structs created and maintained by the link editor.  Created with -seglinkedit option to ld(1) for MH_EXECUTE and FVMLIB file types only
pub const SEG_LINKEDIT: string = "__LINKEDIT";

/// the segment overlapping with linkedit containing linking information
pub const SEG_LINKINFO: string = "__LINKINFO";

/// the unix stack segment
pub const SEG_UNIXSTACK: string = "__UNIXSTACK";

/// the segment for the self (dyld) modifying code stubs that has read, write and execute permissions
pub const SEG_IMPORT: string = "__IMPORT";

pub const INDIRECT_SYMBOL_LOCAL: u32 = 0x8000_0000;

pub const INDIRECT_SYMBOL_ABS: u32 = 0x4000_0000;

pub const PLATFORM_MACOS: u32 = 1;

pub const PLATFORM_IOS: u32 = 2;

pub const PLATFORM_TVOS: u32 = 3;

pub const PLATFORM_WATCHOS: u32 = 4;

pub const PLATFORM_BRIDGEOS: u32 = 5;

pub const PLATFORM_MACCATALYST: u32 = 6;

pub const PLATFORM_IOSSIMULATOR: u32 = 7;

pub const PLATFORM_TVOSSIMULATOR: u32 = 8;

pub const PLATFORM_WATCHOSSIMULATOR: u32 = 9;

pub const PLATFORM_DRIVERKIT: u32 = 10;

pub const PLATFORM_XROS: u32 = 11;

pub const PLATFORM_XROSSIMULATOR: u32 = 12;

pub const TOOL_CLANG: u32 = 1;

pub const TOOL_SWIFT: u32 = 2;

pub const TOOL_LD: u32 = 3;

pub const REBASE_TYPE_POINTER: u8 = 1;

pub const REBASE_TYPE_TEXT_ABSOLUTE32: u8 = 2;

pub const REBASE_TYPE_TEXT_PCREL32: u8 = 3;

pub const REBASE_OPCODE_MASK: u8 = 0xF0;

pub const REBASE_IMMEDIATE_MASK: u8 = 0x0F;

pub const REBASE_OPCODE_DONE: u8 = 0x00;

pub const REBASE_OPCODE_SET_TYPE_IMM: u8 = 0x10;

pub const REBASE_OPCODE_SET_SEGMENT_AND_OFFSET_ULEB: u8 = 0x20;

pub const REBASE_OPCODE_ADD_ADDR_ULEB: u8 = 0x30;

pub const REBASE_OPCODE_ADD_ADDR_IMM_SCALED: u8 = 0x40;

pub const REBASE_OPCODE_DO_REBASE_IMM_TIMES: u8 = 0x50;

pub const REBASE_OPCODE_DO_REBASE_ULEB_TIMES: u8 = 0x60;

pub const REBASE_OPCODE_DO_REBASE_ADD_ADDR_ULEB: u8 = 0x70;

pub const REBASE_OPCODE_DO_REBASE_ULEB_TIMES_SKIPPING_ULEB: u8 = 0x80;

pub const BIND_TYPE_POINTER: u8 = 1;

pub const BIND_TYPE_TEXT_ABSOLUTE32: u8 = 2;

pub const BIND_TYPE_TEXT_PCREL32: u8 = 3;

pub const BIND_SPECIAL_DYLIB_SELF: i8 = 0;

pub const BIND_SPECIAL_DYLIB_MAIN_EXECUTABLE: i8 = -1;

pub const BIND_SPECIAL_DYLIB_FLAT_LOOKUP: i8 = -2;

pub const BIND_SPECIAL_DYLIB_WEAK_LOOKUP: i8 = -3;

pub const BIND_SYMBOL_FLAGS_WEAK_IMPORT: u8 = 0x1;

pub const BIND_SYMBOL_FLAGS_NON_WEAK_DEFINITION: u8 = 0x8;

pub const BIND_OPCODE_MASK: u8 = 0xF0;

pub const BIND_IMMEDIATE_MASK: u8 = 0x0F;

pub const BIND_OPCODE_DONE: u8 = 0x00;

pub const BIND_OPCODE_SET_DYLIB_ORDINAL_IMM: u8 = 0x10;

pub const BIND_OPCODE_SET_DYLIB_ORDINAL_ULEB: u8 = 0x20;

pub const BIND_OPCODE_SET_DYLIB_SPECIAL_IMM: u8 = 0x30;

pub const BIND_OPCODE_SET_SYMBOL_TRAILING_FLAGS_IMM: u8 = 0x40;

pub const BIND_OPCODE_SET_TYPE_IMM: u8 = 0x50;

pub const BIND_OPCODE_SET_ADDEND_SLEB: u8 = 0x60;

pub const BIND_OPCODE_SET_SEGMENT_AND_OFFSET_ULEB: u8 = 0x70;

pub const BIND_OPCODE_ADD_ADDR_ULEB: u8 = 0x80;

pub const BIND_OPCODE_DO_BIND: u8 = 0x90;

pub const BIND_OPCODE_DO_BIND_ADD_ADDR_ULEB: u8 = 0xA0;

pub const BIND_OPCODE_DO_BIND_ADD_ADDR_IMM_SCALED: u8 = 0xB0;

pub const BIND_OPCODE_DO_BIND_ULEB_TIMES_SKIPPING_ULEB: u8 = 0xC0;

pub const BIND_OPCODE_THREADED: u8 = 0xD0;

pub const BIND_SUBOPCODE_THREADED_SET_BIND_ORDINAL_TABLE_SIZE_ULEB: u8 = 0x00;

pub const BIND_SUBOPCODE_THREADED_APPLY: u8 = 0x01;

pub const EXPORT_SYMBOL_FLAGS_KIND_MASK: u32 = 0x03;

pub const EXPORT_SYMBOL_FLAGS_KIND_REGULAR: u32 = 0x00;

pub const EXPORT_SYMBOL_FLAGS_KIND_THREAD_LOCAL: u32 = 0x01;

pub const EXPORT_SYMBOL_FLAGS_KIND_ABSOLUTE: u32 = 0x02;

pub const EXPORT_SYMBOL_FLAGS_WEAK_DEFINITION: u32 = 0x04;

pub const EXPORT_SYMBOL_FLAGS_REEXPORT: u32 = 0x08;

pub const EXPORT_SYMBOL_FLAGS_STUB_AND_RESOLVER: u32 = 0x10;

pub const DICE_KIND_DATA: u32 = 0x0001;

pub const DICE_KIND_JUMP_TABLE8: u32 = 0x0002;

pub const DICE_KIND_JUMP_TABLE16: u32 = 0x0003;

pub const DICE_KIND_JUMP_TABLE32: u32 = 0x0004;

pub const DICE_KIND_ABS_JUMP_TABLE32: u32 = 0x0005;

/// if any of these bits set, a symbolic debugging entry
pub const N_STAB: u8 = 0xe0;

/// private external symbol bit
pub const N_PEXT: u8 = 0x10;

/// mask for the type bits
pub const N_TYPE: u8 = 0x0e;

/// external symbol bit, set for external symbols
pub const N_EXT: u8 = 0x01;

/// undefined, n_sect == NO_SECT
pub const N_UNDF: u8 = 0x0;

/// absolute, n_sect == NO_SECT
pub const N_ABS: u8 = 0x2;

/// defined in section number n_sect
pub const N_SECT: u8 = 0xe;

/// prebound undefined (defined in a dylib)
pub const N_PBUD: u8 = 0xc;

/// indirect
pub const N_INDR: u8 = 0xa;

/// symbol is not in any section
pub const NO_SECT: u8 = 0;

/// 1 thru 255 inclusive
pub const MAX_SECT: u8 = 255;

pub const REFERENCE_TYPE: u16 = 0x7;

pub const REFERENCE_FLAG_UNDEFINED_NON_LAZY: u16 = 0;

pub const REFERENCE_FLAG_UNDEFINED_LAZY: u16 = 1;

pub const REFERENCE_FLAG_DEFINED: u16 = 2;

pub const REFERENCE_FLAG_PRIVATE_DEFINED: u16 = 3;

pub const REFERENCE_FLAG_PRIVATE_UNDEFINED_NON_LAZY: u16 = 4;

pub const REFERENCE_FLAG_PRIVATE_UNDEFINED_LAZY: u16 = 5;

pub const REFERENCED_DYNAMICALLY: u16 = 0x0010;

pub const SELF_LIBRARY_ORDINAL: u8 = 0x0;

pub const MAX_LIBRARY_ORDINAL: u8 = 0xfd;

pub const DYNAMIC_LOOKUP_ORDINAL: u8 = 0xfe;

pub const EXECUTABLE_ORDINAL: u8 = 0xff;

/// symbol is not to be dead stripped
pub const N_NO_DEAD_STRIP: u16 = 0x0020;

/// symbol is discarded
pub const N_DESC_DISCARDED: u16 = 0x0020;

/// symbol is weak referenced
pub const N_WEAK_REF: u16 = 0x0040;

/// coalesced symbol is a weak definition
pub const N_WEAK_DEF: u16 = 0x0080;

/// reference to a weak symbol
pub const N_REF_TO_WEAK: u16 = 0x0080;

/// symbol is a Thumb function (ARM)
pub const N_ARM_THUMB_DEF: u16 = 0x0008;

pub const N_SYMBOL_RESOLVER: u16 = 0x0100;

pub const N_ALT_ENTRY: u16 = 0x0200;

/// global symbol: name,,NO_SECT,type,0
pub const N_GSYM: u8 = 0x20;

/// procedure name (f77 kludge): name,,NO_SECT,0,0
pub const N_FNAME: u8 = 0x22;

/// procedure: name,,n_sect,linenumber,address
pub const N_FUN: u8 = 0x24;

/// static symbol: name,,n_sect,type,address
pub const N_STSYM: u8 = 0x26;

/// .lcomm symbol: name,,n_sect,type,address
pub const N_LCSYM: u8 = 0x28;

/// begin nsect sym: 0,,n_sect,0,address
pub const N_BNSYM: u8 = 0x2e;

/// AST file path: name,,NO_SECT,0,0
pub const N_AST: u8 = 0x32;

/// emitted with gcc2_compiled and in gcc source
pub const N_OPT: u8 = 0x3c;

/// register sym: name,,NO_SECT,type,register
pub const N_RSYM: u8 = 0x40;

/// src line: 0,,n_sect,linenumber,address
pub const N_SLINE: u8 = 0x44;

/// end nsect sym: 0,,n_sect,0,address
pub const N_ENSYM: u8 = 0x4e;

/// structure elt: name,,NO_SECT,type,struct_offset
pub const N_SSYM: u8 = 0x60;

/// source file name: name,,n_sect,0,address
pub const N_SO: u8 = 0x64;

/// object file name: name,,0,0,st_mtime
pub const N_OSO: u8 = 0x66;

/// local sym: name,,NO_SECT,type,offset
pub const N_LSYM: u8 = 0x80;

/// include file beginning: name,,NO_SECT,0,sum
pub const N_BINCL: u8 = 0x82;

/// #included file name: name,,n_sect,0,address
pub const N_SOL: u8 = 0x84;

/// compiler parameters: name,,NO_SECT,0,0
pub const N_PARAMS: u8 = 0x86;

/// compiler version: name,,NO_SECT,0,0
pub const N_VERSION: u8 = 0x88;

/// compiler -O level: name,,NO_SECT,0,0
pub const N_OLEVEL: u8 = 0x8A;

/// parameter: name,,NO_SECT,type,offset
pub const N_PSYM: u8 = 0xa0;

/// include file end: name,,NO_SECT,0,0
pub const N_EINCL: u8 = 0xa2;

/// alternate entry: name,,n_sect,linenumber,address
pub const N_ENTRY: u8 = 0xa4;

/// left bracket: 0,,NO_SECT,nesting level,address
pub const N_LBRAC: u8 = 0xc0;

/// deleted include file: name,,NO_SECT,0,sum
pub const N_EXCL: u8 = 0xc2;

/// right bracket: 0,,NO_SECT,nesting level,address
pub const N_RBRAC: u8 = 0xe0;

/// begin common: name,,NO_SECT,0,0
pub const N_BCOMM: u8 = 0xe2;

/// end common: name,,n_sect,0,0
pub const N_ECOMM: u8 = 0xe4;

/// end common (local name): 0,,n_sect,0,address
pub const N_ECOML: u8 = 0xe8;

/// second stab entry with length information
pub const N_LENG: u8 = 0xfe;

/// global pascal symbol: name,,NO_SECT,subtype,line
pub const N_PC: u8 = 0x30;

/// absolute relocation type for Mach-O files
pub const R_ABS: u8 = 0;

/// Bit set in `Relocation::r_word0` for scattered relocations.
pub const R_SCATTERED: u32 = 0x8000_0000;

/// generic relocation as described above
pub const GENERIC_RELOC_VANILLA: u8 = 0;

/// Only follows a GENERIC_RELOC_SECTDIFF
pub const GENERIC_RELOC_PAIR: u8 = 1;

pub const GENERIC_RELOC_SECTDIFF: u8 = 2;

/// prebound lazy pointer
pub const GENERIC_RELOC_PB_LA_PTR: u8 = 3;

pub const GENERIC_RELOC_LOCAL_SECTDIFF: u8 = 4;

/// thread local variables
pub const GENERIC_RELOC_TLV: u8 = 5;

/// generic relocation as described above
pub const ARM_RELOC_VANILLA: u8 = 0;

/// the second relocation entry of a pair
pub const ARM_RELOC_PAIR: u8 = 1;

/// a PAIR follows with subtract symbol value
pub const ARM_RELOC_SECTDIFF: u8 = 2;

/// like ARM_RELOC_SECTDIFF, but the symbol referenced was local.
pub const ARM_RELOC_LOCAL_SECTDIFF: u8 = 3;

/// prebound lazy pointer
pub const ARM_RELOC_PB_LA_PTR: u8 = 4;

/// 24 bit branch displacement (to a word address)
pub const ARM_RELOC_BR24: u8 = 5;

/// 22 bit branch displacement (to a half-word address)
pub const ARM_THUMB_RELOC_BR22: u8 = 6;

/// obsolete - a thumb 32-bit branch instruction possibly needing page-spanning branch workaround
pub const ARM_THUMB_32BIT_BRANCH: u8 = 7;

pub const ARM_RELOC_HALF: u8 = 8;

pub const ARM_RELOC_HALF_SECTDIFF: u8 = 9;

/// for pointers
pub const ARM64_RELOC_UNSIGNED: u8 = 0;

/// must be followed by a ARM64_RELOC_UNSIGNED
pub const ARM64_RELOC_SUBTRACTOR: u8 = 1;

/// a B/BL instruction with 26-bit displacement
pub const ARM64_RELOC_BRANCH26: u8 = 2;

/// pc-rel distance to page of target
pub const ARM64_RELOC_PAGE21: u8 = 3;

/// offset within page, scaled by r_length
pub const ARM64_RELOC_PAGEOFF12: u8 = 4;

/// pc-rel distance to page of GOT slot
pub const ARM64_RELOC_GOT_LOAD_PAGE21: u8 = 5;

/// offset within page of GOT slot, scaled by r_length
pub const ARM64_RELOC_GOT_LOAD_PAGEOFF12: u8 = 6;

/// for pointers to GOT slots
pub const ARM64_RELOC_POINTER_TO_GOT: u8 = 7;

/// pc-rel distance to page of TLVP slot
pub const ARM64_RELOC_TLVP_LOAD_PAGE21: u8 = 8;

/// offset within page of TLVP slot, scaled by r_length
pub const ARM64_RELOC_TLVP_LOAD_PAGEOFF12: u8 = 9;

/// must be followed by PAGE21 or PAGEOFF12
pub const ARM64_RELOC_ADDEND: u8 = 10;

pub const ARM64_RELOC_AUTHENTICATED_POINTER: u8 = 11;

/// generic relocation as described above
pub const PPC_RELOC_VANILLA: u8 = 0;

/// the second relocation entry of a pair
pub const PPC_RELOC_PAIR: u8 = 1;

/// 14 bit branch displacement (to a word address)
pub const PPC_RELOC_BR14: u8 = 2;

/// 24 bit branch displacement (to a word address)
pub const PPC_RELOC_BR24: u8 = 3;

/// a PAIR follows with the low half
pub const PPC_RELOC_HI16: u8 = 4;

/// a PAIR follows with the high half
pub const PPC_RELOC_LO16: u8 = 5;

/// Same as the RELOC_HI16 except the low 16 bits and the high 16 bits are added together
/// with the low 16 bits sign extended first.  This means if bit 15 of the low 16 bits is
/// set the high 16 bits stored in the instruction will be adjusted.
pub const PPC_RELOC_HA16: u8 = 6;

/// Same as the LO16 except that the low 2 bits are not stored in the instruction and are
/// always zero.  This is used in double word load/store instructions.
pub const PPC_RELOC_LO14: u8 = 7;

/// a PAIR follows with subtract symbol value
pub const PPC_RELOC_SECTDIFF: u8 = 8;

/// prebound lazy pointer
pub const PPC_RELOC_PB_LA_PTR: u8 = 9;

/// section difference forms of above.  a PAIR
pub const PPC_RELOC_HI16_SECTDIFF: u8 = 10;

/// follows these with subtract symbol value
pub const PPC_RELOC_LO16_SECTDIFF: u8 = 11;

pub const PPC_RELOC_HA16_SECTDIFF: u8 = 12;

pub const PPC_RELOC_JBSR: u8 = 13;
