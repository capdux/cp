// JSON serialization and deserialization for MiniJinja `Value`.
// Ported from `minijinja@3.1.0/src/value/{serialize.rs, deserialize.rs}` and `minijinja@3.1.0/src/json.rs`.

const std = @import("std");
import { OwnedBytes } from "cap:col";

import { isSpace, isDigit } from "cap:ascii";
import { encodeCodepoint } from "cap:utf8";
import { MjError, ErrorKind, Result } from "../error.cp";
import { writeJsonString, parseHexDigits } from "../utils.cp";
import { Value, ValueKind, NumberKind, SeqData, MapData } from "./value_core.cp";

/// Options for JSON serialization of a `Value`.
pub struct JsonSerializeOptions {
    /// Pretty-print with indentation (`indent_spaces > 0`).
    indent_spaces: usize = 0,
    /// Escape `<`, `>`, `&`, `'` as `\u00xx` so output is safe inside HTML `<script>` tags.
    html_safe: bool = true,
    /// Compact separators (`:` and `,`) when `indent_spaces == 0`.
    compact: bool = false,
}

/// Serializes a `Value` to JSON and appends it to `out`.
pub fn writeValueJson(
    alloc: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    val: Value,
    opts: JsonSerializeOptions,
    depth: usize,
)! {
    switch (val.kind_val) {
        .Undefined, .None => out.appendSlice(alloc, "null")?,
        .Bool => out.appendSlice(alloc, if (val.bool_val) "true" else "false")?,
        .Number => {
            switch (val.num_kind) {
                .I64 => {
                    const s = std.fmt.allocPrint(alloc, "{d}", .{val.i64_val})?;
                    defer { unsafe { alloc.free(s); } }
                    out.appendSlice(alloc, s)?;
                },
                .U64 => {
                    const s = std.fmt.allocPrint(alloc, "{d}", .{val.u64_val})?;
                    defer { unsafe { alloc.free(s); } }
                    out.appendSlice(alloc, s)?;
                },
                .F64 => {
                    if (std.math.isNan(val.f64_val) || std.math.isInf(val.f64_val)) {
                        out.appendSlice(alloc, "null")?;
                    } else {
                        const s = std.fmt.allocPrint(alloc, "{d}", .{val.f64_val})?;
                        defer { unsafe { alloc.free(s); } }
                        out.appendSlice(alloc, s)?;
                    }
                },
            }
        },
        .String => writeJsonString(alloc, out, val.str_val, opts.html_safe)?,
        .Bytes => {
            // Serialize bytes as JSON array of byte integers
            out.append(alloc, '[')?;
            let i: usize = 0;
            while (i < val.str_val.len) : (i += 1) {
                if (i > 0) out.append(alloc, ',')?;
                const s = std.fmt.allocPrint(alloc, "{d}", .{val.str_val[i]})?;
                defer { unsafe { alloc.free(s); } }
                out.appendSlice(alloc, s)?;
            }
            out.append(alloc, ']')?;
        },
        .Seq => {
            const items_opt = val.asSeqSlice();
            if (items_opt == null) {
                out.appendSlice(alloc, "[]")?;
                return;
            }
            const items = items_opt.?;
            if (items.len == 0) {
                out.appendSlice(alloc, "[]")?;
                return;
            }
            out.append(alloc, '[')?;
            let i: usize = 0;
            while (i < items.len) : (i += 1) {
                if (i > 0) {
                    if (opts.indent_spaces > 0) {
                        out.append(alloc, ',')?;
                    } else if (opts.compact) {
                        out.append(alloc, ',')?;
                    } else {
                        out.appendSlice(alloc, ", ")?;
                    }
                }
                if (opts.indent_spaces > 0) {
                    out.append(alloc, '\n')?;
                    appendIndent(alloc, out, (depth + 1) * opts.indent_spaces)?;
                }
                writeValueJson(alloc, out, items[i], opts, depth + 1)?;
            }
            if (opts.indent_spaces > 0) {
                out.append(alloc, '\n')?;
                appendIndent(alloc, out, depth * opts.indent_spaces)?;
            }
            out.append(alloc, ']')?;
        },
        .Map => {
            const entries_opt = val.asMapEntries();
            if (entries_opt == null) {
                out.appendSlice(alloc, "{}")?;
                return;
            }
            const entries = entries_opt.?;
            if (entries.len == 0) {
                out.appendSlice(alloc, "{}")?;
                return;
            }
            out.append(alloc, '{')?;
            let i: usize = 0;
            while (i < entries.len) : (i += 1) {
                if (i > 0) {
                    if (opts.indent_spaces > 0) {
                        out.append(alloc, ',')?;
                    } else if (opts.compact) {
                        out.append(alloc, ',')?;
                    } else {
                        out.appendSlice(alloc, ", ")?;
                    }
                }
                if (opts.indent_spaces > 0) {
                    out.append(alloc, '\n')?;
                    appendIndent(alloc, out, (depth + 1) * opts.indent_spaces)?;
                }
                if (ks := entries[i].key.asStr()) {
                    writeJsonString(alloc, out, ks, opts.html_safe)?;
                } else {
                    const key_json = valueToJsonAlloc(alloc, entries[i].key, JsonSerializeOptions{ html_safe: opts.html_safe, compact: true })?;
                    defer { unsafe { alloc.free(key_json); } }
                    writeJsonString(alloc, out, key_json, opts.html_safe)?;
                }
                if (opts.compact && opts.indent_spaces == 0) {
                    out.append(alloc, ':')?;
                } else {
                    out.appendSlice(alloc, ": ")?;
                }
                writeValueJson(alloc, out, entries[i].val, opts, depth + 1)?;
            }
            if (opts.indent_spaces > 0) {
                out.append(alloc, '\n')?;
                appendIndent(alloc, out, depth * opts.indent_spaces)?;
            }
            out.append(alloc, '}')?;
        },
        .Object => {
            writeJsonString(alloc, out, val.obj_kind.name(), opts.html_safe)?;
        },
    }
}

fn appendIndent(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), spaces: usize)! {
    let i: usize = 0;
    while (i < spaces) : (i += 1) {
        out.append(alloc, ' ')?;
    }
}

/// Serializes `val` to an owned JSON byte slice with the given options.
pub fn valueToJsonAlloc(alloc: std.mem.Allocator, val: Value, opts: JsonSerializeOptions): ([]u8)! {
    let buf = OwnedBytes.init(alloc);
    writeValueJson(alloc, *buf, val, opts, 0)?;
    return buf.toOwnedSlice();
}

/// Serializes `val` to compact JSON (not HTML-escaped).
pub fn valueToJson(alloc: std.mem.Allocator, val: Value): ([]u8)! {
    return valueToJsonAlloc(alloc, val, JsonSerializeOptions{
        indent_spaces: 0,
        html_safe: false,
        compact: true,
    });
}

/// Serializes `val` to pretty-printed JSON with `indent` spaces.
pub fn valueToJsonPretty(alloc: std.mem.Allocator, val: Value, indent: usize): ([]u8)! {
    return valueToJsonAlloc(alloc, val, JsonSerializeOptions{
        indent_spaces: indent,
        html_safe: false,
        compact: false,
    });
}

/// Recursive-descent JSON parser producing a MiniJinja `Value`.
pub struct JsonValueParser {
    src: []const u8,
    pos: usize = 0,
    depth: usize = 0,

    pub static fn init(src: []const u8): JsonValueParser {
        return JsonValueParser{ src: src, pos: 0, depth: 0 };
    }

    fn skipWs(*_) {
        while (_.pos < _.src.len && isSpace(_.src[_.pos])) : (_.pos += 1) {}
    }

    /// Parses a complete JSON document into a `Value`.
    pub fn parse(*_, alloc: std.mem.Allocator): Result(Value) {
        _.skipWs();
        const res = _.parseValue(alloc);
        if (res.isErr()) return res;
        _.skipWs();
        if (_.pos != _.src.len) {
            let v = res.unwrap();
            v.deinit(alloc);
            return Result(Value){ .Err = MjError.new(ErrorKind.CannotDeserialize, "trailing characters after JSON value") };
        }
        return res;
    }

    fn parseValue(*_, alloc: std.mem.Allocator): Result(Value) {
        _.skipWs();
        if (_.pos >= _.src.len) {
            return Result(Value){ .Err = MjError.new(ErrorKind.CannotDeserialize, "unexpected end of JSON input") };
        }
        if (_.depth > 128) {
            return Result(Value){ .Err = MjError.new(ErrorKind.CannotDeserialize, "JSON nesting depth limit exceeded") };
        }
        const b = _.src[_.pos];
        switch (b) {
            'n' => return _.parseNull(),
            't' => return _.parseTrue(),
            'f' => return _.parseFalse(),
            '"' => return _.parseString(alloc),
            '[' => return _.parseArray(alloc),
            '{' => return _.parseObject(alloc),
            '-', '0'...'9' => return _.parseNumber(),
            else => return Result(Value){ .Err = MjError.new(ErrorKind.CannotDeserialize, "unexpected character in JSON") },
        }
    }

    fn parseNull(*_): Result(Value) {
        if (_.pos + 4 <= _.src.len && std.mem.eql(u8, _.src[_.pos .. _.pos + 4], "null")) {
            _.pos += 4;
            return Result(Value){ .Ok = Value.none() };
        }
        return Result(Value){ .Err = MjError.new(ErrorKind.CannotDeserialize, "invalid null literal") };
    }

    fn parseTrue(*_): Result(Value) {
        if (_.pos + 4 <= _.src.len && std.mem.eql(u8, _.src[_.pos .. _.pos + 4], "true")) {
            _.pos += 4;
            return Result(Value){ .Ok = Value.fromBool(true) };
        }
        return Result(Value){ .Err = MjError.new(ErrorKind.CannotDeserialize, "invalid true literal") };
    }

    fn parseFalse(*_): Result(Value) {
        if (_.pos + 5 <= _.src.len && std.mem.eql(u8, _.src[_.pos .. _.pos + 5], "false")) {
            _.pos += 5;
            return Result(Value){ .Ok = Value.fromBool(false) };
        }
        return Result(Value){ .Err = MjError.new(ErrorKind.CannotDeserialize, "invalid false literal") };
    }

    fn parseString(*_, alloc: std.mem.Allocator): Result(Value) {
        _.pos += 1; // skip opening '"'
        let out = OwnedBytes.init(alloc);
        while (_.pos < _.src.len) {
            const b = _.src[_.pos];
            _.pos += 1;
            if (b == '"') {
                const owned = out.toOwnedSlice() catch {
                    out.deinit();
                    return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                };
                return Result(Value){ .Ok = Value.fromStrTake(owned) };
            }
            if (b == '\\') {
                if (_.pos >= _.src.len) {
                    out.deinit();
                    return Result(Value){ .Err = MjError.new(ErrorKind.CannotDeserialize, "unterminated string escape") };
                }
                const esc = _.src[_.pos];
                _.pos += 1;
                switch (esc) {
                    '"' => out.appendByte('"') catch {
                        out.deinit();
                        return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                    },
                    '\\' => out.appendByte('\\') catch {
                        out.deinit();
                        return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                    },
                    '/' => out.appendByte('/') catch {
                        out.deinit();
                        return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                    },
                    'b' => out.appendByte(0x08) catch {
                        out.deinit();
                        return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                    },
                    'f' => out.appendByte(0x0C) catch {
                        out.deinit();
                        return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                    },
                    'n' => out.appendByte('\n') catch {
                        out.deinit();
                        return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                    },
                    'r' => out.appendByte('\r') catch {
                        out.deinit();
                        return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                    },
                    't' => out.appendByte('\t') catch {
                        out.deinit();
                        return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                    },
                    'u' => {
                        if (_.pos + 4 > _.src.len) {
                            out.deinit();
                            return Result(Value){ .Err = MjError.new(ErrorKind.CannotDeserialize, "short \\u escape") };
                        }
                        const cp_opt = parseHexDigits(_.src[_.pos .. _.pos + 4]);
                        if (cp_opt == null) {
                            out.deinit();
                            return Result(Value){ .Err = MjError.new(ErrorKind.CannotDeserialize, "invalid \\u escape") };
                        }
                        _.pos += 4;
                        let enc: [4]u8 = [0, 0, 0, 0];
                        const n = encodeCodepoint(cp_opt.?, enc[0..4]);
                        if (n == 0) {
                            out.deinit();
                            return Result(Value){ .Err = MjError.new(ErrorKind.CannotDeserialize, "invalid codepoint") };
                        }
                        out.appendSlice(enc[0..n]) catch {
                            out.deinit();
                            return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                        };
                    },
                    else => {
                        out.deinit();
                        return Result(Value){ .Err = MjError.new(ErrorKind.CannotDeserialize, "unknown JSON escape") };
                    },
                }
            } else {
                out.appendByte(b) catch {
                    out.deinit();
                    return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                };
            }
        }
        out.deinit();
        return Result(Value){ .Err = MjError.new(ErrorKind.CannotDeserialize, "unterminated JSON string") };
    }

    fn parseNumber(*_): Result(Value) {
        const start = _.pos;
        let is_float = false;
        if (_.pos < _.src.len && _.src[_.pos] == '-') _.pos += 1;
        while (_.pos < _.src.len && isDigit(_.src[_.pos])) : (_.pos += 1) {}
        if (_.pos < _.src.len && _.src[_.pos] == '.') {
            is_float = true;
            _.pos += 1;
            while (_.pos < _.src.len && isDigit(_.src[_.pos])) : (_.pos += 1) {}
        }
        if (_.pos < _.src.len && (_.src[_.pos] == 'e' || _.src[_.pos] == 'E')) {
            is_float = true;
            _.pos += 1;
            if (_.pos < _.src.len && (_.src[_.pos] == '+' || _.src[_.pos] == '-')) _.pos += 1;
            while (_.pos < _.src.len && isDigit(_.src[_.pos])) : (_.pos += 1) {}
        }
        const slice = _.src[start.._.pos];
        if (is_float) {
            const f = std.fmt.parseFloat(f64, slice) catch {
                return Result(Value){ .Err = MjError.new(ErrorKind.CannotDeserialize, "invalid JSON float") };
            };
            return Result(Value){ .Ok = Value.fromF64(f) };
        }
        const n = std.fmt.parseInt(i64, slice, 10) catch {
            const f = std.fmt.parseFloat(f64, slice) catch {
                return Result(Value){ .Err = MjError.new(ErrorKind.CannotDeserialize, "invalid JSON integer") };
            };
            return Result(Value){ .Ok = Value.fromF64(f) };
        };
        return Result(Value){ .Ok = Value.fromI64(n) };
    }

    fn parseArray(*_, alloc: std.mem.Allocator): Result(Value) {
        _.pos += 1; // skip '['
        _.depth += 1;
        const seq = SeqData.create(alloc) catch {
            _.depth -= 1;
            return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
        };
        _.skipWs();
        if (_.pos < _.src.len && _.src[_.pos] == ']') {
            _.pos += 1;
            _.depth -= 1;
            return Result(Value){ .Ok = Value.fromSeqPtr(seq) };
        }
        while (true) {
            const elem_res = _.parseValue(alloc);
            if (elem_res.isErr()) {
                unsafe {
                    seq.deinit(alloc);
                    unsafe { alloc.destroy(seq); }
                }
                _.depth -= 1;
                return elem_res;
            }
            unsafe {
                seq.push(alloc, elem_res.unwrap()) catch {
                    seq.deinit(alloc);
                    unsafe { alloc.destroy(seq); }
                    _.depth -= 1;
                    return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                };
            }
            _.skipWs();
            if (_.pos < _.src.len && _.src[_.pos] == ',') {
                _.pos += 1;
                continue;
            }
            if (_.pos < _.src.len && _.src[_.pos] == ']') {
                _.pos += 1;
                _.depth -= 1;
                return Result(Value){ .Ok = Value.fromSeqPtr(seq) };
            }
            unsafe {
                seq.deinit(alloc);
                unsafe { alloc.destroy(seq); }
            }
            _.depth -= 1;
            return Result(Value){ .Err = MjError.new(ErrorKind.CannotDeserialize, "expected ',' or ']' in JSON array") };
        }
    }

    fn parseObject(*_, alloc: std.mem.Allocator): Result(Value) {
        _.pos += 1; // skip '{'
        _.depth += 1;
        const map = MapData.create(alloc) catch {
            _.depth -= 1;
            return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
        };
        _.skipWs();
        if (_.pos < _.src.len && _.src[_.pos] == '}') {
            _.pos += 1;
            _.depth -= 1;
            return Result(Value){ .Ok = Value.fromMapPtr(map) };
        }
        while (true) {
            _.skipWs();
            if (_.pos >= _.src.len || _.src[_.pos] != '"') {
                unsafe {
                    map.deinit(alloc);
                    unsafe { alloc.destroy(map); }
                }
                _.depth -= 1;
                return Result(Value){ .Err = MjError.new(ErrorKind.CannotDeserialize, "expected string key in JSON object") };
            }
            const key_res = _.parseString(alloc);
            if (key_res.isErr()) {
                unsafe {
                    map.deinit(alloc);
                    unsafe { alloc.destroy(map); }
                }
                _.depth -= 1;
                return key_res;
            }
            _.skipWs();
            if (_.pos >= _.src.len || _.src[_.pos] != ':') {
                let k = key_res.unwrap();
                k.deinit(alloc);
                unsafe {
                    map.deinit(alloc);
                    unsafe { alloc.destroy(map); }
                }
                _.depth -= 1;
                return Result(Value){ .Err = MjError.new(ErrorKind.CannotDeserialize, "expected ':' in JSON object") };
            }
            _.pos += 1;
            const val_res = _.parseValue(alloc);
            if (val_res.isErr()) {
                let k = key_res.unwrap();
                k.deinit(alloc);
                unsafe {
                    map.deinit(alloc);
                    unsafe { alloc.destroy(map); }
                }
                _.depth -= 1;
                return val_res;
            }
            unsafe {
                map.set(alloc, key_res.unwrap(), val_res.unwrap()) catch {
                    map.deinit(alloc);
                    unsafe { alloc.destroy(map); }
                    _.depth -= 1;
                    return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                };
            }
            _.skipWs();
            if (_.pos < _.src.len && _.src[_.pos] == ',') {
                _.pos += 1;
                continue;
            }
            if (_.pos < _.src.len && _.src[_.pos] == '}') {
                _.pos += 1;
                _.depth -= 1;
                return Result(Value){ .Ok = Value.fromMapPtr(map) };
            }
            unsafe {
                map.deinit(alloc);
                unsafe { alloc.destroy(map); }
            }
            _.depth -= 1;
            return Result(Value){ .Err = MjError.new(ErrorKind.CannotDeserialize, "expected ',' or '}' in JSON object") };
        }
    }
}

/// Parses a JSON string directly into a MiniJinja `Value`.
pub fn valueFromJson(alloc: std.mem.Allocator, src: []const u8): Result(Value) {
    let parser = JsonValueParser.init(src);
    return parser.parse(alloc);
}
