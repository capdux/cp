// Type definitions for CP

import { now as perfNow } from "../../performance-now/src/index.cp";
export enum LogLevel {
    Silent,
    Error,
    Warn,
    Info,
    Verbose
}

export enum EventKind {
    Status,
    StatusEnd,
    Warning
}

export class LogEvent {
    kind: EventKind,
    title: []u8,
    message: []u8,
}

export class TimeEntry {
    id: []u8,
    start_ms: f64,
    duration_ms: f64,
    finished: bool,
}

export class LogRecord {
    namespace: []u8,
    message: []u8,
    color: u8,
}

export fn greenify(allocator: std.mem.Allocator, text: &[]u8): ![]u8;
export fn redify(allocator: std.mem.Allocator, text: &[]u8): ![]u8;
export class LighthouseLogger {
    level: LogLevel,
    columns: usize,
    events: std.ArrayList(LogEvent),
    records: std.ArrayList(LogRecord),
    marks: std.ArrayList(TimeEntry),
    fn init(): LighthouseLogger;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn setLevel(_: auto, level_name: &[]u8);
    fn isVerbose(): bool;
    fn isEnabled(msg_level: LogLevel): bool;
    fn colorForNamespace(ns: &[]u8): u8;
    fn record(_: auto, allocator: std.mem.Allocator, title: &[]u8, msg: &[]u8, msg_level: LogLevel): !void;
    fn issueStatus(_: auto, allocator: std.mem.Allocator, title: &[]u8, msg: &[]u8): !void;
    fn log(_: auto, allocator: std.mem.Allocator, title: &[]u8, msg: &[]u8): !void;
    fn warn(_: auto, allocator: std.mem.Allocator, title: &[]u8, msg: &[]u8): !void;
    fn logError(_: auto, allocator: std.mem.Allocator, title: &[]u8, msg: &[]u8): !void;
    fn verbose(_: auto, allocator: std.mem.Allocator, title: &[]u8, msg: &[]u8): !void;
    fn formatProtocol(_: auto, allocator: std.mem.Allocator, prefix: &[]u8, method: &[]u8, params_json: &[]u8, level_suffix: &[]u8): !void;
    fn time(_: auto, allocator: std.mem.Allocator, id: &[]u8, msg: &[]u8): !void;
    fn timeEnd(_: auto, allocator: std.mem.Allocator, id: &[]u8, msg: &[]u8): !void;
    fn getTimeEntries(): &[]TimeEntry;
    fn clearTimeEntries(_: auto, allocator: std.mem.Allocator);
}

