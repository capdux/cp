// Source: crates.io/toml (https://github.com/toml-rs/toml)
// 1:1 CP port of `toml_edit::de` & `toml_edit::ser` (`EditDeError`, `EditSerError`, `EditDeserializer`, `EditSerializer`, `EditValueSerializer`, `EditPrettySerializer`).

const std = @import("std");
import { TomlSpan } from "./spanned.cp";
import { Datetime } from "./datetime.cp";
import { TomlError } from "./error.cp";
import { Key } from "./edit_key.cp";
import { EditValue, EditArray, EditInlineTable } from "./edit_value.cp";
import { EditItem, EditTable, EditArrayOfTables } from "./edit_table.cp";
import { DocumentMut } from "./edit_document.cp";
import { parseDocumentMut } from "./edit_parser.cp";
import { PrettyFormatVisitor } from "./edit_visit.cp";

/// Compile-time feature gate for `toml_edit` serde serialization & deserialization.
const FEATURE_TOML_EDIT_SERDE: bool = true;

/// Error kind for `toml_edit::de::Error`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum EditDeErrorKind: u8 {
    /// Syntax or structural TOML parse error.
    Parse = 0,
    /// Type mismatch between expected type and actual TOML item.
    TypeMismatch = 1,
    /// Required key missing from table.
    MissingField = 2,
    /// Unknown key encountered in strict deserialization.
    UnknownField = 3,
    /// Integer or float value out of target numeric range.
    OutOfRange = 4,
    /// Custom deserialization error.
    Custom = 5,
}

/// Deserialization error mirroring `toml_edit::de::Error`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct EditDeError {
    /// Structured error category.
    pub kind: EditDeErrorKind = .Custom,
    /// Human-readable error description.
    pub message: []const u8 = "",
    /// Optional byte span in source.
    pub span: TomlSpan? = null,
    /// Optional dotted key path where error occurred.
    pub key_path: []const u8 = "",

    /// Creates an `EditDeError` from a `TomlError`.
    pub static fn fromTomlError(err: TomlError): EditDeError {
        return EditDeError{
            kind: .Parse,
            message: err.message,
            span: err.span,
            key_path: "",
        };
    }

    /// Creates a type-mismatch error.
    pub static fn typeMismatch(msg: []const u8, span: TomlSpan?): EditDeError {
        return EditDeError{ kind: .TypeMismatch, message: msg, span: span };
    }

    /// Creates a missing-field error.
    pub static fn missingField(field: []const u8): EditDeError {
        return EditDeError{ kind: .MissingField, message: "missing required field", key_path: field };
    }

    /// Creates an out-of-range error.
    pub static fn outOfRange(msg: []const u8, span: TomlSpan?): EditDeError {
        return EditDeError{ kind: .OutOfRange, message: msg, span: span };
    }

    /// Creates a custom deserialization error.
    pub static fn custom(msg: []const u8): EditDeError {
        return EditDeError{ kind: .Custom, message: msg };
    }

    /// Attaches a dotted key path context to this error.
    pub fn withKey(key: []const u8): EditDeError {
        return EditDeError{
            kind: _.kind,
            message: _.message,
            span: _.span,
            key_path: key,
        };
    }

    /// Formats the error into an owned string.
    pub fn format(allocator: std.mem.Allocator): ![]u8 {
        if (_.key_path.len > 0) {
            return try std.fmt.allocPrint(allocator, "toml_edit de error at `{s}`: {s}", .{ _.key_path, _.message });
        }
        return try std.fmt.allocPrint(allocator, "toml_edit de error: {s}", .{_.message});
    }
}

/// Error kind for `toml_edit::ser::Error`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum EditSerErrorKind: u8 {
    /// Attempted to serialize a non-table type at the TOML document root.
    UnsupportedType = 0,
    /// Attempted to serialize `null`/`None` directly as a TOML value.
    UnsupportedNone = 1,
    /// Non-string key used in a TOML table.
    KeyNotString = 2,
    /// Integer value exceeds signed 64-bit TOML integer range (`i64::MAX`).
    OutOfRange = 3,
    /// Formatting or I/O error.
    Custom = 4,
}

/// Serialization error mirroring `toml_edit::ser::Error`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct EditSerError {
    /// Structured error category.
    pub kind: EditSerErrorKind = .Custom,
    /// Human-readable error message.
    pub message: []const u8 = "",

    /// Creates an `UnsupportedType` error.
    pub static fn unsupportedType(msg: []const u8): EditSerError {
        return EditSerError{ kind: .UnsupportedType, message: msg };
    }

    /// Creates an `UnsupportedNone` error.
    pub static fn unsupportedNone(): EditSerError {
        return EditSerError{ kind: .UnsupportedNone, message: "unsupported None value in TOML" };
    }

    /// Creates a `KeyNotString` error.
    pub static fn keyNotString(): EditSerError {
        return EditSerError{ kind: .KeyNotString, message: "TOML table keys must be strings" };
    }

    /// Creates an `OutOfRange` error (e.g. `u64 > i64::MAX`).
    pub static fn outOfRange(msg: []const u8): EditSerError {
        return EditSerError{ kind: .OutOfRange, message: msg };
    }

    /// Creates a custom error.
    pub static fn custom(msg: []const u8): EditSerError {
        return EditSerError{ kind: .Custom, message: msg };
    }

    /// Formats the error into an owned string.
    pub fn format(allocator: std.mem.Allocator): ![]u8 {
        return try std.fmt.allocPrint(allocator, "toml_edit ser error: {s}", .{_.message});
    }
}

/// Deserializer over an `EditValue` mirroring `toml_edit::de::ValueDeserializer`.
pub struct EditValueDeserializer {
    /// Pointer to the target `EditValue`.
    pub value: *const EditValue,

    /// Wraps a pointer to an `EditValue`.
    pub static fn new(value: *const EditValue): EditValueDeserializer {
        return EditValueDeserializer{ value: value };
    }

    /// Deserializes a `bool`.
    pub fn asBool(): EditDeBoolResult {
        if (b := _.value.asBool()) {
            return EditDeBoolResult.ok(b);
        }
        return EditDeBoolResult.err(EditDeError.typeMismatch("expected boolean", _.value.span()));
    }

    /// Deserializes an `i64`.
    pub fn asI64(): EditDeI64Result {
        if (n := _.value.asInteger()) {
            return EditDeI64Result.ok(n);
        }
        return EditDeI64Result.err(EditDeError.typeMismatch("expected integer", _.value.span()));
    }

    /// Deserializes an `i32` with range checking.
    pub fn asI32(): EditDeI32Result {
        if (n := _.value.asInteger()) {
            if (n < std.math.minInt(i32) or n > std.math.maxInt(i32)) {
                return EditDeI32Result.err(EditDeError.outOfRange("integer out of i32 range", _.value.span()));
            }
            return EditDeI32Result.ok(n as i32);
        }
        return EditDeI32Result.err(EditDeError.typeMismatch("expected integer", _.value.span()));
    }

    /// Deserializes a `u64` (rejects negative integers).
    pub fn asU64(): EditDeU64Result {
        if (n := _.value.asInteger()) {
            if (n < 0) {
                return EditDeU64Result.err(EditDeError.outOfRange("negative integer cannot deserialize as u64", _.value.span()));
            }
            return EditDeU64Result.ok(n as u64);
        }
        return EditDeU64Result.err(EditDeError.typeMismatch("expected unsigned integer", _.value.span()));
    }

    /// Deserializes an `f64` (accepts float or promotes integer).
    pub fn asF64(): EditDeF64Result {
        if (f := _.value.asFloat()) {
            return EditDeF64Result.ok(f);
        }
        if (n := _.value.asInteger()) {
            return EditDeF64Result.ok(@floatFromInt(n));
        }
        return EditDeF64Result.err(EditDeError.typeMismatch("expected float", _.value.span()));
    }

    /// Deserializes a UTF-8 string slice.
    pub fn asStr(): EditDeStrResult {
        if (s := _.value.asStr()) {
            return EditDeStrResult.ok(s);
        }
        return EditDeStrResult.err(EditDeError.typeMismatch("expected string", _.value.span()));
    }

    /// Deserializes a `Datetime`.
    pub fn asDatetime(): EditDeDatetimeResult {
        if (dt := _.value.asDatetime()) {
            return EditDeDatetimeResult.ok(dt);
        }
        return EditDeDatetimeResult.err(EditDeError.typeMismatch("expected datetime", _.value.span()));
    }
}

/// Typed result wrappers for `EditValueDeserializer` and `EditTableDeserializer`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct EditDeBoolResult {
    pub is_ok: bool = false,
    pub value: bool = false,
    pub error_info: EditDeError = EditDeError{},

    pub static fn ok(v: bool): EditDeBoolResult { return EditDeBoolResult{ is_ok: true, value: v }; }
    pub static fn err(e: EditDeError): EditDeBoolResult { return EditDeBoolResult{ is_ok: false, error_info: e }; }
}

@[Copy, Clone, PartialEq, Eq, Debug]
pub struct EditDeI64Result {
    pub is_ok: bool = false,
    pub value: i64 = 0,
    pub error_info: EditDeError = EditDeError{},

    pub static fn ok(v: i64): EditDeI64Result { return EditDeI64Result{ is_ok: true, value: v }; }
    pub static fn err(e: EditDeError): EditDeI64Result { return EditDeI64Result{ is_ok: false, error_info: e }; }
}

@[Copy, Clone, PartialEq, Eq, Debug]
pub struct EditDeI32Result {
    pub is_ok: bool = false,
    pub value: i32 = 0,
    pub error_info: EditDeError = EditDeError{},

    pub static fn ok(v: i32): EditDeI32Result { return EditDeI32Result{ is_ok: true, value: v }; }
    pub static fn err(e: EditDeError): EditDeI32Result { return EditDeI32Result{ is_ok: false, error_info: e }; }
}

@[Copy, Clone, PartialEq, Eq, Debug]
pub struct EditDeU64Result {
    pub is_ok: bool = false,
    pub value: u64 = 0,
    pub error_info: EditDeError = EditDeError{},

    pub static fn ok(v: u64): EditDeU64Result { return EditDeU64Result{ is_ok: true, value: v }; }
    pub static fn err(e: EditDeError): EditDeU64Result { return EditDeU64Result{ is_ok: false, error_info: e }; }
}

@[Copy, Clone, Debug]
pub struct EditDeF64Result {
    pub is_ok: bool = false,
    pub value: f64 = 0.0,
    pub error_info: EditDeError = EditDeError{},

    pub static fn ok(v: f64): EditDeF64Result { return EditDeF64Result{ is_ok: true, value: v }; }
    pub static fn err(e: EditDeError): EditDeF64Result { return EditDeF64Result{ is_ok: false, error_info: e }; }
}

@[Copy, Clone, PartialEq, Eq, Debug]
pub struct EditDeStrResult {
    pub is_ok: bool = false,
    pub value: []const u8 = "",
    pub error_info: EditDeError = EditDeError{},

    pub static fn ok(v: []const u8): EditDeStrResult { return EditDeStrResult{ is_ok: true, value: v }; }
    pub static fn err(e: EditDeError): EditDeStrResult { return EditDeStrResult{ is_ok: false, error_info: e }; }
}

@[Copy, Clone, PartialEq, Eq, Debug]
pub struct EditDeDatetimeResult {
    pub is_ok: bool = false,
    pub value: Datetime = Datetime{},
    pub error_info: EditDeError = EditDeError{},

    pub static fn ok(v: Datetime): EditDeDatetimeResult { return EditDeDatetimeResult{ is_ok: true, value: v }; }
    pub static fn err(e: EditDeError): EditDeDatetimeResult { return EditDeDatetimeResult{ is_ok: false, error_info: e }; }
}

/// Table deserializer mirroring `toml_edit::de::TableMapAccess` & `TableEnumDeserializer`.
pub struct EditTableDeserializer {
    /// Target `EditTable`.
    pub table: *EditTable,

    /// Wraps an `EditTable` for structured field extraction.
    pub static fn new(table: *EditTable): EditTableDeserializer {
        return EditTableDeserializer{ table: table };
    }

    /// Reads a required string field `key`.
    pub fn requireStr(key: []const u8): EditDeStrResult {
        if (item := _.table.get(key)) {
            if (item.kind == .Value) {
                let r = EditValueDeserializer.new(&item.value_val).asStr();
                if (!r.is_ok) {
                    return EditDeStrResult.err(r.error_info.withKey(key));
                }
                return r;
            }
            return EditDeStrResult.err(EditDeError.typeMismatch("expected string value", item.span()).withKey(key));
        }
        return EditDeStrResult.err(EditDeError.missingField(key));
    }

    /// Reads an optional string field `key`, returning `default_val` if absent.
    pub fn optionalStr(key: []const u8, default_val: []const u8): EditDeStrResult {
        if (!_.table.containsKey(key)) {
            return EditDeStrResult.ok(default_val);
        }
        return _.requireStr(key);
    }

    /// Reads a required `i64` field `key`.
    pub fn requireI64(key: []const u8): EditDeI64Result {
        if (item := _.table.get(key)) {
            if (item.kind == .Value) {
                let r = EditValueDeserializer.new(&item.value_val).asI64();
                if (!r.is_ok) {
                    return EditDeI64Result.err(r.error_info.withKey(key));
                }
                return r;
            }
            return EditDeI64Result.err(EditDeError.typeMismatch("expected integer value", item.span()).withKey(key));
        }
        return EditDeI64Result.err(EditDeError.missingField(key));
    }

    /// Reads an optional `i64` field `key`.
    pub fn optionalI64(key: []const u8, default_val: i64): EditDeI64Result {
        if (!_.table.containsKey(key)) {
            return EditDeI64Result.ok(default_val);
        }
        return _.requireI64(key);
    }

    /// Reads a required `bool` field `key`.
    pub fn requireBool(key: []const u8): EditDeBoolResult {
        if (item := _.table.get(key)) {
            if (item.kind == .Value) {
                let r = EditValueDeserializer.new(&item.value_val).asBool();
                if (!r.is_ok) {
                    return EditDeBoolResult.err(r.error_info.withKey(key));
                }
                return r;
            }
            return EditDeBoolResult.err(EditDeError.typeMismatch("expected boolean value", item.span()).withKey(key));
        }
        return EditDeBoolResult.err(EditDeError.missingField(key));
    }

    /// Reads an optional `bool` field `key`.
    pub fn optionalBool(key: []const u8, default_val: bool): EditDeBoolResult {
        if (!_.table.containsKey(key)) {
            return EditDeBoolResult.ok(default_val);
        }
        return _.requireBool(key);
    }

    /// Reads a required `f64` field `key`.
    pub fn requireF64(key: []const u8): EditDeF64Result {
        if (item := _.table.get(key)) {
            if (item.kind == .Value) {
                let r = EditValueDeserializer.new(&item.value_val).asF64();
                if (!r.is_ok) {
                    return EditDeF64Result.err(r.error_info.withKey(key));
                }
                return r;
            }
            return EditDeF64Result.err(EditDeError.typeMismatch("expected float value", item.span()).withKey(key));
        }
        return EditDeF64Result.err(EditDeError.missingField(key));
    }

    /// Extracts an externally-tagged enum variant name from a single-entry table (`{ Variant = payload }`).
    pub fn extractSingleVariantKey(): EditDeStrResult {
        if (_.table.entries.items.len != 1) {
            return EditDeStrResult.err(EditDeError.typeMismatch(
                "expected single-key table for externally tagged enum",
                _.table.span,
            ));
        }
        return EditDeStrResult.ok(_.table.entries.items[0].key.key);
    }
}

/// Value-level serializer mirroring `toml_edit::ser::ValueSerializer`.
pub struct EditValueSerializer {
    /// Allocator used for compound value construction.
    pub allocator: std.mem.Allocator,

    /// Creates a new `EditValueSerializer`.
    pub static fn init(allocator: std.mem.Allocator): EditValueSerializer {
        return EditValueSerializer{ allocator: allocator };
    }

    /// Serializes a `bool` into an `EditValue`.
    pub fn serializeBool(v: bool): EditValue {
        return EditValue.fromBool(v);
    }

    /// Serializes a signed 64-bit integer into an `EditValue`.
    pub fn serializeI64(v: i64): EditValue {
        return EditValue.fromInt(v);
    }

    /// Serializes an unsigned 64-bit integer into an `EditValue`, failing if `v > i64::MAX`.
    pub fn serializeU64(v: u64): EditSerValueResult {
        if (v > 9223372036854775807) {
            return EditSerValueResult.err(EditSerError.outOfRange("u64 value exceeds i64::MAX"));
        }
        return EditSerValueResult.ok(EditValue.fromInt(v as i64));
    }

    /// Serializes an `f64` into an `EditValue`.
    pub fn serializeF64(v: f64): EditValue {
        return EditValue.fromFloat(v);
    }

    /// Serializes a UTF-8 string into an `EditValue`.
    pub fn serializeStr(s: []const u8): EditValue {
        return EditValue.fromString(s);
    }

    /// Serializes a `Datetime` into an `EditValue`.
    pub fn serializeDatetime(dt: Datetime): EditValue {
        return EditValue.fromDatetime(dt);
    }
}

/// Result wrapper for `EditValueSerializer` operations that can fail.
pub struct EditSerValueResult {
    pub is_ok: bool = false,
    pub value: EditValue = EditValue{},
    pub error_info: EditSerError = EditSerError{},

    pub static fn ok(v: EditValue): EditSerValueResult { return EditSerValueResult{ is_ok: true, value: v }; }
    pub static fn err(e: EditSerError): EditSerValueResult { return EditSerValueResult{ is_ok: false, error_info: e }; }
}

/// Document serializer mirroring `toml_edit::ser::to_document` & `to_string_pretty`.
pub struct EditDocumentSerializer {
    /// Allocator owning output buffers.
    pub allocator: std.mem.Allocator,
    /// Whether to apply `PrettyFormatVisitor` before encoding.
    pub pretty: bool = false,

    /// Creates a new `EditDocumentSerializer`.
    pub static fn init(allocator: std.mem.Allocator, pretty: bool): EditDocumentSerializer {
        return EditDocumentSerializer{ allocator: allocator, pretty: pretty };
    }

    /// Serializes a `DocumentMut` into a TOML string (optionally pretty-formatted).
    pub fn serializeDocument(*_, doc: *DocumentMut): ![]u8 {
        if (_.pretty) {
            let pv = PrettyFormatVisitor.new();
            pv.apply(doc);
        }
        return try doc.toTomlString(_.allocator);
    }
}

/// Convenience function mirroring `toml_edit::de::from_str` returning a `DocumentMut`.
pub fn editFromStr(allocator: std.mem.Allocator, input: []const u8): !EditDeDocResult {
    let res = try parseDocumentMut(allocator, input);
    if (!res.is_ok) {
        return EditDeDocResult.err(EditDeError.fromTomlError(res.err));
    }
    return EditDeDocResult.ok(res.doc);
}

/// Result wrapper for `editFromStr`.
pub struct EditDeDocResult {
    pub is_ok: bool = false,
    pub doc: DocumentMut = DocumentMut{},
    pub error_info: EditDeError = EditDeError{},

    pub static fn ok(d: DocumentMut): EditDeDocResult { return EditDeDocResult{ is_ok: true, doc: d }; }
    pub static fn err(e: EditDeError): EditDeDocResult { return EditDeDocResult{ is_ok: false, error_info: e }; }
}
