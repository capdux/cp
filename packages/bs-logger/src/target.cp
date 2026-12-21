// Log target parsing and LogTargetMock for testing (bs-logger@0.2.6)
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { LEVEL_MIN, parseLogLevel } from "./level.cp";
import { LogMessage, LogFormatterFn, FormatterRegistry, formatSimple, formatJson } from "./formatter.cp";

pub const DEFAULT_LOG_TARGET: string = "stderr:40";

pub enum TargetKind {
    Stdout,
    Stderr,
    File,
    Mock,
}

pub struct LogTargetMock {
    min_level: i32,
    messages: std.ArrayList(LogMessage),
    lines: std.ArrayList(string),

    pub static fn init(min_level: i32): LogTargetMock {
        return LogTargetMock { min_level: min_level, messages: .empty, lines: .empty };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.clear(alloc);
        _.messages.deinit(alloc);
        _.lines.deinit(alloc);
    }

    pub fn clear(*_, alloc: std.mem.Allocator) {
        for (i of 0.._.messages.items.len) _.messages.items[i].deinit(alloc);
        _.messages.clearRetainingCapacity();
        for (l of _.lines.items) unsafe { alloc.free(l); }
        _.lines.clearRetainingCapacity();
    }

    pub fn record(*_, alloc: std.mem.Allocator, msg: *const LogMessage): !void {
        try _.messages.append(alloc, try msg.clone(alloc));
        const line = if (lv := msg.context.log_level)
            try std.fmt.allocPrint(alloc, "[level:{d}] {s}\n", .{ lv, msg.text })
        else
            try std.fmt.allocPrint(alloc, "{s}\n", .{msg.text});
        try _.lines.append(alloc, line);
    }

    pub fn lastLine(): string? {
        if (_.lines.items.len == 0) return null;
        return _.lines.items[_.lines.items.len - 1];
    }

    pub fn countLevel(level: i32?, until_level: i32?): usize {
        let count: usize = 0;
        for (m of _.messages.items) {
            if (level == null) {
                if (m.context.log_level == null) count += 1;
            } else if (until_level != null) {
                if (lv := m.context.log_level) {
                    if (lv >= level.? && lv <= until_level.?) count += 1;
                }
            } else {
                if (lv := m.context.log_level) {
                    if (lv == level.?) count += 1;
                }
            }
        }
        return count;
    }
}

pub struct LogTarget {
    path: string,
    kind: TargetKind,
    append: bool,
    min_level: i32,
    format_name: string,
    formatter: LogFormatterFn,
    mock: (*LogTargetMock)?,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.path); }
        unsafe { alloc.free(_.format_name); }
    }
}

fn isStdFd(s: string): TargetKind? {
    if (s.len == 6) {
        if (std.ascii.eqlIgnoreCase(s, "stdout")) return .Stdout;
        if (std.ascii.eqlIgnoreCase(s, "stderr")) return .Stderr;
    }
    return null;
}

fn unescapeCommas(alloc: std.mem.Allocator, s: string): !string {
    let out = OwnedBytes.init(alloc);
    let i: usize = 0;
    while (i < s.len) {
        if (s[i] == '\\' && i + 1 < s.len && s[i + 1] == ',') {
            try out.appendByte(',');
            i += 2;
        } else {
            try out.appendByte(s[i]);
            i += 1;
        }
    }
    return try out.toOwnedSlice();
}

pub fn parseLogTargets(alloc: std.mem.Allocator, target_str: string, reg: *const FormatterRegistry): !std.ArrayList(LogTarget) {
    let targets: std.ArrayList(LogTarget) = .empty;
    errdefer {
        for (i of 0..targets.items.len) targets.items[i].deinit(alloc);
        targets.deinit(alloc);
    }

    let start: usize = 0;
    let i: usize = 0;
    while (i <= target_str.len) : (i += 1) {
        const at_end = i == target_str.len;
        const is_sep = !at_end && target_str[i] == ',' && (i == 0 || target_str[i - 1] != '\\');
        if (!at_end && !is_sep) continue;
        let seg = std.mem.trim(u8, target_str[start..i], " \t\r\n");
        start = i + 1;
        if (seg.len == 0) continue;

        let fmt_name: string = "";
        let custom_fmt: LogFormatterFn? = null;
        if (pct := std.mem.lastIndexOfScalar(u8, seg, '%')) {
            const candidate = seg[(pct + 1)..];
            if (candidate.len > 0) {
                if (f := reg.get(candidate)) {
                    fmt_name = candidate;
                    custom_fmt = f;
                    seg = std.mem.trim(u8, seg[0..pct], " \t\r\n");
                }
            }
        }

        let min_level: i32 = LEVEL_MIN;
        if (colon := std.mem.lastIndexOfScalar(u8, seg, ':')) {
            const lvl_part = std.mem.trim(u8, seg[(colon + 1)..], " \t\r\n");
            if (parsed := parseLogLevel(lvl_part)) {
                min_level = parsed;
                seg = std.mem.trim(u8, seg[0..colon], " \t\r\n");
            }
        }

        let append = false;
        if (seg.len > 0 && seg[seg.len - 1] == '+') {
            append = true;
            seg = std.mem.trim(u8, seg[0..(seg.len - 1)], " \t\r\n");
        }
        const path = try unescapeCommas(alloc, seg);
        if (path.len == 0) { unsafe { alloc.free(path); } continue; }

        const std_fd = isStdFd(path);
        const kind: TargetKind = std_fd ?? .File;
        const formatter = custom_fmt ?? (if (std_fd != null) &formatSimple else &formatJson);
        const final_fmt = if (fmt_name.len > 0) fmt_name else (if (std_fd != null) "simple" else "json");

        try targets.append(alloc, LogTarget {
            path: path,
            kind: kind,
            append: append,
            min_level: min_level,
            format_name: try unsafe { alloc.dupe(u8, final_fmt) },
            formatter: formatter,
            mock: null,
        });
    }
    return targets;
}
