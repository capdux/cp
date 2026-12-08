// goblin/src/pe/characteristic.cp — PE/COFF Image File Characteristics flags

/// Image only, Windows CE, and Microsoft Windows NT and later. Relocation information was stripped.
pub const IMAGE_FILE_RELOCS_STRIPPED: u16 = 0x0001;
/// Image only. Indicates that the image file is valid and can be run.
pub const IMAGE_FILE_EXECUTABLE_IMAGE: u16 = 0x0002;
/// COFF line numbers have been removed. (Deprecated)
pub const IMAGE_FILE_LINE_NUMS_STRIPPED: u16 = 0x0004;
/// COFF symbol table entries for local symbols have been removed. (Deprecated)
pub const IMAGE_FILE_LOCAL_SYMS_STRIPPED: u16 = 0x0008;
/// Obsolete. Aggressively trim working set.
pub const IMAGE_FILE_AGGRESSIVE_WS_TRIM: u16 = 0x0010;
/// Application can handle > 2-GB addresses.
pub const IMAGE_FILE_LARGE_ADDRESS_AWARE: u16 = 0x0020;
/// Little endian: the least significant bit precedes the most significant bit. (Deprecated)
pub const IMAGE_FILE_BYTES_REVERSED_LO: u16 = 0x0080;
/// Machine is based on a 32-bit-word architecture.
pub const IMAGE_FILE_32BIT_MACHINE: u16 = 0x0100;
/// Debugging information is removed from the image file.
pub const IMAGE_FILE_DEBUG_STRIPPED: u16 = 0x0200;
/// If the image is on removable media, fully load it and copy it to the swap file.
pub const IMAGE_FILE_REMOVABLE_RUN_FROM_SWAP: u16 = 0x0400;
/// If the image is on network media, fully load it and copy it to the swap file.
pub const IMAGE_FILE_NET_RUN_FROM_SWAP: u16 = 0x0800;
/// The image file is a system file, not a user program.
pub const IMAGE_FILE_SYSTEM: u16 = 0x1000;
/// The image file is a dynamic-link library (DLL).
pub const IMAGE_FILE_DLL: u16 = 0x2000;
/// The file should be run only on a uniprocessor machine.
pub const IMAGE_FILE_UP_SYSTEM_ONLY: u16 = 0x4000;
/// Big endian: the MSB precedes the LSB in memory. (Deprecated)
pub const IMAGE_FILE_BYTES_REVERSED_HI: u16 = 0x8000;

pub fn isDll(characteristics: u16): bool {
    return (characteristics & IMAGE_FILE_DLL) != 0;
}

pub fn isExe(characteristics: u16): bool {
    return (characteristics & IMAGE_FILE_EXECUTABLE_IMAGE) != 0 and !isDll(characteristics);
}

pub fn isLargeAddressAware(characteristics: u16): bool {
    return (characteristics & IMAGE_FILE_LARGE_ADDRESS_AWARE) != 0;
}

pub fn is32BitMachine(characteristics: u16): bool {
    return (characteristics & IMAGE_FILE_32BIT_MACHINE) != 0;
}

pub fn isDebugStripped(characteristics: u16): bool {
    return (characteristics & IMAGE_FILE_DEBUG_STRIPPED) != 0;
}

pub fn isRelocsStripped(characteristics: u16): bool {
    return (characteristics & IMAGE_FILE_RELOCS_STRIPPED) != 0;
}

pub fn isSystem(characteristics: u16): bool {
    return (characteristics & IMAGE_FILE_SYSTEM) != 0;
}

pub fn characteristicToStr(flag: u16): []const u8 {
    switch (flag) {
        IMAGE_FILE_RELOCS_STRIPPED => return "IMAGE_FILE_RELOCS_STRIPPED",
        IMAGE_FILE_EXECUTABLE_IMAGE => return "IMAGE_FILE_EXECUTABLE_IMAGE",
        IMAGE_FILE_LINE_NUMS_STRIPPED => return "IMAGE_FILE_LINE_NUMS_STRIPPED",
        IMAGE_FILE_LOCAL_SYMS_STRIPPED => return "IMAGE_FILE_LOCAL_SYMS_STRIPPED",
        IMAGE_FILE_AGGRESSIVE_WS_TRIM => return "IMAGE_FILE_AGGRESSIVE_WS_TRIM",
        IMAGE_FILE_LARGE_ADDRESS_AWARE => return "IMAGE_FILE_LARGE_ADDRESS_AWARE",
        IMAGE_FILE_BYTES_REVERSED_LO => return "IMAGE_FILE_BYTES_REVERSED_LO",
        IMAGE_FILE_32BIT_MACHINE => return "IMAGE_FILE_32BIT_MACHINE",
        IMAGE_FILE_DEBUG_STRIPPED => return "IMAGE_FILE_DEBUG_STRIPPED",
        IMAGE_FILE_REMOVABLE_RUN_FROM_SWAP => return "IMAGE_FILE_REMOVABLE_RUN_FROM_SWAP",
        IMAGE_FILE_NET_RUN_FROM_SWAP => return "IMAGE_FILE_NET_RUN_FROM_SWAP",
        IMAGE_FILE_SYSTEM => return "IMAGE_FILE_SYSTEM",
        IMAGE_FILE_DLL => return "IMAGE_FILE_DLL",
        IMAGE_FILE_UP_SYSTEM_ONLY => return "IMAGE_FILE_UP_SYSTEM_ONLY",
        IMAGE_FILE_BYTES_REVERSED_HI => return "IMAGE_FILE_BYTES_REVERSED_HI",
        else => return "UNKNOWN_CHARACTERISTIC",
    }
}
