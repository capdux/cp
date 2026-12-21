// Format string engine and string escaping utilities matching `const-str/__ctfe/fmt.rs` & `__proc/fmt.rs`.

const std = @import("std");
import { OwnedBytes } from "cap:col";

import { decodeUtf8Char, encodeUtf8Char } from "./utf8.cp";
import { isPrintable } from "./printable.cp";
import { intToStrRadix, uintToStrRadix, boolToStr } from "./parse.cp";

/// Formatting alignment option (`<`, `^`, `>`).
pub enum AlignMode {
    None,
    Left,
    Center,
    Right,
}

/// Output representation specifier (`s`/`d`, `x`, `X`, `b`, `o`, `?`).
pub enum FmtKind {
    Display,
    Debug,
    LowerHex,
    UpperHex,
    Binary,
    Octal,
}

/// Parsed format placeholder specification (e.g. `{:0>8x}`, `{:#X}`, `{:?}`).
pub struct FormatSpec {
    fill: u8 = ' ';
    align_mode: AlignMode = .None;
    sign_plus: bool = false;
    alternate: bool = false;
    zero_pad: bool = false;
    width: usize? = null;
    precision: usize? = null;
    kind: FmtKind = .Display;
}

/// Tagged argument passed to `formatArgs`.
pub union(enum) FormatArg {
    Str: []const u8,
    Bool: bool,
    Char: u21,
    Signed: i128,
    Unsigned: u128,
    Float: f64,
}

/// Format template parsing error set.
pub error FormatError {
    UnmatchedBrace,
    InvalidFormatSpec,
    ArgumentIndexOutOfBounds,
    OutOfMemory,
}

/// Parses the specification part after `:` inside `{...}`.
pub fn parseFormatSpec(spec_str: []const u8): FormatError!FormatSpec {
    let spec = FormatSpec{};
    let i: usize = 0;

    // Optional fill + align or align alone
    if (i + 1 < spec_str.len and (spec_str[i + 1] == '<' or spec_str[i + 1] == '^' or spec_str[i + 1] == '>')) {
        spec.fill = spec_str[i];
        spec.align_mode = parseAlignChar(spec_str[i + 1]);
        i += 2;
    } else if (i < spec_str.len and (spec_str[i] == '<' or spec_str[i] == '^' or spec_str[i] == '>')) {
        spec.align_mode = parseAlignChar(spec_str[i]);
        i += 1;
    }

    // Optional sign
    if (i < spec_str.len and spec_str[i] == '+') {
        spec.sign_plus = true;
        i += 1;
    } else if (i < spec_str.len and spec_str[i] == '-') {
        i += 1;
    }

    // Optional alternate `#`
    if (i < spec_str.len and spec_str[i] == '#') {
        spec.alternate = true;
        i += 1;
    }

    // Optional zero-pad `0`
    if (i < spec_str.len and spec_str[i] == '0') {
        spec.zero_pad = true;
        if (spec.align_mode == .None) {
            spec.fill = '0';
            spec.align_mode = .Right;
        }
        i += 1;
    }

    // Optional width digits
    if (i < spec_str.len and spec_str[i] >= '0' and spec_str[i] <= '9') {
        let w: usize = 0;
        while (i < spec_str.len and spec_str[i] >= '0' and spec_str[i] <= '9') : (i += 1) {
            w = w * 10 + @as(usize, spec_str[i] - '0');
        }
        spec.width = w;
    }

    // Optional `.precision`
    if (i < spec_str.len and spec_str[i] == '.') {
        i += 1;
        let p: usize = 0;
        while (i < spec_str.len and spec_str[i] >= '0' and spec_str[i] <= '9') : (i += 1) {
            p = p * 10 + @as(usize, spec_str[i] - '0');
        }
        spec.precision = p;
    }

    // Optional type specifier
    if (i < spec_str.len) {
        switch (spec_str[i]) {
            '?' => spec.kind = .Debug,
            'x' => spec.kind = .LowerHex,
            'X' => spec.kind = .UpperHex,
            'b' => spec.kind = .Binary,
            'o' => spec.kind = .Octal,
            'd', 's' => spec.kind = .Display,
            else => return FormatError.InvalidFormatSpec,
        }
        i += 1;
    }
    if (i != spec_str.len) return FormatError.InvalidFormatSpec;
    return spec;
}

fn parseAlignChar(c: u8): AlignMode {
    return switch (c) {
        '<' => .Left,
        '^' => .Center,
        '>' => .Right,
        else => .None,
    };
}

/// Formats a Rust-style template string with positional or indexed `{}` / `{0:04x}` placeholders (`const_str::format!`).
pub fn formatArgs(allocator: std.mem.Allocator, template: []const u8, args: []const FormatArg): FormatError![]u8 {
    let out = OwnedBytes.init(allocator);

    let next_auto: usize = 0;
    let i: usize = 0;
    while (i < template.len) {
        const c = template[i];
        if (c == '{') {
            if (i + 1 < template.len and template[i + 1] == '{') {
                out.appendByte('{') catch return FormatError.OutOfMemory;
                i += 2;
                continue;
            }
            const close = std.mem.indexOfScalarPos(u8, template, i + 1, '}') orelse return FormatError.UnmatchedBrace;
            const inner = template[i + 1 .. close];

            let arg_part = inner;
            let spec_part: []const u8 = "";
            if (colon := std.mem.indexOfScalar(u8, inner, ':')) {
                arg_part = inner[0..colon];
                spec_part = inner[colon + 1 ..];
            }

            let arg_idx: usize = 0;
            if (arg_part.len == 0) {
                arg_idx = next_auto;
                next_auto += 1;
            } else {
                arg_idx = std.fmt.parseInt(usize, arg_part, 10) catch return FormatError.InvalidFormatSpec;
            }
            if (arg_idx >= args.len) return FormatError.ArgumentIndexOutOfBounds;

            const spec = try parseFormatSpec(spec_part);
            const rendered = try renderFormatArg(allocator, args[arg_idx], spec);
            defer { unsafe { allocator.free(rendered); } }
            out.appendSlice(rendered) catch return FormatError.OutOfMemory;
            i = close + 1;
        } else if (c == '}') {
            if (i + 1 < template.len and template[i + 1] == '}') {
                out.appendByte('}') catch return FormatError.OutOfMemory;
                i += 2;
                continue;
            }
            return FormatError.UnmatchedBrace;
        } else {
            out.appendByte(c) catch return FormatError.OutOfMemory;
            i += 1;
        }
    }
    return out.toOwnedSlice(allocator) catch return FormatError.OutOfMemory;
}

fn renderFormatArg(allocator: std.mem.Allocator, arg: FormatArg, spec: FormatSpec): FormatError![]u8 {
    let raw: []u8 = undefined;
    switch (arg) {
        .Str => |s| {
            if (spec.kind == .Debug) {
                raw = quoteStr(allocator, s) catch return FormatError.OutOfMemory;
            } else {
                const sliced = if (p := spec.precision) (if (p < s.len) s[0..p] else s) else s;
                raw = unsafe { allocator.dupe(u8, sliced) } catch return FormatError.OutOfMemory;
            }
        },
        .Bool => |b| {
            raw = unsafe { allocator.dupe(u8, boolToStr(b)) } catch return FormatError.OutOfMemory;
        },
        .Char => |cp| {
            if (spec.kind == .Debug) {
                raw = escapeDebugChar(allocator, cp) catch return FormatError.OutOfMemory;
            } else {
                let tmp: [4]u8 = undefined;
                const n = encodeUtf8Char(cp, &tmp) catch 0;
                raw = unsafe { allocator.dupe(u8, tmp[0..n]) } catch return FormatError.OutOfMemory;
            }
        },
        .Signed => |v| {
            raw = try formatInteger(allocator, v, false, spec);
        },
        .Unsigned => |v| {
            raw = try formatUnsigned(allocator, v, spec);
        },
        .Float => |fv| {
            raw = std.fmt.allocPrint(allocator, "{d}", .{fv}) catch return FormatError.OutOfMemory;
        },
    }
    defer { unsafe { allocator.free(raw); } }
    return applyPadding(allocator, raw, spec);
}

fn formatInteger(allocator: std.mem.Allocator, val: i128, _unused: bool, spec: FormatSpec): FormatError![]u8 {
    * = _unused;
    const radix: u8 = switch (spec.kind) {
        .LowerHex, .UpperHex => 16,
        .Binary => 2,
        .Octal => 8,
        else => 10,
    };
    const upper = spec.kind == .UpperHex;
    const body = intToStrRadix(allocator, val, radix, upper) catch return FormatError.OutOfMemory;
    defer { unsafe { allocator.free(body); } }

    let prefix: []const u8 = "";
    if (spec.alternate) {
        prefix = switch (spec.kind) {
            .LowerHex => "0x",
            .UpperHex => "0X",
            .Binary => "0b",
            .Octal => "0o",
            else => "",
        };
    }
    const sign: []const u8 = if (spec.sign_plus and val >= 0) "+" else "";
    return std.fmt.allocPrint(allocator, "{s}{s}{s}", .{ sign, prefix, body }) catch return FormatError.OutOfMemory;
}

fn formatUnsigned(allocator: std.mem.Allocator, val: u128, spec: FormatSpec): FormatError![]u8 {
    const radix: u8 = switch (spec.kind) {
        .LowerHex, .UpperHex => 16,
        .Binary => 2,
        .Octal => 8,
        else => 10,
    };
    const upper = spec.kind == .UpperHex;
    const body = uintToStrRadix(allocator, val, radix, upper) catch return FormatError.OutOfMemory;
    defer { unsafe { allocator.free(body); } }

    let prefix: []const u8 = "";
    if (spec.alternate) {
        prefix = switch (spec.kind) {
            .LowerHex => "0x",
            .UpperHex => "0X",
            .Binary => "0b",
            .Octal => "0o",
            else => "",
        };
    }
    const sign: []const u8 = if (spec.sign_plus) "+" else "";
    return std.fmt.allocPrint(allocator, "{s}{s}{s}", .{ sign, prefix, body }) catch return FormatError.OutOfMemory;
}

fn applyPadding(allocator: std.mem.Allocator, text: []const u8, spec: FormatSpec): FormatError![]u8 {
    const target_w = spec.width orelse return unsafe { allocator.dupe(u8, text) } catch return FormatError.OutOfMemory;
    if (text.len >= target_w) return unsafe { allocator.dupe(u8, text) } catch return FormatError.OutOfMemory;

    const pad = target_w - text.len;
    let out = unsafe { allocator.alloc(u8, target_w) } catch return FormatError.OutOfMemory;
    const mode = if (spec.align_mode == .None) AlignMode.Left else spec.align_mode;
    switch (mode) {
        .Left, .None => {
            @memcpy(out[0..text.len], text);
            @memset(out[text.len..], spec.fill);
        },
        .Right => {
            @memset(out[0..pad], spec.fill);
            @memcpy(out[pad..], text);
        },
        .Center => {
            const left = pad / 2;
            const right = pad - left;
            @memset(out[0..left], spec.fill);
            @memcpy(out[left .. left + text.len], text);
            @memset(out[left + text.len .. left + text.len + right], spec.fill);
        },
    }
    return out;
}

/// Escapes a string using Rust `str::escape_debug` rules (without surrounding quotes).
pub fn escapeDebug(allocator: std.mem.Allocator, s: []const u8): ([]u8)! {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    let i: usize = 0;
    while (i < s.len) {
        const decoded = decodeUtf8Char(s[i..]) catch {
            let tmp: [8]u8 = undefined;
            const esc = std.fmt.bufPrint(&tmp, "\\x{x:0>2}", .{s[i]}) catch "\\x00";
            try out.appendSlice(allocator, esc);
            i += 1;
            continue;
        };
        try appendEscapedScalar(allocator, &out, decoded.codepoint, false);
        i += decoded.byte_len;
    }
    return out.toOwnedSlice(allocator);
}

/// Wraps `s` in double quotes and escapes special/non-printable characters.
pub fn quoteStr(allocator: std.mem.Allocator, s: []const u8): ([]u8)! {
    const inner = try escapeDebug(allocator, s);
    defer { unsafe { allocator.free(inner); } }
    let out = try unsafe { allocator.alloc(u8, inner.len + 2) };
    out[0] = '"';
    @memcpy(out[1 .. 1 + inner.len], inner);
    out[inner.len + 1] = '"';
    return out;
}

/// Formats a single Unicode scalar as a Rust debug char literal (e.g. `'a'`, `'\n'`, `'\u{1f600}'`).
pub fn escapeDebugChar(allocator: std.mem.Allocator, cp: u21): ([]u8)! {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    try out.append(allocator, '\'');
    try appendEscapedScalar(allocator, &out, cp, true);
    try out.append(allocator, '\'');
    return out.toOwnedSlice(allocator);
}

fn appendEscapedScalar(allocator: std.mem.Allocator, out: *std.ArrayList(u8), cp: u21, is_char_lit: bool): (void)! {
    switch (cp) {
        '\t' => try out.appendSlice(allocator, "\\t"),
        '\r' => try out.appendSlice(allocator, "\\r"),
        '\n' => try out.appendSlice(allocator, "\\n"),
        '\\' => try out.appendSlice(allocator, "\\\\"),
        '\'' => try out.appendSlice(allocator, if (is_char_lit) "\\'" else "'"),
        '"' => try out.appendSlice(allocator, if (!is_char_lit) "\\\"" else "\""),
        0 => try out.appendSlice(allocator, "\\0"),
        else => {
            if (isPrintable(cp)) {
                let tmp: [4]u8 = undefined;
                const n = encodeUtf8Char(cp, &tmp) catch 0;
                try out.appendSlice(allocator, tmp[0..n]);
            } else {
                let tmp: [16]u8 = undefined;
                const esc = std.fmt.bufPrint(&tmp, "\\u{{{x}}}", .{cp}) catch "\\u{0}";
                try out.appendSlice(allocator, esc);
            }
        },
    }
}
