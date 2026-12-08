// Structured Logger for AI SDK (1:1 port of ai@7.1.1 src/logger/*).
// Supports log levels, contextual child loggers, sensitive data redaction,
// in-memory ring capture, and JSON/human-readable formatting.

import { strEq } from "cap:ascii";
import { eqlIgnoreCase, containsStr, appendEscapedJsonString, currentTimeMs } from "./util.cp";
const std = @import("std");

pub enum LogLevel {
    Debug,
    Info,
    Warn,
    Error,
    Silent,
}

pub fn logLevelRank(level: LogLevel): u8 {
    switch (level) {
        .Debug => return 10,
        .Info => return 20,
        .Warn => return 30,
        .Error => return 40,
        .Silent => return 100,
    }
}

pub fn logLevelName(level: LogLevel): string {
    switch (level) {
        .Debug => return "debug",
        .Info => return "info",
        .Warn => return "warn",
        .Error => return "error",
        .Silent => return "silent",
    }
}

pub fn parseLogLevel(name: string): LogLevel {
    if (eqlIgnoreCase(name, "debug")) return .Debug;
    if (eqlIgnoreCase(name, "info")) return .Info;
    if (eqlIgnoreCase(name, "warn") || eqlIgnoreCase(name, "warning")) return .Warn;
    if (eqlIgnoreCase(name, "error")) return .Error;
    if (eqlIgnoreCase(name, "silent") || eqlIgnoreCase(name, "none")) return .Silent;
    return .Info;
}

pub struct LogField {
    key: string,
    value: string,
}

pub struct LogEntry {
    timestamp_ms: i64 = 0,
    level: LogLevel = .Info,
    namespace: string = "ai",
    message: string = "",
    fields: []const LogField = [],

    pub fn formatText(allocator: std.mem.Allocator): !string {
        let buf = std.ArrayListUnmanaged(u8).empty;
        errdefer buf.deinit(allocator);
        let head = try std.fmt.allocPrint(
            allocator,
            "[{d}] [{s}] [{s}] {s}",
            .{ _.timestamp_ms, logLevelName(_.level), _.namespace, _.message }
        );
        defer allocator.free(head);
        try buf.appendSlice(allocator, head);
        for (f of _.fields) {
            try buf.append(allocator, ' ');
            try buf.appendSlice(allocator, f.key);
            try buf.append(allocator, '=');
            try buf.appendSlice(allocator, f.value);
        }
        return try buf.toOwnedSlice(allocator);
    }

    pub fn formatJson(allocator: std.mem.Allocator): !string {
        let buf = std.ArrayListUnmanaged(u8).empty;
        errdefer buf.deinit(allocator);
        let head = try std.fmt.allocPrint(allocator, "{{\"timestamp\":{d},\"level\":\"{s}\",\"namespace\":", .{
            _.timestamp_ms,
            logLevelName(_.level),
        });
        defer allocator.free(head);
        try buf.appendSlice(allocator, head);
        try appendEscapedJsonString(allocator, &buf, _.namespace);
        try buf.appendSlice(allocator, ",\"message\":");
        try appendEscapedJsonString(allocator, &buf, _.message);
        if (_.fields.len > 0) {
            try buf.appendSlice(allocator, ",\"fields\":{");
            let idx: usize = 0;
            while (idx < _.fields.len) {
                if (idx > 0) try buf.append(allocator, ',');
                try appendEscapedJsonString(allocator, &buf, _.fields[idx].key);
                try buf.append(allocator, ':');
                try appendEscapedJsonString(allocator, &buf, _.fields[idx].value);
                idx += 1;
            }
            try buf.append(allocator, '}');
        }
        try buf.append(allocator, '}');
        return try buf.toOwnedSlice(allocator);
    }
}

pub const REDACTED_PLACEHOLDER: string = "[REDACTED]";

pub const DEFAULT_SENSITIVE_KEYS: []const string = &.{
    "apikey",
    "api_key",
    "api-key",
    "authorization",
    "token",
    "access_token",
    "refresh_token",
    "secret",
    "password",
    "passwd",
    "credential",
    "private_key",
    "x-api-key",
};

pub fn isSensitiveKey(key: string): bool {
    for (sk of DEFAULT_SENSITIVE_KEYS) {
        if (eqlIgnoreCase(key, sk)) return true;
        if (containsIgnoreCase(key, sk)) return true;
    }
    return false;
}

pub fn redactFieldValue(key: string, value: string): string {
    if (isSensitiveKey(key)) return REDACTED_PLACEHOLDER;
    if (value.len >= 7 && eqlIgnoreCase(value[0..7], "bearer ")) {
        return REDACTED_PLACEHOLDER;
    }
    if (value.len >= 3 && strEq(value[0..3], "sk-")) {
        return REDACTED_PLACEHOLDER;
    }
    return value;
}

pub fn redactTextAlloc(allocator: std.mem.Allocator, text: string): !string {
    // Redact inline "Bearer <token>" or "sk-<key>" occurrences
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);
    let i: usize = 0;
    while (i < text.len) {
        if (i + 7 <= text.len && eqlIgnoreCase(text[i .. i + 7], "bearer ")) {
            try out.appendSlice(allocator, "Bearer ");
            try out.appendSlice(allocator, REDACTED_PLACEHOLDER);
            i += 7;
            while (i < text.len && text[i] != ' ' && text[i] != '\n' && text[i] != '\r' && text[i] != '"' && text[i] != ',') {
                i += 1;
            }
            continue;
        }
        if (i + 3 <= text.len && strEq(text[i .. i + 3], "sk-")) {
            try out.appendSlice(allocator, REDACTED_PLACEHOLDER);
            i += 3;
            while (i < text.len && text[i] != ' ' && text[i] != '\n' && text[i] != '\r' && text[i] != '"' && text[i] != ',') {
                i += 1;
            }
            continue;
        }
        try out.append(allocator, text[i]);
        i += 1;
    }
    return try out.toOwnedSlice(allocator);
}

pub struct LoggerOptions {
    level: LogLevel = .Info,
    namespace: string = "ai",
    redact_sensitive: bool = true,
    max_buffer_entries: usize = 1024,
    write_to_stderr: bool = false,
}

pub struct Logger {
    level: LogLevel = .Info,
    namespace: string = "ai",
    redact_sensitive: bool = true,
    max_buffer_entries: usize = 1024,
    write_to_stderr: bool = false,
    bound_fields: std.ArrayListUnmanaged(LogField) = std.ArrayListUnmanaged(LogField).empty,
    entries: std.ArrayListUnmanaged(LogEntry) = std.ArrayListUnmanaged(LogEntry).empty,
    owned_field_slices: std.ArrayListUnmanaged([]LogField) = std.ArrayListUnmanaged([]LogField).empty,

    pub static fn init(opts: LoggerOptions): Logger {
        return Logger{
            level: opts.level,
            namespace: opts.namespace,
            redact_sensitive: opts.redact_sensitive,
            max_buffer_entries: opts.max_buffer_entries,
            write_to_stderr: opts.write_to_stderr,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.bound_fields.deinit(allocator);
        for (slice of _.owned_field_slices.items) {
            allocator.free(slice);
        }
        _.owned_field_slices.deinit(allocator);
        _.entries.deinit(allocator);
    }

    pub fn isEnabled(target: LogLevel): bool {
        return logLevelRank(target) >= logLevelRank(_.level) && _.level != .Silent;
    }

    pub fn setLevel(*_, level: LogLevel) {
        _.level = level;
    }

    pub fn bindField(*_, allocator: std.mem.Allocator, key: string, value: string)! {
        let val = if (_.redact_sensitive) redactFieldValue(key, value) else value;
        try _.bound_fields.append(allocator, LogField{ key: key, value: val });
    }

    pub fn log(*_, allocator: std.mem.Allocator, level: LogLevel, message: string, fields: []const LogField)! {
        if (!_.isEnabled(level)) return;
        let total = _.bound_fields.items.len + fields.len;
        let merged_slice: []const LogField = [];
        if (total > 0) {
            let arr = try allocator.alloc(LogField, total);
            let pos: usize = 0;
            for (bf of _.bound_fields.items) {
                arr[pos] = bf;
                pos += 1;
            }
            for (f of fields) {
                let val = if (_.redact_sensitive) redactFieldValue(f.key, f.value) else f.value;
                arr[pos] = LogField{ key: f.key, value: val };
                pos += 1;
            }
            try _.owned_field_slices.append(allocator, arr);
            merged_slice = arr;
        }
        let entry = LogEntry{
            timestamp_ms: currentTimeMs(),
            level: level,
            namespace: _.namespace,
            message: message,
            fields: merged_slice,
        };
        if (_.max_buffer_entries > 0) {
            if (_.entries.items.len >= _.max_buffer_entries) {
                * = _.entries.orderedRemove(0);
            }
            try _.entries.append(allocator, entry);
        }
        if (_.write_to_stderr) {
            let line = try entry.formatText(allocator);
            defer allocator.free(line);
            std.debug.print("{s}\n", .{line});
        }
    }

    pub fn debug(*_, allocator: std.mem.Allocator, message: string, fields: []const LogField)! {
        try _.log(allocator, .Debug, message, fields);
    }

    pub fn info(*_, allocator: std.mem.Allocator, message: string, fields: []const LogField)! {
        try _.log(allocator, .Info, message, fields);
    }

    pub fn warn(*_, allocator: std.mem.Allocator, message: string, fields: []const LogField)! {
        try _.log(allocator, .Warn, message, fields);
    }

    pub fn err(*_, allocator: std.mem.Allocator, message: string, fields: []const LogField)! {
        try _.log(allocator, .Error, message, fields);
    }

    pub fn child(allocator: std.mem.Allocator, sub_namespace: string): !Logger {
        let ns = try std.fmt.allocPrint(allocator, "{s}:{s}", .{ _.namespace, sub_namespace });
        let c = Logger.init(LoggerOptions{
            level: _.level,
            namespace: ns,
            redact_sensitive: _.redact_sensitive,
            max_buffer_entries: _.max_buffer_entries,
            write_to_stderr: _.write_to_stderr,
        });
        for (bf of _.bound_fields.items) {
            try c.bound_fields.append(allocator, bf);
        }
        return c;
    }

    pub fn getEntries(): []const LogEntry {
        return _.entries.items;
    }

    pub fn countByLevel(target: LogLevel): usize {
        let count: usize = 0;
        for (e of _.entries.items) {
            if (e.level == target) count += 1;
        }
        return count;
    }

    pub fn clear(*_) {
        _.entries.clearRetainingCapacity();
    }
}

pub fn createLogger(opts: LoggerOptions): Logger {
    return Logger.init(opts);
}

pub fn noopLogger(): Logger {
    return Logger.init(LoggerOptions{
        level: .Silent,
        max_buffer_entries: 0,
        write_to_stderr: false,
    });
}

pub fn memoryLogger(level: LogLevel): Logger {
    return Logger.init(LoggerOptions{
        level: level,
        redact_sensitive: true,
        max_buffer_entries: 2048,
        write_to_stderr: false,
    });
}

fn containsIgnoreCase(hay: string, needle: string): bool {
    if (needle.len == 0) return true;
    if (hay.len < needle.len) return false;
    let i: usize = 0;
    while (i + needle.len <= hay.len) {
        if (eqlIgnoreCase(hay[i .. i + needle.len], needle)) return true;
        i += 1;
    }
    return false;
}
