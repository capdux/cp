// goblin/src/pe/dll_characteristic.cp — PE Optional Header DLL Characteristics flags

/// Image can handle a high entropy 64-bit virtual address space.
pub const IMAGE_DLLCHARACTERISTICS_HIGH_ENTROPY_VA: u16 = 0x0020;
/// DLL can be relocated at load time (ASLR).
pub const IMAGE_DLLCHARACTERISTICS_DYNAMIC_BASE: u16 = 0x0040;
/// Code Integrity checks are enforced.
pub const IMAGE_DLLCHARACTERISTICS_FORCE_INTEGRITY: u16 = 0x0080;
/// Image is NX compatible (DEP).
pub const IMAGE_DLLCHARACTERISTICS_NX_COMPAT: u16 = 0x0100;
/// Isolation aware, but do not isolate the image.
pub const IMAGE_DLLCHARACTERISTICS_NO_ISOLATION: u16 = 0x0200;
/// Does not use structured exception (SE) handling.
pub const IMAGE_DLLCHARACTERISTICS_NO_SEH: u16 = 0x0400;
/// Do not bind the image.
pub const IMAGE_DLLCHARACTERISTICS_NO_BIND: u16 = 0x0800;
/// Image must execute in an AppContainer.
pub const IMAGE_DLLCHARACTERISTICS_APPCONTAINER: u16 = 0x1000;
/// A WDM driver.
pub const IMAGE_DLLCHARACTERISTICS_WDM_DRIVER: u16 = 0x2000;
/// Image supports Control Flow Guard.
pub const IMAGE_DLLCHARACTERISTICS_GUARD_CF: u16 = 0x4000;
/// Terminal Server aware.
pub const IMAGE_DLLCHARACTERISTICS_TERMINAL_SERVER_AWARE: u16 = 0x8000;

pub fn hasAslr(dll_chars: u16): bool {
    return (dll_chars & IMAGE_DLLCHARACTERISTICS_DYNAMIC_BASE) != 0;
}

pub fn hasHighEntropyVa(dll_chars: u16): bool {
    return (dll_chars & IMAGE_DLLCHARACTERISTICS_HIGH_ENTROPY_VA) != 0;
}

pub fn hasNxCompat(dll_chars: u16): bool {
    return (dll_chars & IMAGE_DLLCHARACTERISTICS_NX_COMPAT) != 0;
}

pub fn hasGuardCf(dll_chars: u16): bool {
    return (dll_chars & IMAGE_DLLCHARACTERISTICS_GUARD_CF) != 0;
}

pub fn dllCharacteristicToStr(flag: u16): []const u8 {
    switch (flag) {
        IMAGE_DLLCHARACTERISTICS_HIGH_ENTROPY_VA => return "IMAGE_DLLCHARACTERISTICS_HIGH_ENTROPY_VA",
        IMAGE_DLLCHARACTERISTICS_DYNAMIC_BASE => return "IMAGE_DLLCHARACTERISTICS_DYNAMIC_BASE",
        IMAGE_DLLCHARACTERISTICS_FORCE_INTEGRITY => return "IMAGE_DLLCHARACTERISTICS_FORCE_INTEGRITY",
        IMAGE_DLLCHARACTERISTICS_NX_COMPAT => return "IMAGE_DLLCHARACTERISTICS_NX_COMPAT",
        IMAGE_DLLCHARACTERISTICS_NO_ISOLATION => return "IMAGE_DLLCHARACTERISTICS_NO_ISOLATION",
        IMAGE_DLLCHARACTERISTICS_NO_SEH => return "IMAGE_DLLCHARACTERISTICS_NO_SEH",
        IMAGE_DLLCHARACTERISTICS_NO_BIND => return "IMAGE_DLLCHARACTERISTICS_NO_BIND",
        IMAGE_DLLCHARACTERISTICS_APPCONTAINER => return "IMAGE_DLLCHARACTERISTICS_APPCONTAINER",
        IMAGE_DLLCHARACTERISTICS_WDM_DRIVER => return "IMAGE_DLLCHARACTERISTICS_WDM_DRIVER",
        IMAGE_DLLCHARACTERISTICS_GUARD_CF => return "IMAGE_DLLCHARACTERISTICS_GUARD_CF",
        IMAGE_DLLCHARACTERISTICS_TERMINAL_SERVER_AWARE => return "IMAGE_DLLCHARACTERISTICS_TERMINAL_SERVER_AWARE",
        else => return "UNKNOWN_DLL_CHARACTERISTIC",
    }
}
