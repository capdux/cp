// JSON serialization, deserialization & LSP JSON-RPC 2.0 framing helpers powered by `cap:json`

const std = @import("std");
import { JSON, JsonValue, JsonField, JsonTag, JsonSerializer, JsonParser } from "cap:json";

pub err LspJsonError {
    ExpectedObject,
    ExpectedArray,
    ExpectedString,
    ExpectedNumber,
    ExpectedBool,
    MissingField,
    InvalidVariant,
    InvalidHeader,
    IncompleteFrame,
    OutOfMemory,
}

/// Constructs a `JsonValue` null.
pub fn jsonNull(): JsonValue {
    return JsonValue{ tag: .Null };
}

/// Constructs a `JsonValue` boolean.
pub fn jsonBool(b: bool): JsonValue {
    return JsonValue{ tag: .Bool, bool_val: b };
}

/// Constructs a `JsonValue` from a signed 64-bit integer.
pub fn jsonInt(n: i64): JsonValue {
    return JsonValue{ tag: .Number, num_val: @floatFromInt(n) };
}

/// Constructs a `JsonValue` from an unsigned 32-bit integer.
pub fn jsonU32(n: u32): JsonValue {
    return JsonValue{ tag: .Number, num_val: @floatFromInt(n) };
}

/// Constructs a `JsonValue` from an `i32`.
pub fn jsonI32(n: i32): JsonValue {
    return JsonValue{ tag: .Number, num_val: @floatFromInt(n) };
}

/// Constructs a `JsonValue` from an `f64`.
pub fn jsonFloat(n: f64): JsonValue {
    return JsonValue{ tag: .Number, num_val: n };
}

/// Constructs a `JsonValue` string (zero-copy borrow of `s`).
pub fn jsonStr(s: []const u8): JsonValue {
    return JsonValue{ tag: .String, str_val: s };
}

/// Constructs a `JsonValue` array from a slice of `JsonValue`.
pub fn jsonArray(items: []JsonValue): JsonValue {
    return JsonValue{ tag: .Array, arr_val: items };
}

/// Constructs a `JsonValue` object from a slice of `JsonField`.
pub fn jsonObject(fields: []JsonField): JsonValue {
    return JsonValue{ tag: .Object, obj_val: fields };
}

/// Builder for constructing JSON objects with optional field omission (`skip_serializing_if = None`).
pub struct JsonObjectBuilder {
    allocator: std.mem.Allocator,
    fields: std.ArrayListUnmanaged(JsonField) = .empty,

    pub static fn init(allocator: std.mem.Allocator): JsonObjectBuilder {
        return JsonObjectBuilder{ allocator: allocator };
    }

    pub fn deinit(*_) {
        _.fields.deinit(_.allocator);
    }

    pub fn put(*_, key: []const u8, val: JsonValue): ! {
        try _.fields.append(_.allocator, JsonField{ key: key, value: val });
    }

    pub fn putStr(*_, key: []const u8, val: []const u8): ! {
        try _.put(key, jsonStr(val));
    }

    pub fn putOptStr(*_, key: []const u8, val: ([]const u8)?): ! {
        if (v := val) {
            try _.put(key, jsonStr(v));
        }
    }

    pub fn putBool(*_, key: []const u8, val: bool): ! {
        try _.put(key, jsonBool(val));
    }

    pub fn putOptBool(*_, key: []const u8, val: bool?): ! {
        if (v := val) {
            try _.put(key, jsonBool(v));
        }
    }

    pub fn putI32(*_, key: []const u8, val: i32): ! {
        try _.put(key, jsonI32(val));
    }

    pub fn putOptI32(*_, key: []const u8, val: i32?): ! {
        if (v := val) {
            try _.put(key, jsonI32(v));
        }
    }

    pub fn putU32(*_, key: []const u8, val: u32): ! {
        try _.put(key, jsonU32(val));
    }

    pub fn putOptU32(*_, key: []const u8, val: u32?): ! {
        if (v := val) {
            try _.put(key, jsonU32(v));
        }
    }

    pub fn putI64(*_, key: []const u8, val: i64): ! {
        try _.put(key, jsonInt(val));
    }

    pub fn putF64(*_, key: []const u8, val: f64): ! {
        try _.put(key, jsonFloat(val));
    }

    pub fn putOptJson(*_, key: []const u8, val: JsonValue?): ! {
        if (v := val) {
            try _.put(key, v);
        }
    }

    pub fn putStrSlice(*_, key: []const u8, items: []const []const u8): ! {
        let arr = try unsafe { _.allocator.alloc(JsonValue, items.len) };
        let i: usize = 0;
        while (i < items.len) {
            arr[i] = jsonStr(items[i]);
            i += 1;
        }
        try _.put(key, jsonArray(arr));
    }

    pub fn putOptStrSlice(*_, key: []const u8, items: ([]const []const u8)?): ! {
        if (list := items) {
            try _.putStrSlice(key, list);
        }
    }

    pub fn build(*_): JsonValue! {
        const owned = try _.fields.toOwnedSlice(_.allocator);
        return jsonObject(owned);
    }
}

/// Extracts a required string field from a `JsonValue` object.
pub fn getRequiredStr(obj: JsonValue, key: []const u8): ([]const u8)! {
    if (!obj.isObject()) return error.ExpectedObject;
    const field = obj.get(key) ?? return error.MissingField;
    return field.asString() ?? return error.ExpectedString;
}

/// Extracts an optional string field from a `JsonValue` object.
pub fn getOptStr(obj: JsonValue, key: []const u8): ([]const u8)? {
    if (!obj.isObject()) return null;
    const field = obj.get(key) ?? return null;
    return field.asString();
}

/// Extracts a required `u32` field from a `JsonValue` object.
pub fn getRequiredU32(obj: JsonValue, key: []const u8): u32! {
    if (!obj.isObject()) return error.ExpectedObject;
    const field = obj.get(key) ?? return error.MissingField;
    const n = field.asNumber() ?? return error.ExpectedNumber;
    if (n < 0) return error.ExpectedNumber;
    return @intFromFloat(n);
}

/// Extracts an optional `u32` field from a `JsonValue` object.
pub fn getOptU32(obj: JsonValue, key: []const u8): u32? {
    if (!obj.isObject()) return null;
    const field = obj.get(key) ?? return null;
    const n = field.asNumber() ?? return null;
    if (n < 0) return null;
    return @intFromFloat(n);
}

/// Extracts a required `i32` field from a `JsonValue` object.
pub fn getRequiredI32(obj: JsonValue, key: []const u8): i32! {
    if (!obj.isObject()) return error.ExpectedObject;
    const field = obj.get(key) ?? return error.MissingField;
    const n = field.asNumber() ?? return error.ExpectedNumber;
    return @intFromFloat(n);
}

/// Extracts an optional `i32` field from a `JsonValue` object.
pub fn getOptI32(obj: JsonValue, key: []const u8): i32? {
    if (!obj.isObject()) return null;
    const field = obj.get(key) ?? return null;
    const n = field.asNumber() ?? return null;
    return @intFromFloat(n);
}

/// Extracts a required `i64` field from a `JsonValue` object.
pub fn getRequiredI64(obj: JsonValue, key: []const u8): i64! {
    if (!obj.isObject()) return error.ExpectedObject;
    const field = obj.get(key) ?? return error.MissingField;
    const n = field.asNumber() ?? return error.ExpectedNumber;
    return @intFromFloat(n);
}

/// Extracts a required `f64` field from a `JsonValue` object.
pub fn getRequiredF64(obj: JsonValue, key: []const u8): f64! {
    if (!obj.isObject()) return error.ExpectedObject;
    const field = obj.get(key) ?? return error.MissingField;
    return field.asNumber() ?? return error.ExpectedNumber;
}

/// Extracts a required `bool` field from a `JsonValue` object.
pub fn getRequiredBool(obj: JsonValue, key: []const u8): bool! {
    if (!obj.isObject()) return error.ExpectedObject;
    const field = obj.get(key) ?? return error.MissingField;
    return field.asBool() ?? return error.ExpectedBool;
}

/// Extracts an optional `bool` field from a `JsonValue` object.
pub fn getOptBool(obj: JsonValue, key: []const u8): bool? {
    if (!obj.isObject()) return null;
    const field = obj.get(key) ?? return null;
    return field.asBool();
}

/// Extracts an optional string array field from a `JsonValue` object.
pub fn getOptStrSlice(allocator: std.mem.Allocator, obj: JsonValue, key: []const u8): (([]const []const u8)?)! {
    if (!obj.isObject()) return null;
    const field = obj.get(key) ?? return null;
    const arr = field.asArray() ?? return null;
    let out = try unsafe { allocator.alloc([]const u8, arr.len) };
    let i: usize = 0;
    while (i < arr.len) {
        out[i] = arr[i].asString() ?? return error.ExpectedString;
        i += 1;
    }
    return out;
}

/// Serializes any `JsonValue` into compact JSON bytes using `cap:json`.
pub fn stringifyLspJson(allocator: std.mem.Allocator, val: JsonValue): ([]u8)! {
    return JSON.stringifyValue(allocator, val);
}

/// Parses JSON bytes into a `JsonValue` using `cap:json`.
pub fn parseLspJson(allocator: std.mem.Allocator, src: []const u8): JsonValue! {
    return JSON.parse(allocator, src);
}

/// JSON-RPC 2.0 request identifier (integer or string).
pub union(enum) JsonRpcId {
    Number: i64,
    String: []const u8,

    pub fn toJson(): JsonValue {
        return switch (_) {
            .Number n => jsonInt(n),
            .String s => jsonStr(s),
        };
    }

    pub static fn fromJson(val: JsonValue): JsonRpcId! {
        if (s := val.asString()) return JsonRpcId{ String: s };
        if (n := val.asNumber()) return JsonRpcId{ Number: @intFromFloat(n) };
        return error.InvalidVariant;
    }

    pub fn eql(other: JsonRpcId): bool {
        return switch (_) {
            .Number a => switch (other) {
                .Number b => a == b,
                .String => false,
            },
            .String a => switch (other) {
                .Number => false,
                .String b => std.mem.eql(u8, a, b),
            },
        };
    }
}

/// JSON-RPC 2.0 Error object.
pub struct JsonRpcError {
    code: i64 = 0,
    message: []const u8 = "",
    data: JsonValue? = null,

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.putI64("code", _.code);
        try b.putStr("message", _.message);
        try b.putOptJson("data", _.data);
        return b.build();
    }

    pub static fn fromJson(val: JsonValue): !JsonRpcError {
        return JsonRpcError{
            code: try getRequiredI64(val, "code"),
            message: try getRequiredStr(val, "message"),
            data: val.get("data"),
        };
    }
}

/// JSON-RPC 2.0 Request envelope.
pub struct JsonRpcRequest {
    jsonrpc: []const u8 = "2.0",
    id: JsonRpcId = .{ Number: 0 },
    method: []const u8 = "",
    params: JsonValue? = null,

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.putStr("jsonrpc", _.jsonrpc);
        try b.put("id", _.id.toJson());
        try b.putStr("method", _.method);
        try b.putOptJson("params", _.params);
        return b.build();
    }

    pub static fn fromJson(val: JsonValue): JsonRpcRequest! {
        const id_val = val.get("id") ?? return error.MissingField;
        return JsonRpcRequest{
            jsonrpc: getOptStr(val, "jsonrpc") ?? "2.0",
            id: try JsonRpcId.fromJson(id_val),
            method: try getRequiredStr(val, "method"),
            params: val.get("params"),
        };
    }
}

/// JSON-RPC 2.0 Notification envelope (no `id`).
pub struct JsonRpcNotification {
    jsonrpc: []const u8 = "2.0",
    method: []const u8 = "",
    params: JsonValue? = null,

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.putStr("jsonrpc", _.jsonrpc);
        try b.putStr("method", _.method);
        try b.putOptJson("params", _.params);
        return b.build();
    }

    pub static fn fromJson(val: JsonValue): JsonRpcNotification! {
        return JsonRpcNotification{
            jsonrpc: getOptStr(val, "jsonrpc") ?? "2.0",
            method: try getRequiredStr(val, "method"),
            params: val.get("params"),
        };
    }
}

/// JSON-RPC 2.0 Response envelope.
pub struct JsonRpcResponse {
    jsonrpc: []const u8 = "2.0",
    id: JsonRpcId? = null,
    result: JsonValue? = null,
    err_obj: JsonRpcError? = null,

    pub fn isError(): bool {
        return _.err_obj != null;
    }

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.putStr("jsonrpc", _.jsonrpc);
        if (id := _.id) {
            try b.put("id", id.toJson());
        } else {
            try b.put("id", jsonNull());
        }
        if (e := _.err_obj) {
            try b.put("error", try e.toJson(allocator));
        } else if (r := _.result) {
            try b.put("result", r);
        } else {
            try b.put("result", jsonNull());
        }
        return b.build();
    }

    pub static fn fromJson(val: JsonValue): JsonRpcResponse! {
        let id: JsonRpcId? = null;
        if (id_val := val.get("id")) {
            if (!id_val.isNull()) {
                id = try JsonRpcId.fromJson(id_val);
            }
        }
        let err_obj: JsonRpcError? = null;
        if (ev := val.get("error")) {
            if (!ev.isNull()) {
                err_obj = try JsonRpcError.fromJson(ev);
            }
        }
        return JsonRpcResponse{
            jsonrpc: getOptStr(val, "jsonrpc") ?? "2.0",
            id: id,
            result: val.get("result"),
            err_obj: err_obj,
        };
    }
}

/// Encodes a JSON body with LSP Base Protocol `Content-Length: N\r\n\r\n<body>` framing.
pub fn encodeLspFrame(allocator: std.mem.Allocator, body: []const u8): ([]u8)! {
    return std.fmt.allocPrint(allocator, "Content-Length: {d}\r\n\r\n{s}", .{ body.len, body });
}

/// Result of decoding one LSP Base Protocol message frame from a byte stream.
pub struct DecodedLspFrame {
    body: []const u8 = "",
    consumed: usize = 0,
}

/// Decodes one LSP Base Protocol frame (`Content-Length: N\r\n...\r\n\r\n<body>`).
pub fn decodeLspFrame(buf: []const u8): DecodedLspFrame! {
    const sep = std.mem.indexOf(u8, buf, "\r\n\r\n") ?? return error.IncompleteFrame;
    const header = buf[0..sep];
    let content_length: usize? = null;

    let lines = std.mem.splitSequence(u8, header, "\r\n");
    while (line := lines.next()) {
        const colon = std.mem.indexOfScalar(u8, line, ':') ?? continue;
        const name = std.mem.trim(u8, line[0..colon], " \t");
        const val = std.mem.trim(u8, line[colon + 1..line.len], " \t");
        if (std.ascii.eqlIgnoreCase(name, "Content-Length")) {
            content_length = std.fmt.parseInt(usize, val, 10) catch return error.InvalidHeader;
        }
    }
    const len = content_length ?? return error.InvalidHeader;
    const body_start = sep + 4;
    if (buf.len < body_start + len) return error.IncompleteFrame;
    return DecodedLspFrame{
        body: buf[body_start..body_start + len],
        consumed: body_start + len,
    };
}
