// Path-tracking Deserializer, SeqAccess, MapAccess, CaptureKey, and TrackedSeed
// for serde_ignored (crates.io/serde_ignored@0.1.14).
// Mirrors upstream Deserializer / Wrap / CaptureKey / SeqAccess / MapAccess semantics.

const std = @import("std");
import { JsonValue, JsonField, JsonTag } from "cap:json";
import { Path, PathKind, IgnoredCallback } from "./path";

/// Errors returned during path-tracked deserialization.
pub const DeserializeError = error {
    InvalidType,
    MissingField,
    InvalidValue,
    OutOfRange,
    JsonParseError,
    OutOfMemory,
    InvalidKey,
    EndOfSequence,
    EndOfMap,
};

/// Captures a map key of any supported primitive type as a string representation,
/// mirroring upstream `CaptureKey<'a, X>`.
pub struct CaptureKey {
    buf: [128]u8 = undefined,
    len: usize = 0,
    borrowed: ([]const u8)? = null,

    pub static fn init(): CaptureKey {
        return CaptureKey{};
    }

    /// Captures a string key directly without copying.
    pub fn captureStr(*_, s: []const u8) {
        _.borrowed = s;
        _.len = 0;
    }

    /// Captures a boolean key (`"true"` / `"false"`).
    pub fn captureBool(*_, v: bool) {
        _.borrowed = if (v) "true" else "false";
        _.len = 0;
    }

    /// Captures a signed 64-bit integer key.
    pub fn captureI64(*_, v: i64) {
        _.borrowed = null;
        const formatted = std.fmt.bufPrint(&_.buf, "{d}", .{v}) catch {
            _.borrowed = "?";
            _.len = 0;
            return;
        };
        _.len = formatted.len;
    }

    /// Captures an unsigned 64-bit integer key.
    pub fn captureU64(*_, v: u64) {
        _.borrowed = null;
        const formatted = std.fmt.bufPrint(&_.buf, "{d}", .{v}) catch {
            _.borrowed = "?";
            _.len = 0;
            return;
        };
        _.len = formatted.len;
    }

    /// Captures a floating-point key.
    pub fn captureF64(*_, v: f64) {
        _.borrowed = null;
        const formatted = std.fmt.bufPrint(&_.buf, "{d}", .{v}) catch {
            _.borrowed = "?";
            _.len = 0;
            return;
        };
        _.len = formatted.len;
    }

    /// Captures a Unicode scalar codepoint key.
    pub fn captureChar(*_, cp: u21) {
        _.borrowed = null;
        const encoded_len = std.unicode.utf8Encode(cp, &_.buf) catch {
            _.borrowed = "?";
            _.len = 0;
            return;
        };
        _.len = encoded_len;
    }

    /// Captures a raw byte slice key (using UTF-8 if valid, else `"?"`).
    pub fn captureBytes(*_, bytes: []const u8) {
        if (std.unicode.utf8ValidateSlice(bytes)) {
            _.borrowed = bytes;
            _.len = 0;
        } else {
            _.borrowed = "?";
            _.len = 0;
        }
    }

    /// Captures a unit / none / unknown key as `"?"` (matches upstream CaptureKey fallback).
    pub fn captureUnknown(*_) {
        _.borrowed = "?";
        _.len = 0;
    }

    /// Captures a key from a `JsonValue`.
    pub fn captureJson(*_, val: JsonValue) {
        switch (val.tag) {
            .String => _.captureStr(val.str_val),
            .Bool => _.captureBool(val.bool_val),
            .Number => _.captureF64(val.num_val),
            .Null, .Array, .Object => _.captureUnknown(),
        }
    }

    /// Returns the captured key slice.
    pub fn asStr(*_): []const u8 {
        if (b := _.borrowed) return b;
        return _.buf[0.._.len];
    }

    /// Returns true if a key has been captured.
    pub fn hasKey(): bool {
        return _.borrowed != null || _.len > 0;
    }

    /// Resets the captured key state.
    pub fn reset(*_) {
        _.borrowed = null;
        _.len = 0;
    }
}

/// Sequence access adapter that tracks the current element index and constructs
/// `Path::Seq { parent, index }` for every visited or ignored element.
pub struct SeqAccess {
    items: []const JsonValue,
    index: usize = 0,
    parent_path: *const Path,
    callback: IgnoredCallback,

    pub static fn init(
        items: []const JsonValue,
        parent_path: *const Path,
        cb: IgnoredCallback,
    ): SeqAccess {
        return SeqAccess{
            items: items,
            index: 0,
            parent_path: parent_path,
            callback: cb,
        };
    }

    /// Returns the number of remaining elements in the sequence.
    pub fn sizeHint(): usize {
        if (_.index >= _.items.len) return 0;
        return _.items.len - _.index;
    }

    /// Returns true if all elements have been consumed.
    pub fn isExhausted(): bool {
        return _.index >= _.items.len;
    }

    /// Returns the index of the next element to be yielded.
    pub fn currentIndex(): usize {
        return _.index;
    }

    /// Advances the sequence and returns the next element along with its child `Path`.
    pub fn nextElement(*_): SeqElement? {
        if (_.index >= _.items.len) return null;
        const idx = _.index;
        _.index += 1;
        return SeqElement{
            value: _.items[idx],
            path: Path.seq(_.parent_path, idx),
            callback: _.callback,
        };
    }

    /// Marks the next element as ignored (invoking callback with `Path::Seq`), returning true if one existed.
    pub fn ignoreNextElement(*_): bool {
        if (_.index >= _.items.len) return false;
        const idx = _.index;
        _.index += 1;
        const elem_path = Path.seq(_.parent_path, idx);
        _.callback.invoke(&elem_path);
        return true;
    }

    /// Marks all remaining elements in the sequence as ignored.
    pub fn ignoreRemaining(*_): usize {
        let count: usize = 0;
        while (_.ignoreNextElement()) {
            count += 1;
        }
        return count;
    }
}

/// Single element yielded by `SeqAccess.nextElement()`.
pub struct SeqElement {
    value: JsonValue,
    path: Path,
    callback: IgnoredCallback,

    /// Creates a `Deserializer` positioned at this sequence element.
    pub fn deserializer(): Deserializer {
        return Deserializer.withPath(_.value, _.callback, _.path);
    }

    /// Reports this sequence element as ignored.
    pub fn ignore() {
        _.callback.invoke(&_.path);
    }
}

/// Map access adapter that captures each entry's key via `CaptureKey` and constructs
/// `Path::Map { parent, key }` for every visited or ignored entry.
pub struct MapAccess {
    fields: []const JsonField,
    index: usize = 0,
    parent_path: *const Path,
    callback: IgnoredCallback,
    captured_key: CaptureKey = CaptureKey.init(),
    has_pending_value: bool = false,

    pub static fn init(
        fields: []const JsonField,
        parent_path: *const Path,
        cb: IgnoredCallback,
    ): MapAccess {
        return MapAccess{
            fields: fields,
            index: 0,
            parent_path: parent_path,
            callback: cb,
            captured_key: CaptureKey.init(),
            has_pending_value: false,
        };
    }

    /// Returns the number of remaining map entries.
    pub fn sizeHint(): usize {
        if (_.index >= _.fields.len) return 0;
        return _.fields.len - _.index;
    }

    /// Returns true if all map entries have been consumed.
    pub fn isExhausted(): bool {
        return _.index >= _.fields.len && !_.has_pending_value;
    }

    /// Advances to the next key in the map, capturing it in `captured_key`.
    pub fn nextKey(*_): ([]const u8)? {
        if (_.has_pending_value) {
            // Previous value was never read — skip it silently as consumed
            _.has_pending_value = false;
        }
        if (_.index >= _.fields.len) return null;
        const field = _.fields[_.index];
        _.captured_key.captureStr(field.key);
        _.has_pending_value = true;
        return _.captured_key.asStr();
    }

    /// Returns the `MapEntry` for the key just returned by `nextKey()`.
    pub fn nextValue(*_): DeserializeError!MapEntry {
        if (!_.has_pending_value || _.index >= _.fields.len) {
            return DeserializeError.EndOfMap;
        }
        const field = _.fields[_.index];
        _.index += 1;
        _.has_pending_value = false;
        return MapEntry{
            key: field.key,
            value: field.value,
            path: Path.map(_.parent_path, _.captured_key.asStr()),
            callback: _.callback,
        };
    }

    /// Convenience method: advances to the next `(key, value)` entry in one step.
    pub fn nextEntry(*_): MapEntry? {
        if (_.nextKey() == null) return null;
        return _.nextValue() catch return null;
    }

    /// Marks the pending value (after `nextKey()`) as ignored, invoking callback with `Path::Map`.
    pub fn ignoreValue(*_): DeserializeError!void {
        const entry = try _.nextValue();
        entry.ignore();
    }

    /// Marks all remaining map entries as ignored.
    pub fn ignoreRemaining(*_): usize {
        let count: usize = 0;
        while (entry := _.nextEntry()) {
            entry.ignore();
            count += 1;
        }
        return count;
    }
}

/// Single key-value entry yielded by `MapAccess`.
pub struct MapEntry {
    key: []const u8,
    value: JsonValue,
    path: Path,
    callback: IgnoredCallback,

    /// Creates a `Deserializer` positioned at this map entry's value.
    pub fn deserializer(): Deserializer {
        return Deserializer.withPath(_.value, _.callback, _.path);
    }

    /// Reports this map entry as ignored.
    pub fn ignore() {
        _.callback.invoke(&_.path);
    }
}

/// Path-tracking Deserializer adapter mirroring `serde_ignored::Deserializer<'a, 'b, D, F>`.
///
/// All typed `deserialize*` methods validate and extract values from the underlying
/// `JsonValue`, while `deserializeIgnoredAny()` invokes `callback` with the current `Path`.
pub struct Deserializer {
    value: JsonValue,
    callback: IgnoredCallback,
    path: Path,

    /// Creates a new root `Deserializer` with `Path::Root`.
    pub static fn init(val: JsonValue, cb: IgnoredCallback): Deserializer {
        return Deserializer{
            value: val,
            callback: cb,
            path: Path.root(),
        };
    }

    /// Creates a child `Deserializer` at a specific `Path`.
    pub static fn withPath(val: JsonValue, cb: IgnoredCallback, p: Path): Deserializer {
        return Deserializer{
            value: val,
            callback: cb,
            path: p,
        };
    }

    /// Returns a read-only pointer to the current path.
    pub fn currentPath(*_): *const Path {
        return &_.path;
    }

    /// Returns the underlying `JsonTag` of the current value.
    pub fn tag(): JsonTag {
        return _.value.tag;
    }

    /// Reports the current value as ignored, invoking the callback with `_.path`.
    /// Mirrors `serde::Deserializer::deserialize_ignored_any`.
    pub fn deserializeIgnoredAny() {
        _.callback.invoke(&_.path);
    }

    /// Deserializes a boolean value.
    pub fn deserializeBool(): DeserializeError!bool {
        if (_.value.tag != .Bool) return DeserializeError.InvalidType;
        return _.value.bool_val;
    }

    /// Deserializes a signed 64-bit integer.
    pub fn deserializeI64(): DeserializeError!i64 {
        if (_.value.tag != .Number) return DeserializeError.InvalidType;
        const n = _.value.num_val;
        if (!std.math.isFinite(n)) return DeserializeError.InvalidValue;
        const trunc = @trunc(n);
        if (trunc != n) return DeserializeError.InvalidValue;
        if (n < -9223372036854775808.0 || n >= 9223372036854775808.0) {
            return DeserializeError.OutOfRange;
        }
        return @intFromFloat(n);
    }

    /// Deserializes an unsigned 64-bit integer.
    pub fn deserializeU64(): DeserializeError!u64 {
        if (_.value.tag != .Number) return DeserializeError.InvalidType;
        const n = _.value.num_val;
        if (!std.math.isFinite(n)) return DeserializeError.InvalidValue;
        const trunc = @trunc(n);
        if (trunc != n) return DeserializeError.InvalidValue;
        if (n < 0.0 || n >= 18446744073709551616.0) {
            return DeserializeError.OutOfRange;
        }
        return @intFromFloat(n);
    }

    /// Deserializes an `i8`.
    pub fn deserializeI8(): DeserializeError!i8 {
        const v = try _.deserializeI64();
        if (v < -128 || v > 127) return DeserializeError.OutOfRange;
        return @intCast(v);
    }

    /// Deserializes an `i16`.
    pub fn deserializeI16(): DeserializeError!i16 {
        const v = try _.deserializeI64();
        if (v < -32768 || v > 32767) return DeserializeError.OutOfRange;
        return @intCast(v);
    }

    /// Deserializes an `i32`.
    pub fn deserializeI32(): DeserializeError!i32 {
        const v = try _.deserializeI64();
        if (v < -2147483648 || v > 2147483647) return DeserializeError.OutOfRange;
        return @intCast(v);
    }

    /// Deserializes a `u8`.
    pub fn deserializeU8(): DeserializeError!u8 {
        const v = try _.deserializeU64();
        if (v > 255) return DeserializeError.OutOfRange;
        return @intCast(v);
    }

    /// Deserializes a `u16`.
    pub fn deserializeU16(): DeserializeError!u16 {
        const v = try _.deserializeU64();
        if (v > 65535) return DeserializeError.OutOfRange;
        return @intCast(v);
    }

    /// Deserializes a `u32`.
    pub fn deserializeU32(): DeserializeError!u32 {
        const v = try _.deserializeU64();
        if (v > 4294967295) return DeserializeError.OutOfRange;
        return @intCast(v);
    }

    /// Deserializes a `usize`.
    pub fn deserializeUsize(): DeserializeError!usize {
        const v = try _.deserializeU64();
        return @intCast(v);
    }

    /// Deserializes an `f32`.
    pub fn deserializeF32(): DeserializeError!f32 {
        if (_.value.tag != .Number) return DeserializeError.InvalidType;
        return @floatCast(_.value.num_val);
    }

    /// Deserializes an `f64`.
    pub fn deserializeF64(): DeserializeError!f64 {
        if (_.value.tag != .Number) return DeserializeError.InvalidType;
        return _.value.num_val;
    }

    /// Deserializes a borrowed string slice.
    pub fn deserializeStr(): DeserializeError![]const u8 {
        if (_.value.tag != .String) return DeserializeError.InvalidType;
        return _.value.str_val;
    }

    /// Deserializes an owned duplicated string.
    pub fn deserializeString(alloc: std.mem.Allocator): DeserializeError![]u8 {
        const s = try _.deserializeStr();
        return unsafe { alloc.dupe(u8, s) } catch return DeserializeError.OutOfMemory;
    }

    /// Deserializes a single Unicode scalar `char` (`u21`) from a 1-codepoint string.
    pub fn deserializeChar(): DeserializeError!u21 {
        const s = try _.deserializeStr();
        if (s.len == 0) return DeserializeError.InvalidValue;
        const cp_len = std.unicode.utf8ByteSequenceLength(s[0]) catch return DeserializeError.InvalidValue;
        if (cp_len != s.len) return DeserializeError.InvalidValue;
        return std.unicode.utf8Decode(s) catch return DeserializeError.InvalidValue;
    }

    /// Deserializes a JSON `null` unit value.
    pub fn deserializeUnit(): DeserializeError!void {
        if (_.value.tag != .Null) return DeserializeError.InvalidType;
    }

    /// Checks whether an optional value is present; if non-null, returns a child
    /// `Deserializer` wrapped in `Path::Some { parent }`.
    pub fn deserializeOption(*_): Deserializer? {
        if (_.value.tag == .Null) return null;
        return Deserializer.withPath(_.value, _.callback, Path.some(&_.path));
    }

    /// Creates a child `Deserializer` wrapped in `Path::NewtypeStruct { parent }`.
    pub fn deserializeNewtypeStruct(*_): Deserializer {
        return Deserializer.withPath(_.value, _.callback, Path.newtypeStruct(&_.path));
    }

    /// Creates a child `Deserializer` wrapped in `Path::NewtypeVariant { parent }`.
    pub fn deserializeNewtypeVariant(*_): Deserializer {
        return Deserializer.withPath(_.value, _.callback, Path.newtypeVariant(&_.path));
    }

    /// Begins deserializing a JSON array as a path-tracked `SeqAccess`.
    pub fn deserializeSeq(*_): DeserializeError!SeqAccess {
        if (_.value.tag != .Array) return DeserializeError.InvalidType;
        return SeqAccess.init(_.value.arr_val, &_.path, _.callback);
    }

    /// Begins deserializing a JSON object as a path-tracked `MapAccess`.
    pub fn deserializeMap(*_): DeserializeError!MapAccess {
        if (_.value.tag != .Object) return DeserializeError.InvalidType;
        return MapAccess.init(_.value.obj_val, &_.path, _.callback);
    }
}
