// Command output representation, exit status, and OutputError diagnostics.
// Mirrors crates.io/assert_cmd/src/output.rs.

const std = @import("std");
import { OwnedBytes } from "cap:col";

import { isPrintable, hexCharLower } from "cap:ascii";
import { Palette } from "./color.cp";

/// Termination status of a child process.
pub enum ExitStatusKind: u8 {
    exited,
    signaled,
    stopped,
    unknown,
}

/// Cross-platform process exit status.
pub struct ExitStatus {
    kind: ExitStatusKind,
    code_val: i32,

    pub static fn fromCode(exit_code: i32): ExitStatus {
        return ExitStatus { kind: ExitStatusKind.exited, code_val: exit_code };
    }

    pub static fn fromSignal(sig: i32): ExitStatus {
        return ExitStatus { kind: ExitStatusKind.signaled, code_val: sig };
    }

    pub static fn fromStopped(sig: i32): ExitStatus {
        return ExitStatus { kind: ExitStatusKind.stopped, code_val: sig };
    }

    pub static fn unknownStatus(): ExitStatus {
        return ExitStatus { kind: ExitStatusKind.unknown, code_val: -1 };
    }

    /// Returns true if the process exited cleanly with exit code 0.
    pub fn success(): bool {
        return _.kind == ExitStatusKind.exited and _.code_val == 0;
    }

    /// Returns the exit code if the process exited normally, or null if terminated by signal.
    pub fn code(): i32? {
        if (_.kind == ExitStatusKind.exited) {
            return _.code_val;
        }
        return null;
    }

    /// Returns the terminating signal number if killed by signal, or null otherwise.
    pub fn signal(): i32? {
        if (_.kind == ExitStatusKind.signaled) {
            return _.code_val;
        }
        return null;
    }

    /// Returns true if the process was terminated by a signal (interrupted).
    pub fn isInterrupted(): bool {
        return _.kind == ExitStatusKind.signaled or _.kind == ExitStatusKind.stopped;
    }

    /// Format exit status into a human-readable string (e.g., "exit status: 0", "signal: 9").
    pub fn formatAlloc(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        try _.writeTo(alloc, &out);
        return try out.toOwnedSlice(alloc);
    }

    pub fn writeTo(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8)): !void {
        let num_buf: [32]u8 = undefined;
        switch (_.kind) {
            ExitStatusKind.exited => {
                try out.appendSlice(alloc, "exit status: ");
                const s = std.fmt.bufPrint(&num_buf, "{d}", .{_.code_val}) catch "0";
                try out.appendSlice(alloc, s);
            },
            ExitStatusKind.signaled => {
                try out.appendSlice(alloc, "signal: ");
                const s = std.fmt.bufPrint(&num_buf, "{d}", .{_.code_val}) catch "0";
                try out.appendSlice(alloc, s);
            },
            ExitStatusKind.stopped => {
                try out.appendSlice(alloc, "stopped by signal: ");
                const s = std.fmt.bufPrint(&num_buf, "{d}", .{_.code_val}) catch "0";
                try out.appendSlice(alloc, s);
            },
            ExitStatusKind.unknown => {
                try out.appendSlice(alloc, "unknown exit status");
            },
        }
    }
}

/// Captured output of a completed command (status, stdout, stderr).
pub struct Output {
    status: ExitStatus,
    stdout: []u8,
    stderr: []u8,
    owned: bool,

    /// Create an owned Output by duplicating stdout and stderr slices.
    pub static fn initOwned(alloc: std.mem.Allocator, status: ExitStatus, stdout_data: []const u8, stderr_data: []const u8): !Output {
        const out_copy = try unsafe { alloc.dupe(u8, stdout_data) };
        errdefer { unsafe { alloc.free(out_copy); } }
        const err_copy = try unsafe { alloc.dupe(u8, stderr_data) };
        return Output {
            status: status,
            stdout: out_copy,
            stderr: err_copy,
            owned: true,
        };
    }

    /// Create an Output from already-owned allocated buffers.
    pub static fn fromOwnedBuffers(status: ExitStatus, stdout_buf: []u8, stderr_buf: []u8): Output {
        return Output {
            status: status,
            stdout: stdout_buf,
            stderr: stderr_buf,
            owned: true,
        };
    }

    /// Create a borrowed (non-owning) Output view over existing mutable/empty slices.
    pub static fn empty(status: ExitStatus): Output {
        return Output {
            status: status,
            stdout: &.{},
            stderr: &.{},
            owned: false,
        };
    }

    /// Clone an Output into a newly owned copy.
    pub fn clone(alloc: std.mem.Allocator): !Output {
        return try Output.initOwned(alloc, _.status, _.stdout, _.stderr);
    }

    /// Free owned stdout and stderr buffers.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.owned) {
            if (_.stdout.len > 0) {
                unsafe { alloc.free(_.stdout); }
            }
            if (_.stderr.len > 0) {
                unsafe { alloc.free(_.stderr); }
            }
            _.stdout = &.{};
            _.stderr = &.{};
            _.owned = false;
        }
    }

    pub fn stdoutSlice(): []const u8 {
        return _.stdout;
    }

    pub fn stderrSlice(): []const u8 {
        return _.stderr;
    }

    pub fn isSuccess(): bool {
        return _.status.success();
    }

    pub fn exitCode(): i32? {
        return _.status.code();
    }
}

/// Error kind for OutputError (distinguishes spawn/IO failure vs non-zero exit).
pub enum OutputCauseKind: u8 {
    unexpected_status,
    spawn_failed,
    io_failed,
    timeout_expired,
}

/// Error returned when a command fails to execute or exits with a non-zero status.
pub struct OutputError {
    cmd_repr: []u8,
    stdin_data: ([]u8)?,
    output_val: Output?,
    cause_kind: OutputCauseKind,
    cause_msg: []u8,
    palette: Palette,

    /// Create an OutputError for a command that exited with non-zero status.
    pub static fn withOutput(alloc: std.mem.Allocator, cmd_repr: []const u8, output: Output): !OutputError {
        const cmd_copy = try unsafe { alloc.dupe(u8, cmd_repr) };
        errdefer { unsafe { alloc.free(cmd_copy); } }
        const msg = try unsafe { alloc.dupe(u8, "command exited with non-zero status") };
        return OutputError {
            cmd_repr: cmd_copy,
            stdin_data: null,
            output_val: output,
            cause_kind: OutputCauseKind.unexpected_status,
            cause_msg: msg,
            palette: Palette.autoDetect(),
        };
    }

    /// Create an OutputError for an IO / spawn / timeout failure.
    pub static fn withCause(alloc: std.mem.Allocator, cmd_repr: []const u8, kind: OutputCauseKind, message: []const u8): !OutputError {
        const cmd_copy = try unsafe { alloc.dupe(u8, cmd_repr) };
        errdefer { unsafe { alloc.free(cmd_copy); } }
        const msg_copy = try unsafe { alloc.dupe(u8, message) };
        return OutputError {
            cmd_repr: cmd_copy,
            stdin_data: null,
            output_val: null,
            cause_kind: kind,
            cause_msg: msg_copy,
            palette: Palette.autoDetect(),
        };
    }

    /// Attach stdin bytes for diagnostic display.
    pub fn setStdin(*_, alloc: std.mem.Allocator, data: []const u8): !void {
        if (prev := _.stdin_data) {
            unsafe { alloc.free(prev); }
        }
        _.stdin_data = try unsafe { alloc.dupe(u8, data) };
    }

    /// Override the ANSI palette used for formatting this error.
    pub fn setPalette(*_, palette: Palette) {
        _.palette = palette;
    }

    /// Return the captured Output if the process ran to completion.
    pub fn asOutput(): Output? {
        return _.output_val;
    }

    /// Return the command string representation.
    pub fn command(): []const u8 {
        return _.cmd_repr;
    }

    /// Return the cause kind.
    pub fn causeKind(): OutputCauseKind {
        return _.cause_kind;
    }

    /// Return the cause message.
    pub fn causeMessage(): []const u8 {
        return _.cause_msg;
    }

    /// Free all owned memory in OutputError.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.cmd_repr.len > 0) {
            unsafe { alloc.free(_.cmd_repr); }
            _.cmd_repr = &.{};
        }
        if (_.cause_msg.len > 0) {
            unsafe { alloc.free(_.cause_msg); }
            _.cause_msg = &.{};
        }
        if (s := _.stdin_data) {
            unsafe { alloc.free(s); }
            _.stdin_data = null;
        }
        if (_.output_val != null) {
            _.output_val.?.deinit(alloc);
            _.output_val = null;
        }
    }

    /// Format a rich human-readable diagnostic report of the command failure.
    pub fn formatAlloc(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        try _.writeTo(alloc, &out);
        return try out.toOwnedSlice(alloc);
    }

    pub fn writeTo(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8)): !void {
        try _.palette.writeError(alloc, out, "Unexpected failure.");
        try out.append(alloc, '\n');

        try _.palette.writeInfo(alloc, out, "command=");
        try out.append(alloc, '`');
        try out.appendSlice(alloc, _.cmd_repr);
        try out.appendSlice(alloc, "`\n");

        if (stdin_bytes := _.stdin_data) {
            try _.palette.writeInfo(alloc, out, "stdin=");
            try writeDebugBytes(alloc, out, stdin_bytes);
            try out.append(alloc, '\n');
        }

        if (o := _.output_val) {
            try _.palette.writeInfo(alloc, out, "code=");
            if (c := o.status.code()) {
                let num_buf: [32]u8 = undefined;
                const s = std.fmt.bufPrint(&num_buf, "{d}", .{c}) catch "0";
                try out.appendSlice(alloc, s);
            } else {
                try out.appendSlice(alloc, "<interrupted>");
            }
            try out.append(alloc, '\n');

            try _.palette.writeInfo(alloc, out, "stdout=");
            try writeDebugBytes(alloc, out, o.stdout);
            try out.append(alloc, '\n');

            try _.palette.writeInfo(alloc, out, "stderr=");
            try writeDebugBytes(alloc, out, o.stderr);
            try out.append(alloc, '\n');
        } else {
            try _.palette.writeInfo(alloc, out, "cause=");
            try out.appendSlice(alloc, _.cause_msg);
            try out.append(alloc, '\n');
        }
    }
}

/// Result of running a command and checking for zero exit status (`ok()`).
pub enum OutputResultTag: u8 {
    ok_val,
    err_val,
}

pub struct OutputResult {
    tag: OutputResultTag,
    ok_output: Output?,
    err_output: OutputError?,

    pub static fn ok(output: Output): OutputResult {
        return OutputResult {
            tag: OutputResultTag.ok_val,
            ok_output: output,
            err_output: null,
        };
    }

    pub static fn err(e: OutputError): OutputResult {
        return OutputResult {
            tag: OutputResultTag.err_val,
            ok_output: null,
            err_output: e,
        };
    }

    pub fn isOk(): bool {
        return _.tag == OutputResultTag.ok_val;
    }

    pub fn isErr(): bool {
        return _.tag == OutputResultTag.err_val;
    }

    pub fn unwrapOutput(): Output? {
        return _.ok_output;
    }

    pub fn unwrapErr(): OutputError? {
        return _.err_output;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.ok_output != null) {
            _.ok_output.?.deinit(alloc);
            _.ok_output = null;
        }
        if (_.err_output != null) {
            _.err_output.?.deinit(alloc);
            _.err_output = null;
        }
    }
}

/// Check an Output and convert it into an OutputResult (Ok if exit code == 0, Err otherwise).
pub fn checkOutputOk(alloc: std.mem.Allocator, cmd_repr: []const u8, output: Output): !OutputResult {
    if (output.status.success()) {
        return OutputResult.ok(output);
    }
    const err_val = try OutputError.withOutput(alloc, cmd_repr, output);
    return OutputResult.err(err_val);
}

/// Format arbitrary byte buffer for human-readable diagnostics:
/// - If valid UTF-8 with printable/whitespace chars, emit triple-quoted or single-quoted string.
/// - Otherwise emit escaped byte string (`\xNN`, `\n`, `\r`, `\t`, `\\`, `\"`).
pub fn writeDebugBytes(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), data: []const u8): !void {
    if (data.len == 0) {
        try out.appendSlice(alloc, "\"\"");
        return;
    }
    const is_utf8 = std.unicode.utf8ValidateSlice(data);
    let has_newline = false;
    let has_control = false;
    let i: usize = 0;
    while (i < data.len) {
        const b = data[i];
        if (b == '\n') {
            has_newline = true;
        } else if (b < 0x20 and b != '\t' and b != '\r') {
            has_control = true;
        } else if (b == 0x7f) {
            has_control = true;
        }
        i += 1;
    }

    if (is_utf8 and has_newline and !has_control) {
        try out.appendSlice(alloc, "\"\"\"\n");
        try out.appendSlice(alloc, data);
        if (data[data.len - 1] != '\n') {
            try out.append(alloc, '\n');
        }
        try out.appendSlice(alloc, "\"\"\"");
        return;
    }

    try out.append(alloc, '"');
    try writeEscapedBytes(alloc, out, data);
    try out.append(alloc, '"');
}

/// Escape non-printable and special bytes into a readable ASCII representation.
pub fn writeEscapedBytes(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), data: []const u8): !void {
    let i: usize = 0;
    while (i < data.len) {
        const b = data[i];
        switch (b) {
            '\n' => try out.appendSlice(alloc, "\\n"),
            '\r' => try out.appendSlice(alloc, "\\r"),
            '\t' => try out.appendSlice(alloc, "\\t"),
            '\\' => try out.appendSlice(alloc, "\\\\"),
            '"' => try out.appendSlice(alloc, "\\\""),
            0 => try out.appendSlice(alloc, "\\0"),
            else => {
                if (isPrintable(b)) {
                    try out.append(alloc, b);
                } else {
                    try out.appendSlice(alloc, "\\x");
                    try out.append(alloc, hexCharLower(b >> 4));
                    try out.append(alloc, hexCharLower(b & 0x0f));
                }
            },
        }
        i += 1;
    }
}

/// Format a byte buffer into an allocated debug string.
pub fn formatDebugBytes(alloc: std.mem.Allocator, data: []const u8): ![]u8 {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(alloc);
    try writeDebugBytes(alloc, &out, data);
    return try out.toOwnedSlice(alloc);
}

/// Format a byte buffer as a lossy UTF-8 string (replacing invalid sequences with U+FFFD).
pub fn formatUtf8Lossy(alloc: std.mem.Allocator, data: []const u8): ![]u8 {
    if (std.unicode.utf8ValidateSlice(data)) {
        return try unsafe { alloc.dupe(u8, data) };
    }
    let out = OwnedBytes.init(alloc);
    let i: usize = 0;
    while (i < data.len) {
        const seq_len = std.unicode.utf8ByteSequenceLength(data[i]) catch {
            try out.appendSlice("\xef\xbf\xbd");
            i += 1;
            continue;
        };
        if (i + seq_len > data.len) {
            try out.appendSlice("\xef\xbf\xbd");
            i += 1;
            continue;
        }
        * = std.unicode.utf8Decode(data[i..i + seq_len]) catch {
            try out.appendSlice("\xef\xbf\xbd");
            i += 1;
            continue;
        };
        try out.appendSlice(data[i..i + seq_len]);
        i += seq_len;
    }
    return try out.toOwnedSlice();
}
