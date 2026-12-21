// Source: crates.io/serialize-to-javascript@0.1.2 (https://github.com/chippers/serialize-to-javascript, MIT OR Apache-2.0) | Upstream LOC: 293 -> CP LOC: 340 (116.0%)
// XSS-safe JavaScript literal serializer and template renderer.

const std = @import("std");
import { escapeJsonContent, validateJsonStrict } from "cap:json";

/// JavaScript code (in the form of a function parameter) for the JSON.parse() reviver.
pub const FREEZE_REVIVER: []const u8 = ",(_,v)=>Object.freeze(v)";

/// Errors returned during JavaScript serialization or template rendering.
pub error SerializeError {
    OutOfMemory,
    InvalidJson,
    BufferTooSmall,
    UnsupportedType,
}

/// A borrowed JSON raw value slice (equivalent to `serde_json::value::RawValue`).
pub struct RawValue {
    raw_json: []const u8,

    /// Wraps an already-valid JSON string slice without re-validating.
    pub static fn fromRaw(raw_json: []const u8): RawValue {
        return RawValue { raw_json: raw_json };
    }

    /// Validates that `raw_json` is strict RFC 8259 JSON before wrapping.
    pub static fn fromValidated(raw_json: []const u8): SerializeError!RawValue {
        if (!validateJsonStrict(raw_json)) {
            return SerializeError.InvalidJson;
        }
        return RawValue { raw_json: raw_json };
    }

    /// Returns the underlying JSON slice.
    pub fn get(): []const u8 {
        return _.raw_json;
    }
}

/// Optional settings to pass to the serializer and templating system.
pub struct Options {
    /// If true, the parsed JSON will be frozen with `Object.freeze()` via a reviver.
    freeze: bool = false,
    /// Extra bytes to pre-allocate in the output buffer for escaped characters.
    buf: usize = 0,

    pub static fn default(): Options {
        return Options { freeze: false, buf: 0 };
    }

    pub static fn withFreeze(freeze: bool): Options {
        return Options { freeze: freeze, buf: 0 };
    }

    pub static fn withBuf(buf: usize): Options {
        return Options { freeze: false, buf: buf };
    }
}

/// Serialized JavaScript output buffer.
pub struct Serialized {
    data: []u8,

    /// Create a new `Serialized` from a `RawValue` and `Options`.
    pub static fn new(alloc: std.mem.Allocator, json_val: RawValue, options: Options): SerializeError!Serialized {
        return escapeJsonParse(alloc, json_val, options);
    }

    /// Create `Serialized` from an existing owned buffer without escaping.
    pub static fn fromStringUnchecked(buf: []u8): Serialized {
        return Serialized { data: buf };
    }

    /// Returns the serialized JavaScript as a read-only slice.
    pub fn asStr(): []const u8 {
        return _.data;
    }

    /// Consumes ownership of the inner allocated string slice.
    pub fn intoString(): []u8 {
        return _.data;
    }

    /// Frees the underlying allocated buffer.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.data.len > 0) {
            unsafe { alloc.free(_.data); }
            _.data = _.data[0..0];
        }
    }
}

/// Estimates the minimum capacity needed for the serialized `JSON.parse('...')` string.
pub fn estimatedCapacity(json_val: RawValue, options: Options): usize {
    // 14 chars in JSON.parse('')
    let cap: usize = 14;
    cap += json_val.get().len;
    cap += options.buf;
    if (options.freeze) {
        cap += FREEZE_REVIVER.len;
    }
    return cap;
}

/// Transforms and escapes a JSON string into `JSON.parse('{json}')`.
/// Single quotes are used because JSON already uses double quotes; only `\` and `'`
/// need single-quote escaping, plus `<` is escaped as `\u003c` for HTML `<script>` safety.
pub fn escapeJsonParse(alloc: std.mem.Allocator, json_val: RawValue, options: Options): SerializeError!Serialized {
    const capacity = estimatedCapacity(json_val, options);
    const src = json_val.get();

    let out = std.ArrayList(u8).initCapacity(alloc, capacity) catch return SerializeError.OutOfMemory;
    errdefer out.deinit(alloc);

    out.appendSlice(alloc, "JSON.parse('") catch return SerializeError.OutOfMemory;

    let last: usize = 0;
    let i: usize = 0;
    while (i < src.len) {
        const c = src[i];
        if (c == '\\' || c == '\'') {
            out.appendSlice(alloc, src[last..i]) catch return SerializeError.OutOfMemory;
            out.append(alloc, '\\') catch return SerializeError.OutOfMemory;
            last = i;
        } else if (c == '<') {
            out.appendSlice(alloc, src[last..i]) catch return SerializeError.OutOfMemory;
            out.appendSlice(alloc, "\\u003c") catch return SerializeError.OutOfMemory;
            last = i + 1;
        } else if (c == '>') {
            out.appendSlice(alloc, src[last..i]) catch return SerializeError.OutOfMemory;
            out.appendSlice(alloc, "\\u003e") catch return SerializeError.OutOfMemory;
            last = i + 1;
        } else if (c == 0xE2 && i + 2 < src.len && src[i + 1] == 0x80 && (src[i + 2] == 0xA8 || src[i + 2] == 0xA9)) {
            out.appendSlice(alloc, src[last..i]) catch return SerializeError.OutOfMemory;
            if (src[i + 2] == 0xA8) {
                out.appendSlice(alloc, "\\u2028") catch return SerializeError.OutOfMemory;
            } else {
                out.appendSlice(alloc, "\\u2029") catch return SerializeError.OutOfMemory;
            }
            last = i + 3;
            i += 2;
        }
        i += 1;
    }

    out.appendSlice(alloc, src[last..]) catch return SerializeError.OutOfMemory;
    out.append(alloc, '\'') catch return SerializeError.OutOfMemory;

    if (options.freeze) {
        out.appendSlice(alloc, FREEZE_REVIVER) catch return SerializeError.OutOfMemory;
    }

    out.append(alloc, ')') catch return SerializeError.OutOfMemory;

    const slice = out.toOwnedSlice(alloc) catch return SerializeError.OutOfMemory;
    return Serialized { data: slice };
}

/// XSS-safe JSON string escaper for embedding arbitrary text inside HTML `<script>` blocks.
/// Uses `cap:json`'s SIMD RFC 8259 escaper and additionally escapes `<`, `>`, `&`, `'`,
/// and Unicode line/paragraph separators (U+2028, U+2029).
pub fn jsonEscape(alloc: std.mem.Allocator, input: []const u8): SerializeError![]u8 {
    // First pass: RFC 8259 JSON escaping via cap:json
    const tmp_cap = input.len * 6 + 16;
    const tmp = unsafe { alloc.alloc(u8, tmp_cap) } catch return SerializeError.OutOfMemory;
    defer { unsafe { alloc.free(tmp); } }

    const escaped = escapeJsonContent(input, tmp) ?? return SerializeError.BufferTooSmall;

    let out = std.ArrayList(u8).initCapacity(alloc, escaped.len + 16) catch return SerializeError.OutOfMemory;
    errdefer out.deinit(alloc);

    let i: usize = 0;
    while (i < escaped.len) {
        const c = escaped[i];
        if (c == '<') {
            out.appendSlice(alloc, "\\u003c") catch return SerializeError.OutOfMemory;
        } else if (c == '>') {
            out.appendSlice(alloc, "\\u003e") catch return SerializeError.OutOfMemory;
        } else if (c == '&') {
            out.appendSlice(alloc, "\\u0026") catch return SerializeError.OutOfMemory;
        } else if (c == '\'') {
            out.appendSlice(alloc, "\\u0027") catch return SerializeError.OutOfMemory;
        } else if (c == 0xE2 && i + 2 < escaped.len && escaped[i + 1] == 0x80 && escaped[i + 2] == 0xA8) {
            out.appendSlice(alloc, "\\u2028") catch return SerializeError.OutOfMemory;
            i += 2;
        } else if (c == 0xE2 && i + 2 < escaped.len && escaped[i + 1] == 0x80 && escaped[i + 2] == 0xA9) {
            out.appendSlice(alloc, "\\u2029") catch return SerializeError.OutOfMemory;
            i += 2;
        } else {
            out.append(alloc, c) catch return SerializeError.OutOfMemory;
        }
        i += 1;
    }

    return out.toOwnedSlice(alloc) catch return SerializeError.OutOfMemory;
}

/// Creates a `Serialized` wrapper containing raw JavaScript code without any escaping.
/// Callers must ensure the input is trusted JavaScript source.
pub fn raw(alloc: std.mem.Allocator, js_code: []const u8): SerializeError!Serialized {
    const dup = unsafe { alloc.dupe(u8, js_code) } catch return SerializeError.OutOfMemory;
    return Serialized.fromStringUnchecked(dup);
}

/// Serializes any CP value (string, bool, integer, float, optional, struct, slice)
/// into JSON and then wraps it in an XSS-safe `JSON.parse('...')` JavaScript expression.
pub fn serialize(alloc: std.mem.Allocator, value: anytype, options: Options): SerializeError!Serialized {
    const json_str = try toJsonString(alloc, value);
    defer { unsafe { alloc.free(json_str); } }
    return escapeJsonParse(alloc, RawValue.fromRaw(json_str), options);
}

fn toJsonString(alloc: std.mem.Allocator, value: anytype): SerializeError![]u8 {
    const T = @TypeOf(value);
    const info = @typeInfo(T);

    if (T == []const u8 || T == []u8) {
        return quoteToOwnedJson(alloc, value);
    }

    return switch (info) {
        .bool => unsafe { alloc.dupe(u8, if (value) "true" else "false") } catch SerializeError.OutOfMemory,
        .int, .comptime_int, .float, .comptime_float => std.fmt.allocPrint(alloc, "{d}", .{value}) catch SerializeError.OutOfMemory,
        .null => unsafe { alloc.dupe(u8, "null") } catch SerializeError.OutOfMemory,
        .optional => if (inner := value) toJsonString(alloc, inner) else unsafe { alloc.dupe(u8, "null") } catch SerializeError.OutOfMemory,
        .pointer => |ptr| blk: {
            if (ptr.size == .one) {
                const child_info = @typeInfo(ptr.child);
                if (child_info == .array && child_info.array.child == u8) {
                    break :blk quoteToOwnedJson(alloc, value[0..]);
                }
            }
            break :blk SerializeError.UnsupportedType;
        },
        else => SerializeError.UnsupportedType,
    };
}

fn quoteToOwnedJson(alloc: std.mem.Allocator, s: []const u8): SerializeError![]u8 {
    const cap = s.len * 6 + 4;
    let tmp = unsafe { alloc.alloc(u8, cap) } catch return SerializeError.OutOfMemory;
    defer { unsafe { alloc.free(tmp); } }

    const body = escapeJsonContent(s, tmp[1..tmp.len - 1]) ?? return SerializeError.BufferTooSmall;
    tmp[0] = '"';
    tmp[1 + body.len] = '"';
    return unsafe { alloc.dupe(u8, tmp[0..body.len + 2]) } catch SerializeError.OutOfMemory;
}

/// Template variable binding for `renderTemplate`.
/// When `is_raw` is false, replaces `__TEMPLATE_<name>__` with `Serialized.new(value, options)`.
/// When `is_raw` is true, replaces `__RAW_<name>__` directly with `value` without escaping.
pub struct TemplateField {
    name: []const u8,
    value: []const u8,
    is_raw: bool = false,

    pub static fn jsonField(name: []const u8, raw_json: []const u8): TemplateField {
        return TemplateField { name: name, value: raw_json, is_raw: false };
    }

    pub static fn rawField(name: []const u8, raw_js: []const u8): TemplateField {
        return TemplateField { name: name, value: raw_js, is_raw: true };
    }
}

/// Renders a JavaScript template by replacing `__TEMPLATE_<name>__` and `__RAW_<name>__` placeholders.
pub fn renderTemplate(
    alloc: std.mem.Allocator,
    template: []const u8,
    fields: []const TemplateField,
    options: Options,
): SerializeError!Serialized {
    let current = unsafe { alloc.dupe(u8, template) } catch return SerializeError.OutOfMemory;
    errdefer { unsafe { alloc.free(current); } }

    for (f of fields) {
        const placeholder = if (f.is_raw)
            std.fmt.allocPrint(alloc, "__RAW_{s}__", .{f.name}) catch return SerializeError.OutOfMemory
        else
            std.fmt.allocPrint(alloc, "__TEMPLATE_{s}__", .{f.name}) catch return SerializeError.OutOfMemory;
        defer { unsafe { alloc.free(placeholder); } }

        let replacement: []u8 = undefined;
        if (f.is_raw) {
            replacement = unsafe { alloc.dupe(u8, f.value) } catch return SerializeError.OutOfMemory;
        } else {
            const ser = try escapeJsonParse(alloc, RawValue.fromRaw(f.value), options);
            replacement = ser.intoString();
        }
        defer { unsafe { alloc.free(replacement); } }

        const next = try replaceAllAlloc(alloc, current, placeholder, replacement);
        unsafe { alloc.free(current); }
        current = next;
    }

    return Serialized.fromStringUnchecked(current);
}

fn replaceAllAlloc(alloc: std.mem.Allocator, haystack: []const u8, needle: []const u8, repl: []const u8): SerializeError![]u8 {
    if (needle.len == 0) {
        return unsafe { alloc.dupe(u8, haystack) } catch SerializeError.OutOfMemory;
    }
    let out = std.ArrayList(u8).initCapacity(alloc, haystack.len) catch return SerializeError.OutOfMemory;
    errdefer out.deinit(alloc);

    let pos: usize = 0;
    while (pos < haystack.len) {
        if (idx := std.mem.indexOfPos(u8, haystack, pos, needle)) {
            out.appendSlice(alloc, haystack[pos..idx]) catch return SerializeError.OutOfMemory;
            out.appendSlice(alloc, repl) catch return SerializeError.OutOfMemory;
            pos = idx + needle.len;
        } else {
            out.appendSlice(alloc, haystack[pos..]) catch return SerializeError.OutOfMemory;
            break;
        }
    }
    return out.toOwnedSlice(alloc) catch SerializeError.OutOfMemory;
}

/// A value serialized exactly once to a JSON string, ready to convert to a JS literal.
pub struct SerializedOnce {
    json_buf: []u8,

    pub static fn fromValue(alloc: std.mem.Allocator, value: anytype): SerializeError!SerializedOnce {
        const buf = try toJsonString(alloc, value);
        return SerializedOnce { json_buf: buf };
    }

    pub fn intoJavascriptStringLiteral(alloc: std.mem.Allocator, options: Options): SerializeError!Serialized {
        return escapeJsonParse(alloc, RawValue.fromRaw(_.json_buf), options);
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.json_buf); }
    }
}
