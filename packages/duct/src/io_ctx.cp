// I/O redirection context, pipes, capture contexts, status precedence, and Output.
// Ported 1:1 from crates.io/duct@1.1.2 src/lib.rs (IoValue, IoContext, OutputCaptureContext, WaitMode).

import { ExitStatus } from "../../shared-child/src/index.cp";
import { EnvMap } from "./env_name.cp";
import mutexMod from "cap:sync/mutex";

const std = @import("std");
const c = std.c;
const Mutex = mutexMod.Mutex;

const O_RDONLY: c_int = 0;
const O_WRONLY: c_int = 1;
const O_CREAT: c_int = 0o100;
const O_TRUNC: c_int = 0o1000;
const O_CLOEXEC: c_int = 0o2000000;
const F_SETFD: c_int = 2;
const FD_CLOEXEC: c_int = 1;
const EINTR_CODE: c_int = 4;
const EPIPE_CODE: c_int = 32;

/// Owned process output returned by `Expression.run()`, `Handle.waitOutput()`, etc.
pub struct Output {
    pub status: ExitStatus,
    pub stdout: []u8,
    pub stderr: []u8,
    pub allocator: std.mem.Allocator,

    pub static fn init(allocator: std.mem.Allocator, status: ExitStatus, stdout_data: []u8, stderr_data: []u8): Output {
        return Output {
            status: status,
            stdout: stdout_data,
            stderr: stderr_data,
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        if (_.stdout.len > 0) _.allocator.free(_.stdout);
        if (_.stderr.len > 0) _.allocator.free(_.stderr);
        _.stdout = &.{};
        _.stderr = &.{};
    }

    pub fn success(): bool {
        return _.status.success();
    }

    pub fn stdoutStr(): []const u8 {
        return _.stdout;
    }

    pub fn stderrStr(): []const u8 {
        return _.stderr;
    }
}

/// Wait mode controlling whether `wait` blocks, polls (`tryWait`), or uses a deadline.
pub enum WaitModeKind {
    Blocking,
    NonBlocking,
    Deadline,
}

/// Wait mode descriptor (`duct::WaitMode`).
pub struct WaitMode {
    pub kind: WaitModeKind,
    pub deadline_ns: i128,

    pub static fn blocking(): WaitMode {
        return WaitMode { kind: WaitModeKind.Blocking, deadline_ns: 0 };
    }

    pub static fn nonBlocking(): WaitMode {
        return WaitMode { kind: WaitModeKind.NonBlocking, deadline_ns: 0 };
    }

    pub static fn deadline(deadline_ns: i128): WaitMode {
        return WaitMode { kind: WaitModeKind.Deadline, deadline_ns: deadline_ns };
    }

    pub fn isBlocking(): bool {
        return _.kind == WaitModeKind.Blocking;
    }
}

/// Status of an evaluated expression plus whether `unchecked()` was applied.
pub struct ExpressionStatus {
    pub status: ExitStatus,
    pub checked: bool,
    pub command_desc: []const u8,

    pub static fn init(status: ExitStatus, checked: bool, desc: []const u8): ExpressionStatus {
        return ExpressionStatus { status: status, checked: checked, command_desc: desc };
    }

    pub fn isCheckedError(): bool {
        return _.checked and !_.status.success();
    }

    pub fn check(): !ExitStatus {
        if (_.isCheckedError()) return error.NonZeroExitStatus;
        return _.status;
    }
}

/// Pipeline exit status precedence (`duct::pipe_status_precedence`).
/// If the right side has a checked error, it wins; else if the left side has a checked error,
/// left wins; otherwise the rightmost status wins (matching `duct` semantics).
pub fn pipeStatusPrecedence(left: ExpressionStatus, right: ExpressionStatus): ExpressionStatus {
    if (right.isCheckedError()) return right;
    if (left.isCheckedError()) return left;
    return right;
}

/// Target for a single standard stream (`stdin`, `stdout`, or `stderr`).
pub enum IoValueKind {
    ParentStdin,
    ParentStdout,
    ParentStderr,
    Null,
    Fd,
    Capture,
}

/// Describes how a child process's stdin/stdout/stderr descriptor is wired (`duct::IoValue`).
pub struct IoValue {
    pub kind: IoValueKind,
    pub fd: i32,
    pub owned: bool,

    pub static fn parentStdin(): IoValue {
        return IoValue { kind: IoValueKind.ParentStdin, fd: 0, owned: false };
    }

    pub static fn parentStdout(): IoValue {
        return IoValue { kind: IoValueKind.ParentStdout, fd: 1, owned: false };
    }

    pub static fn parentStderr(): IoValue {
        return IoValue { kind: IoValueKind.ParentStderr, fd: 2, owned: false };
    }

    pub static fn nullStream(): IoValue {
        return IoValue { kind: IoValueKind.Null, fd: -1, owned: false };
    }

    pub static fn fromFd(fd: i32, owned: bool): IoValue {
        return IoValue { kind: IoValueKind.Fd, fd: fd, owned: owned };
    }

    pub static fn capture(): IoValue {
        return IoValue { kind: IoValueKind.Capture, fd: -1, owned: false };
    }

    pub fn closeIfOwned(*_) {
        if (_.owned and _.fd >= 0) {
            * = unsafe { c.close(_.fd) };
            _.fd = -1;
            _.owned = false;
        }
    }
}

/// Pair of OS pipe file descriptors `(read_fd, write_fd)` with `O_CLOEXEC`.
pub struct PipePair {
    pub read_fd: i32,
    pub write_fd: i32,

    pub fn closeRead(*_) {
        if (_.read_fd >= 0) {
            * = unsafe { c.close(_.read_fd) };
            _.read_fd = -1;
        }
    }

    pub fn closeWrite(*_) {
        if (_.write_fd >= 0) {
            * = unsafe { c.close(_.write_fd) };
            _.write_fd = -1;
        }
    }

    pub fn closeBoth(*_) {
        _.closeRead();
        _.closeWrite();
    }
}

/// Global mutex guarding pipe creation + spawn to prevent FD leaks across concurrent spawns.
let PIPE_SPAWN_MUTEX: Mutex = Mutex {};

pub fn dupeZ(allocator: std.mem.Allocator, s: []const u8): ![:0]u8 {
    let out = try allocator.allocSentinel(u8, s.len, 0);
    std.mem.copyForwards(u8, out[0..s.len], s);
    return out;
}

pub fn lockPipeAndSpawn() {
    PIPE_SPAWN_MUTEX.lock();
}

pub fn unlockPipeAndSpawn() {
    PIPE_SPAWN_MUTEX.unlock();
}

/// Open an OS pipe with `CLOEXEC` set on both ends (`duct::open_pipe_protected`).
pub fn openPipeProtected(): !PipePair {
    PIPE_SPAWN_MUTEX.lock();
    defer PIPE_SPAWN_MUTEX.unlock();
    let fds: [2]c_int = [-1, -1];
    const rc = unsafe { c.pipe(&fds) };
    if (rc != 0) return error.PipeFailed;
    * = unsafe { c.fcntl(fds[0], F_SETFD, FD_CLOEXEC) };
    * = unsafe { c.fcntl(fds[1], F_SETFD, FD_CLOEXEC) };
    return PipePair { read_fd: @intCast(fds[0]), write_fd: @intCast(fds[1]) };
}

/// Open `/dev/null` for reading or writing with `CLOEXEC`.
pub fn openDevNull(writable: bool): !i32 {
    const flags: c_int = (if (writable) O_WRONLY else O_RDONLY) | O_CLOEXEC;
    const fd = unsafe { c.open("/dev/null", @bitCast(flags), @as(c_uint, 0)) };
    if (fd < 0) return error.OpenDevNullFailed;
    return @intCast(fd);
}

/// Open a file path for reading (stdin redirection) with `CLOEXEC`.
pub fn openFileRead(allocator: std.mem.Allocator, path: []const u8): !i32 {
    const zpath = try dupeZ(allocator, path);
    defer allocator.free(zpath);
    const flags: c_int = O_RDONLY | O_CLOEXEC;
    const fd = unsafe { c.open(zpath.ptr, @bitCast(flags), @as(c_uint, 0)) };
    if (fd < 0) return error.OpenFileFailed;
    return @intCast(fd);
}

/// Open/create/truncate a file path for writing (stdout/stderr redirection) with `CLOEXEC`.
pub fn openFileWrite(allocator: std.mem.Allocator, path: []const u8): !i32 {
    const zpath = try dupeZ(allocator, path);
    defer allocator.free(zpath);
    const flags: c_int = O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC;
    const fd = unsafe { c.open(zpath.ptr, @bitCast(flags), @as(c_uint, 0o666)) };
    if (fd < 0) return error.OpenFileFailed;
    return @intCast(fd);
}

/// Read all bytes from a POSIX file descriptor into an owned buffer until EOF.
pub fn readAllFd(allocator: std.mem.Allocator, fd: i32): ![]u8 {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);
    let chunk: [4096]u8 = undefined;
    while (true) {
        const n = unsafe { c.read(fd, chunk[0..].ptr, chunk.len) };
        if (n < 0) {
            const err_no = unsafe { c._errno().* };
            if (err_no == EINTR_CODE) continue;
            return error.ReadFailed;
        }
        if (n == 0) break;
        const cnt: usize = @intCast(n);
        try out.appendSlice(allocator, chunk[0..cnt]);
    }
    return try out.toOwnedSlice(allocator);
}

/// Write all bytes to a POSIX file descriptor, ignoring `EPIPE` (closed reader, matching `duct`).
pub fn writeAllFdIgnoreBrokenPipe(fd: i32, data: []const u8): !void {
    let offset: usize = 0;
    while (offset < data.len) {
        const rem = data.len - offset;
        const n = unsafe { c.write(fd, data[offset..].ptr, rem) };
        if (n < 0) {
            const err_no = unsafe { c._errno().* };
            if (err_no == EINTR_CODE) continue;
            if (err_no == EPIPE_CODE) return;
            return error.WriteFailed;
        }
        if (n == 0) break;
        offset += @as(usize, @intCast(n));
    }
}

/// Optional `before_spawn` hook callback invoked before spawning a command.
pub type BeforeSpawnFn = fn (ctx: (*anyopaque)?, program: []const u8, args: []const []const u8): !void;

/// Capture pipes for stdout and/or stderr (`duct::OutputCaptureContext`).
pub struct OutputCaptureContext {
    pub stdout_read_fd: i32,
    pub stdout_write_fd: i32,
    pub stderr_read_fd: i32,
    pub stderr_write_fd: i32,

    pub static fn init(): OutputCaptureContext {
        return OutputCaptureContext {
            stdout_read_fd: -1,
            stdout_write_fd: -1,
            stderr_read_fd: -1,
            stderr_write_fd: -1,
        };
    }

    pub fn ensureStdoutPipe(*_): !i32 {
        if (_.stdout_write_fd < 0) {
            const p = try openPipeProtected();
            _.stdout_read_fd = p.read_fd;
            _.stdout_write_fd = p.write_fd;
        }
        return _.stdout_write_fd;
    }

    pub fn ensureStderrPipe(*_): !i32 {
        if (_.stderr_write_fd < 0) {
            const p = try openPipeProtected();
            _.stderr_read_fd = p.read_fd;
            _.stderr_write_fd = p.write_fd;
        }
        return _.stderr_write_fd;
    }

    pub fn closeWriteEnds(*_) {
        if (_.stdout_write_fd >= 0) {
            * = unsafe { c.close(_.stdout_write_fd) };
            _.stdout_write_fd = -1;
        }
        if (_.stderr_write_fd >= 0) {
            * = unsafe { c.close(_.stderr_write_fd) };
            _.stderr_write_fd = -1;
        }
    }

    pub fn closeAll(*_) {
        _.closeWriteEnds();
        if (_.stdout_read_fd >= 0) {
            * = unsafe { c.close(_.stdout_read_fd) };
            _.stdout_read_fd = -1;
        }
        if (_.stderr_read_fd >= 0) {
            * = unsafe { c.close(_.stderr_read_fd) };
            _.stderr_read_fd = -1;
        }
    }
}

/// Complete I/O and environment context propagated top-down while starting an `Expression`.
pub struct IoContext {
    pub allocator: std.mem.Allocator,
    pub stdin: IoValue,
    pub stdout: IoValue,
    pub stderr: IoValue,
    pub stdin_bytes: ([]const u8)?,
    pub dir: ([]const u8)?,
    pub env_overrides: EnvMap,
    pub env_removals: std.ArrayListUnmanaged([]u8),
    pub full_env: EnvMap?,
    pub unchecked: bool,
    pub before_spawn: BeforeSpawnFn?,
    pub before_spawn_ctx: (*anyopaque)?,
    pub capture_ctx: *OutputCaptureContext,

    pub static fn init(allocator: std.mem.Allocator, capture_ctx: *OutputCaptureContext): IoContext {
        return IoContext {
            allocator: allocator,
            stdin: IoValue.parentStdin(),
            stdout: IoValue.parentStdout(),
            stderr: IoValue.parentStderr(),
            stdin_bytes: null,
            dir: null,
            env_overrides: EnvMap.init(allocator),
            env_removals: std.ArrayListUnmanaged([]u8).empty,
            full_env: null,
            unchecked: false,
            before_spawn: null,
            before_spawn_ctx: null,
            capture_ctx: capture_ctx,
        };
    }

    pub fn deinit(*_) {
        _.env_overrides.deinit();
        for (r of _.env_removals.items) {
            _.allocator.free(r);
        }
        _.env_removals.deinit(_.allocator);
        if (fe := _.full_env) {
            let m = fe;
            m.deinit();
            _.full_env = null;
        }
    }

    pub fn clone(): !IoContext {
        let out = IoContext {
            allocator: _.allocator,
            stdin: _.stdin,
            stdout: _.stdout,
            stderr: _.stderr,
            stdin_bytes: _.stdin_bytes,
            dir: _.dir,
            env_overrides: try _.env_overrides.clone(_.allocator),
            env_removals: std.ArrayListUnmanaged([]u8).empty,
            full_env: null,
            unchecked: _.unchecked,
            before_spawn: _.before_spawn,
            before_spawn_ctx: _.before_spawn_ctx,
            capture_ctx: _.capture_ctx,
        };
        out.stdin.owned = false;
        out.stdout.owned = false;
        out.stderr.owned = false;
        errdefer out.deinit();
        for (r of _.env_removals.items) {
            try out.env_removals.append(_.allocator, try _.allocator.dupe(u8, r));
        }
        if (fe := _.full_env) {
            out.full_env = try fe.clone(_.allocator);
        }
        return out;
    }

    pub fn addEnvRemoval(*_, key: []const u8): !void {
        * = _.env_overrides.remove(key);
        if (_.full_env != null) {
            * = _.full_env.?.remove(key);
        }
        try _.env_removals.append(_.allocator, try _.allocator.dupe(u8, key));
    }
}
