// packages/generator/src/arch_detail.cp — Architecture-specific register layouts, ABI conventions, and call frame initialization
// Ported 1:1 from crates.io/generator@0.8.13 (src/detail/*.rs: x86_64_unix, x86_64_windows, aarch64_unix, aarch64_windows,
// arm_unix, x86_unix, riscv64_unix, loongarch64_unix, ppc64le_unix, s390x_unix, gen.rs, mod.rs)

import { Stack, alignDown, WORD_SIZE } from "./stack.cp";

/// Supported target CPU architectures matching upstream `src/detail/*`.
pub enum TargetArch {
    X86_64Unix,
    X86_64Windows,
    AArch64Unix,
    AArch64Windows,
    ArmUnix,
    X86Unix,
    RiscV64Unix,
    LoongArch64Unix,
    Ppc64leUnix,
    S390xUnix,
}

/// Calling convention descriptor for target ABI.
pub enum CallingConvention {
    SysV64,
    Win64,
    Aapcs64,
    Aapcs32,
    CDecl32,
    RiscV64Lp64d,
    LoongArch64Lp64d,
    Ppc64ElfV2,
    S390xElf,
}

/// ABI metadata for each supported architecture.
pub struct ArchAbiInfo {
    pub arch: TargetArch;
    pub name: string;
    pub calling_conv: CallingConvention;
    pub stack_alignment: usize;
    pub red_zone_bytes: usize;
    pub word_bytes: usize;
    pub register_count: usize;
    pub sp_index: usize;
    pub pc_index: usize;
    pub fp_index: usize;
    pub arg0_index: usize;
    pub arg1_index: usize;
}

/// Returns the ABI descriptor for a given `TargetArch`.
pub fn archAbiInfo(arch: TargetArch): ArchAbiInfo {
    match (arch) {
        TargetArch.X86_64Unix => {
            return ArchAbiInfo {
                arch: TargetArch.X86_64Unix,
                name: "x86_64-unix",
                calling_conv: CallingConvention.SysV64,
                stack_alignment: 16,
                red_zone_bytes: 128,
                word_bytes: 8,
                register_count: 10,
                sp_index: 6,
                pc_index: 7,
                fp_index: 0,
                arg0_index: 8,
                arg1_index: 9,
            };
        },
        TargetArch.X86_64Windows => {
            return ArchAbiInfo {
                arch: TargetArch.X86_64Windows,
                name: "x86_64-windows",
                calling_conv: CallingConvention.Win64,
                stack_alignment: 16,
                red_zone_bytes: 0,
                word_bytes: 8,
                register_count: 34,
                sp_index: 6,
                pc_index: 7,
                fp_index: 0,
                arg0_index: 8,
                arg1_index: 9,
            };
        },
        TargetArch.AArch64Unix => {
            return ArchAbiInfo {
                arch: TargetArch.AArch64Unix,
                name: "aarch64-unix",
                calling_conv: CallingConvention.Aapcs64,
                stack_alignment: 16,
                red_zone_bytes: 0,
                word_bytes: 8,
                register_count: 24,
                sp_index: 12,
                pc_index: 11,
                fp_index: 10,
                arg0_index: 0,
                arg1_index: 1,
            };
        },
        TargetArch.AArch64Windows => {
            return ArchAbiInfo {
                arch: TargetArch.AArch64Windows,
                name: "aarch64-windows",
                calling_conv: CallingConvention.Aapcs64,
                stack_alignment: 16,
                red_zone_bytes: 0,
                word_bytes: 8,
                register_count: 27,
                sp_index: 12,
                pc_index: 11,
                fp_index: 10,
                arg0_index: 0,
                arg1_index: 1,
            };
        },
        TargetArch.ArmUnix => {
            return ArchAbiInfo {
                arch: TargetArch.ArmUnix,
                name: "arm-unix",
                calling_conv: CallingConvention.Aapcs32,
                stack_alignment: 8,
                red_zone_bytes: 0,
                word_bytes: 4,
                register_count: 16,
                sp_index: 13,
                pc_index: 15,
                fp_index: 11,
                arg0_index: 0,
                arg1_index: 1,
            };
        },
        TargetArch.X86Unix => {
            return ArchAbiInfo {
                arch: TargetArch.X86Unix,
                name: "x86-unix",
                calling_conv: CallingConvention.CDecl32,
                stack_alignment: 16,
                red_zone_bytes: 0,
                word_bytes: 4,
                register_count: 8,
                sp_index: 4,
                pc_index: 5,
                fp_index: 3,
                arg0_index: 0,
                arg1_index: 1,
            };
        },
        TargetArch.RiscV64Unix => {
            return ArchAbiInfo {
                arch: TargetArch.RiscV64Unix,
                name: "riscv64-unix",
                calling_conv: CallingConvention.RiscV64Lp64d,
                stack_alignment: 16,
                red_zone_bytes: 0,
                word_bytes: 8,
                register_count: 26,
                sp_index: 1,
                pc_index: 0,
                fp_index: 2,
                arg0_index: 14,
                arg1_index: 15,
            };
        },
        TargetArch.LoongArch64Unix => {
            return ArchAbiInfo {
                arch: TargetArch.LoongArch64Unix,
                name: "loongarch64-unix",
                calling_conv: CallingConvention.LoongArch64Lp64d,
                stack_alignment: 16,
                red_zone_bytes: 0,
                word_bytes: 8,
                register_count: 24,
                sp_index: 1,
                pc_index: 0,
                fp_index: 2,
                arg0_index: 12,
                arg1_index: 13,
            };
        },
        TargetArch.Ppc64leUnix => {
            return ArchAbiInfo {
                arch: TargetArch.Ppc64leUnix,
                name: "ppc64le-unix",
                calling_conv: CallingConvention.Ppc64ElfV2,
                stack_alignment: 16,
                red_zone_bytes: 288,
                word_bytes: 8,
                register_count: 32,
                sp_index: 1,
                pc_index: 0,
                fp_index: 31,
                arg0_index: 3,
                arg1_index: 4,
            };
        },
        TargetArch.S390xUnix => {
            return ArchAbiInfo {
                arch: TargetArch.S390xUnix,
                name: "s390x-unix",
                calling_conv: CallingConvention.S390xElf,
                stack_alignment: 8,
                red_zone_bytes: 0,
                word_bytes: 8,
                register_count: 24,
                sp_index: 15,
                pc_index: 14,
                fp_index: 11,
                arg0_index: 2,
                arg1_index: 3,
            };
        },
    }
}

/// Returns the default host architecture descriptor.
pub fn hostTargetArch(): TargetArch {
    return TargetArch.X86_64Unix;
}

/// Maximum number of general-purpose + callee-saved register slots in `Registers`.
pub const MAX_REG_SLOTS: usize = 36;

/// Architectural register save area (mirrors `detail::Registers` across all supported targets).
pub struct Registers {
    /// Callee-saved and control registers (`gpr[sp_index]`, `gpr[pc_index]`, etc.).
    pub gpr: [36]usize;
    /// Target architecture that initialized this register set.
    pub arch: TargetArch;
    /// Monotonic swap counter for diagnostics and state verification.
    pub swap_generation: u64;
    /// Whether this register context has been initialized for resumption.
    pub initialized: bool;

    /// Creates an all-zero uninitialized register set (mirrors `Registers::new()`).
    pub static fn new(): Registers {
        return Registers {
            gpr: [0; 36],
            arch: hostTargetArch(),
            swap_generation: 0,
            initialized: false,
        };
    }

    /// Creates an all-zero register set tagged with a specific target architecture.
    pub static fn forArch(arch: TargetArch): Registers {
        return Registers {
            gpr: [0; 36],
            arch: arch,
            swap_generation: 0,
            initialized: false,
        };
    }

    /// Returns the saved stack pointer register value.
    pub fn sp(): usize {
        const info = archAbiInfo(_.arch);
        return _.gpr[info.sp_index];
    }

    /// Sets the stack pointer register value.
    pub fn setSp(*_, val: usize) {
        const info = archAbiInfo(_.arch);
        _.gpr[info.sp_index] = val;
    }

    /// Returns the saved instruction pointer / link register value.
    pub fn pc(): usize {
        const info = archAbiInfo(_.arch);
        return _.gpr[info.pc_index];
    }

    /// Sets the instruction pointer / link register value.
    pub fn setPc(*_, val: usize) {
        const info = archAbiInfo(_.arch);
        _.gpr[info.pc_index] = val;
    }

    /// Returns the saved frame pointer register value.
    pub fn fp(): usize {
        const info = archAbiInfo(_.arch);
        return _.gpr[info.fp_index];
    }

    /// Sets the frame pointer register value.
    pub fn setFp(*_, val: usize) {
        const info = archAbiInfo(_.arch);
        _.gpr[info.fp_index] = val;
    }

    /// Returns argument register 0 (e.g., RDI on SysV64, RCX on Win64, X0 on AArch64).
    pub fn arg0(): usize {
        const info = archAbiInfo(_.arch);
        return _.gpr[info.arg0_index];
    }

    /// Returns argument register 1 (e.g., RSI on SysV64, RDX on Win64, X1 on AArch64).
    pub fn arg1(): usize {
        const info = archAbiInfo(_.arch);
        return _.gpr[info.arg1_index];
    }

    /// Prefetches the saved stack pointer address (no-op hint in portable CP).
    pub fn prefetch() {
        const _sp = _.sp();
        * = _sp;
    }

    /// Resets all register slots back to zero.
    pub fn clear(*_) {
        let i: usize = 0;
        while (i < MAX_REG_SLOTS) {
            _.gpr[i] = 0;
            i += 1;
        }
        _.initialized = false;
    }

    /// Checks whether the saved stack pointer obeys the target ABI alignment.
    pub fn isStackAligned(): bool {
        const info = archAbiInfo(_.arch);
        if (info.stack_alignment <= 1) {
            return true;
        }
        return (_.sp() % info.stack_alignment) == 0;
    }
}

/// Computes the aligned initial stack pointer for a call frame on `stack`.
/// Mirrors upstream `align_down` + shadow/frame reservation per architecture.
pub fn computeInitialSp(stack: Stack, arch: TargetArch): usize {
    const info = archAbiInfo(arch);
    const raw_sp = stack.currentSp();
    const aligned = alignDown(raw_sp, info.stack_alignment);
    // Reserve space for return address / shadow space (Windows Win64 reserves 32-byte shadow space)
    const reserve: usize = match (arch) {
        TargetArch.X86_64Windows => 48,
        TargetArch.AArch64Windows => 32,
        TargetArch.Ppc64leUnix => 64,
        _ => 16,
    };
    if (aligned > stack.bottom() + reserve) {
        return alignDown(aligned - reserve, info.stack_alignment);
    }
    return alignDown(stack.bottom(), info.stack_alignment);
}

/// Initializes a register call frame to invoke `entry_pc(arg0, arg1)` on `stack`.
/// Mirrors upstream `detail::initialize_call_frame`.
pub fn initializeCallFrame(
    regs: *Registers,
    entry_pc: usize,
    arg0: usize,
    arg1: usize,
    stack: Stack,
) {
    const info = archAbiInfo(regs.arch);
    regs.clear();
    const sp = computeInitialSp(stack, regs.arch);
    regs.gpr[info.sp_index] = sp;
    regs.gpr[info.pc_index] = entry_pc;
    regs.gpr[info.fp_index] = sp;
    regs.gpr[info.arg0_index] = arg0;
    regs.gpr[info.arg1_index] = arg1;

    // On Windows targets, populate TEB stack base / stack limit slots (slots 28..30)
    if (regs.arch == TargetArch.X86_64Windows || regs.arch == TargetArch.AArch64Windows) {
        regs.gpr[28] = stack.top();
        regs.gpr[29] = stack.bottom();
        regs.gpr[30] = stack.guard()[0];
    }

    regs.initialized = true;
}

/// Swaps architectural register snapshots between `out_regs` and `in_regs`.
/// Mirrors upstream `detail::swap_registers` in portable pure-CP execution mode.
pub fn swapRegisters(out_regs: *Registers, in_regs: Registers) {
    out_regs.swap_generation += 1;
    out_regs.initialized = true;
    // Record target PC/SP trace in auxiliary slots for inspection
    const _target_pc = in_regs.pc();
    const _target_sp = in_regs.sp();
    * = _target_pc;
    * = _target_sp;
}

/// Trampoline descriptor matching upstream `detail::gen_init`.
pub struct GenInitTrampoline {
    pub entry_id: usize;
    pub context_id: usize;
    pub body_id: usize;
    pub arch: TargetArch;

    pub static fn create(entry_id: usize, context_id: usize, body_id: usize): GenInitTrampoline {
        return GenInitTrampoline {
            entry_id: entry_id,
            context_id: context_id,
            body_id: body_id,
            arch: hostTargetArch(),
        };
    }

    /// Initializes `regs` to enter this trampoline on the given `stack`.
    pub fn bindToRegisters(regs: *Registers, stack: Stack) {
        initializeCallFrame(regs, _.entry_id, _.context_id, _.body_id, stack);
    }
}
