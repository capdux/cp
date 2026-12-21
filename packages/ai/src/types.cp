// Core AI SDK Types & Model Interfaces (1:1 port of ai@7.1.1 src/types/* & src/model/*).
// Includes JSONValue (with full recursive JSON parser, pretty/compact serializer, deep clone,
// equality, path lookup, and merge), FinishReason, LanguageModelUsage, CallWarning,
// ProviderMetadata, CallSettings, Sources, GeneratedFileData, and V2/V3 Model vtables:
// LanguageModelV2, EmbeddingModelV2, ImageModelV2, SpeechModelV2, TranscriptionModelV2,
// VideoModelV2, and RerankingModelV2.

import { strEq } from "cap:ascii";
import { AIError } from "./errors.cp";
import { HeaderPair, appendEscapedJsonString, eqlIgnoreCase, encodeBase64, decodeBase64, detectMediaType } from "./util.cp";
const std = @import("std");

import { OwnedBytes } from "cap:col";

// ============================================================================
// JSONValue — Dynamic JSON Representation, Parser & Serializer
// ============================================================================

pub enum JSONKind {
    Null,
    Bool,
    Int,
    Float,
    String,
    Array,
    Object,
}

pub struct JSONEntry {
    key: string,
    value: JSONValue,
}

pub struct JSONValue {
    kind: JSONKind = .Null,
    bool_val: bool = false,
    int_val: i64 = 0,
    float_val: f64 = 0.0,
    str_val: string = "",
    arr_val: []const JSONValue = [],
    obj_val: []const JSONEntry = [],

    pub static fn nil(): JSONValue {
        return JSONValue{ kind: .Null };
    }

    pub static fn fromBool(b: bool): JSONValue {
        return JSONValue{ kind: .Bool, bool_val: b };
    }

    pub static fn fromInt(n: i64): JSONValue {
        return JSONValue{ kind: .Int, int_val: n, float_val: @floatFromInt(n) };
    }

    pub static fn fromFloat(n: f64): JSONValue {
        return JSONValue{ kind: .Float, float_val: n };
    }

    pub static fn fromString(s: string): JSONValue {
        return JSONValue{ kind: .String, str_val: s };
    }

    pub static fn fromArray(items: []const JSONValue): JSONValue {
        return JSONValue{ kind: .Array, arr_val: items };
    }

    pub static fn fromObject(entries: []const JSONEntry): JSONValue {
        return JSONValue{ kind: .Object, obj_val: entries };
    }

    pub fn isNull(): bool { return _.kind == .Null; }
    pub fn isBool(): bool { return _.kind == .Bool; }
    pub fn isInt(): bool { return _.kind == .Int; }
    pub fn isFloat(): bool { return _.kind == .Float; }
    pub fn isNumber(): bool { return _.kind == .Int || _.kind == .Float; }
    pub fn isString(): bool { return _.kind == .String; }
    pub fn isArray(): bool { return _.kind == .Array; }
    pub fn isObject(): bool { return _.kind == .Object; }

    pub fn asBool(): bool? {
        if (_.kind == .Bool) return _.bool_val;
        return null;
    }

    pub fn asInt(): i64? {
        if (_.kind == .Int) return _.int_val;
        if (_.kind == .Float) return @intFromFloat(_.float_val);
        return null;
    }

    pub fn asFloat(): f64? {
        if (_.kind == .Float) return _.float_val;
        if (_.kind == .Int) return @floatFromInt(_.int_val);
        return null;
    }

    pub fn asString(): string? {
        if (_.kind == .String) return _.str_val;
        return null;
    }

    pub fn asArray(): ([]const JSONValue)? {
        if (_.kind == .Array) return _.arr_val;
        return null;
    }

    pub fn asObject(): ([]const JSONEntry)? {
        if (_.kind == .Object) return _.obj_val;
        return null;
    }

    pub fn getField(key: string): JSONValue? {
        if (_.kind != .Object) return null;
        for (e of _.obj_val) {
            if (strEq(e.key, key)) return e.value;
        }
        return null;
    }

    pub fn hasField(key: string): bool {
        return _.getField(key) != null;
    }

    pub fn getStringField(key: string): string? {
        if (v := _.getField(key)) {
            return v.asString();
        }
        return null;
    }

    pub fn getIntField(key: string): i64? {
        if (v := _.getField(key)) {
            return v.asInt();
        }
        return null;
    }

    pub fn getFloatField(key: string): f64? {
        if (v := _.getField(key)) {
            return v.asFloat();
        }
        return null;
    }

    pub fn getBoolField(key: string): bool? {
        if (v := _.getField(key)) {
            return v.asBool();
        }
        return null;
    }

    pub fn getIndex(idx: usize): JSONValue? {
        if (_.kind != .Array) return null;
        if (idx >= _.arr_val.len) return null;
        return _.arr_val[idx];
    }

    pub fn len(): usize {
        switch (_.kind) {
            .Array => return _.arr_val.len,
            .Object => return _.obj_val.len,
            .String => return _.str_val.len,
            else => return 0,
        }
    }

    pub fn eql(other: JSONValue): bool {
        return jsonEqual(_, other);
    }

    pub fn stringify(allocator: std.mem.Allocator): !string {
        return try stringifyJson(allocator, _);
    }

    pub fn stringifyPretty(allocator: std.mem.Allocator, indent: usize): !string {
        return try stringifyJsonPretty(allocator, _, indent);
    }
}

pub fn jsonKindName(kind: JSONKind): string {
    switch (kind) {
        .Null => return "null",
        .Bool => return "boolean",
        .Int => return "integer",
        .Float => return "number",
        .String => return "string",
        .Array => return "array",
        .Object => return "object",
    }
}

pub fn jsonEqual(a: JSONValue, b: JSONValue): bool {
    if (a.isNumber() && b.isNumber()) {
        let fa = a.asFloat().?;
        let fb = b.asFloat().?;
        return fa == fb;
    }
    if (a.kind != b.kind) return false;
    switch (a.kind) {
        .Null => return true,
        .Bool => return a.bool_val == b.bool_val,
        .Int => return a.int_val == b.int_val,
        .Float => return a.float_val == b.float_val,
        .String => return strEq(a.str_val, b.str_val),
        .Array => {
            if (a.arr_val.len != b.arr_val.len) return false;
            let i: usize = 0;
            while (i < a.arr_val.len) {
                if (!jsonEqual(a.arr_val[i], b.arr_val[i])) return false;
                i += 1;
            }
            return true;
        },
        .Object => {
            if (a.obj_val.len != b.obj_val.len) return false;
            for (ea of a.obj_val) {
                if (vb := b.getField(ea.key)) {
                    if (!jsonEqual(ea.value, vb)) return false;
                } else {
                    return false;
                }
            }
            return true;
        },
    }
}

pub fn cloneJson(allocator: std.mem.Allocator, val: JSONValue): !JSONValue {
    switch (val.kind) {
        .Null => return JSONValue.nil(),
        .Bool => return JSONValue.fromBool(val.bool_val),
        .Int => return JSONValue.fromInt(val.int_val),
        .Float => return JSONValue.fromFloat(val.float_val),
        .String => return JSONValue.fromString(try unsafe { allocator.dupe(u8, val.str_val) }),
        .Array => {
            let items = try unsafe { allocator.alloc(JSONValue, val.arr_val.len) };
            let i: usize = 0;
            while (i < val.arr_val.len) {
                items[i] = try cloneJson(allocator, val.arr_val[i]);
                i += 1;
            }
            return JSONValue.fromArray(items);
        },
        .Object => {
            let entries = try unsafe { allocator.alloc(JSONEntry, val.obj_val.len) };
            let i: usize = 0;
            while (i < val.obj_val.len) {
                entries[i] = JSONEntry{
                    key: try unsafe { allocator.dupe(u8, val.obj_val[i].key) },
                    value: try cloneJson(allocator, val.obj_val[i].value),
                };
                i += 1;
            }
            return JSONValue.fromObject(entries);
        },
    }
}

pub fn mergeJsonObjects(allocator: std.mem.Allocator, base: JSONValue, patch: JSONValue): !JSONValue {
    if (base.kind != .Object) return try cloneJson(allocator, patch);
    if (patch.kind != .Object) return try cloneJson(allocator, patch);
    let out = std.ArrayListUnmanaged(JSONEntry).empty;
    errdefer out.deinit(allocator);

    for (eb of base.obj_val) {
        if (vp := patch.getField(eb.key)) {
            let merged = if (eb.value.kind == .Object && vp.kind == .Object)
                try mergeJsonObjects(allocator, eb.value, vp)
            else
                try cloneJson(allocator, vp);
            try out.append(allocator, JSONEntry{
                key: try unsafe { allocator.dupe(u8, eb.key) },
                value: merged,
            });
        } else {
            try out.append(allocator, JSONEntry{
                key: try unsafe { allocator.dupe(u8, eb.key) },
                value: try cloneJson(allocator, eb.value),
            });
        }
    }
    for (ep of patch.obj_val) {
        if (!base.hasField(ep.key)) {
            try out.append(allocator, JSONEntry{
                key: try unsafe { allocator.dupe(u8, ep.key) },
                value: try cloneJson(allocator, ep.value),
            });
        }
    }
    return JSONValue.fromObject(try out.toOwnedSlice(allocator));
}

pub fn jsonGetPath(root: JSONValue, path: string): JSONValue? {
    if (path.len == 0) return root;
    let cur = root;
    let start: usize = 0;
    let i: usize = 0;
    while (i <= path.len) {
        if (i == path.len || path[i] == '.') {
            let seg = path[start..i];
            if (seg.len > 0) {
                if (cur.kind == .Object) {
                    if (next := cur.getField(seg)) {
                        cur = next;
                    } else {
                        return null;
                    }
                } else if (cur.kind == .Array) {
                    let idx = std.fmt.parseInt(usize, seg, 10) catch return null;
                    if (next := cur.getIndex(idx)) {
                        cur = next;
                    } else {
                        return null;
                    }
                } else {
                    return null;
                }
            }
            start = i + 1;
        }
        i += 1;
    }
    return cur;
}

// ============================================================================
// JSON Serializer (Compact & Pretty)
// ============================================================================

pub fn stringifyJson(allocator: std.mem.Allocator, val: JSONValue): !string {
    let buf = std.ArrayListUnmanaged(u8).empty;
    errdefer buf.deinit(allocator);
    try writeJsonCompact(allocator, &buf, val);
    return try buf.toOwnedSlice(allocator);
}

pub fn stringifyJsonPretty(allocator: std.mem.Allocator, val: JSONValue, indent: usize): !string {
    let buf = std.ArrayListUnmanaged(u8).empty;
    errdefer buf.deinit(allocator);
    try writeJsonPretty(allocator, &buf, val, indent, 0);
    return try buf.toOwnedSlice(allocator);
}

fn writeJsonCompact(allocator: std.mem.Allocator, buf: *std.ArrayListUnmanaged(u8), val: JSONValue)! {
    switch (val.kind) {
        .Null => try buf.appendSlice(allocator, "null"),
        .Bool => try buf.appendSlice(allocator, if (val.bool_val) "true" else "false"),
        .Int => {
            let s = try std.fmt.allocPrint(allocator, "{d}", .{val.int_val});
            defer { unsafe { allocator.free(s); } }
            try buf.appendSlice(allocator, s);
        },
        .Float => {
            if (std.math.isNan(val.float_val) || std.math.isInf(val.float_val)) {
                try buf.appendSlice(allocator, "null");
            } else {
                let s = try std.fmt.allocPrint(allocator, "{d}", .{val.float_val});
                defer { unsafe { allocator.free(s); } }
                try buf.appendSlice(allocator, s);
            }
        },
        .String => try appendEscapedJsonString(allocator, buf, val.str_val),
        .Array => {
            try buf.append(allocator, '[');
            let i: usize = 0;
            while (i < val.arr_val.len) {
                if (i > 0) try buf.append(allocator, ',');
                try writeJsonCompact(allocator, buf, val.arr_val[i]);
                i += 1;
            }
            try buf.append(allocator, ']');
        },
        .Object => {
            try buf.append(allocator, '{');
            let i: usize = 0;
            while (i < val.obj_val.len) {
                if (i > 0) try buf.append(allocator, ',');
                try appendEscapedJsonString(allocator, buf, val.obj_val[i].key);
                try buf.append(allocator, ':');
                try writeJsonCompact(allocator, buf, val.obj_val[i].value);
                i += 1;
            }
            try buf.append(allocator, '}');
        },
    }
}

fn writeIndent(allocator: std.mem.Allocator, buf: *std.ArrayListUnmanaged(u8), count: usize)! {
    let i: usize = 0;
    while (i < count) {
        try buf.append(allocator, ' ');
        i += 1;
    }
}

fn writeJsonPretty(
    allocator: std.mem.Allocator,
    buf: *std.ArrayListUnmanaged(u8),
    val: JSONValue,
    indent: usize,
    depth: usize
)! {
    switch (val.kind) {
        .Null, .Bool, .Int, .Float, .String => try writeJsonCompact(allocator, buf, val),
        .Array => {
            if (val.arr_val.len == 0) {
                try buf.appendSlice(allocator, "[]");
                return;
            }
            try buf.appendSlice(allocator, "[\n");
            let i: usize = 0;
            while (i < val.arr_val.len) {
                if (i > 0) try buf.appendSlice(allocator, ",\n");
                try writeIndent(allocator, buf, (depth + 1) * indent);
                try writeJsonPretty(allocator, buf, val.arr_val[i], indent, depth + 1);
                i += 1;
            }
            try buf.append(allocator, '\n');
            try writeIndent(allocator, buf, depth * indent);
            try buf.append(allocator, ']');
        },
        .Object => {
            if (val.obj_val.len == 0) {
                try buf.appendSlice(allocator, "{}");
                return;
            }
            try buf.appendSlice(allocator, "{\n");
            let i: usize = 0;
            while (i < val.obj_val.len) {
                if (i > 0) try buf.appendSlice(allocator, ",\n");
                try writeIndent(allocator, buf, (depth + 1) * indent);
                try appendEscapedJsonString(allocator, buf, val.obj_val[i].key);
                try buf.appendSlice(allocator, ": ");
                try writeJsonPretty(allocator, buf, val.obj_val[i].value, indent, depth + 1);
                i += 1;
            }
            try buf.append(allocator, '\n');
            try writeIndent(allocator, buf, depth * indent);
            try buf.append(allocator, '}');
        },
    }
}

// ============================================================================
// Recursive Descent JSON Parser
// ============================================================================

struct JsonParser {
    src: string,
    pos: usize = 0,
    depth: usize = 0,

    fn skipWs(*_) {
        while (_.pos < _.src.len) {
            let c = _.src[_.pos];
            if (c == ' ' || c == '\t' || c == '\n' || c == '\r') {
                _.pos += 1;
            } else {
                break;
            }
        }
    }

    fn peek(): u8? {
        if (_.pos >= _.src.len) return null;
        return _.src[_.pos];
    }

    fn parseValue(*_, allocator: std.mem.Allocator): !JSONValue {
        _.skipWs();
        if (_.depth > 128) return error.JsonDepthExceeded;
        let ch = _.peek();
        if (ch == null) return error.UnexpectedEndOfJson;
        switch (ch.?) {
            'n' => return try _.parseNull(),
            't', 'f' => return try _.parseBool(),
            '"' => return JSONValue.fromString(try _.parseString(allocator)),
            '[' => return try _.parseArray(allocator),
            '{' => return try _.parseObject(allocator),
            '-', '0'...'9' => return try _.parseNumber(),
            else => return error.InvalidJsonToken,
        }
    }

    fn parseNull(*_): !JSONValue {
        if (_.pos + 4 <= _.src.len && strEq(_.src[_.pos .. _.pos + 4], "null")) {
            _.pos += 4;
            return JSONValue.nil();
        }
        return error.InvalidJsonToken;
    }

    fn parseBool(*_): !JSONValue {
        if (_.pos + 4 <= _.src.len && strEq(_.src[_.pos .. _.pos + 4], "true")) {
            _.pos += 4;
            return JSONValue.fromBool(true);
        }
        if (_.pos + 5 <= _.src.len && strEq(_.src[_.pos .. _.pos + 5], "false")) {
            _.pos += 5;
            return JSONValue.fromBool(false);
        }
        return error.InvalidJsonToken;
    }

    fn parseString(*_, allocator: std.mem.Allocator): !string {
        if (_.pos >= _.src.len || _.src[_.pos] != '"') return error.ExpectedString;
        _.pos += 1;
        let buf = OwnedBytes.init(allocator);
        while (_.pos < _.src.len) {
            let c = _.src[_.pos];
            _.pos += 1;
            if (c == '"') {
                return try buf.toOwnedSlice();
            }
            if (c == '\\') {
                if (_.pos >= _.src.len) return error.UnterminatedEscape;
                let esc = _.src[_.pos];
                _.pos += 1;
                switch (esc) {
                    '"' => try buf.appendByte('"'),
                    '\\' => try buf.appendByte('\\'),
                    '/' => try buf.appendByte('/'),
                    'b' => try buf.appendByte(0x08),
                    'f' => try buf.appendByte(0x0C),
                    'n' => try buf.appendByte('\n'),
                    'r' => try buf.appendByte('\r'),
                    't' => try buf.appendByte('\t'),
                    'u' => {
                        if (_.pos + 4 > _.src.len) return error.InvalidUnicodeEscape;
                        let hex = _.src[_.pos .. _.pos + 4];
                        _.pos += 4;
                        let cp = std.fmt.parseInt(u21, hex, 16) catch return error.InvalidUnicodeEscape;
                        let utf8_buf: [4]u8 = [0, 0, 0, 0];
                        let n = std.unicode.utf8Encode(cp, &utf8_buf) catch return error.InvalidUnicodeEscape;
                        try buf.appendSlice(utf8_buf[0..n]);
                    },
                    else => return error.InvalidEscapeSequence,
                }
            } else {
                try buf.appendByte(c);
            }
        }
        return error.UnterminatedString;
    }

    fn parseNumber(*_): !JSONValue {
        let start = _.pos;
        let is_float: bool = false;
        if (_.pos < _.src.len && _.src[_.pos] == '-') _.pos += 1;
        if (_.pos >= _.src.len) return error.InvalidNumber;
        if (_.src[_.pos] == '0') {
            _.pos += 1;
        } else if (_.src[_.pos] >= '1' && _.src[_.pos] <= '9') {
            while (_.pos < _.src.len && _.src[_.pos] >= '0' && _.src[_.pos] <= '9') {
                _.pos += 1;
            }
        } else {
            return error.InvalidNumber;
        }
        if (_.pos < _.src.len && _.src[_.pos] == '.') {
            is_float = true;
            _.pos += 1;
            if (_.pos >= _.src.len || _.src[_.pos] < '0' || _.src[_.pos] > '9') {
                return error.InvalidNumber;
            }
            while (_.pos < _.src.len && _.src[_.pos] >= '0' && _.src[_.pos] <= '9') {
                _.pos += 1;
            }
        }
        if (_.pos < _.src.len && (_.src[_.pos] == 'e' || _.src[_.pos] == 'E')) {
            is_float = true;
            _.pos += 1;
            if (_.pos < _.src.len && (_.src[_.pos] == '+' || _.src[_.pos] == '-')) {
                _.pos += 1;
            }
            if (_.pos >= _.src.len || _.src[_.pos] < '0' || _.src[_.pos] > '9') {
                return error.InvalidNumber;
            }
            while (_.pos < _.src.len && _.src[_.pos] >= '0' && _.src[_.pos] <= '9') {
                _.pos += 1;
            }
        }
        let slice = _.src[start.._.pos];
        if (is_float) {
            let fv = std.fmt.parseFloat(f64, slice) catch return error.InvalidNumber;
            return JSONValue.fromFloat(fv);
        }
        if (iv := std.fmt.parseInt(i64, slice, 10) catch null) {
            return JSONValue.fromInt(iv);
        }
        let fv = std.fmt.parseFloat(f64, slice) catch return error.InvalidNumber;
        return JSONValue.fromFloat(fv);
    }

    fn parseArray(*_, allocator: std.mem.Allocator): !JSONValue {
        _.pos += 1; // '['
        _.depth += 1;
        defer _.depth -= 1;
        let items = std.ArrayListUnmanaged(JSONValue).empty;
        errdefer items.deinit(allocator);
        _.skipWs();
        if (_.pos < _.src.len && _.src[_.pos] == ']') {
            _.pos += 1;
            return JSONValue.fromArray(try items.toOwnedSlice(allocator));
        }
        while (true) {
            let val = try _.parseValue(allocator);
            try items.append(allocator, val);
            _.skipWs();
            if (_.pos >= _.src.len) return error.UnexpectedEndOfJson;
            if (_.src[_.pos] == ',') {
                _.pos += 1;
                continue;
            }
            if (_.src[_.pos] == ']') {
                _.pos += 1;
                return JSONValue.fromArray(try items.toOwnedSlice(allocator));
            }
            return error.ExpectedCommaOrBracket;
        }
    }

    fn parseObject(*_, allocator: std.mem.Allocator): !JSONValue {
        _.pos += 1; // '{'
        _.depth += 1;
        defer _.depth -= 1;
        let entries = std.ArrayListUnmanaged(JSONEntry).empty;
        errdefer entries.deinit(allocator);
        _.skipWs();
        if (_.pos < _.src.len && _.src[_.pos] == '}') {
            _.pos += 1;
            return JSONValue.fromObject(try entries.toOwnedSlice(allocator));
        }
        while (true) {
            _.skipWs();
            let key = try _.parseString(allocator);
            _.skipWs();
            if (_.pos >= _.src.len || _.src[_.pos] != ':') return error.ExpectedColon;
            _.pos += 1;
            let val = try _.parseValue(allocator);
            try entries.append(allocator, JSONEntry{ key: key, value: val });
            _.skipWs();
            if (_.pos >= _.src.len) return error.UnexpectedEndOfJson;
            if (_.src[_.pos] == ',') {
                _.pos += 1;
                continue;
            }
            if (_.src[_.pos] == '}') {
                _.pos += 1;
                return JSONValue.fromObject(try entries.toOwnedSlice(allocator));
            }
            return error.ExpectedCommaOrBrace;
        }
    }
}

pub fn parseJson(allocator: std.mem.Allocator, input: string): !JSONValue {
    let parser = JsonParser{ src: input };
    let val = try parser.parseValue(allocator);
    parser.skipWs();
    if (parser.pos != input.len) return error.TrailingJsonCharacters;
    return val;
}

// ============================================================================
// FinishReason, Usage, CallWarning, ProviderMetadata, Sources, GeneratedFile
// ============================================================================

pub enum FinishReason {
    Stop,
    Length,
    ContentFilter,
    ToolCalls,
    Error,
    Other,
    Unknown,
}

pub fn finishReasonName(r: FinishReason): string {
    switch (r) {
        .Stop => return "stop",
        .Length => return "length",
        .ContentFilter => return "content-filter",
        .ToolCalls => return "tool-calls",
        .Error => return "error",
        .Other => return "other",
        .Unknown => return "unknown",
    }
}

pub fn parseFinishReason(s: string): FinishReason {
    if (eqlIgnoreCase(s, "stop") || eqlIgnoreCase(s, "end_turn")) return .Stop;
    if (eqlIgnoreCase(s, "length") || eqlIgnoreCase(s, "max_tokens")) return .Length;
    if (eqlIgnoreCase(s, "content-filter") || eqlIgnoreCase(s, "content_filter")) return .ContentFilter;
    if (eqlIgnoreCase(s, "tool-calls") || eqlIgnoreCase(s, "tool_calls") || eqlIgnoreCase(s, "tool_use")) return .ToolCalls;
    if (eqlIgnoreCase(s, "error")) return .Error;
    if (eqlIgnoreCase(s, "other")) return .Other;
    return .Unknown;
}

pub struct InputTokenDetails {
    no_cache_tokens: u64 = 0,
    cache_read_tokens: u64 = 0,
    cache_write_tokens: u64 = 0,
}

pub struct OutputTokenDetails {
    text_tokens: u64 = 0,
    reasoning_tokens: u64 = 0,
}

pub struct LanguageModelUsage {
    input_tokens: u64 = 0,
    output_tokens: u64 = 0,
    total_tokens: u64 = 0,
    reasoning_tokens: u64 = 0,
    cached_input_tokens: u64 = 0,
    input_details: InputTokenDetails = InputTokenDetails{},
    output_details: OutputTokenDetails = OutputTokenDetails{},

    pub static fn zero(): LanguageModelUsage {
        return LanguageModelUsage{};
    }

    pub static fn create(input: u64, output: u64): LanguageModelUsage {
        return LanguageModelUsage{
            input_tokens: input,
            output_tokens: output,
            total_tokens: input + output,
            output_details: OutputTokenDetails{ text_tokens: output },
        };
    }

    pub fn add(other: LanguageModelUsage): LanguageModelUsage {
        return addLanguageModelUsage(_, other);
    }

    pub fn isEmpty(): bool {
        return _.input_tokens == 0 && _.output_tokens == 0 && _.total_tokens == 0;
    }
}

pub fn addLanguageModelUsage(a: LanguageModelUsage, b: LanguageModelUsage): LanguageModelUsage {
    return LanguageModelUsage{
        input_tokens: a.input_tokens + b.input_tokens,
        output_tokens: a.output_tokens + b.output_tokens,
        total_tokens: a.total_tokens + b.total_tokens,
        reasoning_tokens: a.reasoning_tokens + b.reasoning_tokens,
        cached_input_tokens: a.cached_input_tokens + b.cached_input_tokens,
        input_details: InputTokenDetails{
            no_cache_tokens: a.input_details.no_cache_tokens + b.input_details.no_cache_tokens,
            cache_read_tokens: a.input_details.cache_read_tokens + b.input_details.cache_read_tokens,
            cache_write_tokens: a.input_details.cache_write_tokens + b.input_details.cache_write_tokens,
        },
        output_details: OutputTokenDetails{
            text_tokens: a.output_details.text_tokens + b.output_details.text_tokens,
            reasoning_tokens: a.output_details.reasoning_tokens + b.output_details.reasoning_tokens,
        },
    };
}

pub struct EmbeddingModelUsage {
    tokens: u64 = 0,
}

pub enum CallWarningKind {
    UnsupportedSetting,
    UnsupportedTool,
    CompatibilityMode,
    Other,
}

pub struct CallWarning {
    kind: CallWarningKind = .Other,
    setting: string = "",
    tool_name: string = "",
    feature: string = "",
    details: string = "",
    message: string = "",

    pub static fn unsupportedSetting(setting: string, details: string): CallWarning {
        return CallWarning{ kind: .UnsupportedSetting, setting: setting, details: details };
    }

    pub static fn unsupportedTool(tool_name: string, details: string): CallWarning {
        return CallWarning{ kind: .UnsupportedTool, tool_name: tool_name, details: details };
    }

    pub static fn other(message: string): CallWarning {
        return CallWarning{ kind: .Other, message: message };
    }
}

pub struct ProviderMetadataEntry {
    provider: string,
    data: JSONValue = JSONValue.nil(),
}

pub struct ProviderMetadata {
    entries: []const ProviderMetadataEntry = [],

    pub static fn empty(): ProviderMetadata {
        return ProviderMetadata{};
    }

    pub fn get(provider: string): JSONValue? {
        for (e of _.entries) {
            if (strEq(e.provider, provider)) return e.data;
        }
        return null;
    }

    pub fn has(provider: string): bool {
        return _.get(provider) != null;
    }
}

pub struct ResponseMetadata {
    id: string = "",
    timestamp_ms: i64 = 0,
    model_id: string = "",
    headers: []const HeaderPair = [],
}

pub struct RequestMetadata {
    body: string = "",
}

pub enum SourceKind {
    Url,
    Document,
}

pub struct Source {
    kind: SourceKind = .Url,
    id: string = "",
    url: string = "",
    title: string = "",
    media_type: string = "",
    filename: string = "",
    provider_metadata: ProviderMetadata = ProviderMetadata.empty(),
}

pub struct GeneratedFile {
    base64_data: string = "",
    bytes: []const u8 = [],
    media_type: string = "application/octet-stream",

    pub static fn fromBytes(allocator: std.mem.Allocator, raw: []const u8, media_type: string): !GeneratedFile {
        let mt = if (media_type.len > 0) media_type else detectMediaType(raw);
        let b64 = try encodeBase64(allocator, raw);
        return GeneratedFile{
            base64_data: b64,
            bytes: raw,
            media_type: mt,
        };
    }

    pub static fn fromBase64(allocator: std.mem.Allocator, b64: string, media_type: string): !GeneratedFile {
        let raw = try decodeBase64(allocator, b64);
        let mt = if (media_type.len > 0) media_type else detectMediaType(raw);
        return GeneratedFile{
            base64_data: b64,
            bytes: raw,
            media_type: mt,
        };
    }

    pub fn byteLen(): usize {
        return _.bytes.len;
    }
}

// ============================================================================
// Call Settings & Model V2/V3 Specification Interfaces
// ============================================================================

pub struct CallSettings {
    max_output_tokens: u64? = null,
    temperature: f64? = null,
    top_p: f64? = null,
    top_k: u64? = null,
    presence_penalty: f64? = null,
    frequency_penalty: f64? = null,
    stop_sequences: []const string = [],
    seed: i64? = null,
    max_retries: usize = 2,
    headers: []const HeaderPair = [],
    timeout_ms: u64? = null,
}

pub struct ModelToolSpec {
    name: string,
    description: string = "",
    input_schema_json: string = "{}",
    strict: bool = false,
}

pub enum ModelToolChoiceKind {
    Auto,
    None,
    Required,
    Tool,
}

pub struct ModelToolChoice {
    kind: ModelToolChoiceKind = .Auto,
    tool_name: string = "",
}

pub enum ResponseFormatKind {
    Text,
    Json,
}

pub struct ModelResponseFormat {
    kind: ResponseFormatKind = .Text,
    schema_json: string = "",
    name: string = "",
    description: string = "",
}

pub struct ModelPromptMessage {
    role: string,
    content: string = "",
    tool_call_id: string = "",
    tool_name: string = "",
    tool_input_json: string = "",
    tool_output_json: string = "",
    is_error: bool = false,
}

pub struct LanguageModelV2CallOptions {
    system: string = "",
    prompt_messages: []const ModelPromptMessage = [],
    max_output_tokens: u64? = null,
    temperature: f64? = null,
    top_p: f64? = null,
    top_k: u64? = null,
    presence_penalty: f64? = null,
    frequency_penalty: f64? = null,
    stop_sequences: []const string = [],
    seed: i64? = null,
    tools: []const ModelToolSpec = [],
    tool_choice: ModelToolChoice = ModelToolChoice{},
    response_format: ModelResponseFormat = ModelResponseFormat{},
    headers: []const HeaderPair = [],
    provider_options: ProviderMetadata = ProviderMetadata.empty(),
}

pub enum ModelContentKind {
    Text,
    Reasoning,
    File,
    Source,
    ToolCall,
    ToolResult,
}

pub struct ModelContentPart {
    kind: ModelContentKind = .Text,
    text: string = "",
    tool_call_id: string = "",
    tool_name: string = "",
    input_json: string = "",
    output_json: string = "",
    is_error: bool = false,
    provider_executed: bool = false,
    media_type: string = "",
    data: []const u8 = [],
    source: Source? = null,
}

pub struct LanguageModelV2GenerateResult {
    content: []const ModelContentPart = [],
    finish_reason: FinishReason = .Stop,
    usage: LanguageModelUsage = LanguageModelUsage.zero(),
    warnings: []const CallWarning = [],
    request: RequestMetadata = RequestMetadata{},
    response: ResponseMetadata = ResponseMetadata{},
    provider_metadata: ProviderMetadata = ProviderMetadata.empty(),
    err_info: AIError? = null,
}

pub enum ModelStreamPartKind {
    StreamStart,
    ResponseMetadata,
    TextStart,
    TextDelta,
    TextEnd,
    ReasoningStart,
    ReasoningDelta,
    ReasoningEnd,
    ToolInputStart,
    ToolInputDelta,
    ToolInputEnd,
    ToolCall,
    ToolResult,
    File,
    Source,
    Finish,
    Raw,
    Error,
}

pub struct LanguageModelV2StreamPart {
    kind: ModelStreamPartKind = .TextDelta,
    id: string = "",
    delta: string = "",
    tool_call_id: string = "",
    tool_name: string = "",
    input_json: string = "",
    output_json: string = "",
    is_error: bool = false,
    finish_reason: FinishReason = .Unknown,
    usage: LanguageModelUsage = LanguageModelUsage.zero(),
    warnings: []const CallWarning = [],
    response_metadata: ResponseMetadata? = null,
    provider_metadata: ProviderMetadata = ProviderMetadata.empty(),
    error_message: string = "",
    media_type: string = "",
    data: []const u8 = [],
    source: Source? = null,
}

pub struct LanguageModelV2StreamResult {
    parts: []const LanguageModelV2StreamPart = [],
    request: RequestMetadata = RequestMetadata{},
    response: ResponseMetadata = ResponseMetadata{},
    err_info: AIError? = null,
}

pub type DoGenerateFn = fn (std.mem.Allocator, usize, LanguageModelV2CallOptions) LanguageModelV2GenerateResult ! anyerror;
pub type DoStreamFn = fn (std.mem.Allocator, usize, LanguageModelV2CallOptions) LanguageModelV2StreamResult ! anyerror;

pub struct LanguageModelV2 {
    specification_version: string = "v2",
    provider: string = "unknown",
    model_id: string = "unknown",
    ctx_id: usize = 0,
    do_generate: DoGenerateFn? = null,
    do_stream: DoStreamFn? = null,

    pub fn generate(allocator: std.mem.Allocator, opts: LanguageModelV2CallOptions): !LanguageModelV2GenerateResult {
        if (f := _.do_generate) {
            return try f(allocator, _.ctx_id, opts);
        }
        return error.DoGenerateNotImplemented;
    }

    pub fn stream(allocator: std.mem.Allocator, opts: LanguageModelV2CallOptions): !LanguageModelV2StreamResult {
        if (f := _.do_stream) {
            return try f(allocator, _.ctx_id, opts);
        }
        return error.DoStreamNotImplemented;
    }
}

// ============================================================================
// EmbeddingModelV2, ImageModelV2, SpeechModelV2, TranscriptionModelV2,
// VideoModelV2, RerankingModelV2
// ============================================================================

pub struct EmbeddingModelV2CallOptions {
    values: []const string = [],
    headers: []const HeaderPair = [],
    provider_options: ProviderMetadata = ProviderMetadata.empty(),
}

pub struct EmbeddingModelV2Result {
    embeddings: []const []const f64 = [],
    usage: EmbeddingModelUsage = EmbeddingModelUsage{},
    warnings: []const CallWarning = [],
    provider_metadata: ProviderMetadata = ProviderMetadata.empty(),
    response: ResponseMetadata = ResponseMetadata{},
    err_info: AIError? = null,
}

pub type DoEmbedFn = fn (std.mem.Allocator, usize, EmbeddingModelV2CallOptions) EmbeddingModelV2Result ! anyerror;

pub struct EmbeddingModelV2 {
    specification_version: string = "v2",
    provider: string = "unknown",
    model_id: string = "unknown",
    max_embeddings_per_call: usize? = null,
    supports_parallel_calls: bool = true,
    ctx_id: usize = 0,
    do_embed: DoEmbedFn? = null,

    pub fn embedBatch(allocator: std.mem.Allocator, opts: EmbeddingModelV2CallOptions): !EmbeddingModelV2Result {
        if (f := _.do_embed) {
            return try f(allocator, _.ctx_id, opts);
        }
        return error.DoEmbedNotImplemented;
    }
}

pub struct ImageModelV2CallOptions {
    prompt: string = "",
    n: usize = 1,
    size: string = "",
    aspect_ratio: string = "",
    seed: i64? = null,
    headers: []const HeaderPair = [],
    provider_options: ProviderMetadata = ProviderMetadata.empty(),
}

pub struct ImageModelV2Result {
    images_bytes: []const []const u8 = [],
    images_base64: []const string = [],
    media_type: string = "image/png",
    warnings: []const CallWarning = [],
    response: ResponseMetadata = ResponseMetadata{},
    provider_metadata: ProviderMetadata = ProviderMetadata.empty(),
    err_info: AIError? = null,
}

pub type DoGenerateImageFn = fn (std.mem.Allocator, usize, ImageModelV2CallOptions) ImageModelV2Result ! anyerror;

pub struct ImageModelV2 {
    specification_version: string = "v2",
    provider: string = "unknown",
    model_id: string = "unknown",
    max_images_per_call: usize = 1,
    ctx_id: usize = 0,
    do_generate: DoGenerateImageFn? = null,
}

pub struct SpeechModelV2CallOptions {
    text: string = "",
    voice: string = "",
    output_format: string = "mp3",
    instructions: string = "",
    speed: f64? = null,
    language: string = "",
    headers: []const HeaderPair = [],
    provider_options: ProviderMetadata = ProviderMetadata.empty(),
}

pub struct SpeechModelV2Result {
    audio_bytes: []const u8 = [],
    audio_base64: string = "",
    media_type: string = "audio/mpeg",
    warnings: []const CallWarning = [],
    response: ResponseMetadata = ResponseMetadata{},
    provider_metadata: ProviderMetadata = ProviderMetadata.empty(),
    err_info: AIError? = null,
}

pub type DoGenerateSpeechFn = fn (std.mem.Allocator, usize, SpeechModelV2CallOptions) SpeechModelV2Result ! anyerror;

pub struct SpeechModelV2 {
    specification_version: string = "v2",
    provider: string = "unknown",
    model_id: string = "unknown",
    ctx_id: usize = 0,
    do_generate: DoGenerateSpeechFn? = null,
}

pub struct TranscriptionModelV2CallOptions {
    audio_bytes: []const u8 = [],
    media_type: string = "audio/mpeg",
    language: string = "",
    prompt: string = "",
    headers: []const HeaderPair = [],
    provider_options: ProviderMetadata = ProviderMetadata.empty(),
}

pub struct ModelTranscriptSegment {
    text: string = "",
    start_second: f64 = 0.0,
    end_second: f64 = 0.0,
}

pub struct TranscriptionModelV2Result {
    text: string = "",
    segments: []const ModelTranscriptSegment = [],
    language: string = "",
    duration_in_seconds: f64? = null,
    warnings: []const CallWarning = [],
    response: ResponseMetadata = ResponseMetadata{},
    provider_metadata: ProviderMetadata = ProviderMetadata.empty(),
    err_info: AIError? = null,
}

pub type DoTranscribeFn = fn (std.mem.Allocator, usize, TranscriptionModelV2CallOptions) TranscriptionModelV2Result ! anyerror;

pub struct TranscriptionModelV2 {
    specification_version: string = "v2",
    provider: string = "unknown",
    model_id: string = "unknown",
    ctx_id: usize = 0,
    do_generate: DoTranscribeFn? = null,
}

pub struct VideoModelV2CallOptions {
    prompt: string = "",
    n: usize = 1,
    aspect_ratio: string = "16:9",
    resolution: string = "1280x720",
    duration_seconds: f64 = 5.0,
    fps: u32 = 24,
    seed: i64? = null,
    headers: []const HeaderPair = [],
    provider_options: ProviderMetadata = ProviderMetadata.empty(),
}

pub struct VideoModelV2Result {
    videos_bytes: []const []const u8 = [],
    media_type: string = "video/mp4",
    duration_seconds: f64 = 5.0,
    fps: u32 = 24,
    warnings: []const CallWarning = [],
    response: ResponseMetadata = ResponseMetadata{},
    provider_metadata: ProviderMetadata = ProviderMetadata.empty(),
    err_info: AIError? = null,
}

pub type DoGenerateVideoFn = fn (std.mem.Allocator, usize, VideoModelV2CallOptions) VideoModelV2Result ! anyerror;

pub struct VideoModelV2 {
    specification_version: string = "v2",
    provider: string = "unknown",
    model_id: string = "unknown",
    ctx_id: usize = 0,
    do_generate: DoGenerateVideoFn? = null,
}

pub struct RerankingModelV2CallOptions {
    query: string = "",
    documents: []const string = [],
    top_n: usize? = null,
    headers: []const HeaderPair = [],
    provider_options: ProviderMetadata = ProviderMetadata.empty(),
}

pub struct ModelRankedItem {
    index: usize = 0,
    relevance_score: f64 = 0.0,
}

pub struct RerankingModelV2Result {
    ranking: []const ModelRankedItem = [],
    warnings: []const CallWarning = [],
    response: ResponseMetadata = ResponseMetadata{},
    provider_metadata: ProviderMetadata = ProviderMetadata.empty(),
    err_info: AIError? = null,
}

pub type DoRerankFn = fn (std.mem.Allocator, usize, RerankingModelV2CallOptions) RerankingModelV2Result ! anyerror;

pub struct RerankingModelV2 {
    specification_version: string = "v2",
    provider: string = "unknown",
    model_id: string = "unknown",
    ctx_id: usize = 0,
    do_rerank: DoRerankFn? = null,
}
