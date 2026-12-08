// SeccompCondition: 32-bit (Dword) and 64-bit (Qword) syscall argument comparison to cBPF compiler.
// Mirrors crates.io/seccompiler src/backend/condition.rs.

const std = @import("std");
import {
    SockFilter,
    ARG_NUMBER_MAX,
    SECCOMP_DATA_ARGS_OFFSET,
    SECCOMP_DATA_ARG_SIZE,
    BPF_LD,
    BPF_ALU,
    BPF_JMP,
    BPF_W,
    BPF_ABS,
    BPF_AND,
    BPF_JEQ,
    BPF_JGT,
    BPF_JGE,
    BPF_K,
    bpfStmt,
    bpfJump,
} from "./bpf.cp";

/// Argument comparison width: 4-byte Dword or 8-byte Qword.
pub enum SeccompCmpArgLen {
    Dword,
    Qword,

    pub static fn fromStr(s: string): !SeccompCmpArgLen {
        if (std.mem.eql(u8, s, "dword")) {
            return .Dword;
        }
        if (std.mem.eql(u8, s, "qword")) {
            return .Qword;
        }
        return error.InvalidArgLen;
    }
}

pub enum SeccompCmpOpTag {
    Eq,
    Ge,
    Gt,
    Le,
    Lt,
    MaskedEq,
    Ne,
}

/// Comparison operator applied to a syscall argument.
pub union(SeccompCmpOpTag) SeccompCmpOp {
    Eq,
    Ge,
    Gt,
    Le,
    Lt,
    MaskedEq: u64,
    Ne,

    pub static fn eq(): SeccompCmpOp {
        return .Eq;
    }

    pub static fn ge(): SeccompCmpOp {
        return .Ge;
    }

    pub static fn gt(): SeccompCmpOp {
        return .Gt;
    }

    pub static fn le(): SeccompCmpOp {
        return .Le;
    }

    pub static fn lt(): SeccompCmpOp {
        return .Lt;
    }

    pub static fn maskedEq(mask: u64): SeccompCmpOp {
        return SeccompCmpOp{ .MaskedEq = mask };
    }

    pub static fn ne(): SeccompCmpOp {
        return .Ne;
    }
}

/// Condition restricting a single syscall argument (`arg[index] <op> value`).
pub struct SeccompCondition {
    pub argNumber: u8;
    pub argLen: SeccompCmpArgLen;
    pub operator: SeccompCmpOp;
    pub value: u64;

    pub static fn init(argNumber: u8, argLen: SeccompCmpArgLen, operator: SeccompCmpOp, value: u64): !SeccompCondition {
        if (argNumber > ARG_NUMBER_MAX) {
            return error.InvalidArgumentNumber;
        }
        return SeccompCondition{
            .argNumber = argNumber,
            .argLen = argLen,
            .operator = operator,
            .value = value,
        };
    }

    /// Byte offset of the low 32-bit word of `args[argNumber]` in `struct seccomp_data` (little-endian).
    pub fn lowWordOffset(): u32 {
        return SECCOMP_DATA_ARGS_OFFSET + @as(u32, _.argNumber) * SECCOMP_DATA_ARG_SIZE;
    }

    /// Byte offset of the high 32-bit word of `args[argNumber]` in `struct seccomp_data` (little-endian).
    pub fn highWordOffset(): u32 {
        return _.lowWordOffset() + 4;
    }

    /// Compiles this condition into a cBPF instruction sequence.
    /// Semantics of emitted block:
    /// - If the condition PASSES, execution falls through past the end of this block (`next_offset = 0`).
    /// - If the condition FAILS, execution jumps to `failJumpOffset` instructions past the end of this block.
    pub fn compileToBpf(allocator: std.mem.Allocator, failJumpOffset: u8): ![]SockFilter {
        let out = std.ArrayListUnmanaged(SockFilter).empty;
        errdefer out.deinit(allocator);

        const loOff = _.lowWordOffset();
        const hiOff = _.highWordOffset();
        const loVal: u32 = @as(u32, @truncate(_.value));
        const hiVal: u32 = @as(u32, @truncate(_.value >> 32));

        if (_.argLen == .Dword) {
            try out.append(allocator, bpfStmt(BPF_LD | BPF_W | BPF_ABS, loOff));
            switch (std.meta.activeTag(_.operator)) {
                .Eq => {
                    try out.append(allocator, bpfJump(BPF_JMP | BPF_JEQ | BPF_K, loVal, 0, failJumpOffset));
                },
                .Ne => {
                    try out.append(allocator, bpfJump(BPF_JMP | BPF_JEQ | BPF_K, loVal, failJumpOffset, 0));
                },
                .Gt => {
                    try out.append(allocator, bpfJump(BPF_JMP | BPF_JGT | BPF_K, loVal, 0, failJumpOffset));
                },
                .Ge => {
                    try out.append(allocator, bpfJump(BPF_JMP | BPF_JGE | BPF_K, loVal, 0, failJumpOffset));
                },
                .Lt => {
                    // arg < val  <==>  !(arg >= val)
                    try out.append(allocator, bpfJump(BPF_JMP | BPF_JGE | BPF_K, loVal, failJumpOffset, 0));
                },
                .Le => {
                    // arg <= val  <==>  !(arg > val)
                    try out.append(allocator, bpfJump(BPF_JMP | BPF_JGT | BPF_K, loVal, failJumpOffset, 0));
                },
                .MaskedEq => {
                    const loMask: u32 = @as(u32, @truncate(_.operator.MaskedEq));
                    try out.append(allocator, bpfStmt(BPF_ALU | BPF_AND | BPF_K, loMask));
                    try out.append(allocator, bpfJump(BPF_JMP | BPF_JEQ | BPF_K, loVal & loMask, 0, failJumpOffset));
                },
            }
            return out.toOwnedSlice(allocator);
        }

        // 64-bit Qword comparison (split into high 32-bit word + low 32-bit word)
        switch (std.meta.activeTag(_.operator)) {
            .Eq => {
                // LD hi; JEQ hiVal -> +0 else fail+2; LD lo; JEQ loVal -> +0 else fail
                try out.append(allocator, bpfStmt(BPF_LD | BPF_W | BPF_ABS, hiOff));
                try out.append(allocator, bpfJump(BPF_JMP | BPF_JEQ | BPF_K, hiVal, 0, failJumpOffset + 2));
                try out.append(allocator, bpfStmt(BPF_LD | BPF_W | BPF_ABS, loOff));
                try out.append(allocator, bpfJump(BPF_JMP | BPF_JEQ | BPF_K, loVal, 0, failJumpOffset));
            },
            .Ne => {
                // LD hi; JEQ hiVal -> +0 else pass(+2); LD lo; JEQ loVal -> fail else pass(0)
                try out.append(allocator, bpfStmt(BPF_LD | BPF_W | BPF_ABS, hiOff));
                try out.append(allocator, bpfJump(BPF_JMP | BPF_JEQ | BPF_K, hiVal, 0, 2));
                try out.append(allocator, bpfStmt(BPF_LD | BPF_W | BPF_ABS, loOff));
                try out.append(allocator, bpfJump(BPF_JMP | BPF_JEQ | BPF_K, loVal, failJumpOffset, 0));
            },
            .Gt => {
                // hi > hiVal => pass(+3); hi == hiVal => check lo > loVal; else fail
                try out.append(allocator, bpfStmt(BPF_LD | BPF_W | BPF_ABS, hiOff));
                try out.append(allocator, bpfJump(BPF_JMP | BPF_JGT | BPF_K, hiVal, 3, 0));
                try out.append(allocator, bpfJump(BPF_JMP | BPF_JEQ | BPF_K, hiVal, 0, failJumpOffset + 2));
                try out.append(allocator, bpfStmt(BPF_LD | BPF_W | BPF_ABS, loOff));
                try out.append(allocator, bpfJump(BPF_JMP | BPF_JGT | BPF_K, loVal, 0, failJumpOffset));
            },
            .Ge => {
                // hi > hiVal => pass(+3); hi == hiVal => check lo >= loVal; else fail
                try out.append(allocator, bpfStmt(BPF_LD | BPF_W | BPF_ABS, hiOff));
                try out.append(allocator, bpfJump(BPF_JMP | BPF_JGT | BPF_K, hiVal, 3, 0));
                try out.append(allocator, bpfJump(BPF_JMP | BPF_JEQ | BPF_K, hiVal, 0, failJumpOffset + 2));
                try out.append(allocator, bpfStmt(BPF_LD | BPF_W | BPF_ABS, loOff));
                try out.append(allocator, bpfJump(BPF_JMP | BPF_JGE | BPF_K, loVal, 0, failJumpOffset));
            },
            .Lt => {
                // !(arg >= val): hi > hiVal => fail(+3); hi == hiVal => check !(lo >= loVal); else pass(+2)
                try out.append(allocator, bpfStmt(BPF_LD | BPF_W | BPF_ABS, hiOff));
                try out.append(allocator, bpfJump(BPF_JMP | BPF_JGT | BPF_K, hiVal, failJumpOffset + 3, 0));
                try out.append(allocator, bpfJump(BPF_JMP | BPF_JEQ | BPF_K, hiVal, 0, 2));
                try out.append(allocator, bpfStmt(BPF_LD | BPF_W | BPF_ABS, loOff));
                try out.append(allocator, bpfJump(BPF_JMP | BPF_JGE | BPF_K, loVal, failJumpOffset, 0));
            },
            .Le => {
                // !(arg > val): hi > hiVal => fail(+3); hi == hiVal => check !(lo > loVal); else pass(+2)
                try out.append(allocator, bpfStmt(BPF_LD | BPF_W | BPF_ABS, hiOff));
                try out.append(allocator, bpfJump(BPF_JMP | BPF_JGT | BPF_K, hiVal, failJumpOffset + 3, 0));
                try out.append(allocator, bpfJump(BPF_JMP | BPF_JEQ | BPF_K, hiVal, 0, 2));
                try out.append(allocator, bpfStmt(BPF_LD | BPF_W | BPF_ABS, loOff));
                try out.append(allocator, bpfJump(BPF_JMP | BPF_JGT | BPF_K, loVal, failJumpOffset, 0));
            },
            .MaskedEq => {
                const mask = _.operator.MaskedEq;
                const loMask: u32 = @as(u32, @truncate(mask));
                const hiMask: u32 = @as(u32, @truncate(mask >> 32));
                try out.append(allocator, bpfStmt(BPF_LD | BPF_W | BPF_ABS, hiOff));
                try out.append(allocator, bpfStmt(BPF_ALU | BPF_AND | BPF_K, hiMask));
                try out.append(allocator, bpfJump(BPF_JMP | BPF_JEQ | BPF_K, hiVal & hiMask, 0, failJumpOffset + 3));
                try out.append(allocator, bpfStmt(BPF_LD | BPF_W | BPF_ABS, loOff));
                try out.append(allocator, bpfStmt(BPF_ALU | BPF_AND | BPF_K, loMask));
                try out.append(allocator, bpfJump(BPF_JMP | BPF_JEQ | BPF_K, loVal & loMask, 0, failJumpOffset));
            },
        }
        return out.toOwnedSlice(allocator);
    }

    /// Returns the exact number of cBPF instructions emitted by `compileToBpf`.
    pub fn bpfInstructionCount(): usize {
        if (_.argLen == .Dword) {
            return if (std.meta.activeTag(_.operator) == .MaskedEq) 3 else 2;
        }
        return switch (std.meta.activeTag(_.operator)) {
            .Eq, .Ne => 4,
            .Gt, .Ge, .Lt, .Le => 5,
            .MaskedEq => 6,
        };
    }
}
