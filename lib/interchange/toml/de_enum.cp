// Source: crates.io/toml (https://github.com/toml-rs/toml)
// 1:1 CP port of `toml::de::deserializer::{table_enum, key, array, table}` (`TomlEnumDeserializer`, `TomlKeyDeserializer`, `TomlSeqAccess`, `TomlMapAccess`).

const std = @import("std");
import { TomlSpan } from "./spanned.cp";
import { Datetime } from "./datetime.cp";
import { DeValue, DeValueKind, DeTable, DeTableEntry } from "./de_value.cp";
import { TomlDeError, TomlDeErrorKind } from "./de.cp";

/// Compile-time feature gate for serde-compatible enum, key, sequence, and map deserializers.
const FEATURE_TOML_DE_ENUM: bool = true;

/// Serde enum tagging representation strategy.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum EnumTaggingKind: u8 {
    /// Externally tagged (`"Unit"` or `{ Variant = payload }`, serde default).
    External = 0,
    /// Internally tagged (`{ type = "Variant", field = ... }`).
    Internal = 1,
    /// Adjacently tagged (`{ t = "Variant", c = payload }`).
    Adjacent = 2,
    /// Untagged (matched by structural shape).
    Untagged = 3,
}

/// Decoded enum variant descriptor returned by `TomlEnumDeserializer`.
pub struct DeserializedVariant {
    /// Variant name string (empty for untagged).
    pub variant_name: []const u8 = "",
    /// Optional byte span of the variant name.
    pub variant_span: TomlSpan = TomlSpan{},
    /// Optional pointer to the variant's payload `DeValue` (`null` for unit variants).
    pub payload: (*const DeValue)? = null,
    /// `true` if this was a unit variant (no payload).
    pub is_unit: bool = false,
}

/// Result wrapper for enum variant extraction.
pub struct EnumVariantResult {
    pub is_ok: bool = false,
    pub variant: DeserializedVariant = DeserializedVariant{},
    pub error_info: TomlDeError = TomlDeError{},

    pub static fn ok(v: DeserializedVariant): EnumVariantResult {
        return EnumVariantResult{ is_ok: true, variant: v };
    }

    pub static fn err(e: TomlDeError): EnumVariantResult {
        return EnumVariantResult{ is_ok: false, error_info: e };
    }
}

/// Deserializer for TOML enums mirroring `toml::de::deserializer::TableEnumDeserializer` & `ValueDeserializer::deserialize_enum`.
pub struct TomlEnumDeserializer {
    /// Target `DeValue` representing the serialized enum.
    pub value: *const DeValue,

    /// Wraps a `DeValue` for enum deserialization.
    pub static fn new(value: *const DeValue): TomlEnumDeserializer {
        return TomlEnumDeserializer{ value: value };
    }

    /// Extracts an externally tagged enum (`"UnitVariant"` or `{ NewtypeVariant = 42 }` or `{ StructVariant = { a = 1 } }`).
    pub fn decodeExternal(): EnumVariantResult {
        if (_.value.kind == .String) {
            return EnumVariantResult.ok(DeserializedVariant{
                variant_name: _.value.str_val,
                variant_span: _.value.span,
                payload: null,
                is_unit: true,
            });
        }
        if (_.value.kind == .Table) {
            let n = _.value.table_val.entries.items.len;
            if (n == 0) {
                return EnumVariantResult.err(TomlDeError.invalidValue(
                    "expected non-empty table with a single enum variant key",
                    _.value.span,
                ));
            }
            if (n > 1) {
                return EnumVariantResult.err(TomlDeError.invalidValue(
                    "expected table with exactly one key for externally tagged enum",
                    _.value.span,
                ));
            }
            let entry = &_.value.table_val.entries.items[0];
            return EnumVariantResult.ok(DeserializedVariant{
                variant_name: entry.key,
                variant_span: entry.key_span,
                payload: &entry.value,
                is_unit: false,
            });
        }
        return EnumVariantResult.err(TomlDeError.invalidType(
            "expected string or single-key table for enum",
            _.value.span,
        ));
    }

    /// Extracts an internally tagged enum (`{ <tag_field> = "Variant", ... }`).
    pub fn decodeInternal(tag_field: []const u8): EnumVariantResult {
        if (_.value.kind != .Table) {
            return EnumVariantResult.err(TomlDeError.invalidType(
                "expected table for internally tagged enum",
                _.value.span,
            ));
        }
        if (idx := _.value.table_val.indexOf(tag_field)) {
            let tag_entry = &_.value.table_val.entries.items[idx];
            if (tag_entry.value.kind != .String) {
                return EnumVariantResult.err(TomlDeError.invalidType(
                    "enum tag field must be a string",
                    tag_entry.value.span,
                ).withKey(tag_field));
            }
            return EnumVariantResult.ok(DeserializedVariant{
                variant_name: tag_entry.value.str_val,
                variant_span: tag_entry.value.span,
                payload: _.value,
                is_unit: _.value.table_val.entries.items.len == 1,
            });
        }
        return EnumVariantResult.err(TomlDeError.missingField(tag_field));
    }

    /// Extracts an adjacently tagged enum (`{ <tag_field> = "Variant", <content_field> = payload }`).
    pub fn decodeAdjacent(tag_field: []const u8, content_field: []const u8): EnumVariantResult {
        if (_.value.kind != .Table) {
            return EnumVariantResult.err(TomlDeError.invalidType(
                "expected table for adjacently tagged enum",
                _.value.span,
            ));
        }
        let tag_idx_opt = _.value.table_val.indexOf(tag_field);
        if (tidx := tag_idx_opt) {
            let tag_entry = &_.value.table_val.entries.items[tidx];
            if (tag_entry.value.kind != .String) {
                return EnumVariantResult.err(TomlDeError.invalidType(
                    "adjacent enum tag field must be a string",
                    tag_entry.value.span,
                ).withKey(tag_field));
            }
            let payload_ptr: (*const DeValue)? = null;
            let is_unit = true;
            if (cidx := _.value.table_val.indexOf(content_field)) {
                payload_ptr = &_.value.table_val.entries.items[cidx].value;
                is_unit = false;
            }
            return EnumVariantResult.ok(DeserializedVariant{
                variant_name: tag_entry.value.str_val,
                variant_span: tag_entry.value.span,
                payload: payload_ptr,
                is_unit: is_unit,
            });
        }
        return EnumVariantResult.err(TomlDeError.missingField(tag_field));
    }

    /// Validates that `variant_name` is contained in `allowed_variants`, returning its 0-based index.
    pub static fn matchVariantIndex(variant_name: []const u8, allowed_variants: []const []const u8): usize? {
        let i: usize = 0;
        while (i < allowed_variants.len) {
            if (std.mem.eql(u8, variant_name, allowed_variants[i])) {
                return i;
            }
            i += 1;
        }
        return null;
    }
}

/// Deserializer for TOML table keys mirroring `toml::de::deserializer::KeyDeserializer`.
///
/// Supports decoding string keys into `bool`, `i64`, `u64`, `i32`, `u32`, `char`, or raw string slices.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct TomlKeyDeserializer {
    /// Decoded key text.
    pub key: []const u8 = "",
    /// Source byte span of the key.
    pub span: TomlSpan = TomlSpan{},

    /// Creates a new `TomlKeyDeserializer`.
    pub static fn new(key: []const u8, span: TomlSpan): TomlKeyDeserializer {
        return TomlKeyDeserializer{ key: key, span: span };
    }

    /// Returns the raw UTF-8 key string.
    pub fn asStr(): []const u8 {
        return _.key;
    }

    /// Parses the key as a signed 64-bit integer.
    pub fn asI64(): KeyDeI64Result {
        let parsed: i64? = std.fmt.parseInt(i64, _.key, 10) catch null;
        if (v := parsed) {
            return KeyDeI64Result.ok(v);
        }
        return KeyDeI64Result.err(TomlDeError.invalidValue("key is not a valid i64", _.span));
    }

    /// Parses the key as an unsigned 64-bit integer.
    pub fn asU64(): KeyDeU64Result {
        let parsed: u64? = std.fmt.parseInt(u64, _.key, 10) catch null;
        if (v := parsed) {
            return KeyDeU64Result.ok(v);
        }
        return KeyDeU64Result.err(TomlDeError.invalidValue("key is not a valid u64", _.span));
    }

    /// Parses the key as a boolean (`"true"` or `"false"`).
    pub fn asBool(): KeyDeBoolResult {
        if (std.mem.eql(u8, _.key, "true")) {
            return KeyDeBoolResult.ok(true);
        }
        if (std.mem.eql(u8, _.key, "false")) {
            return KeyDeBoolResult.ok(false);
        }
        return KeyDeBoolResult.err(TomlDeError.invalidValue("key is not a valid boolean", _.span));
    }

    /// Parses the key as a single Unicode scalar value (`u21`).
    pub fn asChar(): KeyDeCharResult {
        if (_.key.len == 0) {
            return KeyDeCharResult.err(TomlDeError.invalidValue("empty key cannot deserialize as char", _.span));
        }
        let seq_len = std.unicode.utf8ByteSequenceLength(_.key[0]) catch {
            return KeyDeCharResult.err(TomlDeError.invalidValue("invalid UTF-8 key", _.span));
        };
        if (seq_len != _.key.len) {
            return KeyDeCharResult.err(TomlDeError.invalidValue("expected single character key", _.span));
        }
        let cp = std.unicode.utf8Decode(_.key) catch {
            return KeyDeCharResult.err(TomlDeError.invalidValue("invalid UTF-8 codepoint in key", _.span));
        };
        return KeyDeCharResult.ok(cp);
    }
}

/// Result wrappers for `TomlKeyDeserializer`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct KeyDeI64Result {
    pub is_ok: bool = false,
    pub value: i64 = 0,
    pub error_info: TomlDeError = TomlDeError{},
    pub static fn ok(v: i64): KeyDeI64Result { return KeyDeI64Result{ is_ok: true, value: v }; }
    pub static fn err(e: TomlDeError): KeyDeI64Result { return KeyDeI64Result{ is_ok: false, error_info: e }; }
}

@[Copy, Clone, PartialEq, Eq, Debug]
pub struct KeyDeU64Result {
    pub is_ok: bool = false,
    pub value: u64 = 0,
    pub error_info: TomlDeError = TomlDeError{},
    pub static fn ok(v: u64): KeyDeU64Result { return KeyDeU64Result{ is_ok: true, value: v }; }
    pub static fn err(e: TomlDeError): KeyDeU64Result { return KeyDeU64Result{ is_ok: false, error_info: e }; }
}

@[Copy, Clone, PartialEq, Eq, Debug]
pub struct KeyDeBoolResult {
    pub is_ok: bool = false,
    pub value: bool = false,
    pub error_info: TomlDeError = TomlDeError{},
    pub static fn ok(v: bool): KeyDeBoolResult { return KeyDeBoolResult{ is_ok: true, value: v }; }
    pub static fn err(e: TomlDeError): KeyDeBoolResult { return KeyDeBoolResult{ is_ok: false, error_info: e }; }
}

@[Copy, Clone, PartialEq, Eq, Debug]
pub struct KeyDeCharResult {
    pub is_ok: bool = false,
    pub value: u21 = 0,
    pub error_info: TomlDeError = TomlDeError{},
    pub static fn ok(v: u21): KeyDeCharResult { return KeyDeCharResult{ is_ok: true, value: v }; }
    pub static fn err(e: TomlDeError): KeyDeCharResult { return KeyDeCharResult{ is_ok: false, error_info: e }; }
}

/// Sequential element cursor mirroring `toml::de::deserializer::ArraySeqAccess`.
pub struct TomlSeqAccess {
    /// Backing slice of `DeValue` elements.
    pub elements: []const DeValue = [],
    /// Current cursor index.
    pub index: usize = 0,

    /// Creates a new `TomlSeqAccess` over `elements`.
    pub static fn new(elements: []const DeValue): TomlSeqAccess {
        return TomlSeqAccess{ elements: elements, index: 0 };
    }

    /// Returns the number of remaining elements (`size_hint`).
    pub fn remaining(): usize {
        if (_.index >= _.elements.len) {
            return 0;
        }
        return _.elements.len - _.index;
    }

    /// Advances and returns a pointer to the next `DeValue`, or `null` at end.
    pub fn nextElement(*_): (*const DeValue)? {
        if (_.index >= _.elements.len) {
            return null;
        }
        let ptr = &_.elements[_.index];
        _.index += 1;
        return ptr;
    }

    /// Reads the next element as an `i64`.
    pub fn nextI64(*_): KeyDeI64Result {
        if (el := _.nextElement()) {
            if (el.kind == .Integer) {
                return KeyDeI64Result.ok(el.int_val);
            }
            return KeyDeI64Result.err(TomlDeError.invalidType("expected integer element in array", el.span));
        }
        return KeyDeI64Result.err(TomlDeError.invalidValue("unexpected end of array", null));
    }

    /// Reads the next element as a `bool`.
    pub fn nextBool(*_): KeyDeBoolResult {
        if (el := _.nextElement()) {
            if (el.kind == .Boolean) {
                return KeyDeBoolResult.ok(el.bool_val);
            }
            return KeyDeBoolResult.err(TomlDeError.invalidType("expected boolean element in array", el.span));
        }
        return KeyDeBoolResult.err(TomlDeError.invalidValue("unexpected end of array", null));
    }

    /// Reads the next element as a UTF-8 string slice.
    pub fn nextStr(*_): SeqStrResult {
        if (el := _.nextElement()) {
            if (el.kind == .String) {
                return SeqStrResult.ok(el.str_val);
            }
            return SeqStrResult.err(TomlDeError.invalidType("expected string element in array", el.span));
        }
        return SeqStrResult.err(TomlDeError.invalidValue("unexpected end of array", null));
    }

    /// Resets the cursor back to element 0.
    pub fn reset(*_) {
        _.index = 0;
    }
}

/// Result wrapper for `TomlSeqAccess.nextStr`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct SeqStrResult {
    pub is_ok: bool = false,
    pub value: []const u8 = "",
    pub error_info: TomlDeError = TomlDeError{},
    pub static fn ok(v: []const u8): SeqStrResult { return SeqStrResult{ is_ok: true, value: v }; }
    pub static fn err(e: TomlDeError): SeqStrResult { return SeqStrResult{ is_ok: false, error_info: e }; }
}

/// Key-value map cursor mirroring `toml::de::deserializer::TableMapAccess`.
pub struct TomlMapAccess {
    /// Backing slice of `DeTableEntry`s.
    pub entries: []const DeTableEntry = [],
    /// Current entry index.
    pub index: usize = 0,
    /// Pending value pointer for `nextValue` after `nextKey`.
    pub pending_value: (*const DeValue)? = null,

    /// Creates a new `TomlMapAccess` over `entries`.
    pub static fn new(entries: []const DeTableEntry): TomlMapAccess {
        return TomlMapAccess{ entries: entries, index: 0, pending_value: null };
    }

    /// Returns the number of remaining entries (`size_hint`).
    pub fn remaining(): usize {
        if (_.index >= _.entries.len) {
            return 0;
        }
        return _.entries.len - _.index;
    }

    /// Advances to the next entry and returns a `TomlKeyDeserializer`, storing its value for `nextValue`.
    pub fn nextKey(*_): TomlKeyDeserializer? {
        if (_.index >= _.entries.len) {
            _.pending_value = null;
            return null;
        }
        let e = &_.entries[_.index];
        _.pending_value = &e.value;
        _.index += 1;
        return TomlKeyDeserializer.new(e.key, e.key_span);
    }

    /// Returns the `DeValue` paired with the most recent `nextKey` call.
    pub fn nextValue(*_): (*const DeValue)? {
        let v = _.pending_value;
        _.pending_value = null;
        return v;
    }

    /// Advances and returns the next full `DeTableEntry` pointer, or `null`.
    pub fn nextEntry(*_): (*const DeTableEntry)? {
        if (_.index >= _.entries.len) {
            return null;
        }
        let ptr = &_.entries[_.index];
        _.index += 1;
        _.pending_value = null;
        return ptr;
    }

    /// Resets the cursor back to entry 0.
    pub fn reset(*_) {
        _.index = 0;
        _.pending_value = null;
    }
}
