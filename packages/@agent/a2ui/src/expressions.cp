// Origin: https://github.com/a2ui-project/a2ui (Apache-2.0, commit dcc9f18) — blueprints/modules/a2ui_core.blueprint.md (a2ui.core.expressions & a2ui.core.resolution)
// Pure Safe CP Strict-RAII expression evaluator, built-in standard functions, and NodeResolver.

import std from "std";
import { OwnedStr, OwnedBytes, ManagedVec } from "cap:col";
import {
    DataModel,
    DataContext,
    DataModelError,
    StrSpan,
    resolvePointer,
    appendJsonEscapedString,
} from "./dataModel.cp";
import { SurfaceModel, StringList } from "./state.cp";

pub const EXPRESSION_MAX_DEPTH: usize = 50;

pub err ExpressionError {
    OutOfMemory,
    InvalidExpression,
    UnknownFunction,
    IndexOutsideLoop,
    InvalidArguments,
    MaxDepthExceeded,
    CycleDetected,
    MissingRoot,
    DataError,
}

fn isWs(c: u8): bool {
    return c == ' ' || c == '\t' || c == '\n' || c == '\r';
}

fn trimWs(s: string): string {
    let start: usize = 0;
    while (start < s.len && isWs(s[start])) : (start += 1) {}
    let end = s.len;
    while (end > start && isWs(s[end - 1])) : (end -= 1) {}
    return s[start..end];
}

fn skipWsPos(src: string, pos: *usize) {
    while (pos.* < src.len && isWs(src[pos.*])) {
        pos.* += 1;
    }
}

fn hexDigit(c: u8): u32? {
    if (c >= '0' && c <= '9') return (c - '0') as u32;
    if (c >= 'a' && c <= 'f') return (c - 'a' + 10) as u32;
    if (c >= 'A' && c <= 'F') return (c - 'A' + 10) as u32;
    return null;
}

fn pushUtf8(out: *OwnedStr, cp: u32): void ! ExpressionError {
    if (cp <= 0x7F) {
        out.appendByte(cp as u8) catch return ExpressionError.OutOfMemory;
    } else if (cp <= 0x7FF) {
        out.appendByte((0xC0 | (cp >> 6)) as u8) catch return ExpressionError.OutOfMemory;
        out.appendByte((0x80 | (cp & 0x3F)) as u8) catch return ExpressionError.OutOfMemory;
    } else if (cp <= 0xFFFF) {
        out.appendByte((0xE0 | (cp >> 12)) as u8) catch return ExpressionError.OutOfMemory;
        out.appendByte((0x80 | ((cp >> 6) & 0x3F)) as u8) catch return ExpressionError.OutOfMemory;
        out.appendByte((0x80 | (cp & 0x3F)) as u8) catch return ExpressionError.OutOfMemory;
    } else if (cp <= 0x10FFFF) {
        out.appendByte((0xF0 | (cp >> 18)) as u8) catch return ExpressionError.OutOfMemory;
        out.appendByte((0x80 | ((cp >> 12) & 0x3F)) as u8) catch return ExpressionError.OutOfMemory;
        out.appendByte((0x80 | ((cp >> 6) & 0x3F)) as u8) catch return ExpressionError.OutOfMemory;
        out.appendByte((0x80 | (cp & 0x3F)) as u8) catch return ExpressionError.OutOfMemory;
    } else {
        return ExpressionError.InvalidExpression;
    }
}

fn unquoteJsonString(alloc: std.mem.Allocator, raw: string): OwnedStr ! ExpressionError {
    const s = trimWs(raw);
    if (s.len < 2 || s[0] != '"' || s[s.len - 1] != '"') return ExpressionError.InvalidExpression;
    let out = OwnedStr.init(alloc);
    errdefer out.deinit();
    let i: usize = 1;
    const end = s.len - 1;
    while (i < end) {
        const c = s[i];
        if (c == '\\') {
            i += 1;
            if (i >= end) return ExpressionError.InvalidExpression;
            const esc = s[i];
            i += 1;
            if (esc == '"') {
                out.appendByte('"') catch return ExpressionError.OutOfMemory;
            } else if (esc == '\\') {
                out.appendByte('\\') catch return ExpressionError.OutOfMemory;
            } else if (esc == '/') {
                out.appendByte('/') catch return ExpressionError.OutOfMemory;
            } else if (esc == 'b') {
                out.appendByte(0x08) catch return ExpressionError.OutOfMemory;
            } else if (esc == 'f') {
                out.appendByte(0x0c) catch return ExpressionError.OutOfMemory;
            } else if (esc == 'n') {
                out.appendByte('\n') catch return ExpressionError.OutOfMemory;
            } else if (esc == 'r') {
                out.appendByte('\r') catch return ExpressionError.OutOfMemory;
            } else if (esc == 't') {
                out.appendByte('\t') catch return ExpressionError.OutOfMemory;
            } else if (esc == 'u') {
                if (i + 4 > end) return ExpressionError.InvalidExpression;
                const d0 = hexDigit(s[i]) orelse return ExpressionError.InvalidExpression;
                const d1 = hexDigit(s[i + 1]) orelse return ExpressionError.InvalidExpression;
                const d2 = hexDigit(s[i + 2]) orelse return ExpressionError.InvalidExpression;
                const d3 = hexDigit(s[i + 3]) orelse return ExpressionError.InvalidExpression;
                i += 4;
                let cp: u32 = (d0 << 12) | (d1 << 8) | (d2 << 4) | d3;
                if (cp >= 0xD800 && cp <= 0xDBFF && i + 6 <= end && s[i] == '\\' && s[i + 1] == 'u') {
                    const l0 = hexDigit(s[i + 2]) orelse return ExpressionError.InvalidExpression;
                    const l1 = hexDigit(s[i + 3]) orelse return ExpressionError.InvalidExpression;
                    const l2 = hexDigit(s[i + 4]) orelse return ExpressionError.InvalidExpression;
                    const l3 = hexDigit(s[i + 5]) orelse return ExpressionError.InvalidExpression;
                    const low: u32 = (l0 << 12) | (l1 << 8) | (l2 << 4) | l3;
                    if (low >= 0xDC00 && low <= 0xDFFF) {
                        i += 6;
                        cp = 0x10000 + (((cp - 0xD800) << 10) | (low - 0xDC00));
                    }
                }
                pushUtf8(*out, cp)?;
            } else {
                return ExpressionError.InvalidExpression;
            }
        } else {
            out.appendByte(c) catch return ExpressionError.OutOfMemory;
            i += 1;
        }
    }
    return out;
}

fn skipJsonString(src: string, pos: *usize): void ! ExpressionError {
    if (pos.* >= src.len || src[pos.*] != '"') return ExpressionError.InvalidExpression;
    pos.* += 1;
    while (pos.* < src.len) {
        const c = src[pos.*];
        if (c == '\\') {
            pos.* += 2;
            continue;
        }
        if (c == '"') {
            pos.* += 1;
            return;
        }
        pos.* += 1;
    }
    return ExpressionError.InvalidExpression;
}

fn skipJsonValue(src: string, pos: *usize, depth: usize): void ! ExpressionError {
    if (depth > EXPRESSION_MAX_DEPTH) return ExpressionError.MaxDepthExceeded;
    skipWsPos(src, pos);
    if (pos.* >= src.len) return ExpressionError.InvalidExpression;
    const c = src[pos.*];
    if (c == '"') {
        skipJsonString(src, pos)?;
        return;
    }
    if (c == '{') {
        pos.* += 1;
        skipWsPos(src, pos);
        if (pos.* < src.len && src[pos.*] == '}') {
            pos.* += 1;
            return;
        }
        while (pos.* < src.len) {
            skipWsPos(src, pos);
            skipJsonString(src, pos)?;
            skipWsPos(src, pos);
            if (pos.* >= src.len || src[pos.*] != ':') return ExpressionError.InvalidExpression;
            pos.* += 1;
            skipJsonValue(src, pos, depth + 1)?;
            skipWsPos(src, pos);
            if (pos.* >= src.len) return ExpressionError.InvalidExpression;
            if (src[pos.*] == ',') {
                pos.* += 1;
                continue;
            }
            if (src[pos.*] == '}') {
                pos.* += 1;
                return;
            }
            return ExpressionError.InvalidExpression;
        }
        return ExpressionError.InvalidExpression;
    }
    if (c == '[') {
        pos.* += 1;
        skipWsPos(src, pos);
        if (pos.* < src.len && src[pos.*] == ']') {
            pos.* += 1;
            return;
        }
        while (pos.* < src.len) {
            skipJsonValue(src, pos, depth + 1)?;
            skipWsPos(src, pos);
            if (pos.* >= src.len) return ExpressionError.InvalidExpression;
            if (src[pos.*] == ',') {
                pos.* += 1;
                continue;
            }
            if (src[pos.*] == ']') {
                pos.* += 1;
                return;
            }
            return ExpressionError.InvalidExpression;
        }
        return ExpressionError.InvalidExpression;
    }
    while (pos.* < src.len) {
        const ch = src[pos.*];
        if (isWs(ch) || ch == ',' || ch == '}' || ch == ']') break;
        pos.* += 1;
    }
}

struct JsonFieldSpan {
    key_raw: StrSpan;
    val_raw: StrSpan;
}

fn parseObjectFields(alloc: std.mem.Allocator, obj_json: string): ManagedVec<JsonFieldSpan> ! ExpressionError {
    let fields = ManagedVec<JsonFieldSpan>.init(alloc);
    errdefer fields.deinit();
    const s = trimWs(obj_json);
    if (s.len < 2 || s[0] != '{' || s[s.len - 1] != '}') return ExpressionError.InvalidExpression;

    let pos: usize = 1;
    skipWsPos(s, *pos);
    if (pos < s.len && s[pos] == '}') return fields;

    while (pos < s.len) {
        skipWsPos(s, *pos);
        const k_start = pos;
        skipJsonString(s, *pos)?;
        const k_end = pos;
        skipWsPos(s, *pos);
        if (pos >= s.len || s[pos] != ':') return ExpressionError.InvalidExpression;
        pos += 1;
        skipWsPos(s, *pos);
        const v_start = pos;
        skipJsonValue(s, *pos, 0)?;
        const v_end = pos;
        fields.push(JsonFieldSpan{
            key_raw: StrSpan{ start: k_start, len: k_end - k_start },
            val_raw: StrSpan{ start: v_start, len: v_end - v_start },
        }) catch return ExpressionError.OutOfMemory;
        skipWsPos(s, *pos);
        if (pos >= s.len) return ExpressionError.InvalidExpression;
        if (s[pos] == ',') {
            pos += 1;
            continue;
        }
        if (s[pos] == '}') break;
        return ExpressionError.InvalidExpression;
    }
    return fields;
}

fn parseArrayElements(alloc: std.mem.Allocator, arr_json: string): ManagedVec<StrSpan> ! ExpressionError {
    let elems = ManagedVec<StrSpan>.init(alloc);
    errdefer elems.deinit();
    const s = trimWs(arr_json);
    if (s.len < 2 || s[0] != '[' || s[s.len - 1] != ']') return ExpressionError.InvalidExpression;

    let pos: usize = 1;
    skipWsPos(s, *pos);
    if (pos < s.len && s[pos] == ']') return elems;

    while (pos < s.len) {
        skipWsPos(s, *pos);
        const v_start = pos;
        skipJsonValue(s, *pos, 0)?;
        const v_end = pos;
        elems.push(StrSpan{ start: v_start, len: v_end - v_start }) catch return ExpressionError.OutOfMemory;
        skipWsPos(s, *pos);
        if (pos >= s.len) return ExpressionError.InvalidExpression;
        if (s[pos] == ',') {
            pos += 1;
            continue;
        }
        if (s[pos] == ']') break;
        return ExpressionError.InvalidExpression;
    }
    return elems;
}

fn findFieldRaw(alloc: std.mem.Allocator, obj_json: string, target_key: string): string? {
    const s = trimWs(obj_json);
    let fields = parseObjectFields(alloc, s) catch return null;
    defer fields.deinit();
    let i: usize = 0;
    while (i < fields.length()) : (i += 1) {
        if (f := fields.get(i)) {
            const kraw = s[f.key_raw.start .. f.key_raw.start + f.key_raw.len];
            let kstr = unquoteJsonString(alloc, kraw) catch continue;
            defer kstr.deinit();
            if (std.mem.eql(u8, kstr.asSlice(), target_key)) {
                return trimWs(s[f.val_raw.start .. f.val_raw.start + f.val_raw.len]);
            }
        }
    }
    return null;
}

fn isStrictDecimalString(s: string): bool {
    if (s.len == 0) return false;
    let i: usize = 0;
    if (s[i] == '-') {
        i += 1;
        if (i >= s.len) return false;
    }
    if (s[i] < '0' || s[i] > '9') return false;
    while (i < s.len && s[i] >= '0' && s[i] <= '9') : (i += 1) {}
    if (i < s.len && s[i] == '.') {
        i += 1;
        if (i >= s.len || s[i] < '0' || s[i] > '9') return false;
        while (i < s.len && s[i] >= '0' && s[i] <= '9') : (i += 1) {}
    }
    if (i < s.len && (s[i] == 'e' || s[i] == 'E')) {
        i += 1;
        if (i < s.len && (s[i] == '+' || s[i] == '-')) i += 1;
        if (i >= s.len || s[i] < '0' || s[i] > '9') return false;
        while (i < s.len && s[i] >= '0' && s[i] <= '9') : (i += 1) {}
    }
    return i == s.len;
}

fn parseStrictNumber(alloc: std.mem.Allocator, json_val: string): f64? {
    const s = trimWs(json_val);
    if (s.len == 0) return null;
    if (s[0] == '"') {
        let u = unquoteJsonString(alloc, s) catch return null;
        defer u.deinit();
        const inner = u.asSlice();
        if (!isStrictDecimalString(inner)) return null;
        const fv = std.fmt.parseFloat(f64, inner) catch return null;
        if (std.math.isNan(fv) || std.math.isInf(fv)) return null;
        return fv;
    }
    if (!isStrictDecimalString(s)) return null;
    const fv = std.fmt.parseFloat(f64, s) catch return null;
    if (std.math.isNan(fv) || std.math.isInf(fv)) return null;
    return fv;
}

fn parseStrictInt(json_val: string): i64? {
    const s = trimWs(json_val);
    if (s.len == 0) return null;
    return std.fmt.parseInt(i64, s, 10) catch null;
}

fn asciiEqlIgnoreCase(a: string, b: string): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        const ca = if (a[i] >= 'A' && a[i] <= 'Z') a[i] + 32 else a[i];
        const cb = if (b[i] >= 'A' && b[i] <= 'Z') b[i] + 32 else b[i];
        if (ca != cb) return false;
    }
    return true;
}

/// Coerces any JSON value to boolean per A2UI DynamicBoolean rules.
pub fn coerceDynamicBool(alloc: std.mem.Allocator, json_val: string): bool {
    const s = trimWs(json_val);
    if (s.len == 0 || std.mem.eql(u8, s, "null") || std.mem.eql(u8, s, "false")) return false;
    if (std.mem.eql(u8, s, "true")) return true;
    if (s[0] == '"') {
        let u = unquoteJsonString(alloc, s) catch return false;
        defer u.deinit();
        return asciiEqlIgnoreCase(u.asSlice(), "true");
    }
    if (s[0] == '{') {
        if (v_raw := findFieldRaw(alloc, s, "valid")) {
            return coerceDynamicBool(alloc, v_raw);
        }
        return false;
    }
    if (s[0] == '[') return false;
    if (fv := parseStrictNumber(alloc, s)) {
        return fv != 0.0;
    }
    return false;
}

/// Coerces any JSON value to plain display string per A2UI DynamicString rules.
pub fn coerceDynamicString(alloc: std.mem.Allocator, json_val: string): OwnedStr ! ExpressionError {
    const s = trimWs(json_val);
    let out = OwnedStr.init(alloc);
    errdefer out.deinit();
    if (s.len == 0 || std.mem.eql(u8, s, "null")) return out;
    if (s[0] == '"') {
        let u = unquoteJsonString(alloc, s)?;
        defer u.deinit();
        out.appendSlice(u.asSlice()) catch return ExpressionError.OutOfMemory;
        return out;
    }
    out.appendSlice(s) catch return ExpressionError.OutOfMemory;
    return out;
}

fn utf8CodepointCount(s: string): usize {
    let count: usize = 0;
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        if ((s[i] & 0xC0) != 0x80) count += 1;
    }
    return count;
}

fn isValidEmail(s: string): bool {
    if (s.len < 5) return false;
    let at_pos: usize? = null;
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        const c = s[i];
        if (c <= 0x20 || c >= 0x7F) return false;
        if (c == '@') {
            if (at_pos != null) return false;
            at_pos = i;
        }
    }
    const at = at_pos orelse return false;
    if (at == 0 || at + 1 >= s.len) return false;
    const domain = s[at + 1 ..];
    let last_dot: usize? = null;
    let j: usize = 0;
    while (j < domain.len) : (j += 1) {
        if (domain[j] == '.') {
            if (j == 0 || j + 1 >= domain.len) return false;
            if (j > 0 && domain[j - 1] == '.') return false;
            last_dot = j;
        }
    }
    const dot = last_dot orelse return false;
    const tld = domain[dot + 1 ..];
    if (tld.len < 2) return false;
    let k: usize = 0;
    while (k < tld.len) : (k += 1) {
        const tc = tld[k];
        const is_alpha = (tc >= 'a' && tc <= 'z') || (tc >= 'A' && tc <= 'Z');
        if (!is_alpha) return false;
    }
    return true;
}

fn formatNumberImpl(
    alloc: std.mem.Allocator,
    val: f64,
    decimals: usize,
    grouping: bool,
): OwnedStr ! ExpressionError {
    let out = OwnedStr.init(alloc);
    errdefer out.deinit();

    const is_neg = val < 0.0;
    const abs_val = if (is_neg) -val else val;

    let scale: f64 = 1.0;
    let d: usize = 0;
    while (d < decimals) : (d += 1) {
        scale *= 10.0;
    }
    const rounded_scaled = @floor(abs_val * scale + 0.5);
    const total_int = rounded_scaled as u64;
    const scale_u = scale as u64;
    const int_part: u64 = if (decimals == 0) total_int else total_int / scale_u;
    const frac_part: u64 = if (decimals == 0) 0 else total_int % scale_u;

    let int_buf = OwnedStr.init(alloc);
    defer int_buf.deinit();
    int_buf.appendFmt("{d}", .{int_part}) catch return ExpressionError.OutOfMemory;
    const int_str = int_buf.asSlice();

    if (is_neg && (int_part != 0 || frac_part != 0)) {
        out.appendByte('-') catch return ExpressionError.OutOfMemory;
    }

    if (grouping && int_str.len > 3) {
        let i: usize = 0;
        while (i < int_str.len) : (i += 1) {
            if (i > 0 && (int_str.len - i) % 3 == 0) {
                out.appendByte(',') catch return ExpressionError.OutOfMemory;
            }
            out.appendByte(int_str[i]) catch return ExpressionError.OutOfMemory;
        }
    } else {
        out.appendSlice(int_str) catch return ExpressionError.OutOfMemory;
    }

    if (decimals > 0) {
        out.appendByte('.') catch return ExpressionError.OutOfMemory;
        let frac_buf = OwnedStr.init(alloc);
        defer frac_buf.deinit();
        frac_buf.appendFmt("{d}", .{frac_part}) catch return ExpressionError.OutOfMemory;
        const fstr = frac_buf.asSlice();
        if (fstr.len < decimals) {
            let pad: usize = decimals - fstr.len;
            while (pad > 0) : (pad -= 1) {
                out.appendByte('0') catch return ExpressionError.OutOfMemory;
            }
        }
        out.appendSlice(fstr) catch return ExpressionError.OutOfMemory;
    }
    return out;
}

fn evalInlineInterpolation(
    alloc: std.mem.Allocator,
    inner: string,
    dm: *const DataModel,
    dctx: *const DataContext,
): OwnedStr ! ExpressionError {
    const expr = trimWs(inner);
    let out = OwnedStr.init(alloc);
    errdefer out.deinit();
    if (expr.len == 0 || std.mem.eql(u8, expr, "null")) return out;
    if (std.mem.eql(u8, expr, "true") || std.mem.eql(u8, expr, "false")) {
        out.appendSlice(expr) catch return ExpressionError.OutOfMemory;
        return out;
    }
    if ((expr[0] == '"' && expr.len >= 2 && expr[expr.len - 1] == '"') ||
        (expr[0] == '\'' && expr.len >= 2 && expr[expr.len - 1] == '\''))
    {
        out.appendSlice(expr[1 .. expr.len - 1]) catch return ExpressionError.OutOfMemory;
        return out;
    }
    if (isStrictDecimalString(expr)) {
        out.appendSlice(expr) catch return ExpressionError.OutOfMemory;
        return out;
    }
    // Inline @index(...) call
    if (expr.len >= 8 && std.mem.eql(u8, expr[0..6], "@index") && expr[6] == '(' && expr[expr.len - 1] == ')') {
        const idx_val = dctx.index() orelse return ExpressionError.IndexOutsideLoop;
        const arg_inner = trimWs(expr[7 .. expr.len - 1]);
        let offset: i64 = 0;
        if (arg_inner.len > 0) {
            let num_slice = arg_inner;
            if (colon := std.mem.indexOfScalar(u8, arg_inner, ':')) {
                num_slice = trimWs(arg_inner[colon + 1 ..]);
            }
            offset = parseStrictInt(num_slice) orelse return ExpressionError.InvalidArguments;
        }
        out.appendFmt("{d}", .{idx_val + offset}) catch return ExpressionError.OutOfMemory;
        return out;
    }
    // Data pointer (absolute or relative)
    let resolved = resolvePointer(alloc, dctx.path(), expr) catch return ExpressionError.DataError;
    defer resolved.deinit();
    const opt_val = dm.get(resolved.asSlice()) catch return ExpressionError.DataError;
    if (val_owned := opt_val) {
        let coerced = coerceDynamicString(alloc, val_owned.asSlice())?;
        out.appendSlice(coerced.asSlice()) catch return ExpressionError.OutOfMemory;
    }
    return out;
}

fn evalFormatString(
    alloc: std.mem.Allocator,
    template: string,
    dm: *const DataModel,
    dctx: *const DataContext,
): OwnedStr ! ExpressionError {
    let out = OwnedStr.init(alloc);
    errdefer out.deinit();
    let i: usize = 0;
    while (i < template.len) {
        if (template[i] == '\\' && i + 2 < template.len && template[i + 1] == '$' && template[i + 2] == '{') {
            out.appendSlice("${") catch return ExpressionError.OutOfMemory;
            i += 3;
            continue;
        }
        if (template[i] == '$' && i + 1 < template.len && template[i + 1] == '{') {
            let j: usize = i + 2;
            let brace_depth: usize = 1;
            while (j < template.len && brace_depth > 0) : (j += 1) {
                if (template[j] == '{') {
                    brace_depth += 1;
                } else if (template[j] == '}') {
                    brace_depth -= 1;
                }
            }
            if (brace_depth != 0) return ExpressionError.InvalidExpression;
            const inner = template[i + 2 .. j - 1];
            let part = evalInlineInterpolation(alloc, inner, dm, dctx)?;
            defer part.deinit();
            out.appendSlice(part.asSlice()) catch return ExpressionError.OutOfMemory;
            i = j;
            continue;
        }
        out.appendByte(template[i]) catch return ExpressionError.OutOfMemory;
        i += 1;
    }
    return out;
}

fn evalCall(
    alloc: std.mem.Allocator,
    fn_name: string,
    args_json: string,
    dm: *const DataModel,
    dctx: *const DataContext,
    depth: usize,
): OwnedStr ! ExpressionError {
    // Evaluate all argument expressions first.
    let eval_args = OwnedStr.init(alloc);
    defer eval_args.deinit();
    if (args_json.len == 0) {
        eval_args.appendSlice("{}") catch return ExpressionError.OutOfMemory;
    } else {
        let ev = evalExpressionDepth(alloc, args_json, dm, dctx, depth + 1)?;
        defer ev.deinit();
        eval_args.appendSlice(ev.asSlice()) catch return ExpressionError.OutOfMemory;
    }
    const args = eval_args.asSlice();

    let out = OwnedStr.init(alloc);
    errdefer out.deinit();

    if (std.mem.eql(u8, fn_name, "@index")) {
        const idx_val = dctx.index() orelse return ExpressionError.IndexOutsideLoop;
        let offset: i64 = 0;
        if (off_raw := findFieldRaw(alloc, args, "offset")) {
            offset = parseStrictInt(off_raw) orelse return ExpressionError.InvalidArguments;
        }
        out.appendFmt("{d}", .{idx_val + offset}) catch return ExpressionError.OutOfMemory;
        return out;
    }

    if (std.mem.eql(u8, fn_name, "formatString")) {
        const val_raw = findFieldRaw(alloc, args, "value") orelse return ExpressionError.InvalidArguments;
        let tpl = coerceDynamicString(alloc, val_raw)?;
        defer tpl.deinit();
        let formatted = evalFormatString(alloc, tpl.asSlice(), dm, dctx)?;
        defer formatted.deinit();
        appendJsonEscapedString(*out, formatted.asSlice()) catch return ExpressionError.OutOfMemory;
        return out;
    }

    if (std.mem.eql(u8, fn_name, "and")) {
        const vals_raw = findFieldRaw(alloc, args, "values") orelse return ExpressionError.InvalidArguments;
        const s = trimWs(vals_raw);
        let elems = parseArrayElements(alloc, s)?;
        defer elems.deinit();
        let res = true;
        let i: usize = 0;
        while (i < elems.length()) : (i += 1) {
            if (sp := elems.get(i)) {
                if (!coerceDynamicBool(alloc, s[sp.start .. sp.start + sp.len])) {
                    res = false;
                    break;
                }
            }
        }
        out.appendSlice(if (res) "true" else "false") catch return ExpressionError.OutOfMemory;
        return out;
    }

    if (std.mem.eql(u8, fn_name, "or")) {
        const vals_raw = findFieldRaw(alloc, args, "values") orelse return ExpressionError.InvalidArguments;
        const s = trimWs(vals_raw);
        let elems = parseArrayElements(alloc, s)?;
        defer elems.deinit();
        let res = false;
        let i: usize = 0;
        while (i < elems.length()) : (i += 1) {
            if (sp := elems.get(i)) {
                if (coerceDynamicBool(alloc, s[sp.start .. sp.start + sp.len])) {
                    res = true;
                    break;
                }
            }
        }
        out.appendSlice(if (res) "true" else "false") catch return ExpressionError.OutOfMemory;
        return out;
    }

    if (std.mem.eql(u8, fn_name, "not")) {
        const val_raw = findFieldRaw(alloc, args, "value") orelse "false";
        const res = !coerceDynamicBool(alloc, val_raw);
        out.appendSlice(if (res) "true" else "false") catch return ExpressionError.OutOfMemory;
        return out;
    }

    if (std.mem.eql(u8, fn_name, "required")) {
        const val_raw = findFieldRaw(alloc, args, "value") orelse "null";
        const s = trimWs(val_raw);
        let ok = true;
        if (s.len == 0 || std.mem.eql(u8, s, "null")) {
            ok = false;
        } else if (s[0] == '"') {
            let u = unquoteJsonString(alloc, s)?;
            defer u.deinit();
            ok = u.length() > 0;
        } else if (s[0] == '[') {
            let elems = parseArrayElements(alloc, s)?;
            defer elems.deinit();
            ok = elems.length() > 0;
        }
        out.appendSlice(if (ok) "true" else "false") catch return ExpressionError.OutOfMemory;
        return out;
    }

    if (std.mem.eql(u8, fn_name, "length")) {
        const val_raw = findFieldRaw(alloc, args, "value") orelse "null";
        const s = trimWs(val_raw);
        let item_len: i64 = 0;
        if (s.len == 0 || std.mem.eql(u8, s, "null")) {
            item_len = 0;
        } else if (s[0] == '"') {
            let u = unquoteJsonString(alloc, s)?;
            defer u.deinit();
            item_len = utf8CodepointCount(u.asSlice()) as i64;
        } else if (s[0] == '[') {
            let elems = parseArrayElements(alloc, s)?;
            defer elems.deinit();
            item_len = elems.length() as i64;
        } else {
            return ExpressionError.InvalidArguments;
        }
        let ok = true;
        if (min_raw := findFieldRaw(alloc, args, "min")) {
            if (!std.mem.eql(u8, min_raw, "null")) {
                const mn = parseStrictInt(min_raw) orelse return ExpressionError.InvalidArguments;
                if (item_len < mn) ok = false;
            }
        }
        if (max_raw := findFieldRaw(alloc, args, "max")) {
            if (!std.mem.eql(u8, max_raw, "null")) {
                const mx = parseStrictInt(max_raw) orelse return ExpressionError.InvalidArguments;
                if (item_len > mx) ok = false;
            }
        }
        out.appendSlice(if (ok) "true" else "false") catch return ExpressionError.OutOfMemory;
        return out;
    }

    if (std.mem.eql(u8, fn_name, "numeric")) {
        const val_raw = findFieldRaw(alloc, args, "value") orelse "null";
        const fv_opt = parseStrictNumber(alloc, val_raw);
        let ok = false;
        if (fv := fv_opt) {
            ok = true;
            if (min_raw := findFieldRaw(alloc, args, "min")) {
                if (!std.mem.eql(u8, min_raw, "null")) {
                    const mn = parseStrictNumber(alloc, min_raw) orelse return ExpressionError.InvalidArguments;
                    if (fv < mn) ok = false;
                }
            }
            if (max_raw := findFieldRaw(alloc, args, "max")) {
                if (!std.mem.eql(u8, max_raw, "null")) {
                    const mx = parseStrictNumber(alloc, max_raw) orelse return ExpressionError.InvalidArguments;
                    if (fv > mx) ok = false;
                }
            }
        }
        out.appendSlice(if (ok) "true" else "false") catch return ExpressionError.OutOfMemory;
        return out;
    }

    if (std.mem.eql(u8, fn_name, "email")) {
        const val_raw = findFieldRaw(alloc, args, "value") orelse "null";
        const s = trimWs(val_raw);
        let ok = false;
        if (s.len >= 2 && s[0] == '"') {
            let u = unquoteJsonString(alloc, s)?;
            defer u.deinit();
            ok = isValidEmail(u.asSlice());
        }
        out.appendSlice(if (ok) "true" else "false") catch return ExpressionError.OutOfMemory;
        return out;
    }

    if (std.mem.eql(u8, fn_name, "pluralize")) {
        const val_raw = findFieldRaw(alloc, args, "value") orelse return ExpressionError.InvalidArguments;
        const fv = parseStrictNumber(alloc, val_raw) orelse return ExpressionError.InvalidArguments;
        let chosen_raw: string? = null;
        if (fv == 0.0) {
            chosen_raw = findFieldRaw(alloc, args, "zero");
        } else if (fv == 1.0) {
            chosen_raw = findFieldRaw(alloc, args, "one");
        } else if (fv == 2.0) {
            chosen_raw = findFieldRaw(alloc, args, "two");
        }
        const final_raw = chosen_raw orelse (findFieldRaw(alloc, args, "other") orelse return ExpressionError.InvalidArguments);
        let text = coerceDynamicString(alloc, final_raw)?;
        defer text.deinit();
        appendJsonEscapedString(*out, text.asSlice()) catch return ExpressionError.OutOfMemory;
        return out;
    }

    if (std.mem.eql(u8, fn_name, "formatNumber")) {
        const val_raw = findFieldRaw(alloc, args, "value") orelse return ExpressionError.InvalidArguments;
        const fv = parseStrictNumber(alloc, val_raw) orelse return ExpressionError.InvalidArguments;
        let decimals: usize = 0;
        if (dec_raw := findFieldRaw(alloc, args, "decimals")) {
            if (!std.mem.eql(u8, dec_raw, "null")) {
                if (dec_raw.len > 0 && dec_raw[0] == '"') return ExpressionError.InvalidArguments;
                const dv = parseStrictInt(dec_raw) orelse return ExpressionError.InvalidArguments;
                if (dv < 0 || dv > 12) return ExpressionError.InvalidArguments;
                decimals = dv as usize;
            }
        }
        let grouping = true;
        if (grp_raw := findFieldRaw(alloc, args, "grouping")) {
            if (!std.mem.eql(u8, grp_raw, "null")) {
                grouping = coerceDynamicBool(alloc, grp_raw);
            }
        }
        let formatted = formatNumberImpl(alloc, fv, decimals, grouping)?;
        defer formatted.deinit();
        appendJsonEscapedString(*out, formatted.asSlice()) catch return ExpressionError.OutOfMemory;
        return out;
    }

    return ExpressionError.UnknownFunction;
}

fn evalExpressionDepth(
    alloc: std.mem.Allocator,
    expr_json: string,
    dm: *const DataModel,
    dctx: *const DataContext,
    depth: usize,
): OwnedStr ! ExpressionError {
    if (depth > EXPRESSION_MAX_DEPTH) return ExpressionError.MaxDepthExceeded;
    const s = trimWs(expr_json);
    let out = OwnedStr.init(alloc);
    errdefer out.deinit();
    if (s.len == 0) {
        out.appendSlice("null") catch return ExpressionError.OutOfMemory;
        return out;
    }

    if (s[0] == '{') {
        let fields = parseObjectFields(alloc, s)?;
        defer fields.deinit();

        // Check for {"@path": "..."} or v0.9 {"path": "..."} (single-key binding)
        if (fields.length() == 1) {
            if (f0 := fields.get(0)) {
                let k0 = unquoteJsonString(alloc, s[f0.key_raw.start .. f0.key_raw.start + f0.key_raw.len])?;
                defer k0.deinit();
                if (std.mem.eql(u8, k0.asSlice(), "@path") || std.mem.eql(u8, k0.asSlice(), "path")) {
                    let p_str = unquoteJsonString(alloc, s[f0.val_raw.start .. f0.val_raw.start + f0.val_raw.len])?;
                    defer p_str.deinit();
                    let resolved = resolvePointer(alloc, dctx.path(), p_str.asSlice()) catch return ExpressionError.DataError;
                    defer resolved.deinit();
                    const opt_val = dm.get(resolved.asSlice()) catch return ExpressionError.DataError;
                    if (val_owned := opt_val) {
                        out.appendSlice(val_owned.asSlice()) catch return ExpressionError.OutOfMemory;
                    } else {
                        out.appendSlice("null") catch return ExpressionError.OutOfMemory;
                    }
                    return out;
                }
            }
        }

        // Check for {"@call": "...", "args": {...}} or v0.9 {"call": "..."}
        const call_raw_opt = findFieldRaw(alloc, s, "@call") orelse findFieldRaw(alloc, s, "call");
        if (call_raw := call_raw_opt) {
            let fn_name = unquoteJsonString(alloc, call_raw)?;
            defer fn_name.deinit();
            const args_raw = findFieldRaw(alloc, s, "args") orelse "{}";
            let res = evalCall(alloc, fn_name.asSlice(), args_raw, dm, dctx, depth)?;
            defer res.deinit();
            out.appendSlice(res.asSlice()) catch return ExpressionError.OutOfMemory;
            return out;
        }

        // Plain object: recursively resolve every field value
        out.appendByte('{') catch return ExpressionError.OutOfMemory;
        let i: usize = 0;
        while (i < fields.length()) : (i += 1) {
            if (f := fields.get(i)) {
                if (i > 0) {
                    out.appendByte(',') catch return ExpressionError.OutOfMemory;
                }
                out.appendSlice(s[f.key_raw.start .. f.key_raw.start + f.key_raw.len]) catch return ExpressionError.OutOfMemory;
                out.appendByte(':') catch return ExpressionError.OutOfMemory;
                let ev = evalExpressionDepth(alloc, s[f.val_raw.start .. f.val_raw.start + f.val_raw.len], dm, dctx, depth + 1)?;
                defer ev.deinit();
                out.appendSlice(ev.asSlice()) catch return ExpressionError.OutOfMemory;
            }
        }
        out.appendByte('}') catch return ExpressionError.OutOfMemory;
        return out;
    }

    if (s[0] == '[') {
        let elems = parseArrayElements(alloc, s)?;
        defer elems.deinit();
        out.appendByte('[') catch return ExpressionError.OutOfMemory;
        let i: usize = 0;
        while (i < elems.length()) : (i += 1) {
            if (sp := elems.get(i)) {
                if (i > 0) {
                    out.appendByte(',') catch return ExpressionError.OutOfMemory;
                }
                let ev = evalExpressionDepth(alloc, s[sp.start .. sp.start + sp.len], dm, dctx, depth + 1)?;
                defer ev.deinit();
                out.appendSlice(ev.asSlice()) catch return ExpressionError.OutOfMemory;
            }
        }
        out.appendByte(']') catch return ExpressionError.OutOfMemory;
        return out;
    }

    // Literal value (string, number, bool, null)
    out.appendSlice(s) catch return ExpressionError.OutOfMemory;
    return out;
}

/// Evaluates an A2UI dynamic expression JSON against `dm` and `dctx`.
pub fn evalExpression(
    alloc: std.mem.Allocator,
    expr_json: string,
    dm: *const DataModel,
    dctx: *const DataContext,
): OwnedStr ! ExpressionError {
    return evalExpressionDepth(alloc, expr_json, dm, dctx, 0);
}

/// Resolved UI view tree node ready for WUI/TUI/framework consumers.
pub struct ResolvedNode {
    alloc: std.mem.Allocator;
    id: OwnedStr;
    component_type: OwnedStr;
    catalog_id: OwnedStr;
    resolved_props_json: OwnedStr;
    children: ManagedVec<ResolvedNode>;
    accessibility_json: OwnedStr;

    static fn init(
        alloc: std.mem.Allocator,
        id: string,
        component_type: string,
        catalog_id: string,
        resolved_props_json: string,
        accessibility_json: string,
    ): ResolvedNode ! ExpressionError {
        let id_s = OwnedStr.fromSlice(alloc, id) catch return ExpressionError.OutOfMemory;
        errdefer id_s.deinit();
        let type_s = OwnedStr.fromSlice(alloc, component_type) catch return ExpressionError.OutOfMemory;
        errdefer type_s.deinit();
        let cat_s = OwnedStr.fromSlice(alloc, catalog_id) catch return ExpressionError.OutOfMemory;
        errdefer cat_s.deinit();
        let props_s = OwnedStr.fromSlice(alloc, if (resolved_props_json.len == 0) "{}" else resolved_props_json) catch return ExpressionError.OutOfMemory;
        errdefer props_s.deinit();
        let acc_s = OwnedStr.fromSlice(alloc, accessibility_json) catch return ExpressionError.OutOfMemory;
        errdefer acc_s.deinit();

        return ResolvedNode{
            alloc: alloc,
            id: move id_s,
            component_type: move type_s,
            catalog_id: move cat_s,
            resolved_props_json: move props_s,
            children: ManagedVec<ResolvedNode>.init(alloc),
            accessibility_json: move acc_s,
        };
    }

    fn getId(): string {
        return _.id.asSlice();
    }

    fn getType(): string {
        return _.component_type.asSlice();
    }

    fn getCatalogId(): string {
        return _.catalog_id.asSlice();
    }

    fn getResolvedPropsJson(): string {
        return _.resolved_props_json.asSlice();
    }

    fn getAccessibilityJson(): string {
        return _.accessibility_json.asSlice();
    }

    fn childCount(): usize {
        return _.children.length();
    }

    fn writeJson(out: *OwnedStr, depth: usize): void ! ExpressionError {
        if (depth > EXPRESSION_MAX_DEPTH) return ExpressionError.MaxDepthExceeded;
        out.appendSlice("{\"id\":") catch return ExpressionError.OutOfMemory;
        appendJsonEscapedString(out, _.id.asSlice()) catch return ExpressionError.OutOfMemory;
        out.appendSlice(",\"component\":") catch return ExpressionError.OutOfMemory;
        appendJsonEscapedString(out, _.component_type.asSlice()) catch return ExpressionError.OutOfMemory;
        out.appendSlice(",\"catalogId\":") catch return ExpressionError.OutOfMemory;
        appendJsonEscapedString(out, _.catalog_id.asSlice()) catch return ExpressionError.OutOfMemory;
        out.appendSlice(",\"props\":") catch return ExpressionError.OutOfMemory;
        const p = _.resolved_props_json.asSlice();
        out.appendSlice(if (p.len == 0) "{}" else p) catch return ExpressionError.OutOfMemory;
        const acc = _.accessibility_json.asSlice();
        if (acc.len > 0) {
            out.appendSlice(",\"accessibility\":") catch return ExpressionError.OutOfMemory;
            out.appendSlice(acc) catch return ExpressionError.OutOfMemory;
        }
        out.appendSlice(",\"children\":[") catch return ExpressionError.OutOfMemory;
        let i: usize = 0;
        while (i < _.children.length()) : (i += 1) {
            if (i > 0) {
                out.appendByte(',') catch return ExpressionError.OutOfMemory;
            }
            _.children.buf[i].writeJson(out, depth + 1)?;
        }
        out.appendSlice("]}") catch return ExpressionError.OutOfMemory;
    }

    /// Exports the full resolved view tree as a JSON string for WUI/TUI consumption.
    fn toJson(): OwnedStr ! ExpressionError {
        let out = OwnedStr.init(_.alloc);
        errdefer out.deinit();
        _.writeJson(*out, 0)?;
        return out;
    }

    fn deinit(*_) {
        _.~init();
    }

    ~init() {
        let i: usize = 0;
        while (i < _.children.length()) : (i += 1) {
            if (ch := _.children.atMut(i)) {
                ch.deinit();
            }
        }
        _.children.deinit();
        _.accessibility_json.deinit();
        _.resolved_props_json.deinit();
        _.catalog_id.deinit();
        _.component_type.deinit();
        _.id.deinit();
    }
}

/// Protocol-version-agnostic recursive view-tree resolver with template expansion & cycle protection.
pub struct NodeResolver {
    max_depth: usize = EXPRESSION_MAX_DEPTH;

    static fn init(): NodeResolver {
        return NodeResolver{ max_depth: EXPRESSION_MAX_DEPTH };
    }

    static fn initWithMaxDepth(max_depth: usize): NodeResolver {
        return NodeResolver{ max_depth: max_depth };
    }

    fn resolveComponent(
        alloc: std.mem.Allocator,
        surface: *const SurfaceModel,
        comp_id: string,
        id_suffix: string,
        dctx: *const DataContext,
        visiting: *StringList,
        depth: usize,
    ): ResolvedNode ! ExpressionError {
        if (depth > _.max_depth) return ExpressionError.MaxDepthExceeded;
        if (visiting.contains(comp_id)) return ExpressionError.CycleDetected;

        const comp_idx = surface.components.getIndex(comp_id) orelse return ExpressionError.MissingRoot;
        const comp_type = surface.components.items.buf[comp_idx].getType();
        const comp_cat = surface.components.items.buf[comp_idx].getCatalogId();
        const comp_props = surface.components.items.buf[comp_idx].getPropsJson();
        const comp_acc = surface.components.items.buf[comp_idx].getAccessibilityJson();

        // Track active recursion stack for cycle detection.
        const saved_count = visiting.count();
        visiting.push(comp_id) catch return ExpressionError.OutOfMemory;
        defer {
            visiting.spans.truncate(saved_count);
        }

        let resolved_id = OwnedStr.init(alloc);
        defer resolved_id.deinit();
        resolved_id.appendSlice(comp_id) catch return ExpressionError.OutOfMemory;
        if (id_suffix.len > 0) {
            resolved_id.appendSlice(id_suffix) catch return ExpressionError.OutOfMemory;
        }

        let resolved_acc = OwnedStr.init(alloc);
        defer resolved_acc.deinit();
        if (comp_acc.len > 0) {
            let ev_acc = evalExpression(alloc, comp_acc, &surface.data_model, dctx)?;
            defer ev_acc.deinit();
            resolved_acc.appendSlice(ev_acc.asSlice()) catch return ExpressionError.OutOfMemory;
        }

        // Resolve properties while separating structural `children` for tree expansion.
        let resolved_props = OwnedStr.init(alloc);
        defer resolved_props.deinit();
        let children_raw: string? = null;

        const trimmed_props = trimWs(comp_props);
        if (trimmed_props.len >= 2 && trimmed_props[0] == '{') {
            let fields = parseObjectFields(alloc, trimmed_props)?;
            defer fields.deinit();
            resolved_props.appendByte('{') catch return ExpressionError.OutOfMemory;
            let written: usize = 0;
            let i: usize = 0;
            while (i < fields.length()) : (i += 1) {
                if (f := fields.get(i)) {
                    const kraw = trimmed_props[f.key_raw.start .. f.key_raw.start + f.key_raw.len];
                    const vraw = trimmed_props[f.val_raw.start .. f.val_raw.start + f.val_raw.len];
                    let kstr = unquoteJsonString(alloc, kraw)?;
                    defer kstr.deinit();
                    if (std.mem.eql(u8, kstr.asSlice(), "children")) {
                        children_raw = trimWs(vraw);
                        continue;
                    }
                    if (written > 0) {
                        resolved_props.appendByte(',') catch return ExpressionError.OutOfMemory;
                    }
                    resolved_props.appendSlice(kraw) catch return ExpressionError.OutOfMemory;
                    resolved_props.appendByte(':') catch return ExpressionError.OutOfMemory;
                    let ev = evalExpression(alloc, vraw, &surface.data_model, dctx)?;
                    defer ev.deinit();
                    resolved_props.appendSlice(ev.asSlice()) catch return ExpressionError.OutOfMemory;
                    written += 1;
                }
            }
            resolved_props.appendByte('}') catch return ExpressionError.OutOfMemory;
        } else {
            resolved_props.appendSlice("{}") catch return ExpressionError.OutOfMemory;
        }

        let node = ResolvedNode.init(
            alloc,
            resolved_id.asSlice(),
            comp_type,
            comp_cat,
            resolved_props.asSlice(),
            resolved_acc.asSlice(),
        )?;
        errdefer node.deinit();

        if (ch_raw := children_raw) {
            if (ch_raw.len >= 2 && ch_raw[0] == '[') {
                // Static ChildList ID array: ["child1", "child2"]
                let elems = parseArrayElements(alloc, ch_raw)?;
                defer elems.deinit();
                let i: usize = 0;
                while (i < elems.length()) : (i += 1) {
                    if (sp := elems.get(i)) {
                        const elem_raw = trimWs(ch_raw[sp.start .. sp.start + sp.len]);
                        if (elem_raw.len >= 2 && elem_raw[0] == '"') {
                            let child_id = unquoteJsonString(alloc, elem_raw)?;
                            defer child_id.deinit();
                            if (surface.components.contains(child_id.asSlice())) {
                                let child_node = _.resolveComponent(
                                    alloc,
                                    surface,
                                    child_id.asSlice(),
                                    id_suffix,
                                    dctx,
                                    visiting,
                                    depth + 1,
                                )?;
                                node.children.push(move child_node) catch return ExpressionError.OutOfMemory;
                            }
                        }
                    }
                }
            } else if (ch_raw.len >= 2 && ch_raw[0] == '{') {
                // Dynamic template ChildList: {"componentId": "...", "path": "..."}
                const tpl_comp_raw = findFieldRaw(alloc, ch_raw, "componentId");
                const tpl_path_raw = findFieldRaw(alloc, ch_raw, "path");
                if (tpl_comp_raw != null && tpl_path_raw != null) {
                    let tpl_comp_id = unquoteJsonString(alloc, tpl_comp_raw.?)?;
                    defer tpl_comp_id.deinit();
                    let tpl_path = unquoteJsonString(alloc, tpl_path_raw.?)?;
                    defer tpl_path.deinit();

                    let resolved_list_path = resolvePointer(alloc, dctx.path(), tpl_path.asSlice()) catch return ExpressionError.DataError;
                    defer resolved_list_path.deinit();

                    if (arr_len := surface.data_model.getArrayLen(resolved_list_path.asSlice())) {
                        if (surface.components.contains(tpl_comp_id.asSlice())) {
                            let idx: usize = 0;
                            while (idx < arr_len) : (idx += 1) {
                                let item_path = OwnedStr.init(alloc);
                                defer item_path.deinit();
                                item_path.appendSlice(resolved_list_path.asSlice()) catch return ExpressionError.OutOfMemory;
                                item_path.appendFmt("/{d}", .{idx}) catch return ExpressionError.OutOfMemory;

                                let item_suffix = OwnedStr.init(alloc);
                                defer item_suffix.deinit();
                                if (id_suffix.len > 0) {
                                    item_suffix.appendSlice(id_suffix) catch return ExpressionError.OutOfMemory;
                                }
                                item_suffix.appendFmt("_{d}", .{idx}) catch return ExpressionError.OutOfMemory;

                                let item_ctx = DataContext.initWithIndex(alloc, item_path.asSlice(), idx as i64) catch return ExpressionError.DataError;
                                defer item_ctx.deinit();

                                let child_node = _.resolveComponent(
                                    alloc,
                                    surface,
                                    tpl_comp_id.asSlice(),
                                    item_suffix.asSlice(),
                                    &item_ctx,
                                    visiting,
                                    depth + 1,
                                )?;
                                node.children.push(move child_node) catch return ExpressionError.OutOfMemory;
                            }
                        }
                    }
                }
            }
        }

        return node;
    }

    /// Resolves the complete view tree of `surface` starting from `surface.root_id` (default `"root"`).
    fn resolveSurface(alloc: std.mem.Allocator, surface: *const SurfaceModel): ResolvedNode ! ExpressionError {
        const root_id = surface.getRootId();
        if (!surface.components.contains(root_id)) return ExpressionError.MissingRoot;
        let root_ctx = DataContext.init(alloc, "/") catch return ExpressionError.DataError;
        defer root_ctx.deinit();
        let visiting = StringList.init(alloc);
        defer visiting.deinit();
        return _.resolveComponent(alloc, surface, root_id, "", &root_ctx, *visiting, 0);
    }
}
