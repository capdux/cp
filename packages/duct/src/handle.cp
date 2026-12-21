// Process handles, pipeline handles, stdin-bytes writer handle, and ReaderHandle.
// Ported 1:1 from crates.io/duct@1.1.2 src/lib.rs (Handle, ChildHandle, PipeHandle, StdinBytesHandle, ReaderHandle) & src/unix.rs.

import {
    ExitStatus,
    sendSignalRaw,
    SIGKILL,
    SIGTERM,
    SIGINT,
} from "../../shared-child/src/index.cp";
import mutexMod from "cap:sync/mutex";
import { EnvMap, canonicalizeExePathForDir } from "./env_name.cp";
import {
    Output,
    WaitMode,
    WaitModeKind,
    ExpressionStatus,
    pipeStatusPrecedence,
    IoValue,
    IoValueKind,
    IoContext,
    OutputCaptureContext,
    openPipeProtected,
    openDevNull,
    dupeZ,
    readAllFd,
    writeAllFdIgnoreBrokenPipe,
    lockPipeAndSpawn,
    unlockPipeAndSpawn,
} from "./io_ctx.cp";

const std = @import("std");
import { ManagedVec, OwnedBytes } from "cap:col";

const c = std.c;
const Mutex = mutexMod.Mutex;

const WNOHANG: c_int = 1;
const EINTR_CODE: c_int = 4;
const ECHILD_CODE: c_int = 10;

/// Decode a POSIX `waitpid` status integer into `shared-child::ExitStatus`.
pub fn exitStatusFromWaitStatus(wstatus: c_int): ExitStatus {
    const raw: u32 = @bitCast(wstatus);
    const sig_bits = raw & 0x7f;
    if (sig_bits == 0) {
        const code: u8 = @truncate((raw >> 8) & 0xff);
        return ExitStatus { kind: ExitStatus.Kind.exited, code_val: code, signal_val: 0, raw_val: raw };
    }
    if (sig_bits == 0x7f) {
        const stop_sig: i32 = @intCast((raw >> 8) & 0xff);
        return ExitStatus { kind: ExitStatus.Kind.stopped, code_val: 0, signal_val: stop_sig, raw_val: raw };
    }
    return ExitStatus { kind: ExitStatus.Kind.signal, code_val: 0, signal_val: @intCast(sig_bits), raw_val: raw };
}

/// Thread-safe handle to a single spawned OS child process (`duct::ChildHandle`).
pub struct ChildHandle {
    pub pid: i32,
    pub command_desc: []u8,
    pub allocator: std.mem.Allocator,
    pub mu: Mutex,
    pub waited: bool,
    pub cached_status: ExitStatus,

    pub static fn init(allocator: std.mem.Allocator, pid: i32, desc: []const u8): !*ChildHandle {
        let ptr = try unsafe { allocator.create(ChildHandle) };
        errdefer { unsafe { allocator.destroy(ptr); } }
        const dup_desc = try unsafe { allocator.dupe(u8, desc) };
        ptr.* = ChildHandle {
            pid: pid,
            command_desc: dup_desc,
            allocator: allocator,
            mu: Mutex {},
            waited: false,
            cached_status: ExitStatus { kind: ExitStatus.Kind.exited, code_val: 0, signal_val: 0, raw_val: 0 },
        };
        return ptr;
    }

    pub fn deinit(*_) {
        const alloc = _.allocator;
        unsafe { alloc.free(_.command_desc); }
        unsafe { alloc.destroy(_); }
    }

    pub fn id(): u32 {
        if (_.pid < 0) return 0;
        return @intCast(_.pid);
    }

    /// Wait for the child according to `WaitMode` (blocking, non-blocking, or deadline).
    pub fn wait(*_, mode: WaitMode): !ExpressionStatus? {
        _.mu.lock();
        if (_.waited) {
            const st = _.cached_status;
            _.mu.unlock();
            return ExpressionStatus.init(st, true, _.command_desc);
        }
        _.mu.unlock();

        if (mode.kind == WaitModeKind.NonBlocking) {
            let wstatus: c_int = 0;
            const rc = unsafe { c.waitpid(_.pid, &wstatus, WNOHANG) };
            if (rc == 0) return null;
            if (rc < 0) {
                const err_no = unsafe { c._errno().* };
                if (err_no == ECHILD_CODE) {
                    _.mu.lock();
                    defer _.mu.unlock();
                    if (_.waited) return ExpressionStatus.init(_.cached_status, true, _.command_desc);
                }
                return error.WaitFailed;
            }
            const st = exitStatusFromWaitStatus(wstatus);
            _.mu.lock();
            _.waited = true;
            _.cached_status = st;
            _.mu.unlock();
            return ExpressionStatus.init(st, true, _.command_desc);
        }

        if (mode.kind == WaitModeKind.Deadline) {
            while (true) {
                let wstatus: c_int = 0;
                const rc = unsafe { c.waitpid(_.pid, &wstatus, WNOHANG) };
                if (rc > 0) {
                    const st = exitStatusFromWaitStatus(wstatus);
                    _.mu.lock();
                    _.waited = true;
                    _.cached_status = st;
                    _.mu.unlock();
                    return ExpressionStatus.init(st, true, _.command_desc);
                }
                if (rc < 0) {
                    const err_no = unsafe { c._errno().* };
                    if (err_no == EINTR_CODE) continue;
                    return error.WaitFailed;
                }
                const now = monotonicNowNs();
                if (now >= mode.deadline_ns) return null;
                sleepMs(1);
            }
        }

        // Blocking wait
        while (true) {
            let wstatus: c_int = 0;
            const rc = unsafe { c.waitpid(_.pid, &wstatus, 0) };
            if (rc < 0) {
                const err_no = unsafe { c._errno().* };
                if (err_no == EINTR_CODE) continue;
                if (err_no == ECHILD_CODE) {
                    _.mu.lock();
                    defer _.mu.unlock();
                    if (_.waited) return ExpressionStatus.init(_.cached_status, true, _.command_desc);
                }
                return error.WaitFailed;
            }
            const st = exitStatusFromWaitStatus(wstatus);
            _.mu.lock();
            _.waited = true;
            _.cached_status = st;
            _.mu.unlock();
            return ExpressionStatus.init(st, true, _.command_desc);
        }
    }

    pub fn kill(*_): !void {
        _.mu.lock();
        defer _.mu.unlock();
        if (_.waited or _.pid <= 0) return;
        sendSignalRaw(@intCast(_.pid), SIGKILL) catch {};
    }

    pub fn sendSignal(*_, sig: i32): !void {
        _.mu.lock();
        defer _.mu.unlock();
        if (_.waited or _.pid <= 0) return;
        try sendSignalRaw(@intCast(_.pid), sig);
    }
}

/// Monotonic clock in nanoseconds via POSIX `clock_gettime(CLOCK_MONOTONIC)`.
pub fn monotonicNowNs(): i128 {
    let ts: c.timespec = undefined;
    const rc = unsafe { c.clock_gettime(c.CLOCK.MONOTONIC, &ts) };
    if (rc != 0) return 0;
    return @as(i128, ts.sec) * 1_000_000_000 + @as(i128, ts.nsec);
}

fn sleepMs(ms: u64) {
    let req: c.timespec = undefined;
    req.sec = @intCast(ms / 1000);
    req.nsec = @intCast((ms % 1000) * 1_000_000);
    * = unsafe { c.nanosleep(&req, null) };
}

/// Spawn a single OS command with the configured `IoContext` (`duct::ChildHandle::start`).
pub fn spawnChildWithContext(
    allocator: std.mem.Allocator,
    program: []const u8,
    args: []const []const u8,
    ctx: *const IoContext,
): !*ChildHandle {
    if (hook := ctx.before_spawn) {
        try hook(ctx.before_spawn_ctx, program, args);
    }

    const resolved = try canonicalizeExePathForDir(allocator, program, ctx.dir);
    defer { unsafe { allocator.free(resolved); } }

    // Prepare null-terminated argv
    let argv_strs = ManagedVec<[:0]u8>.init(allocator);
    defer {
        for (s of argv_strs.items) unsafe { allocator.free(s); }
        argv_strs.deinit();
    }
    try argv_strs.push(try dupeZ(allocator, resolved));
    for (a of args) {
        try argv_strs.push(try dupeZ(allocator, a));
    }

    let argv_ptrs = try unsafe { allocator.alloc(([*:0]u8)?, argv_strs.items.len + 1) };
    defer { unsafe { allocator.free(argv_ptrs); } }
    let ai: usize = 0;
    while (ai < argv_strs.items.len) {
        argv_ptrs[ai] = argv_strs.items[ai].ptr;
        ai += 1;
    }
    argv_ptrs[argv_strs.items.len] = null;

    // Prepare optional dir
    let zdir: ([:0]u8)? = null;
    defer if (d := zdir) unsafe { allocator.free(d); }
    if (d := ctx.dir) {
        zdir = try dupeZ(allocator, d);
    }

    // Prepare optional custom envp (if full_env, env_overrides, or env_removals are set)
    const need_custom_env = ctx.full_env != null or ctx.env_overrides.len() > 0 or ctx.env_removals.items.len > 0;
    let env_map = EnvMap.init(allocator);
    defer env_map.deinit();
    if (need_custom_env) {
        if (fe := ctx.full_env) {
            for (e of fe.entries.items) {
                try env_map.set(e.key, e.val);
            }
        } else {
            // Inherit current process environ
            const environ = unsafe { c.environ };
            let ei: usize = 0;
            while (true) {
                const entry_opt = unsafe { environ[ei] };
                if (entry_opt == null) break;
                const entry_slice = std.mem.span(entry_opt.?);
                if (eq_pos := std.mem.indexOfScalar(u8, entry_slice, '=')) {
                    try env_map.set(entry_slice[0..eq_pos], entry_slice[eq_pos + 1 ..]);
                }
                ei += 1;
            }
        }
        for (rem of ctx.env_removals.items) {
            * = env_map.remove(rem);
        }
        for (ov of ctx.env_overrides.entries.items) {
            try env_map.set(ov.key, ov.val);
        }
    }

    let envp_strs = ManagedVec<[:0]u8>.init(allocator);
    defer {
        for (s of envp_strs.items) unsafe { allocator.free(s); }
        envp_strs.deinit();
    }
    let envp_buf: ([]([*:0]u8)?)? = null;
    defer if (eb := envp_buf) { unsafe { allocator.free(eb); } }
    if (need_custom_env) {
        envp_strs = try env_map.toPosixEnvp(allocator);
        let eb = try unsafe { allocator.alloc(([*:0]u8)?, envp_strs.items.len + 1) };
        let k: usize = 0;
        while (k < envp_strs.items.len) {
            eb[k] = envp_strs.items[k].ptr;
            k += 1;
        }
        eb[envp_strs.items.len] = null;
        envp_buf = eb;
    }

    // Resolve stdin/stdout/stderr target fds
    let stdin_fd: i32 = -1;
    let stdin_close: bool = false;
    switch (ctx.stdin.kind) {
        IoValueKind.ParentStdin => stdin_fd = 0,
        IoValueKind.Null => {
            stdin_fd = try openDevNull(false);
            stdin_close = true;
        },
        IoValueKind.Fd => stdin_fd = ctx.stdin.fd,
        else => stdin_fd = 0,
    }
    defer if (stdin_close and stdin_fd >= 0) { * = unsafe { c.close(stdin_fd) }; }

    let stdout_fd: i32 = -1;
    let stdout_close: bool = false;
    switch (ctx.stdout.kind) {
        IoValueKind.ParentStdout => stdout_fd = 1,
        IoValueKind.Null => {
            stdout_fd = try openDevNull(true);
            stdout_close = true;
        },
        IoValueKind.Fd => stdout_fd = ctx.stdout.fd,
        IoValueKind.Capture => stdout_fd = try ctx.capture_ctx.ensureStdoutPipe(),
        else => stdout_fd = 1,
    }
    defer if (stdout_close and stdout_fd >= 0) { * = unsafe { c.close(stdout_fd) }; }

    let stderr_fd: i32 = -1;
    let stderr_close: bool = false;
    switch (ctx.stderr.kind) {
        IoValueKind.ParentStderr => stderr_fd = 2,
        IoValueKind.Null => {
            stderr_fd = try openDevNull(true);
            stderr_close = true;
        },
        IoValueKind.Fd => stderr_fd = ctx.stderr.fd,
        IoValueKind.Capture => stderr_fd = try ctx.capture_ctx.ensureStderrPipe(),
        else => stderr_fd = 2,
    }
    defer if (stderr_close and stderr_fd >= 0) { * = unsafe { c.close(stderr_fd) }; }

    lockPipeAndSpawn();
    const pid = unsafe { c.fork() };
    if (pid < 0) {
        unlockPipeAndSpawn();
        return error.ForkFailed;
    }
    if (pid == 0) {
        // Child process: wire standard descriptors (clearing CLOEXEC via dup2)
        if (stdin_fd >= 0 and stdin_fd != 0) {
            if (unsafe { c.dup2(stdin_fd, 0) } < 0) { unsafe { c._exit(127); } }
        }
        if (stdout_fd >= 0 and stdout_fd != 1) {
            if (unsafe { c.dup2(stdout_fd, 1) } < 0) { unsafe { c._exit(127); } }
        }
        if (stderr_fd >= 0 and stderr_fd != 2) {
            if (unsafe { c.dup2(stderr_fd, 2) } < 0) { unsafe { c._exit(127); } }
        }
        if (d := zdir) {
            if (unsafe { c.chdir(d.ptr) } != 0) { unsafe { c._exit(127); } }
        }
        if (eb := envp_buf) {
            if (resolved.len > 0 and std.mem.indexOfScalar(u8, resolved, '/') != null) {
                * = unsafe { c.execve(argv_strs.items[0].ptr, @ptrCast(argv_ptrs.ptr), @ptrCast(eb.ptr)) };
            } else {
                execSearchPath(argv_strs.items[0].ptr, resolved, unsafe { @ptrCast(argv_ptrs.ptr) }, unsafe { @ptrCast(eb.ptr) });
            }
        } else {
            if (resolved.len > 0 and std.mem.indexOfScalar(u8, resolved, '/') != null) {
                * = unsafe { c.execve(argv_strs.items[0].ptr, @ptrCast(argv_ptrs.ptr), c.environ) };
            } else {
                execSearchPath(argv_strs.items[0].ptr, resolved, unsafe { @ptrCast(argv_ptrs.ptr) }, unsafe { c.environ });
            }
        }
        unsafe { c._exit(127); }
    }
    unlockPipeAndSpawn();

    return try ChildHandle.init(allocator, @intCast(pid), program);
}

fn execSearchPath(
    prog_z: [*:0]const u8,
    prog: []const u8,
    argv: [*:null]const ([*:0]const u8)?,
    envp: [*:null]const ([*:0]const u8)?,
) {
    // Search PATH from envp (fallback to /usr/bin:/bin)
    let path_str: []const u8 = "/usr/local/bin:/usr/bin:/bin";
    let ei: usize = 0;
    while (true) {
        const entry_opt = unsafe { envp[ei] };
        if (entry_opt == null) break;
        const s = std.mem.span(entry_opt.?);
        if (s.len > 5 and std.mem.eql(u8, s[0..5], "PATH=")) {
            path_str = s[5..];
            break;
        }
        ei += 1;
    }
    let buf: [4096]u8 = undefined;
    let start: usize = 0;
    while (start <= path_str.len) {
        let end = start;
        while (end < path_str.len and path_str[end] != ':') {
            end += 1;
        }
        const dir = path_str[start..end];
        if (dir.len > 0 and dir.len + 1 + prog.len + 1 <= buf.len) {
            std.mem.copyForwards(u8, buf[0..dir.len], dir);
            buf[dir.len] = '/';
            std.mem.copyForwards(u8, buf[dir.len + 1 .. dir.len + 1 + prog.len], prog);
            buf[dir.len + 1 + prog.len] = 0;
            const cand: [*:0]const u8 = unsafe { @ptrCast(buf[0..].ptr) };
            * = unsafe { c.execve(cand, argv, envp) };
        }
        if (end >= path_str.len) break;
        start = end + 1;
    }
    * = unsafe { c.execve(prog_z, argv, envp) };
}

/// Discriminant for internal handle tree nodes (`duct::HandleInner`).
pub enum HandleInnerKind {
    Child,
    Pipe,
    StdinBytes,
    Unchecked,
}

/// Node in the running process tree (`duct::HandleInner`).
pub struct HandleNode {
    pub kind: HandleInnerKind,
    pub allocator: std.mem.Allocator,
    pub child: (*ChildHandle)?,
    pub left: (*HandleNode)?,
    pub right: (*HandleNode)?,
    pub inner: (*HandleNode)?,
    pub writer_thread: std.Thread?,
    pub owned_stdin_buf: ([]u8)?,

    pub static fn fromChild(allocator: std.mem.Allocator, ch: *ChildHandle): !*HandleNode {
        let node = try unsafe { allocator.create(HandleNode) };
        node.* = HandleNode {
            kind: HandleInnerKind.Child,
            allocator: allocator,
            child: ch,
            left: null,
            right: null,
            inner: null,
            writer_thread: null,
            owned_stdin_buf: null,
        };
        return node;
    }

    pub static fn fromPipe(allocator: std.mem.Allocator, left: *HandleNode, right: *HandleNode): !*HandleNode {
        let node = try unsafe { allocator.create(HandleNode) };
        node.* = HandleNode {
            kind: HandleInnerKind.Pipe,
            allocator: allocator,
            child: null,
            left: left,
            right: right,
            inner: null,
            writer_thread: null,
            owned_stdin_buf: null,
        };
        return node;
    }

    pub static fn fromUnchecked(allocator: std.mem.Allocator, inner: *HandleNode): !*HandleNode {
        let node = try unsafe { allocator.create(HandleNode) };
        node.* = HandleNode {
            kind: HandleInnerKind.Unchecked,
            allocator: allocator,
            child: null,
            left: null,
            right: null,
            inner: inner,
            writer_thread: null,
            owned_stdin_buf: null,
        };
        return node;
    }

    pub static fn fromStdinBytes(allocator: std.mem.Allocator, inner: *HandleNode, thread: std.Thread?, buf: ([]u8)?): !*HandleNode {
        let node = try unsafe { allocator.create(HandleNode) };
        node.* = HandleNode {
            kind: HandleInnerKind.StdinBytes,
            allocator: allocator,
            child: null,
            left: null,
            right: null,
            inner: inner,
            writer_thread: thread,
            owned_stdin_buf: buf,
        };
        return node;
    }

    pub fn deinit(*_) {
        if (t := _.writer_thread) {
            t.join();
            _.writer_thread = null;
        }
        if (b := _.owned_stdin_buf) {
            unsafe { _.allocator.free(b); }
            _.owned_stdin_buf = null;
        }
        if (ch := _.child) ch.deinit();
        if (l := _.left) l.deinit();
        if (r := _.right) r.deinit();
        if (inn := _.inner) inn.deinit();
        const alloc = _.allocator;
        unsafe { alloc.destroy(_); }
    }

    pub fn wait(*_, mode: WaitMode): !ExpressionStatus? {
        switch (_.kind) {
            HandleInnerKind.Child => {
                return try _.child.?.wait(mode);
            },
            HandleInnerKind.Pipe => {
                const l_res = try _.left.?.wait(mode);
                const r_res = try _.right.?.wait(mode);
                if (l_res == null or r_res == null) return null;
                return pipeStatusPrecedence(l_res.?, r_res.?);
            },
            HandleInnerKind.Unchecked => {
                const res = try _.inner.?.wait(mode);
                if (res == null) return null;
                let st = res.?;
                st.checked = false;
                return st;
            },
            HandleInnerKind.StdinBytes => {
                const res = try _.inner.?.wait(mode);
                if (res == null) return null;
                if (t := _.writer_thread) {
                    t.join();
                    _.writer_thread = null;
                }
                return res;
            },
        }
    }

    pub fn kill(*_): !void {
        switch (_.kind) {
            HandleInnerKind.Child => try _.child.?.kill(),
            HandleInnerKind.Pipe => {
                _.left.?.kill() catch {};
                _.right.?.kill() catch {};
            },
            HandleInnerKind.Unchecked, HandleInnerKind.StdinBytes => {
                try _.inner.?.kill();
            },
        }
    }

    pub fn sendSignal(*_, sig: i32): !void {
        switch (_.kind) {
            HandleInnerKind.Child => try _.child.?.sendSignal(sig),
            HandleInnerKind.Pipe => {
                _.left.?.sendSignal(sig) catch {};
                _.right.?.sendSignal(sig) catch {};
            },
            HandleInnerKind.Unchecked, HandleInnerKind.StdinBytes => {
                try _.inner.?.sendSignal(sig);
            },
        }
    }

    pub fn collectPids(out: *std.ArrayListUnmanaged(u32)): !void {
        switch (_.kind) {
            HandleInnerKind.Child => {
                const id = _.child.?.id();
                if (id > 0) try out.append(_.allocator, id);
            },
            HandleInnerKind.Pipe => {
                try _.left.?.collectPids(out);
                try _.right.?.collectPids(out);
            },
            HandleInnerKind.Unchecked, HandleInnerKind.StdinBytes => {
                try _.inner.?.collectPids(out);
            },
        }
    }
}

/// Public handle to a running child process or pipeline (`duct::Handle`).
pub struct Handle {
    pub allocator: std.mem.Allocator,
    pub inner: *HandleNode,
    pub stdout_read_fd: i32,
    pub stderr_read_fd: i32,
    pub captured_stdout: ([]u8)?,
    pub captured_stderr: ([]u8)?,
    pub drained: bool,

    pub static fn init(allocator: std.mem.Allocator, inner: *HandleNode, stdout_read_fd: i32, stderr_read_fd: i32): Handle {
        return Handle {
            allocator: allocator,
            inner: inner,
            stdout_read_fd: stdout_read_fd,
            stderr_read_fd: stderr_read_fd,
            captured_stdout: null,
            captured_stderr: null,
            drained: false,
        };
    }

    pub fn deinit(*_) {
        if (_.stdout_read_fd >= 0) {
            * = unsafe { c.close(_.stdout_read_fd) };
            _.stdout_read_fd = -1;
        }
        if (_.stderr_read_fd >= 0) {
            * = unsafe { c.close(_.stderr_read_fd) };
            _.stderr_read_fd = -1;
        }
        if (so := _.captured_stdout) {
            unsafe { _.allocator.free(so); }
            _.captured_stdout = null;
        }
        if (se := _.captured_stderr) {
            unsafe { _.allocator.free(se); }
            _.captured_stderr = null;
        }
        _.inner.deinit();
    }

    fn drainCaptures(*_): !void {
        if (_.drained) return;
        _.drained = true;
        if (_.stdout_read_fd >= 0) {
            _.captured_stdout = try readAllFd(_.allocator, _.stdout_read_fd);
            * = unsafe { c.close(_.stdout_read_fd) };
            _.stdout_read_fd = -1;
        }
        if (_.stderr_read_fd >= 0) {
            _.captured_stderr = try readAllFd(_.allocator, _.stderr_read_fd);
            * = unsafe { c.close(_.stderr_read_fd) };
            _.stderr_read_fd = -1;
        }
    }

    /// Block until the expression finishes and return its `Output` (checking non-zero exit unless `unchecked()`).
    pub fn wait(*_): !Output {
        try _.drainCaptures();
        const st_opt = try _.inner.wait(WaitMode.blocking());
        const st = st_opt.?;
        const exit_st = try st.check();
        const so: []u8 = if (_.captured_stdout != null) try unsafe { _.allocator.dupe(u8, _.captured_stdout.?) } else try unsafe { _.allocator.alloc(u8, 0) };
        const se: []u8 = if (_.captured_stderr != null) try unsafe { _.allocator.dupe(u8, _.captured_stderr.?) } else try unsafe { _.allocator.alloc(u8, 0) };
        return Output.init(_.allocator, exit_st, so, se);
    }

    /// Non-blocking check for whether the expression has exited (`duct::Handle::try_wait`).
    pub fn tryWait(*_): !Output? {
        const st_opt = try _.inner.wait(WaitMode.nonBlocking());
        if (st_opt == null) return null;
        try _.drainCaptures();
        const exit_st = try st_opt.?.check();
        const so: []u8 = if (_.captured_stdout != null) try unsafe { _.allocator.dupe(u8, _.captured_stdout.?) } else try unsafe { _.allocator.alloc(u8, 0) };
        const se: []u8 = if (_.captured_stderr != null) try unsafe { _.allocator.dupe(u8, _.captured_stderr.?) } else try unsafe { _.allocator.alloc(u8, 0) };
        return Output.init(_.allocator, exit_st, so, se);
    }

    /// Wait up to `timeout_ns` nanoseconds for completion (`duct::Handle::wait_timeout`).
    pub fn waitTimeout(*_, timeout_ns: u64): !Output? {
        const deadline = monotonicNowNs() + @as(i128, timeout_ns);
        const st_opt = try _.inner.wait(WaitMode.deadline(deadline));
        if (st_opt == null) return null;
        try _.drainCaptures();
        const exit_st = try st_opt.?.check();
        const so: []u8 = if (_.captured_stdout != null) try unsafe { _.allocator.dupe(u8, _.captured_stdout.?) } else try unsafe { _.allocator.alloc(u8, 0) };
        const se: []u8 = if (_.captured_stderr != null) try unsafe { _.allocator.dupe(u8, _.captured_stderr.?) } else try unsafe { _.allocator.alloc(u8, 0) };
        return Output.init(_.allocator, exit_st, so, se);
    }

    /// Kill all running child processes in this expression (`duct::Handle::kill`).
    pub fn kill(*_): !void {
        try _.inner.kill();
    }

    /// Send a POSIX signal to all child processes in this expression (`duct::unix::HandleExt::send_signal`).
    pub fn sendSignal(*_, sig: i32): !void {
        try _.inner.sendSignal(sig);
    }

    /// Return the list of OS PIDs belonging to this expression (`duct::Handle::pids`).
    pub fn pids(*_): ![]u32 {
        let out = std.ArrayListUnmanaged(u32).empty;
        errdefer out.deinit(_.allocator);
        try _.inner.collectPids(&out);
        return try out.toOwnedSlice(_.allocator);
    }
}

/// Streaming stdout reader handle returned by `Expression.reader()` (`duct::ReaderHandle`).
pub struct ReaderHandle {
    pub handle: Handle,
    pub read_fd: i32,
    pub eof_reached: bool,

    pub static fn init(handle: Handle, read_fd: i32): ReaderHandle {
        return ReaderHandle { handle: handle, read_fd: read_fd, eof_reached: false };
    }

    pub fn deinit(*_) {
        if (_.read_fd >= 0) {
            * = unsafe { c.close(_.read_fd) };
            _.read_fd = -1;
        }
        _.handle.deinit();
    }

    /// Read a chunk of bytes from the child's stdout. On EOF, waits for child exit and checks status.
    pub fn read(*_, buf: []u8): !usize {
        if (_.eof_reached or _.read_fd < 0) return 0;
        while (true) {
            const n = unsafe { c.read(_.read_fd, buf.ptr, buf.len) };
            if (n < 0) {
                const err_no = unsafe { c._errno().* };
                if (err_no == EINTR_CODE) continue;
                return error.ReadFailed;
            }
            if (n == 0) {
                _.eof_reached = true;
                * = unsafe { c.close(_.read_fd) };
                _.read_fd = -1;
                let out = try _.handle.wait();
                out.deinit();
                return 0;
            }
            return @intCast(n);
        }
    }

    /// Read all remaining stdout bytes and wait for child completion.
    pub fn readToEnd(*_, allocator: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(allocator);
        let chunk: [4096]u8 = undefined;
        while (true) {
            const n = try _.read(chunk[0..]);
            if (n == 0) break;
            try out.appendSlice(chunk[0..n]);
        }
        return try out.toOwnedSlice();
    }

    pub fn tryWait(*_): !Output? {
        return try _.handle.tryWait();
    }

    pub fn kill(*_): !void {
        try _.handle.kill();
    }

    pub fn pids(*_): ![]u32 {
        return try _.handle.pids();
    }
}

/// Argument pack for the background stdin-bytes writer thread.
pub struct StdinWriterTask {
    pub fd: i32,
    pub data: []const u8,
}

pub fn stdinWriterEntry(task: StdinWriterTask) {
    writeAllFdIgnoreBrokenPipe(task.fd, task.data) catch {};
    * = unsafe { c.close(task.fd) };
}
