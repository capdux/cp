// Instruction address heuristics for stackwalking and symbolication
// (port of symbolic-common/src/heuristics.rs).
import { Arch, CpuFamily } from "./types.cp";

/// POSIX signal numbers indicating a synchronous crash at an invalid/illegal address.
pub const SIGILL: u32 = 4;
pub const SIGBUS: u32 = 10;
pub const SIGSEGV: u32 = 11;

/// Maximum instruction length in bytes for variable-length ISAs (x86/x86_64).
pub const X86_MAX_INST_LEN: u64 = 15;

/// Information about a single stack frame instruction address used to resolve
/// the true call-site address via architecture-specific heuristics.
pub struct InstructionInfo {
    arch: Arch,
    addr: u64,
    crashing_frame: bool,
    signal_num: u32?,
    ip_reg: u64?,

    /// Creates a new `InstructionInfo` for `arch` at `instruction_address`.
    pub static fn init(arch: Arch, instruction_address: u64): InstructionInfo {
        return InstructionInfo {
            arch: arch,
            addr: instruction_address,
            crashing_frame: false,
            signal_num: null,
            ip_reg: null,
        };
    }

    /// Returns the architecture associated with this frame.
    pub fn architecture(): Arch {
        return _.arch;
    }

    /// Returns the raw instruction address.
    pub fn rawAddress(): u64 {
        return _.addr;
    }

    /// Sets whether this frame is the top-most crashing or suspended frame.
    pub fn setCrashingFrame(*_, flag: bool) {
        _.crashing_frame = flag;
    }

    /// Builder-style variant returning a copy with `crashing_frame` set.
    pub fn withCrashingFrame(flag: bool): InstructionInfo {
        return InstructionInfo {
            arch: _.arch,
            addr: _.addr,
            crashing_frame: flag,
            signal_num: _.signal_num,
            ip_reg: _.ip_reg,
        };
    }

    /// Sets the OS crash signal number (if the thread crashed due to a signal).
    pub fn setSignal(*_, sig: u32?) {
        _.signal_num = sig;
    }

    /// Builder-style variant returning a copy with `signal_num` set.
    pub fn withSignal(sig: u32?): InstructionInfo {
        return InstructionInfo {
            arch: _.arch,
            addr: _.addr,
            crashing_frame: _.crashing_frame,
            signal_num: sig,
            ip_reg: _.ip_reg,
        };
    }

    /// Sets the value of the CPU instruction-pointer register at crash time.
    pub fn setIpRegisterValue(*_, val: u64?) {
        _.ip_reg = val;
    }

    /// Builder-style variant returning a copy with `ip_reg` set.
    pub fn withIpRegisterValue(val: u64?): InstructionInfo {
        return InstructionInfo {
            arch: _.arch,
            addr: _.addr,
            crashing_frame: _.crashing_frame,
            signal_num: _.signal_num,
            ip_reg: val,
        };
    }

    /// Aligns `addr` down to the architecture's fixed instruction alignment (if any).
    /// E.g., on `Arm64`, `0x1337` aligns to `0x1334`.
    pub fn alignedAddress(): u64 {
        if (align_val := _.arch.cpuFamily().instructionAlignment()) {
            return _.addr - (_.addr % align_val);
        }
        return _.addr;
    }

    /// Returns the address of (or within) the instruction preceding the current one.
    ///
    /// - On fixed-width ISAs (ARM64 = 4B, ARM32 = 2B), subtracts one instruction width.
    /// - On MIPS32 / MIPS64, subtracts two instruction widths (delay slot).
    /// - On variable-width ISAs (x86 / x86_64), subtracts 1 byte.
    pub fn previousAddress(): u64 {
        const inst_size: u64 = _.arch.cpuFamily().instructionAlignment() orelse 1;
        const fam = _.arch.cpuFamily();
        const pc_offset: u64 = if (fam == CpuFamily.mips32 || fam == CpuFamily.mips64)
            2 * inst_size
        else
            inst_size;
        const aligned = _.alignedAddress();
        return aligned -| pc_offset;
    }

    /// Returns `true` if the frame's signal is one of `SIGILL`, `SIGBUS`, or `SIGSEGV`.
    pub fn isCrashSignal(): bool {
        if (sig := _.signal_num) {
            return sig == SIGILL || sig == SIGBUS || sig == SIGSEGV;
        }
        return false;
    }

    /// Determines whether the address should be adjusted backwards to resolve the call site.
    ///
    /// - Non-crashing frames always contain return addresses and must be adjusted.
    /// - Crashing frames with an IP register mismatch on a crash signal (e.g. KSCrash
    ///   signal-frame elision) also need adjustment.
    /// - Otherwise, the crashing frame's address points directly to the faulting instruction.
    pub fn shouldAdjustCaller(): bool {
        if (!_.crashing_frame) {
            return true;
        }
        if (ip := _.ip_reg) {
            if (ip != _.addr && _.isCrashSignal()) {
                return true;
            }
        }
        return false;
    }

    /// Resolves the call-site address for this stack frame.
    pub fn callerAddress(): u64 {
        if (_.shouldAdjustCaller()) {
            return _.previousAddress();
        }
        return _.alignedAddress();
    }
}

/// Adjust a slice of stack-frame return addresses in-place using `InstructionInfo`.
/// Frame 0 is treated as the crashing frame when `first_is_crashing` is `true`.
pub fn resolveStackAddresses(
    arch: Arch,
    addrs: []u64,
    first_is_crashing: bool,
    signal_num: u32?,
    ip_reg: u64?,
) {
    for (i of 0..addrs.len) {
        const is_top = first_is_crashing && i == 0;
        const info = InstructionInfo.init(arch, addrs[i])
            .withCrashingFrame(is_top)
            .withSignal(if (is_top) signal_num else null)
            .withIpRegisterValue(if (is_top) ip_reg else null);
        addrs[i] = info.callerAddress();
    }
}
