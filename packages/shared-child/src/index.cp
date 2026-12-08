// Source: crates.io/shared_child@1.1.2 (https://github.com/oconnor663/shared_child.rs, MIT) | Upstream LOC: 611 -> CP LOC: 683 (111.8%)
//
// A library for awaiting and killing child processes from multiple threads.
// Uses POSIX `waitid(WNOWAIT)` on Unix/Linux so one thread can block waiting
// for a child to exit while another thread concurrently calls `tryWait`,
// `waitTimeout`, `waitDeadline`, `kill`, or `sendSignal` without PID reuse races.

const std = @import("std");
import mutexMod from "cap:sync/mutex";
import condMod from "cap:sync/condition";
const Mutex = mutexMod.Mutex;
const Condition = condMod.Condition;
import sys from "./sys/index.cp";
import unix_ext from "./unix.cp";

export {
    SIGHUP,
    SIGINT,
    SIGQUIT,
    SIGABRT,
    SIGKILL,
    SIGUSR1,
    SIGUSR2,
    SIGPIPE,
    SIGALRM,
    SIGTERM,
    SIGCONT,
    SIGSTOP,
    sendSignalRaw,
} from "./unix.cp";

export {
    computeTimeoutChunk,
    TimeoutChunk,
    MAX_DWMILLISECONDS,
    WAIT_OBJECT_0,
    WAIT_TIMEOUT,
    INFINITE,
} from "./sys/index.cp";

/// Normalized exit status returned by `SharedChild.wait`, `tryWait`, `waitTimeout`, and `waitDeadline`.
pub struct ExitStatus {
    pub kind: Kind,
    pub code_val: u8 = 0,
    pub signal_val: i32 = 0,
    pub raw_val: u32 = 0,

    pub const Kind = enum {
        exited,
        signal,
        stopped,
        unknown,
    };

    pub static fn fromTerm(term: std.process.Child.Term): ExitStatus {
        return switch (term) {
            .exited => |c| ExitStatus{ .kind = .exited, .code_val = c },
            .signal => |s| ExitStatus{ .kind = .signal, .signal_val = @intCast(@intFromEnum(s)) },
            .stopped => |s| ExitStatus{ .kind = .stopped, .signal_val = @intCast(@intFromEnum(s)) },
            .unknown => |u| ExitStatus{ .kind = .unknown, .raw_val = u },
        };
    }

    /// Returns `true` if the child exited normally with exit code 0.
    pub fn success(): bool {
        return _.kind == .exited and _.code_val == 0;
    }

    /// Returns the exit code if the child exited normally, or `null` if terminated by signal.
    pub fn code(): i32? {
        if (_.kind == .exited) {
            return @as(i32, _.code_val);
        }
        return null;
    }

    /// Returns the terminating signal number if terminated by a Unix signal, else `null`.
    pub fn signal(): i32? {
        if (_.kind == .signal) {
            return _.signal_val;
        }
        return null;
    }

    pub fn eql(other: ExitStatus): bool {
        return _.kind == other.kind and
            _.code_val == other.code_val and
            _.signal_val == other.signal_val and
            _.raw_val == other.raw_val;
    }
}

/// Internal state machine for coordinating concurrent waiters and signal senders.
pub const ChildState = union(enum) {
    not_waiting,
    waiting,
    exited: ExitStatus,
};

pub const StdioMode = enum {
    inherit,
    piped,
    null_io,

    pub fn toZig(): std.process.SpawnOptions.StdIo {
        return switch (_) {
            .inherit => .inherit,
            .piped => .pipe,
            .null_io => .ignore,
        };
    }
};

/// Command specification mirroring `std::process::Command` for spawning a `SharedChild`.
pub struct CommandSpec {
    pub argv: []const []const u8,
    pub stdin: StdioMode = .inherit,
    pub stdout: StdioMode = .inherit,
    pub stderr: StdioMode = .inherit,
    pub cwd: ([]const u8)? = null,
}

/// Thread-safe wrapper around a child process that allows concurrent `wait`,
/// `waitTimeout`, `waitDeadline`, `tryWait`, `kill`, and `sendSignal`.
pub struct SharedChild {
    mutex: Mutex = .{},
    condvar: Condition = .{},
    child: std.process.Child,
    state: ChildState = .not_waiting,
    io: std.Io,

    /// Spawn a new `SharedChild` from a `CommandSpec`.
    pub static fn spawn(io: std.Io, spec: CommandSpec): !SharedChild {
        const child = std.process.spawn(io, .{
            .argv = spec.argv,
            .stdin = spec.stdin.toZig(),
            .stdout = spec.stdout.toZig(),
            .stderr = spec.stderr.toZig(),
            .cwd = if (c := spec.cwd) .{ .path = c } else .inherit,
        })?;
        return SharedChild{
            .child = child,
            .state = .not_waiting,
            .io = io,
        };
    }

    /// Construct a `SharedChild` from an already spawned `std.process.Child`.
    /// Polls without reaping via `sys.tryWaitNoreap` to determine if the child
    /// has already exited (and reaps it if so).
    pub static fn fromChild(io: std.Io, child_in: std.process.Child): !SharedChild {
        let child = child_in;
        let state: ChildState = .not_waiting;
        if (child.id != null) {
            const handle = sys.getHandle(&child)?;
            if (sys.tryWaitNoreap(handle)?) {
                const term = child.wait(io)?;
                state = .{ .exited = ExitStatus.fromTerm(term) };
            }
        }
        return SharedChild{
            .child = child,
            .state = state,
            .io = io,
        };
    }

    pub fn id(*_): u32 {
        _.mutex.lock();
        defer _.mutex.unlock();
        if (cid := _.child.id) {
            return if (sys.is_windows) unsafe { @truncate(@intFromPtr(cid)) } else @intCast(cid);
        }
        return 0;
    }

    pub fn wait(*_): !ExitStatus {
        _.mutex.lock();
        while (true) {
            switch (_.state) {
                .exited => |st| { _.mutex.unlock(); return st; },
                .waiting => _.condvar.wait(&_.mutex),
                .not_waiting => break,
            }
        }
        _.state = .waiting;
        const handle = sys.getHandle(&_.child) catch |e| {
            _.state = .not_waiting;
            _.condvar.broadcast();
            _.mutex.unlock();
            return e;
        };
        _.mutex.unlock();
        const wait_res = sys.waitNoreap(handle);
        _.mutex.lock();
        _.state = .not_waiting;
        _.condvar.broadcast();
        wait_res catch |e| { _.mutex.unlock(); return e; };
        const term = _.child.wait(_.io) catch |e| { _.mutex.unlock(); return e; };
        const status = ExitStatus.fromTerm(term);
        _.state = .{ .exited = status };
        _.mutex.unlock();
        return status;
    }

    pub fn waitTimeout(*_, timeout_ns: u64): !ExitStatus? {
        const now = sys.monotonicNowNs();
        const max_u64: u64 = std.math.maxInt(u64);
        const deadline: u64 = std.math.add(u64, now, timeout_ns) catch max_u64;
        return _.waitDeadline(deadline);
    }

    pub fn waitDeadline(*_, deadline_ns: u64): !ExitStatus? {
        _.mutex.lock();
        while (true) {
            switch (_.state) {
                .exited => |st| { _.mutex.unlock(); return st; },
                .waiting => {
                    const now = sys.monotonicNowNs();
                    if (deadline_ns <= now) return _.tryWaitLocked();
                    _.condvar.timedWait(&_.mutex, deadline_ns - now) catch {};
                },
                .not_waiting => {
                    if (deadline_ns <= sys.monotonicNowNs()) return _.tryWaitLocked();
                    break;
                },
            }
        }
        _.state = .waiting;
        const handle = sys.getHandle(&_.child) catch |e| {
            _.state = .not_waiting;
            _.condvar.broadcast();
            _.mutex.unlock();
            return e;
        };
        _.mutex.unlock();
        const wait_res = sys.waitDeadlineNoreap(handle, deadline_ns);
        _.mutex.lock();
        _.state = .not_waiting;
        _.condvar.broadcast();
        const exited = wait_res catch |e| { _.mutex.unlock(); return e; };
        if (exited) {
            const term = _.child.wait(_.io) catch |e| { _.mutex.unlock(); return e; };
            const status = ExitStatus.fromTerm(term);
            _.state = .{ .exited = status };
            _.mutex.unlock();
            return status;
        }
        _.mutex.unlock();
        return null;
    }

    /// Non-blocking poll: return the child's `ExitStatus` if it has exited, or `null` if still running.
    pub fn tryWait(*_): !ExitStatus? {
        _.mutex.lock();
        return _.tryWaitLocked();
    }

    /// Internal helper: expects `_.mutex` to be locked on entry, unlocks before returning.
    fn tryWaitLocked(*_): !ExitStatus? {
        switch (_.state) {
            .exited => |st| {
                _.mutex.unlock();
                return st;
            },
            .not_waiting => {
                const handle = sys.getHandle(&_.child) catch |e| {
                    _.mutex.unlock();
                    return e;
                };
                const exited = sys.tryWaitNoreap(handle) catch |e| {
                    _.mutex.unlock();
                    return e;
                };
                if (exited) {
                    const term = _.child.wait(_.io) catch |e| {
                        _.mutex.unlock();
                        return e;
                    };
                    const status = ExitStatus.fromTerm(term);
                    _.state = .{ .exited = status };
                    _.mutex.unlock();
                    return status;
                }
                _.mutex.unlock();
                return null;
            },
            .waiting => {
                const handle = sys.getHandle(&_.child) catch |e| {
                    _.mutex.unlock();
                    return e;
                };
                const exited = sys.tryWaitNoreap(handle) catch |e| {
                    _.mutex.unlock();
                    return e;
                };
                if (exited) {
                    // Another thread is waiting; release lock and synchronize via wait().
                    _.mutex.unlock();
                    const status = _.wait()?;
                    return status;
                }
                _.mutex.unlock();
                return null;
            },
        }
    }

    /// Send a kill signal (SIGKILL on Unix) to the child process.
    /// Does not reap the child; call `wait()` afterwards to avoid leaving a zombie.
    /// If the process has already been reaped, this is a safe no-op.
    pub fn kill(*_): !void {
        return _.sendSignal(unix_ext.SIGKILL);
    }

    /// Unix `SharedChildExt::send_signal`: send a POSIX signal to the child process.
    /// If the process has already been reaped, returns `void` and does nothing.
    pub fn sendSignal(*_, signal: i32): !void {
        _.mutex.lock();
        defer _.mutex.unlock();
        switch (_.state) {
            .exited => { return; },
            else => {},
        }
        if (cid := _.child.id) {
            if (sys.is_windows) {
                _.child.kill(_.io);
                return;
            }
            return unix_ext.sendSignalRaw(@intCast(cid), signal);
        }
    }

    /// Consume the `SharedChild` and return the underlying `std.process.Child`.
    pub fn intoInner(*_): std.process.Child {
        _.mutex.lock();
        defer _.mutex.unlock();
        return _.child;
    }

    /// Take the child's stdin handle, if configured with `.piped`.
    pub fn takeStdin(*_): std.Io.File? {
        _.mutex.lock();
        defer _.mutex.unlock();
        const f = _.child.stdin;
        _.child.stdin = null;
        return f;
    }

    /// Take the child's stdout handle, if configured with `.piped`.
    pub fn takeStdout(*_): std.Io.File? {
        _.mutex.lock();
        defer _.mutex.unlock();
        const f = _.child.stdout;
        _.child.stdout = null;
        return f;
    }

    /// Take the child's stderr handle, if configured with `.piped`.
    pub fn takeStderr(*_): std.Io.File? {
        _.mutex.lock();
        defer _.mutex.unlock();
        const f = _.child.stderr;
        _.child.stderr = null;
        return f;
    }
}
