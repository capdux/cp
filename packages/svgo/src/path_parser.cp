// SVG Path `d` Attribute Parser, Stringifier & Relative/Absolute Converter
// Ported from svgo@4.1.0 lib/path.js & plugins/_path.js

const std = @import("std");
import { OwnedBytes } from "cap:col";

import { isSpace, isDigit } from "cap:ascii";

pub struct PathItem {
    pub command: u8,
    pub args: [7]f64 = [ 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0 ],
    pub arg_count: u8 = 0,

    pub static fn init0(cmd: u8): PathItem {
        return PathItem{ command: cmd, arg_count: 0 };
    }

    pub static fn init1(cmd: u8, a0: f64): PathItem {
        let item = PathItem{ command: cmd, arg_count: 1 };
        item.args[0] = a0;
        return item;
    }

    pub static fn init2(cmd: u8, a0: f64, a1: f64): PathItem {
        let item = PathItem{ command: cmd, arg_count: 2 };
        item.args[0] = a0;
        item.args[1] = a1;
        return item;
    }

    pub static fn init4(cmd: u8, a0: f64, a1: f64, a2: f64, a3: f64): PathItem {
        let item = PathItem{ command: cmd, arg_count: 4 };
        item.args[0] = a0;
        item.args[1] = a1;
        item.args[2] = a2;
        item.args[3] = a3;
        return item;
    }

    pub static fn init6(cmd: u8, a0: f64, a1: f64, a2: f64, a3: f64, a4: f64, a5: f64): PathItem {
        let item = PathItem{ command: cmd, arg_count: 6 };
        item.args[0] = a0;
        item.args[1] = a1;
        item.args[2] = a2;
        item.args[3] = a3;
        item.args[4] = a4;
        item.args[5] = a5;
        return item;
    }

    pub static fn init7(cmd: u8, a0: f64, a1: f64, a2: f64, a3: f64, a4: f64, a5: f64, a6: f64): PathItem {
        let item = PathItem{ command: cmd, arg_count: 7 };
        item.args[0] = a0;
        item.args[1] = a1;
        item.args[2] = a2;
        item.args[3] = a3;
        item.args[4] = a4;
        item.args[5] = a5;
        item.args[6] = a6;
        return item;
    }

    pub fn slice(): []const f64 {
        return _.args[0.._.arg_count];
    }
}

pub struct PathData {
    pub items: std.ArrayListUnmanaged(PathItem) = .empty,

    pub static fn init(): PathData {
        return PathData{ items: .empty };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.items.deinit(alloc);
    }

    pub fn len(): usize {
        return _.items.items.len;
    }

    pub fn append(*_, alloc: std.mem.Allocator, item: PathItem): void! {
        try _.items.append(alloc, item);
    }

    pub fn clone(alloc: std.mem.Allocator): PathData! {
        let copy = PathData.init();
        errdefer copy.deinit(alloc);
        try copy.items.appendSlice(alloc, _.items.items);
        return copy;
    }
}

pub struct StringifyPathOptions {
    pub float_precision: i32 = 3,
    pub no_space_after_flags: bool = false,
    pub leading_zero: bool = true,
    pub negative_extra_space: bool = true,
    pub collapse_repeated: bool = true,
}

pub fn commandArgCount(cmd: u8): u8 {
    switch (cmd) {
        'Z', 'z' => return 0,
        'H', 'h', 'V', 'v' => return 1,
        'M', 'm', 'L', 'l', 'T', 't' => return 2,
        'S', 's', 'Q', 'q' => return 4,
        'C', 'c' => return 6,
        'A', 'a' => return 7,
        else => return 255,
    }
}

pub fn isPathCommand(b: u8): bool {
    return commandArgCount(b) != 255;
}

pub fn isRelativeCommand(cmd: u8): bool {
    return cmd >= 'a' && cmd <= 'z';
}

pub fn toUpperCommand(cmd: u8): u8 {
    if (cmd >= 'a' && cmd <= 'z') return cmd - 32;
    return cmd;
}

pub fn toLowerCommand(cmd: u8): u8 {
    if (cmd >= 'A' && cmd <= 'Z') return cmd + 32;
    return cmd;
}

pub fn roundFloat(val: f64, precision: i32): f64 {
    if (precision < 0) return val;
    if (precision == 0) return @round(val);
    const p: f64 = std.math.pow(f64, 10.0, @as(f64, @floatFromInt(precision)));
    const r = @round(val * p) / p;
    if (r == 0.0) return 0.0; // avoid -0.0
    return r;
}

pub fn formatCompactFloat(
    alloc: std.mem.Allocator,
    value: f64,
    precision: i32,
    leading_zero: bool,
): []u8! {
    let v = roundFloat(value, precision);
    if (v == 0.0 || std.math.isNan(v) || std.math.isInf(v)) {
        v = 0.0;
    }

    let tmp_buf: [64]u8 = undefined;
    let formatted: []const u8 = "";

    if (precision >= 0 && precision <= 10) {
        const p_u: usize = @intCast(precision);
        if (p_u == 0) {
            formatted = std.fmt.bufPrint(&tmp_buf, "{d:.0}", .{ v }) catch "0";
        } else if (p_u == 1) {
            formatted = std.fmt.bufPrint(&tmp_buf, "{d:.1}", .{ v }) catch "0";
        } else if (p_u == 2) {
            formatted = std.fmt.bufPrint(&tmp_buf, "{d:.2}", .{ v }) catch "0";
        } else if (p_u == 3) {
            formatted = std.fmt.bufPrint(&tmp_buf, "{d:.3}", .{ v }) catch "0";
        } else if (p_u == 4) {
            formatted = std.fmt.bufPrint(&tmp_buf, "{d:.4}", .{ v }) catch "0";
        } else if (p_u == 5) {
            formatted = std.fmt.bufPrint(&tmp_buf, "{d:.5}", .{ v }) catch "0";
        } else if (p_u == 6) {
            formatted = std.fmt.bufPrint(&tmp_buf, "{d:.6}", .{ v }) catch "0";
        } else {
            formatted = std.fmt.bufPrint(&tmp_buf, "{d:.8}", .{ v }) catch "0";
        }
    } else {
        formatted = std.fmt.bufPrint(&tmp_buf, "{d}", .{ v }) catch "0";
    }

    // Strip trailing zeros after decimal point
    let end = formatted.len;
    if (std.mem.indexOfScalar(u8, formatted, '.') != null) {
        while (end > 0 && formatted[end - 1] == '0') : (end -= 1) {}
        if (end > 0 && formatted[end - 1] == '.') {
            end -= 1;
        }
    }
    let slice = formatted[0..end];

    // Normalize "-0" to "0"
    if (std.mem.eql(u8, slice, "-0") || slice.len == 0) {
        return try unsafe { alloc.dupe(u8, "0") };
    }

    // Remove leading zero if enabled: "0.5" -> ".5", "-0.5" -> "-.5"
    if (leading_zero) {
        if (slice.len >= 2 && slice[0] == '0' && slice[1] == '.') {
            return try unsafe { alloc.dupe(u8, slice[1..]) };
        }
        if (slice.len >= 3 && slice[0] == '-' && slice[1] == '0' && slice[2] == '.') {
            let out = try unsafe { alloc.alloc(u8, slice.len - 1) };
            out[0] = '-';
            @memcpy(out[1..], slice[2..]);
            return out;
        }
    }

    return try unsafe { alloc.dupe(u8, slice) };
}

fn isPathSeparator(b: u8): bool {
    return isSpace(b) || b == ',';
}

struct PathScanner {
    input: []const u8,
    pos: usize = 0,

    fn skipSeparators(*_) {
        while (_.pos < _.input.len && isPathSeparator(_.input[_.pos])) : (_.pos += 1) {}
    }

    fn readFlag(*_): f64? {
        _.skipSeparators();
        if (_.pos >= _.input.len) return null;
        const c = _.input[_.pos];
        if (c == '0') {
            _.pos += 1;
            return 0.0;
        }
        if (c == '1') {
            _.pos += 1;
            return 1.0;
        }
        return null;
    }

    fn readNumber(*_): f64? {
        _.skipSeparators();
        if (_.pos >= _.input.len) return null;
        const start = _.pos;

        // Optional sign
        if (_.input[_.pos] == '+' || _.input[_.pos] == '-') {
            _.pos += 1;
        }

        let has_digits = false;
        while (_.pos < _.input.len && isDigit(_.input[_.pos])) : (_.pos += 1) {
            has_digits = true;
        }

        // Optional fractional part
        if (_.pos < _.input.len && _.input[_.pos] == '.') {
            _.pos += 1;
            while (_.pos < _.input.len && isDigit(_.input[_.pos])) : (_.pos += 1) {
                has_digits = true;
            }
        }

        if (!has_digits) {
            _.pos = start;
            return null;
        }

        // Optional exponent
        if (_.pos < _.input.len && (_.input[_.pos] == 'e' || _.input[_.pos] == 'E')) {
            const exp_start = _.pos;
            _.pos += 1;
            if (_.pos < _.input.len && (_.input[_.pos] == '+' || _.input[_.pos] == '-')) {
                _.pos += 1;
            }
            let has_exp_digits = false;
            while (_.pos < _.input.len && isDigit(_.input[_.pos])) : (_.pos += 1) {
                has_exp_digits = true;
            }
            if (!has_exp_digits) {
                _.pos = exp_start;
            }
        }

        const token = _.input[start.._.pos];
        const parsed = std.fmt.parseFloat(f64, token) catch {
            _.pos = start;
            return null;
        };
        return parsed;
    }
}

/// Parses an SVG `d` path attribute string into a list of `PathItem` commands.
pub fn parsePathData(alloc: std.mem.Allocator, d: []const u8): PathData! {
    let data = PathData.init();
    errdefer data.deinit(alloc);

    let scanner = PathScanner{ input: d, pos: 0 };
    let current_cmd: u8 = 0;

    while (scanner.pos < d.len) {
        scanner.skipSeparators();
        if (scanner.pos >= d.len) break;

        const c = d[scanner.pos];
        if (isPathCommand(c)) {
            current_cmd = c;
            scanner.pos += 1;
            if (current_cmd == 'Z' || current_cmd == 'z') {
                try data.append(alloc, PathItem.init0(current_cmd));
                current_cmd = 0;
                continue;
            }
        } else if (current_cmd == 0) {
            // Invalid leading token before any command
            break;
        }

        // First command must be M or m
        if (data.len() == 0 && current_cmd != 'M' && current_cmd != 'm') {
            break;
        }

        const expected = commandArgCount(current_cmd);
        if (expected == 0 || expected == 255) break;

        let item = PathItem{ command: current_cmd, arg_count: expected };
        let ok = true;

        if (current_cmd == 'A' || current_cmd == 'a') {
            // rx, ry, x-axis-rotation, large-arc-flag, sweep-flag, x, y
            if (v0 := scanner.readNumber()) { item.args[0] = @abs(v0); } else { ok = false; }
            if (ok) { if (v1 := scanner.readNumber()) { item.args[1] = @abs(v1); } else { ok = false; } }
            if (ok) { if (v2 := scanner.readNumber()) { item.args[2] = v2; } else { ok = false; } }
            if (ok) { if (v3 := scanner.readFlag()) { item.args[3] = v3; } else { ok = false; } }
            if (ok) { if (v4 := scanner.readFlag()) { item.args[4] = v4; } else { ok = false; } }
            if (ok) { if (v5 := scanner.readNumber()) { item.args[5] = v5; } else { ok = false; } }
            if (ok) { if (v6 := scanner.readNumber()) { item.args[6] = v6; } else { ok = false; } }
        } else {
            let k: u8 = 0;
            while (k < expected) : (k += 1) {
                if (val := scanner.readNumber()) {
                    item.args[k] = val;
                } else {
                    ok = false;
                    break;
                }
            }
        }

        if (!ok) break;
        try data.append(alloc, item);

        // Per SVG spec: subsequent coordinate pairs after M/m are treated as implicit L/l
        if (current_cmd == 'M') {
            current_cmd = 'L';
        } else if (current_cmd == 'm') {
            current_cmd = 'l';
        }
    }

    return data;
}

/// Converts a `PathData` sequence back into a compact SVG `d` string.
pub fn stringifyPathData(alloc: std.mem.Allocator, items: []const PathItem, opts: StringifyPathOptions): []u8! {
    let out = OwnedBytes.init(alloc);

    let prev_cmd: u8 = 0;
    let i: usize = 0;
    while (i < items.len) : (i += 1) {
        const item = items[i];
        let cmd = item.command;

        // Omit repeated command letter (except M/m -> L/l rule)
        let emit_cmd = true;
        if (opts.collapse_repeated && prev_cmd != 0) {
            if (cmd == prev_cmd && cmd != 'M' && cmd != 'm' && cmd != 'Z' && cmd != 'z') {
                emit_cmd = false;
            } else if (prev_cmd == 'M' && cmd == 'L') {
                emit_cmd = false;
            } else if (prev_cmd == 'm' && cmd == 'l') {
                emit_cmd = false;
            }
        }

        if (emit_cmd) {
            try out.appendByte(cmd);
        }

        let prev_str_has_dot = false;
        let prev_was_flag = false;

        let k: u8 = 0;
        while (k < item.arg_count) : (k += 1) {
            const is_arc_flag = (cmd == 'A' || cmd == 'a') && (k == 3 || k == 4);
            const num_str = if (is_arc_flag)
                try unsafe { alloc.dupe(u8, if (item.args[k] != 0.0) "1" else "0") }
            else
                try formatCompactFloat(alloc, item.args[k], opts.float_precision, opts.leading_zero);
            defer { unsafe { alloc.free(num_str); } }

            let need_space = false;
            if (k == 0) {
                if (!emit_cmd) {
                    // Separating from previous command's last argument
                    const starts_neg = num_str.len > 0 && num_str[0] == '-';
                    const starts_dot = num_str.len > 0 && num_str[0] == '.';
                    if (starts_neg && opts.negative_extra_space) {
                        need_space = false;
                    } else if (starts_dot) {
                        // Safe only if previous emitted char sequence already had a decimal point
                        need_space = !lastNumberHasDot(out.items);
                    } else {
                        need_space = true;
                    }
                }
            } else {
                if (prev_was_flag && opts.no_space_after_flags) {
                    need_space = false;
                } else if (num_str.len > 0 && num_str[0] == '-' && opts.negative_extra_space) {
                    need_space = false;
                } else if (num_str.len > 0 && num_str[0] == '.' && prev_str_has_dot) {
                    need_space = false;
                } else {
                    need_space = true;
                }
            }

            if (need_space) {
                try out.appendByte(' ');
            }
            try out.appendSlice(num_str);

            prev_str_has_dot = std.mem.indexOfScalar(u8, num_str, '.') != null;
            prev_was_flag = is_arc_flag;
        }

        prev_cmd = cmd;
    }

    return out.toOwnedSlice();
}

fn lastNumberHasDot(buf: []const u8): bool {
    let i = buf.len;
    while (i > 0) {
        i -= 1;
        const c = buf[i];
        if (c == '.') return true;
        if (!isDigit(c)) return false;
    }
    return false;
}

/// Converts all commands in `items` to absolute coordinates (uppercase commands).
pub fn convertPathToAbsolute(alloc: std.mem.Allocator, items: []const PathItem): PathData! {
    let out = PathData.init();
    errdefer out.deinit(alloc);

    let cur_x: f64 = 0.0;
    let cur_y: f64 = 0.0;
    let start_x: f64 = 0.0;
    let start_y: f64 = 0.0;

    let i: usize = 0;
    while (i < items.len) : (i += 1) {
        const it = items[i];
        const cmd = it.command;
        if (cmd == 'M') {
            cur_x = it.args[0];
            cur_y = it.args[1];
            start_x = cur_x;
            start_y = cur_y;
            try out.append(alloc, it);
        } else if (cmd == 'm') {
            cur_x += it.args[0];
            cur_y += it.args[1];
            start_x = cur_x;
            start_y = cur_y;
            try out.append(alloc, PathItem.init2('M', cur_x, cur_y));
        } else if (cmd == 'L') {
            cur_x = it.args[0];
            cur_y = it.args[1];
            try out.append(alloc, it);
        } else if (cmd == 'l') {
            cur_x += it.args[0];
            cur_y += it.args[1];
            try out.append(alloc, PathItem.init2('L', cur_x, cur_y));
        } else if (cmd == 'H') {
            cur_x = it.args[0];
            try out.append(alloc, it);
        } else if (cmd == 'h') {
            cur_x += it.args[0];
            try out.append(alloc, PathItem.init1('H', cur_x));
        } else if (cmd == 'V') {
            cur_y = it.args[0];
            try out.append(alloc, it);
        } else if (cmd == 'v') {
            cur_y += it.args[0];
            try out.append(alloc, PathItem.init1('V', cur_y));
        } else if (cmd == 'C') {
            cur_x = it.args[4];
            cur_y = it.args[5];
            try out.append(alloc, it);
        } else if (cmd == 'c') {
            const x1 = cur_x + it.args[0];
            const y1 = cur_y + it.args[1];
            const x2 = cur_x + it.args[2];
            const y2 = cur_y + it.args[3];
            cur_x += it.args[4];
            cur_y += it.args[5];
            try out.append(alloc, PathItem.init6('C', x1, y1, x2, y2, cur_x, cur_y));
        } else if (cmd == 'S') {
            cur_x = it.args[2];
            cur_y = it.args[3];
            try out.append(alloc, it);
        } else if (cmd == 's') {
            const x2 = cur_x + it.args[0];
            const y2 = cur_y + it.args[1];
            cur_x += it.args[2];
            cur_y += it.args[3];
            try out.append(alloc, PathItem.init4('S', x2, y2, cur_x, cur_y));
        } else if (cmd == 'Q') {
            cur_x = it.args[2];
            cur_y = it.args[3];
            try out.append(alloc, it);
        } else if (cmd == 'q') {
            const x1 = cur_x + it.args[0];
            const y1 = cur_y + it.args[1];
            cur_x += it.args[2];
            cur_y += it.args[3];
            try out.append(alloc, PathItem.init4('Q', x1, y1, cur_x, cur_y));
        } else if (cmd == 'T') {
            cur_x = it.args[0];
            cur_y = it.args[1];
            try out.append(alloc, it);
        } else if (cmd == 't') {
            cur_x += it.args[0];
            cur_y += it.args[1];
            try out.append(alloc, PathItem.init2('T', cur_x, cur_y));
        } else if (cmd == 'A') {
            cur_x = it.args[5];
            cur_y = it.args[6];
            try out.append(alloc, it);
        } else if (cmd == 'a') {
            cur_x += it.args[5];
            cur_y += it.args[6];
            try out.append(alloc, PathItem.init7('A', it.args[0], it.args[1], it.args[2], it.args[3], it.args[4], cur_x, cur_y));
        } else if (cmd == 'Z' || cmd == 'z') {
            cur_x = start_x;
            cur_y = start_y;
            try out.append(alloc, PathItem.init0('Z'));
        }
    }

    return out;
}

/// Converts all commands in `items` to relative coordinates (keeping initial `M` absolute).
pub fn convertPathToRelative(alloc: std.mem.Allocator, items: []const PathItem): PathData! {
    let abs_data = try convertPathToAbsolute(alloc, items);
    defer abs_data.deinit(alloc);

    let out = PathData.init();
    errdefer out.deinit(alloc);

    let cur_x: f64 = 0.0;
    let cur_y: f64 = 0.0;
    let start_x: f64 = 0.0;
    let start_y: f64 = 0.0;

    let i: usize = 0;
    while (i < abs_data.items.items.len) : (i += 1) {
        const it = abs_data.items.items[i];
        const cmd = it.command;
        if (cmd == 'M') {
            if (i == 0) {
                cur_x = it.args[0];
                cur_y = it.args[1];
                start_x = cur_x;
                start_y = cur_y;
                try out.append(alloc, PathItem.init2('M', cur_x, cur_y));
            } else {
                const dx = it.args[0] - cur_x;
                const dy = it.args[1] - cur_y;
                cur_x = it.args[0];
                cur_y = it.args[1];
                start_x = cur_x;
                start_y = cur_y;
                try out.append(alloc, PathItem.init2('m', dx, dy));
            }
        } else if (cmd == 'L') {
            const dx = it.args[0] - cur_x;
            const dy = it.args[1] - cur_y;
            cur_x = it.args[0];
            cur_y = it.args[1];
            try out.append(alloc, PathItem.init2('l', dx, dy));
        } else if (cmd == 'H') {
            const dx = it.args[0] - cur_x;
            cur_x = it.args[0];
            try out.append(alloc, PathItem.init1('h', dx));
        } else if (cmd == 'V') {
            const dy = it.args[0] - cur_y;
            cur_y = it.args[0];
            try out.append(alloc, PathItem.init1('v', dy));
        } else if (cmd == 'C') {
            const dx1 = it.args[0] - cur_x;
            const dy1 = it.args[1] - cur_y;
            const dx2 = it.args[2] - cur_x;
            const dy2 = it.args[3] - cur_y;
            const dx = it.args[4] - cur_x;
            const dy = it.args[5] - cur_y;
            cur_x = it.args[4];
            cur_y = it.args[5];
            try out.append(alloc, PathItem.init6('c', dx1, dy1, dx2, dy2, dx, dy));
        } else if (cmd == 'S') {
            const dx2 = it.args[0] - cur_x;
            const dy2 = it.args[1] - cur_y;
            const dx = it.args[2] - cur_x;
            const dy = it.args[3] - cur_y;
            cur_x = it.args[2];
            cur_y = it.args[3];
            try out.append(alloc, PathItem.init4('s', dx2, dy2, dx, dy));
        } else if (cmd == 'Q') {
            const dx1 = it.args[0] - cur_x;
            const dy1 = it.args[1] - cur_y;
            const dx = it.args[2] - cur_x;
            const dy = it.args[3] - cur_y;
            cur_x = it.args[2];
            cur_y = it.args[3];
            try out.append(alloc, PathItem.init4('q', dx1, dy1, dx, dy));
        } else if (cmd == 'T') {
            const dx = it.args[0] - cur_x;
            const dy = it.args[1] - cur_y;
            cur_x = it.args[0];
            cur_y = it.args[1];
            try out.append(alloc, PathItem.init2('t', dx, dy));
        } else if (cmd == 'A') {
            const dx = it.args[5] - cur_x;
            const dy = it.args[6] - cur_y;
            cur_x = it.args[5];
            cur_y = it.args[6];
            try out.append(alloc, PathItem.init7('a', it.args[0], it.args[1], it.args[2], it.args[3], it.args[4], dx, dy));
        } else if (cmd == 'Z' || cmd == 'z') {
            cur_x = start_x;
            cur_y = start_y;
            try out.append(alloc, PathItem.init0('z'));
        }
    }

    return out;
}

/// Rounds all numeric arguments in `items` to `precision` decimal places.
pub fn roundPathData(items: []PathItem, precision: i32) {
    if (precision < 0) return;
    let i: usize = 0;
    while (i < items.len) : (i += 1) {
        const cmd = items[i].command;
        let k: u8 = 0;
        while (k < items[i].arg_count) : (k += 1) {
            if ((cmd == 'A' || cmd == 'a') && (k == 3 || k == 4)) {
                items[i].args[k] = if (items[i].args[k] != 0.0) 1.0 else 0.0;
            } else {
                items[i].args[k] = roundFloat(items[i].args[k], precision);
            }
        }
    }
}
