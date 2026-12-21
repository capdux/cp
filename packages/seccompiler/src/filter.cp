// SeccompRule, SeccompFilter, BpfProgram, BpfMap, and binary serialization.
// Mirrors crates.io/seccompiler src/backend/rule.rs, src/backend/filter.rs, and src/lib.rs.

const std = @import("std");
import {
    SockFilter,
    TargetArch,
    SeccompAction,
    BPF_MAX_LEN,
    SECCOMP_DATA_NR_OFFSET,
    BPF_LD,
    BPF_JMP,
    BPF_RET,
    BPF_W,
    BPF_ABS,
    BPF_JA,
    BPF_JEQ,
    BPF_K,
    bpfStmt,
    bpfJump,
    buildArchValidation,
} from "./bpf.cp";
import { SeccompCondition } from "./condition.cp";

/// Conjunction (logical AND) of one or more `SeccompCondition`s for a syscall.
pub struct SeccompRule {
    allocator: std.mem.Allocator;
    pub conditions: std.ArrayListUnmanaged(SeccompCondition);

    pub static fn init(allocator: std.mem.Allocator, conds: []const SeccompCondition): !SeccompRule {
        if (conds.len == 0) {
            return error.EmptyRule;
        }
        let list = std.ArrayListUnmanaged(SeccompCondition).empty;
        errdefer list.deinit(allocator);
        try list.appendSlice(allocator, conds);
        return SeccompRule{
            .allocator = allocator,
            .conditions = list,
        };
    }

    pub fn deinit(*_) {
        _.conditions.deinit(_.allocator);
    }

    pub fn clone(allocator: std.mem.Allocator): !SeccompRule {
        return SeccompRule.init(allocator, _.conditions.items);
    }

    /// Compiles this rule (AND of all conditions) into cBPF instructions.
    /// - If ALL conditions pass: falls through to the instruction right after this rule block.
    /// - If ANY condition fails: jumps to `failJumpAfterRule` instructions past the end of this rule block.
    pub fn compileToBpf(allocator: std.mem.Allocator, failJumpAfterRule: usize): ![]SockFilter {
        // Compute total instructions remaining after each condition
        const n = _.conditions.items.len;
        let remAfter = try unsafe { allocator.alloc(usize, n) };
        defer { unsafe { allocator.free(remAfter); } }

        let acc: usize = 0;
        let i = n;
        while (i > 0) {
            i -= 1;
            remAfter[i] = acc;
            acc += _.conditions.items[i].bpfInstructionCount();
        }

        let out = std.ArrayListUnmanaged(SockFilter).empty;
        errdefer out.deinit(allocator);

        let k: usize = 0;
        while (k < n) : (k += 1) {
            const failDist = remAfter[k] + failJumpAfterRule;
            if (failDist > 250) {
                return error.FilterTooLarge;
            }
            const chunk = try _.conditions.items[k].compileToBpf(allocator, @as(u8, @intCast(failDist)));
            defer { unsafe { allocator.free(chunk); } }
            try out.appendSlice(allocator, chunk);
        }
        return out.toOwnedSlice(allocator);
    }
}

/// Rules associated with a single syscall number (logical OR of rules; empty list = unconditional match).
pub struct SyscallRuleSet {
    pub syscallNr: i64;
    pub rules: std.ArrayListUnmanaged(SeccompRule);

    pub static fn init(syscallNr: i64): SyscallRuleSet {
        return SyscallRuleSet{
            .syscallNr = syscallNr,
            .rules = std.ArrayListUnmanaged(SeccompRule).empty,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.rules.items.len) : (i += 1) {
            _.rules.items[i].deinit();
        }
        _.rules.deinit(allocator);
    }
}

/// Complete seccomp filter specification compiling into a Linux cBPF program (`[]SockFilter`).
pub struct SeccompFilter {
    allocator: std.mem.Allocator;
    pub mismatchAction: SeccompAction;
    pub matchAction: SeccompAction;
    pub targetArch: TargetArch;
    pub syscalls: std.ArrayListUnmanaged(SyscallRuleSet);

    pub static fn init(
        allocator: std.mem.Allocator,
        mismatchAction: SeccompAction,
        matchAction: SeccompAction,
        targetArch: TargetArch,
    ): !SeccompFilter {
        if (mismatchAction.eql(matchAction)) {
            return error.IdenticalActions;
        }
        return SeccompFilter{
            .allocator = allocator,
            .mismatchAction = mismatchAction,
            .matchAction = matchAction,
            .targetArch = targetArch,
            .syscalls = std.ArrayListUnmanaged(SyscallRuleSet).empty,
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.syscalls.items.len) : (i += 1) {
            _.syscalls.items[i].deinit(_.allocator);
        }
        _.syscalls.deinit(_.allocator);
    }

    /// Adds an unconditional rule matching `syscallNr` (no argument conditions).
    pub fn addSyscall(*_, syscallNr: i64): !void {
        if (_.findSyscall(syscallNr) != null) {
            return;
        }
        try _.syscalls.append(_.allocator, SyscallRuleSet.init(syscallNr));
    }

    /// Adds a conditional `SeccompRule` for `syscallNr` (OR'd with any existing rules for `syscallNr`).
    pub fn addRule(*_, syscallNr: i64, rule: SeccompRule): !void {
        const cloned = try rule.clone(_.allocator);
        errdefer {
            let r = cloned;
            r.deinit();
        }
        if (idx := _.findSyscall(syscallNr)) {
            try _.syscalls.items[idx].rules.append(_.allocator, cloned);
            return;
        }
        let set = SyscallRuleSet.init(syscallNr);
        errdefer set.deinit(_.allocator);
        try set.rules.append(_.allocator, cloned);
        try _.syscalls.append(_.allocator, set);
    }

    fn findSyscall(syscallNr: i64): usize? {
        let i: usize = 0;
        while (i < _.syscalls.items.len) : (i += 1) {
            if (_.syscalls.items[i].syscallNr == syscallNr) {
                return i;
            }
        }
        return null;
    }

    pub fn syscallCount(): usize {
        return _.syscalls.items.len;
    }

    /// Compiles this `SeccompFilter` into an owned Linux classic BPF instruction slice (`[]SockFilter`).
    pub fn compileToBpf(allocator: std.mem.Allocator): ![]SockFilter {
        let prog = std.ArrayListUnmanaged(SockFilter).empty;
        errdefer prog.deinit(allocator);

        // 1. Architecture validation header (3 instructions)
        const archHdr = buildArchValidation(_.targetArch);
        try prog.appendSlice(allocator, &archHdr);

        // If no syscalls registered, immediately return mismatchAction
        if (_.syscalls.items.len == 0) {
            try prog.append(allocator, bpfStmt(BPF_RET | BPF_K, _.mismatchAction.toBpfValue()));
            return prog.toOwnedSlice(allocator);
        }

        // 2. For each syscall: load nr, compare, and either return matchAction or evaluate OR-chain of rules.
        let i: usize = 0;
        while (i < _.syscalls.items.len) : (i += 1) {
            const set = _.syscalls.items[i];
            // Load syscall number into accumulator
            try prog.append(allocator, bpfStmt(BPF_LD | BPF_W | BPF_ABS, SECCOMP_DATA_NR_OFFSET));

            if (set.rules.items.len == 0) {
                // Unconditional match: if nr == syscallNr -> RET matchAction; else skip 1
                try prog.append(allocator, bpfJump(BPF_JMP | BPF_JEQ | BPF_K, @as(u32, @intCast(set.syscallNr)), 0, 1));
                try prog.append(allocator, bpfStmt(BPF_RET | BPF_K, _.matchAction.toBpfValue()));
            } else {
                // Build body for all OR rules of this syscall first so we know its exact length
                let body = std.ArrayListUnmanaged(SockFilter).empty;
                defer body.deinit(allocator);

                let ri: usize = 0;
                while (ri < set.rules.items.len) : (ri += 1) {
                    // On rule failure, jump 1 past the RET matchAction instruction to try the next rule (or next syscall)
                    const ruleBpf = try set.rules.items[ri].compileToBpf(allocator, 1);
                    defer { unsafe { allocator.free(ruleBpf); } }
                    try body.appendSlice(allocator, ruleBpf);
                    try body.append(allocator, bpfStmt(BPF_RET | BPF_K, _.matchAction.toBpfValue()));
                }

                if (body.items.len <= 255) {
                    try prog.append(allocator, bpfJump(BPF_JMP | BPF_JEQ | BPF_K, @as(u32, @intCast(set.syscallNr)), 0, @as(u8, @intCast(body.items.len))));
                } else {
                    // Long jump trampoline: JEQ -> +1 (into body), else JA over body
                    try prog.append(allocator, bpfJump(BPF_JMP | BPF_JEQ | BPF_K, @as(u32, @intCast(set.syscallNr)), 1, 0));
                    try prog.append(allocator, bpfStmt(BPF_JMP | BPF_JA, @as(u32, @intCast(body.items.len))));
                }
                try prog.appendSlice(allocator, body.items);
            }
        }

        // 3. Default fallback return mismatchAction
        try prog.append(allocator, bpfStmt(BPF_RET | BPF_K, _.mismatchAction.toBpfValue()));

        if (prog.items.len > BPF_MAX_LEN) {
            return error.FilterTooLarge;
        }
        return prog.toOwnedSlice(allocator);
    }
}

/// Named thread-to-BPF-program entry inside a `BpfMap`.
pub struct BpfMapEntry {
    pub threadName: []u8;
    pub program: []SockFilter;

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.threadName); }
        unsafe { allocator.free(_.program); }
    }
}

/// Collection of compiled seccomp-BPF programs indexed by thread name (mirrors `seccompiler::BpfMap`).
pub struct BpfMap {
    allocator: std.mem.Allocator;
    pub entries: std.ArrayListUnmanaged(BpfMapEntry);

    pub static fn init(allocator: std.mem.Allocator): BpfMap {
        return BpfMap{
            .allocator = allocator,
            .entries = std.ArrayListUnmanaged(BpfMapEntry).empty,
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            _.entries.items[i].deinit(_.allocator);
        }
        _.entries.deinit(_.allocator);
    }

    pub fn insert(*_, threadName: string, program: []const SockFilter): !void {
        const nameCopy = try unsafe { _.allocator.dupe(u8, threadName) };
        errdefer { unsafe { _.allocator.free(nameCopy); } }
        const progCopy = try unsafe { _.allocator.dupe(SockFilter, program) };
        errdefer { unsafe { _.allocator.free(progCopy); } }
        try _.entries.append(_.allocator, BpfMapEntry{
            .threadName = nameCopy,
            .program = progCopy,
        });
    }

    pub fn get(threadName: string): ([]const SockFilter)? {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            if (std.mem.eql(u8, _.entries.items[i].threadName, threadName)) {
                return _.entries.items[i].program;
            }
        }
        return null;
    }

    pub fn count(): usize {
        return _.entries.items.len;
    }

    /// Serializes this `BpfMap` into a compact little-endian binary format (compatible with offline compilation).
    /// Format: magic "SBPF" (4B) | entryCount (u32) | [ nameLen (u32) | name | insnCount (u32) | (code u16, jt u8, jf u8, k u32)* ]
    pub fn serializeBinaryAlloc(allocator: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(allocator);
        try out.appendSlice(allocator, "SBPF");
        try appendU32Le(allocator, &out, @as(u32, @intCast(_.entries.items.len)));
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            const e = _.entries.items[i];
            try appendU32Le(allocator, &out, @as(u32, @intCast(e.threadName.len)));
            try out.appendSlice(allocator, e.threadName);
            try appendU32Le(allocator, &out, @as(u32, @intCast(e.program.len)));
            let j: usize = 0;
            while (j < e.program.len) : (j += 1) {
                const sf = e.program[j];
                try appendU16Le(allocator, &out, sf.code);
                try out.append(allocator, sf.jt);
                try out.append(allocator, sf.jf);
                try appendU32Le(allocator, &out, sf.k);
            }
        }
        return out.toOwnedSlice(allocator);
    }

    /// Deserializes a binary `BpfMap` produced by `serializeBinaryAlloc`.
    pub static fn deserializeBinary(allocator: std.mem.Allocator, data: []const u8): !BpfMap {
        if (data.len < 8 or !std.mem.eql(u8, data[0..4], "SBPF")) {
            return error.InvalidBinary;
        }
        let map = BpfMap.init(allocator);
        errdefer map.deinit();

        let pos: usize = 4;
        const entryCount = std.mem.readInt(u32, data[pos .. pos + 4][0..4], .little);
        pos += 4;

        let i: u32 = 0;
        while (i < entryCount) : (i += 1) {
            if (pos + 4 > data.len) {
                return error.InvalidBinary;
            }
            const nameLen = std.mem.readInt(u32, data[pos .. pos + 4][0..4], .little);
            pos += 4;
            if (pos + nameLen + 4 > data.len) {
                return error.InvalidBinary;
            }
            const name = data[pos .. pos + nameLen];
            pos += nameLen;
            const insnCount = std.mem.readInt(u32, data[pos .. pos + 4][0..4], .little);
            pos += 4;
            if (insnCount > BPF_MAX_LEN or pos + @as(usize, insnCount) * 8 > data.len) {
                return error.InvalidBinary;
            }
            let prog = try unsafe { allocator.alloc(SockFilter, insnCount) };
            defer { unsafe { allocator.free(prog); } }
            let j: u32 = 0;
            while (j < insnCount) : (j += 1) {
                const code = std.mem.readInt(u16, data[pos .. pos + 2][0..2], .little);
                const jt = data[pos + 2];
                const jf = data[pos + 3];
                const k = std.mem.readInt(u32, data[pos + 4 .. pos + 8][0..4], .little);
                pos += 8;
                prog[j] = SockFilter{ .code = code, .jt = jt, .jf = jf, .k = k };
            }
            try map.insert(name, prog);
        }
        return map;
    }
}

fn appendU16Le(allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), v: u16): !void {
    let b: [2]u8 = undefined;
    std.mem.writeInt(u16, &b, v, .little);
    try out.appendSlice(allocator, &b);
}

fn appendU32Le(allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), v: u32): !void {
    let b: [4]u8 = undefined;
    std.mem.writeInt(u32, &b, v, .little);
    try out.appendSlice(allocator, &b);
}
