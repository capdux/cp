// Exec session state machine, multiplexed output splitter, and CmdWaitFor evaluator (src/core/containers/*/exec.rs, core/client/exec.rs).

const std = @import("std");
import { TcErr } from "./error.cp";
import { LogFrame, LogSource, LogStream } from "./logs.cp";
import { CmdWaitFor } from "./wait.cp";
import { ExecResult } from "./client.cp";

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
        const eid = alloc.dupe(u8, exec_id)?;
        errdefer alloc.free(eid);
        return ExecInspectResult{
            exec_id: eid,
            container_id: alloc.dupe(u8, container_id)?,
            running: running,
            exit_code: exit_code,
            pid: if (running) 2001 else 0,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.exec_id.len > 0) alloc.free(_.exec_id);
        if (_.container_id.len > 0) alloc.free(_.container_id);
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
        const eid = alloc.dupe(u8, exec_id)?;
        errdefer alloc.free(eid);
        return ExecSession{
            exec_id: eid,
            container_id: alloc.dupe(u8, container_id)?,
            state: .Created,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.exec_id.len > 0) alloc.free(_.exec_id);
        if (_.container_id.len > 0) alloc.free(_.container_id);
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
        defer alloc.free(out_bytes);
        const err_bytes = _.output.collectBytes(alloc, .StdErr)?;
        defer alloc.free(err_bytes);
        return ExecResult.init(alloc, _.exit_code orelse -1, out_bytes, err_bytes);
    }
}
