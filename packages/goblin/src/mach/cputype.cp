// goblin/src/mach/cputype.cp — Mach-O CPU types, subtypes, and architecture name mapping

import { bytesEqual } from "../container.cp";

pub type CpuType = u32;
pub type CpuSubType = u32;

/// Mask for CPU feature flags
pub const CPU_SUBTYPE_MASK: u32 = 0xff00_0000;
/// Mask for architecture bits
pub const CPU_ARCH_MASK: CpuType = 0xff00_0000;
/// Mask for 64-bit ABI
pub const CPU_ARCH_ABI64: CpuType = 0x0100_0000;
/// Mask for ILP32 ABI on 64-bit hardware
pub const CPU_ARCH_ABI64_32: CpuType = 0x0200_0000;

// CPU Types
pub const CPU_TYPE_ANY: CpuType = 0xffff_ffff;
pub const CPU_TYPE_VAX: CpuType = 1;
pub const CPU_TYPE_MC680X0: CpuType = 6;
pub const CPU_TYPE_X86: CpuType = 7;
pub const CPU_TYPE_I386: CpuType = CPU_TYPE_X86;
pub const CPU_TYPE_X86_64: CpuType = CPU_TYPE_X86 | CPU_ARCH_ABI64;
pub const CPU_TYPE_MIPS: CpuType = 8;
pub const CPU_TYPE_MC98000: CpuType = 10;
pub const CPU_TYPE_HPPA: CpuType = 11;
pub const CPU_TYPE_ARM: CpuType = 12;
pub const CPU_TYPE_ARM64: CpuType = CPU_TYPE_ARM | CPU_ARCH_ABI64;
pub const CPU_TYPE_ARM64_32: CpuType = CPU_TYPE_ARM | CPU_ARCH_ABI64_32;
pub const CPU_TYPE_MC88000: CpuType = 13;
pub const CPU_TYPE_SPARC: CpuType = 14;
pub const CPU_TYPE_I860: CpuType = 15;
pub const CPU_TYPE_ALPHA: CpuType = 16;
pub const CPU_TYPE_POWERPC: CpuType = 18;
pub const CPU_TYPE_POWERPC64: CpuType = CPU_TYPE_POWERPC | CPU_ARCH_ABI64;

// CPU Subtypes
pub const CPU_SUBTYPE_MULTIPLE: CpuSubType = 0xffff_ffff;
pub const CPU_SUBTYPE_LITTLE_ENDIAN: CpuSubType = 0;
pub const CPU_SUBTYPE_BIG_ENDIAN: CpuSubType = 1;
pub const CPU_SUBTYPE_VAX_ALL: CpuSubType = 0;
pub const CPU_SUBTYPE_VAX780: CpuSubType = 1;
pub const CPU_SUBTYPE_VAX785: CpuSubType = 2;
pub const CPU_SUBTYPE_VAX750: CpuSubType = 3;
pub const CPU_SUBTYPE_VAX730: CpuSubType = 4;
pub const CPU_SUBTYPE_UVAXI: CpuSubType = 5;
pub const CPU_SUBTYPE_UVAXII: CpuSubType = 6;
pub const CPU_SUBTYPE_VAX8200: CpuSubType = 7;
pub const CPU_SUBTYPE_VAX8500: CpuSubType = 8;
pub const CPU_SUBTYPE_VAX8600: CpuSubType = 9;
pub const CPU_SUBTYPE_VAX8650: CpuSubType = 10;
pub const CPU_SUBTYPE_VAX8800: CpuSubType = 11;
pub const CPU_SUBTYPE_UVAXIII: CpuSubType = 12;
pub const CPU_SUBTYPE_MC680X0_ALL: CpuSubType = 1;
pub const CPU_SUBTYPE_MC68030: CpuSubType = 1;
pub const CPU_SUBTYPE_MC68040: CpuSubType = 2;
pub const CPU_SUBTYPE_MC68030_ONLY: CpuSubType = 3;

pub const CPU_SUBTYPE_I386_ALL: CpuSubType = 3 + (0 << 4);
pub const CPU_SUBTYPE_386: CpuSubType = 3 + (0 << 4);
pub const CPU_SUBTYPE_486: CpuSubType = 4 + (0 << 4);
pub const CPU_SUBTYPE_486SX: CpuSubType = 4 + (8 << 4);
pub const CPU_SUBTYPE_586: CpuSubType = 5 + (0 << 4);
pub const CPU_SUBTYPE_PENT: CpuSubType = 5 + (0 << 4);
pub const CPU_SUBTYPE_PENTPRO: CpuSubType = 6 + (1 << 4);
pub const CPU_SUBTYPE_PENTII_M3: CpuSubType = 6 + (3 << 4);
pub const CPU_SUBTYPE_PENTII_M5: CpuSubType = 6 + (5 << 4);
pub const CPU_SUBTYPE_CELERON: CpuSubType = 7 + (6 << 4);
pub const CPU_SUBTYPE_CELERON_MOBILE: CpuSubType = 7 + (7 << 4);
pub const CPU_SUBTYPE_PENTIUM_3: CpuSubType = 8 + (0 << 4);
pub const CPU_SUBTYPE_PENTIUM_3_M: CpuSubType = 8 + (1 << 4);
pub const CPU_SUBTYPE_PENTIUM_3_XEON: CpuSubType = 8 + (2 << 4);
pub const CPU_SUBTYPE_PENTIUM_M: CpuSubType = 9 + (0 << 4);
pub const CPU_SUBTYPE_PENTIUM_4: CpuSubType = 10 + (0 << 4);
pub const CPU_SUBTYPE_PENTIUM_4_M: CpuSubType = 10 + (1 << 4);
pub const CPU_SUBTYPE_ITANIUM: CpuSubType = 11 + (0 << 4);
pub const CPU_SUBTYPE_ITANIUM_2: CpuSubType = 11 + (1 << 4);
pub const CPU_SUBTYPE_XEON: CpuSubType = 12 + (0 << 4);
pub const CPU_SUBTYPE_XEON_MP: CpuSubType = 12 + (1 << 4);
pub const CPU_SUBTYPE_INTEL_FAMILY_MAX: CpuSubType = 15;
pub const CPU_SUBTYPE_INTEL_MODEL_ALL: CpuSubType = 0;

pub const CPU_SUBTYPE_X86_ALL: CpuSubType = 3;
pub const CPU_SUBTYPE_X86_64_ALL: CpuSubType = 3;
pub const CPU_SUBTYPE_X86_ARCH1: CpuSubType = 4;
pub const CPU_SUBTYPE_X86_64_H: CpuSubType = 8;

pub const CPU_SUBTYPE_MIPS_ALL: CpuSubType = 0;
pub const CPU_SUBTYPE_MIPS_R2300: CpuSubType = 1;
pub const CPU_SUBTYPE_MIPS_R2600: CpuSubType = 2;
pub const CPU_SUBTYPE_MIPS_R2800: CpuSubType = 3;
pub const CPU_SUBTYPE_MIPS_R2000A: CpuSubType = 4;
pub const CPU_SUBTYPE_MIPS_R2000: CpuSubType = 5;
pub const CPU_SUBTYPE_MIPS_R3000A: CpuSubType = 6;
pub const CPU_SUBTYPE_MIPS_R3000: CpuSubType = 7;

pub const CPU_SUBTYPE_MC98000_ALL: CpuSubType = 0;
pub const CPU_SUBTYPE_MC98601: CpuSubType = 1;
pub const CPU_SUBTYPE_HPPA_ALL: CpuSubType = 0;
pub const CPU_SUBTYPE_HPPA_7100: CpuSubType = 0;
pub const CPU_SUBTYPE_HPPA_7100LC: CpuSubType = 1;
pub const CPU_SUBTYPE_MC88000_ALL: CpuSubType = 0;
pub const CPU_SUBTYPE_MC88100: CpuSubType = 1;
pub const CPU_SUBTYPE_MC88110: CpuSubType = 2;
pub const CPU_SUBTYPE_SPARC_ALL: CpuSubType = 0;
pub const CPU_SUBTYPE_I860_ALL: CpuSubType = 0;
pub const CPU_SUBTYPE_I860_860: CpuSubType = 1;

pub const CPU_SUBTYPE_POWERPC_ALL: CpuSubType = 0;
pub const CPU_SUBTYPE_POWERPC_601: CpuSubType = 1;
pub const CPU_SUBTYPE_POWERPC_602: CpuSubType = 2;
pub const CPU_SUBTYPE_POWERPC_603: CpuSubType = 3;
pub const CPU_SUBTYPE_POWERPC_603E: CpuSubType = 4;
pub const CPU_SUBTYPE_POWERPC_603EV: CpuSubType = 5;
pub const CPU_SUBTYPE_POWERPC_604: CpuSubType = 6;
pub const CPU_SUBTYPE_POWERPC_604E: CpuSubType = 7;
pub const CPU_SUBTYPE_POWERPC_620: CpuSubType = 8;
pub const CPU_SUBTYPE_POWERPC_750: CpuSubType = 9;
pub const CPU_SUBTYPE_POWERPC_7400: CpuSubType = 10;
pub const CPU_SUBTYPE_POWERPC_7450: CpuSubType = 11;
pub const CPU_SUBTYPE_POWERPC_970: CpuSubType = 100;

pub const CPU_SUBTYPE_ARM_ALL: CpuSubType = 0;
pub const CPU_SUBTYPE_ARM_V4T: CpuSubType = 5;
pub const CPU_SUBTYPE_ARM_V6: CpuSubType = 6;
pub const CPU_SUBTYPE_ARM_V5TEJ: CpuSubType = 7;
pub const CPU_SUBTYPE_ARM_XSCALE: CpuSubType = 8;
pub const CPU_SUBTYPE_ARM_V7: CpuSubType = 9;
pub const CPU_SUBTYPE_ARM_V7F: CpuSubType = 10;
pub const CPU_SUBTYPE_ARM_V7S: CpuSubType = 11;
pub const CPU_SUBTYPE_ARM_V7K: CpuSubType = 12;
pub const CPU_SUBTYPE_ARM_V8: CpuSubType = 13;
pub const CPU_SUBTYPE_ARM_V6M: CpuSubType = 14;
pub const CPU_SUBTYPE_ARM_V7M: CpuSubType = 15;
pub const CPU_SUBTYPE_ARM_V7EM: CpuSubType = 16;

pub const CPU_SUBTYPE_ARM64_ALL: CpuSubType = 0;
pub const CPU_SUBTYPE_ARM64_V8: CpuSubType = 1;
pub const CPU_SUBTYPE_ARM64_E: CpuSubType = 2;
pub const CPU_SUBTYPE_ARM64_32_ALL: CpuSubType = 0;
pub const CPU_SUBTYPE_ARM64_32_V8: CpuSubType = 1;

pub struct CpuArchPair {
    pub cputype: CpuType;
    pub cpusubtype: CpuSubType;
}

pub fn getArchFromFlag(name: []const u8): CpuArchPair? {
    if (bytesEqual(name, "any")) return CpuArchPair{ cputype: CPU_TYPE_ANY, cpusubtype: CPU_SUBTYPE_MULTIPLE };
    if (bytesEqual(name, "little")) return CpuArchPair{ cputype: CPU_TYPE_ANY, cpusubtype: CPU_SUBTYPE_LITTLE_ENDIAN };
    if (bytesEqual(name, "big")) return CpuArchPair{ cputype: CPU_TYPE_ANY, cpusubtype: CPU_SUBTYPE_BIG_ENDIAN };
    if (bytesEqual(name, "ppc64")) return CpuArchPair{ cputype: CPU_TYPE_POWERPC64, cpusubtype: CPU_SUBTYPE_POWERPC_ALL };
    if (bytesEqual(name, "x86_64")) return CpuArchPair{ cputype: CPU_TYPE_X86_64, cpusubtype: CPU_SUBTYPE_X86_64_ALL };
    if (bytesEqual(name, "x86_64h")) return CpuArchPair{ cputype: CPU_TYPE_X86_64, cpusubtype: CPU_SUBTYPE_X86_64_H };
    if (bytesEqual(name, "arm64")) return CpuArchPair{ cputype: CPU_TYPE_ARM64, cpusubtype: CPU_SUBTYPE_ARM64_ALL };
    if (bytesEqual(name, "arm64v8")) return CpuArchPair{ cputype: CPU_TYPE_ARM64, cpusubtype: CPU_SUBTYPE_ARM64_V8 };
    if (bytesEqual(name, "arm64e")) return CpuArchPair{ cputype: CPU_TYPE_ARM64, cpusubtype: CPU_SUBTYPE_ARM64_E };
    if (bytesEqual(name, "arm64_32")) return CpuArchPair{ cputype: CPU_TYPE_ARM64_32, cpusubtype: CPU_SUBTYPE_ARM64_32_ALL };
    if (bytesEqual(name, "arm64_32_v8")) return CpuArchPair{ cputype: CPU_TYPE_ARM64_32, cpusubtype: CPU_SUBTYPE_ARM64_32_V8 };
    if (bytesEqual(name, "ppc970-64")) return CpuArchPair{ cputype: CPU_TYPE_POWERPC64, cpusubtype: CPU_SUBTYPE_POWERPC_970 };
    if (bytesEqual(name, "ppc")) return CpuArchPair{ cputype: CPU_TYPE_POWERPC, cpusubtype: CPU_SUBTYPE_POWERPC_ALL };
    if (bytesEqual(name, "i386") or bytesEqual(name, "x86")) return CpuArchPair{ cputype: CPU_TYPE_I386, cpusubtype: CPU_SUBTYPE_I386_ALL };
    if (bytesEqual(name, "i486")) return CpuArchPair{ cputype: CPU_TYPE_I386, cpusubtype: CPU_SUBTYPE_486 };
    if (bytesEqual(name, "i486SX")) return CpuArchPair{ cputype: CPU_TYPE_I386, cpusubtype: CPU_SUBTYPE_486SX };
    if (bytesEqual(name, "i586") or bytesEqual(name, "pentium")) return CpuArchPair{ cputype: CPU_TYPE_I386, cpusubtype: CPU_SUBTYPE_586 };
    if (bytesEqual(name, "i686") or bytesEqual(name, "pentpro")) return CpuArchPair{ cputype: CPU_TYPE_I386, cpusubtype: CPU_SUBTYPE_PENTPRO };
    if (bytesEqual(name, "pentIIm3")) return CpuArchPair{ cputype: CPU_TYPE_I386, cpusubtype: CPU_SUBTYPE_PENTII_M3 };
    if (bytesEqual(name, "pentIIm5")) return CpuArchPair{ cputype: CPU_TYPE_I386, cpusubtype: CPU_SUBTYPE_PENTII_M5 };
    if (bytesEqual(name, "pentium4")) return CpuArchPair{ cputype: CPU_TYPE_I386, cpusubtype: CPU_SUBTYPE_PENTIUM_4 };
    if (bytesEqual(name, "m68k")) return CpuArchPair{ cputype: CPU_TYPE_MC680X0, cpusubtype: CPU_SUBTYPE_MC680X0_ALL };
    if (bytesEqual(name, "m68030")) return CpuArchPair{ cputype: CPU_TYPE_MC680X0, cpusubtype: CPU_SUBTYPE_MC68030_ONLY };
    if (bytesEqual(name, "m68040")) return CpuArchPair{ cputype: CPU_TYPE_MC680X0, cpusubtype: CPU_SUBTYPE_MC68040 };
    if (bytesEqual(name, "hppa")) return CpuArchPair{ cputype: CPU_TYPE_HPPA, cpusubtype: CPU_SUBTYPE_HPPA_ALL };
    if (bytesEqual(name, "hppa7100LC")) return CpuArchPair{ cputype: CPU_TYPE_HPPA, cpusubtype: CPU_SUBTYPE_HPPA_7100LC };
    if (bytesEqual(name, "sparc")) return CpuArchPair{ cputype: CPU_TYPE_SPARC, cpusubtype: CPU_SUBTYPE_SPARC_ALL };
    if (bytesEqual(name, "m88k")) return CpuArchPair{ cputype: CPU_TYPE_MC88000, cpusubtype: CPU_SUBTYPE_MC88000_ALL };
    if (bytesEqual(name, "i860")) return CpuArchPair{ cputype: CPU_TYPE_I860, cpusubtype: CPU_SUBTYPE_I860_ALL };
    if (bytesEqual(name, "arm")) return CpuArchPair{ cputype: CPU_TYPE_ARM, cpusubtype: CPU_SUBTYPE_ARM_ALL };
    if (bytesEqual(name, "armv4t")) return CpuArchPair{ cputype: CPU_TYPE_ARM, cpusubtype: CPU_SUBTYPE_ARM_V4T };
    if (bytesEqual(name, "armv5")) return CpuArchPair{ cputype: CPU_TYPE_ARM, cpusubtype: CPU_SUBTYPE_ARM_V5TEJ };
    if (bytesEqual(name, "xscale")) return CpuArchPair{ cputype: CPU_TYPE_ARM, cpusubtype: CPU_SUBTYPE_ARM_XSCALE };
    if (bytesEqual(name, "armv6")) return CpuArchPair{ cputype: CPU_TYPE_ARM, cpusubtype: CPU_SUBTYPE_ARM_V6 };
    if (bytesEqual(name, "armv6m")) return CpuArchPair{ cputype: CPU_TYPE_ARM, cpusubtype: CPU_SUBTYPE_ARM_V6M };
    if (bytesEqual(name, "armv7")) return CpuArchPair{ cputype: CPU_TYPE_ARM, cpusubtype: CPU_SUBTYPE_ARM_V7 };
    if (bytesEqual(name, "armv7f")) return CpuArchPair{ cputype: CPU_TYPE_ARM, cpusubtype: CPU_SUBTYPE_ARM_V7F };
    if (bytesEqual(name, "armv7s")) return CpuArchPair{ cputype: CPU_TYPE_ARM, cpusubtype: CPU_SUBTYPE_ARM_V7S };
    if (bytesEqual(name, "armv7k")) return CpuArchPair{ cputype: CPU_TYPE_ARM, cpusubtype: CPU_SUBTYPE_ARM_V7K };
    if (bytesEqual(name, "armv7m")) return CpuArchPair{ cputype: CPU_TYPE_ARM, cpusubtype: CPU_SUBTYPE_ARM_V7M };
    if (bytesEqual(name, "armv7em")) return CpuArchPair{ cputype: CPU_TYPE_ARM, cpusubtype: CPU_SUBTYPE_ARM_V7EM };
    return null;
}

pub fn getArchNameFromTypes(cputype: CpuType, cpusubtype: CpuSubType): ([]const u8)? {
    const sub = cpusubtype & ~CPU_SUBTYPE_MASK;
    switch (cputype) {
        CPU_TYPE_X86_64 => {
            if (sub == CPU_SUBTYPE_X86_64_H) return "x86_64h";
            return "x86_64";
        },
        CPU_TYPE_ARM64 => {
            if (sub == CPU_SUBTYPE_ARM64_E) return "arm64e";
            if (sub == CPU_SUBTYPE_ARM64_V8) return "arm64v8";
            return "arm64";
        },
        CPU_TYPE_ARM64_32 => {
            if (sub == CPU_SUBTYPE_ARM64_32_V8) return "arm64_32_v8";
            return "arm64_32";
        },
        CPU_TYPE_I386 => {
            if (sub == CPU_SUBTYPE_486) return "i486";
            if (sub == CPU_SUBTYPE_486SX) return "i486SX";
            if (sub == CPU_SUBTYPE_586) return "i586";
            if (sub == CPU_SUBTYPE_PENTPRO) return "i686";
            if (sub == CPU_SUBTYPE_PENTIUM_4) return "pentium4";
            return "i386";
        },
        CPU_TYPE_ARM => {
            switch (sub) {
                CPU_SUBTYPE_ARM_V4T => return "armv4t",
                CPU_SUBTYPE_ARM_V5TEJ => return "armv5",
                CPU_SUBTYPE_ARM_XSCALE => return "xscale",
                CPU_SUBTYPE_ARM_V6 => return "armv6",
                CPU_SUBTYPE_ARM_V6M => return "armv6m",
                CPU_SUBTYPE_ARM_V7 => return "armv7",
                CPU_SUBTYPE_ARM_V7F => return "armv7f",
                CPU_SUBTYPE_ARM_V7S => return "armv7s",
                CPU_SUBTYPE_ARM_V7K => return "armv7k",
                CPU_SUBTYPE_ARM_V7M => return "armv7m",
                CPU_SUBTYPE_ARM_V7EM => return "armv7em",
                else => return "arm",
            }
        },
        CPU_TYPE_POWERPC => {
            if (sub == CPU_SUBTYPE_POWERPC_970) return "ppc970";
            return "ppc";
        },
        CPU_TYPE_POWERPC64 => {
            if (sub == CPU_SUBTYPE_POWERPC_970) return "ppc970-64";
            return "ppc64";
        },
        CPU_TYPE_SPARC => return "sparc",
        CPU_TYPE_MC680X0 => return "m68k",
        CPU_TYPE_HPPA => return "hppa",
        CPU_TYPE_MC88000 => return "m88k",
        CPU_TYPE_I860 => return "i860",
        CPU_TYPE_ANY => {
            if (cpusubtype == CPU_SUBTYPE_LITTLE_ENDIAN) return "little";
            if (cpusubtype == CPU_SUBTYPE_BIG_ENDIAN) return "big";
            return "any";
        },
        else => return null,
    }
}
