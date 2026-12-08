// goblin/src/pe/constants_ext.cp — Extended WinNT PE/COFF Constants and Relocations

// Legacy DOS / OS2 / VXD Signatures
pub const IMAGE_OS2_SIGNATURE: u16 = 0x454e; // "NE"
pub const IMAGE_OS2_SIGNATURE_LE: u16 = 0x454c; // "LE"
pub const IMAGE_VXD_SIGNATURE: u16 = 0x454c; // "LE"

// Optional Header Magic Aliases
pub const IMAGE_NT_OPTIONAL_HDR32_MAGIC: u16 = 0x010b;
pub const IMAGE_NT_OPTIONAL_HDR64_MAGIC: u16 = 0x020b;
pub const IMAGE_ROM_OPTIONAL_HDR_MAGIC: u16 = 0x0107;

// SH3 / SH4 / SH5 COFF Relocation Types
pub const IMAGE_REL_SH3_ABSOLUTE: u16 = 0x0000;
pub const IMAGE_REL_SH3_DIRECT16: u16 = 0x0001;
pub const IMAGE_REL_SH3_DIRECT32: u16 = 0x0002;
pub const IMAGE_REL_SH3_DIRECT8: u16 = 0x0003;
pub const IMAGE_REL_SH3_DIRECT8_WORD: u16 = 0x0004;
pub const IMAGE_REL_SH3_DIRECT8_LONG: u16 = 0x0005;
pub const IMAGE_REL_SH3_DIRECT4: u16 = 0x0006;
pub const IMAGE_REL_SH3_DIRECT4_WORD: u16 = 0x0007;
pub const IMAGE_REL_SH3_DIRECT4_LONG: u16 = 0x0008;
pub const IMAGE_REL_SH3_PCREL8_WORD: u16 = 0x0009;
pub const IMAGE_REL_SH3_PCREL8_LONG: u16 = 0x000A;
pub const IMAGE_REL_SH3_PCREL12_WORD: u16 = 0x000B;
pub const IMAGE_REL_SH3_STARTOF_SECTION: u16 = 0x000C;
pub const IMAGE_REL_SH3_SIZEOF_SECTION: u16 = 0x000D;
pub const IMAGE_REL_SH3_SECTION: u16 = 0x000E;
pub const IMAGE_REL_SH3_SECREL: u16 = 0x000F;
pub const IMAGE_REL_SH3_DIRECT32_NB: u16 = 0x0010;
pub const IMAGE_REL_SH3_GPREL4_LONG: u16 = 0x0011;
pub const IMAGE_REL_SH3_TOKEN: u16 = 0x0012;
pub const IMAGE_REL_SHM_PCRELPT: u16 = 0x0013;
pub const IMAGE_REL_SHM_REFLO: u16 = 0x0014;
pub const IMAGE_REL_SHM_REFHALF: u16 = 0x0015;
pub const IMAGE_REL_SHM_RELLO: u16 = 0x0016;
pub const IMAGE_REL_SHM_RELHALF: u16 = 0x0017;
pub const IMAGE_REL_SHM_PAIR: u16 = 0x0018;

// IA64 (Itanium) COFF Relocation Types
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
pub const IMAGE_REL_IA64_PCREL60X: u16 = 0x0015;
pub const IMAGE_REL_IA64_PCREL60B: u16 = 0x0016;
pub const IMAGE_REL_IA64_PCREL60F: u16 = 0x0017;
pub const IMAGE_REL_IA64_PCREL60I: u16 = 0x0018;
pub const IMAGE_REL_IA64_PCREL60M: u16 = 0x0019;
pub const IMAGE_REL_IA64_IMMGPREL64: u16 = 0x001A;
pub const IMAGE_REL_IA64_TOKEN: u16 = 0x001B;
pub const IMAGE_REL_IA64_GPREL32: u16 = 0x001C;
pub const IMAGE_REL_IA64_ADDEND: u16 = 0x001F;

// EBC (EFI Byte Code) COFF Relocation Types
pub const IMAGE_REL_EBC_ABSOLUTE: u16 = 0x0000;
pub const IMAGE_REL_EBC_ADDR32NB: u16 = 0x0001;
pub const IMAGE_REL_EBC_REL32: u16 = 0x0002;
pub const IMAGE_REL_EBC_SECTION: u16 = 0x0003;
pub const IMAGE_REL_EBC_SECREL: u16 = 0x0004;

// M32R COFF Relocation Types
pub const IMAGE_REL_M32R_ABSOLUTE: u16 = 0x0000;
pub const IMAGE_REL_M32R_ADDR32: u16 = 0x0001;
pub const IMAGE_REL_M32R_ADDR32NB: u16 = 0x0002;
pub const IMAGE_REL_M32R_ADDR24: u16 = 0x0003;
pub const IMAGE_REL_M32R_GPREL16: u16 = 0x0004;
pub const IMAGE_REL_M32R_PCREL24: u16 = 0x0005;
pub const IMAGE_REL_M32R_PCREL16: u16 = 0x0006;
pub const IMAGE_REL_M32R_PCREL8: u16 = 0x0007;
pub const IMAGE_REL_M32R_REFHALF: u16 = 0x0008;
pub const IMAGE_REL_M32R_REFHI: u16 = 0x0009;
pub const IMAGE_REL_M32R_REFLO: u16 = 0x000A;
pub const IMAGE_REL_M32R_PAIR: u16 = 0x000B;
pub const IMAGE_REL_M32R_SECTION: u16 = 0x000C;
pub const IMAGE_REL_M32R_SECREL: u16 = 0x000D;
pub const IMAGE_REL_M32R_TOKEN: u16 = 0x000E;

// PE Data Directory Names
pub fn dataDirectoryName(index: usize): []const u8 {
    switch (index) {
        0 => return "EXPORT_TABLE",
        1 => return "IMPORT_TABLE",
        2 => return "RESOURCE_TABLE",
        3 => return "EXCEPTION_TABLE",
        4 => return "CERTIFICATE_TABLE",
        5 => return "BASE_RELOCATION_TABLE",
        6 => return "DEBUG_TABLE",
        7 => return "ARCHITECTURE",
        8 => return "GLOBAL_PTR",
        9 => return "TLS_TABLE",
        10 => return "LOAD_CONFIG_TABLE",
        11 => return "BOUND_IMPORT_TABLE",
        12 => return "IAT",
        13 => return "DELAY_IMPORT_DESCRIPTOR",
        14 => return "CLR_RUNTIME_HEADER",
        15 => return "RESERVED",
        else => return "UNKNOWN_DIRECTORY",
    }
}

/// Formats section RWX permissions into a 3-character string (e.g. `"r-x"`, `"rw-"`).
pub fn sectionPermStr(characteristics: u32, buf: *[3]u8): []const u8 {
    buf.*[0] = if ((characteristics & 0x4000_0000) != 0) 'r' else '-';
    buf.*[1] = if ((characteristics & 0x8000_0000) != 0) 'w' else '-';
    buf.*[2] = if ((characteristics & 0x2000_0000) != 0) 'x' else '-';
    return buf.*[0..3];
}
