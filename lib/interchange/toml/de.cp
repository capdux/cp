// Source: crates.io/toml (https://github.com/toml-rs/toml)
// 1:1 CP port of `toml::de` (`TomlDeError`, `TomlDeserializer`, `TomlValueDeserializer`, `TomlTableDeserializer`, `fromStr`, `fromSlice`).

const std = @import("std");
import { TomlSpan, SpannedStr, SpannedInt, SpannedFloat, SpannedBool } from "./spanned.cp";
import { Datetime } from "./datetime.cp";
import { Source } from "./source.cp";
import { TomlError } from "./error.cp";
import { TomlValue, TomlTable } from "./map.cp";
import { DeValue, DeTable } from "./de_value.cp";
import { DeDocumentParser } from "./de_parser.cp";
import { DocumentMut } from "./edit_document.cp";
import { parseDocumentMut } from "./edit_parser.cp";

/// Compile-time feature gate for `toml::de` high-level deserialization API.
const FEATURE_TOML_DE: bool = true;

/// Trait for types that can be deserialized from a `DeValue` (`toml::de::Deserializer` counterpart).
pub trait TomlDeserialize {
    /// Deserializes a value from `de_val`, returning `true` on success.
    fn deserializeFromDeValue(*_, de_val: *const DeValue): bool;
}

/// Structured error category mirroring `toml::de::Error`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum TomlDeErrorKind: u8 {
    /// Syntax or structural TOML parse failure.
    Parse = 0,
    /// Unexpected TOML value type.
    InvalidType = 1,
    /// Value outside target numeric or semantic bounds.
    InvalidValue = 2,
    /// Missing required table key.
    MissingField = 3,
    /// Unknown key in strict deserialization mode.
    UnknownField = 4,
    /// Invalid UTF-8 input in `fromSlice`.
    InvalidUtf8 = 5,
    /// Custom deserialization error.
    Custom = 6,
}

/// High-level TOML deserialization error mirroring `toml::de::Error`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct TomlDeError {
    /// Structured error category.
    pub kind: TomlDeErrorKind = .Custom,
    /// Human-readable error message.
    pub message: []const u8 = "",
    /// Optional byte span in source input.
    pub span: TomlSpan? = null,
    /// Optional dotted key path where error occurred.
    pub key_path: []const u8 = "",
    /// 1-based line number (0 if unavailable).
    pub line: usize = 0,
    /// 1-based column number (0 if unavailable).
    pub column: usize = 0,

    /// Constructs a `TomlDeError` from a `TomlError`.
    pub static fn fromTomlError(err: TomlError): TomlDeError {
        return TomlDeError{
            kind: .Parse,
            message: err.message,
            span: err.span,
            key_path: "",
            line: err.line,
            column: err.column,
        };
    }

    /// Constructs an `InvalidType` error.
    pub static fn invalidType(msg: []const u8, span: TomlSpan?): TomlDeError {
        return TomlDeError{ kind: .InvalidType, message: msg, span: span };
    }

    /// Constructs an `InvalidValue` error.
    pub static fn invalidValue(msg: []const u8, span: TomlSpan?): TomlDeError {
        return TomlDeError{ kind: .InvalidValue, message: msg, span: span };
    }

    /// Constructs a `MissingField` error.
    pub static fn missingField(field: []const u8): TomlDeError {
        return TomlDeError{ kind: .MissingField, message: "missing field", key_path: field };
    }

    /// Constructs an `UnknownField` error.
    pub static fn unknownField(field: []const u8, span: TomlSpan?): TomlDeError {
        return TomlDeError{ kind: .UnknownField, message: "unknown field", key_path: field, span: span };
    }

    /// Constructs an `InvalidUtf8` error.
    pub static fn invalidUtf8(): TomlDeError {
        return TomlDeError{ kind: .InvalidUtf8, message: "invalid UTF-8 in TOML input" };
    }

    /// Constructs a custom error.
    pub static fn custom(msg: []const u8): TomlDeError {
        return TomlDeError{ kind: .Custom, message: msg };
    }

    /// Returns a copy with `key_path` attached.
    pub fn withKey(key: []const u8): TomlDeError {
        return TomlDeError{
            kind: _.kind,
            message: _.message,
            span: _.span,
            key_path: key,
            line: _.line,
            column: _.column,
        };
    }

    /// Enriches `line` and `column` from `source` when `span` is present.
    pub fn resolveLocation(source: Source): TomlDeError {
        if (sp := _.span) {
            let lc = source.lineCol(sp.start);
            return TomlDeError{
                kind: _.kind,
                message: _.message,
                span: _.span,
                key_path: _.key_path,
                line: lc.line,
                column: lc.column,
            };
        }
        return _;
    }

    /// Formats the error into an owned string.
    pub fn format(allocator: std.mem.Allocator): ![]u8 {
        if (_.line > 0 and _.key_path.len > 0) {
            return try std.fmt.allocPrint(
                allocator,
                "TOML error at line {d}, column {d} (key `{s}`): {s}",
                .{ _.line, _.column, _.key_path, _.message },
            );
        }
        if (_.line > 0) {
            return try std.fmt.allocPrint(
                allocator,
                "TOML error at line {d}, column {d}: {s}",
                .{ _.line, _.column, _.message },
            );
        }
        if (_.key_path.len > 0) {
            return try std.fmt.allocPrint(allocator, "TOML error for key `{s}`: {s}", .{ _.key_path, _.message });
        }
        return try std.fmt.allocPrint(allocator, "TOML error: {s}", .{_.message});
    }
}

/// Result wrapper for `fromStr` / `fromSlice` returning a `TomlTable`.
pub struct FromStrTableResult {
    pub is_ok: bool = false,
    pub table: TomlTable = TomlTable{},
    pub error_info: TomlDeError = TomlDeError{},

    pub static fn ok(t: TomlTable): FromStrTableResult { return FromStrTableResult{ is_ok: true, table: t }; }
    pub static fn err(e: TomlDeError): FromStrTableResult { return FromStrTableResult{ is_ok: false, error_info: e }; }
}

/// Result wrapper for `fromStrValue` returning a `TomlValue`.
pub struct FromStrValueResult {
    pub is_ok: bool = false,
    pub value: TomlValue = TomlValue{},
    pub error_info: TomlDeError = TomlDeError{},

    pub static fn ok(v: TomlValue): FromStrValueResult { return FromStrValueResult{ is_ok: true, value: v }; }
    pub static fn err(e: TomlDeError): FromStrValueResult { return FromStrValueResult{ is_ok: false, error_info: e }; }
}

/// Result wrapper for `fromStrDeTable` returning a span-preserving `DeTable`.
pub struct FromStrDeTableResult {
    pub is_ok: bool = false,
    pub table: DeTable = DeTable{},
    pub error_info: TomlDeError = TomlDeError{},

    pub static fn ok(t: DeTable): FromStrDeTableResult { return FromStrDeTableResult{ is_ok: true, table: t }; }
    pub static fn err(e: TomlDeError): FromStrDeTableResult { return FromStrDeTableResult{ is_ok: false, error_info: e }; }
}

/// Parses a UTF-8 TOML document string into a high-level `TomlTable` (`toml::from_str::<Table>`).
@cfg(FEATURE_TOML_DE)
pub fn fromStr(allocator: std.mem.Allocator, input: []const u8): !FromStrTableResult {
    let res = try DeDocumentParser.parse(allocator, input);
    if (!res.is_ok) {
        let src = Source.new(input);
        return FromStrTableResult.err(TomlDeError.fromTomlError(res.err).resolveLocation(src));
    }
    let de_root = res.root;
    defer de_root.deinit(allocator);
    let tbl = try de_root.toTomlTable(allocator);
    return FromStrTableResult.ok(tbl);
}

/// Parses a raw byte slice as UTF-8 TOML into a `TomlTable` (`toml::from_slice`).
@cfg(FEATURE_TOML_DE)
pub fn fromSlice(allocator: std.mem.Allocator, bytes: []const u8): !FromStrTableResult {
    if (!std.unicode.utf8ValidateSlice(bytes)) {
        return FromStrTableResult.err(TomlDeError.invalidUtf8());
    }
    return try fromStr(allocator, bytes);
}

/// Parses a UTF-8 TOML document string into a `TomlValue.Table`.
@cfg(FEATURE_TOML_DE)
pub fn fromStrValue(allocator: std.mem.Allocator, input: []const u8): !FromStrValueResult {
    let res = try fromStr(allocator, input);
    if (!res.is_ok) {
        return FromStrValueResult.err(res.error_info);
    }
    return FromStrValueResult.ok(TomlValue.fromTable(res.table));
}

/// Parses a UTF-8 TOML document string into a span-preserving `DeTable` for `Spanned<T>` extraction.
@cfg(FEATURE_TOML_DE)
pub fn fromStrSpanned(allocator: std.mem.Allocator, input: []const u8): !FromStrDeTableResult {
    let res = try DeDocumentParser.parse(allocator, input);
    if (!res.is_ok) {
        let src = Source.new(input);
        return FromStrDeTableResult.err(TomlDeError.fromTomlError(res.err).resolveLocation(src));
    }
    return FromStrDeTableResult.ok(res.root);
}

/// Deserializer over a parsed `DeValue` mirroring `toml::de::ValueDeserializer`.
pub struct TomlValueDeserializer {
    /// Target `DeValue`.
    pub value: *const DeValue,

    /// Wraps a `DeValue`.
    pub static fn new(value: *const DeValue): TomlValueDeserializer {
        return TomlValueDeserializer{ value: value };
    }

    /// Deserializes a `SpannedBool`.
    pub fn asSpannedBool(): DeSpannedBoolResult {
        if (_.value.kind == .Boolean) {
            return DeSpannedBoolResult.ok(SpannedBool.new(_.value.span, _.value.bool_val));
        }
        return DeSpannedBoolResult.err(TomlDeError.invalidType("expected boolean", _.value.span));
    }

    /// Deserializes a `SpannedInt` (`i64`).
    pub fn asSpannedInt(): DeSpannedIntResult {
        if (_.value.kind == .Integer) {
            return DeSpannedIntResult.ok(SpannedInt.new(_.value.span, _.value.int_val));
        }
        return DeSpannedIntResult.err(TomlDeError.invalidType("expected integer", _.value.span));
    }

    /// Deserializes a `SpannedFloat` (`f64`, promoting integer if needed).
    pub fn asSpannedFloat(): DeSpannedFloatResult {
        if (_.value.kind == .Float) {
            return DeSpannedFloatResult.ok(SpannedFloat.new(_.value.span, _.value.float_val));
        }
        if (_.value.kind == .Integer) {
            return DeSpannedFloatResult.ok(SpannedFloat.new(_.value.span, @floatFromInt(_.value.int_val)));
        }
        return DeSpannedFloatResult.err(TomlDeError.invalidType("expected float", _.value.span));
    }

    /// Deserializes a `SpannedStr`.
    pub fn asSpannedStr(): DeSpannedStrResult {
        if (_.value.kind == .String) {
            return DeSpannedStrResult.ok(SpannedStr.new(_.value.span, _.value.str_val));
        }
        return DeSpannedStrResult.err(TomlDeError.invalidType("expected string", _.value.span));
    }

    /// Deserializes a `Datetime`.
    pub fn asDatetime(): DeDatetimeResult {
        if (_.value.kind == .Datetime) {
            return DeDatetimeResult.ok(_.value.datetime_val);
        }
        return DeDatetimeResult.err(TomlDeError.invalidType("expected datetime", _.value.span));
    }
}

/// Result wrappers for `TomlValueDeserializer`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct DeSpannedBoolResult {
    pub is_ok: bool = false,
    pub value: SpannedBool = SpannedBool{},
    pub error_info: TomlDeError = TomlDeError{},
    pub static fn ok(v: SpannedBool): DeSpannedBoolResult { return DeSpannedBoolResult{ is_ok: true, value: v }; }
    pub static fn err(e: TomlDeError): DeSpannedBoolResult { return DeSpannedBoolResult{ is_ok: false, error_info: e }; }
}

@[Copy, Clone, PartialEq, Eq, Debug]
pub struct DeSpannedIntResult {
    pub is_ok: bool = false,
    pub value: SpannedInt = SpannedInt{},
    pub error_info: TomlDeError = TomlDeError{},
    pub static fn ok(v: SpannedInt): DeSpannedIntResult { return DeSpannedIntResult{ is_ok: true, value: v }; }
    pub static fn err(e: TomlDeError): DeSpannedIntResult { return DeSpannedIntResult{ is_ok: false, error_info: e }; }
}

@[Copy, Clone, Debug]
pub struct DeSpannedFloatResult {
    pub is_ok: bool = false,
    pub value: SpannedFloat = SpannedFloat{},
    pub error_info: TomlDeError = TomlDeError{},
    pub static fn ok(v: SpannedFloat): DeSpannedFloatResult { return DeSpannedFloatResult{ is_ok: true, value: v }; }
    pub static fn err(e: TomlDeError): DeSpannedFloatResult { return DeSpannedFloatResult{ is_ok: false, error_info: e }; }
}

@[Copy, Clone, PartialEq, Eq, Debug]
pub struct DeSpannedStrResult {
    pub is_ok: bool = false,
    pub value: SpannedStr = SpannedStr{},
    pub error_info: TomlDeError = TomlDeError{},
    pub static fn ok(v: SpannedStr): DeSpannedStrResult { return DeSpannedStrResult{ is_ok: true, value: v }; }
    pub static fn err(e: TomlDeError): DeSpannedStrResult { return DeSpannedStrResult{ is_ok: false, error_info: e }; }
}

@[Copy, Clone, PartialEq, Eq, Debug]
pub struct DeDatetimeResult {
    pub is_ok: bool = false,
    pub value: Datetime = Datetime{},
    pub error_info: TomlDeError = TomlDeError{},
    pub static fn ok(v: Datetime): DeDatetimeResult { return DeDatetimeResult{ is_ok: true, value: v }; }
    pub static fn err(e: TomlDeError): DeDatetimeResult { return DeDatetimeResult{ is_ok: false, error_info: e }; }
}

/// High-level TOML document deserializer mirroring `toml::Deserializer`.
pub struct TomlDeserializer {
    /// Original UTF-8 source text.
    pub source: Source,
    /// Parsed `DeTable` root.
    pub root: DeTable,
    /// Allocator owning `root`.
    pub allocator: std.mem.Allocator,

    /// Parses `input` and constructs a `TomlDeserializer`.
    pub static fn parse(allocator: std.mem.Allocator, input: []const u8): !TomlDeserializerResult {
        let res = try fromStrSpanned(allocator, input);
        if (!res.is_ok) {
            return TomlDeserializerResult.err(res.error_info);
        }
        return TomlDeserializerResult.ok(TomlDeserializer{
            source: Source.new(input),
            root: res.table,
            allocator: allocator,
        });
    }

    /// Releases the parsed `DeTable`.
    pub fn deinit(*_) {
        _.root.deinit(_.allocator);
    }

    /// Extracts a required spanned string field from the root table.
    pub fn requireStr(*_, key: []const u8): DeSpannedStrResult {
        if (v := _.root.get(key)) {
            let r = TomlValueDeserializer.new(v).asSpannedStr();
            if (!r.is_ok) {
                return DeSpannedStrResult.err(r.error_info.withKey(key).resolveLocation(_.source));
            }
            return r;
        }
        return DeSpannedStrResult.err(TomlDeError.missingField(key));
    }

    /// Extracts an optional spanned string field from the root table.
    pub fn optionalStr(*_, key: []const u8, fallback: []const u8): DeSpannedStrResult {
        if (!_.root.containsKey(key)) {
            return DeSpannedStrResult.ok(SpannedStr.new(TomlSpan{}, fallback));
        }
        return _.requireStr(key);
    }

    /// Extracts a required spanned integer field from the root table.
    pub fn requireInt(*_, key: []const u8): DeSpannedIntResult {
        if (v := _.root.get(key)) {
            let r = TomlValueDeserializer.new(v).asSpannedInt();
            if (!r.is_ok) {
                return DeSpannedIntResult.err(r.error_info.withKey(key).resolveLocation(_.source));
            }
            return r;
        }
        return DeSpannedIntResult.err(TomlDeError.missingField(key));
    }

    /// Extracts an optional spanned integer field from the root table.
    pub fn optionalInt(*_, key: []const u8, fallback: i64): DeSpannedIntResult {
        if (!_.root.containsKey(key)) {
            return DeSpannedIntResult.ok(SpannedInt.new(TomlSpan{}, fallback));
        }
        return _.requireInt(key);
    }

    /// Extracts a required spanned boolean field from the root table.
    pub fn requireBool(*_, key: []const u8): DeSpannedBoolResult {
        if (v := _.root.get(key)) {
            let r = TomlValueDeserializer.new(v).asSpannedBool();
            if (!r.is_ok) {
                return DeSpannedBoolResult.err(r.error_info.withKey(key).resolveLocation(_.source));
            }
            return r;
        }
        return DeSpannedBoolResult.err(TomlDeError.missingField(key));
    }

    /// Extracts a required spanned float field from the root table.
    pub fn requireFloat(*_, key: []const u8): DeSpannedFloatResult {
        if (v := _.root.get(key)) {
            let r = TomlValueDeserializer.new(v).asSpannedFloat();
            if (!r.is_ok) {
                return DeSpannedFloatResult.err(r.error_info.withKey(key).resolveLocation(_.source));
            }
            return r;
        }
        return DeSpannedFloatResult.err(TomlDeError.missingField(key));
    }

    /// Validates that no keys outside `allowed_keys` exist in the root table (`deny_unknown_fields`).
    pub fn denyUnknownFields(allowed_keys: []const []const u8): TomlDeError? {
        let i: usize = 0;
        while (i < _.root.entries.items.len) {
            let entry = &_.root.entries.items[i];
            let found = false;
            let j: usize = 0;
            while (j < allowed_keys.len) {
                if (std.mem.eql(u8, entry.key, allowed_keys[j])) {
                    found = true;
                    break;
                }
                j += 1;
            }
            if (!found) {
                return TomlDeError.unknownField(entry.key, entry.key_span).resolveLocation(_.source);
            }
            i += 1;
        }
        return null;
    }

    /// Converts the parsed IR into a high-level `TomlTable`.
    pub fn toTable(): !TomlTable {
        return try _.root.toTomlTable(_.allocator);
    }
}

/// Result wrapper for `TomlDeserializer.parse`.
pub struct TomlDeserializerResult {
    pub is_ok: bool = false,
    pub deserializer: TomlDeserializer = undefined,
    pub error_info: TomlDeError = TomlDeError{},

    pub static fn ok(d: TomlDeserializer): TomlDeserializerResult {
        return TomlDeserializerResult{ is_ok: true, deserializer: d };
    }

    pub static fn err(e: TomlDeError): TomlDeserializerResult {
        return TomlDeserializerResult{ is_ok: false, error_info: e };
    }
}
