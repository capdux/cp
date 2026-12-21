// OpenAPI Extensions, core enum types (OpenApiVersion, Deprecated, Required, Number,
// HttpMethod, ParameterIn, ParameterStyle), and RFC 8259 JSON serialization writer
// mirroring `crates.io/utoipa@6.0.0/src/openapi/extensions.rs`, `src/openapi.rs`, and `src/lib.rs`.

const std = @import("std");
import { JsonValue, JsonTag, JsonField, escapeJsonContent, validateJsonStrict } from "cap:json";

/// Prefix required for all OpenAPI Specification Extensions (`x-`).
pub const EXTENSION_PREFIX: []const u8 = "x-";

// ============================================================================
// JSON Writer (Compact & Pretty RFC 8259 serialization)
// ============================================================================

/// Lightweight streaming JSON writer supporting both compact and 2-space pretty output.
/// Reuses `cap:json` RFC 8259 escaping helpers.
pub struct JsonWriter {
    pub alloc: std.mem.Allocator,
    pub buf: std.ArrayListUnmanaged(u8) = .empty,
    pub pretty: bool = false,
    pub indent: usize = 0,

    /// Create a compact JSON writer.
    pub static fn init(alloc: std.mem.Allocator): JsonWriter {
        return JsonWriter {
            alloc: alloc,
            buf: .empty,
            pretty: false,
            indent: 0,
        };
    }

    /// Create a pretty-printed (2-space indented) JSON writer.
    pub static fn initPretty(alloc: std.mem.Allocator): JsonWriter {
        return JsonWriter {
            alloc: alloc,
            buf: .empty,
            pretty: true,
            indent: 0,
        };
    }

    /// Release internal buffer memory.
    pub fn deinit(*_) {
        _.buf.deinit(_.alloc);
    }

    /// Extract owned slice of written JSON bytes.
    pub fn toOwnedSlice(*_): ![]u8 {
        return _.buf.toOwnedSlice(_.alloc);
    }

    /// View currently written bytes.
    pub fn items(): []const u8 {
        return _.buf.items;
    }

    /// Write raw ASCII/UTF-8 bytes directly.
    pub fn writeRaw(*_, s: []const u8): !void {
        try _.buf.appendSlice(_.alloc, s);
    }

    /// Write a single byte.
    pub fn writeByte(*_, b: u8): !void {
        try _.buf.append(_.alloc, b);
    }

    /// Write newline and current indentation spaces when in pretty mode.
    pub fn writeNewlineIndent(*_): !void {
        if (!_.pretty) return;
        try _.buf.append(_.alloc, '\n');
        let i: usize = 0;
        const spaces = _.indent * 2;
        while (i < spaces) {
            try _.buf.append(_.alloc, ' ');
            i += 1;
        }
    }

    /// Begin a JSON object `{`.
    pub fn beginObject(*_): !void {
        try _.buf.append(_.alloc, '{');
        _.indent += 1;
    }

    /// End a JSON object `}`. Pass `has_fields = true` if at least one field was written.
    pub fn endObject(*_, has_fields: bool): !void {
        if (_.indent > 0) _.indent -= 1;
        if (has_fields) {
            try _.writeNewlineIndent();
        }
        try _.buf.append(_.alloc, '}');
    }

    /// Begin a JSON array `[`.
    pub fn beginArray(*_): !void {
        try _.buf.append(_.alloc, '[');
        _.indent += 1;
    }

    /// End a JSON array `]`. Pass `has_items = true` if at least one element was written.
    pub fn endArray(*_, has_items: bool): !void {
        if (_.indent > 0) _.indent -= 1;
        if (has_items) {
            try _.writeNewlineIndent();
        }
        try _.buf.append(_.alloc, ']');
    }

    /// Write separator before an object field (`key`: ) and update `first` flag.
    pub fn writeFieldKey(*_, first: *bool, key: []const u8): !void {
        if (!first.*) {
            try _.buf.append(_.alloc, ',');
        }
        first.* = false;
        try _.writeNewlineIndent();
        try _.writeString(key);
        if (_.pretty) {
            try _.buf.appendSlice(_.alloc, ": ");
        } else {
            try _.buf.append(_.alloc, ':');
        }
    }

    /// Write separator before an array element and update `first` flag.
    pub fn writeArraySep(*_, first: *bool): !void {
        if (!first.*) {
            try _.buf.append(_.alloc, ',');
        }
        first.* = false;
        try _.writeNewlineIndent();
    }

    /// Write a JSON-escaped quoted string using RFC 8259 rules (reusing `cap:json`).
    pub fn writeString(*_, s: []const u8): !void {
        try _.buf.append(_.alloc, '"');
        let stack_buf: [512]u8 = undefined;
        if (s.len <= 80) {
            if (written := escapeJsonContent(s, stack_buf[0..])) {
                try _.buf.appendSlice(_.alloc, written);
                try _.buf.append(_.alloc, '"');
                return;
            }
        }
        let i: usize = 0;
        while (i < s.len) {
            const c = s[i];
            if (c == '"') {
                try _.buf.appendSlice(_.alloc, "\\\"");
            } else if (c == '\\') {
                try _.buf.appendSlice(_.alloc, "\\\\");
            } else if (c == '\n') {
                try _.buf.appendSlice(_.alloc, "\\n");
            } else if (c == '\r') {
                try _.buf.appendSlice(_.alloc, "\\r");
            } else if (c == '\t') {
                try _.buf.appendSlice(_.alloc, "\\t");
            } else if (c == 0x08) {
                try _.buf.appendSlice(_.alloc, "\\b");
            } else if (c == 0x0C) {
                try _.buf.appendSlice(_.alloc, "\\f");
            } else if (c < 0x20) {
                const hex = "0123456789abcdef";
                const esc: [6]u8 = [ '\\', 'u', '0', '0', hex[(c >> 4) & 0x0F], hex[c & 0x0F] ];
                try _.buf.appendSlice(_.alloc, esc[0..]);
            } else {
                try _.buf.append(_.alloc, c);
            }
            i += 1;
        }
        try _.buf.append(_.alloc, '"');
    }

    /// Write a JSON boolean literal.
    pub fn writeBool(*_, v: bool): !void {
        if (v) {
            try _.buf.appendSlice(_.alloc, "true");
        } else {
            try _.buf.appendSlice(_.alloc, "false");
        }
    }

    /// Write JSON `null`.
    pub fn writeNull(*_): !void {
        try _.buf.appendSlice(_.alloc, "null");
    }

    /// Write a signed 64-bit integer.
    pub fn writeI64(*_, v: i64): !void {
        let tmp: [32]u8 = undefined;
        const formatted = std.fmt.bufPrint(tmp[0..], "{d}", .{v}) catch return;
        try _.buf.appendSlice(_.alloc, formatted);
    }

    /// Write an unsigned 64-bit integer.
    pub fn writeU64(*_, v: u64): !void {
        let tmp: [32]u8 = undefined;
        const formatted = std.fmt.bufPrint(tmp[0..], "{d}", .{v}) catch return;
        try _.buf.appendSlice(_.alloc, formatted);
    }

    /// Write a floating-point number (omits `.0` for exact integers within i64 range when requested).
    pub fn writeF64(*_, v: f64, omit_zero_frac: bool): !void {
        if (std.math.isNan(v) or std.math.isInf(v)) {
            try _.writeNull();
            return;
        }
        if (omit_zero_frac) {
            const truncated = @trunc(v);
            if (truncated == v and v >= -9007199254740992.0 and v <= 9007199254740992.0) {
                const iv: i64 = @intFromFloat(truncated);
                try _.writeI64(iv);
                return;
            }
        }
        let tmp: [64]u8 = undefined;
        const formatted = std.fmt.bufPrint(tmp[0..], "{d}", .{v}) catch return;
        try _.buf.appendSlice(_.alloc, formatted);
    }

    /// Write a `cap:json` `JsonValue` recursively.
    pub fn writeJsonValue(*_, val: JsonValue): !void {
        switch (val.tag) {
            .Null => try _.writeNull(),
            .Bool => try _.writeBool(val.bool_val),
            .Number => try _.writeF64(val.num_val, true),
            .String => try _.writeString(val.str_val),
            .Array => {
                try _.beginArray();
                let first = true;
                for (item of val.arr_val) {
                    try _.writeArraySep(&first);
                    try _.writeJsonValue(item);
                }
                try _.endArray(!first);
            },
            .Object => {
                try _.beginObject();
                let first = true;
                for (field of val.obj_val) {
                    try _.writeFieldKey(&first, field.key);
                    try _.writeJsonValue(field.value);
                }
                try _.endObject(!first);
            },
        }
    }

    /// Convenience helper: write a string field if present.
    pub fn writeOptStringField(*_, first: *bool, key: []const u8, val: ([]const u8)?): !void {
        if (s := val) {
            try _.writeFieldKey(first, key);
            try _.writeString(s);
        }
    }

    /// Convenience helper: write a non-empty string field.
    pub fn writeNonEmptyStringField(*_, first: *bool, key: []const u8, val: []const u8): !void {
        if (val.len > 0) {
            try _.writeFieldKey(first, key);
            try _.writeString(val);
        }
    }

    /// Convenience helper: write an optional bool field.
    pub fn writeOptBoolField(*_, first: *bool, key: []const u8, val: bool?): !void {
        if (b := val) {
            try _.writeFieldKey(first, key);
            try _.writeBool(b);
        }
    }

    /// Convenience helper: write an optional usize field.
    pub fn writeOptUsizeField(*_, first: *bool, key: []const u8, val: usize?): !void {
        if (n := val) {
            try _.writeFieldKey(first, key);
            try _.writeU64(@as(u64, n));
        }
    }

    /// Convenience helper: write an optional JsonValue field.
    pub fn writeOptJsonValueField(*_, first: *bool, key: []const u8, val: JsonValue?): !void {
        if (jv := val) {
            try _.writeFieldKey(first, key);
            try _.writeJsonValue(jv);
        }
    }

    /// Convenience helper: write a string array field.
    pub fn writeStringSlice(*_, items_slice: []const []const u8): !void {
        try _.beginArray();
        let first = true;
        for (s of items_slice) {
            try _.writeArraySep(&first);
            try _.writeString(s);
        }
        try _.endArray(!first);
    }
}

/// Validate that a serialized OpenAPI JSON string is strictly RFC 8259 compliant.
pub fn isValidJson(src: []const u8): bool {
    return validateJsonStrict(src);
}

// ============================================================================
// JsonValue Constructors & Equality Helpers
// ============================================================================

/// Construct a JSON `null` value.
pub fn jsonNull(): JsonValue {
    return JsonValue { tag: .Null };
}

/// Construct a JSON boolean value.
pub fn jsonBool(b: bool): JsonValue {
    return JsonValue { tag: .Bool, bool_val: b };
}

/// Construct a JSON number value.
pub fn jsonNumber(n: f64): JsonValue {
    return JsonValue { tag: .Number, num_val: n };
}

/// Construct a JSON string value.
pub fn jsonString(s: []const u8): JsonValue {
    return JsonValue { tag: .String, str_val: s };
}

/// Construct a JSON array value from a slice of `JsonValue`.
pub fn jsonArray(items_slice: []JsonValue): JsonValue {
    return JsonValue { tag: .Array, arr_val: items_slice };
}

/// Construct a JSON object value from a slice of `JsonField`.
pub fn jsonObject(fields: []JsonField): JsonValue {
    return JsonValue { tag: .Object, obj_val: fields };
}

/// Deep equality check for two `JsonValue` instances.
pub fn jsonValueEql(a: JsonValue, b: JsonValue): bool {
    if (a.tag != b.tag) return false;
    return switch (a.tag) {
        .Null => true,
        .Bool => a.bool_val == b.bool_val,
        .Number => a.num_val == b.num_val,
        .String => std.mem.eql(u8, a.str_val, b.str_val),
        .Array => {
            if (a.arr_val.len != b.arr_val.len) return false;
            let i: usize = 0;
            while (i < a.arr_val.len) {
                if (!jsonValueEql(a.arr_val[i], b.arr_val[i])) return false;
                i += 1;
            }
            return true;
        },
        .Object => {
            if (a.obj_val.len != b.obj_val.len) return false;
            let i: usize = 0;
            while (i < a.obj_val.len) {
                if (!std.mem.eql(u8, a.obj_val[i].key, b.obj_val[i].key)) return false;
                if (!jsonValueEql(a.obj_val[i].value, b.obj_val[i].value)) return false;
                i += 1;
            }
            return true;
        },
    };
}

/// Helper for comparing optional strings.
pub fn optStrEql(a: ([]const u8)?, b: ([]const u8)?): bool {
    if (a == null and b == null) return true;
    if (a == null or b == null) return false;
    return std.mem.eql(u8, a.?, b.?);
}

// ============================================================================
// Core Shared OpenAPI Enums & Number
// ============================================================================

/// Represents available OpenAPI specification versions.
pub enum OpenApiVersion {
    /// Serializes to `"3.1.0"`, the current default OpenAPI version.
    Version31,
    /// Serializes to `"3.2.0"`. Opt-in OpenAPI 3.2 output.
    Version32,

    /// Return the default version (`Version31`).
    pub static fn defaultVersion(): OpenApiVersion {
        return OpenApiVersion.Version31;
    }

    /// Return the canonical OpenAPI version string.
    pub fn asStr(): []const u8 {
        return switch (_) {
            .Version31 => "3.1.0",
            .Version32 => "3.2.0",
        };
    }

    /// Parse a version string in `3.1.x` or `3.2.x` format.
    pub static fn fromStr(v: []const u8): OpenApiVersion? {
        let it = std.mem.splitScalar(u8, v, '.');
        const p0 = it.next() ?? return null;
        const p1 = it.next() ?? return null;
        const p2 = it.next() ?? return null;
        if (it.next() != null) return null;
        const major = std.fmt.parseInt(i8, p0, 10) catch return null;
        const minor = std.fmt.parseInt(i8, p1, 10) catch return null;
        * = std.fmt.parseInt(i8, p2, 10) catch return null;
        if (major == 3 and minor == 1) return OpenApiVersion.Version31;
        if (major == 3 and minor == 2) return OpenApiVersion.Version32;
        return null;
    }
}

/// Value used to indicate whether a reusable schema, parameter, header, security scheme,
/// or operation is deprecated. Serializes as JSON boolean (`true` / `false`).
pub enum Deprecated {
    True,
    False,

    /// Default value (`False`).
    pub static fn defaultValue(): Deprecated {
        return Deprecated.False;
    }

    /// Convert to boolean.
    pub fn asBool(): bool {
        return _ == Deprecated.True;
    }

    /// Construct from boolean.
    pub static fn fromBool(v: bool): Deprecated {
        return if (v) Deprecated.True else Deprecated.False;
    }
}

/// Value used to indicate whether a parameter or request body is required.
/// Serializes as JSON boolean (`true` / `false`).
pub enum Required {
    True,
    False,

    /// Default value (`False`).
    pub static fn defaultValue(): Required {
        return Required.False;
    }

    /// Convert to boolean.
    pub fn asBool(): bool {
        return _ == Required.True;
    }

    /// Construct from boolean.
    pub static fn fromBool(v: bool): Required {
        return if (v) Required.True else Required.False;
    }
}

/// Flexible number wrapper used by JSON Schema validation attributes (`minimum`, `maximum`,
/// `exclusiveMinimum`, `exclusiveMaximum`, `multipleOf`).
pub enum NumberKind {
    Int,
    UInt,
    Float,
}

/// Tagged numeric value supporting signed integers, unsigned integers, and floating-point numbers.
pub struct Number {
    pub kind: NumberKind = NumberKind.Int,
    pub int_val: isize = 0,
    pub uint_val: usize = 0,
    pub float_val: f64 = 0.0,

    /// Construct a signed integer `Number`.
    pub static fn fromInt(v: isize): Number {
        return Number { kind: NumberKind.Int, int_val: v };
    }

    /// Construct an unsigned integer `Number`.
    pub static fn fromUInt(v: usize): Number {
        return Number { kind: NumberKind.UInt, uint_val: v };
    }

    /// Construct a floating-point `Number`.
    pub static fn fromFloat(v: f64): Number {
        return Number { kind: NumberKind.Float, float_val: v };
    }

    /// Equality comparison matching `PartialEq for Number` in utoipa.
    pub fn eql(other: Number): bool {
        if (_.kind != other.kind) return false;
        return switch (_.kind) {
            .Int => _.int_val == other.int_val,
            .UInt => _.uint_val == other.uint_val,
            .Float => _.float_val == other.float_val,
        };
    }

    /// Serialize this `Number` to JSON, omitting `.0` for exact whole-number floats.
    pub fn writeJson(w: *JsonWriter): !void {
        switch (_.kind) {
            .Int => try w.writeI64(@as(i64, _.int_val)),
            .UInt => try w.writeU64(@as(u64, _.uint_val)),
            .Float => try w.writeF64(_.float_val, true),
        }
    }
}

/// HTTP method of an OpenAPI path operation.
pub enum HttpMethod {
    Get,
    Post,
    Put,
    Delete,
    Options,
    Head,
    Patch,
    Trace,

    /// Return the lowercase OpenAPI JSON field name for this HTTP method.
    pub fn asStr(): []const u8 {
        return switch (_) {
            .Get => "get",
            .Post => "post",
            .Put => "put",
            .Delete => "delete",
            .Options => "options",
            .Head => "head",
            .Patch => "patch",
            .Trace => "trace",
        };
    }

    /// Parse a lowercase HTTP method name.
    pub static fn fromStr(s: []const u8): HttpMethod? {
        if (std.mem.eql(u8, s, "get")) return HttpMethod.Get;
        if (std.mem.eql(u8, s, "post")) return HttpMethod.Post;
        if (std.mem.eql(u8, s, "put")) return HttpMethod.Put;
        if (std.mem.eql(u8, s, "delete")) return HttpMethod.Delete;
        if (std.mem.eql(u8, s, "options")) return HttpMethod.Options;
        if (std.mem.eql(u8, s, "head")) return HttpMethod.Head;
        if (std.mem.eql(u8, s, "patch")) return HttpMethod.Patch;
        if (std.mem.eql(u8, s, "trace")) return HttpMethod.Trace;
        return null;
    }
}

/// Location of an OpenAPI `Parameter` (`in` field).
pub enum ParameterIn {
    /// Query string parameter (`"query"`).
    Query,
    /// Path template parameter (`"path"`).
    Path,
    /// HTTP header parameter (`"header"`).
    Header,
    /// Cookie parameter (`"cookie"`).
    Cookie,
    /// Entire query string parameter (`"querystring"`, OpenAPI 3.2).
    QueryString,

    /// Default parameter location (`Path`).
    pub static fn defaultValue(): ParameterIn {
        return ParameterIn.Path;
    }

    /// Return the OpenAPI JSON string representation.
    pub fn asStr(): []const u8 {
        return switch (_) {
            .Query => "query",
            .Path => "path",
            .Header => "header",
            .Cookie => "cookie",
            .QueryString => "querystring",
        };
    }
}

/// Serialization style for OpenAPI `Parameter`, `Header`, and `Encoding`.
pub enum ParameterStyle {
    Matrix,
    Label,
    Form,
    Simple,
    SpaceDelimited,
    PipeDelimited,
    DeepObject,
    Cookie,

    /// Return the camelCase OpenAPI JSON string representation.
    pub fn asStr(): []const u8 {
        return switch (_) {
            .Matrix => "matrix",
            .Label => "label",
            .Form => "form",
            .Simple => "simple",
            .SpaceDelimited => "spaceDelimited",
            .PipeDelimited => "pipeDelimited",
            .DeepObject => "deepObject",
            .Cookie => "cookie",
        };
    }
}

// ============================================================================
// OpenAPI Specification Extensions (`x-*`)
// ============================================================================

/// Single key-value entry in an `Extensions` map.
pub struct ExtensionEntry {
    pub key: []const u8 = "",
    pub value: JsonValue = .{},
    pub owned_key: bool = false,
}

/// Additional data for extending the OpenAPI specification (`x-something`).
pub struct Extensions {
    pub entries: std.ArrayListUnmanaged(ExtensionEntry) = .empty,

    /// Construct an empty `Extensions` map.
    pub static fn new(): Extensions {
        return Extensions {};
    }

    /// Release all internal memory.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (entry of _.entries.items) {
            if (entry.owned_key) {
                unsafe { alloc.free(entry.key); }
            }
        }
        _.entries.deinit(alloc);
    }

    /// Return number of extension entries.
    pub fn len(): usize {
        return _.entries.items.len;
    }

    /// Return `true` if there are no extension entries.
    pub fn isEmpty(): bool {
        return _.entries.items.len == 0;
    }

    /// Look up an extension value by exact key.
    pub fn get(key: []const u8): JsonValue? {
        for (entry of _.entries.items) {
            if (std.mem.eql(u8, entry.key, key)) return entry.value;
        }
        return null;
    }

    /// Return `true` if `key` exists in this `Extensions` map.
    pub fn containsKey(key: []const u8): bool {
        return _.get(key) != null;
    }

    /// Insert or replace an extension entry (without auto-prefixing, matching `FromIterator`).
    pub fn insert(*_, alloc: std.mem.Allocator, key: []const u8, value: JsonValue): !void {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (std.mem.eql(u8, _.entries.items[i].key, key)) {
                _.entries.items[i].value = value;
                return;
            }
            i += 1;
        }
        try _.entries.append(alloc, ExtensionEntry {
            key: key,
            value: value,
            owned_key: false,
        });
    }

    /// Insert or replace an extension entry, automatically prefixing `"x-"` if missing.
    pub fn insertPrefixed(*_, alloc: std.mem.Allocator, key: []const u8, value: JsonValue): !void {
        if (std.mem.startsWith(u8, key, EXTENSION_PREFIX)) {
            try _.insert(alloc, key, value);
            return;
        }
        const parts: [2][]const u8 = [ EXTENSION_PREFIX, key ];
        const prefixed = try std.mem.concat(alloc, u8, parts[0..]);
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (std.mem.eql(u8, _.entries.items[i].key, prefixed)) {
                unsafe { alloc.free(prefixed); }
                _.entries.items[i].value = value;
                return;
            }
            i += 1;
        }
        try _.entries.append(alloc, ExtensionEntry {
            key: prefixed,
            value: value,
            owned_key: true,
        });
    }

    /// Merge `other` extensions into `self` (overwriting duplicate keys).
    pub fn merge(*_, alloc: std.mem.Allocator, other: Extensions): !void {
        for (entry of other.entries.items) {
            if (entry.owned_key) {
                const dup = try unsafe { alloc.dupe(u8, entry.key) };
                let replaced = false;
                let i: usize = 0;
                while (i < _.entries.items.len) {
                    if (std.mem.eql(u8, _.entries.items[i].key, dup)) {
                        unsafe { alloc.free(dup); }
                        _.entries.items[i].value = entry.value;
                        replaced = true;
                        break;
                    }
                    i += 1;
                }
                if (!replaced) {
                    try _.entries.append(alloc, ExtensionEntry {
                        key: dup,
                        value: entry.value,
                        owned_key: true,
                    });
                }
            } else {
                try _.insert(alloc, entry.key, entry.value);
            }
        }
    }

    /// Clone all entries into a new `Extensions` instance.
    pub fn clone(alloc: std.mem.Allocator): !Extensions {
        let out = Extensions.new();
        try out.merge(alloc, _);
        return out;
    }

    /// Equality comparison against another `Extensions`.
    pub fn eql(other: Extensions): bool {
        if (_.entries.items.len != other.entries.items.len) return false;
        for (entry of _.entries.items) {
            const ov = other.get(entry.key) ?? return false;
            if (!jsonValueEql(entry.value, ov)) return false;
        }
        return true;
    }

    /// Flatten extension key-value pairs directly into an enclosing JSON object.
    pub fn writeFlattenedJson(w: *JsonWriter, first: *bool): !void {
        for (entry of _.entries.items) {
            try w.writeFieldKey(first, entry.key);
            try w.writeJsonValue(entry.value);
        }
    }

    /// Write `Extensions` as a standalone JSON object.
    pub fn writeJson(w: *JsonWriter): !void {
        try w.beginObject();
        let first = true;
        try _.writeFlattenedJson(w, &first);
        try w.endObject(!first);
    }

    /// Serialize `Extensions` to a compact JSON string.
    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let w = JsonWriter.init(alloc);
        errdefer w.deinit();
        try _.writeJson(&w);
        return w.toOwnedSlice();
    }

    /// Serialize `Extensions` to a pretty-printed JSON string.
    pub fn toPrettyJson(alloc: std.mem.Allocator): ![]u8 {
        let w = JsonWriter.initPretty(alloc);
        errdefer w.deinit();
        try _.writeJson(&w);
        return w.toOwnedSlice();
    }
}

/// Builder for constructing OpenAPI `Extensions` with automatic `"x-"` key prefixing.
pub struct ExtensionsBuilder {
    pub alloc: std.mem.Allocator,
    pub inner: Extensions = .{},

    /// Construct a new `ExtensionsBuilder`.
    pub static fn new(alloc: std.mem.Allocator): ExtensionsBuilder {
        return ExtensionsBuilder {
            alloc: alloc,
            inner: Extensions.new(),
        };
    }

    /// Add a key-value pair to the extensions. Keys without `"x-"` prefix are prefixed automatically.
    pub fn add(key: []const u8, value: JsonValue): !ExtensionsBuilder {
        let next = ExtensionsBuilder { alloc: _.alloc, inner: _.inner };
        try next.inner.insertPrefixed(next.alloc, key, value);
        return next;
    }

    /// Finalize and return the built `Extensions`.
    pub fn build(): Extensions {
        return _.inner;
    }
}

/// Helper to compare two optional `Extensions`.
pub fn optExtensionsEql(a: Extensions?, b: Extensions?): bool {
    if (a == null and b == null) return true;
    if (a == null or b == null) return false;
    return a.?.eql(b.?);
}
