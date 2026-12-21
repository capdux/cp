// Source: npm/outvariant@1.4.3 (https://github.com/open-draft/outvariant, MIT) | Upstream LOC: 91 -> CP LOC: 109 (119.8%)
const std = @import("std");

import { OwnedBytes } from "cap:col";

pub const STACK_FRAMES_TO_IGNORE: usize = 2;
pub const INVARIANT_ERROR_NAME: []const u8 = "Invariant Violation";
pub const OutvariantError = error{ InvariantViolation, CustomError, OutOfMemory };
pub const Positional = std.json.Value;

pub fn serializePositional(alloc: std.mem.Allocator, p: Positional, flag: u8): ![]u8 {
    return switch (flag) {
        'd', 'i' => switch (p) {
            .integer => |n| std.fmt.allocPrint(alloc, "{d}", .{n}),
            .float => |f| if (std.math.isNan(f)) unsafe { alloc.dupe(u8, "NaN") } else std.fmt.allocPrint(alloc, "{d}", .{f}),
            .bool => |b| unsafe { alloc.dupe(u8, if (b) "1" else "0") },
            .null => unsafe { alloc.dupe(u8, "0") },
            .string => |s| {
                let t = std.mem.trim(u8, s, " \t\r\n");
                if (t.len == 0) return unsafe { alloc.dupe(u8, "0") };
                if (v := (std.fmt.parseInt(i64, t, 10) catch null)) return std.fmt.allocPrint(alloc, "{d}", .{v});
                if (v := (std.fmt.parseFloat(f64, t) catch null)) return if (std.math.isNan(v)) unsafe { alloc.dupe(u8, "NaN") } else std.fmt.allocPrint(alloc, "{d}", .{v});
                return unsafe { alloc.dupe(u8, "NaN") };
            },
            else => unsafe { alloc.dupe(u8, "NaN") },
        },
        'j' => std.json.Stringify.valueAlloc(alloc, p, .{}),
        'o' => switch (p) {
            .string => |s| unsafe { alloc.dupe(u8, s) },
            else => {
                let j = try std.json.Stringify.valueAlloc(alloc, p, .{});
                if (std.mem.eql(u8, j, "{}") || std.mem.eql(u8, j, "[]")) { unsafe { alloc.free(j); } return serializePositional(alloc, p, 's'); }
                return j;
            },
        },
        else => switch (p) {
            .string => |s| unsafe { alloc.dupe(u8, s) },
            .integer => |n| std.fmt.allocPrint(alloc, "{d}", .{n}),
            .float => |f| if (std.math.isNan(f)) unsafe { alloc.dupe(u8, "NaN") } else std.fmt.allocPrint(alloc, "{d}", .{f}),
            .bool => |b| unsafe { alloc.dupe(u8, if (b) "true" else "false") },
            .null => unsafe { alloc.dupe(u8, "null") },
            else => std.json.Stringify.valueAlloc(alloc, p, .{}),
        },
    };
}

pub fn format(alloc: std.mem.Allocator, message: []const u8, positionals: []const Positional): ![]u8 {
    if (positionals.len == 0) return unsafe { alloc.dupe(u8, message) };
    let out = OwnedBytes.init(alloc);
    let p_idx: usize = 0;
    let i: usize = 0;
    while (i < message.len) {
        if (message[i] == '%' && i + 1 < message.len) {
            let next = message[i + 1];
            if (next == '%') { try out.appendByte('%'); i += 2; continue; }
            if (next == 's' || next == 'd' || next == 'i' || next == 'j' || next == 'o') {
                let s = try serializePositional(alloc, if (p_idx < positionals.len) positionals[p_idx] else Positional.null, next);
                defer { unsafe { alloc.free(s); } }
                try out.appendSlice(s);
                p_idx += 1; i += 2; continue;
            }
        }
        try out.appendByte(message[i]); i += 1;
    }
    while (p_idx < positionals.len) {
        try out.appendByte(' ');
        let s = try serializePositional(alloc, positionals[p_idx], 's');
        defer { unsafe { alloc.free(s); } }
        try out.appendSlice(s); p_idx += 1;
    }
    return out.toOwnedSlice();
}

pub fn cleanErrorStack(alloc: std.mem.Allocator, stack: []const u8): ![]u8 {
    let out = OwnedBytes.init(alloc);
    let iter = std.mem.splitScalar(u8, stack, '\n');
    let idx: usize = 0;
    while (line := iter.next()) {
        defer idx += 1;
        if (idx >= 1 && idx < 1 + STACK_FRAMES_TO_IGNORE) continue;
        if (out.items.len > 0) try out.appendByte('\n');
        try out.appendSlice(line);
    }
    return out.toOwnedSlice();
}

pub struct InvariantError {
    pub allocator: std.mem.Allocator,
    pub name: []const u8 = INVARIANT_ERROR_NAME,
    pub message: []u8,
    pub stack: ([]u8)? = null,
    pub static fn init(alloc: std.mem.Allocator, msg: []const u8, pos: []const Positional): !InvariantError { return InvariantError{ .allocator = alloc, .message = try format(alloc, msg, pos) }; }
    pub fn deinit(*_) { unsafe { _.allocator.free(_.message); } if (s := _.stack) { unsafe { _.allocator.free(s); } _.stack = null; } }
}

pub type CustomErrorFactory = *const fn (std.mem.Allocator, []const u8) anyerror!InvariantError;

pub fn invariant(alloc: std.mem.Allocator, pred: bool, msg: []const u8, pos: []const Positional, out_err: (*(InvariantError?))?): OutvariantError!void {
    if (!pred) { if (slot := out_err) slot.* = InvariantError.init(alloc, msg, pos) catch return OutvariantError.OutOfMemory; return OutvariantError.InvariantViolation; }
}

pub fn invariantAs(alloc: std.mem.Allocator, factory: CustomErrorFactory, pred: bool, msg: []const u8, pos: []const Positional, out_err: (*(InvariantError?))?): anyerror!void {
    if (!pred) {
        let formatted = try format(alloc, msg, pos); defer unsafe { alloc.free(formatted); }
        let err_val = try factory(alloc, formatted);
        if (slot := out_err) slot.* = err_val else { let m = err_val; m.deinit(); }
        return OutvariantError.CustomError;
    }
}
