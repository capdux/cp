// Extended formatting engine: Python brace-style `str.format()` (`{0}`, `{name}`,
// `{:.2f}`, `{:>10}`, `{:^10}`, `{:08x}`, `{:,}`), human-readable number formatting
// (ordinals, compact K/M/B, SI/IEC byte sizes, durations), and alignment utilities.
// Complements `minijinja@3.1.0/src/formatting.rs`.

const std = @import("std");
import { bytesEq } from "cap:bin";
import { isDigit, isAlpha } from "cap:ascii";
import { MjError, ErrorKind, Result } from "./error.cp";
import { Value, ValueKind } from "./value/value_core.cp";
import { appendSimpleString, appendReprString } from "./value/value_ops.cp";
import { PrintfSpec, appendFloatFixed } from "./formatting.cp";

/// Alignment mode in a brace format specifier (`<`, `>`, `^`, `=`).
pub enum FormatAlign {
    Default,
    Left,
    Right,
    Center,
    SignAware,
}

/// Sign policy in a brace format specifier (`+`, `-`, ` `).
pub enum FormatSign {
    MinusOnly,
    Always,
    SpaceForPos,
}

/// Parsed Python/Rust-style brace format specification (`[[fill]align][sign][#][0][width][,][.prec][type]`).
pub struct BraceFormatSpec {
    fill: u8 = ' ',
    align: FormatAlign = FormatAlign.Default,
    sign: FormatSign = FormatSign.MinusOnly,
    alt_form: bool = false,
    zero_pad: bool = false,
    width: usize = 0,
    grouping_comma: bool = false,
    precision: usize? = null,
    conv_type: u8 = 0,

    /// Parses a format spec string (the part after `:` inside `{...}`).
    pub static fn parse(spec: []const u8): Result(BraceFormatSpec) {
        let out = BraceFormatSpec{};
        let i: usize = 0;

        // Optional [fill]align
        if (spec.len >= 2 && isAlignByte(spec[1])) {
            out.fill = spec[0];
            out.align = parseAlignByte(spec[1]);
            i = 2;
        } else if (spec.len >= 1 && isAlignByte(spec[0])) {
            out.align = parseAlignByte(spec[0]);
            i = 1;
        }

        // Optional sign
        if (i < spec.len) {
            if (spec[i] == '+') {
                out.sign = FormatSign.Always;
                i += 1;
            } else if (spec[i] == '-') {
                out.sign = FormatSign.MinusOnly;
                i += 1;
            } else if (spec[i] == ' ') {
                out.sign = FormatSign.SpaceForPos;
                i += 1;
            }
        }

        // Optional '#'
        if (i < spec.len && spec[i] == '#') {
            out.alt_form = true;
            i += 1;
        }

        // Optional '0'
        if (i < spec.len && spec[i] == '0') {
            out.zero_pad = true;
            if (out.align == FormatAlign.Default) {
                out.fill = '0';
                out.align = FormatAlign.SignAware;
            }
            i += 1;
        }

        // Optional width
        while (i < spec.len && isDigit(spec[i])) : (i += 1) {
            out.width = out.width * 10 + usize(spec[i] - '0');
        }

        // Optional thousands separator ','
        if (i < spec.len && spec[i] == ',') {
            out.grouping_comma = true;
            i += 1;
        }

        // Optional precision '.N'
        if (i < spec.len && spec[i] == '.') {
            i += 1;
            let p: usize = 0;
            if (i >= spec.len || !isDigit(spec[i])) {
                return Result(BraceFormatSpec){ .Err = MjError.invalidOperation("expected precision digits after '.'") };
            }
            while (i < spec.len && isDigit(spec[i])) : (i += 1) {
                p = p * 10 + usize(spec[i] - '0');
            }
            out.precision = p;
        }

        // Optional conversion type
        if (i < spec.len) {
            out.conv_type = spec[i];
            i += 1;
        }

        if (i != spec.len) {
            return Result(BraceFormatSpec){ .Err = MjError.invalidOperation("invalid trailing characters in format spec") };
        }
        return Result(BraceFormatSpec){ .Ok = out };
    }
}

fn isAlignByte(b: u8): bool {
    return b == '<' || b == '>' || b == '^' || b == '=';
}

fn parseAlignByte(b: u8): FormatAlign {
    switch (b) {
        '<' => return FormatAlign.Left,
        '>' => return FormatAlign.Right,
        '^' => return FormatAlign.Center,
        '=' => return FormatAlign.SignAware,
        else => return FormatAlign.Default,
    }
}

/// Formats a brace-style template string (`"Hello {0}, score={score:.2f}"`) using positional
/// `args` and optional named `kwargs_map`.
pub fn formatBraceAlloc(
    alloc: std.mem.Allocator,
    pattern: []const u8,
    args: []const Value,
    kwargs_map: Value?,
): Result([]u8) {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    let auto_idx: usize = 0;
    let i: usize = 0;

    while (i < pattern.len) {
        if (pattern[i] == '{') {
            if (i + 1 < pattern.len && pattern[i + 1] == '{') {
                out.append(alloc, '{') catch {
                    out.deinit(alloc);
                    return Result([]u8){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                };
                i += 2;
                continue;
            }
            const start = i + 1;
            let end = start;
            while (end < pattern.len && pattern[end] != '}') : (end += 1) {}
            if (end >= pattern.len) {
                out.deinit(alloc);
                return Result([]u8){ .Err = MjError.invalidOperation("unclosed '{' in format string") };
            }
            const field = pattern[start..end];
            i = end + 1;

            // Split field into `name` and optional `:spec`
            let field_name = field;
            let spec_str: []const u8 = "";
            let c: usize = 0;
            while (c < field.len) : (c += 1) {
                if (field[c] == ':') {
                    field_name = field[0..c];
                    spec_str = field[c + 1 ..];
                    break;
                }
            }

            // Resolve value from positional args or kwargs_map
            let target_val: Value? = null;
            if (field_name.len == 0) {
                if (auto_idx >= args.len) {
                    out.deinit(alloc);
                    return Result([]u8){ .Err = MjError.missingArgument("not enough positional arguments for format") };
                }
                target_val = args[auto_idx];
                auto_idx += 1;
            } else if (isAllDigits(field_name)) {
                const idx = std.fmt.parseInt(usize, field_name, 10) catch {
                    out.deinit(alloc);
                    return Result([]u8){ .Err = MjError.invalidOperation("invalid positional index in format") };
                };
                if (idx >= args.len) {
                    out.deinit(alloc);
                    return Result([]u8){ .Err = MjError.missingArgument("positional format index out of range") };
                }
                target_val = args[idx];
            } else if (kw := kwargs_map) {
                if (kw.map_ptr != null) {
                    unsafe {
                        target_val = kw.map_ptr.?.getStr(field_name);
                    }
                }
            }

            if (target_val == null) {
                out.deinit(alloc);
                return Result([]u8){ .Err = MjError.missingArgument("missing named format argument") };
            }

            const spec_res = BraceFormatSpec.parse(spec_str);
            if (spec_res.isErr()) {
                out.deinit(alloc);
                return Result([]u8){ .Err = spec_res.unwrapErr() };
            }
            if (ferr := formatSingleBraceValue(alloc, *out, target_val.?, spec_res.unwrap())) {
                out.deinit(alloc);
                return Result([]u8){ .Err = ferr };
            }
            continue;
        }
        if (pattern[i] == '}') {
            if (i + 1 < pattern.len && pattern[i + 1] == '}') {
                out.append(alloc, '}') catch {
                    out.deinit(alloc);
                    return Result([]u8){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                };
                i += 2;
                continue;
            }
            out.deinit(alloc);
            return Result([]u8){ .Err = MjError.invalidOperation("unmatched '}' in format string") };
        }
        out.append(alloc, pattern[i]) catch {
            out.deinit(alloc);
            return Result([]u8){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
        };
        i += 1;
    }

    const owned = out.toOwnedSlice(alloc) catch {
        out.deinit(alloc);
        return Result([]u8){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
    };
    return Result([]u8){ .Ok = owned };
}

fn isAllDigits(s: []const u8): bool {
    if (s.len == 0) return false;
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        if (!isDigit(s[i])) return false;
    }
    return true;
}

fn formatSingleBraceValue(
    alloc: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    val: Value,
    spec: BraceFormatSpec,
): MjError? {
    let raw: std.ArrayListUnmanaged(u8) = .empty;
    defer raw.deinit(alloc);

    const is_num = val.isNumber();
    switch (spec.conv_type) {
        0, 's' => {
            appendSimpleString(alloc, *raw, val) catch return MjError.new(ErrorKind.InternalError, "out of memory");
            if (prec := spec.precision) {
                if (raw.items.len > prec) raw.shrinkRetainingCapacity(prec);
            }
        },
        'd' => {
            const n = val.asI64() ?? return MjError.invalidOperation("format 'd' requires integer");
            const s = formatIntWithCommas(alloc, n, spec.grouping_comma, spec.sign) catch return MjError.new(ErrorKind.InternalError, "out of memory");
            defer alloc.free(s);
            raw.appendSlice(alloc, s) catch return MjError.new(ErrorKind.InternalError, "out of memory");
        },
        'x', 'X' => {
            const n = val.asI64() ?? return MjError.invalidOperation("format 'x' requires integer");
            const mag: u64 = if (n < 0) ((-n) as u64) else (n as u64);
            if (n < 0) raw.append(alloc, '-') catch return MjError.new(ErrorKind.InternalError, "out of memory");
            if (spec.alt_form) {
                raw.appendSlice(alloc, if (spec.conv_type == 'X') "0X" else "0x") catch return MjError.new(ErrorKind.InternalError, "out of memory");
            }
            const s = if (spec.conv_type == 'X')
                std.fmt.allocPrint(alloc, "{X}", .{mag}) catch return MjError.new(ErrorKind.InternalError, "out of memory")
            else
                std.fmt.allocPrint(alloc, "{x}", .{mag}) catch return MjError.new(ErrorKind.InternalError, "out of memory");
            defer alloc.free(s);
            raw.appendSlice(alloc, s) catch return MjError.new(ErrorKind.InternalError, "out of memory");
        },
        'b' => {
            const n = val.asI64() ?? return MjError.invalidOperation("format 'b' requires integer");
            const mag: u64 = if (n < 0) ((-n) as u64) else (n as u64);
            if (n < 0) raw.append(alloc, '-') catch return MjError.new(ErrorKind.InternalError, "out of memory");
            if (spec.alt_form) raw.appendSlice(alloc, "0b") catch return MjError.new(ErrorKind.InternalError, "out of memory");
            const s = std.fmt.allocPrint(alloc, "{b}", .{mag}) catch return MjError.new(ErrorKind.InternalError, "out of memory");
            defer alloc.free(s);
            raw.appendSlice(alloc, s) catch return MjError.new(ErrorKind.InternalError, "out of memory");
        },
        'f', 'F' => {
            const f = val.asF64() ?? return MjError.invalidOperation("format 'f' requires number");
            const pspec = PrintfSpec{
                plus_sign: spec.sign == FormatSign.Always,
                space_sign: spec.sign == FormatSign.SpaceForPos,
            };
            appendFloatFixed(alloc, *raw, f, spec.precision ?? 6, pspec) catch return MjError.new(ErrorKind.InternalError, "out of memory");
        },
        '%' => {
            const f = val.asF64() ?? return MjError.invalidOperation("format '%' requires number");
            const pspec = PrintfSpec{
                plus_sign: spec.sign == FormatSign.Always,
                space_sign: spec.sign == FormatSign.SpaceForPos,
            };
            appendFloatFixed(alloc, *raw, f * 100.0, spec.precision ?? 6, pspec) catch return MjError.new(ErrorKind.InternalError, "out of memory");
            raw.append(alloc, '%') catch return MjError.new(ErrorKind.InternalError, "out of memory");
        },
        else => return MjError.invalidOperation("unsupported brace format conversion type"),
    }

    if (raw.items.len >= spec.width) {
        out.appendSlice(alloc, raw.items) catch return MjError.new(ErrorKind.InternalError, "out of memory");
        return null;
    }
    const pad = spec.width - raw.items.len;
    const eff_align = if (spec.align == FormatAlign.Default)
        (if (is_num) FormatAlign.Right else FormatAlign.Left)
    else
        spec.align;

    switch (eff_align) {
        .Left, .Default => {
            out.appendSlice(alloc, raw.items) catch return MjError.new(ErrorKind.InternalError, "out of memory");
            appendRepeatedByte(alloc, out, spec.fill, pad) catch return MjError.new(ErrorKind.InternalError, "out of memory");
        },
        .Right => {
            appendRepeatedByte(alloc, out, spec.fill, pad) catch return MjError.new(ErrorKind.InternalError, "out of memory");
            out.appendSlice(alloc, raw.items) catch return MjError.new(ErrorKind.InternalError, "out of memory");
        },
        .Center => {
            const left = pad / 2;
            const right = pad - left;
            appendRepeatedByte(alloc, out, spec.fill, left) catch return MjError.new(ErrorKind.InternalError, "out of memory");
            out.appendSlice(alloc, raw.items) catch return MjError.new(ErrorKind.InternalError, "out of memory");
            appendRepeatedByte(alloc, out, spec.fill, right) catch return MjError.new(ErrorKind.InternalError, "out of memory");
        },
        .SignAware => {
            if (raw.items.len > 0 && (raw.items[0] == '-' || raw.items[0] == '+' || raw.items[0] == ' ')) {
                out.append(alloc, raw.items[0]) catch return MjError.new(ErrorKind.InternalError, "out of memory");
                appendRepeatedByte(alloc, out, spec.fill, pad) catch return MjError.new(ErrorKind.InternalError, "out of memory");
                out.appendSlice(alloc, raw.items[1..]) catch return MjError.new(ErrorKind.InternalError, "out of memory");
            } else {
                appendRepeatedByte(alloc, out, spec.fill, pad) catch return MjError.new(ErrorKind.InternalError, "out of memory");
                out.appendSlice(alloc, raw.items) catch return MjError.new(ErrorKind.InternalError, "out of memory");
            }
        },
    }
    return null;
}

fn appendRepeatedByte(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), b: u8, n: usize)! {
    let i: usize = 0;
    while (i < n) : (i += 1) {
        out.append(alloc, b)?;
    }
}

/// Formats a signed integer with optional `,` thousands grouping and sign prefix.
pub fn formatIntWithCommas(alloc: std.mem.Allocator, n: i64, commas: bool, sign: FormatSign): ([]u8)! {
    const neg = n < 0;
    const mag: u64 = if (neg) ((-n) as u64) else (n as u64);
    const digits = std.fmt.allocPrint(alloc, "{d}", .{mag})?;
    defer alloc.free(digits);

    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    if (neg) {
        out.append(alloc, '-')?;
    } else if (sign == FormatSign.Always) {
        out.append(alloc, '+')?;
    } else if (sign == FormatSign.SpaceForPos) {
        out.append(alloc, ' ')?;
    }

    if (!commas || digits.len <= 3) {
        out.appendSlice(alloc, digits)?;
        return out.toOwnedSlice(alloc);
    }
    let i: usize = 0;
    while (i < digits.len) : (i += 1) {
        if (i > 0 && (digits.len - i) % 3 == 0) {
            out.append(alloc, ',')?;
        }
        out.append(alloc, digits[i])?;
    }
    return out.toOwnedSlice(alloc);
}

/// Formats an integer as an English ordinal (`1` -> `"1st"`, `2` -> `"2nd"`, `11` -> `"11th"`).
pub fn formatOrdinalAlloc(alloc: std.mem.Allocator, n: i64): ([]u8)! {
    const abs_n: u64 = if (n < 0) ((-n) as u64) else (n as u64);
    const mod100 = abs_n % 100;
    const suffix: []const u8 = if (mod100 >= 11 && mod100 <= 13) "th"
        else switch (abs_n % 10) {
            1 => "st",
            2 => "nd",
            3 => "rd",
            else => "th",
        };
    return std.fmt.allocPrint(alloc, "{d}{s}", .{ n, suffix });
}

/// Formats a large number into compact notation (`1234` -> `"1.2K"`, `2500000` -> `"2.5M"`).
pub fn formatCompactNumberAlloc(alloc: std.mem.Allocator, val: f64): ([]u8)! {
    const neg = val < 0.0;
    let mag = if (neg) -val else val;
    const prefix: []const u8 = if (neg) "-" else "";
    if (mag < 1000.0) {
        const iv: i64 = @intFromFloat(@round(mag));
        return std.fmt.allocPrint(alloc, "{s}{d}", .{ prefix, iv });
    }
    const suffixes: [4][]const u8 = ["K", "M", "B", "T"];
    let idx: usize = 0;
    mag /= 1000.0;
    while (mag >= 1000.0 && idx < 3) : (idx += 1) {
        mag /= 1000.0;
    }
    const scaled: u64 = @intFromFloat(@round(mag * 10.0));
    const whole = scaled / 10;
    const frac = scaled % 10;
    if (frac == 0) {
        return std.fmt.allocPrint(alloc, "{s}{d}{s}", .{ prefix, whole, suffixes[idx] });
    }
    return std.fmt.allocPrint(alloc, "{s}{d}.{d}{s}", .{ prefix, whole, frac, suffixes[idx] });
}
