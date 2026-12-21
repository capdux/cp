// Source: cp/lib/json/serializer.cp (RFC 8259 Pretty & RFC 8785 Canonical JSON Serializer)
// Reference-hardened against serde-rs/json (MIT/Apache-2.0)
// Pure-CP RFC 8259 Compact/Pretty & RFC 8785 Canonical JSON Serializer for JsonValue
// with 16-lane SIMD unescaped-span bulk copy and zero zig{} blocks.

const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";
import { JsonValue, JsonField } from "./value";
import { simdIndexOfJsonEscape } from "./escape.cp";

pub struct JsonSerializeOptions {
    indent_spaces: u8 = 0,
    sort_keys: bool = false,
    escape_html_safe: bool = false,
}

pub struct JsonSerializer {
    static fn appendEscapedByte(
        out: *OwnedBytes,
        c: u8,
    ): ! {
        switch (c) {
            '"' => out.appendSlice("\\\"") catch return error.OutOfMemory,
            '\\' => out.appendSlice("\\\\") catch return error.OutOfMemory,
            0x08 => out.appendSlice("\\b") catch return error.OutOfMemory,
            0x0C => out.appendSlice("\\f") catch return error.OutOfMemory,
            '\n' => out.appendSlice("\\n") catch return error.OutOfMemory,
            '\r' => out.appendSlice("\\r") catch return error.OutOfMemory,
            '\t' => out.appendSlice("\\t") catch return error.OutOfMemory,
            '<' => out.appendSlice("\\u003c") catch return error.OutOfMemory,
            '>' => out.appendSlice("\\u003e") catch return error.OutOfMemory,
            '&' => out.appendSlice("\\u0026") catch return error.OutOfMemory,
            else => {
                const hex_digits = "0123456789abcdef";
                let seq: [6]u8 = ['\\', 'u', '0', '0', hex_digits[(c >> 4) & 0xF], hex_digits[c & 0xF]];
                out.appendSlice(seq[0..6]) catch return error.OutOfMemory;
            },
        }
    }

    static fn appendEscapedString(
        out: *OwnedBytes,
        s: []const u8,
        escape_html_safe: bool,
    ): ! {
        out.appendByte('"') catch return error.OutOfMemory;
        if (!escape_html_safe) {
            // 16-lane SIMD fast path: bulk-copy unescaped spans
            let i: usize = 0;
            while (i < s.len) {
                const rem = s[i..];
                const hit_opt = simdIndexOfJsonEscape(rem);
                if (hit_opt == null) {
                    out.appendSlice(rem) catch return error.OutOfMemory;
                    break;
                }
                const hit = hit_opt.?;
                if (hit > 0) {
                    out.appendSlice(rem[0..hit]) catch return error.OutOfMemory;
                    i += hit;
                }
                JsonSerializer.appendEscapedByte(out, s[i])?;
                i += 1;
            }
            out.appendByte('"') catch return error.OutOfMemory;
            return;
        }

        let i: usize = 0;
        let flush_start: usize = 0;
        while (i < s.len) : (i += 1) {
            const c = s[i];
            if (c == '"' || c == '\\' || c < 0x20 || c == '<' || c == '>' || c == '&') {
                if (i > flush_start) {
                    out.appendSlice(s[flush_start..i]) catch return error.OutOfMemory;
                }
                JsonSerializer.appendEscapedByte(out, c)?;
                flush_start = i + 1;
            }
        }
        if (i > flush_start) {
            out.appendSlice(s[flush_start..i]) catch return error.OutOfMemory;
        }
        out.appendByte('"') catch return error.OutOfMemory;
    }

    static fn appendNumber(
        out: *OwnedBytes,
        v: f64,
        canonical_zero: bool,
    ): ! {
        if (!std.math.isFinite(v)) {
            out.appendSlice("null") catch return error.OutOfMemory;
            return;
        }
        if (v == 0.0) {
            if (!canonical_zero && std.math.signbit(v)) {
                out.appendSlice("-0") catch return error.OutOfMemory;
            } else {
                out.appendSlice("0") catch return error.OutOfMemory;
            }
            return;
        }
        if (@abs(v) < 9007199254740992.0 && @trunc(v) == v) {
            const int_val: i64 = @intFromFloat(v);
            let buf: [32]u8 = undefined;
            const s = std.fmt.bufPrint(&buf, "{d}", .{int_val}) catch unreachable;
            out.appendSlice(s) catch return error.OutOfMemory;
            return;
        }
        let buf: [64]u8 = undefined;
        const s = std.fmt.bufPrint(&buf, "{d}", .{v}) catch unreachable;
        out.appendSlice(s) catch return error.OutOfMemory;
    }

    static fn appendIndent(out: *OwnedBytes, spaces: usize): ! {
        let i: usize = 0;
        while (i < spaces) : (i += 1) {
            out.appendByte(' ') catch return error.OutOfMemory;
        }
    }

    /// RFC 8785 §3.2.3 key ordering: lexicographical comparison by UTF-16 code units.
    /// Falls back to byte comparison if input is not valid UTF-8.
    static fn keyLessThan(a: []const u8, b: []const u8): bool {
        let ia: usize = 0;
        let ib: usize = 0;
        while (ia < a.len && ib < b.len) {
            const ba = a[ia];
            const bb = b[ib];
            if (ba < 0x80 && bb < 0x80) {
                if (ba != bb) return ba < bb;
                ia += 1;
                ib += 1;
                continue;
            }
            const la = std.unicode.utf8ByteSequenceLength(ba) catch return std.mem.lessThan(u8, a, b);
            const lb = std.unicode.utf8ByteSequenceLength(bb) catch return std.mem.lessThan(u8, a, b);
            if (ia + la > a.len || ib + lb > b.len) {
                return std.mem.lessThan(u8, a, b);
            }
            const cpa = std.unicode.utf8Decode(a[ia .. ia + la]) catch return std.mem.lessThan(u8, a, b);
            const cpb = std.unicode.utf8Decode(b[ib .. ib + lb]) catch return std.mem.lessThan(u8, a, b);
            if (cpa != cpb) {
                const ua0: u16 = if (cpa <= 0xFFFF) @as(u16, @intCast(cpa)) else @as(u16, @intCast(0xD800 + ((cpa - 0x10000) >> 10)));
                const ub0: u16 = if (cpb <= 0xFFFF) @as(u16, @intCast(cpb)) else @as(u16, @intCast(0xD800 + ((cpb - 0x10000) >> 10)));
                if (ua0 != ub0) return ua0 < ub0;
                const ua1: u16 = if (cpa <= 0xFFFF) (0 as u16) else @as(u16, @intCast(0xDC00 + ((cpa - 0x10000) & 0x3FF)));
                const ub1: u16 = if (cpb <= 0xFFFF) (0 as u16) else @as(u16, @intCast(0xDC00 + ((cpb - 0x10000) & 0x3FF)));
                return ua1 < ub1;
            }
            ia += la;
            ib += lb;
        }
        return a.len < b.len;
    }

    static fn siftDown(fields: []JsonField, start: usize, end: usize) {
        let root = start;
        while (root * 2 + 1 < end) {
            const left = root * 2 + 1;
            const right = left + 1;
            let swap_idx = root;
            if (JsonSerializer.keyLessThan(fields[swap_idx].key, fields[left].key)) {
                swap_idx = left;
            }
            if (right < end && JsonSerializer.keyLessThan(fields[swap_idx].key, fields[right].key)) {
                swap_idx = right;
            }
            if (swap_idx == root) return;
            const tmp = fields[root];
            fields[root] = fields[swap_idx];
            fields[swap_idx] = tmp;
            root = swap_idx;
        }
    }

    /// Pure-CP O(n log n) in-place heapsort by RFC 8785 §3.2.3 UTF-16 key order.
    static fn sortFields(fields: []JsonField) {
        const n = fields.len;
        if (n <= 1) return;
        let i: usize = n / 2;
        while (i > 0) {
            i -= 1;
            JsonSerializer.siftDown(fields, i, n);
        }
        let end: usize = n;
        while (end > 1) {
            end -= 1;
            const tmp = fields[0];
            fields[0] = fields[end];
            fields[end] = tmp;
            JsonSerializer.siftDown(fields, 0, end);
        }
    }

    static fn writeValueOpts(
        out: *OwnedBytes,
        allocator: std.mem.Allocator,
        val: JsonValue,
        indent: usize,
        depth: usize,
        sort_keys: bool,
        escape_html_safe: bool,
        canonical_zero: bool,
    ): ! {
        switch (val.tag) {
            .Null => out.appendSlice("null") catch return error.OutOfMemory,
            .Bool => {
                if (val.bool_val) {
                    out.appendSlice("true") catch return error.OutOfMemory;
                } else {
                    out.appendSlice("false") catch return error.OutOfMemory;
                }
            },
            .Number => JsonSerializer.appendNumber(out, val.num_val, canonical_zero)?,
            .String => JsonSerializer.appendEscapedString(out, val.str_val, escape_html_safe)?,
            .Array => {
                if (val.arr_val.len == 0) {
                    out.appendSlice("[]") catch return error.OutOfMemory;
                    return;
                }
                out.appendByte('[') catch return error.OutOfMemory;
                if (indent > 0) out.appendByte('\n') catch return error.OutOfMemory;
                let i: usize = 0;
                while (i < val.arr_val.len) : (i += 1) {
                    if (i > 0) {
                        out.appendByte(',') catch return error.OutOfMemory;
                        if (indent > 0) out.appendByte('\n') catch return error.OutOfMemory;
                    }
                    if (indent > 0) {
                        JsonSerializer.appendIndent(out, (depth + 1) * indent)?;
                    }
                    JsonSerializer.writeValueOpts(
                        out,
                        allocator,
                        val.arr_val[i],
                        indent,
                        depth + 1,
                        sort_keys,
                        escape_html_safe,
                        canonical_zero,
                    )?;
                }
                if (indent > 0) {
                    out.appendByte('\n') catch return error.OutOfMemory;
                    JsonSerializer.appendIndent(out, depth * indent)?;
                }
                out.appendByte(']') catch return error.OutOfMemory;
            },
            .Object => {
                if (val.obj_val.len == 0) {
                    out.appendSlice("{}") catch return error.OutOfMemory;
                    return;
                }
                let fields_view: []const JsonField = val.obj_val;
                let sorted_vec = ManagedVec<JsonField>.init(allocator);
                defer sorted_vec.deinit();
                if (sort_keys && val.obj_val.len > 1) {
                    sorted_vec.reserve(val.obj_val.len) catch return error.OutOfMemory;
                    for (f of val.obj_val) {
                        sorted_vec.appendAssumeCapacity(f);
                    }
                    const sorted_slice = sorted_vec.asMutSlice();
                    JsonSerializer.sortFields(sorted_slice);
                    fields_view = sorted_slice;
                }

                out.appendByte('{') catch return error.OutOfMemory;
                if (indent > 0) out.appendByte('\n') catch return error.OutOfMemory;
                let i: usize = 0;
                while (i < fields_view.len) : (i += 1) {
                    if (i > 0) {
                        out.appendByte(',') catch return error.OutOfMemory;
                        if (indent > 0) out.appendByte('\n') catch return error.OutOfMemory;
                    }
                    if (indent > 0) {
                        JsonSerializer.appendIndent(out, (depth + 1) * indent)?;
                    }
                    const f = fields_view[i];
                    JsonSerializer.appendEscapedString(out, f.key, escape_html_safe)?;
                    if (indent > 0) {
                        out.appendSlice(": ") catch return error.OutOfMemory;
                    } else {
                        out.appendByte(':') catch return error.OutOfMemory;
                    }
                    JsonSerializer.writeValueOpts(
                        out,
                        allocator,
                        f.value,
                        indent,
                        depth + 1,
                        sort_keys,
                        escape_html_safe,
                        canonical_zero,
                    )?;
                }
                if (indent > 0) {
                    out.appendByte('\n') catch return error.OutOfMemory;
                    JsonSerializer.appendIndent(out, depth * indent)?;
                }
                out.appendByte('}') catch return error.OutOfMemory;
            },
        }
    }

    /// Serializes a `JsonValue` into compact RFC 8259 JSON text.
    pub static fn stringify(allocator: std.mem.Allocator, val: JsonValue): ([]u8)! {
        let out = OwnedBytes.init(allocator);
        errdefer out.deinit();
        JsonSerializer.writeValueOpts(&out, allocator, val, 0, 0, false, false, false)?;
        return out.toOwnedSlice() catch return error.OutOfMemory;
    }

    /// Serializes a `JsonValue` with full `JsonSerializeOptions` control.
    pub static fn stringifyWithOptions(
        allocator: std.mem.Allocator,
        val: JsonValue,
        opts: JsonSerializeOptions,
    ): ([]u8)! {
        let out = OwnedBytes.init(allocator);
        errdefer out.deinit();
        JsonSerializer.writeValueOpts(
            &out,
            allocator,
            val,
            opts.indent_spaces as usize,
            0,
            opts.sort_keys,
            opts.escape_html_safe,
            false,
        )?;
        return out.toOwnedSlice() catch return error.OutOfMemory;
    }

    /// Serializes a `JsonValue` into pretty-printed JSON text using `indent` spaces per level.
    pub static fn stringifyPretty(allocator: std.mem.Allocator, val: JsonValue, indent: usize): ([]u8)! {
        const eff_indent = if (indent == 0) (2 as usize) else indent;
        let out = OwnedBytes.init(allocator);
        errdefer out.deinit();
        JsonSerializer.writeValueOpts(&out, allocator, val, eff_indent, 0, false, false, false)?;
        return out.toOwnedSlice() catch return error.OutOfMemory;
    }

    /// Serializes a `JsonValue` into deterministic RFC 8785 Canonical JSON (sorted keys, compact, `-0` -> `0`).
    pub static fn stringifyCanonical(allocator: std.mem.Allocator, val: JsonValue): ([]u8)! {
        let out = OwnedBytes.init(allocator);
        errdefer out.deinit();
        JsonSerializer.writeValueOpts(&out, allocator, val, 0, 0, true, false, true)?;
        return out.toOwnedSlice() catch return error.OutOfMemory;
    }
}
