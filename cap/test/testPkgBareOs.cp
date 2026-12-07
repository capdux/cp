// Tests for bare-os (npm/bare-os@3.9.4)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    EOL,
    devNull,
    SignalConstants,
    PriorityConstants,
    platform,
    arch,
    endianness,
    osType,
    release,
    hostname,
    pid,
    ppid,
    availableParallelism,
    tmpdir,
    homedir,
    cwd,
    signalFromName,
    CpuUsage,
    cpuUsageDiff,
    validateProcessTitle,
    validatePriority,
    setEnv,
    getEnv,
    hasEnv,
    unsetEnv,
} from "bare-os";

test("bare-os: platform, arch, EOL, devNull, endianness, pid", () => {
    expect(std.mem.eql(u8, platform(), "linux")).toBe(true);
    expect(arch().len > 0).toBe(true);
    expect(std.mem.eql(u8, EOL, "\n")).toBe(true);
    expect(std.mem.eql(u8, devNull, "/dev/null")).toBe(true);
    const e = endianness();
    expect(std.mem.eql(u8, e, "LE") || std.mem.eql(u8, e, "BE")).toBe(true);
    expect(pid() > 0).toBe(true);
    expect(ppid() > 0).toBe(true);
    expect(availableParallelism() >= 1).toBe(true);
});

test("bare-os: homedir, tmpdir, hostname, osType, release, cwd", () => {
    const alloc = std.testing.allocator;
    const home = try homedir(alloc);
    defer alloc.free(home);
    expect(home.len > 0).toBe(true);

    const tmp = try tmpdir(alloc);
    defer alloc.free(tmp);
    expect(tmp.len > 0).toBe(true);

    const host = try hostname(alloc);
    defer alloc.free(host);
    expect(host.len > 0).toBe(true);

    const t = try osType(alloc);
    defer alloc.free(t);
    expect(std.mem.eql(u8, t, "Linux")).toBe(true);

    const rel = try release(alloc);
    defer alloc.free(rel);
    expect(rel.len > 0).toBe(true);

    const dir = try cwd(alloc);
    defer alloc.free(dir);
    expect(dir.len > 0 && dir[0] == '/').toBe(true);
});

test("bare-os: signals, priority, cpuUsageDiff, env", () => {
    const alloc = std.testing.allocator;
    expect(signalFromName("SIGTERM").?).toBe(SignalConstants.SIGTERM);
    expect(signalFromName("NO_SUCH_SIGNAL") == null).toBe(true);

    try validatePriority(PriorityConstants.PRIORITY_NORMAL);
    let bad_prio = false;
    validatePriority(99) catch { bad_prio = true; };
    expect(bad_prio).toBe(true);

    try validateProcessTitle("bare-worker");

    const diff = cpuUsageDiff(CpuUsage { user: 500, system: 200 }, CpuUsage { user: 100, system: 50 });
    expect(diff.user).toBe(400);
    expect(diff.system).toBe(150);

    try setEnv("BARE_OS_TEST_VAR", "hello_bare");
    expect(try hasEnv("BARE_OS_TEST_VAR")).toBe(true);
    const val = (try getEnv(alloc, "BARE_OS_TEST_VAR")).?;
    defer alloc.free(val);
    expect(std.mem.eql(u8, val, "hello_bare")).toBe(true);
    try unsetEnv("BARE_OS_TEST_VAR");
    expect(try hasEnv("BARE_OS_TEST_VAR")).toBe(false);
});
