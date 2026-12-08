// Linux classic BPF (cBPF) constants, SockFilter, SeccompAction, TargetArch, and cBPF VM evaluator.
// Mirrors crates.io/seccompiler src/backend/bpf.rs and src/backend/mod.rs.

const std = @import("std");

pub const ARG_NUMBER_MAX: u8 = 5;
pub const CONDITION_MAX_LEN: u8 = 6;
pub const BPF_MAX_LEN: usize = 4096;

// struct seccomp_data field byte offsets
pub const SECCOMP_DATA_NR_OFFSET: u32 = 0;
pub const SECCOMP_DATA_ARCH_OFFSET: u32 = 4;
pub const SECCOMP_DATA_IP_OFFSET: u32 = 8;
pub const SECCOMP_DATA_ARGS_OFFSET: u32 = 16;
pub const SECCOMP_DATA_ARG_SIZE: u32 = 8;

// BPF instruction classes (/usr/include/linux/bpf_common.h)
pub const BPF_LD: u16 = 0x00;
pub const BPF_ALU: u16 = 0x04;
pub const BPF_JMP: u16 = 0x05;
pub const BPF_RET: u16 = 0x06;

// BPF ld/ldx modifiers
pub const BPF_W: u16 = 0x00;
pub const BPF_ABS: u16 = 0x20;

// BPF alu modifiers
pub const BPF_AND: u16 = 0x50;

// BPF jmp modifiers
pub const BPF_JA: u16 = 0x00;
pub const BPF_JEQ: u16 = 0x10;
pub const BPF_JGT: u16 = 0x20;
pub const BPF_JGE: u16 = 0x30;
pub const BPF_JSET: u16 = 0x40;
pub const BPF_K: u16 = 0x00;

// Linux audit architecture identifiers (/usr/include/linux/audit.h)
pub const AUDIT_ARCH_X86_64: u32 = 62 | 0x80000000 | 0x40000000;
pub const AUDIT_ARCH_AARCH64: u32 = 183 | 0x80000000 | 0x40000000;
pub const AUDIT_ARCH_RISCV64: u32 = 243 | 0x80000000 | 0x40000000;

// Linux seccomp return actions (/usr/include/linux/seccomp.h)
pub const SECCOMP_RET_KILL_PROCESS: u32 = 0x80000000;
pub const SECCOMP_RET_KILL_THREAD: u32 = 0x00000000;
pub const SECCOMP_RET_TRAP: u32 = 0x00030000;
pub const SECCOMP_RET_ERRNO: u32 = 0x00050000;
pub const SECCOMP_RET_TRACE: u32 = 0x7ff00000;
pub const SECCOMP_RET_LOG: u32 = 0x7ffc0000;
pub const SECCOMP_RET_ALLOW: u32 = 0x7fff0000;
pub const SECCOMP_RET_DATA: u32 = 0x0000ffff;

pub const SeccompErr = error{
    EmptyRule,
    FilterTooLarge,
    IdenticalActions,
    InvalidArgumentNumber,
    InvalidTargetArch,
    UnknownSyscall,
    InvalidJson,
    InvalidAction,
    InvalidOperator,
    InvalidArgLen,
    InvalidBinary,
    BpfExecutionError,
    OutOfMemory,
};

/// C ABI-compatible Linux `struct sock_filter` (8 bytes).
pub struct SockFilter {
    pub code: u16;
    pub jt: u8;
    pub jf: u8;
    pub k: u32;

    pub fn eql(other: SockFilter): bool {
        return _.code == other.code and _.jt == other.jt and _.jf == other.jf and _.k == other.k;
    }
}

/// C ABI-compatible Linux `struct seccomp_data` (64 bytes).
pub struct SeccompData {
    pub nr: i32;
    pub arch: u32;
    pub instruction_pointer: u64;
    pub args: [6]u64;

    pub static fn init(arch: TargetArch, nr: i64, args: [6]u64): SeccompData {
        return SeccompData{
            .nr = @as(i32, @intCast(nr)),
            .arch = arch.auditValue(),
            .instruction_pointer = 0,
            .args = args,
        };
    }

    pub fn readWord(offset: u32): !u32 {
        if (offset == SECCOMP_DATA_NR_OFFSET) {
            return @as(u32, @bitCast(_.nr));
        }
        if (offset == SECCOMP_DATA_ARCH_OFFSET) {
            return _.arch;
        }
        if (offset == SECCOMP_DATA_IP_OFFSET) {
            return @as(u32, @truncate(_.instruction_pointer));
        }
        if (offset == SECCOMP_DATA_IP_OFFSET + 4) {
            return @as(u32, @truncate(_.instruction_pointer >> 32));
        }
        if (offset >= SECCOMP_DATA_ARGS_OFFSET and offset < SECCOMP_DATA_ARGS_OFFSET + 48 and (offset % 4) == 0) {
            const rel = offset - SECCOMP_DATA_ARGS_OFFSET;
            const argIdx = rel / 8;
            const isHigh = (rel % 8) == 4;
            const val = _.args[argIdx];
            if (isHigh) {
                return @as(u32, @truncate(val >> 32));
            }
            return @as(u32, @truncate(val));
        }
        return error.BpfExecutionError;
    }
}

/// Supported target CPU architectures for seccomp-BPF code generation.
pub enum TargetArch {
    X86_64,
    Aarch64,
    Riscv64,

    pub static fn fromStr(s: string): !TargetArch {
        if (std.mem.eql(u8, s, "x86_64") or std.mem.eql(u8, s, "X86_64")) {
            return .X86_64;
        }
        if (std.mem.eql(u8, s, "aarch64") or std.mem.eql(u8, s, "AARCH64") or std.mem.eql(u8, s, "arm64")) {
            return .Aarch64;
        }
        if (std.mem.eql(u8, s, "riscv64") or std.mem.eql(u8, s, "RISCV64")) {
            return .Riscv64;
        }
        return error.InvalidTargetArch;
    }

    pub fn asStr(): string {
        return switch (_) {
            .X86_64 => "x86_64",
            .Aarch64 => "aarch64",
            .Riscv64 => "riscv64",
        };
    }

    pub fn auditValue(): u32 {
        return switch (_) {
            .X86_64 => AUDIT_ARCH_X86_64,
            .Aarch64 => AUDIT_ARCH_AARCH64,
            .Riscv64 => AUDIT_ARCH_RISCV64,
        };
    }
}

pub enum SeccompActionTag {
    Allow,
    Errno,
    KillThread,
    KillProcess,
    Log,
    Trace,
    Trap,
}

/// Action returned by a seccomp-BPF filter when a syscall matches or mismatches.
pub union(SeccompActionTag) SeccompAction {
    Allow,
    Errno: u32,
    KillThread,
    KillProcess,
    Log,
    Trace: u32,
    Trap,

    pub static fn allow(): SeccompAction {
        return .Allow;
    }

    pub static fn errno(code: u32): SeccompAction {
        return SeccompAction{ .Errno = code };
    }

    pub static fn killThread(): SeccompAction {
        return .KillThread;
    }

    pub static fn killProcess(): SeccompAction {
        return .KillProcess;
    }

    pub static fn log(): SeccompAction {
        return .Log;
    }

    pub static fn trace(data: u32): SeccompAction {
        return SeccompAction{ .Trace = data };
    }

    pub static fn trap(): SeccompAction {
        return .Trap;
    }

    pub fn toBpfValue(): u32 {
        return switch (std.meta.activeTag(_)) {
            .Allow => SECCOMP_RET_ALLOW,
            .Errno => SECCOMP_RET_ERRNO | (_.Errno & SECCOMP_RET_DATA),
            .KillThread => SECCOMP_RET_KILL_THREAD,
            .KillProcess => SECCOMP_RET_KILL_PROCESS,
            .Log => SECCOMP_RET_LOG,
            .Trace => SECCOMP_RET_TRACE | (_.Trace & SECCOMP_RET_DATA),
            .Trap => SECCOMP_RET_TRAP,
        };
    }

    pub fn eql(other: SeccompAction): bool {
        return _.toBpfValue() == other.toBpfValue();
    }
}

/// Builds a non-branching cBPF statement instruction.
pub fn bpfStmt(code: u16, k: u32): SockFilter {
    return SockFilter{
        .code = code,
        .jt = 0,
        .jf = 0,
        .k = k,
    };
}

/// Builds a conditional/unconditional jump cBPF instruction.
pub fn bpfJump(code: u16, k: u32, jt: u8, jf: u8): SockFilter {
    return SockFilter{
        .code = code,
        .jt = jt,
        .jf = jf,
        .k = k,
    };
}

/// Emits the 3-instruction architecture validation header for `targetArch`.
pub fn buildArchValidation(targetArch: TargetArch): [3]SockFilter {
    return [
        bpfStmt(BPF_LD | BPF_W | BPF_ABS, SECCOMP_DATA_ARCH_OFFSET),
        bpfJump(BPF_JMP | BPF_JEQ | BPF_K, targetArch.auditValue(), 1, 0),
        bpfStmt(BPF_RET | BPF_K, SECCOMP_RET_KILL_PROCESS),
    ];
}

/// Executes a compiled classic BPF seccomp program against `data` and returns the SECCOMP_RET_* action word.
pub fn evaluateBpf(program: []const SockFilter, data: SeccompData): !u32 {
    if (program.len == 0 or program.len > BPF_MAX_LEN) {
        return error.BpfExecutionError;
    }
    let acc: u32 = 0;
    let pc: usize = 0;
    let steps: usize = 0;
    while (pc < program.len) {
        if (steps > BPF_MAX_LEN) {
            return error.BpfExecutionError;
        }
        steps += 1;
        const insn = program[pc];
        if (insn.code == (BPF_LD | BPF_W | BPF_ABS)) {
            acc = try data.readWord(insn.k);
            pc += 1;
        } else if (insn.code == (BPF_ALU | BPF_AND | BPF_K)) {
            acc = acc & insn.k;
            pc += 1;
        } else if (insn.code == (BPF_JMP | BPF_JA)) {
            pc += 1 + @as(usize, insn.k);
        } else if (insn.code == (BPF_JMP | BPF_JEQ | BPF_K)) {
            pc += 1 + @as(usize, if (acc == insn.k) insn.jt else insn.jf);
        } else if (insn.code == (BPF_JMP | BPF_JGT | BPF_K)) {
            pc += 1 + @as(usize, if (acc > insn.k) insn.jt else insn.jf);
        } else if (insn.code == (BPF_JMP | BPF_JGE | BPF_K)) {
            pc += 1 + @as(usize, if (acc >= insn.k) insn.jt else insn.jf);
        } else if (insn.code == (BPF_JMP | BPF_JSET | BPF_K)) {
            pc += 1 + @as(usize, if ((acc & insn.k) != 0) insn.jt else insn.jf);
        } else if (insn.code == (BPF_RET | BPF_K)) {
            return insn.k;
        } else {
            return error.BpfExecutionError;
        }
    }
    return error.BpfExecutionError;
}
