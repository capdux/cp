// Source: npm/bare-os@3.9.4 (https://github.com/holepunchto/bare-os, Apache-2.0) | Upstream LOC: 304 -> CP LOC: 301 (99.0%)
const std = @import("std");
const builtin = @import("builtin");
import {
    UnameInfo,
    getpid,
    getppid,
    getuid,
    getgid,
    uname,
    pageSize,
    cpuCount,
    kill as sysKill,
    fromName as sysSignalFromName,
} from "cap:sys";
import { osTmpdir } from "os-tmpdir";
import { homeDir } from "xdg-home";

pub const EOL: []const u8 = if (builtin.os.tag == .windows) "\r\n" else "\n";
pub const devNull: []const u8 = if (builtin.os.tag == .windows) "\\\\.\\nul" else "/dev/null";

pub const SignalConstants = struct {
    pub const SIGHUP: i32 = 1;
    pub const SIGINT: i32 = 2;
    pub const SIGQUIT: i32 = 3;
    pub const SIGILL: i32 = 4;
    pub const SIGTRAP: i32 = 5;
    pub const SIGABRT: i32 = 6;
    pub const SIGBUS: i32 = 7;
    pub const SIGFPE: i32 = 8;
    pub const SIGKILL: i32 = 9;
    pub const SIGUSR1: i32 = 10;
    pub const SIGSEGV: i32 = 11;
    pub const SIGUSR2: i32 = 12;
    pub const SIGPIPE: i32 = 13;
    pub const SIGALRM: i32 = 14;
    pub const SIGTERM: i32 = 15;
    pub const SIGCHLD: i32 = 17;
    pub const SIGCONT: i32 = 18;
    pub const SIGSTOP: i32 = 19;
    pub const SIGTSTP: i32 = 20;
    pub const SIGTTIN: i32 = 21;
    pub const SIGTTOU: i32 = 22;
    pub const SIGURG: i32 = 23;
    pub const SIGXCPU: i32 = 24;
    pub const SIGXFSZ: i32 = 25;
    pub const SIGVTALRM: i32 = 26;
    pub const SIGPROF: i32 = 27;
    pub const SIGWINCH: i32 = 28;
    pub const SIGIO: i32 = 29;
    pub const SIGSYS: i32 = 31;
};

pub const PriorityConstants = struct {
    pub const PRIORITY_LOW: i32 = 19;
    pub const PRIORITY_BELOW_NORMAL: i32 = 10;
    pub const PRIORITY_NORMAL: i32 = 0;
    pub const PRIORITY_ABOVE_NORMAL: i32 = -7;
    pub const PRIORITY_HIGH: i32 = -14;
    pub const PRIORITY_HIGHEST: i32 = -20;
};

pub const OSErrorCode = enum {
    UNKNOWN_SIGNAL,
    TITLE_OVERFLOW,
    INVALID_ARGUMENT,
    NULL_BYTE_NOT_ALLOWED,
    OUT_OF_RANGE,
    SYSCALL_FAILED,
};

pub struct OSErrorInfo {
    pub name: []const u8 = "OSError",
    pub code: OSErrorCode,
    pub msg: []const u8,

    pub static fn unknownSignal(msg: []const u8): OSErrorInfo {
        return OSErrorInfo { name: "OSError", code: .UNKNOWN_SIGNAL, msg: msg };
    }

    pub static fn titleOverflow(msg: []const u8): OSErrorInfo {
        return OSErrorInfo { name: "OSError", code: .TITLE_OVERFLOW, msg: msg };
    }
}

pub fn platform(): []const u8 {
    return switch (builtin.os.tag) {
        .linux => "linux",
        .macos => "darwin",
        .windows => "win32",
        .freebsd => "freebsd",
        .openbsd => "openbsd",
        .netbsd => "netbsd",
        .ios => "ios",
        else => @tagName(builtin.os.tag),
    };
}

pub fn arch(): []const u8 {
    return switch (builtin.cpu.arch) {
        .x86_64 => "x64",
        .x86 => "ia32",
        .aarch64 => "arm64",
        .arm => "arm",
        .riscv64 => "riscv64",
        .mips, .mipsel => "mips",
        .powerpc64, .powerpc64le => "ppc64",
        .s390x => "s390x",
        else => @tagName(builtin.cpu.arch),
    };
}

pub fn endianness(): []const u8 {
    return if (builtin.cpu.arch.endian() == .little) "LE" else "BE";
}

pub fn osType(allocator: std.mem.Allocator): ![]u8 {
    let info: UnameInfo = try uname();
    return unsafe { allocator.dupe(u8, info.sysnameStr()) };
}

pub fn release(allocator: std.mem.Allocator): ![]u8 {
    let info: UnameInfo = try uname();
    return unsafe { allocator.dupe(u8, info.releaseStr()) };
}

pub fn version(allocator: std.mem.Allocator): ![]u8 {
    let info: UnameInfo = try uname();
    return unsafe { allocator.dupe(u8, info.versionStr()) };
}

pub fn machine(allocator: std.mem.Allocator): ![]u8 {
    let info: UnameInfo = try uname();
    return unsafe { allocator.dupe(u8, info.machineStr()) };
}

pub fn hostname(allocator: std.mem.Allocator): ![]u8 {
    let info: UnameInfo = try uname();
    return unsafe { allocator.dupe(u8, info.nodenameStr()) };
}

pub fn pid(): i32 {
    return getpid();
}

pub fn ppid(): i32 {
    return getppid();
}

pub fn uid(): u32 {
    return getuid();
}

pub fn gid(): u32 {
    return getgid();
}

pub fn availableParallelism(): usize {
    return cpuCount();
}

pub fn memPageSize(): usize {
    return pageSize();
}

pub fn tmpdir(allocator: std.mem.Allocator): ![]u8 {
    return osTmpdir(allocator);
}

pub fn homedir(allocator: std.mem.Allocator): ![]u8 {
    if (h := try homeDir(allocator)) {
        return h;
    }
    return unsafe { allocator.dupe(u8, "/") };
}

pub fn cwd(allocator: std.mem.Allocator): ![]u8 {
    let buf: [4096]u8 = undefined;
    const rc = std.os.linux.getcwd(&buf, buf.len);
    const signed: isize = @bitCast(rc);
    if (signed <= 0) return error.GetCwdFailed;
    const len: usize = @intCast(rc - 1);
    return unsafe { allocator.dupe(u8, buf[0..len]) };
}

pub fn chdir(dir: []const u8): !void {
    try validateNoNullBytes(dir);
    let buf: [4096]u8 = undefined;
    if (dir.len >= buf.len) return error.NameTooLong;
    @memcpy(buf[0..dir.len], dir);
    buf[dir.len] = 0;
    const z: [*:0]const u8 = buf[0..dir.len :0].ptr;
    const rc = std.os.linux.chdir(z);
    const signed: isize = @bitCast(rc);
    if (signed < 0) return error.ChdirFailed;
}

pub fn signalFromName(name: []const u8): i32? {
    if (sig := sysSignalFromName(name)) {
        return @intFromEnum(sig);
    }
    if (std.mem.eql(u8, name, "SIGHUP")) return SignalConstants.SIGHUP;
    if (std.mem.eql(u8, name, "SIGINT")) return SignalConstants.SIGINT;
    if (std.mem.eql(u8, name, "SIGKILL")) return SignalConstants.SIGKILL;
    if (std.mem.eql(u8, name, "SIGTERM")) return SignalConstants.SIGTERM;
    if (std.mem.eql(u8, name, "SIGUSR1")) return SignalConstants.SIGUSR1;
    if (std.mem.eql(u8, name, "SIGUSR2")) return SignalConstants.SIGUSR2;
    return null;
}

pub fn kill(target_pid: i32, sig: i32): !void {
    return sysKill(target_pid, sig);
}

pub fn killByName(target_pid: i32, sig_name: []const u8): !void {
    const sig = signalFromName(sig_name) orelse return error.UnknownSignal;
    return sysKill(target_pid, sig);
}

pub struct CpuUsage {
    pub user: u64 = 0,
    pub system: u64 = 0,
}

pub fn cpuUsageDiff(current: CpuUsage, previous: CpuUsage?): CpuUsage {
    if (prev := previous) {
        return CpuUsage {
            user: if (current.user >= prev.user) current.user - prev.user else 0,
            system: if (current.system >= prev.system) current.system - prev.system else 0,
        };
    }
    return current;
}

pub fn validateNoNullBytes(value: []const u8): !void {
    for (b of value) {
        if (b == 0) return error.NullByteNotAllowed;
    }
}

pub fn validateProcessTitle(title: []const u8): !void {
    try validateNoNullBytes(title);
    if (title.len >= 256) return error.TitleOverflow;
}

pub fn validatePriority(priority: i32): !void {
    if (priority < PriorityConstants.PRIORITY_HIGHEST || priority > PriorityConstants.PRIORITY_LOW) {
        return error.PriorityOutOfRange;
    }
}

pub fn getEnv(allocator: std.mem.Allocator, name: []const u8): !([]u8)? {
    try validateNoNullBytes(name);
    let key_buf: [512]u8 = undefined;
    if (name.len >= key_buf.len) return error.NameTooLong;
    @memcpy(key_buf[0..name.len], name);
    key_buf[name.len] = 0;
    const z: [*:0]const u8 = key_buf[0..name.len :0].ptr;
    const raw = std.c.getenv(z) orelse return null;
    return try unsafe { allocator.dupe(u8, std.mem.span(raw)) };
}

pub fn hasEnv(name: []const u8): !bool {
    try validateNoNullBytes(name);
    let key_buf: [512]u8 = undefined;
    if (name.len >= key_buf.len) return error.NameTooLong;
    @memcpy(key_buf[0..name.len], name);
    key_buf[name.len] = 0;
    const z: [*:0]const u8 = key_buf[0..name.len :0].ptr;
    return std.c.getenv(z) != null;
}

@c {
    fn setenv(name: [*:0]const u8, value: [*:0]const u8, overwrite: c_int): c_int;
    fn unsetenv(name: [*:0]const u8): c_int;
}

pub fn setEnv(name: []const u8, value: []const u8): !void {
    try validateNoNullBytes(name);
    try validateNoNullBytes(value);
    let kbuf: [512]u8 = undefined;
    let vbuf: [4096]u8 = undefined;
    if (name.len >= kbuf.len || value.len >= vbuf.len) return error.NameTooLong;
    @memcpy(kbuf[0..name.len], name);
    kbuf[name.len] = 0;
    @memcpy(vbuf[0..value.len], value);
    vbuf[value.len] = 0;
    const kz: [*:0]const u8 = kbuf[0..name.len :0].ptr;
    const vz: [*:0]const u8 = vbuf[0..value.len :0].ptr;
    if (setenv(kz, vz, 1) != 0) return error.SetEnvFailed;
}

pub fn unsetEnv(name: []const u8): !void {
    try validateNoNullBytes(name);
    let kbuf: [512]u8 = undefined;
    if (name.len >= kbuf.len) return error.NameTooLong;
    @memcpy(kbuf[0..name.len], name);
    kbuf[name.len] = 0;
    const kz: [*:0]const u8 = kbuf[0..name.len :0].ptr;
    if (unsetenv(kz) != 0) return error.UnsetEnvFailed;
}
