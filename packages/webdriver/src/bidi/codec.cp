// Source: Pure-CP W3C WebDriver BiDi JSON codec, frame parser/encoder & strict validators.
// packages/webdriver-bidi/src/codec.cp

import { JSON, JsonValue, JsonField, JsonTag } from "cap:json";
import {
    BidiErrorCode,
    BidiError,
    BidiMessageKind,
    BidiCommand,
    BidiCommandResponse,
    BidiErrorResponse,
    BidiEvent,
    BidiMessage,
    MAX_SAFE_INTEGER,
} from "./types.cp";

// ---------------------------------------------------------------------------
// JsonValue lightweight constructors & object mutators
// ---------------------------------------------------------------------------

pub fn jsonNull(): JsonValue {
    return JsonValue{ tag: .Null };
}

pub fn jsonBool(v: bool): JsonValue {
    return JsonValue{ tag: .Bool, bool_val: v };
}

pub fn jsonNumber(v: f64): JsonValue {
    return JsonValue{ tag: .Number, num_val: v };
}

pub fn jsonInt(v: i64): JsonValue {
    return JsonValue{ tag: .Number, num_val: v as f64 };
}

pub fn jsonUint(v: u64): JsonValue {
    return JsonValue{ tag: .Number, num_val: v as f64 };
}

pub fn jsonStr(s: []const u8): JsonValue {
    return JsonValue{ tag: .String, str_val: s };
}

pub fn jsonArray(items: []JsonValue): JsonValue {
    return JsonValue{ tag: .Array, arr_val: items };
}

pub fn jsonObject(fields: []JsonField): JsonValue {
    return JsonValue{ tag: .Object, obj_val: fields };
}

pub fn jsonEmptyObject(): JsonValue {
    return JsonValue{ tag: .Object, obj_val: [] };
}

pub fn jsonEmptyArray(): JsonValue {
    return JsonValue{ tag: .Array, arr_val: [] };
}

/// Builder for constructing JSON objects without boilerplate slice sizing.
pub struct JsonObjectBuilder {
    allocator: std.mem.Allocator,
    fields: std.ArrayListUnmanaged(JsonField) = .empty,

    pub static fn init(allocator: std.mem.Allocator): JsonObjectBuilder {
        return JsonObjectBuilder{
            allocator: allocator,
            fields: .empty,
        };
    }

    pub fn put(*_, key: []const u8, value: JsonValue): void! {
        // Update existing key in place if present
        let i: usize = 0;
        while (i < _.fields.items.len) : (i += 1) {
            if (std.mem.eql(u8, _.fields.items[i].key, key)) {
                _.fields.items[i].value = value;
                return;
            }
        }
        try _.fields.append(_.allocator, JsonField{ key: key, value: value });
    }

    pub fn putStr(*_, key: []const u8, value: []const u8): void! {
        try _.put(key, jsonStr(value));
    }

    pub fn putBool(*_, key: []const u8, value: bool): void! {
        try _.put(key, jsonBool(value));
    }

    pub fn putUint(*_, key: []const u8, value: u64): void! {
        try _.put(key, jsonUint(value));
    }

    pub fn putInt(*_, key: []const u8, value: i64): void! {
        try _.put(key, jsonInt(value));
    }

    pub fn putNull(*_, key: []const u8): void! {
        try _.put(key, jsonNull());
    }

    pub fn build(*_): JsonValue! {
        const owned = try _.fields.toOwnedSlice(_.allocator);
        return jsonObject(owned);
    }
}

/// Returns a new JsonValue object with `"goog:channel"` attached when `channel` is non-null.
pub fn bidiMessageWithChannel(allocator: std.mem.Allocator, message: JsonValue, channel: ([]const u8)?): JsonValue! {
    const ch = channel orelse return message;
    if (ch.len == 0 || !message.isObject()) return message;
    const orig = message.asObject() orelse return message;
    let b = JsonObjectBuilder.init(allocator);
    for (f of orig) {
        try b.put(f.key, f.value);
    }
    try b.putStr("goog:channel", ch);
    return try b.build();
}

// ---------------------------------------------------------------------------
// Strict JSON validation helpers (matching W3C WebDriver BiDi & moli rules)
// ---------------------------------------------------------------------------

pub fn jsonAsExactUint(v: JsonValue): u64? {
    if (!v.isNumber()) return null;
    const n = v.num_val;
    if (std.math.isNan(n) || std.math.isInf(n)) return null;
    if (n < 0.0) return null;
    if (@floor(n) != n) return null;
    if (n > (MAX_SAFE_INTEGER as f64)) return null;
    return n as u64;
}

pub fn jsonAsExactInt(v: JsonValue): i64? {
    if (!v.isNumber()) return null;
    const n = v.num_val;
    if (std.math.isNan(n) || std.math.isInf(n)) return null;
    if (@floor(n) != n) return null;
    const max_f: f64 = MAX_SAFE_INTEGER as f64;
    if (n > max_f || n < -max_f) return null;
    return n as i64;
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct StrResult {
    ok: bool = false,
    value: []const u8 = "",
    err: BidiError = .{},
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct OptStrResult {
    ok: bool = false,
    value: ([]const u8)? = null,
    err: BidiError = .{},
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct BoolResult {
    ok: bool = false,
    value: bool = false,
    err: BidiError = .{},
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct OptBoolResult {
    ok: bool = false,
    value: bool? = null,
    err: BidiError = .{},
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct UintResult {
    ok: bool = false,
    value: u64 = 0,
    err: BidiError = .{},
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct OptUintResult {
    ok: bool = false,
    value: u64? = null,
    err: BidiError = .{},
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct IntResult {
    ok: bool = false,
    value: i64 = 0,
    err: BidiError = .{},
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct StrArrayResult {
    ok: bool = false,
    values: [][]const u8 = [],
    err: BidiError = .{},
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct OptStrArrayResult {
    ok: bool = false,
    has_value: bool = false,
    values: [][]const u8 = [],
    err: BidiError = .{},
}

pub fn requiredString(obj: JsonValue, key: []const u8): StrResult {
    const val = obj.get(key) orelse {
        return StrResult{ ok: false, err: BidiError.init(.InvalidArgument, "missing required string field") };
    };
    const s = val.asString() orelse {
        return StrResult{ ok: false, err: BidiError.init(.InvalidArgument, "field must be a string") };
    };
    return StrResult{ ok: true, value: s };
}

pub fn requiredNonEmptyString(obj: JsonValue, key: []const u8): StrResult {
    const res = requiredString(obj, key);
    if (!res.ok) return res;
    if (res.value.len == 0) {
        return StrResult{ ok: false, err: BidiError.init(.InvalidArgument, "field must be a non-empty string") };
    }
    return res;
}

pub fn optionalString(obj: JsonValue, key: []const u8): OptStrResult {
    const val = obj.get(key) orelse {
        return OptStrResult{ ok: true, value: null };
    };
    const s = val.asString() orelse {
        return OptStrResult{ ok: false, err: BidiError.init(.InvalidArgument, "optional field must be a string") };
    };
    return OptStrResult{ ok: true, value: s };
}

pub fn optionalNullableString(obj: JsonValue, key: []const u8): OptStrResult {
    const val = obj.get(key) orelse {
        return OptStrResult{ ok: true, value: null };
    };
    if (val.isNull()) return OptStrResult{ ok: true, value: null };
    const s = val.asString() orelse {
        return OptStrResult{ ok: false, err: BidiError.init(.InvalidArgument, "optional field must be a string or null") };
    };
    return OptStrResult{ ok: true, value: s };
}

pub fn optionalBool(obj: JsonValue, key: []const u8): OptBoolResult {
    const val = obj.get(key) orelse {
        return OptBoolResult{ ok: true, value: null };
    };
    const b = val.asBool() orelse {
        return OptBoolResult{ ok: false, err: BidiError.init(.InvalidArgument, "optional field must be a boolean") };
    };
    return OptBoolResult{ ok: true, value: b };
}

pub fn requiredBool(obj: JsonValue, key: []const u8): BoolResult {
    const val = obj.get(key) orelse {
        return BoolResult{ ok: false, err: BidiError.init(.InvalidArgument, "missing required boolean field") };
    };
    const b = val.asBool() orelse {
        return BoolResult{ ok: false, err: BidiError.init(.InvalidArgument, "field must be a boolean") };
    };
    return BoolResult{ ok: true, value: b };
}

pub fn optionalUint(obj: JsonValue, key: []const u8): OptUintResult {
    const val = obj.get(key) orelse {
        return OptUintResult{ ok: true, value: null };
    };
    const u = jsonAsExactUint(val) orelse {
        return OptUintResult{ ok: false, err: BidiError.init(.InvalidArgument, "field must be a non-negative integer") };
    };
    return OptUintResult{ ok: true, value: u };
}

pub fn requiredInt(obj: JsonValue, key: []const u8): IntResult {
    const val = obj.get(key) orelse {
        return IntResult{ ok: false, err: BidiError.init(.InvalidArgument, "missing required integer field") };
    };
    const n = jsonAsExactInt(val) orelse {
        return IntResult{ ok: false, err: BidiError.init(.InvalidArgument, "field must be an integer") };
    };
    return IntResult{ ok: true, value: n };
}

pub fn requiredNonEmptyStringArray(allocator: std.mem.Allocator, obj: JsonValue, key: []const u8): StrArrayResult! {
    const val = obj.get(key) orelse {
        return StrArrayResult{ ok: false, err: BidiError.init(.InvalidArgument, "missing required string array field") };
    };
    const arr = val.asArray() orelse {
        return StrArrayResult{ ok: false, err: BidiError.init(.InvalidArgument, "field must be an array") };
    };
    if (arr.len == 0) {
        return StrArrayResult{ ok: false, err: BidiError.init(.InvalidArgument, "array must not be empty") };
    }
    let out = try unsafe { allocator.alloc([]const u8, arr.len) };
    let i: usize = 0;
    while (i < arr.len) : (i += 1) {
        const s = arr[i].asString() orelse {
            return StrArrayResult{ ok: false, err: BidiError.init(.InvalidArgument, "array entries must be strings") };
        };
        if (s.len == 0) {
            return StrArrayResult{ ok: false, err: BidiError.init(.InvalidArgument, "array entries must be non-empty strings") };
        }
        out[i] = s;
    }
    return StrArrayResult{ ok: true, values: out };
}

pub fn optionalNonEmptyStringArray(allocator: std.mem.Allocator, obj: JsonValue, key: []const u8): OptStrArrayResult! {
    const val = obj.get(key) orelse {
        return OptStrArrayResult{ ok: true, has_value: false, values: [] };
    };
    const arr = val.asArray() orelse {
        return OptStrArrayResult{ ok: false, err: BidiError.init(.InvalidArgument, "field must be an array") };
    };
    if (arr.len == 0) {
        return OptStrArrayResult{ ok: false, err: BidiError.init(.InvalidArgument, "array must not be empty") };
    }
    let out = try unsafe { allocator.alloc([]const u8, arr.len) };
    let i: usize = 0;
    while (i < arr.len) : (i += 1) {
        const s = arr[i].asString() orelse {
            return OptStrArrayResult{ ok: false, err: BidiError.init(.InvalidArgument, "array entries must be strings") };
        };
        if (s.len == 0) {
            return OptStrArrayResult{ ok: false, err: BidiError.init(.InvalidArgument, "array entries must be non-empty strings") };
        }
        out[i] = s;
    }
    return OptStrArrayResult{ ok: true, has_value: true, values: out };
}

pub fn optionalStringArray(allocator: std.mem.Allocator, obj: JsonValue, key: []const u8): OptStrArrayResult! {
    const val = obj.get(key) orelse {
        return OptStrArrayResult{ ok: true, has_value: false, values: [] };
    };
    const arr = val.asArray() orelse {
        return OptStrArrayResult{ ok: false, err: BidiError.init(.InvalidArgument, "field must be an array") };
    };
    let out = try unsafe { allocator.alloc([]const u8, arr.len) };
    let i: usize = 0;
    while (i < arr.len) : (i += 1) {
        const s = arr[i].asString() orelse {
            return OptStrArrayResult{ ok: false, err: BidiError.init(.InvalidArgument, "array entries must be strings") };
        };
        out[i] = s;
    }
    return OptStrArrayResult{ ok: true, has_value: true, values: out };
}

/// Validates a W3C WebDriver BiDi `network.BytesValue` (`{ type: "string" | "base64", value: string }`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct BidiBytesValue {
    is_base64: bool = false,
    value: []const u8 = "",
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct BytesValueResult {
    ok: bool = false,
    bytes: BidiBytesValue = .{},
    err: BidiError = .{},
}

pub fn parseBytesValue(val: JsonValue): BytesValueResult {
    if (!val.isObject()) {
        return BytesValueResult{ ok: false, err: BidiError.init(.InvalidArgument, "BytesValue must be an object") };
    }
    const t_res = requiredString(val, "type");
    if (!t_res.ok) return BytesValueResult{ ok: false, err: t_res.err };
    const v_res = requiredString(val, "value");
    if (!v_res.ok) return BytesValueResult{ ok: false, err: v_res.err };
    if (std.mem.eql(u8, t_res.value, "string")) {
        return BytesValueResult{
            ok: true,
            bytes: BidiBytesValue{ is_base64: false, value: v_res.value },
        };
    }
    if (std.mem.eql(u8, t_res.value, "base64")) {
        return BytesValueResult{
            ok: true,
            bytes: BidiBytesValue{ is_base64: true, value: v_res.value },
        };
    }
    return BytesValueResult{
        ok: false,
        err: BidiError.init(.InvalidArgument, "BytesValue type must be string or base64"),
    };
}

pub fn encodeBytesValue(allocator: std.mem.Allocator, bv: BidiBytesValue): JsonValue! {
    let b = JsonObjectBuilder.init(allocator);
    try b.putStr("type", if (bv.is_base64) "base64" else "string");
    try b.putStr("value", bv.value);
    return try b.build();
}

// ---------------------------------------------------------------------------
// Core BiDi message frame parsing & encoding
// ---------------------------------------------------------------------------

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct CommandParseResult {
    ok: bool = false,
    command: BidiCommand = .{},
    err: BidiError = .{},
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct MessageParseResult {
    ok: bool = false,
    message: BidiMessage = .{},
    err: BidiError = .{},
}

/// Strictly parses a `JsonValue` into a `BidiCommand` (`{ id, method, params, [goog:channel] }`).
pub fn parseBidiCommandValue(val: JsonValue): CommandParseResult {
    if (!val.isObject()) {
        return CommandParseResult{
            ok: false,
            err: BidiError.init(.InvalidArgument, "BiDi command must be an object"),
        };
    }
    const id_val = val.get("id") orelse {
        return CommandParseResult{
            ok: false,
            err: BidiError.init(.InvalidArgument, "id must be a uint"),
        };
    };
    const id = jsonAsExactUint(id_val) orelse {
        return CommandParseResult{
            ok: false,
            err: BidiError.init(.InvalidArgument, "id must be a uint"),
        };
    };
    const method_val = val.get("method") orelse {
        return CommandParseResult{
            ok: false,
            err: BidiError.init(.InvalidArgument, "method must be a non-empty string"),
        };
    };
    const method = method_val.asString() orelse {
        return CommandParseResult{
            ok: false,
            err: BidiError.init(.InvalidArgument, "method must be a non-empty string"),
        };
    };
    if (method.len == 0) {
        return CommandParseResult{
            ok: false,
            err: BidiError.init(.InvalidArgument, "method must be a non-empty string"),
        };
    }
    let params = jsonEmptyObject();
    if (p := val.get("params")) {
        if (!p.isObject()) {
            return CommandParseResult{
                ok: false,
                err: BidiError.init(.InvalidArgument, "params must be an object"),
            };
        }
        params = p;
    }
    let channel: ([]const u8)? = null;
    if (ch_val := val.get("goog:channel")) {
        const ch = ch_val.asString() orelse return CommandParseResult{
            ok: false,
            err: BidiError.init(.InvalidArgument, "goog:channel must be a string"),
        };
        if (ch.len > 0) {
            channel = ch;
        }
    }
    return CommandParseResult{
        ok: true,
        command: BidiCommand{
            id: id,
            method: method,
            params: params,
            channel: channel,
        },
    };
}

/// Parses a raw JSON text payload into a `BidiCommand`.
pub fn parseBidiCommandJson(allocator: std.mem.Allocator, raw: []const u8): CommandParseResult {
    const val = JSON.parse(allocator, raw) catch {
        return CommandParseResult{
            ok: false,
            err: BidiError.init(.InvalidArgument, "invalid JSON payload"),
        };
    };
    return parseBidiCommandValue(val);
}

/// Parses any WebDriver BiDi wire message (Command, SuccessResponse, ErrorResponse, or Event).
pub fn parseBidiMessageValue(val: JsonValue): MessageParseResult {
    if (!val.isObject()) {
        return MessageParseResult{
            ok: false,
            err: BidiError.init(.InvalidArgument, "BiDi message must be an object"),
        };
    }
    let channel: ([]const u8)? = null;
    if (ch_val := val.get("goog:channel")) {
        const ch = ch_val.asString() orelse return MessageParseResult{
            ok: false,
            err: BidiError.init(.InvalidArgument, "goog:channel must be a string"),
        };
        if (ch.len > 0) channel = ch;
    }

    if (type_val := val.get("type")) {
        const t = type_val.asString() orelse {
            return MessageParseResult{
                ok: false,
                err: BidiError.init(.InvalidArgument, "message type must be a string"),
            };
        };
        if (std.mem.eql(u8, t, "success")) {
            const id_val = val.get("id") orelse {
                return MessageParseResult{ ok: false, err: BidiError.init(.InvalidArgument, "success response requires uint id") };
            };
            const id = jsonAsExactUint(id_val) orelse {
                return MessageParseResult{ ok: false, err: BidiError.init(.InvalidArgument, "success response id must be a uint") };
            };
            const result = val.get("result") orelse {
                return MessageParseResult{ ok: false, err: BidiError.init(.InvalidArgument, "success response requires result object") };
            };
            if (!result.isObject()) {
                return MessageParseResult{ ok: false, err: BidiError.init(.InvalidArgument, "success response result must be an object") };
            }
            return MessageParseResult{
                ok: true,
                message: BidiMessage{
                    kind: .SuccessResponse,
                    response: BidiCommandResponse{ id: id, result: result, channel: channel },
                },
            };
        }
        if (std.mem.eql(u8, t, "error")) {
            let id: u64? = null;
            if (id_val := val.get("id")) {
                if (!id_val.isNull()) {
                    id = jsonAsExactUint(id_val) orelse {
                        return MessageParseResult{ ok: false, err: BidiError.init(.InvalidArgument, "error response id must be uint or null") };
                    };
                }
            }
            const err_str = requiredNonEmptyString(val, "error");
            if (!err_str.ok) return MessageParseResult{ ok: false, err: err_str.err };
            const code = BidiErrorCode.fromStr(err_str.value) orelse .UnknownError;
            const msg_res = requiredString(val, "message");
            if (!msg_res.ok) return MessageParseResult{ ok: false, err: msg_res.err };
            let stacktrace: []const u8 = "";
            if (st_val := val.get("stacktrace")) {
                if (s := st_val.asString()) { stacktrace = s; }
            }
            return MessageParseResult{
                ok: true,
                message: BidiMessage{
                    kind: .ErrorResponse,
                    error_response: BidiErrorResponse{
                        id: id,
                        code: code,
                        message: msg_res.value,
                        stacktrace: stacktrace,
                        channel: channel,
                    },
                },
            };
        }
        if (std.mem.eql(u8, t, "event")) {
            const m_res = requiredNonEmptyString(val, "method");
            if (!m_res.ok) return MessageParseResult{ ok: false, err: m_res.err };
            const params = val.get("params") orelse {
                return MessageParseResult{ ok: false, err: BidiError.init(.InvalidArgument, "event requires params object") };
            };
            if (!params.isObject()) {
                return MessageParseResult{ ok: false, err: BidiError.init(.InvalidArgument, "event params must be an object") };
            }
            return MessageParseResult{
                ok: true,
                message: BidiMessage{
                    kind: .Event,
                    event: BidiEvent{ method: m_res.value, params: params, channel: channel },
                },
            };
        }
        return MessageParseResult{
            ok: false,
            err: BidiError.init(.InvalidArgument, "unknown BiDi message type"),
        };
    }

    // No "type" field => incoming Command
    const cmd_res = parseBidiCommandValue(val);
    if (!cmd_res.ok) return MessageParseResult{ ok: false, err: cmd_res.err };
    return MessageParseResult{
        ok: true,
        message: BidiMessage{
            kind: .Command,
            command: cmd_res.command,
        },
    };
}

pub fn parseBidiMessageJson(allocator: std.mem.Allocator, raw: []const u8): MessageParseResult {
    const val = JSON.parse(allocator, raw) catch {
        return MessageParseResult{
            ok: false,
            err: BidiError.init(.InvalidArgument, "invalid JSON payload"),
        };
    };
    return parseBidiMessageValue(val);
}

// ---------------------------------------------------------------------------
// Wire frame builders & JSON encoders
// ---------------------------------------------------------------------------

pub fn buildCommandValue(allocator: std.mem.Allocator, cmd: BidiCommand): JsonValue! {
    let b = JsonObjectBuilder.init(allocator);
    try b.putUint("id", cmd.id);
    try b.putStr("method", cmd.method);
    try b.put("params", if (cmd.params.isObject()) cmd.params else jsonEmptyObject());
    if (ch := cmd.channel) {
        if (ch.len > 0) try b.putStr("goog:channel", ch);
    }
    return try b.build();
}

pub fn successResponseValue(allocator: std.mem.Allocator, id: u64, result: JsonValue): JsonValue! {
    let b = JsonObjectBuilder.init(allocator);
    try b.putStr("type", "success");
    try b.putUint("id", id);
    try b.put("result", if (result.isObject()) result else jsonEmptyObject());
    return try b.build();
}

pub fn errorResponseValue(allocator: std.mem.Allocator, id: u64?, code: BidiErrorCode, message: []const u8): JsonValue! {
    return try errorResponseValueWithStack(allocator, id, code, message, "");
}

pub fn errorResponseValueWithStack(
    allocator: std.mem.Allocator,
    id: u64?,
    code: BidiErrorCode,
    message: []const u8,
    stacktrace: []const u8,
): JsonValue! {
    let b = JsonObjectBuilder.init(allocator);
    try b.putStr("type", "error");
    if (req_id := id) {
        try b.putUint("id", req_id);
    }
    try b.putStr("error", code.asStr());
    try b.putStr("message", message);
    try b.putStr("stacktrace", stacktrace);
    return try b.build();
}

pub fn eventMessageValue(allocator: std.mem.Allocator, method: []const u8, params: JsonValue): JsonValue! {
    let b = JsonObjectBuilder.init(allocator);
    try b.putStr("type", "event");
    try b.putStr("method", method);
    try b.put("params", if (params.isObject()) params else jsonEmptyObject());
    return try b.build();
}

pub fn encodeCommandJson(allocator: std.mem.Allocator, cmd: BidiCommand): ([]u8)! {
    const val = try buildCommandValue(allocator, cmd);
    return try JSON.stringifyValue(allocator, val);
}

pub fn encodeSuccessResponseJson(allocator: std.mem.Allocator, id: u64, result: JsonValue): ([]u8)! {
    const val = try successResponseValue(allocator, id, result);
    return try JSON.stringifyValue(allocator, val);
}

pub fn encodeErrorResponseJson(allocator: std.mem.Allocator, id: u64?, code: BidiErrorCode, message: []const u8): ([]u8)! {
    const val = try errorResponseValue(allocator, id, code, message);
    return try JSON.stringifyValue(allocator, val);
}

pub fn encodeEventJson(allocator: std.mem.Allocator, method: []const u8, params: JsonValue): ([]u8)! {
    const val = try eventMessageValue(allocator, method, params);
    return try JSON.stringifyValue(allocator, val);
}

pub fn encodeJsonValue(allocator: std.mem.Allocator, val: JsonValue): ([]u8)! {
    return try JSON.stringifyValue(allocator, val);
}
