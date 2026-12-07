// Source: npm/format@1.0.1 (https://github.com/samsonjs/format, MIT) | Upstream LOC: 110 -> CP LOC: 127 (115.5%)
const std = @import("std");

pub const FormatArg = union(enum) {
    str: []const u8, int: i64, float: f64, boolean: bool, json: []const u8, null_val: void,
};

fn argAsInt(arg: FormatArg): i64 {
    return switch (arg) {
        .int => |v| v, .float => |v| @intFromFloat(v),
        .boolean => |v| if (v) 1 else 0,
        .str => |s| std.fmt.parseInt(i64, s, 10) catch 0,
        .json => |s| std.fmt.parseInt(i64, s, 10) catch 0,
        .null_val => 0,
    };
}

fn argAsFloat(arg: FormatArg): f64 {
    return switch (arg) {
        .float => |v| v, .int => |v| @floatFromInt(v),
        .boolean => |v| if (v) 1.0 else 0.0,
        .str => |s| std.fmt.parseFloat(f64, s) catch 0.0,
        .json => |s| std.fmt.parseFloat(f64, s) catch 0.0,
        .null_val => 0.0,
    };
}

fn appendArgStr(alloc: std.mem.Allocator, out: *std.ArrayList(u8), arg: FormatArg): !void {
    let buf: [64]u8 = undefined;
    switch (arg) {
        .str => |s| try out.appendSlice(alloc, s),
        .int => |v| try out.appendSlice(alloc, try std.fmt.bufPrint(&buf, "{d}", .{v})),
        .float => |v| try out.appendSlice(alloc, try std.fmt.bufPrint(&buf, "{d}", .{v})),
        .boolean => |v| try out.appendSlice(alloc, if (v) "true" else "false"),
        .json => |s| try out.appendSlice(alloc, s),
        .null_val => try out.appendSlice(alloc, "null"),
    }
}

fn appendArgJson(alloc: std.mem.Allocator, out: *std.ArrayList(u8), arg: FormatArg): !void {
    switch (arg) {
        .str => |s| {
            try out.append(alloc, '"');
            for (ch of s) {
                if (ch == '"' || ch == '\\') try out.append(alloc, '\\');
                try out.append(alloc, ch);
            }
            try out.append(alloc, '"');
        },
        .json => |s| try out.appendSlice(alloc, s),
        else => try appendArgStr(alloc, out, arg),
    }
}

fn appendFixedFloat(alloc: std.mem.Allocator, out: *std.ArrayList(u8), raw: f64, prec: usize, leading_zero: bool): !void {
    if (std.math.isNan(raw)) { try out.appendSlice(alloc, "NaN"); return; }
    if (std.math.isInf(raw)) {
        if (raw < 0) try out.append(alloc, '-');
        try out.appendSlice(alloc, "Infinity");
        return;
    }
    let val = raw;
    if (val < 0) { try out.append(alloc, '-'); val = -val; }
    const p: usize = @min(prec, 15);
    const scale = std.math.pow(f64, 10.0, @as(f64, @floatFromInt(p)));
    const scaled: u64 = @intFromFloat(@round(val * scale));
    const scale_u: u64 = @intFromFloat(scale);
    const int_part = scaled / scale_u;
    let rem = scaled % scale_u;
    let buf: [64]u8 = undefined;
    if (leading_zero || int_part != 0 || p == 0) {
        try out.appendSlice(alloc, try std.fmt.bufPrint(&buf, "{d}", .{int_part}));
    }
    if (p > 0) {
        try out.append(alloc, '.');
        let fbuf: [32]u8 = undefined;
        let idx = p;
        while (idx > 0) { idx -= 1; fbuf[idx] = @as(u8, @intCast(rem % 10)) + '0'; rem /= 10; }
        try out.appendSlice(alloc, fbuf[0..p]);
    }
}

pub fn format(alloc: std.mem.Allocator, fmt: []const u8, args: []const FormatArg): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);
    let arg_idx: usize = 0;
    let i: usize = 0;
    let buf: [64]u8 = undefined;
    while (i < fmt.len) {
        if (fmt[i] != '%' || i + 1 >= fmt.len) { try out.append(alloc, fmt[i]); i += 1; continue; }
        i += 1;
        let leading_zero = true;
        let has_dot = false;
        if (fmt[i] == '.') { leading_zero = false; has_dot = true; i += 1; }
        else if (fmt[i] == '0' && i + 1 < fmt.len && fmt[i + 1] == '.') { has_dot = true; i += 2; }
        let prec: usize? = null;
        let parsed: usize = 0;
        let had_digits = false;
        while (i < fmt.len && fmt[i] >= '0' && fmt[i] <= '9') { parsed = parsed * 10 + (fmt[i] - '0'); had_digits = true; i += 1; }
        if (had_digits && (has_dot || parsed != 0)) prec = parsed;
        if (i >= fmt.len) break;
        const spec = fmt[i];
        i += 1;
        if (spec == '%') { try out.append(alloc, '%'); continue; }
        const arg: FormatArg = if (arg_idx < args.len) args[arg_idx] else .null_val;
        if (spec == 'b' || spec == 'c' || spec == 'd' || spec == 'i' || spec == 'f' || spec == 'j' || spec == 'o' || spec == 's' || spec == 'x' || spec == 'X') arg_idx += 1;
        switch (spec) {
            'b' => try out.appendSlice(alloc, try std.fmt.bufPrint(&buf, "{b}", .{argAsInt(arg)})),
            'c' => switch (arg) {
                .str => |s| try out.appendSlice(alloc, s),
                else => try out.append(alloc, @intCast(@as(u64, @intCast(@max(argAsInt(arg), 0))) & 0xff)),
            },
            'd', 'i' => try out.appendSlice(alloc, try std.fmt.bufPrint(&buf, "{d}", .{argAsInt(arg)})),
            'f' => try appendFixedFloat(alloc, &out, argAsFloat(arg), prec orelse 6, leading_zero),
            'j' => try appendArgJson(alloc, &out, arg),
            'o' => try out.appendSlice(alloc, try std.fmt.bufPrint(&buf, "0{o}", .{argAsInt(arg)})),
            's' => try appendArgStr(alloc, &out, arg),
            'x' => try out.appendSlice(alloc, try std.fmt.bufPrint(&buf, "0x{x}", .{argAsInt(arg)})),
            'X' => try out.appendSlice(alloc, try std.fmt.bufPrint(&buf, "0x{X}", .{argAsInt(arg)})),
            else => try out.append(alloc, spec),
        }
    }
    while (arg_idx < args.len) { try out.append(alloc, ' '); try appendArgStr(alloc, &out, args[arg_idx]); arg_idx += 1; }
    return try out.toOwnedSlice(alloc);
}

pub fn vsprintf(alloc: std.mem.Allocator, fmt: []const u8, args: []const FormatArg): ![]u8 { return format(alloc, fmt, args); }
