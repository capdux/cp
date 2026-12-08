// goblin/src/mach/reloc_constants.cp — Complete Mach-O Architecture Relocation Constants & Lookup

import { CpuType, CPU_TYPE_I386, CPU_TYPE_X86_64, CPU_TYPE_ARM, CPU_TYPE_ARM64, CPU_TYPE_ARM64_32, CPU_TYPE_POWERPC, CPU_TYPE_POWERPC64 } from "./cputype.cp";
import {
    GENERIC_RELOC_VANILLA,
    GENERIC_RELOC_PAIR,
    GENERIC_RELOC_SECTDIFF,
    GENERIC_RELOC_PB_LA_PTR,
    GENERIC_RELOC_LOCAL_SECTDIFF,
    GENERIC_RELOC_TLV,
    X86_64_RELOC_UNSIGNED,
    X86_64_RELOC_SIGNED,
    X86_64_RELOC_BRANCH,
    X86_64_RELOC_GOT_LOAD,
    X86_64_RELOC_GOT,
    X86_64_RELOC_SUBTRACTOR,
    X86_64_RELOC_SIGNED_1,
    X86_64_RELOC_SIGNED_2,
    X86_64_RELOC_SIGNED_4,
    X86_64_RELOC_TLV,
    ARM64_RELOC_UNSIGNED,
    ARM64_RELOC_SUBTRACTOR,
    ARM64_RELOC_BRANCH26,
    ARM64_RELOC_PAGE21,
    ARM64_RELOC_PAGEOFF12,
    ARM64_RELOC_GOT_LOAD_PAGE21,
    ARM64_RELOC_GOT_LOAD_PAGEOFF12,
    ARM64_RELOC_POINTER_TO_GOT,
    ARM64_RELOC_TLVP_LOAD_PAGE21,
    ARM64_RELOC_TLVP_LOAD_PAGEOFF12,
    ARM64_RELOC_ADDEND,
} from "./relocation.cp";

// ARM32 Mach-O Relocation Types
pub const ARM_RELOC_VANILLA: u8 = 0;
pub const ARM_RELOC_PAIR: u8 = 1;
pub const ARM_RELOC_SECTDIFF: u8 = 2;
pub const ARM_RELOC_LOCAL_SECTDIFF: u8 = 3;
pub const ARM_RELOC_PB_LA_PTR: u8 = 4;
pub const ARM_RELOC_BR24: u8 = 5;
pub const ARM_THUMB_RELOC_BR22: u8 = 6;
pub const ARM_THUMB_32BIT_BRANCH: u8 = 7;
pub const ARM_RELOC_HALF: u8 = 8;
pub const ARM_RELOC_HALF_SECTDIFF: u8 = 9;

// PowerPC Mach-O Relocation Types
pub const PPC_RELOC_VANILLA: u8 = 0;
pub const PPC_RELOC_PAIR: u8 = 1;
pub const PPC_RELOC_BR14: u8 = 2;
pub const PPC_RELOC_BR24: u8 = 3;
pub const PPC_RELOC_HI16: u8 = 4;
pub const PPC_RELOC_LO16: u8 = 5;
pub const PPC_RELOC_HA16: u8 = 6;
pub const PPC_RELOC_LO14: u8 = 7;
pub const PPC_RELOC_SECTDIFF: u8 = 8;
pub const PPC_RELOC_PB_LA_PTR: u8 = 9;
pub const PPC_RELOC_HI16_SECTDIFF: u8 = 10;
pub const PPC_RELOC_LO16_SECTDIFF: u8 = 11;
pub const PPC_RELOC_HA16_SECTDIFF: u8 = 12;
pub const PPC_RELOC_JBSR: u8 = 13;
pub const PPC_RELOC_LO14_SECTDIFF: u8 = 14;
pub const PPC_RELOC_LOCAL_SECTDIFF: u8 = 15;

pub fn machRelocToStr(r_type: u8, cputype: CpuType): []const u8 {
    switch (cputype) {
        CPU_TYPE_X86_64 => {
            switch (r_type) {
                X86_64_RELOC_UNSIGNED => return "X86_64_RELOC_UNSIGNED",
                X86_64_RELOC_SIGNED => return "X86_64_RELOC_SIGNED",
                X86_64_RELOC_BRANCH => return "X86_64_RELOC_BRANCH",
                X86_64_RELOC_GOT_LOAD => return "X86_64_RELOC_GOT_LOAD",
                X86_64_RELOC_GOT => return "X86_64_RELOC_GOT",
                X86_64_RELOC_SUBTRACTOR => return "X86_64_RELOC_SUBTRACTOR",
                X86_64_RELOC_SIGNED_1 => return "X86_64_RELOC_SIGNED_1",
                X86_64_RELOC_SIGNED_2 => return "X86_64_RELOC_SIGNED_2",
                X86_64_RELOC_SIGNED_4 => return "X86_64_RELOC_SIGNED_4",
                X86_64_RELOC_TLV => return "X86_64_RELOC_TLV",
                else => return "X86_64_RELOC_UNKNOWN",
            }
        },
        CPU_TYPE_ARM64, CPU_TYPE_ARM64_32 => {
            switch (r_type) {
                ARM64_RELOC_UNSIGNED => return "ARM64_RELOC_UNSIGNED",
                ARM64_RELOC_SUBTRACTOR => return "ARM64_RELOC_SUBTRACTOR",
                ARM64_RELOC_BRANCH26 => return "ARM64_RELOC_BRANCH26",
                ARM64_RELOC_PAGE21 => return "ARM64_RELOC_PAGE21",
                ARM64_RELOC_PAGEOFF12 => return "ARM64_RELOC_PAGEOFF12",
                ARM64_RELOC_GOT_LOAD_PAGE21 => return "ARM64_RELOC_GOT_LOAD_PAGE21",
                ARM64_RELOC_GOT_LOAD_PAGEOFF12 => return "ARM64_RELOC_GOT_LOAD_PAGEOFF12",
                ARM64_RELOC_POINTER_TO_GOT => return "ARM64_RELOC_POINTER_TO_GOT",
                ARM64_RELOC_TLVP_LOAD_PAGE21 => return "ARM64_RELOC_TLVP_LOAD_PAGE21",
                ARM64_RELOC_TLVP_LOAD_PAGEOFF12 => return "ARM64_RELOC_TLVP_LOAD_PAGEOFF12",
                ARM64_RELOC_ADDEND => return "ARM64_RELOC_ADDEND",
                else => return "ARM64_RELOC_UNKNOWN",
            }
        },
        CPU_TYPE_ARM => {
            switch (r_type) {
                ARM_RELOC_VANILLA => return "ARM_RELOC_VANILLA",
                ARM_RELOC_PAIR => return "ARM_RELOC_PAIR",
                ARM_RELOC_SECTDIFF => return "ARM_RELOC_SECTDIFF",
                ARM_RELOC_LOCAL_SECTDIFF => return "ARM_RELOC_LOCAL_SECTDIFF",
                ARM_RELOC_PB_LA_PTR => return "ARM_RELOC_PB_LA_PTR",
                ARM_RELOC_BR24 => return "ARM_RELOC_BR24",
                ARM_THUMB_RELOC_BR22 => return "ARM_THUMB_RELOC_BR22",
                ARM_THUMB_32BIT_BRANCH => return "ARM_THUMB_32BIT_BRANCH",
                ARM_RELOC_HALF => return "ARM_RELOC_HALF",
                ARM_RELOC_HALF_SECTDIFF => return "ARM_RELOC_HALF_SECTDIFF",
                else => return "ARM_RELOC_UNKNOWN",
            }
        },
        CPU_TYPE_POWERPC, CPU_TYPE_POWERPC64 => {
            switch (r_type) {
                PPC_RELOC_VANILLA => return "PPC_RELOC_VANILLA",
                PPC_RELOC_PAIR => return "PPC_RELOC_PAIR",
                PPC_RELOC_BR14 => return "PPC_RELOC_BR14",
                PPC_RELOC_BR24 => return "PPC_RELOC_BR24",
                PPC_RELOC_HI16 => return "PPC_RELOC_HI16",
                PPC_RELOC_LO16 => return "PPC_RELOC_LO16",
                PPC_RELOC_HA16 => return "PPC_RELOC_HA16",
                PPC_RELOC_LO14 => return "PPC_RELOC_LO14",
                PPC_RELOC_SECTDIFF => return "PPC_RELOC_SECTDIFF",
                PPC_RELOC_PB_LA_PTR => return "PPC_RELOC_PB_LA_PTR",
                PPC_RELOC_HI16_SECTDIFF => return "PPC_RELOC_HI16_SECTDIFF",
                PPC_RELOC_LO16_SECTDIFF => return "PPC_RELOC_LO16_SECTDIFF",
                PPC_RELOC_HA16_SECTDIFF => return "PPC_RELOC_HA16_SECTDIFF",
                PPC_RELOC_JBSR => return "PPC_RELOC_JBSR",
                PPC_RELOC_LO14_SECTDIFF => return "PPC_RELOC_LO14_SECTDIFF",
                PPC_RELOC_LOCAL_SECTDIFF => return "PPC_RELOC_LOCAL_SECTDIFF",
                else => return "PPC_RELOC_UNKNOWN",
            }
        },
        CPU_TYPE_I386 => {
            switch (r_type) {
                GENERIC_RELOC_VANILLA => return "GENERIC_RELOC_VANILLA",
                GENERIC_RELOC_PAIR => return "GENERIC_RELOC_PAIR",
                GENERIC_RELOC_SECTDIFF => return "GENERIC_RELOC_SECTDIFF",
                GENERIC_RELOC_PB_LA_PTR => return "GENERIC_RELOC_PB_LA_PTR",
                GENERIC_RELOC_LOCAL_SECTDIFF => return "GENERIC_RELOC_LOCAL_SECTDIFF",
                GENERIC_RELOC_TLV => return "GENERIC_RELOC_TLV",
                else => return "GENERIC_RELOC_UNKNOWN",
            }
        },
        else => return "RELOC_UNKNOWN",
    }
}
