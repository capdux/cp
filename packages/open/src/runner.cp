// packages/open/src/runner.cp — POSIX process execution, detached timeout polling, and launcher fallback loop

const std = @import("std");
const builtin = @import("builtin");
import {
    OpenError,
    OpenCommand,
    CommandList,
    ExitStatusPolicy,
    LauncherStatus,
    LauncherStatusKind,
    MAX_CMD_ARGS,
} from "./command.cp";

extern fn setenv(name: [*:0]const u8, value: [*:0]const u8, overwrite: c_int): c_int;
extern fn execvp(file: [*:0]const u8, argv: [*c]const [*c]const u8): c_int;

fn allocStrZ(alloc: std.mem.Allocator, s: []const u8): ![*:0]u8 {
    let buf = alloc.alloc(u8, s.len + 1) catch return OpenError.OutOfMemory;
    if (s.len > 0) @memcpy(buf[0..s.len], s);
    buf[s.len] = 0;
    return unsafe { @ptrCast(buf.ptr) };
}

fn freeStrZ(alloc: std.mem.Allocator, z: [*:0]u8, orig_len: usize) {
    const raw: [*]u8 = unsafe { @ptrCast(z) };
    alloc.free(unsafe { raw[0..(orig_len + 1)] });
}

/// Redirect stdin/stdout/stderr to `/dev/null` in the child process.
fn redirectStdioToDevNull() {
    if (builtin.os.tag == .windows) return;
    const null_fd = std.c.open("/dev/null", .{ .ACCMODE = .RDWR }, @as(std.c.mode_t, 0));
    if (null_fd >= 0) {
        * = std.c.dup2(null_fd, 0);
        * = std.c.dup2(null_fd, 1);
        * = std.c.dup2(null_fd, 2);
        if (null_fd > 2) * = std.c.close(null_fd);
    }
}

/// Apply `cmd.envs` overrides in the child process using `setenv`.
fn applyChildEnvs(alloc: std.mem.Allocator, cmd: *const OpenCommand) {
    if (builtin.os.tag == .windows) return;
    for (i of 0..cmd.envs_len) {
        const zk = allocStrZ(alloc, cmd.envs[i].key) catch continue;
        const zv = allocStrZ(alloc, cmd.envs[i].val) catch {
            freeStrZ(alloc, zk, cmd.envs[i].key.len);
            continue;
        };
        * = setenv(zk, zv, 1);
        freeStrZ(alloc, zk, cmd.envs[i].key.len);
        freeStrZ(alloc, zv, cmd.envs[i].val.len);
    }
}

/// Extract exit code from POSIX `waitpid` status word.
pub fn decodeWaitStatus(status: c_int): i32 {
    const raw: u32 = @bitCast(status);
    // WIFEXITED: (status & 0x7f) == 0 -> WEXITSTATUS: (status >> 8) & 0xff
    if ((raw & 0x7F) == 0) {
        return @intCast((raw >> 8) & 0xFF);
    }
    // Terminated by signal: 128 + signal
    return 128 + @as(i32, @intCast(raw & 0x7F));
}

/// Spawn `cmd` with stdio redirected to `/dev/null` and wait for its exit status.
pub fn runCommandStatus(alloc: std.mem.Allocator, cmd: *const OpenCommand): !LauncherStatus {
    if (builtin.os.tag == .windows) return OpenError.UnsupportedPlatform;

    const prog_z = try allocStrZ(alloc, cmd.program);
    defer freeStrZ(alloc, prog_z, cmd.program.len);

    let arg_zs: [MAX_CMD_ARGS + 2]([*:0]u8)? = undefined;
    arg_zs[0] = prog_z;
    for (i of 0..cmd.args_len) {
        const idx: usize = @intCast(i);
        arg_zs[idx + 1] = try allocStrZ(alloc, cmd.args[idx]);
    }
    arg_zs[cmd.args_len + 1] = null;
    defer {
        for (i of 0..cmd.args_len) {
            const idx: usize = @intCast(i);
            if (z := arg_zs[idx + 1]) freeStrZ(alloc, z, cmd.args[idx].len);
        }
    }

    const pid = std.c.fork();
    if (pid < 0) return OpenError.SpawnFailed;
    if (pid == 0) {
        redirectStdioToDevNull();
        applyChildEnvs(alloc, cmd);
        * = execvp(prog_z, unsafe { @ptrCast(&arg_zs[0]) });
        std.c._exit(127);
    }

    let status: c_int = 0;
    const waited = std.c.waitpid(pid, &status, 0);
    if (waited < 0) return LauncherStatus.waitError();
    const code = decodeWaitStatus(status);
    if (code == 127) return OpenError.NotFound;
    return LauncherStatus.exited(code);
}

/// Spawn `cmd` in a new session (`setsid`) and observe it for up to `timeout_ms` milliseconds.
/// If it exits with an error within the window, return `Exited(code)` so fallback can continue;
/// if still running at deadline, treat as handed off (`Running`).
pub fn runCommandDetachedWithTimeout(
    alloc: std.mem.Allocator,
    cmd: *const OpenCommand,
    timeout_ms: u64,
): !LauncherStatus {
    if (builtin.os.tag == .windows) return OpenError.UnsupportedPlatform;

    const prog_z = try allocStrZ(alloc, cmd.program);
    defer freeStrZ(alloc, prog_z, cmd.program.len);

    let arg_zs: [MAX_CMD_ARGS + 2]([*:0]u8)? = undefined;
    arg_zs[0] = prog_z;
    for (i of 0..cmd.args_len) {
        const idx: usize = @intCast(i);
        arg_zs[idx + 1] = try allocStrZ(alloc, cmd.args[idx]);
    }
    arg_zs[cmd.args_len + 1] = null;
    defer {
        for (i of 0..cmd.args_len) {
            const idx: usize = @intCast(i);
            if (z := arg_zs[idx + 1]) freeStrZ(alloc, z, cmd.args[idx].len);
        }
    }

    const pid = std.c.fork();
    if (pid < 0) return OpenError.SpawnFailed;
    if (pid == 0) {
        * = std.c.setsid();
        redirectStdioToDevNull();
        applyChildEnvs(alloc, cmd);
        * = execvp(prog_z, unsafe { @ptrCast(&arg_zs[0]) });
        std.c._exit(127);
    }

    // Poll with WNOHANG up to timeout_ms in 10ms increments
    let elapsed_ms: u64 = 0;
    let first_poll = true;
    while (first_poll or elapsed_ms < timeout_ms) {
        first_poll = false;
        let status: c_int = 0;
        const w = std.c.waitpid(pid, &status, std.c.W.NOHANG);
        if (w < 0) return LauncherStatus.waitError();
        if (w > 0) {
            const code = decodeWaitStatus(status);
            if (code == 127) return OpenError.NotFound;
            return LauncherStatus.exited(code);
        }
        if (timeout_ms == 0 or elapsed_ms >= timeout_ms) break;
        const step: u64 = if (timeout_ms - elapsed_ms < 10) (timeout_ms - elapsed_ms) else 10;
        const ts: std.c.timespec = .{ .sec = 0, .nsec = @intCast(step * 1_000_000) };
        * = std.c.nanosleep(&ts, null);
        elapsed_ms += step;
    }

    return LauncherStatus.running();
}

/// Spawn `cmd` completely detached via double-fork + `setsid` (reaping the intermediate child).
pub fn spawnDetached(alloc: std.mem.Allocator, cmd: *const OpenCommand): !void {
    if (builtin.os.tag == .windows) return OpenError.UnsupportedPlatform;

    const prog_z = try allocStrZ(alloc, cmd.program);
    defer freeStrZ(alloc, prog_z, cmd.program.len);

    let arg_zs: [MAX_CMD_ARGS + 2]([*:0]u8)? = undefined;
    arg_zs[0] = prog_z;
    for (i of 0..cmd.args_len) {
        const idx: usize = @intCast(i);
        arg_zs[idx + 1] = try allocStrZ(alloc, cmd.args[idx]);
    }
    arg_zs[cmd.args_len + 1] = null;
    defer {
        for (i of 0..cmd.args_len) {
            const idx: usize = @intCast(i);
            if (z := arg_zs[idx + 1]) freeStrZ(alloc, z, cmd.args[idx].len);
        }
    }

    const pid = std.c.fork();
    if (pid < 0) return OpenError.SpawnFailed;
    if (pid == 0) {
        const grand = std.c.fork();
        if (grand < 0) std.c._exit(1);
        if (grand > 0) std.c._exit(0);
        * = std.c.setsid();
        redirectStdioToDevNull();
        applyChildEnvs(alloc, cmd);
        * = execvp(prog_z, unsafe { @ptrCast(&arg_zs[0]) });
        std.c._exit(127);
    }

    let status: c_int = 0;
    * = std.c.waitpid(pid, &status, 0);
}

/// Evaluate an ordered `CommandList` using upstream `try_launchers` fallback semantics:
/// - `Running` or `Exited(0)` -> return success immediately.
/// - `WaitError` -> return error immediately (do not double-launch).
/// - `Exited(nonzero)` -> stop if `StopOnFailure`, else record first exit error and continue.
/// - Spawn error (e.g. `NotFound`) -> record last spawn error and continue.
/// - If all fail, prefer the first exit error over missing-executable spawn errors.
pub fn tryLaunchers(
    alloc: std.mem.Allocator,
    list: *const CommandList,
    detached: bool,
    timeout_ms: u64,
): !void {
    let first_exit_err: OpenError? = null;
    let last_spawn_err: OpenError? = null;

    for (i of 0..list.len) {
        const idx: usize = @intCast(i);
        const cmd = &list.items[idx];
        const st = (if (detached)
            runCommandDetachedWithTimeout(alloc, cmd, timeout_ms)
        else
            runCommandStatus(alloc, cmd)) catch (err_val) {
            last_spawn_err = if (err_val == OpenError.NotFound) OpenError.NotFound else OpenError.SpawnFailed;
            continue;
        };

        if (st.kind == LauncherStatusKind.Running) return;
        if (st.kind == LauncherStatusKind.WaitError) return OpenError.WaitFailed;
        if (st.exit_code == 0) return;
        if (cmd.exit_status_policy == ExitStatusPolicy.StopOnFailure) {
            return OpenError.LauncherFailed;
        }
        if (first_exit_err == null) {
            first_exit_err = OpenError.LauncherFailed;
        }
    }

    if (e := first_exit_err) return e;
    if (e := last_spawn_err) return e;
    return OpenError.LauncherFailed;
}
