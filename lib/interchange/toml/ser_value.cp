// Source: crates.io/toml (https://github.com/toml-rs/toml)
// 1:1 CP port of `toml::ser::value` (`TomlValueSerializer`, `TomlKeySerializer`, `TomlArrayValueSerializer`, `TomlMapValueSerializer`, `TomlEnumSerializer`).

const std = @import("std");
import { Datetime } from "./datetime.cp";
import {
    BufferTomlWriter,
    writeTomlKeyStr,
    writeTomlFloat64,
    writeTomlStringAuto,
    TomlIntegerFormat,
} from "./writer.cp";
import { TomlSerError, TomlSerErrorKind } from "./ser.cp";

/// Compile-time feature gate for value-level TOML serializers (`toml::ser::value`).
const FEATURE_TOML_SER_VALUE: bool = true;

/// Result wrapper for key serialization (`toml::ser::value::KeySerializer`).
pub struct KeySerResult {
    pub is_ok: bool = false,
    pub key: []u8 = "",
    pub error_info: TomlSerError = TomlSerError{},

    pub static fn ok(k: []u8): KeySerResult { return KeySerResult{ is_ok: true, key: k }; }
    pub static fn err(e: TomlSerError): KeySerResult { return KeySerResult{ is_ok: false, error_info: e }; }
}

/// Serializes primitive keys into valid TOML key strings (`toml::ser::value::KeySerializer`).
pub struct TomlKeySerializer {
    /// Allocator owning encoded key slices.
    pub allocator: std.mem.Allocator,

    /// Creates a new `TomlKeySerializer`.
    pub static fn init(allocator: std.mem.Allocator): TomlKeySerializer {
        return TomlKeySerializer{ allocator: allocator };
    }

    /// Serializes a string slice as a TOML key (bare if valid, otherwise quoted).
    pub fn serializeStr(s: []const u8): !KeySerResult {
        let w = BufferTomlWriter.init(_.allocator);
        errdefer w.deinit();
        try writeTomlKeyStr(&w, s);
        let owned = try w.toOwnedSlice();
        return KeySerResult.ok(owned);
    }

    /// Serializes a signed 64-bit integer as a TOML bare key.
    pub fn serializeI64(v: i64): !KeySerResult {
        let tmp: [32]u8 = undefined;
        let rendered = std.fmt.bufPrint(&tmp, "{d}", .{v}) catch return error.OutOfMemory;
        let w = BufferTomlWriter.init(_.allocator);
        errdefer w.deinit();
        try writeTomlKeyStr(&w, rendered);
        let owned = try w.toOwnedSlice();
        return KeySerResult.ok(owned);
    }

    /// Serializes an unsigned 64-bit integer as a TOML bare key.
    pub fn serializeU64(v: u64): !KeySerResult {
        let tmp: [32]u8 = undefined;
        let rendered = std.fmt.bufPrint(&tmp, "{d}", .{v}) catch return error.OutOfMemory;
        let w = BufferTomlWriter.init(_.allocator);
        errdefer w.deinit();
        try writeTomlKeyStr(&w, rendered);
        let owned = try w.toOwnedSlice();
        return KeySerResult.ok(owned);
    }

    /// Serializes a boolean as `"true"` or `"false"` key.
    pub fn serializeBool(v: bool): !KeySerResult {
        let s: []const u8 = if (v) { "true" } else { "false" };
        let dup = try unsafe { _.allocator.dupe(u8, s) };
        return KeySerResult.ok(dup);
    }

    /// Rejects non-stringable key types (`KeyNotString`).
    pub fn rejectUnsupported(): KeySerResult {
        return KeySerResult.err(TomlSerError.keyNotString());
    }
}

/// Standalone TOML value serializer mirroring `toml::ser::ValueSerializer`.
///
/// Writes scalar, array, inline table, and enum representations directly into a `BufferTomlWriter`.
pub struct TomlValueSerializer {
    /// Target `BufferTomlWriter`.
    pub writer: *BufferTomlWriter,
    /// Optional error recorded during serialization.
    pub last_error: TomlSerError? = null,

    /// Wraps a `BufferTomlWriter`.
    pub static fn new(writer: *BufferTomlWriter): TomlValueSerializer {
        return TomlValueSerializer{ writer: writer, last_error: null };
    }

    /// Serializes a `bool`.
    pub fn serializeBool(*_, v: bool): !void {
        try _.writer.writeBool(v);
    }

    /// Serializes an `i8`.
    pub fn serializeI8(*_, v: i8): !void {
        try _.writer.writeI64(v as i64);
    }

    /// Serializes an `i16`.
    pub fn serializeI16(*_, v: i16): !void {
        try _.writer.writeI64(v as i64);
    }

    /// Serializes an `i32`.
    pub fn serializeI32(*_, v: i32): !void {
        try _.writer.writeI64(v as i64);
    }

    /// Serializes an `i64`.
    pub fn serializeI64(*_, v: i64): !void {
        try _.writer.writeI64(v);
    }

    /// Serializes a `u8`.
    pub fn serializeU8(*_, v: u8): !void {
        try _.writer.writeI64(v as i64);
    }

    /// Serializes a `u16`.
    pub fn serializeU16(*_, v: u16): !void {
        try _.writer.writeI64(v as i64);
    }

    /// Serializes a `u32`.
    pub fn serializeU32(*_, v: u32): !void {
        try _.writer.writeI64(v as i64);
    }

    /// Serializes a `u64`, recording `OutOfRange` if `v > i64::MAX`.
    pub fn serializeU64(*_, v: u64): !bool {
        if (v > 9223372036854775807) {
            _.last_error = TomlSerError.outOfRange("u64 out of TOML i64 range");
            return false;
        }
        try _.writer.writeI64(v as i64);
        return true;
    }

    /// Serializes an integer with a custom `TomlIntegerFormat` (hex/oct/bin/grouped).
    pub fn serializeFormattedInt(*_, v: i64, fmt: TomlIntegerFormat): !void {
        try fmt.writeI64(_.writer, v);
    }

    /// Serializes an `f32`.
    pub fn serializeF32(*_, v: f32): !void {
        try writeTomlFloat64(_.writer, v as f64);
    }

    /// Serializes an `f64`.
    pub fn serializeF64(*_, v: f64): !void {
        try writeTomlFloat64(_.writer, v);
    }

    /// Serializes a single Unicode scalar value as a TOML string.
    pub fn serializeChar(*_, cp: u21): !void {
        let enc: [4]u8 = undefined;
        let n = std.unicode.utf8Encode(cp, &enc) catch {
            _.last_error = TomlSerError.custom("invalid Unicode scalar");
            return;
        };
        try writeTomlStringAuto(_.writer, enc[0..n]);
    }

    /// Serializes a UTF-8 string slice.
    pub fn serializeStr(*_, s: []const u8): !void {
        try writeTomlStringAuto(_.writer, s);
    }

    /// Serializes a byte slice as a TOML array of integers `[b0, b1, ...]`.
    pub fn serializeBytes(*_, bytes: []const u8): !void {
        try _.writer.openArray();
        let i: usize = 0;
        while (i < bytes.len) {
            if (i > 0) {
                try _.writer.writeStr(", ");
            }
            try _.writer.writeI64(bytes[i] as i64);
            i += 1;
        }
        try _.writer.closeArray();
    }

    /// Serializes a `Datetime`.
    pub fn serializeDatetime(*_, dt: Datetime): !void {
        try _.writer.writeDatetime(dt);
    }

    /// Records `UnsupportedNone` when attempting to serialize `null`/`None` directly as a value.
    pub fn serializeNone(*_): bool {
        _.last_error = TomlSerError.unsupportedNone();
        return false;
    }

    /// Serializes a unit enum variant as a TOML string (`"Variant"`).
    pub fn serializeUnitVariant(*_, variant_name: []const u8): !void {
        try writeTomlStringAuto(_.writer, variant_name);
    }

    /// Begins serializing an inline array `[ ... ]`.
    pub fn beginArray(*_): !TomlArrayValueSerializer {
        try _.writer.openArray();
        return TomlArrayValueSerializer{ writer: _.writer, count: 0 };
    }

    /// Begins serializing an inline table `{ ... }`.
    pub fn beginMap(*_): !TomlMapValueSerializer {
        try _.writer.openInlineTable();
        return TomlMapValueSerializer{ writer: _.writer, count: 0, pad_spaces: true };
    }

    /// Begins serializing an externally tagged newtype/struct variant `{ Variant = ... }`.
    pub fn beginExternallyTaggedVariant(*_, variant_name: []const u8): !void {
        try _.writer.writeStr("{ ");
        try writeTomlKeyStr(_.writer, variant_name);
        try _.writer.writeStr(" = ");
    }

    /// Finishes an externally tagged variant by emitting ` }`.
    pub fn endExternallyTaggedVariant(*_): !void {
        try _.writer.writeStr(" }");
    }
}

/// Streaming inline array serializer mirroring `toml::ser::value::SerializeValueArray`.
pub struct TomlArrayValueSerializer {
    /// Target `BufferTomlWriter`.
    pub writer: *BufferTomlWriter,
    /// Number of elements emitted so far.
    pub count: usize = 0,

    /// Emits a comma separator before the next element if `count > 0`.
    fn sep(*_): !void {
        if (_.count > 0) {
            try _.writer.writeStr(", ");
        }
        _.count += 1;
    }

    /// Appends a boolean element.
    pub fn elemBool(*_, v: bool): !void {
        try _.sep();
        try _.writer.writeBool(v);
    }

    /// Appends an `i64` element.
    pub fn elemI64(*_, v: i64): !void {
        try _.sep();
        try _.writer.writeI64(v);
    }

    /// Appends an `f64` element.
    pub fn elemF64(*_, v: f64): !void {
        try _.sep();
        try writeTomlFloat64(_.writer, v);
    }

    /// Appends a string element.
    pub fn elemStr(*_, s: []const u8): !void {
        try _.sep();
        try writeTomlStringAuto(_.writer, s);
    }

    /// Appends a `Datetime` element.
    pub fn elemDatetime(*_, dt: Datetime): !void {
        try _.sep();
        try _.writer.writeDatetime(dt);
    }

    /// Closes the array with `]`.
    pub fn end(*_): !void {
        try _.writer.closeArray();
    }
}

/// Streaming inline table serializer mirroring `toml::ser::value::SerializeMap`.
pub struct TomlMapValueSerializer {
    /// Target `BufferTomlWriter`.
    pub writer: *BufferTomlWriter,
    /// Number of key-value pairs emitted so far.
    pub count: usize = 0,
    /// Whether to emit spaces inside `{ ... }`.
    pub pad_spaces: bool = true,

    /// Writes key prefix + ` = `.
    fn writeEntryKey(*_, key: []const u8): !void {
        if (_.count == 0) {
            if (_.pad_spaces) {
                try _.writer.space();
            }
        } else {
            try _.writer.writeStr(", ");
        }
        _.count += 1;
        try writeTomlKeyStr(_.writer, key);
        try _.writer.writeStr(" = ");
    }

    /// Emits a string field.
    pub fn fieldStr(*_, key: []const u8, val: []const u8): !void {
        try _.writeEntryKey(key);
        try writeTomlStringAuto(_.writer, val);
    }

    /// Emits an `i64` field.
    pub fn fieldI64(*_, key: []const u8, val: i64): !void {
        try _.writeEntryKey(key);
        try _.writer.writeI64(val);
    }

    /// Emits an `f64` field.
    pub fn fieldF64(*_, key: []const u8, val: f64): !void {
        try _.writeEntryKey(key);
        try writeTomlFloat64(_.writer, val);
    }

    /// Emits a `bool` field.
    pub fn fieldBool(*_, key: []const u8, val: bool): !void {
        try _.writeEntryKey(key);
        try _.writer.writeBool(val);
    }

    /// Emits a `Datetime` field.
    pub fn fieldDatetime(*_, key: []const u8, dt: Datetime): !void {
        try _.writeEntryKey(key);
        try _.writer.writeDatetime(dt);
    }

    /// Emits an optional string field (omits key when `val == null`, matching TOML serde semantics).
    pub fn fieldOptionalStr(*_, key: []const u8, val: ([]const u8)?): !void {
        if (s := val) {
            try _.fieldStr(key, s);
        }
    }

    /// Emits an optional `i64` field (omits key when `val == null`).
    pub fn fieldOptionalI64(*_, key: []const u8, val: i64?): !void {
        if (n := val) {
            try _.fieldI64(key, n);
        }
    }

    /// Closes the inline table with `}`.
    pub fn end(*_): !void {
        if (_.count > 0 and _.pad_spaces) {
            try _.writer.space();
        }
        try _.writer.closeInlineTable();
    }
}
