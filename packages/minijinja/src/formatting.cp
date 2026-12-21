// Value formatting, auto-escaping dispatch, pretty-printing, and Python `%`-style
// string formatting for MiniJinja.
// Ported from `minijinja@3.1.0/src/formatting.rs` and `minijinja@3.1.0/src/output.rs`.

const std = @import("std");
import { OwnedBytes } from "cap:col";

import { isDigit } from "cap:ascii";
import { MjError, ErrorKind, Result } from "./error.cp";
import { AutoEscape, AutoEscapeKind, UndefinedBehavior, writeHtmlEscaped, writeJsonString } from "./utils.cp";
import { Output } from "./output.cp";
import { Value, ValueKind, NumberKind } from "./value/value_core.cp";
import { appendSimpleString, appendReprString } from "./value/value_ops.cp";
import { writeValueJson, JsonSerializeOptions } from "./value/value_serde.cp";

/// Formats a `Value` directly to `out`, respecting `auto_escape` and `undef_behavior`.
/// Returns an `MjError` if `UndefinedBehavior` forbids emitting undefined values or on write failure.
pub fn writeFormattedValue(
    alloc: std.mem.Allocator,
    out: *Output,
    val: Value,
    auto_escape: AutoEscape,
    undef_behavior: UndefinedBehavior,
): MjError? {
    if (out.isDiscarding()) return null;

    switch (val.kind_val) {
        .Undefined => {
            if (!undef_behavior.allowsEmit()) {
                return MjError.undefinedError("cannot render undefined value");
            }
            return null;
        },
        .None => {
            if (auto_escape.kind == AutoEscapeKind.Json) {
                out.writeStr("null") catch return MjError.new(ErrorKind.WriteFailure, "failed to write none");
            } else {
                out.writeStr("none") catch return MjError.new(ErrorKind.WriteFailure, "failed to write none");
            }
            return null;
        },
        .Bool => {
            out.writeBool(val.bool_val) catch return MjError.new(ErrorKind.WriteFailure, "failed to write bool");
            return null;
        },
        .Number => {
            switch (val.num_kind) {
                .I64 => out.writeI64(val.i64_val) catch return MjError.new(ErrorKind.WriteFailure, "failed to write i64"),
                .U64 => out.writeU64(val.u64_val) catch return MjError.new(ErrorKind.WriteFailure, "failed to write u64"),
                .F64 => {
                    if (auto_escape.kind == AutoEscapeKind.Json && (std.math.isNan(val.f64_val) || std.math.isInf(val.f64_val))) {
                        out.writeStr("null") catch return MjError.new(ErrorKind.WriteFailure, "failed to write float");
                    } else {
                        out.writeF64(val.f64_val) catch return MjError.new(ErrorKind.WriteFailure, "failed to write float");
                    }
                },
            }
            return null;
        },
        .String => {
            if (val.isSafe() || auto_escape.kind == AutoEscapeKind.None) {
                out.writeStr(val.str_val) catch return MjError.new(ErrorKind.WriteFailure, "failed to write string");
                return null;
            }
            if (auto_escape.kind == AutoEscapeKind.Html) {
                let tmp: std.ArrayListUnmanaged(u8) = .empty;
                defer tmp.deinit(alloc);
                writeHtmlEscaped(alloc, *tmp, val.str_val) catch return MjError.new(ErrorKind.WriteFailure, "out of memory");
                out.writeStr(tmp.items) catch return MjError.new(ErrorKind.WriteFailure, "failed to write escaped html");
                return null;
            }
            if (auto_escape.kind == AutoEscapeKind.Json) {
                let tmp: std.ArrayListUnmanaged(u8) = .empty;
                defer tmp.deinit(alloc);
                writeJsonString(alloc, *tmp, val.str_val, false) catch return MjError.new(ErrorKind.WriteFailure, "out of memory");
                out.writeStr(tmp.items) catch return MjError.new(ErrorKind.WriteFailure, "failed to write escaped json");
                return null;
            }
            out.writeStr(val.str_val) catch return MjError.new(ErrorKind.WriteFailure, "failed to write string");
            return null;
        },
        .Bytes => {
            out.writeStr(val.str_val) catch return MjError.new(ErrorKind.WriteFailure, "failed to write bytes");
            return null;
        },
        .Seq, .Map => {
            let tmp: std.ArrayListUnmanaged(u8) = .empty;
            defer tmp.deinit(alloc);
            if (auto_escape.kind == AutoEscapeKind.Json) {
                writeValueJson(alloc, *tmp, val, JsonSerializeOptions{
                    indent_spaces: 0,
                    html_safe: false,
                    compact: true,
                }, 0) catch return MjError.new(ErrorKind.WriteFailure, "failed to serialize json");
                out.writeStr(tmp.items) catch return MjError.new(ErrorKind.WriteFailure, "failed to write json");
                return null;
            }
            appendSimpleString(alloc, *tmp, val) catch return MjError.new(ErrorKind.WriteFailure, "failed to format container");
            if (auto_escape.kind == AutoEscapeKind.Html) {
                let esc: std.ArrayListUnmanaged(u8) = .empty;
                defer esc.deinit(alloc);
                writeHtmlEscaped(alloc, *esc, tmp.items) catch return MjError.new(ErrorKind.WriteFailure, "out of memory");
                out.writeStr(esc.items) catch return MjError.new(ErrorKind.WriteFailure, "failed to write escaped container");
            } else {
                out.writeStr(tmp.items) catch return MjError.new(ErrorKind.WriteFailure, "failed to write container");
            }
            return null;
        },
        .Object => {
            let tmp: std.ArrayListUnmanaged(u8) = .empty;
            defer tmp.deinit(alloc);
            appendSimpleString(alloc, *tmp, val) catch return MjError.new(ErrorKind.WriteFailure, "failed to format object");
            if (auto_escape.kind == AutoEscapeKind.Html) {
                let esc: std.ArrayListUnmanaged(u8) = .empty;
                defer esc.deinit(alloc);
                writeHtmlEscaped(alloc, *esc, tmp.items) catch return MjError.new(ErrorKind.WriteFailure, "out of memory");
                out.writeStr(esc.items) catch return MjError.new(ErrorKind.WriteFailure, "failed to write object");
            } else {
                out.writeStr(tmp.items) catch return MjError.new(ErrorKind.WriteFailure, "failed to write object");
            }
            return null;
        },
    }
}

/// Formats a `Value` with pretty multi-line indentation (used by the `pprint` filter and `debug()`).
pub fn pprintValueAlloc(alloc: std.mem.Allocator, val: Value): ([]u8)! {
    let out = OwnedBytes.init(alloc);
    writePrettyValue(alloc, *out, val, 0)?;
    return out.toOwnedSlice();
}

fn writePrettyValue(
    alloc: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    val: Value,
    depth: usize,
)! {
    switch (val.kind_val) {
        .Seq => {
            const items_opt = val.asSeqSlice();
            if (items_opt == null || items_opt.?.len == 0) {
                out.appendSlice(alloc, "[]")?;
                return;
            }
            const items = items_opt.?;
            out.appendSlice(alloc, "[\n")?;
            let i: usize = 0;
            while (i < items.len) : (i += 1) {
                writeIndentSpaces(alloc, out, (depth + 1) * 4)?;
                writePrettyValue(alloc, out, items[i], depth + 1)?;
                if (i + 1 < items.len) out.append(alloc, ',')?;
                out.append(alloc, '\n')?;
            }
            writeIndentSpaces(alloc, out, depth * 4)?;
            out.append(alloc, ']')?;
        },
        .Map => {
            const entries_opt = val.asMapEntries();
            if (entries_opt == null || entries_opt.?.len == 0) {
                out.appendSlice(alloc, "{}")?;
                return;
            }
            const entries = entries_opt.?;
            out.appendSlice(alloc, "{\n")?;
            let i: usize = 0;
            while (i < entries.len) : (i += 1) {
                writeIndentSpaces(alloc, out, (depth + 1) * 4)?;
                appendReprString(alloc, out, entries[i].key)?;
                out.appendSlice(alloc, ": ")?;
                writePrettyValue(alloc, out, entries[i].val, depth + 1)?;
                if (i + 1 < entries.len) out.append(alloc, ',')?;
                out.append(alloc, '\n')?;
            }
            writeIndentSpaces(alloc, out, depth * 4)?;
            out.append(alloc, '}')?;
        },
        else => appendReprString(alloc, out, val)?,
    }
}

fn writeIndentSpaces(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), count: usize)! {
    let i: usize = 0;
    while (i < count) : (i += 1) {
        out.append(alloc, ' ')?;
    }
}

/// Format specifier parsed from a Python/Jinja2 `%`-style format string.
pub struct PrintfSpec {
    left_align: bool = false,
    plus_sign: bool = false,
    space_sign: bool = false,
    zero_pad: bool = false,
    alt_form: bool = false,
    width: usize? = null,
    precision: usize? = null,
    conversion: u8 = 's',
}

/// Applies Python/Jinja2 `%`-style string formatting (`"{{ 'Hello %s, %d' | format('world', 42) }}"`).
pub fn formatPrintfAlloc(
    alloc: std.mem.Allocator,
    fmt_str: []const u8,
    args: []const Value,
): Result([]u8) {
    let out = OwnedBytes.init(alloc);
    let arg_idx: usize = 0;
    let i: usize = 0;

    while (i < fmt_str.len) {
        if (fmt_str[i] != '%') {
            out.appendByte(fmt_str[i]) catch {
                out.deinit();
                return Result([]u8){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
            };
            i += 1;
            continue;
        }
        i += 1;
        if (i >= fmt_str.len) {
            out.deinit();
            return Result([]u8){ .Err = MjError.invalidOperation("incomplete format specifier at end of string") };
        }
        if (fmt_str[i] == '%') {
            out.appendByte('%') catch {
                out.deinit();
                return Result([]u8){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
            };
            i += 1;
            continue;
        }

        let spec = PrintfSpec{};
        // Parse flags
        while (i < fmt_str.len) {
            switch (fmt_str[i]) {
                '-' => spec.left_align = true,
                '+' => spec.plus_sign = true,
                ' ' => spec.space_sign = true,
                '0' => spec.zero_pad = true,
                '#' => spec.alt_form = true,
                else => break,
            }
            i += 1;
        }
        // Parse width
        if (i < fmt_str.len && isDigit(fmt_str[i])) {
            let w: usize = 0;
            while (i < fmt_str.len && isDigit(fmt_str[i])) : (i += 1) {
                w = w * 10 + usize(fmt_str[i] - '0');
            }
            spec.width = w;
        }
        // Parse precision
        if (i < fmt_str.len && fmt_str[i] == '.') {
            i += 1;
            let p: usize = 0;
            while (i < fmt_str.len && isDigit(fmt_str[i])) : (i += 1) {
                p = p * 10 + usize(fmt_str[i] - '0');
            }
            spec.precision = p;
        }
        if (i >= fmt_str.len) {
            out.deinit();
            return Result([]u8){ .Err = MjError.invalidOperation("incomplete format specifier") };
        }
        spec.conversion = fmt_str[i];
        i += 1;

        if (arg_idx >= args.len) {
            out.deinit();
            return Result([]u8){ .Err = MjError.missingArgument("not enough arguments for format string") };
        }
        const val = args[arg_idx];
        arg_idx += 1;

        const fmt_err = appendPrintfArg(alloc, *out, spec, val);
        if (e := fmt_err) {
            out.deinit();
            return Result([]u8){ .Err = e };
        }
    }

    const owned = out.toOwnedSlice() catch {
        out.deinit();
        return Result([]u8){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
    };
    return Result([]u8){ .Ok = owned };
}

fn appendPrintfArg(
    alloc: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    spec: PrintfSpec,
    val: Value,
): MjError? {
    let raw: std.ArrayListUnmanaged(u8) = .empty;
    defer raw.deinit(alloc);

    switch (spec.conversion) {
        's' => {
            appendSimpleString(alloc, *raw, val) catch return MjError.new(ErrorKind.InternalError, "out of memory");
            if (prec := spec.precision) {
                if (raw.items.len > prec) {
                    raw.shrinkRetainingCapacity(prec);
                }
            }
        },
        'r' => {
            appendReprString(alloc, *raw, val) catch return MjError.new(ErrorKind.InternalError, "out of memory");
        },
        'd', 'i', 'u' => {
            const n = val.asI64() ?? {
                if (f := val.asF64()) {
                    const trunc: i64 = @intFromFloat(f);
                    appendSignedInt(alloc, *raw, trunc, spec) catch return MjError.new(ErrorKind.InternalError, "out of memory");
                    return applyPadding(alloc, out, raw.items, spec);
                }
                return MjError.invalidOperation("%d format requires a number");
            };
            appendSignedInt(alloc, *raw, n, spec) catch return MjError.new(ErrorKind.InternalError, "out of memory");
        },
        'x', 'X' => {
            const n = val.asI64() ?? return MjError.invalidOperation("%x format requires an integer");
            const neg = n < 0;
            const mag: u64 = if (neg) ((-n) as u64) else (n as u64);
            if (neg) {
                raw.append(alloc, '-') catch return MjError.new(ErrorKind.InternalError, "out of memory");
            } else if (spec.plus_sign) {
                raw.append(alloc, '+') catch return MjError.new(ErrorKind.InternalError, "out of memory");
            }
            if (spec.alt_form) {
                raw.appendSlice(alloc, if (spec.conversion == 'X') "0X" else "0x") catch return MjError.new(ErrorKind.InternalError, "out of memory");
            }
            const hex_s = if (spec.conversion == 'X')
                std.fmt.allocPrint(alloc, "{X}", .{mag}) catch return MjError.new(ErrorKind.InternalError, "out of memory")
            else
                std.fmt.allocPrint(alloc, "{x}", .{mag}) catch return MjError.new(ErrorKind.InternalError, "out of memory");
            defer { unsafe { alloc.free(hex_s); } }
            raw.appendSlice(alloc, hex_s) catch return MjError.new(ErrorKind.InternalError, "out of memory");
        },
        'o' => {
            const n = val.asI64() ?? return MjError.invalidOperation("%o format requires an integer");
            const mag: u64 = if (n < 0) ((-n) as u64) else (n as u64);
            if (n < 0) raw.append(alloc, '-') catch return MjError.new(ErrorKind.InternalError, "out of memory");
            if (spec.alt_form) raw.appendSlice(alloc, "0o") catch return MjError.new(ErrorKind.InternalError, "out of memory");
            const oct_s = std.fmt.allocPrint(alloc, "{o}", .{mag}) catch return MjError.new(ErrorKind.InternalError, "out of memory");
            defer { unsafe { alloc.free(oct_s); } }
            raw.appendSlice(alloc, oct_s) catch return MjError.new(ErrorKind.InternalError, "out of memory");
        },
        'f', 'F', 'g', 'G' => {
            const f = val.asF64() ?? return MjError.invalidOperation("%f format requires a number");
            const prec = spec.precision ?? 6;
            appendFloatFixed(alloc, *raw, f, prec, spec) catch return MjError.new(ErrorKind.InternalError, "out of memory");
        },
        'e', 'E' => {
            const f = val.asF64() ?? return MjError.invalidOperation("%e format requires a number");
            const s = std.fmt.allocPrint(alloc, "{e}", .{f}) catch return MjError.new(ErrorKind.InternalError, "out of memory");
            defer { unsafe { alloc.free(s); } }
            raw.appendSlice(alloc, s) catch return MjError.new(ErrorKind.InternalError, "out of memory");
        },
        else => return MjError.invalidOperation("unsupported format conversion character"),
    }

    return applyPadding(alloc, out, raw.items, spec);
}

fn appendSignedInt(
    alloc: std.mem.Allocator,
    raw: *std.ArrayListUnmanaged(u8),
    n: i64,
    spec: PrintfSpec,
)! {
    if (n >= 0) {
        if (spec.plus_sign) {
            raw.append(alloc, '+')?;
        } else if (spec.space_sign) {
            raw.append(alloc, ' ')?;
        }
    }
    const s = std.fmt.allocPrint(alloc, "{d}", .{n})?;
    defer { unsafe { alloc.free(s); } }
    raw.appendSlice(alloc, s)?;
}

/// Formats `f` with `prec` decimal digits into `raw`.
pub fn appendFloatFixed(
    alloc: std.mem.Allocator,
    raw: *std.ArrayListUnmanaged(u8),
    f: f64,
    prec: usize,
    spec: PrintfSpec,
)! {
    if (std.math.isNan(f)) {
        raw.appendSlice(alloc, "nan")?;
        return;
    }
    if (std.math.isInf(f)) {
        if (f < 0.0) raw.append(alloc, '-')?;
        raw.appendSlice(alloc, "inf")?;
        return;
    }
    let val = f;
    if (val < 0.0) {
        raw.append(alloc, '-')?;
        val = -val;
    } else if (spec.plus_sign) {
        raw.append(alloc, '+')?;
    } else if (spec.space_sign) {
        raw.append(alloc, ' ')?;
    }

    const clamped_prec = if (prec > 15) 15 else prec;
    let scale: f64 = 1.0;
    let p: usize = 0;
    while (p < clamped_prec) : (p += 1) {
        scale *= 10.0;
    }
    const scaled: u64 = @intFromFloat(@round(val * scale));
    const scale_u64: u64 = @intFromFloat(scale);
    const int_part = scaled / scale_u64;
    const frac_part = scaled % scale_u64;

    const int_s = std.fmt.allocPrint(alloc, "{d}", .{int_part})?;
    defer { unsafe { alloc.free(int_s); } }
    raw.appendSlice(alloc, int_s)?;

    if (clamped_prec > 0) {
        raw.append(alloc, '.')?;
        let digits: [16]u8 = undefined;
        let rem = frac_part;
        let k = clamped_prec;
        while (k > 0) {
            k -= 1;
            digits[k] = '0' + ((rem % 10) as u8);
            rem /= 10;
        }
        raw.appendSlice(alloc, digits[0..clamped_prec])?;
    }
}

fn applyPadding(
    alloc: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    content: []const u8,
    spec: PrintfSpec,
): MjError? {
    const width = spec.width ?? 0;
    if (content.len >= width) {
        out.appendSlice(alloc, content) catch return MjError.new(ErrorKind.InternalError, "out of memory");
        return null;
    }
    const pad_len = width - content.len;
    if (spec.left_align) {
        out.appendSlice(alloc, content) catch return MjError.new(ErrorKind.InternalError, "out of memory");
        let i: usize = 0;
        while (i < pad_len) : (i += 1) {
            out.append(alloc, ' ') catch return MjError.new(ErrorKind.InternalError, "out of memory");
        }
    } else if (spec.zero_pad && content.len > 0 && (content[0] == '-' || content[0] == '+' || content[0] == ' ')) {
        out.append(alloc, content[0]) catch return MjError.new(ErrorKind.InternalError, "out of memory");
        let i: usize = 0;
        while (i < pad_len) : (i += 1) {
            out.append(alloc, '0') catch return MjError.new(ErrorKind.InternalError, "out of memory");
        }
        out.appendSlice(alloc, content[1..]) catch return MjError.new(ErrorKind.InternalError, "out of memory");
    } else {
        const pad_ch: u8 = if (spec.zero_pad) '0' else ' ';
        let i: usize = 0;
        while (i < pad_len) : (i += 1) {
            out.append(alloc, pad_ch) catch return MjError.new(ErrorKind.InternalError, "out of memory");
        }
        out.appendSlice(alloc, content) catch return MjError.new(ErrorKind.InternalError, "out of memory");
    }
    return null;
}
