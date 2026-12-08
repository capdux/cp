// cap/test/testPkgSeccompiler.cp — Comprehensive unit tests for seccompiler package
import { test, expect } from "cap:test";
import {
    AUDIT_ARCH_X86_64,
    AUDIT_ARCH_AARCH64,
    AUDIT_ARCH_RISCV64,
    SECCOMP_RET_ALLOW,
    SECCOMP_RET_TRAP,
    SECCOMP_RET_ERRNO,
    SECCOMP_RET_KILL_PROCESS,
    SockFilter,
    SeccompData,
    TargetArch,
    SeccompAction,
    SeccompCmpArgLen,
    SeccompCmpOp,
    SeccompCondition,
    SeccompRule,
    SeccompFilter,
    BpfMap,
    SyscallTable,
    compileFromJson,
    evaluateBpf,
} from "seccompiler";

const std = @import("std");

test("seccompiler: TargetArch, SyscallTable across x86_64/aarch64/riscv64, and SeccompAction", () => {
    expect(try TargetArch.fromStr("x86_64")).toBe(TargetArch.X86_64);
    expect(try TargetArch.fromStr("aarch64")).toBe(TargetArch.Aarch64);
    expect(try TargetArch.fromStr("riscv64")).toBe(TargetArch.Riscv64);
    expect(TargetArch.fromStr("mips") == error.InvalidTargetArch).toBe(true);

    const tX64 = SyscallTable.init(.X86_64);
    expect(tX64.getSyscall("read").?).toBe(@as(i64, 0));
    expect(tX64.getSyscall("write").?).toBe(@as(i64, 1));
    expect(tX64.getSyscall("exit_group").?).toBe(@as(i64, 231));
    expect(std.mem.eql(u8, tX64.getSyscallName(1).?, "write")).toBe(true);

    const tArm = SyscallTable.init(.Aarch64);
    expect(tArm.getSyscall("read").?).toBe(@as(i64, 63));
    expect(tArm.getSyscall("write").?).toBe(@as(i64, 64));

    const tRv = SyscallTable.init(.Riscv64);
    expect(tRv.getSyscall("read").?).toBe(@as(i64, 63));
    expect(tRv.getSyscall("write").?).toBe(@as(i64, 64));

    expect(SeccompAction.allow().toBpfValue()).toBe(SECCOMP_RET_ALLOW);
    expect(SeccompAction.errno(13).toBpfValue()).toBe(SECCOMP_RET_ERRNO | 13);
});

test("seccompiler: SeccompFilter BPF codegen + cBPF VM evaluation (32-bit & 64-bit ops)", () => {
    const alloc = std.testing.allocator;

    // Identical actions rejected
    expect(SeccompFilter.init(alloc, .Allow, .Allow, .X86_64) == error.IdenticalActions).toBe(true);

    let filter = try SeccompFilter.init(alloc, .Trap, .Allow, .X86_64);
    defer filter.deinit();

    // Unconditional allow for read (nr=0)
    try filter.addSyscall(0);

    // Conditional allow for write (nr=1): arg0 == 1 (stdout) AND arg2 <= 4096 (Qword)
    const c1 = try SeccompCondition.init(0, .Dword, .Eq, 1);
    const c2 = try SeccompCondition.init(2, .Qword, .Le, 4096);
    const writeConds: [2]SeccompCondition = [c1, c2];
    let writeRule = try SeccompRule.init(alloc, &writeConds);
    defer writeRule.deinit();
    try filter.addRule(1, writeRule);

    // Second OR rule for write (nr=1): arg0 == 2 (stderr)
    const c3 = try SeccompCondition.init(0, .Dword, .Eq, 2);
    const stderrConds: [1]SeccompCondition = [c3];
    let stderrRule = try SeccompRule.init(alloc, &stderrConds);
    defer stderrRule.deinit();
    try filter.addRule(1, stderrRule);

    // MaskedEq 64-bit test on ioctl (nr=16): (arg1 & 0xFFFF0000_000000FF) == 0x12340000_00000055
    const mask64: u64 = 0xFFFF0000000000FF;
    const val64: u64 = 0x1234000000000055;
    const cMask = try SeccompCondition.init(1, .Qword, SeccompCmpOp.maskedEq(mask64), val64);
    const ioctlConds: [1]SeccompCondition = [cMask];
    let ioctlRule = try SeccompRule.init(alloc, &ioctlConds);
    defer ioctlRule.deinit();
    try filter.addRule(16, ioctlRule);

    const prog = try filter.compileToBpf(alloc);
    defer alloc.free(prog);

    const zeroArgs: [6]u64 = [0, 0, 0, 0, 0, 0];

    // Wrong arch -> KILL_PROCESS
    const wrongArch = SeccompData.init(.Aarch64, 0, zeroArgs);
    expect(try evaluateBpf(prog, wrongArch)).toBe(SECCOMP_RET_KILL_PROCESS);

    // Allowed read
    expect(try evaluateBpf(prog, SeccompData.init(.X86_64, 0, zeroArgs))).toBe(SECCOMP_RET_ALLOW);

    // Allowed write to stdout with len=1024
    const okWrite: [6]u64 = [1, 0x1000, 1024, 0, 0, 0];
    expect(try evaluateBpf(prog, SeccompData.init(.X86_64, 1, okWrite))).toBe(SECCOMP_RET_ALLOW);

    // Blocked write to stdout with len=8192 (> 4096)
    const bigWrite: [6]u64 = [1, 0x1000, 8192, 0, 0, 0];
    expect(try evaluateBpf(prog, SeccompData.init(.X86_64, 1, bigWrite))).toBe(SECCOMP_RET_TRAP);

    // Allowed write to stderr via OR rule
    const errWrite: [6]u64 = [2, 0x1000, 99999, 0, 0, 0];
    expect(try evaluateBpf(prog, SeccompData.init(.X86_64, 1, errWrite))).toBe(SECCOMP_RET_ALLOW);

    // Allowed ioctl with matching 64-bit masked bits
    const okIoctl: [6]u64 = [3, 0x1234ABCD12345655, 0, 0, 0, 0];
    expect(try evaluateBpf(prog, SeccompData.init(.X86_64, 16, okIoctl))).toBe(SECCOMP_RET_ALLOW);

    // Blocked ioctl with mismatching high word
    const badIoctl: [6]u64 = [3, 0x9999ABCD12345655, 0, 0, 0, 0];
    expect(try evaluateBpf(prog, SeccompData.init(.X86_64, 16, badIoctl))).toBe(SECCOMP_RET_TRAP);

    // Unlisted syscall -> Trap
    expect(try evaluateBpf(prog, SeccompData.init(.X86_64, 59, zeroArgs))).toBe(SECCOMP_RET_TRAP);
});

test("seccompiler: JSON policy frontend compilation and BpfMap binary roundtrip", () => {
    const alloc = std.testing.allocator;
    const policyJson =
        "{" ++
        "  \"vcpu\": {" ++
        "    \"default_action\": { \"errno\": 1 }," ++
        "    \"filter_action\": \"allow\"," ++
        "    \"filter\": [" ++
        "      { \"syscall\": \"read\" }," ++
        "      { \"syscall\": \"write\", \"args\": [ { \"index\": 0, \"type\": \"dword\", \"op\": \"ge\", \"val\": 1 }, { \"index\": 0, \"type\": \"dword\", \"op\": \"lt\", \"val\": 3 } ] }" ++
        "    ]" ++
        "  }" ++
        "}";

    let map = try compileFromJson(alloc, policyJson, .X86_64);
    defer map.deinit();
    expect(map.count()).toBe(@as(usize, 1));

    // Binary serialize & deserialize roundtrip
    const bin = try map.serializeBinaryAlloc(alloc);
    defer alloc.free(bin);
    let restored = try BpfMap.deserializeBinary(alloc, bin);
    defer restored.deinit();

    const prog = restored.get("vcpu").?;
    const fd1: [6]u64 = [1, 0, 0, 0, 0, 0];
    const fd3: [6]u64 = [3, 0, 0, 0, 0, 0];
    expect(try evaluateBpf(prog, SeccompData.init(.X86_64, 1, fd1))).toBe(SECCOMP_RET_ALLOW);
    expect(try evaluateBpf(prog, SeccompData.init(.X86_64, 1, fd3))).toBe(SECCOMP_RET_ERRNO | 1);
});
