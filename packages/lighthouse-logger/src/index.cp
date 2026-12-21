// Source: npm/lighthouse-logger@2.0.2 (https://github.com/GoogleChrome/lighthouse, Apache-2.0) | Upstream LOC: 287 -> CP LOC: 254 (88.5%)
// Structured Lighthouse logger with level filtering, status/warning events, ANSI formatting, and timing marks.

const std = @import("std");
const builtin = @import("builtin");
import { now as perfNow } from "../../performance-now/src/index.cp";

pub const is_windows: bool = builtin.os.tag == .windows;
pub const LOGGING_BUFFER_COLUMNS: usize = 25;

// ANSI escape sequences
pub const GREEN: []const u8 = "\x1b[32m";
pub const RED: []const u8 = "\x1b[31m";
pub const YELLOW: []const u8 = "\x1b[33m";
pub const PURPLE: []const u8 = "\x1b[95m";
pub const RESET: []const u8 = "\x1b[0m";
pub const BOLD: []const u8 = "\x1b[1m";
pub const DIM: []const u8 = "\x1b[2m";

// Platform-aware Unicode/box-drawing symbols
pub const TICK: []const u8 = if (is_windows) "√" else "✓";
pub const CROSS: []const u8 = if (is_windows) "×" else "✘";
pub const WHITE_SMALL_SQUARE: []const u8 = if (is_windows) "·" else "▫";
pub const HEAVY_HORIZONTAL: []const u8 = if (is_windows) "─" else "━";
pub const HEAVY_VERTICAL: []const u8 = if (is_windows) "│ " else "┃ ";
pub const HEAVY_UP_AND_RIGHT: []const u8 = if (is_windows) "└" else "┗";
pub const HEAVY_VERTICAL_AND_RIGHT: []const u8 = if (is_windows) "├" else "┣";
pub const HEAVY_DOWN_AND_HORIZONTAL: []const u8 = if (is_windows) "┬" else "┳";
pub const DOUBLE_LIGHT_HORIZONTAL: []const u8 = "──";

pub enum LogLevel {
    Silent,
    Error,
    Warn,
    Info,
    Verbose,

    pub static fn fromString(s: []const u8): LogLevel {
        if (std.mem.eql(u8, s, "silent")) return LogLevel.Silent;
        if (std.mem.eql(u8, s, "error")) return LogLevel.Error;
        if (std.mem.eql(u8, s, "warn")) return LogLevel.Warn;
        if (std.mem.eql(u8, s, "verbose")) return LogLevel.Verbose;
        return LogLevel.Info;
    }
}

pub enum EventKind {
    Status,
    StatusEnd,
    Warning,
}

pub struct LogEvent {
    pub kind: EventKind;
    pub title: []u8;
    pub message: []u8;
}

pub struct TimeEntry {
    pub id: []u8;
    pub start_ms: f64;
    pub duration_ms: f64;
    pub finished: bool;
}

pub struct LogRecord {
    pub namespace: []u8;
    pub message: []u8;
    pub color: u8;
}

/// Surround `text` with ANSI green escape sequence and reset.
pub fn greenify(allocator: std.mem.Allocator, text: []const u8): ![]u8 {
    return std.fmt.allocPrint(allocator, "{s}{s}{s}", .{ GREEN, text, RESET });
}

/// Surround `text` with ANSI red escape sequence and reset.
pub fn redify(allocator: std.mem.Allocator, text: []const u8): ![]u8 {
    return std.fmt.allocPrint(allocator, "{s}{s}{s}", .{ RED, text, RESET });
}

/// Lighthouse logger instance with event emission, level gating, and performance marks.
pub struct LighthouseLogger {
    pub level: LogLevel;
    pub columns: usize;
    pub events: std.ArrayList(LogEvent);
    pub records: std.ArrayList(LogRecord);
    pub marks: std.ArrayList(TimeEntry);

    pub static fn init(): LighthouseLogger {
        return LighthouseLogger{
            level: LogLevel.Info,
            columns: 80,
            events: std.ArrayList(LogEvent).empty,
            records: std.ArrayList(LogRecord).empty,
            marks: std.ArrayList(TimeEntry).empty,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (ev of _.events.items) { unsafe { allocator.free(ev.title); } unsafe { allocator.free(ev.message); } }
        _.events.deinit(allocator);
        for (rec of _.records.items) { unsafe { allocator.free(rec.namespace); } unsafe { allocator.free(rec.message); } }
        _.records.deinit(allocator);
        for (m of _.marks.items) unsafe { allocator.free(m.id); }
        _.marks.deinit(allocator);
    }

    /// Set active log level ("silent", "error", "warn", "info", "verbose").
    pub fn setLevel(*_, level_name: []const u8) {
        _.level = LogLevel.fromString(level_name);
    }

    /// Return true when level is set to `"verbose"`.
    pub fn isVerbose(): bool {
        return _.level == LogLevel.Verbose;
    }

    fn isEnabled(msg_level: LogLevel): bool {
        return switch (_.level) {
            .Silent => false,
            .Error => msg_level == LogLevel.Error,
            .Warn => msg_level == LogLevel.Error || msg_level == LogLevel.Warn,
            .Info => msg_level != LogLevel.Verbose,
            .Verbose => true,
        };
    }

    fn colorForNamespace(ns: []const u8): u8 {
        if (std.mem.endsWith(u8, ns, "error")) return 1; // red
        if (std.mem.endsWith(u8, ns, "warn")) return 3; // yellow
        return 6; // cyan default
    }

    fn record(*_, allocator: std.mem.Allocator, title: []const u8, msg: []const u8, msg_level: LogLevel): !void {
        if (!_.isEnabled(msg_level)) return;
        const ns = try std.fmt.allocPrint(allocator, "LH:{s}", .{title});
        errdefer { unsafe { allocator.free(ns); } }
        try _.records.append(allocator, LogRecord{
            namespace: ns,
            message: try unsafe { allocator.dupe(u8, msg) },
            color: _.colorForNamespace(ns),
        });
    }

    fn issueStatus(*_, allocator: std.mem.Allocator, title: []const u8, msg: []const u8): !void {
        if (std.mem.eql(u8, title, "status")) {
            try _.events.append(allocator, LogEvent{
                kind: EventKind.Status,
                title: try unsafe { allocator.dupe(u8, title) },
                message: try unsafe { allocator.dupe(u8, msg) },
            });
        } else if (std.mem.eql(u8, title, "statusEnd")) {
            try _.events.append(allocator, LogEvent{
                kind: EventKind.StatusEnd,
                title: try unsafe { allocator.dupe(u8, title) },
                message: try unsafe { allocator.dupe(u8, msg) },
            });
        }
    }

    /// Log a standard message and emit status event if `title` is `"status"` or `"statusEnd"`.
    pub fn log(*_, allocator: std.mem.Allocator, title: []const u8, msg: []const u8): !void {
        try _.issueStatus(allocator, title, msg);
        try _.record(allocator, title, msg, LogLevel.Info);
    }

    /// Log a warning message and emit a `Warning` event.
    pub fn warn(*_, allocator: std.mem.Allocator, title: []const u8, msg: []const u8): !void {
        try _.events.append(allocator, LogEvent{
            kind: EventKind.Warning,
            title: try unsafe { allocator.dupe(u8, title) },
            message: try unsafe { allocator.dupe(u8, msg) },
        });
        const full = try std.fmt.allocPrint(allocator, "{s}:warn", .{title});
        defer { unsafe { allocator.free(full); } }
        try _.record(allocator, full, msg, LogLevel.Warn);
    }

    /// Log an error message.
    pub fn logError(*_, allocator: std.mem.Allocator, title: []const u8, msg: []const u8): !void {
        const full = try std.fmt.allocPrint(allocator, "{s}:error", .{title});
        defer { unsafe { allocator.free(full); } }
        try _.record(allocator, full, msg, LogLevel.Error);
    }

    /// Log a verbose message and emit status event if applicable.
    pub fn verbose(*_, allocator: std.mem.Allocator, title: []const u8, msg: []const u8): !void {
        try _.issueStatus(allocator, title, msg);
        const full = try std.fmt.allocPrint(allocator, "{s}:verbose", .{title});
        defer { unsafe { allocator.free(full); } }
        try _.record(allocator, full, msg, LogLevel.Verbose);
    }

    /// Format a DevTools protocol event, omitting `IO.read` payloads and truncating to terminal width.
    pub fn formatProtocol(
        *_,
        allocator: std.mem.Allocator,
        prefix: []const u8,
        method: []const u8,
        params_json: []const u8,
        level_suffix: []const u8,
    ): !void {
        const eff_method = if (method.len > 0) method else "?????";
        const overhead = eff_method.len + prefix.len + LOGGING_BUFFER_COLUMNS;
        const max_len = if (_.columns > overhead) _.columns - overhead else 0;
        const snippet = if (params_json.len > 0 && !std.mem.eql(u8, eff_method, "IO.read"))
            params_json[0..if (params_json.len < max_len) params_json.len else max_len]
        else
            "";
        const title = try std.fmt.allocPrint(allocator, "{s}:{s}", .{ prefix, level_suffix });
        defer { unsafe { allocator.free(title); } }
        const line = try std.fmt.allocPrint(allocator, "{s} {s}", .{ eff_method, snippet });
        defer { unsafe { allocator.free(line); } }
        try _.record(allocator, title, line, LogLevel.Info);
    }

    /// Start a named timing mark (`Log.time`).
    pub fn time(*_, allocator: std.mem.Allocator, id: []const u8, msg: []const u8): !void {
        try _.marks.append(allocator, TimeEntry{
            id: try unsafe { allocator.dupe(u8, id) },
            start_ms: perfNow(),
            duration_ms: 0.0,
            finished: false,
        });
        try _.log(allocator, "status", msg);
    }

    /// Stop a named timing mark (`Log.timeEnd`).
    pub fn timeEnd(*_, allocator: std.mem.Allocator, id: []const u8, msg: []const u8): !void {
        try _.verbose(allocator, "statusEnd", msg);
        const end_ts = perfNow();
        let i = _.marks.items.len;
        while (i > 0) {
            i -= 1;
            if (!_.marks.items[i].finished && std.mem.eql(u8, _.marks.items[i].id, id)) {
                _.marks.items[i].duration_ms = end_ts - _.marks.items[i].start_ms;
                _.marks.items[i].finished = true;
                break;
            }
        }
    }

    /// Return all recorded timing entries (`Log.getTimeEntries`).
    pub fn getTimeEntries(): []const TimeEntry {
        return _.marks.items;
    }

    /// Clear recorded timing entries (`Log.takeTimeEntries` reset helper).
    pub fn clearTimeEntries(*_, allocator: std.mem.Allocator) {
        for (m of _.marks.items) unsafe { allocator.free(m.id); }
        _.marks.clearRetainingCapacity();
    }
}
