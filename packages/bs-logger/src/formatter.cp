// Log message structure and built-in/custom formatters (bs-logger@0.2.6)
const std = @import("std");
import { LogContexts, LogContext } from "./context.cp";
import { logLevelUpperFor } from "./level.cp";

pub struct LogMessage {
    context: LogContext,
    time: i64,
    sequence: u64,
    text: string,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.context.deinit(alloc);
        unsafe { alloc.free(_.text); }
    }

    pub fn clone(alloc: std.mem.Allocator): !LogMessage {
        return LogMessage {
            context: try _.context.clone(alloc),
            time: _.time,
            sequence: _.sequence,
            text: try unsafe { alloc.dupe(u8, _.text) },
        };
    }
}

pub type LogFormatterFn = *const fn (std.mem.Allocator, *const LogMessage): anyerror!string;

pub fn formatSimple(alloc: std.mem.Allocator, msg: *const LogMessage): anyerror!string {
    const pkg = msg.context.get(LogContexts.package)
        ?? msg.context.get(LogContexts.application)
        ?? "main";
    const ns = msg.context.get(LogContexts.namespace) ?? "root";
    const lvl = logLevelUpperFor(msg.context.log_level);
    return try std.fmt.allocPrint(alloc, "{s}[{s}] ({s}) {s}", .{ pkg, ns, lvl, msg.text });
}

fn appendJsonStr(out: *std.ArrayList(u8), alloc: std.mem.Allocator, s: string): !void {
    try out.append(alloc, '"');
    for (c of s) {
        switch (c) {
            '"' => try out.appendSlice(alloc, "\\\""),
            '\\' => try out.appendSlice(alloc, "\\\\"),
            '\n' => try out.appendSlice(alloc, "\\n"),
            '\r' => try out.appendSlice(alloc, "\\r"),
            '\t' => try out.appendSlice(alloc, "\\t"),
            else => try out.append(alloc, c),
        }
    }
    try out.append(alloc, '"');
}

pub fn formatJson(alloc: std.mem.Allocator, msg: *const LogMessage): anyerror!string {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);
    try out.appendSlice(alloc, "{\"context\":{");
    let first = true;
    for (e of msg.context.entries.items) {
        if (!first) try out.append(alloc, ',');
        first = false;
        try appendJsonStr(&out, alloc, e.key);
        try out.append(alloc, ':');
        try appendJsonStr(&out, alloc, e.value);
    }
    if (lv := msg.context.log_level) {
        if (!first) try out.append(alloc, ',');
        try out.appendSlice(alloc, "\"logLevel\":");
        const num = try std.fmt.allocPrint(alloc, "{d}", .{lv});
        defer { unsafe { alloc.free(num); } }
        try out.appendSlice(alloc, num);
    }
    try out.appendSlice(alloc, "},\"message\":");
    try appendJsonStr(&out, alloc, msg.text);
    const tail = try std.fmt.allocPrint(alloc, ",\"sequence\":{d},\"time\":{d}}}", .{ msg.sequence, msg.time });
    defer { unsafe { alloc.free(tail); } }
    try out.appendSlice(alloc, tail);
    return try out.toOwnedSlice(alloc);
}

pub struct NamedFormatter {
    name: string,
    formatter: LogFormatterFn,
}

pub struct FormatterRegistry {
    items: std.ArrayList(NamedFormatter),

    pub static fn init(alloc: std.mem.Allocator): !FormatterRegistry {
        let reg = FormatterRegistry { items: .empty };
        try reg.reset(alloc);
        return reg;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (it of _.items.items) unsafe { alloc.free(it.name); }
        _.items.deinit(alloc);
    }

    pub fn reset(*_, alloc: std.mem.Allocator): !void {
        for (it of _.items.items) unsafe { alloc.free(it.name); }
        _.items.clearRetainingCapacity();
        try _.register(alloc, "json", formatJson);
        try _.register(alloc, "simple", formatSimple);
    }

    pub fn register(*_, alloc: std.mem.Allocator, name: string, formatter: LogFormatterFn): !void {
        for (i of 0.._.items.items.len) {
            if (std.mem.eql(u8, _.items.items[i].name, name)) {
                _.items.items[i].formatter = formatter;
                return;
            }
        }
        try _.items.append(alloc, NamedFormatter {
            name: try unsafe { alloc.dupe(u8, name) },
            formatter: formatter,
        });
    }

    pub fn get(name: string): LogFormatterFn? {
        for (it of _.items.items) {
            if (std.mem.eql(u8, it.name, name)) return it.formatter;
        }
        return null;
    }
}
