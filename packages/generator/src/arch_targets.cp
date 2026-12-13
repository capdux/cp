// packages/generator/src/arch_targets.cp — Per-architecture register maps, callee-saved specs, and call-frame validators
// Ported 1:1 from crates.io/generator@0.8.13 (src/detail/{x86_64,aarch64,arm,x86,riscv64,loongarch64,ppc64le,s390x}_*.rs)

import {
    TargetArch,
    Registers,
    ArchAbiInfo,
    archAbiInfo,
    initializeCallFrame,
} from "./arch_detail.cp";
import { Stack } from "./stack.cp";

/// Named register slot specification for a target architecture.
pub struct RegisterSlotSpec {
    pub index: usize;
    pub name: string;
    pub callee_saved: bool;
    pub role: string;
}

/// Complete architectural profile including callee-saved register layout and prologue metadata.
pub struct ArchProfile {
    pub info: ArchAbiInfo;
    pub has_link_register: bool;
    pub has_teb_stack_limits: bool;
    pub saves_fp_registers: bool;
    pub min_frame_bytes: usize;
}

/// Returns the full `ArchProfile` for any of the 10 supported architectures.
pub fn archProfile(arch: TargetArch): ArchProfile {
    const info = archAbiInfo(arch);
    match (arch) {
        TargetArch.X86_64Unix => {
            return ArchProfile {
                info: info,
                has_link_register: false,
                has_teb_stack_limits: false,
                saves_fp_registers: false,
                min_frame_bytes: 16,
            };
        },
        TargetArch.X86_64Windows => {
            return ArchProfile {
                info: info,
                has_link_register: false,
                has_teb_stack_limits: true,
                saves_fp_registers: true,
                min_frame_bytes: 48,
            };
        },
        TargetArch.AArch64Unix => {
            return ArchProfile {
                info: info,
                has_link_register: true,
                has_teb_stack_limits: false,
                saves_fp_registers: true,
                min_frame_bytes: 16,
            };
        },
        TargetArch.AArch64Windows => {
            return ArchProfile {
                info: info,
                has_link_register: true,
                has_teb_stack_limits: true,
                saves_fp_registers: true,
                min_frame_bytes: 32,
            };
        },
        TargetArch.ArmUnix => {
            return ArchProfile {
                info: info,
                has_link_register: true,
                has_teb_stack_limits: false,
                saves_fp_registers: true,
                min_frame_bytes: 8,
            };
        },
        TargetArch.X86Unix => {
            return ArchProfile {
                info: info,
                has_link_register: false,
                has_teb_stack_limits: false,
                saves_fp_registers: false,
                min_frame_bytes: 16,
            };
        },
        TargetArch.RiscV64Unix => {
            return ArchProfile {
                info: info,
                has_link_register: true,
                has_teb_stack_limits: false,
                saves_fp_registers: true,
                min_frame_bytes: 16,
            };
        },
        TargetArch.LoongArch64Unix => {
            return ArchProfile {
                info: info,
                has_link_register: true,
                has_teb_stack_limits: false,
                saves_fp_registers: true,
                min_frame_bytes: 16,
            };
        },
        TargetArch.Ppc64leUnix => {
            return ArchProfile {
                info: info,
                has_link_register: true,
                has_teb_stack_limits: false,
                saves_fp_registers: true,
                min_frame_bytes: 64,
            };
        },
        TargetArch.S390xUnix => {
            return ArchProfile {
                info: info,
                has_link_register: true,
                has_teb_stack_limits: false,
                saves_fp_registers: true,
                min_frame_bytes: 160,
            };
        },
    }
}

/// Returns all 10 supported architectures in canonical order.
pub const ALL_TARGET_ARCHS: [10]TargetArch = [
    TargetArch.X86_64Unix,
    TargetArch.X86_64Windows,
    TargetArch.AArch64Unix,
    TargetArch.AArch64Windows,
    TargetArch.ArmUnix,
    TargetArch.X86Unix,
    TargetArch.RiscV64Unix,
    TargetArch.LoongArch64Unix,
    TargetArch.Ppc64leUnix,
    TargetArch.S390xUnix,
];

/// Returns the canonical register name for key control slots on a given architecture.
pub fn controlRegisterName(arch: TargetArch, slot: usize): string {
    const info = archAbiInfo(arch);
    if (slot == info.sp_index) {
        match (arch) {
            TargetArch.X86_64Unix => return "rsp",
            TargetArch.X86_64Windows => return "rsp",
            TargetArch.X86Unix => return "esp",
            TargetArch.AArch64Unix => return "sp",
            TargetArch.AArch64Windows => return "sp",
            TargetArch.ArmUnix => return "r13/sp",
            TargetArch.RiscV64Unix => return "sp/x2",
            TargetArch.LoongArch64Unix => return "sp/$r3",
            TargetArch.Ppc64leUnix => return "r1",
            TargetArch.S390xUnix => return "r15",
        }
    }
    if (slot == info.pc_index) {
        match (arch) {
            TargetArch.X86_64Unix => return "rip",
            TargetArch.X86_64Windows => return "rip",
            TargetArch.X86Unix => return "eip",
            TargetArch.AArch64Unix => return "x30/lr",
            TargetArch.AArch64Windows => return "x30/lr",
            TargetArch.ArmUnix => return "r15/pc",
            TargetArch.RiscV64Unix => return "ra/x1",
            TargetArch.LoongArch64Unix => return "ra/$r1",
            TargetArch.Ppc64leUnix => return "lr",
            TargetArch.S390xUnix => return "r14",
        }
    }
    if (slot == info.fp_index) {
        match (arch) {
            TargetArch.X86_64Unix => return "rbp",
            TargetArch.X86_64Windows => return "rbp",
            TargetArch.X86Unix => return "ebp",
            TargetArch.AArch64Unix => return "x29/fp",
            TargetArch.AArch64Windows => return "x29/fp",
            TargetArch.ArmUnix => return "r11/fp",
            TargetArch.RiscV64Unix => return "s0/fp",
            TargetArch.LoongArch64Unix => return "fp/$r22",
            TargetArch.Ppc64leUnix => return "r31",
            TargetArch.S390xUnix => return "r11",
        }
    }
    if (slot == info.arg0_index) {
        return "arg0";
    }
    if (slot == info.arg1_index) {
        return "arg1";
    }
    return "gpr";
}

/// Validates that an initialized `Registers` frame obeys ABI invariants for its target arch.
pub struct FrameValidationResult {
    pub valid: bool;
    pub sp_aligned: bool;
    pub sp_in_bounds: bool;
    pub pc_nonzero: bool;
    pub teb_populated: bool;
}

/// Verifies call frame invariants on `regs` against `stack`.
pub fn validateCallFrame(regs: Registers, stack: Stack): FrameValidationResult {
    const profile = archProfile(regs.arch);
    const sp = regs.sp();
    const sp_aligned = regs.isStackAligned();
    const sp_in_bounds = sp >= stack.bottom() && sp <= stack.top();
    const pc_nonzero = regs.pc() != 0;
    let teb_ok = true;
    if (profile.has_teb_stack_limits) {
        teb_ok = regs.gpr[28] == stack.top() && regs.gpr[29] == stack.bottom();
    }
    const ok = regs.initialized && sp_aligned && sp_in_bounds && pc_nonzero && teb_ok;
    return FrameValidationResult {
        valid: ok,
        sp_aligned: sp_aligned,
        sp_in_bounds: sp_in_bounds,
        pc_nonzero: pc_nonzero,
        teb_populated: teb_ok,
    };
}

/// Helper to build and validate a register call frame for any `TargetArch`.
pub fn buildCallFrameForArch(
    arch: TargetArch,
    entry_pc: usize,
    arg0: usize,
    arg1: usize,
    stack: Stack,
): Registers {
    let regs = Registers.forArch(arch);
    initializeCallFrame(*regs, entry_pc, arg0, arg1, stack);
    return regs;
}
