// Origin: /data/dev/capbim/oss/workers/_procExec.cp (upstreamed from CapBIM, MIT OR Apache-2.0)
// Isolated OS subprocess runner with timeout enforcement and Strict-RAII result ownership.
// Low-level OS boundary (`_` prefix): raw std.process.run buffers are freed inside
// minimal `unsafe {}` blocks and immediately copied into Strict-RAII `OwnedStr`.

import { OwnedStr, ManagedVec } from "cap:col";

pub struct WorkerResult {
    pub exit_code: i32,
    pub timed_out: bool,
    pub stdout: OwnedStr,
    pub stderr: OwnedStr,

    pub fn ok(): bool {
        return !_.timed_out && _.exit_code == 0;
    }

    pub fn deinit(*_) {
        _.stdout.deinit();
        _.stderr.deinit();
    }

    ~init() {
        _.stdout.~init();
        _.stderr.~init();
    }
}

/// Execute an external OS worker binary with optional timeout enforcement.
/// When `timeout_sec > 0`, wraps execution with `timeout -k 2 <timeout_sec> <argv...>`.
/// Exit codes 124 (SIGTERM timeout) and 137 (SIGKILL after -k grace) mark `timed_out = true`.
pub fn runWorkerWithTimeout(
    alloc: std.mem.Allocator,
    argv: []const []const u8,
    timeout_sec: u32,
): WorkerResult! {
    let timeout_buf: [32]u8 = undefined;
    let cmd_args = ManagedVec<[]const u8>.init(alloc);
    defer cmd_args.deinit();

    let full_argv: []const []const u8 = argv;
    if (timeout_sec > 0) {
        const timeout_str = std.fmt.bufPrint(&timeout_buf, "{d}", .{timeout_sec})?;
        cmd_args.push("timeout")?;
        cmd_args.push("-k")?;
        cmd_args.push("2")?;
        cmd_args.push(timeout_str)?;
        cmd_args.appendSlice(argv)?;
        full_argv = cmd_args.asSlice();
    }

    let threaded = std.Io.Threaded.init(alloc, .{});
    defer threaded.deinit();
    const io = threaded.io();
    const res = std.process.run(alloc, io, .{
        .argv = full_argv,
        .stdout_limit = .limited(16 * 1024 * 1024),
        .stderr_limit = .limited(4 * 1024 * 1024),
    })?;
    defer {
        unsafe {
            alloc.free(res.stdout);
        }
    }
    defer {
        unsafe {
            alloc.free(res.stderr);
        }
    }

    let exit_code: i32 = -1;
    switch (res.term) {
        .exited => |code| {
            exit_code = code as i32;
        },
        else => {
            exit_code = -1;
        },
    }
    const timed_out = exit_code == 124 || exit_code == 137;

    return WorkerResult{
        exit_code: exit_code,
        timed_out: timed_out,
        stdout: OwnedStr.fromSlice(alloc, res.stdout)?,
        stderr: OwnedStr.fromSlice(alloc, res.stderr)?,
    };
}
