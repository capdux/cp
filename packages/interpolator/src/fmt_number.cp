// Numeric and pointer formatters: Binary, Octal, LowerHex, UpperHex, LowerExp, UpperExp, Pointer.
const std = @import("std");
import { Formattable } from "./formattable.cp";
import { ErrorDetail, Trait, recordDetail } from "./error.cp";
import {
    ResolvedSpec,
    formatU128Radix,
    writeAligned,
    writeNumericAligned,
    formatFixedFloat,
} from "./fmt_display.cp";

/// Formats a `Formattable` integer in binary (`:b`, `:#b`).
pub fn formatBinary(
    allocator: std.mem.Allocator,
    out: *std.ArrayList(u8),
    value: Formattable,
    spec: ResolvedSpec,
    detail_out: (*ErrorDetail)?,
)! {
    if (!value.supportsTrait(.binary)) {
        recordDetail(detail_out, ErrorDetail {
            .missing_trait_impl = .{ .trait = .binary, .index = spec.start_idx },
        });
        return error.MissingTraitImpl;
    }
    try formatIntegerRadix(allocator, out, value, spec, 2, false, "0b");
}

/// Formats a `Formattable` integer in octal (`:o`, `:#o`).
pub fn formatOctal(
    allocator: std.mem.Allocator,
    out: *std.ArrayList(u8),
    value: Formattable,
    spec: ResolvedSpec,
    detail_out: (*ErrorDetail)?,
)! {
    if (!value.supportsTrait(.octal)) {
        recordDetail(detail_out, ErrorDetail {
            .missing_trait_impl = .{ .trait = .octal, .index = spec.start_idx },
        });
        return error.MissingTraitImpl;
    }
    try formatIntegerRadix(allocator, out, value, spec, 8, false, "0o");
}

/// Formats a `Formattable` integer or pointer in lowercase hexadecimal (`:x`, `:#x`).
pub fn formatLowerHex(
    allocator: std.mem.Allocator,
    out: *std.ArrayList(u8),
    value: Formattable,
    spec: ResolvedSpec,
    detail_out: (*ErrorDetail)?,
)! {
    if (!value.supportsTrait(.lower_hex)) {
        recordDetail(detail_out, ErrorDetail {
            .missing_trait_impl = .{ .trait = .lower_hex, .index = spec.start_idx },
        });
        return error.MissingTraitImpl;
    }
    try formatIntegerRadix(allocator, out, value, spec, 16, false, "0x");
}

/// Formats a `Formattable` integer or pointer in uppercase hexadecimal (`:X`, `:#X`).
pub fn formatUpperHex(
    allocator: std.mem.Allocator,
    out: *std.ArrayList(u8),
    value: Formattable,
    spec: ResolvedSpec,
    detail_out: (*ErrorDetail)?,
)! {
    if (!value.supportsTrait(.upper_hex)) {
        recordDetail(detail_out, ErrorDetail {
            .missing_trait_impl = .{ .trait = .upper_hex, .index = spec.start_idx },
        });
        return error.MissingTraitImpl;
    }
    try formatIntegerRadix(allocator, out, value, spec, 16, true, "0x");
}

/// Formats a `Formattable` pointer address (`:p`, always prefixed with `0x`).
pub fn formatPointer(
    allocator: std.mem.Allocator,
    out: *std.ArrayList(u8),
    value: Formattable,
    spec: ResolvedSpec,
    detail_out: (*ErrorDetail)?,
)! {
    if (!value.supportsTrait(.pointer)) {
        recordDetail(detail_out, ErrorDetail {
            .missing_trait_impl = .{ .trait = .pointer, .index = spec.start_idx },
        });
        return error.MissingTraitImpl;
    }
    const addr: u128 = switch (value) {
        .pointer => |p| @as(u128, p),
        else => 0,
    };
    let dbuf: [132]u8 = undefined;
    const digits = formatU128Radix(&dbuf, addr, 16, false);
    try writeNumericAligned(allocator, out, "0x", digits, spec);
}

/// Formats a `Formattable` number in lowercase scientific notation (`:e`).
pub fn formatLowerExp(
    allocator: std.mem.Allocator,
    out: *std.ArrayList(u8),
    value: Formattable,
    spec: ResolvedSpec,
    detail_out: (*ErrorDetail)?,
)! {
    if (!value.supportsTrait(.lower_exp)) {
        recordDetail(detail_out, ErrorDetail {
            .missing_trait_impl = .{ .trait = .lower_exp, .index = spec.start_idx },
        });
        return error.MissingTraitImpl;
    }
    try formatScientific(allocator, out, value, spec, false);
}

/// Formats a `Formattable` number in uppercase scientific notation (`:E`).
pub fn formatUpperExp(
    allocator: std.mem.Allocator,
    out: *std.ArrayList(u8),
    value: Formattable,
    spec: ResolvedSpec,
    detail_out: (*ErrorDetail)?,
)! {
    if (!value.supportsTrait(.upper_exp)) {
        recordDetail(detail_out, ErrorDetail {
            .missing_trait_impl = .{ .trait = .upper_exp, .index = spec.start_idx },
        });
        return error.MissingTraitImpl;
    }
    try formatScientific(allocator, out, value, spec, true);
}

fn formatIntegerRadix(
    allocator: std.mem.Allocator,
    out: *std.ArrayList(u8),
    value: Formattable,
    spec: ResolvedSpec,
    radix: u128,
    upper: bool,
    alt_prefix: []const u8,
)! {
    let dbuf: [132]u8 = undefined;
    let is_neg = false;
    let mag: u128 = 0;

    switch (value) {
        .int => |v| {
            if (v < 0) {
                is_neg = true;
                mag = @as(u128, @intCast(-(v + 1))) + 1;
            } else {
                mag = @as(u128, @intCast(v));
            }
        },
        .uint => |v| {
            mag = v;
        },
        .pointer => |p| {
            mag = @as(u128, p);
        },
        else => return error.MissingTraitImpl,
    }

    const digits = formatU128Radix(&dbuf, mag, radix, upper);
    let prefix_buf: [8]u8 = undefined;
    let plen: usize = 0;
    if (is_neg) {
        prefix_buf[plen] = '-';
        plen += 1;
    } else if (spec.sign == .plus) {
        prefix_buf[plen] = '+';
        plen += 1;
    }
    if (spec.alternate) {
        @memcpy(prefix_buf[plen..plen + alt_prefix.len], alt_prefix);
        plen += alt_prefix.len;
    }
    try writeNumericAligned(allocator, out, prefix_buf[0..plen], digits, spec);
}

fn formatScientific(
    allocator: std.mem.Allocator,
    out: *std.ArrayList(u8),
    value: Formattable,
    spec: ResolvedSpec,
    upper: bool,
)! {
    const fval: f64 = switch (value) {
        .float => |f| f,
        .int => |i| @as(f64, @floatFromInt(i)),
        .uint => |u| @as(f64, @floatFromInt(u)),
        else => return error.MissingTraitImpl,
    };

    if (std.math.isNan(fval)) {
        try writeAligned(allocator, out, "NaN", spec, .right);
        return;
    }
    const is_neg = std.math.signbit(fval);
    const prefix: []const u8 = if (is_neg) "-" else if (spec.sign == .plus) "+" else "";
    if (std.math.isInf(fval)) {
        try writeNumericAligned(allocator, out, prefix, "inf", spec);
        return;
    }

    let abs_v = @abs(fval);
    let exp: i32 = 0;
    if (abs_v > 0.0) {
        while (abs_v >= 10.0) {
            abs_v /= 10.0;
            exp += 1;
        }
        while (abs_v < 1.0) {
            abs_v *= 10.0;
            exp -= 1;
        }
    }

    let body = std.ArrayList(u8).empty;
    defer body.deinit(allocator);
    if (prec := spec.precision) {
        try formatFixedFloat(allocator, &body, abs_v, prec);
    } else {
        let m_buf: [64]u8 = undefined;
        const ms = std.fmt.bufPrint(&m_buf, "{d}", .{ abs_v }) catch return error.FmtError;
        try body.appendSlice(allocator, ms);
    }
    try body.append(allocator, if (upper) 'E' else 'e');
    let ebuf: [16]u8 = undefined;
    const es = std.fmt.bufPrint(&ebuf, "{d}", .{ exp }) catch unreachable;
    try body.appendSlice(allocator, es);

    try writeNumericAligned(allocator, out, prefix, body.items, spec);
}
