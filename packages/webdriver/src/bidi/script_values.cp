// Source: Pure-CP W3C WebDriver BiDi Script RemoteValue, LocalValue, StackTrace & RealmInfo codec.
// packages/webdriver-bidi/src/script_values.cp

import { JsonValue, JsonField, JsonTag } from "cap:json";
import { BidiError, BidiErrorCode } from "./types.cp";
import {
    JsonObjectBuilder,
    jsonNull,
    jsonBool,
    jsonNumber,
    jsonUint,
    jsonStr,
    jsonArray,
    jsonEmptyArray,
    requiredString,
    requiredNonEmptyString,
    optionalString,
    jsonAsExactUint,
} from "./codec.cp";

/// W3C WebDriver BiDi `script.RemoteValue` kind.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum RemoteValueType {
    Undefined,
    Null,
    String,
    Number,
    Boolean,
    BigInt,
    Symbol,
    Array,
    Object,
    Function,
    RegExp,
    Date,
    Map,
    Set,
    WeakMap,
    WeakSet,
    Generator,
    Error,
    Proxy,
    Promise,
    TypedArray,
    ArrayBuffer,
    NodeList,
    HtmlCollection,
    Node,
    Window,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Undefined => "undefined",
            .Null => "null",
            .String => "string",
            .Number => "number",
            .Boolean => "boolean",
            .BigInt => "bigint",
            .Symbol => "symbol",
            .Array => "array",
            .Object => "object",
            .Function => "function",
            .RegExp => "regexp",
            .Date => "date",
            .Map => "map",
            .Set => "set",
            .WeakMap => "weakmap",
            .WeakSet => "weakset",
            .Generator => "generator",
            .Error => "error",
            .Proxy => "proxy",
            .Promise => "promise",
            .TypedArray => "typedarray",
            .ArrayBuffer => "arraybuffer",
            .NodeList => "nodelist",
            .HtmlCollection => "htmlcollection",
            .Node => "node",
            .Window => "window",
        };
    }

    pub static fn fromStr(s: []const u8): RemoteValueType? {
        if (std.mem.eql(u8, s, "undefined")) return .Undefined;
        if (std.mem.eql(u8, s, "null")) return .Null;
        if (std.mem.eql(u8, s, "string")) return .String;
        if (std.mem.eql(u8, s, "number")) return .Number;
        if (std.mem.eql(u8, s, "boolean")) return .Boolean;
        if (std.mem.eql(u8, s, "bigint")) return .BigInt;
        if (std.mem.eql(u8, s, "symbol")) return .Symbol;
        if (std.mem.eql(u8, s, "array")) return .Array;
        if (std.mem.eql(u8, s, "object")) return .Object;
        if (std.mem.eql(u8, s, "function")) return .Function;
        if (std.mem.eql(u8, s, "regexp")) return .RegExp;
        if (std.mem.eql(u8, s, "date")) return .Date;
        if (std.mem.eql(u8, s, "map")) return .Map;
        if (std.mem.eql(u8, s, "set")) return .Set;
        if (std.mem.eql(u8, s, "weakmap")) return .WeakMap;
        if (std.mem.eql(u8, s, "weakset")) return .WeakSet;
        if (std.mem.eql(u8, s, "generator")) return .Generator;
        if (std.mem.eql(u8, s, "error")) return .Error;
        if (std.mem.eql(u8, s, "proxy")) return .Proxy;
        if (std.mem.eql(u8, s, "promise")) return .Promise;
        if (std.mem.eql(u8, s, "typedarray")) return .TypedArray;
        if (std.mem.eql(u8, s, "arraybuffer")) return .ArrayBuffer;
        if (std.mem.eql(u8, s, "nodelist")) return .NodeList;
        if (std.mem.eql(u8, s, "htmlcollection")) return .HtmlCollection;
        if (std.mem.eql(u8, s, "node")) return .Node;
        if (std.mem.eql(u8, s, "window")) return .Window;
        return null;
    }
}

/// Decoded W3C `script.RemoteValue` representation.
@[Copy, Clone, PartialEq, Debug, Hash]
pub struct BidiRemoteValue {
    kind: RemoteValueType = .Undefined,
    bool_val: bool = false,
    num_val: f64 = 0.0,
    special_number: ([]const u8)? = null,
    str_val: []const u8 = "",
    regexp_pattern: []const u8 = "",
    regexp_flags: ([]const u8)? = null,
    handle: ([]const u8)? = null,
    internal_id: ([]const u8)? = null,
    shared_id: ([]const u8)? = null,
    window_context: ([]const u8)? = null,
    raw_value: JsonValue? = null,
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct RemoteValueResult {
    ok: bool = false,
    value: BidiRemoteValue = .{},
    err: BidiError = .{},
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ValidationResult {
    ok: bool = false,
    err: BidiError = .{},
}

/// Checks whether a string is a valid W3C BiDi SpecialNumber (`NaN`, `-0`, `Infinity`, `-Infinity`).
pub fn isSpecialNumber(s: []const u8): bool {
    return std.mem.eql(u8, s, "NaN")
        || std.mem.eql(u8, s, "-0")
        || std.mem.eql(u8, s, "Infinity")
        || std.mem.eql(u8, s, "-Infinity");
}

/// Checks whether a string is a valid decimal BigInt literal (optional leading `-` followed by ASCII digits).
pub fn isValidBigIntString(s: []const u8): bool {
    if (s.len == 0) return false;
    let i: usize = 0;
    if (s[0] == '-') {
        if (s.len == 1) return false;
        i = 1;
    }
    while (i < s.len) : (i += 1) {
        if (s[i] < '0' || s[i] > '9') return false;
    }
    return true;
}

/// Encodes a plain `JsonValue` into a W3C WebDriver BiDi `RemoteValue` `JsonValue` (recursive).
pub fn encodeRemoteValueFromJson(allocator: std.mem.Allocator, val: JsonValue, handle: ([]const u8)?): JsonValue! {
    let b = JsonObjectBuilder.init(allocator);
    switch (val.tag) {
        .Null => {
            try b.putStr("type", "null");
        },
        .Bool => {
            try b.putStr("type", "boolean");
            try b.putBool("value", val.bool_val);
        },
        .Number => {
            try b.putStr("type", "number");
            if (std.math.isNan(val.num_val)) {
                try b.putStr("value", "NaN");
            } else if (std.math.isPositiveInf(val.num_val)) {
                try b.putStr("value", "Infinity");
            } else if (std.math.isNegativeInf(val.num_val)) {
                try b.putStr("value", "-Infinity");
            } else {
                try b.put("value", jsonNumber(val.num_val));
            }
        },
        .String => {
            try b.putStr("type", "string");
            try b.putStr("value", val.str_val);
        },
        .Array => {
            try b.putStr("type", "array");
            let items = try unsafe { allocator.alloc(JsonValue, val.arr_val.len) };
            let i: usize = 0;
            while (i < val.arr_val.len) : (i += 1) {
                items[i] = try encodeRemoteValueFromJson(allocator, val.arr_val[i], null);
            }
            try b.put("value", jsonArray(items));
        },
        .Object => {
            try b.putStr("type", "object");
            let pairs = try unsafe { allocator.alloc(JsonValue, val.obj_val.len) };
            let i: usize = 0;
            while (i < val.obj_val.len) : (i += 1) {
                let pair = try unsafe { allocator.alloc(JsonValue, 2) };
                pair[0] = jsonStr(val.obj_val[i].key);
                pair[1] = try encodeRemoteValueFromJson(allocator, val.obj_val[i].value, null);
                pairs[i] = jsonArray(pair);
            }
            try b.put("value", jsonArray(pairs));
        },
    }
    if (h := handle) {
        if (h.len > 0) try b.putStr("handle", h);
    }
    return try b.build();
}

/// Encodes a structured `BidiRemoteValue` into its W3C wire `JsonValue`.
pub fn encodeRemoteValue(allocator: std.mem.Allocator, rv: BidiRemoteValue): JsonValue! {
    let b = JsonObjectBuilder.init(allocator);
    try b.putStr("type", rv.kind.asStr());
    switch (rv.kind) {
        .Undefined, .Null => {},
        .Boolean => {
            try b.putBool("value", rv.bool_val);
        },
        .Number => {
            if (sp := rv.special_number) {
                try b.putStr("value", sp);
            } else {
                try b.put("value", jsonNumber(rv.num_val));
            }
        },
        .String, .BigInt, .Date => {
            try b.putStr("value", rv.str_val);
        },
        .RegExp => {
            let re = JsonObjectBuilder.init(allocator);
            try re.putStr("pattern", rv.regexp_pattern);
            if (flags := rv.regexp_flags) {
                try re.putStr("flags", flags);
            }
            try b.put("value", try re.build());
        },
        .Window => {
            if (ctx := rv.window_context) {
                let w = JsonObjectBuilder.init(allocator);
                try w.putStr("context", ctx);
                try b.put("value", try w.build());
            }
        },
        .Node => {
            if (sid := rv.shared_id) {
                try b.putStr("sharedId", sid);
            }
            if (v := rv.raw_value) {
                try b.put("value", v);
            }
        },
        else => {
            if (v := rv.raw_value) {
                try b.put("value", v);
            }
        },
    }
    if (h := rv.handle) {
        if (h.len > 0) try b.putStr("handle", h);
    }
    if (iid := rv.internal_id) {
        if (iid.len > 0) try b.putStr("internalId", iid);
    }
    return try b.build();
}

/// Strictly decodes a W3C `script.RemoteValue` JSON object.
pub fn decodeRemoteValue(val: JsonValue): RemoteValueResult {
    if (!val.isObject()) {
        return RemoteValueResult{ ok: false, err: BidiError.init(.InvalidArgument, "RemoteValue must be an object") };
    }
    const t_res = requiredNonEmptyString(val, "type");
    if (!t_res.ok) return RemoteValueResult{ ok: false, err: t_res.err };
    const kind = RemoteValueType.fromStr(t_res.value) orelse {
        return RemoteValueResult{ ok: false, err: BidiError.init(.InvalidArgument, "unknown RemoteValue type") };
    };
    let out = BidiRemoteValue{ kind: kind };
    if (hv := val.get("handle")) {
        if (s := hv.asString()) { out.handle = s; }
    }
    if (iv := val.get("internalId")) {
        if (s := iv.asString()) { out.internal_id = s; }
    }
    if (sv := val.get("sharedId")) {
        if (s := sv.asString()) { out.shared_id = s; }
    }

    switch (kind) {
        .Undefined, .Null => return RemoteValueResult{ ok: true, value: out },
        .Boolean => {
            const v = val.get("value") orelse return RemoteValueResult{ ok: false, err: BidiError.init(.InvalidArgument, "boolean RemoteValue requires value") };
            const bv = v.asBool() orelse return RemoteValueResult{ ok: false, err: BidiError.init(.InvalidArgument, "boolean RemoteValue value must be bool") };
            out.bool_val = bv;
            return RemoteValueResult{ ok: true, value: out };
        },
        .Number => {
            const v = val.get("value") orelse {
                return RemoteValueResult{ ok: false, err: BidiError.init(.InvalidArgument, "number RemoteValue requires value") };
            };
            if (nv := v.asNumber()) {
                out.num_val = nv;
                return RemoteValueResult{ ok: true, value: out };
            }
            if (sv := v.asString()) {
                if (isSpecialNumber(sv)) {
                    out.special_number = sv;
                    return RemoteValueResult{ ok: true, value: out };
                }
            }
            return RemoteValueResult{ ok: false, err: BidiError.init(.InvalidArgument, "number RemoteValue must be finite number or SpecialNumber") };
        },
        .String => {
            const v = val.get("value") orelse return RemoteValueResult{ ok: false, err: BidiError.init(.InvalidArgument, "string RemoteValue requires value") };
            const sv = v.asString() orelse return RemoteValueResult{ ok: false, err: BidiError.init(.InvalidArgument, "string RemoteValue value must be string") };
            out.str_val = sv;
            return RemoteValueResult{ ok: true, value: out };
        },
        .BigInt => {
            const v = val.get("value") orelse return RemoteValueResult{ ok: false, err: BidiError.init(.InvalidArgument, "bigint RemoteValue requires value") };
            const sv = v.asString() orelse return RemoteValueResult{ ok: false, err: BidiError.init(.InvalidArgument, "bigint RemoteValue value must be string") };
            if (!isValidBigIntString(sv)) {
                return RemoteValueResult{ ok: false, err: BidiError.init(.InvalidArgument, "invalid bigint literal") };
            }
            out.str_val = sv;
            return RemoteValueResult{ ok: true, value: out };
        },
        .Date => {
            if (v := val.get("value")) {
                const sv = v.asString() orelse return RemoteValueResult{ ok: false, err: BidiError.init(.InvalidArgument, "date RemoteValue value must be ISO string") };
                out.str_val = sv;
            }
            return RemoteValueResult{ ok: true, value: out };
        },
        .RegExp => {
            if (v := val.get("value")) {
                if (!v.isObject()) {
                    return RemoteValueResult{ ok: false, err: BidiError.init(.InvalidArgument, "regexp RemoteValue value must be object") };
                }
                const pat = requiredString(v, "pattern");
                if (!pat.ok) return RemoteValueResult{ ok: false, err: pat.err };
                out.regexp_pattern = pat.value;
                const fl = optionalString(v, "flags");
                if (!fl.ok) return RemoteValueResult{ ok: false, err: fl.err };
                out.regexp_flags = fl.value;
            }
            return RemoteValueResult{ ok: true, value: out };
        },
        .Window => {
            if (v := val.get("value")) {
                if (v.isObject()) {
                    if (cv := v.get("context")) {
                        if (cs := cv.asString()) { out.window_context = cs; }
                    }
                }
            }
            return RemoteValueResult{ ok: true, value: out };
        },
        else => {
            out.raw_value = val.get("value");
            return RemoteValueResult{ ok: true, value: out };
        },
    }
}

/// Strictly validates a W3C `script.LocalValue`, `script.RemoteReference`, or `script.ChannelValue`.
pub fn validateLocalOrRemoteArgument(val: JsonValue, depth: usize): ValidationResult {
    if (depth > 64) {
        return ValidationResult{ ok: false, err: BidiError.init(.InvalidArgument, "script argument nesting too deep") };
    }
    if (!val.isObject()) {
        return ValidationResult{ ok: false, err: BidiError.init(.InvalidArgument, "script argument must be an object") };
    }
    // RemoteReference: { handle } or { sharedId }
    if (val.get("handle") != null || val.get("sharedId") != null) {
        if (hv := val.get("handle")) {
            const s = hv.asString() orelse {
                return ValidationResult{ ok: false, err: BidiError.init(.InvalidArgument, "handle must be a string") };
            };
            if (s.len == 0) {
                return ValidationResult{ ok: false, err: BidiError.init(.InvalidArgument, "handle must be non-empty") };
            }
        }
        if (sv := val.get("sharedId")) {
            const s = sv.asString() orelse {
                return ValidationResult{ ok: false, err: BidiError.init(.InvalidArgument, "sharedId must be a string") };
            };
            if (s.len == 0) {
                return ValidationResult{ ok: false, err: BidiError.init(.InvalidArgument, "sharedId must be non-empty") };
            }
        }
        return ValidationResult{ ok: true };
    }

    const t_res = requiredNonEmptyString(val, "type");
    if (!t_res.ok) return ValidationResult{ ok: false, err: t_res.err };
    const t = t_res.value;

    if (std.mem.eql(u8, t, "undefined") || std.mem.eql(u8, t, "null")) {
        return ValidationResult{ ok: true };
    }
    if (std.mem.eql(u8, t, "boolean")) {
        const v = val.get("value") orelse {
            return ValidationResult{ ok: false, err: BidiError.init(.InvalidArgument, "boolean LocalValue requires value") };
        };
        if (!v.isBool()) {
            return ValidationResult{ ok: false, err: BidiError.init(.InvalidArgument, "boolean LocalValue value must be bool") };
        }
        return ValidationResult{ ok: true };
    }
    if (std.mem.eql(u8, t, "string")) {
        const v = val.get("value") orelse {
            return ValidationResult{ ok: false, err: BidiError.init(.InvalidArgument, "string LocalValue requires value") };
        };
        if (!v.isString()) {
            return ValidationResult{ ok: false, err: BidiError.init(.InvalidArgument, "string LocalValue value must be string") };
        }
        return ValidationResult{ ok: true };
    }
    if (std.mem.eql(u8, t, "number")) {
        const v = val.get("value") orelse {
            return ValidationResult{ ok: false, err: BidiError.init(.InvalidArgument, "number LocalValue requires value") };
        };
        if (v.isNumber()) return ValidationResult{ ok: true };
        if (s := v.asString()) {
            if (isSpecialNumber(s)) return ValidationResult{ ok: true };
        }
        return ValidationResult{ ok: false, err: BidiError.init(.InvalidArgument, "number LocalValue must be number or SpecialNumber") };
    }
    if (std.mem.eql(u8, t, "bigint")) {
        const v = val.get("value") orelse {
            return ValidationResult{ ok: false, err: BidiError.init(.InvalidArgument, "bigint LocalValue requires value") };
        };
        const s = v.asString() orelse {
            return ValidationResult{ ok: false, err: BidiError.init(.InvalidArgument, "bigint LocalValue value must be string") };
        };
        if (!isValidBigIntString(s)) {
            return ValidationResult{ ok: false, err: BidiError.init(.InvalidArgument, "bigint LocalValue must be decimal integer string") };
        }
        return ValidationResult{ ok: true };
    }
    if (std.mem.eql(u8, t, "date")) {
        const v = val.get("value") orelse {
            return ValidationResult{ ok: false, err: BidiError.init(.InvalidArgument, "date LocalValue requires value") };
        };
        if (!v.isString()) {
            return ValidationResult{ ok: false, err: BidiError.init(.InvalidArgument, "date LocalValue value must be ISO string") };
        }
        return ValidationResult{ ok: true };
    }
    if (std.mem.eql(u8, t, "regexp")) {
        const v = val.get("value") orelse {
            return ValidationResult{ ok: false, err: BidiError.init(.InvalidArgument, "regexp LocalValue requires value") };
        };
        if (!v.isObject()) {
            return ValidationResult{ ok: false, err: BidiError.init(.InvalidArgument, "regexp LocalValue value must be object") };
        }
        const pat = requiredString(v, "pattern");
        if (!pat.ok) return ValidationResult{ ok: false, err: pat.err };
        const fl = optionalString(v, "flags");
        if (!fl.ok) return ValidationResult{ ok: false, err: fl.err };
        return ValidationResult{ ok: true };
    }
    if (std.mem.eql(u8, t, "array") || std.mem.eql(u8, t, "set")) {
        const v = val.get("value") orelse {
            return ValidationResult{ ok: false, err: BidiError.init(.InvalidArgument, "array/set LocalValue requires value") };
        };
        const arr = v.asArray() orelse {
            return ValidationResult{ ok: false, err: BidiError.init(.InvalidArgument, "array/set LocalValue value must be array") };
        };
        for (item of arr) {
            const r = validateLocalOrRemoteArgument(item, depth + 1);
            if (!r.ok) return r;
        }
        return ValidationResult{ ok: true };
    }
    if (std.mem.eql(u8, t, "object") || std.mem.eql(u8, t, "map")) {
        const v = val.get("value") orelse {
            return ValidationResult{ ok: false, err: BidiError.init(.InvalidArgument, "object/map LocalValue requires value") };
        };
        const entries = v.asArray() orelse {
            return ValidationResult{ ok: false, err: BidiError.init(.InvalidArgument, "object/map LocalValue value must be array of pairs") };
        };
        for (entry of entries) {
            const pair = entry.asArray() orelse {
                return ValidationResult{ ok: false, err: BidiError.init(.InvalidArgument, "object/map LocalValue entry must be [key, value] pair") };
            };
            if (pair.len != 2) {
                return ValidationResult{ ok: false, err: BidiError.init(.InvalidArgument, "object/map LocalValue pair must have 2 elements") };
            }
            if (!pair[0].isString()) {
                const kr = validateLocalOrRemoteArgument(pair[0], depth + 1);
                if (!kr.ok) return kr;
            }
            const vr = validateLocalOrRemoteArgument(pair[1], depth + 1);
            if (!vr.ok) return vr;
        }
        return ValidationResult{ ok: true };
    }
    if (std.mem.eql(u8, t, "channel")) {
        const v = val.get("value") orelse {
            return ValidationResult{ ok: false, err: BidiError.init(.InvalidArgument, "channel LocalValue requires value") };
        };
        if (!v.isObject()) {
            return ValidationResult{ ok: false, err: BidiError.init(.InvalidArgument, "channel LocalValue value must be object") };
        }
        const ch = requiredNonEmptyString(v, "channel");
        if (!ch.ok) return ValidationResult{ ok: false, err: ch.err };
        return ValidationResult{ ok: true };
    }
    return ValidationResult{ ok: false, err: BidiError.init(.InvalidArgument, "unsupported LocalValue type") };
}

/// Normalizes a CDP deepSerializedValue object into W3C WebDriver BiDi RemoteValue wire shape.
pub fn normalizeDeepSerializedValue(allocator: std.mem.Allocator, val: JsonValue): JsonValue! {
    if (!val.isObject()) return val;
    const fields = val.asObject() orelse return val;
    let b = JsonObjectBuilder.init(allocator);
    let value_type: []const u8 = "";
    if (tv := val.get("type")) {
        if (ts := tv.asString()) { value_type = ts; }
    }
    for (f of fields) {
        if (std.mem.eql(u8, f.key, "weakLocalObjectReference")) {
            if (n := jsonAsExactUint(f.value)) {
                const id_str = try std.fmt.allocPrint(allocator, "{d}", .{n});
                try b.putStr("internalId", id_str);
            } else if (s := f.value.asString()) {
                try b.putStr("internalId", s);
            }
        } else if (std.mem.eql(u8, f.key, "type") && std.mem.eql(u8, value_type, "platformobject")) {
            try b.putStr("type", "object");
        } else if (std.mem.eql(u8, f.key, "value")) {
            if (std.mem.eql(u8, value_type, "array")
                || std.mem.eql(u8, value_type, "set")
                || std.mem.eql(u8, value_type, "nodelist")
                || std.mem.eql(u8, value_type, "htmlcollection"))
            {
                if (items := f.value.asArray()) {
                    let norm = try unsafe { allocator.alloc(JsonValue, items.len) };
                    let i: usize = 0;
                    while (i < items.len) : (i += 1) {
                        norm[i] = try normalizeDeepSerializedValue(allocator, items[i]);
                    }
                    try b.put("value", jsonArray(norm));
                } else {
                    try b.put(f.key, f.value);
                }
            } else if (std.mem.eql(u8, value_type, "object") || std.mem.eql(u8, value_type, "map")) {
                if (entries := f.value.asArray()) {
                    let norm = try unsafe { allocator.alloc(JsonValue, entries.len) };
                    let i: usize = 0;
                    while (i < entries.len) : (i += 1) {
                        if (pair := entries[i].asArray()) {
                            let np = try unsafe { allocator.alloc(JsonValue, pair.len) };
                            let j: usize = 0;
                            while (j < pair.len) : (j += 1) {
                                np[j] = try normalizeDeepSerializedValue(allocator, pair[j]);
                            }
                            norm[i] = jsonArray(np);
                        } else {
                            norm[i] = entries[i];
                        }
                    }
                    try b.put("value", jsonArray(norm));
                } else {
                    try b.put(f.key, f.value);
                }
            } else {
                try b.put(f.key, f.value);
            }
        } else {
            try b.put(f.key, f.value);
        }
    }
    return try b.build();
}

/// W3C `script.StackFrame`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct BidiStackFrame {
    column_number: u64 = 0,
    function_name: []const u8 = "",
    line_number: u64 = 0,
    url: []const u8 = "",
}

/// W3C `script.StackTrace`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct BidiStackTrace {
    call_frames: []const BidiStackFrame = [],
}

pub fn encodeStackTrace(allocator: std.mem.Allocator, trace: BidiStackTrace): JsonValue! {
    let frames = try unsafe { allocator.alloc(JsonValue, trace.call_frames.len) };
    let i: usize = 0;
    while (i < trace.call_frames.len) : (i += 1) {
        const f = trace.call_frames[i];
        let fb = JsonObjectBuilder.init(allocator);
        try fb.putUint("columnNumber", f.column_number);
        try fb.putStr("functionName", f.function_name);
        try fb.putUint("lineNumber", f.line_number);
        try fb.putStr("url", f.url);
        frames[i] = try fb.build();
    }
    let b = JsonObjectBuilder.init(allocator);
    try b.put("callFrames", jsonArray(frames));
    return try b.build();
}

/// W3C `script.RealmType`.
pub fn isValidRealmType(t: []const u8): bool {
    return std.mem.eql(u8, t, "window")
        || std.mem.eql(u8, t, "dedicated-worker")
        || std.mem.eql(u8, t, "shared-worker")
        || std.mem.eql(u8, t, "service-worker")
        || std.mem.eql(u8, t, "worker")
        || std.mem.eql(u8, t, "paint-worklet")
        || std.mem.eql(u8, t, "audio-worklet")
        || std.mem.eql(u8, t, "worklet");
}

/// W3C `script.RealmInfo`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct BidiRealmInfo {
    realm: []const u8 = "",
    origin: []const u8 = "",
    realm_type: []const u8 = "window",
    context: ([]const u8)? = null,
    sandbox: ([]const u8)? = null,
}

pub fn encodeRealmInfo(allocator: std.mem.Allocator, info: BidiRealmInfo): JsonValue! {
    let b = JsonObjectBuilder.init(allocator);
    try b.putStr("realm", info.realm);
    try b.putStr("origin", info.origin);
    try b.putStr("type", info.realm_type);
    if (ctx := info.context) {
        try b.putStr("context", ctx);
    }
    if (sb := info.sandbox) {
        if (sb.len > 0) try b.putStr("sandbox", sb);
    }
    return try b.build();
}
