// packages/metro/src/lib/reporters.cp — Reporting, JsonReporter, TerminalReporter, logToConsole, RamBundleParser
// Ports:
//   - src/lib/reporting.js
//   - src/lib/JsonReporter.js
//   - src/lib/TerminalReporter.js
//   - src/lib/logToConsole.js
//   - src/lib/RamBundleParser.js
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { strEq } from "cap:ascii";
import { appendJsonString } from "../../../metro-source-map/src/index.cp";
import {
    MetroError,
    ReportEventType,
    ReportableEvent,
    reportEventTypeToString,
} from "../types.cp";
import { computeBundleProgressRatio } from "./utils.cp";

// ---------------------------------------------------------------------------
// reporting.js — Structured terminal warning/error/info logging
// ---------------------------------------------------------------------------

pub struct TerminalBuffer {
    pub lines: std.ArrayListUnmanaged([]u8) = std.ArrayListUnmanaged([]u8).empty,
    pub status_line: []u8 = &.{},

    pub static fn init(): TerminalBuffer {
        return TerminalBuffer{
            lines: std.ArrayListUnmanaged([]u8).empty,
            status_line: &.{},
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (line of _.lines.items) {
            unsafe { allocator.free(line); }
        }
        _.lines.deinit(allocator);
        if (_.status_line.len > 0) {
            unsafe { allocator.free(_.status_line); }
            _.status_line = &.{};
        }
    }

    pub fn log(*_, allocator: std.mem.Allocator, msg: []const u8): !void {
        try _.lines.append(allocator, try unsafe { allocator.dupe(u8, msg) });
    }

    pub fn status(*_, allocator: std.mem.Allocator, msg: []const u8): !void {
        if (_.status_line.len > 0) {
            unsafe { allocator.free(_.status_line); }
        }
        _.status_line = try unsafe { allocator.dupe(u8, msg) };
    }

    pub fn persistStatus(*_, allocator: std.mem.Allocator): !void {
        if (_.status_line.len > 0) {
            try _.lines.append(allocator, _.status_line);
            _.status_line = &.{};
        }
    }
}

pub fn logWarning(
    allocator: std.mem.Allocator,
    terminal: *TerminalBuffer,
    format_msg: []const u8,
): !void {
    const line = try std.fmt.allocPrint(allocator, "WARN  {s}", .{format_msg});
    defer { unsafe { allocator.free(line); } }
    try terminal.log(allocator, line);
}

pub fn logError(
    allocator: std.mem.Allocator,
    terminal: *TerminalBuffer,
    format_msg: []const u8,
): !void {
    const line = try std.fmt.allocPrint(allocator, "ERROR  {s}", .{format_msg});
    defer { unsafe { allocator.free(line); } }
    try terminal.log(allocator, line);
}

pub fn logInfo(
    allocator: std.mem.Allocator,
    terminal: *TerminalBuffer,
    format_msg: []const u8,
): !void {
    const line = try std.fmt.allocPrint(allocator, "INFO  {s}", .{format_msg});
    defer { unsafe { allocator.free(line); } }
    try terminal.log(allocator, line);
}

// ---------------------------------------------------------------------------
// logToConsole.js — Formats client_log messages from React Native clients
// ---------------------------------------------------------------------------

pub fn formatClientConsoleLog(
    allocator: std.mem.Allocator,
    level: []const u8,
    args: []const []const u8,
): ![]u8 {
    let out = OwnedBytes.init(allocator);

    const tag: []const u8 = if (strEq(level, "error"))
        "ERROR"
    else if (strEq(level, "warn"))
        "WARN"
    else if (strEq(level, "info"))
        "INFO"
    else if (strEq(level, "debug"))
        "DEBUG"
    else
        "LOG";

    try out.appendSlice(" ");
    try out.appendSlice(tag);
    try out.appendSlice("  ");
    let i: usize = 0;
    for (arg of args) {
        if (i > 0) { try out.appendByte(' '); }
        try out.appendSlice(arg);
        i += 1;
    }
    return try out.toOwnedSlice();
}

// ---------------------------------------------------------------------------
// JsonReporter.js — Serializes every ReportableEvent as newline-delimited JSON
// ---------------------------------------------------------------------------

pub struct JsonReporter {
    pub records: std.ArrayListUnmanaged([]u8) = std.ArrayListUnmanaged([]u8).empty,

    pub static fn init(): JsonReporter {
        return JsonReporter{
            records: std.ArrayListUnmanaged([]u8).empty,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (rec of _.records.items) {
            unsafe { allocator.free(rec); }
        }
        _.records.deinit(allocator);
    }

    pub fn update(*_, allocator: std.mem.Allocator, event: ReportableEvent): !void {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(allocator);

        try out.appendSlice(allocator, "{\"type\":");
        try appendJsonString(allocator, &out, reportEventTypeToString(event.event_type));

        if (event.build_id.len > 0) {
            try out.appendSlice(allocator, ",\"buildID\":");
            try appendJsonString(allocator, &out, event.build_id);
        }
        if (event.bundle_entry_file.len > 0) {
            try out.appendSlice(allocator, ",\"bundleDetails\":{\"entryFile\":");
            try appendJsonString(allocator, &out, event.bundle_entry_file);
            try out.appendSlice(allocator, ",\"dev\":");
            try out.appendSlice(allocator, if (event.bundle_dev) "true" else "false");
            if (plat := event.bundle_platform) {
                try out.appendSlice(allocator, ",\"platform\":");
                try appendJsonString(allocator, &out, plat);
            }
            try out.append(allocator, '}');
        }
        if (event.total_file_count > 0 || event.transformed_file_count > 0) {
            const s = try std.fmt.allocPrint(
                allocator,
                ",\"transformedFileCount\":{d},\"totalFileCount\":{d}",
                .{ event.transformed_file_count, event.total_file_count },
            );
            defer { unsafe { allocator.free(s); } }
            try out.appendSlice(allocator, s);
        }
        if (event.event_type == ReportEventType.InitializeStarted ||
            event.event_type == ReportEventType.InitializeDone ||
            event.event_type == ReportEventType.ServerListening)
        {
            const s = try std.fmt.allocPrint(allocator, ",\"port\":{d}", .{event.port});
            defer { unsafe { allocator.free(s); } }
            try out.appendSlice(allocator, s);
        }
        if (event.message.len > 0) {
            try out.appendSlice(allocator, ",\"message\":");
            try appendJsonString(allocator, &out, event.message);
        }
        if (err_msg := event.error_message) {
            try out.appendSlice(allocator, ",\"error\":{\"message\":");
            try appendJsonString(allocator, &out, err_msg);
            try out.append(allocator, '}');
        }
        try out.appendSlice(allocator, "}\n");

        try _.records.append(allocator, try out.toOwnedSlice(allocator));
    }

    pub fn count(): usize {
        return _.records.items.len;
    }
}

// ---------------------------------------------------------------------------
// TerminalReporter.js — Tracks active builds, progress bars, and terminal output
// ---------------------------------------------------------------------------

pub struct ActiveBuildProgress {
    pub build_id: []const u8 = "",
    pub entry_file: []const u8 = "",
    pub platform: ([]const u8)? = null,
    pub transformed_count: usize = 0,
    pub total_count: usize = 0,
    pub ratio: f64 = 0.0,
}

pub struct TerminalReporter {
    pub terminal: TerminalBuffer = TerminalBuffer.init(),
    pub active_builds: std.StringHashMapUnmanaged(ActiveBuildProgress) = std.StringHashMapUnmanaged(ActiveBuildProgress).empty,
    pub dep_graph_loaded: bool = false,
    pub server_port: u16 = 8081,
    pub error_count: usize = 0,
    pub completed_builds: usize = 0,

    pub static fn init(): TerminalReporter {
        return TerminalReporter{
            terminal: TerminalBuffer.init(),
            active_builds: std.StringHashMapUnmanaged(ActiveBuildProgress).empty,
            dep_graph_loaded: false,
            server_port: 8081,
            error_count: 0,
            completed_builds: 0,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.terminal.deinit(allocator);
        _.active_builds.deinit(allocator);
    }

    pub fn renderProgressBar(allocator: std.mem.Allocator, ratio: f64, width: usize): ![]u8 {
        const clamped = @max(0.0, @min(1.0, ratio));
        const filled: usize = @intFromFloat(@round(clamped * @as(f64, @floatFromInt(width))));
        let out = OwnedBytes.init(allocator);
        try out.appendByte('[');
        let i: usize = 0;
        while (i < width) : (i += 1) {
            try out.appendByte(if (i < filled) '#' else ' ');
        }
        try out.appendByte(']');
        return try out.toOwnedSlice();
    }

    pub fn update(*_, allocator: std.mem.Allocator, event: ReportableEvent): !void {
        switch (event.event_type) {
            ReportEventType.InitializeStarted => {
                _.server_port = event.port;
                const msg = try std.fmt.allocPrint(allocator, "Starting Metro Bundler on port {d}", .{event.port});
                defer { unsafe { allocator.free(msg); } }
                try _.terminal.log(allocator, msg);
            },
            ReportEventType.InitializeDone => {
                _.server_port = event.port;
                try _.terminal.log(allocator, "Metro Bundler ready.");
            },
            ReportEventType.InitializeFailed => {
                _.error_count += 1;
                try logError(allocator, &_.terminal, event.error_message ?? "Metro initialization failed");
            },
            ReportEventType.DepGraphLoading => {
                try _.terminal.status(allocator, "Loading dependency graph...");
            },
            ReportEventType.DepGraphLoaded => {
                _.dep_graph_loaded = true;
                try _.terminal.log(allocator, "Loading dependency graph, done.");
            },
            ReportEventType.BundleBuildStarted => {
                try _.active_builds.put(allocator, event.build_id, ActiveBuildProgress{
                    build_id: event.build_id,
                    entry_file: event.bundle_entry_file,
                    platform: event.bundle_platform,
                    transformed_count: 0,
                    total_count: 0,
                    ratio: 0.0,
                });
                const status_msg = try std.fmt.allocPrint(
                    allocator,
                    "BUNDLE  {s} [0.0%]",
                    .{event.bundle_entry_file},
                );
                defer { unsafe { allocator.free(status_msg); } }
                try _.terminal.status(allocator, status_msg);
            },
            ReportEventType.BundleTransformProgressed => {
                const ratio = computeBundleProgressRatio(event.transformed_file_count, event.total_file_count);
                if (prog := _.active_builds.getPtr(event.build_id)) {
                    prog.transformed_count = event.transformed_file_count;
                    prog.total_count = event.total_file_count;
                    prog.ratio = ratio;
                }
                const bar = try _.renderProgressBar(allocator, ratio, 16);
                defer { unsafe { allocator.free(bar); } }
                const status_msg = try std.fmt.allocPrint(
                    allocator,
                    "BUNDLE  {s} {d:.1}% ({d}/{d})",
                    .{ bar, ratio * 100.0, event.transformed_file_count, event.total_file_count },
                );
                defer { unsafe { allocator.free(status_msg); } }
                try _.terminal.status(allocator, status_msg);
            },
            ReportEventType.BundleBuildDone => {
                let entry: []const u8 = event.bundle_entry_file;
                if (prog := _.active_builds.get(event.build_id)) {
                    if (entry.len == 0) { entry = prog.entry_file; }
                }
                * = _.active_builds.remove(event.build_id);
                _.completed_builds += 1;
                const done_msg = try std.fmt.allocPrint(allocator, "BUNDLE  {s} (done)", .{entry});
                defer { unsafe { allocator.free(done_msg); } }
                try _.terminal.log(allocator, done_msg);
            },
            ReportEventType.BundleBuildFailed => {
                * = _.active_builds.remove(event.build_id);
                _.error_count += 1;
                try logError(allocator, &_.terminal, event.error_message ?? "Bundle build failed");
            },
            ReportEventType.BundlingError => {
                _.error_count += 1;
                try logError(allocator, &_.terminal, event.error_message ?? "Bundling error");
            },
            ReportEventType.TransformCacheReset => {
                try logWarning(allocator, &_.terminal, "the transform cache was reset.");
            },
            ReportEventType.GlobalCacheError => {
                try logWarning(allocator, &_.terminal, event.error_message ?? "Global cache error");
            },
            ReportEventType.GlobalCacheDisabled => {
                const msg = try std.fmt.allocPrint(allocator, "Global cache disabled: {s}", .{event.reason});
                defer { unsafe { allocator.free(msg); } }
                try logWarning(allocator, &_.terminal, msg);
            },
            ReportEventType.ClientLog => {
                const args: [1][]const u8 = .{event.message};
                const formatted = try formatClientConsoleLog(allocator, event.level, &args);
                defer { unsafe { allocator.free(formatted); } }
                try _.terminal.log(allocator, formatted);
            },
            else => {
                if (event.message.len > 0) {
                    try _.terminal.log(allocator, event.message);
                }
            },
        }
    }
}

// ---------------------------------------------------------------------------
// RamBundleParser.js — Binary Indexed RAM Bundle Parser
// Binary format:
//   [0..4]   magic number 0xFB00BD1E (u32 LE)
//   [4..8]   entry_count (u32 LE)
//   [8..12]  startup_code_size (u32 LE, includes NUL terminator)
//   [12 .. 12 + entry_count*8]  TOC entries: (offset: u32 LE, length: u32 LE)
//   [header_end .. header_end + startup_code_size]  startup code (NUL terminated)
//   [header_end + entry.offset .. + entry.length]   module code (NUL terminated)
// ---------------------------------------------------------------------------

pub const RAM_BUNDLE_MAGIC_NUMBER: u32 = 0xFB00BD1E;
pub const RAM_SIZEOF_UINT32: usize = 4;
pub const RAM_HEADER_SIZE: usize = 3; // 3 * u32 = 12 bytes

fn readU32LE(buf: []const u8, off: usize): u32 {
    return @as(u32, buf[off]) |
        (@as(u32, buf[off + 1]) << 8) |
        (@as(u32, buf[off + 2]) << 16) |
        (@as(u32, buf[off + 3]) << 24);
}

pub struct RamBundleParser {
    pub buffer: []const u8,
    pub num_modules: u32,
    pub startup_code_size: u32,
    pub start_offset: usize,

    pub static fn init(buffer: []const u8): !RamBundleParser {
        if (buffer.len < RAM_HEADER_SIZE * RAM_SIZEOF_UINT32) {
            return MetroError.InvalidRamBundle;
        }
        const magic = readU32LE(buffer, 0);
        if (magic != RAM_BUNDLE_MAGIC_NUMBER) {
            return MetroError.InvalidRamBundle;
        }
        const num_modules = readU32LE(buffer, 4);
        const startup_code_size = readU32LE(buffer, 8);
        const start_offset = (RAM_HEADER_SIZE + @as(usize, num_modules) * 2) * RAM_SIZEOF_UINT32;
        if (start_offset + @as(usize, startup_code_size) > buffer.len) {
            return MetroError.InvalidRamBundle;
        }
        return RamBundleParser{
            buffer: buffer,
            num_modules: num_modules,
            startup_code_size: startup_code_size,
            start_offset: start_offset,
        };
    }

    pub fn getStartupCode(): []const u8 {
        if (_.startup_code_size == 0) {
            return "";
        }
        const raw = _.buffer[_.start_offset .. _.start_offset + @as(usize, _.startup_code_size)];
        if (raw.len > 0 && raw[raw.len - 1] == 0) {
            return raw[0 .. raw.len - 1];
        }
        return raw;
    }

    pub fn getModule(id: u32): ([]const u8)? {
        if (id >= _.num_modules) {
            return null;
        }
        const toc_off = (RAM_HEADER_SIZE + @as(usize, id) * 2) * RAM_SIZEOF_UINT32;
        const mod_offset = readU32LE(_.buffer, toc_off);
        const mod_length = readU32LE(_.buffer, toc_off + 4);
        if (mod_length == 0) {
            return null;
        }
        const start = _.start_offset + @as(usize, mod_offset);
        const end = start + @as(usize, mod_length);
        if (end > _.buffer.len) {
            return null;
        }
        const raw = _.buffer[start..end];
        if (raw.len > 0 && raw[raw.len - 1] == 0) {
            return raw[0 .. raw.len - 1];
        }
        return raw;
    }
}
