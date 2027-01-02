// Exec session state machine, multiplexed output splitter, and CmdWaitFor evaluator (src/core/containers/*/exec.rs, core/client/exec.rs).

const std = @import("std");
import { OwnedBytes } from "cap:col";
import { TcErr } from "./error.cp";
import { LogFrame, LogSource, LogStream } from "./logs.cp";
import { CmdWaitFor } from "./wait.cp";
import { ExecResult } from "./client.cp";

fn dupeBytes(alloc: std.mem.Allocator, s: []const u8): ([]u8)! {
    let b = OwnedBytes.fromSlice(alloc, s)?;
    return b.toOwnedSlice();
}

fn freeBytes(alloc: std.mem.Allocator, s: []u8) {
    if (s.len == 0) return;
    let b = OwnedBytes{ alloc: alloc, buf: s, len: s.len, items: s };
    b.deinit();
}

/// Lifecycle state of an interactive or detached `docker exec` invocation.
pub enum ExecState: u8 {
    Created,
    Running,
    Completed,
    Failed,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Created => "created",
            .Running => "running",
            .Completed => "completed",
            .Failed => "failed",
        };
    }
}

/// Response from `GET /exec/{id}/json`.
pub struct ExecInspectResult {
    exec_id: []u8 = [],
    container_id: []u8 = [],
    running: bool = false,
    exit_code: i64? = null,
    pid: i64 = 0,

    pub static fn init(alloc: std.mem.Allocator, exec_id: []const u8, container_id: []const u8, running: bool, exit_code: i64?): ExecInspectResult! {
        const eid = dupeBytes(alloc, exec_id)?;
        errdefer freeBytes(alloc, eid);
        return ExecInspectResult{
            exec_id: eid,
            container_id: dupeBytes(alloc, container_id)?,
            running: running,
            exit_code: exit_code,
            pid: if (running) 2001 else 0,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        freeBytes(alloc, _.exec_id);
        freeBytes(alloc, _.container_id);
    }
}

/// Full exec session managing stdout/stderr multiplexed frames and `CmdWaitFor` checks.
pub struct ExecSession {
    exec_id: []u8 = [],
    container_id: []u8 = [],
    state: ExecState = .Created,
    exit_code: i64? = null,
    output: LogStream = LogStream.init(),

    pub static fn init(alloc: std.mem.Allocator, exec_id: []const u8, container_id: []const u8): ExecSession! {
        const eid = dupeBytes(alloc, exec_id)?;
        errdefer freeBytes(alloc, eid);
        return ExecSession{
            exec_id: eid,
            container_id: dupeBytes(alloc, container_id)?,
            state: .Created,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        freeBytes(alloc, _.exec_id);
        freeBytes(alloc, _.container_id);
        _.output.deinit(alloc);
    }

    pub fn markStarted(*_) {
        _.state = .Running;
    }

    pub fn feedStdout(*_, alloc: std.mem.Allocator, data: []const u8): !void {
        _.output.pushStdout(alloc, data)?;
    }

    pub fn feedStderr(*_, alloc: std.mem.Allocator, data: []const u8): !void {
        _.output.pushStderr(alloc, data)?;
    }

    /// Feed a raw Docker 8-byte multiplexed frame stream directly into this session.
    pub fn feedMultiplexedBytes(*_, alloc: std.mem.Allocator, raw: []const u8): !void {
        let decoded = LogFrame.decodeDockerStream(alloc, raw)?;
        defer decoded.deinit(alloc);
        for (f of decoded.frames.items) {
            if (f.isStdErr()) {
                _.output.pushStderr(alloc, f.payload)?;
            } else {
                _.output.pushStdout(alloc, f.payload)?;
            }
        }
    }

    pub fn markCompleted(*_, exit_code: i64) {
        _.exit_code = exit_code;
        _.state = if (exit_code == 0) .Completed else .Failed;
    }

    pub fn inspect(alloc: std.mem.Allocator): ExecInspectResult! {
        return ExecInspectResult.init(alloc, _.exec_id, _.container_id, _.state == .Running, _.exit_code);
    }

    /// Evaluate whether `cond` (`CmdWaitFor`) is satisfied by this session's current output/exit code.
    pub fn isReady(cond: CmdWaitFor): bool {
        return switch (cond.kind) {
            .Nothing, .DurationMs => true,
            .StdOutMessage => _.output.countMatches(.StdOut, cond.message) > 0,
            .StdErrMessage => _.output.countMatches(.StdErr, cond.message) > 0,
            .Exit => _.exit_code != null,
            .ExitCode => {
                if (ec := _.exit_code) return ec == cond.exit_code;
                return false;
            },
        };
    }

    /// Convert this completed session into an `ExecResult`.
    pub fn intoResult(alloc: std.mem.Allocator): ExecResult! {
        const out_bytes = _.output.collectBytes(alloc, .StdOut)?;
        defer freeBytes(alloc, out_bytes);
        const err_bytes = _.output.collectBytes(alloc, .StdErr)?;
        defer freeBytes(alloc, err_bytes);
        return ExecResult.init(alloc, _.exit_code orelse -1, out_bytes, err_bytes);
    }
}
