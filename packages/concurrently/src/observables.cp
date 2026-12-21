const std = @import("std");
import { strEq } from "cap:ascii";
import { Command } from "./command.cp";

pub enum StreamEventKind {
    stdout_data,
    stderr_data,
    error_event,
    close_event,
    timer_start,
    timer_end,
}

pub struct StreamEvent {
    pub kind: StreamEventKind,
    pub command_index: usize,
    pub exit_code: i32 = 0,
    pub timestamp_ms: i64 = 0,
    pub payload: []u8,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.payload); }
    }
}

pub type EventSubscriber = fn (ev: StreamEvent): void;

// Lightweight reactive event bus mirroring dist/lib/observables.js Subject/Observable streams.
pub struct EventBus {
    pub events: std.ArrayList(StreamEvent) = .empty,
    pub subscribers: std.ArrayList(EventSubscriber) = .empty,
    pub completed: bool = false,

    pub static fn init(): EventBus {
        return EventBus{};
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (*ev of _.events.items) ev.deinit(allocator);
        _.events.deinit(allocator);
        _.subscribers.deinit(allocator);
    }

    pub fn subscribe(*_, allocator: std.mem.Allocator, cb: EventSubscriber): !void {
        try _.subscribers.append(allocator, cb);
    }

    pub fn next(*_, allocator: std.mem.Allocator, kind: StreamEventKind, cmd_idx: usize, payload: []const u8, ts_ms: i64): !void {
        if (_.completed) return;
        const ev = StreamEvent{
            kind: kind,
            command_index: cmd_idx,
            timestamp_ms: ts_ms,
            payload: try unsafe { allocator.dupe(u8, payload) },
        };
        try _.events.append(allocator, ev);
        for (cb of _.subscribers.items) {
            cb(ev);
        }
    }

    pub fn emitClose(*_, allocator: std.mem.Allocator, cmd_idx: usize, exit_code: i32, ts_ms: i64): !void {
        if (_.completed) return;
        const ev = StreamEvent{
            kind: .close_event,
            command_index: cmd_idx,
            exit_code: exit_code,
            timestamp_ms: ts_ms,
            payload: try unsafe { allocator.dupe(u8, "") },
        };
        try _.events.append(allocator, ev);
        for (cb of _.subscribers.items) {
            cb(ev);
        }
    }

    pub fn complete(*_) {
        _.completed = true;
    }

    pub fn countByKind(kind: StreamEventKind): usize {
        let n: usize = 0;
        for (ev of _.events.items) {
            if (ev.kind == kind) n += 1;
        }
        return n;
    }
}

// Mirrors dist/lib/flow-control/output-error-handler.js
// Tracks write errors on output streams (e.g. EPIPE when downstream pipe closes)
// and triggers clean abort of active commands.
pub struct OutputErrorHandler {
    pub aborted: bool = false,
    pub last_error: ([]u8)? = null,

    pub static fn init(): OutputErrorHandler {
        return OutputErrorHandler{};
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (e := _.last_error) unsafe { allocator.free(e); }
        _.last_error = null;
    }

    pub fn handleWriteError(*_, allocator: std.mem.Allocator, err_code: []const u8): !bool {
        if (_.aborted) return false;
        _.aborted = true;
        if (prev := _.last_error) unsafe { allocator.free(prev); }
        _.last_error = try unsafe { allocator.dupe(u8, err_code) };
        return true;
    }

    pub fn isBrokenPipe(): bool {
        if (e := _.last_error) {
            return strEq(e, "EPIPE") || strEq(e, "ERR_STREAM_DESTROYED");
        }
        return false;
    }
}

// Mirrors dist/bin/console-codepage.js (Windows UTF-8 console codepage management)
pub const UTF8_CODEPAGE: u32 = 65001;

pub struct ConsoleCodepageState {
    pub original_codepage: u32 = 0,
    pub current_codepage: u32 = UTF8_CODEPAGE,
    pub switched: bool = false,

    pub static fn init(original: u32): ConsoleCodepageState {
        return ConsoleCodepageState{
            original_codepage: original,
            current_codepage: original,
            switched: false,
        };
    }

    pub fn enableUtf8(*_): bool {
        if (_.current_codepage == UTF8_CODEPAGE) return false;
        _.current_codepage = UTF8_CODEPAGE;
        _.switched = true;
        return true;
    }

    pub fn restore(*_): bool {
        if (!_.switched) return false;
        _.current_codepage = _.original_codepage;
        _.switched = false;
        return true;
    }
}

pub fn parseChcpOutput(output: []const u8): u32? {
    // Windows `chcp` outputs e.g. "Active code page: 437" or "Active code page: 65001"
    const colon = std.mem.indexOfScalar(u8, output, ':') orelse return null;
    let pos = colon + 1;
    while (pos < output.len && (output[pos] == ' ' || output[pos] == '\t')) pos += 1;
    let end = pos;
    while (end < output.len && output[end] >= '0' && output[end] <= '9') end += 1;
    if (end == pos) return null;
    return std.fmt.parseInt(u32, output[pos..end], 10) catch null;
}

pub fn countRunningCommands(commands: []const Command): usize {
    let n: usize = 0;
    for (cmd of commands) {
        if (cmd.state == .started) n += 1;
    }
    return n;
}
