// goblin/src/mach/constants.cp — Mach-O format constants (versions, sections, segments, protection, platforms)

// Dyld macOS SDK version constants
pub const DYLD_MACOSX_VERSION_10_4: u32 = 0x000A_0400;
pub const DYLD_MACOSX_VERSION_10_5: u32 = 0x000A_0500;
pub const DYLD_MACOSX_VERSION_10_6: u32 = 0x000A_0600;
pub const DYLD_MACOSX_VERSION_10_7: u32 = 0x000A_0700;
pub const DYLD_MACOSX_VERSION_10_8: u32 = 0x000A_0800;
pub const DYLD_MACOSX_VERSION_10_9: u32 = 0x000A_0900;
pub const DYLD_MACOSX_VERSION_10_10: u32 = 0x000A_0A00;
pub const DYLD_MACOSX_VERSION_10_11: u32 = 0x000A_0B00;
pub const DYLD_MACOSX_VERSION_10_12: u32 = 0x000A_0C00;
pub const DYLD_MACOSX_VERSION_10_13: u32 = 0x000A_0D00;

// Dyld iOS SDK version constants
pub const DYLD_IOS_VERSION_2_0: u32 = 0x0002_0000;
pub const DYLD_IOS_VERSION_2_1: u32 = 0x0002_0100;
pub const DYLD_IOS_VERSION_2_2: u32 = 0x0002_0200;
pub const DYLD_IOS_VERSION_3_0: u32 = 0x0003_0000;
pub const DYLD_IOS_VERSION_3_1: u32 = 0x0003_0100;
pub const DYLD_IOS_VERSION_3_2: u32 = 0x0003_0200;
pub const DYLD_IOS_VERSION_4_0: u32 = 0x0004_0000;
pub const DYLD_IOS_VERSION_4_1: u32 = 0x0004_0100;
pub const DYLD_IOS_VERSION_4_2: u32 = 0x0004_0200;
pub const DYLD_IOS_VERSION_4_3: u32 = 0x0004_0300;
pub const DYLD_IOS_VERSION_5_0: u32 = 0x0005_0000;
pub const DYLD_IOS_VERSION_5_1: u32 = 0x0005_0100;
pub const DYLD_IOS_VERSION_6_0: u32 = 0x0006_0000;
pub const DYLD_IOS_VERSION_6_1: u32 = 0x0006_0100;
pub const DYLD_IOS_VERSION_7_0: u32 = 0x0007_0000;
pub const DYLD_IOS_VERSION_7_1: u32 = 0x0007_0100;
pub const DYLD_IOS_VERSION_8_0: u32 = 0x0008_0000;
pub const DYLD_IOS_VERSION_9_0: u32 = 0x0009_0000;
pub const DYLD_IOS_VERSION_10_0: u32 = 0x000A_0000;
pub const DYLD_IOS_VERSION_11_0: u32 = 0x000B_0000;

// Section type & attribute masks
pub const SECTION_TYPE: u32 = 0x0000_00ff;
pub const SECTION_ATTRIBUTES: u32 = 0xffff_ff00;

// Section types
pub const S_REGULAR: u32 = 0x0;
pub const S_ZEROFILL: u32 = 0x1;
pub const S_CSTRING_LITERALS: u32 = 0x2;
pub const S_4BYTE_LITERALS: u32 = 0x3;
pub const S_8BYTE_LITERALS: u32 = 0x4;
pub const S_LITERAL_POINTERS: u32 = 0x5;
pub const S_NON_LAZY_SYMBOL_POINTERS: u32 = 0x6;
pub const S_LAZY_SYMBOL_POINTERS: u32 = 0x7;
pub const S_SYMBOL_STUBS: u32 = 0x8;
pub const S_MOD_INIT_FUNC_POINTERS: u32 = 0x9;
pub const S_MOD_TERM_FUNC_POINTERS: u32 = 0xa;
pub const S_COALESCED: u32 = 0xb;
pub const S_GB_ZEROFILL: u32 = 0xc;
pub const S_INTERPOSING: u32 = 0xd;
pub const S_16BYTE_LITERALS: u32 = 0xe;
pub const S_DTRACE_DOF: u32 = 0xf;
pub const S_LAZY_DYLIB_SYMBOL_POINTERS: u32 = 0x10;
pub const S_THREAD_LOCAL_REGULAR: u32 = 0x11;
pub const S_THREAD_LOCAL_ZEROFILL: u32 = 0x12;
pub const S_THREAD_LOCAL_VARIABLES: u32 = 0x13;
pub const S_THREAD_LOCAL_VARIABLE_POINTERS: u32 = 0x14;
pub const S_THREAD_LOCAL_INIT_FUNCTION_POINTERS: u32 = 0x15;
pub const S_INIT_FUNC_OFFSETS: u32 = 0x16;

// Section attributes
pub const SECTION_ATTRIBUTES_USR: u32 = 0xff00_0000;
pub const S_ATTR_PURE_INSTRUCTIONS: u32 = 0x8000_0000;
pub const S_ATTR_NO_TOC: u32 = 0x4000_0000;
pub const S_ATTR_STRIP_STATIC_SYMS: u32 = 0x2000_0000;
pub const S_ATTR_NO_DEAD_STRIP: u32 = 0x1000_0000;
pub const S_ATTR_LIVE_SUPPORT: u32 = 0x0800_0000;
pub const S_ATTR_SELF_MODIFYING_CODE: u32 = 0x0400_0000;
pub const S_ATTR_DEBUG: u32 = 0x0200_0000;
pub const SECTION_ATTRIBUTES_SYS: u32 = 0x00ff_ff00;
pub const S_ATTR_SOME_INSTRUCTIONS: u32 = 0x0000_0400;
pub const S_ATTR_EXT_RELOC: u32 = 0x0000_0200;
pub const S_ATTR_LOC_RELOC: u32 = 0x0000_0100;

// Indirect symbol table special values
pub const INDIRECT_SYMBOL_LOCAL: u32 = 0x8000_0000;
pub const INDIRECT_SYMBOL_ABS: u32 = 0x4000_0000;

// Segment flags (SG_*)
pub const SG_HIGHVM: u32 = 0x1;
pub const SG_FVMLIB: u32 = 0x2;
pub const SG_NORELOC: u32 = 0x4;
pub const SG_PROTECTED_VERSION_1: u32 = 0x8;
pub const SG_READ_ONLY: u32 = 0x10;

// Well-known segment & section names
pub const SEG_PAGEZERO: []const u8 = "__PAGEZERO";
pub const SEG_TEXT: []const u8 = "__TEXT";
pub const SECT_TEXT: []const u8 = "__text";
pub const SECT_FVMLIB_INIT0: []const u8 = "__fvmlib_init0";
pub const SECT_FVMLIB_INIT1: []const u8 = "__fvmlib_init1";
pub const SEG_DATA: []const u8 = "__DATA";
pub const SECT_DATA: []const u8 = "__data";
pub const SECT_BSS: []const u8 = "__bss";
pub const SECT_COMMON: []const u8 = "__common";
pub const SEG_OBJC: []const u8 = "__OBJC";
pub const SECT_OBJC_SYMBOLS: []const u8 = "__symbol_table";
pub const SECT_OBJC_MODULES: []const u8 = "__module_info";
pub const SECT_OBJC_STRINGS: []const u8 = "__selector_strs";
pub const SECT_OBJC_REFS: []const u8 = "__selector_refs";
pub const SEG_ICON: []const u8 = "__ICON";
pub const SECT_ICON_HEADER: []const u8 = "__header";
pub const SECT_ICON_TIFF: []const u8 = "__tiff";
pub const SEG_LINKEDIT: []const u8 = "__LINKEDIT";
pub const SEG_UNIXSTACK: []const u8 = "__UNIXSTACK";
pub const SEG_IMPORT: []const u8 = "__IMPORT";

// VM protection flags
pub const VM_PROT_NONE: u32 = 0x00;
pub const VM_PROT_READ: u32 = 0x01;
pub const VM_PROT_WRITE: u32 = 0x02;
pub const VM_PROT_EXECUTE: u32 = 0x04;
pub const VM_PROT_DEFAULT: u32 = VM_PROT_READ | VM_PROT_WRITE;
pub const VM_PROT_ALL: u32 = VM_PROT_READ | VM_PROT_WRITE | VM_PROT_EXECUTE;

// Build version platforms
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
pub const PLATFORM_VISIONOS: u32 = 11;
pub const PLATFORM_VISIONOSSIMULATOR: u32 = 12;

// Build version tools
pub const TOOL_CLANG: u32 = 1;
pub const TOOL_SWIFT: u32 = 2;
pub const TOOL_LD: u32 = 3;
pub const TOOL_LLD: u32 = 4;

// Data-in-code entry kinds
pub const DICE_KIND_DATA: u16 = 0x0001;
pub const DICE_KIND_JUMP_TABLE8: u16 = 0x0002;
pub const DICE_KIND_JUMP_TABLE16: u16 = 0x0003;
pub const DICE_KIND_JUMP_TABLE32: u16 = 0x0004;
pub const DICE_KIND_ABS_JUMP_TABLE32: u16 = 0x0005;

pub fn platformToStr(platform: u32): []const u8 {
    switch (platform) {
        PLATFORM_MACOS => return "MACOS",
        PLATFORM_IOS => return "IOS",
        PLATFORM_TVOS => return "TVOS",
        PLATFORM_WATCHOS => return "WATCHOS",
        PLATFORM_BRIDGEOS => return "BRIDGEOS",
        PLATFORM_MACCATALYST => return "MACCATALYST",
        PLATFORM_IOSSIMULATOR => return "IOSSIMULATOR",
        PLATFORM_TVOSSIMULATOR => return "TVOSSIMULATOR",
        PLATFORM_WATCHOSSIMULATOR => return "WATCHOSSIMULATOR",
        PLATFORM_DRIVERKIT => return "DRIVERKIT",
        PLATFORM_VISIONOS => return "VISIONOS",
        PLATFORM_VISIONOSSIMULATOR => return "VISIONOSSIMULATOR",
        else => return "UNKNOWN_PLATFORM",
    }
}

pub fn sectionTypeToStr(flags: u32): []const u8 {
    switch (flags & SECTION_TYPE) {
        S_REGULAR => return "S_REGULAR",
        S_ZEROFILL => return "S_ZEROFILL",
        S_CSTRING_LITERALS => return "S_CSTRING_LITERALS",
        S_4BYTE_LITERALS => return "S_4BYTE_LITERALS",
        S_8BYTE_LITERALS => return "S_8BYTE_LITERALS",
        S_LITERAL_POINTERS => return "S_LITERAL_POINTERS",
        S_NON_LAZY_SYMBOL_POINTERS => return "S_NON_LAZY_SYMBOL_POINTERS",
        S_LAZY_SYMBOL_POINTERS => return "S_LAZY_SYMBOL_POINTERS",
        S_SYMBOL_STUBS => return "S_SYMBOL_STUBS",
        S_MOD_INIT_FUNC_POINTERS => return "S_MOD_INIT_FUNC_POINTERS",
        S_MOD_TERM_FUNC_POINTERS => return "S_MOD_TERM_FUNC_POINTERS",
        S_COALESCED => return "S_COALESCED",
        S_GB_ZEROFILL => return "S_GB_ZEROFILL",
        S_INTERPOSING => return "S_INTERPOSING",
        S_16BYTE_LITERALS => return "S_16BYTE_LITERALS",
        S_DTRACE_DOF => return "S_DTRACE_DOF",
        S_LAZY_DYLIB_SYMBOL_POINTERS => return "S_LAZY_DYLIB_SYMBOL_POINTERS",
        S_THREAD_LOCAL_REGULAR => return "S_THREAD_LOCAL_REGULAR",
        S_THREAD_LOCAL_ZEROFILL => return "S_THREAD_LOCAL_ZEROFILL",
        S_THREAD_LOCAL_VARIABLES => return "S_THREAD_LOCAL_VARIABLES",
        S_THREAD_LOCAL_VARIABLE_POINTERS => return "S_THREAD_LOCAL_VARIABLE_POINTERS",
        S_THREAD_LOCAL_INIT_FUNCTION_POINTERS => return "S_THREAD_LOCAL_INIT_FUNCTION_POINTERS",
        S_INIT_FUNC_OFFSETS => return "S_INIT_FUNC_OFFSETS",
        else => return "UNKNOWN_SECTION_TYPE",
    }
}
