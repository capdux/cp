// Source: crates.io/toml (https://github.com/toml-rs/toml)
// 1:1 CP port of `toml_edit::raw_string` & `toml_edit::repr` (`RawString`, `Decor`, `Formatted*`, `ValueRepr`, `EditSealed`).

const std = @import("std");
import { TomlSpan } from "./spanned.cp";
import { Datetime } from "./datetime.cp";
import { BufferTomlWriter, writeTomlFloat64, writeTomlStringAuto } from "./writer.cp";

/// Compile-time feature gate for `toml_edit` lossless formatting representation.
const FEATURE_TOML_EDIT_REPR: bool = true;

/// Sealed marker trait mirroring `toml_edit::private::Sealed`.
pub trait EditSealed {
    /// Returns an internal sealed type discriminant.
    fn editSealedId(): u8;
}

/// Trait for formatted TOML value representations (`toml_edit::ValueRepr`).
pub trait ValueRepr {
    /// Converts this value into its canonical raw TOML string representation.
    fn toRepr(allocator: std.mem.Allocator): ![]u8;
}

/// Discriminant for `RawString` backing storage (`toml_edit::RawString`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum RawStringKind: u8 {
    /// Explicitly empty raw string.
    Empty = 0,
    /// Explicit UTF-8 string slice (owned or static).
    Explicit = 1,
    /// Byte span referencing the original immutable source buffer.
    Spanned = 2,
}

/// Lossless raw formatting string (whitespace, comments, or literal value repr) (`toml_edit::RawString`).
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct RawString {
    /// Storage variant.
    pub kind: RawStringKind = .Empty,
    /// Explicit slice (valid when `kind == .Explicit`).
    pub text: []const u8 = "",
    /// Byte span into source (valid when `kind == .Spanned`).
    pub span: TomlSpan = TomlSpan{},

    /// Creates an empty `RawString`.
    pub static fn empty(): RawString {
        return RawString{ kind: .Empty, text: "", span: TomlSpan{} };
    }

    /// Creates an explicit `RawString` from a UTF-8 slice.
    pub static fn explicit(s: []const u8): RawString {
        if (s.len == 0) {
            return RawString.empty();
        }
        return RawString{ kind: .Explicit, text: s, span: TomlSpan{} };
    }

    /// Creates a spanned `RawString` referencing `span` in the original input.
    pub static fn spanned(span: TomlSpan): RawString {
        if (span.isEmpty()) {
            return RawString.empty();
        }
        return RawString{ kind: .Spanned, text: "", span: span };
    }

    /// Returns `true` if this raw string is empty.
    pub fn isEmpty(): bool {
        return _.kind == .Empty;
    }

    /// Returns the explicit string if available, or `null` if spanned.
    pub fn asStr(): ([]const u8)? {
        if (_.kind == .Empty) {
            return "";
        }
        if (_.kind == .Explicit) {
            return _.text;
        }
        return null;
    }

    /// Resolves this `RawString` against an optional original `input` buffer.
    pub fn asStrWithInput(input: ([]const u8)?): []const u8 {
        if (_.kind == .Empty) {
            return "";
        }
        if (_.kind == .Explicit) {
            return _.text;
        }
        if (src := input) {
            return _.span.slice(src);
        }
        return "";
    }

    /// Returns the byte span if this `RawString` is spanned.
    pub fn getSpan(): TomlSpan? {
        if (_.kind == .Spanned) {
            return _.span;
        }
        return null;
    }

    /// Clears the span by materializing the text from `input` (or emptying if `input` is null).
    pub fn despan(*_, input: ([]const u8)?) {
        if (_.kind == .Spanned) {
            let resolved = _.asStrWithInput(input);
            if (resolved.len == 0) {
                _.kind = .Empty;
                _.text = "";
            } else {
                _.kind = .Explicit;
                _.text = resolved;
            }
            _.span = TomlSpan{};
        }
    }

    /// Encodes this `RawString` into `writer`, falling back to `default_text` if empty and `use_default` is true.
    pub fn encode(writer: *BufferTomlWriter, input: ([]const u8)?, default_text: []const u8): !void {
        if (_.kind == .Empty) {
            if (default_text.len > 0) {
                try writer.writeStr(default_text);
            }
            return;
        }
        try writer.writeStr(_.asStrWithInput(input));
    }
}

/// Prefix and suffix whitespace/comment decoration attached to keys, values, and tables (`toml_edit::Decor`).
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct Decor {
    /// Leading whitespace and/or comments before the item.
    pub prefix: RawString? = null,
    /// Trailing whitespace and/or inline comments after the item.
    pub suffix: RawString? = null,

    /// Creates a `Decor` with explicit prefix and suffix strings.
    pub static fn new(prefix: []const u8, suffix: []const u8): Decor {
        return Decor{
            prefix: RawString.explicit(prefix),
            suffix: RawString.explicit(suffix),
        };
    }

    /// Creates an empty `Decor` (unset prefix & suffix, allowing default formatting).
    pub static fn empty(): Decor {
        return Decor{ prefix: null, suffix: null };
    }

    /// Creates a `Decor` with explicit `RawString` values.
    pub static fn fromRaw(prefix: RawString?, suffix: RawString?): Decor {
        return Decor{ prefix: prefix, suffix: suffix };
    }

    /// Resets both prefix and suffix to `null` (reverts to default formatting).
    pub fn clear(*_) {
        _.prefix = null;
        _.suffix = null;
    }

    /// Sets the prefix `RawString`.
    pub fn setPrefix(*_, prefix: []const u8) {
        _.prefix = RawString.explicit(prefix);
    }

    /// Sets the suffix `RawString`.
    pub fn setSuffix(*_, suffix: []const u8) {
        _.suffix = RawString.explicit(suffix);
    }

    /// Returns the prefix `RawString`, if set.
    pub fn getPrefix(): RawString? {
        return _.prefix;
    }

    /// Returns the suffix `RawString`, if set.
    pub fn getSuffix(): RawString? {
        return _.suffix;
    }

    /// Materializes any spanned prefix/suffix against `input`.
    pub fn despan(*_, input: ([]const u8)?) {
        if (p := _.prefix) {
            let mut_p = p;
            mut_p.despan(input);
            _.prefix = mut_p;
        }
        if (s := _.suffix) {
            let mut_s = s;
            mut_s.despan(input);
            _.suffix = mut_s;
        }
    }

    /// Writes the prefix to `writer`, using `default_prefix` when `prefix` is unset.
    pub fn writePrefix(writer: *BufferTomlWriter, input: ([]const u8)?, default_prefix: []const u8): !void {
        if (p := _.prefix) {
            try writer.writeStr(p.asStrWithInput(input));
        } else if (default_prefix.len > 0) {
            try writer.writeStr(default_prefix);
        }
    }

    /// Writes the suffix to `writer`, using `default_suffix` when `suffix` is unset.
    pub fn writeSuffix(writer: *BufferTomlWriter, input: ([]const u8)?, default_suffix: []const u8): !void {
        if (s := _.suffix) {
            try writer.writeStr(s.asStrWithInput(input));
        } else if (default_suffix.len > 0) {
            try writer.writeStr(default_suffix);
        }
    }
}

/// Lossless formatted 64-bit signed integer (`toml_edit::Formatted<i64>`).
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct FormattedInt {
    /// Decoded integer value.
    pub value: i64 = 0,
    /// Optional preserved raw representation (e.g. `0xdead_beef`, `1_000`).
    pub repr: RawString? = null,
    /// Surrounding whitespace/comment decor.
    pub decor: Decor = Decor{},

    /// Creates a `FormattedInt` with default formatting.
    pub static fn new(value: i64): FormattedInt {
        return FormattedInt{ value: value, repr: null, decor: Decor.empty() };
    }

    /// Creates a `FormattedInt` with a preserved raw repr and decor.
    pub static fn withRepr(value: i64, repr: RawString, decor: Decor): FormattedInt {
        return FormattedInt{ value: value, repr: repr, decor: decor };
    }

    /// Returns the decoded integer value.
    pub fn get(): i64 {
        return _.value;
    }

    /// Replaces the integer value and clears any stale raw repr.
    pub fn set(*_, value: i64) {
        _.value = value;
        _.repr = null;
    }

    /// Returns the byte span if backed by a spanned repr.
    pub fn span(): TomlSpan? {
        if (r := _.repr) {
            return r.getSpan();
        }
        return null;
    }

    /// Resets the raw representation to default formatting.
    pub fn fmt(*_) {
        _.repr = null;
    }

    /// Materializes spans against `input`.
    pub fn despan(*_, input: ([]const u8)?) {
        if (r := _.repr) {
            let mut_r = r;
            mut_r.despan(input);
            _.repr = mut_r;
        }
        _.decor.despan(input);
    }

    /// Writes this formatted integer (decor + repr/value) to `writer`.
    pub fn encode(writer: *BufferTomlWriter, input: ([]const u8)?, default_decor_prefix: []const u8, default_decor_suffix: []const u8): !void {
        try _.decor.writePrefix(writer, input, default_decor_prefix);
        if (r := _.repr) {
            try writer.writeStr(r.asStrWithInput(input));
        } else {
            try writer.writeI64(_.value);
        }
        try _.decor.writeSuffix(writer, input, default_decor_suffix);
    }
}

impl EditSealed for FormattedInt {
    pub fn editSealedId(): u8 {
        return 1;
    }
}

impl ValueRepr for FormattedInt {
    pub fn toRepr(allocator: std.mem.Allocator): ![]u8 {
        let w = BufferTomlWriter.init(allocator);
        errdefer w.deinit();
        try w.writeI64(_.value);
        return try w.toOwnedSlice();
    }
}

/// Lossless formatted 64-bit float (`toml_edit::Formatted<f64>`).
@[Copy, Clone, Debug]
pub struct FormattedFloat {
    /// Decoded floating-point value.
    pub value: f64 = 0.0,
    /// Optional preserved raw representation (e.g. `1e+6`, `3.14_159`).
    pub repr: RawString? = null,
    /// Surrounding whitespace/comment decor.
    pub decor: Decor = Decor{},

    /// Creates a `FormattedFloat` with default formatting.
    pub static fn new(value: f64): FormattedFloat {
        return FormattedFloat{ value: value, repr: null, decor: Decor.empty() };
    }

    /// Creates a `FormattedFloat` with a preserved raw repr and decor.
    pub static fn withRepr(value: f64, repr: RawString, decor: Decor): FormattedFloat {
        return FormattedFloat{ value: value, repr: repr, decor: decor };
    }

    /// Returns the decoded floating-point value.
    pub fn get(): f64 {
        return _.value;
    }

    /// Replaces the float value and clears any stale raw repr.
    pub fn set(*_, value: f64) {
        _.value = value;
        _.repr = null;
    }

    /// Returns the byte span if backed by a spanned repr.
    pub fn span(): TomlSpan? {
        if (r := _.repr) {
            return r.getSpan();
        }
        return null;
    }

    /// Resets the raw representation to default formatting.
    pub fn fmt(*_) {
        _.repr = null;
    }

    /// Materializes spans against `input`.
    pub fn despan(*_, input: ([]const u8)?) {
        if (r := _.repr) {
            let mut_r = r;
            mut_r.despan(input);
            _.repr = mut_r;
        }
        _.decor.despan(input);
    }

    /// Writes this formatted float to `writer`.
    pub fn encode(writer: *BufferTomlWriter, input: ([]const u8)?, default_decor_prefix: []const u8, default_decor_suffix: []const u8): !void {
        try _.decor.writePrefix(writer, input, default_decor_prefix);
        if (r := _.repr) {
            try writer.writeStr(r.asStrWithInput(input));
        } else {
            try writeTomlFloat64(writer, _.value);
        }
        try _.decor.writeSuffix(writer, input, default_decor_suffix);
    }
}

impl EditSealed for FormattedFloat {
    pub fn editSealedId(): u8 {
        return 2;
    }
}

impl ValueRepr for FormattedFloat {
    pub fn toRepr(allocator: std.mem.Allocator): ![]u8 {
        let w = BufferTomlWriter.init(allocator);
        errdefer w.deinit();
        try writeTomlFloat64(&w, _.value);
        return try w.toOwnedSlice();
    }
}

/// Lossless formatted boolean (`toml_edit::Formatted<bool>`).
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct FormattedBool {
    /// Decoded boolean value.
    pub value: bool = false,
    /// Optional preserved raw representation.
    pub repr: RawString? = null,
    /// Surrounding whitespace/comment decor.
    pub decor: Decor = Decor{},

    /// Creates a `FormattedBool` with default formatting.
    pub static fn new(value: bool): FormattedBool {
        return FormattedBool{ value: value, repr: null, decor: Decor.empty() };
    }

    /// Creates a `FormattedBool` with preserved raw repr and decor.
    pub static fn withRepr(value: bool, repr: RawString, decor: Decor): FormattedBool {
        return FormattedBool{ value: value, repr: repr, decor: decor };
    }

    /// Returns the decoded boolean value.
    pub fn get(): bool {
        return _.value;
    }

    /// Replaces the boolean value and clears any stale raw repr.
    pub fn set(*_, value: bool) {
        _.value = value;
        _.repr = null;
    }

    /// Returns the byte span if backed by a spanned repr.
    pub fn span(): TomlSpan? {
        if (r := _.repr) {
            return r.getSpan();
        }
        return null;
    }

    /// Resets raw repr.
    pub fn fmt(*_) {
        _.repr = null;
    }

    /// Materializes spans against `input`.
    pub fn despan(*_, input: ([]const u8)?) {
        if (r := _.repr) {
            let mut_r = r;
            mut_r.despan(input);
            _.repr = mut_r;
        }
        _.decor.despan(input);
    }

    /// Writes this formatted boolean to `writer`.
    pub fn encode(writer: *BufferTomlWriter, input: ([]const u8)?, default_decor_prefix: []const u8, default_decor_suffix: []const u8): !void {
        try _.decor.writePrefix(writer, input, default_decor_prefix);
        if (r := _.repr) {
            try writer.writeStr(r.asStrWithInput(input));
        } else {
            try writer.writeBool(_.value);
        }
        try _.decor.writeSuffix(writer, input, default_decor_suffix);
    }
}

impl EditSealed for FormattedBool {
    pub fn editSealedId(): u8 {
        return 3;
    }
}

impl ValueRepr for FormattedBool {
    pub fn toRepr(allocator: std.mem.Allocator): ![]u8 {
        let w = BufferTomlWriter.init(allocator);
        errdefer w.deinit();
        try w.writeBool(_.value);
        return try w.toOwnedSlice();
    }
}

/// Lossless formatted UTF-8 string (`toml_edit::Formatted<String>`).
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct FormattedString {
    /// Decoded UTF-8 string payload.
    pub value: []const u8 = "",
    /// Optional preserved raw representation (e.g. `'literal'`, `"""multiline"""`).
    pub repr: RawString? = null,
    /// Surrounding whitespace/comment decor.
    pub decor: Decor = Decor{},

    /// Creates a `FormattedString` with default formatting.
    pub static fn new(value: []const u8): FormattedString {
        return FormattedString{ value: value, repr: null, decor: Decor.empty() };
    }

    /// Creates a `FormattedString` with preserved raw repr and decor.
    pub static fn withRepr(value: []const u8, repr: RawString, decor: Decor): FormattedString {
        return FormattedString{ value: value, repr: repr, decor: decor };
    }

    /// Returns the decoded UTF-8 string.
    pub fn get(): []const u8 {
        return _.value;
    }

    /// Replaces the string value and clears any stale raw repr.
    pub fn set(*_, value: []const u8) {
        _.value = value;
        _.repr = null;
    }

    /// Returns the byte span if backed by a spanned repr.
    pub fn span(): TomlSpan? {
        if (r := _.repr) {
            return r.getSpan();
        }
        return null;
    }

    /// Resets raw repr to canonical encoding.
    pub fn fmt(*_) {
        _.repr = null;
    }

    /// Materializes spans against `input`.
    pub fn despan(*_, input: ([]const u8)?) {
        if (r := _.repr) {
            let mut_r = r;
            mut_r.despan(input);
            _.repr = mut_r;
        }
        _.decor.despan(input);
    }

    /// Writes this formatted string to `writer`.
    pub fn encode(writer: *BufferTomlWriter, input: ([]const u8)?, default_decor_prefix: []const u8, default_decor_suffix: []const u8): !void {
        try _.decor.writePrefix(writer, input, default_decor_prefix);
        if (r := _.repr) {
            try writer.writeStr(r.asStrWithInput(input));
        } else {
            try writeTomlStringAuto(writer, _.value);
        }
        try _.decor.writeSuffix(writer, input, default_decor_suffix);
    }
}

impl EditSealed for FormattedString {
    pub fn editSealedId(): u8 {
        return 4;
    }
}

impl ValueRepr for FormattedString {
    pub fn toRepr(allocator: std.mem.Allocator): ![]u8 {
        let w = BufferTomlWriter.init(allocator);
        errdefer w.deinit();
        try writeTomlStringAuto(&w, _.value);
        return try w.toOwnedSlice();
    }
}

/// Lossless formatted TOML datetime (`toml_edit::Formatted<Datetime>`).
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct FormattedDatetime {
    /// Decoded `Datetime` value.
    pub value: Datetime = Datetime{},
    /// Optional preserved raw representation (e.g. space vs `T` separator).
    pub repr: RawString? = null,
    /// Surrounding whitespace/comment decor.
    pub decor: Decor = Decor{},

    /// Creates a `FormattedDatetime` with default formatting.
    pub static fn new(value: Datetime): FormattedDatetime {
        return FormattedDatetime{ value: value, repr: null, decor: Decor.empty() };
    }

    /// Creates a `FormattedDatetime` with preserved raw repr and decor.
    pub static fn withRepr(value: Datetime, repr: RawString, decor: Decor): FormattedDatetime {
        return FormattedDatetime{ value: value, repr: repr, decor: decor };
    }

    /// Returns the decoded `Datetime`.
    pub fn get(): Datetime {
        return _.value;
    }

    /// Replaces the datetime value and clears any stale raw repr.
    pub fn set(*_, value: Datetime) {
        _.value = value;
        _.repr = null;
    }

    /// Returns the byte span if backed by a spanned repr.
    pub fn span(): TomlSpan? {
        if (r := _.repr) {
            return r.getSpan();
        }
        return null;
    }

    /// Resets raw repr.
    pub fn fmt(*_) {
        _.repr = null;
    }

    /// Materializes spans against `input`.
    pub fn despan(*_, input: ([]const u8)?) {
        if (r := _.repr) {
            let mut_r = r;
            mut_r.despan(input);
            _.repr = mut_r;
        }
        _.decor.despan(input);
    }

    /// Writes this formatted datetime to `writer`.
    pub fn encode(writer: *BufferTomlWriter, input: ([]const u8)?, default_decor_prefix: []const u8, default_decor_suffix: []const u8): !void {
        try _.decor.writePrefix(writer, input, default_decor_prefix);
        if (r := _.repr) {
            try writer.writeStr(r.asStrWithInput(input));
        } else {
            try writer.writeDatetime(_.value);
        }
        try _.decor.writeSuffix(writer, input, default_decor_suffix);
    }
}

impl EditSealed for FormattedDatetime {
    pub fn editSealedId(): u8 {
        return 5;
    }
}

impl ValueRepr for FormattedDatetime {
    pub fn toRepr(allocator: std.mem.Allocator): ![]u8 {
        let w = BufferTomlWriter.init(allocator);
        errdefer w.deinit();
        try w.writeDatetime(_.value);
        return try w.toOwnedSlice();
    }
}
