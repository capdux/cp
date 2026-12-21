// Source: npm/extsprintf@1.4.1 (https://github.com/davepacheco/node-extsprintf, MIT) | Upstream LOC: 225 -> CP LOC: 251 (111.6%)

const std = @import("std");

import { OwnedBytes } from "cap:col";

pub const SprintfError = error { TooFewArguments, UnsupportedFlags, UnsupportedPrecision, NullOrUndefinedString, UnsupportedConversion, InvalidExceptionType, OutOfMemory };

pub struct ExceptionInfo { pub name: []const u8, pub stack: []const u8, pub cause: (*const ExceptionInfo)? = null }

pub const FormatArg = union(enum) { str: []const u8, int: i64, uint: u64, float: f64, boolean: bool, null_val: void, undefined_val: void, exception: *const ExceptionInfo, json_repr: []const u8 };

struct SpecMatch { prefix_end: usize, spec_end: usize, flags_start: usize, flags_end: usize, width: usize, has_precision: bool, conversion: u8 }

fn isFlagChar(c: u8): bool { return c == '\'' || c == '-' || c == '+' || c == ' ' || c == '#' || c == '0'; }
fn isLengthMod(c: u8): bool { return c == 'l' || c == 'h' || c == 'j' || c == 'z' || c == 't' || c == 'L'; }
fn isConversionChar(c: u8): bool {
    return std.mem.indexOfScalar(u8, "diouxXfFeEgGaAcCsSp%jr", c) != null;
}

/// Match `([^%]*)%(['-+ #0]*?)([1-9]\d*)?(\.([1-9]\d*))?[lhjztL]*?([diouxXfFeEgGaAcCsSp%jr])`.
fn matchNextSpecifier(fmt: []const u8): SpecMatch? {
    const pct_idx = std.mem.indexOfScalar(u8, fmt, '%') orelse return null;
    let i: usize = pct_idx + 1;
    const flags_start = i;
    while (i < fmt.len && isFlagChar(fmt[i])) { i += 1; }
    const flags_end = i;

    let width: usize = 0;
    if (i < fmt.len && fmt[i] >= '1' && fmt[i] <= '9') {
        while (i < fmt.len && fmt[i] >= '0' && fmt[i] <= '9') {
            width = width * 10 + @as(usize, @intCast(fmt[i] - '0'));
            i += 1;
        }
    }
    let has_precision = false;
    if (i + 1 < fmt.len && fmt[i] == '.' && fmt[i + 1] >= '1' && fmt[i + 1] <= '9') {
        has_precision = true;
        i += 1;
        while (i < fmt.len && fmt[i] >= '0' && fmt[i] <= '9') { i += 1; }
    }
    while (i < fmt.len && isLengthMod(fmt[i]) && !(fmt[i] == 'j' && (i + 1 >= fmt.len || !isConversionChar(fmt[i + 1])))) { i += 1; }
    if (i >= fmt.len || !isConversionChar(fmt[i])) { return null; }
    return SpecMatch { prefix_end: pct_idx, spec_end: i + 1, flags_start: flags_start, flags_end: flags_end, width: width, has_precision: has_precision, conversion: fmt[i] };
}

pub fn formatError(allocator: std.mem.Allocator, fmtstr: []const u8, convposn: usize, curconv: []const u8, reason: []const u8): SprintfError![]u8 {
    return try std.fmt.allocPrint(allocator, "format string \"{s}\": conversion specifier \"{s}\" at character {d} {s}", .{ fmtstr, curconv, convposn, reason });
}

/// Pad `str` with `chr` to at least `width` bytes (right-padded if `left`, else left-padded).
pub fn doPad(allocator: std.mem.Allocator, chr: u8, width: usize, left: bool, str: []const u8): SprintfError![]u8 {
    if (str.len >= width) { return try unsafe { allocator.dupe(u8, str) }; }
    const pad_len = width - str.len;
    let out = try unsafe { allocator.alloc(u8, width) };
    if (left) {
        @memcpy(out[0..str.len], str);
        @memset(out[str.len..width], chr);
    } else {
        @memset(out[0..pad_len], chr);
        @memcpy(out[pad_len..width], str);
    }
    return out;
}

/// Dump long stack traces for exceptions having a `cause` chain.
pub fn dumpException(allocator: std.mem.Allocator, ex: *const ExceptionInfo): SprintfError![]u8 {
    let out = OwnedBytes.init(allocator);
    try out.appendSlice("EXCEPTION: ");
    try out.appendSlice(ex.name);
    try out.appendSlice(": ");
    try out.appendSlice(ex.stack);
    if (cex := ex.cause) {
        const cause_str = try dumpException(allocator, cex);
        defer { unsafe { allocator.free(cause_str); } }
        try out.appendSlice("\nCaused by: ");
        try out.appendSlice(cause_str);
    }
    return try out.toOwnedSlice();
}

fn formatArg(allocator: std.mem.Allocator, arg: FormatArg, inspect: bool): SprintfError![]u8 {
    return switch (arg) {
        .str => |s| if (inspect) try std.fmt.allocPrint(allocator, "'{s}'", .{s}) else try unsafe { allocator.dupe(u8, s) },
        .int => |v| try std.fmt.allocPrint(allocator, "{d}", .{v}),
        .uint => |v| try std.fmt.allocPrint(allocator, "{d}", .{v}),
        .float => |v| try std.fmt.allocPrint(allocator, "{d}", .{v}),
        .boolean => |b| try unsafe { allocator.dupe(u8, if (b) "true" else "false") },
        .null_val => try unsafe { allocator.dupe(u8, "null") },
        .undefined_val => try unsafe { allocator.dupe(u8, "undefined") },
        .exception => |ex| if (inspect)
            try std.fmt.allocPrint(allocator, "[{s}: {s}]", .{ ex.name, ex.stack })
        else
            try std.fmt.allocPrint(allocator, "{s}: {s}", .{ ex.name, ex.stack }),
        .json_repr => |j| try unsafe { allocator.dupe(u8, j) },
    };
}

fn argToFloorInt(arg: FormatArg): i64 {
    return switch (arg) {
        .int => |v| v,
        .uint => |v| @as(i64, @intCast(v)),
        .float => |v| @as(i64, @intFromFloat(@floor(v))),
        .boolean => |b| if (b) 1 else 0,
        else => 0,
    };
}

fn argToHex(allocator: std.mem.Allocator, arg: FormatArg): SprintfError![]u8 {
    return switch (arg) {
        .int => |v| if (v < 0) try std.fmt.allocPrint(allocator, "-{x}", .{@as(u64, @intCast(-v))}) else try std.fmt.allocPrint(allocator, "{x}", .{@as(u64, @intCast(v))}),
        .uint => |v| try std.fmt.allocPrint(allocator, "{x}", .{v}),
        .float => |v| blk: {
            const iv: i64 = @intFromFloat(@trunc(v));
            break :blk if (iv < 0) try std.fmt.allocPrint(allocator, "-{x}", .{@as(u64, @intCast(-iv))}) else try std.fmt.allocPrint(allocator, "{x}", .{@as(u64, @intCast(iv))});
        },
        else => try unsafe { allocator.dupe(u8, "NaN") },
    };
}

fn setErrMsg(allocator: std.mem.Allocator, err_msg_out: (*([]u8)?)?, ofmt: []const u8, convposn: usize, curconv: []const u8, reason: []const u8) {
    if (out_ptr := err_msg_out) {
        let ptr = out_ptr;
        ptr.* = formatError(allocator, ofmt, convposn, curconv, reason) catch null;
    }
}

fn appendPadded(allocator: std.mem.Allocator, ret: *std.ArrayListUnmanaged(u8), pad: u8, width: usize, left: bool, raw: []const u8): SprintfError!void {
    const padded = try doPad(allocator, pad, width, left, raw);
    defer { unsafe { allocator.free(padded); } }
    let r = ret;
    try r.appendSlice(allocator, padded);
}

/// Extended POSIX-style `sprintf` with optional detailed error message output.
pub fn sprintfWithError(allocator: std.mem.Allocator, ofmt: []const u8, args: []const FormatArg, err_msg_out: (*([]u8)?)?): SprintfError![]u8 {
    let ret: std.ArrayListUnmanaged(u8) = .empty;
    errdefer ret.deinit(allocator);
    let fmt: []const u8 = ofmt;
    let arg_idx: usize = 0;
    let argn: usize = 1;
    let posn: usize = 0;

    while (m := matchNextSpecifier(fmt)) {
        try ret.appendSlice(allocator, fmt[0..m.prefix_end]);
        const curconv = fmt[m.prefix_end..m.spec_end];
        const flags = fmt[m.flags_start..m.flags_end];
        const convposn = posn + m.prefix_end + 1;
        posn += m.spec_end;
        fmt = fmt[m.spec_end..];

        if (m.conversion == '%') { try ret.append(allocator, '%'); continue; }
        if (arg_idx >= args.len) {
            setErrMsg(allocator, err_msg_out, ofmt, convposn, curconv, "has no matching argument (too few arguments passed)");
            return error.TooFewArguments;
        }
        const arg = args[arg_idx];
        arg_idx += 1;
        argn += 1;

        let left = false;
        let pad: u8 = ' ';
        let show_sign = false;
        for (fc of flags) {
            if (fc == '\'' || fc == ' ' || fc == '#') {
                setErrMsg(allocator, err_msg_out, ofmt, convposn, curconv, "uses unsupported flags");
                return error.UnsupportedFlags;
            }
            if (fc == '-') left = true;
            if (fc == '0') pad = '0';
            if (fc == '+') show_sign = true;
        }
        if (m.has_precision) {
            setErrMsg(allocator, err_msg_out, ofmt, convposn, curconv, "uses non-zero precision (not supported)");
            return error.UnsupportedPrecision;
        }

        switch (m.conversion) {
            's' => {
                if (arg == .null_val || arg == .undefined_val) {
                    const reason = std.fmt.allocPrint(allocator, "attempted to print undefined or null as a string (argument {d} to sprintf)", .{argn}) catch "attempted to print undefined or null as a string";
                    defer if (err_msg_out != null) unsafe { allocator.free(reason); }
                    setErrMsg(allocator, err_msg_out, ofmt, convposn, curconv, reason);
                    return error.NullOrUndefinedString;
                }
                const raw = try formatArg(allocator, arg, false);
                defer { unsafe { allocator.free(raw); } }
                try appendPadded(allocator, &ret, pad, m.width, left, raw);
            },
            'd' => {
                const iv = argToFloorInt(arg);
                if (show_sign && iv > 0) { try ret.append(allocator, '+'); }
                const raw = try std.fmt.allocPrint(allocator, "{d}", .{iv});
                defer { unsafe { allocator.free(raw); } }
                try appendPadded(allocator, &ret, pad, m.width, left, raw);
            },
            'f' => {
                const is_pos = switch (arg) { .int => |v| v > 0, .uint => |v| v > 0, .float => |v| v > 0.0, else => false };
                if (show_sign && is_pos) { try ret.append(allocator, '+'); }
                const raw = try formatArg(allocator, arg, false);
                defer { unsafe { allocator.free(raw); } }
                try appendPadded(allocator, &ret, pad, m.width, left, raw);
            },
            'x' => {
                const raw = try argToHex(allocator, arg);
                defer { unsafe { allocator.free(raw); } }
                try appendPadded(allocator, &ret, pad, m.width, left, raw);
            },
            'j' => {
                const raw = try formatArg(allocator, arg, true);
                defer { unsafe { allocator.free(raw); } }
                try ret.appendSlice(allocator, raw);
            },
            'r' => {
                switch (arg) {
                    .exception => |ex| {
                        const dumped = try dumpException(allocator, ex);
                        defer { unsafe { allocator.free(dumped); } }
                        try ret.appendSlice(allocator, dumped);
                    },
                    else => {
                        setErrMsg(allocator, err_msg_out, ofmt, convposn, curconv, "invalid type for %r");
                        return error.InvalidExceptionType;
                    },
                }
            },
            else => {
                setErrMsg(allocator, err_msg_out, ofmt, convposn, curconv, "is not supported");
                return error.UnsupportedConversion;
            },
        }
    }
    try ret.appendSlice(allocator, fmt);
    return try ret.toOwnedSlice(allocator);
}

pub fn sprintf(allocator: std.mem.Allocator, ofmt: []const u8, args: []const FormatArg): SprintfError![]u8 {
    return try sprintfWithError(allocator, ofmt, args, null);
}

pub fn fprintf(allocator: std.mem.Allocator, out_buf: *std.ArrayListUnmanaged(u8), ofmt: []const u8, args: []const FormatArg): SprintfError!void {
    const rendered = try sprintf(allocator, ofmt, args);
    defer { unsafe { allocator.free(rendered); } }
    let buf = out_buf;
    try buf.appendSlice(allocator, rendered);
}

pub fn printf(allocator: std.mem.Allocator, ofmt: []const u8, args: []const FormatArg): SprintfError!void {
    const rendered = try sprintf(allocator, ofmt, args);
    defer { unsafe { allocator.free(rendered); } }
    if (rendered.len > 0) { * = std.c.write(1, rendered.ptr, rendered.len); }
}
