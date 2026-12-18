// Source: crates.io/unic-char-property@0.9.0 (https://github.com/open-i18n/rust-unic/, MIT/Apache-2.0) | Upstream LOC: 641 -> CP LOC: 672 (104.8%)
//
// UNIC — Unicode Character Tools — Character Property
//
// Character Property taxonomy, contracts, binary-searchable `CharDataTable`,
// and comptime property builders (mirroring `char_property!` macro).
//
// Ported 1:1 from `unic-char-property` v0.9.0:
// - `src/lib.rs`, `src/pkg_info.rs`
// - `src/property.rs` (CharProperty, PartialCharProperty, TotalCharProperty)
// - `src/range_types.rs` (Enumerated, Binary, Numeric, Custom)
// - `src/tables.rs` (CharDataTable, CharDataTableIter)
// - `src/macros.rs` (comptime Enumerated & Binary property generators)

const std = @import("std");
import { CharRange, Ordering } from "unic-char-range";

// ============================================================================
// Package Metadata (mirrors `src/pkg_info.rs`)
// ============================================================================

/// UNIC component version.
pub const PKG_VERSION: string = "0.9.0";

/// UNIC component name.
pub const PKG_NAME: string = "unic-char-property";

/// UNIC component description.
pub const PKG_DESCRIPTION: string = "UNIC — Unicode Character Tools — Character Property";

// ============================================================================
// ASCII Case-Insensitive Comparison Helper (used by `FromStr` in `macros.rs`)
// ============================================================================

/// Returns the ASCII lowercase equivalent of `b`.
pub fn toAsciiLower(b: u8): u8 {
    if (b >= 'A' && b <= 'Z') {
        return b + 32;
    }
    return b;
}

/// ASCII case-insensitive equality (`str::eq_ignore_ascii_case`).
pub fn eqIgnoreAsciiCase(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) {
        return false;
    }
    for (i of 0..a.len) {
        if (toAsciiLower(a[i]) != toAsciiLower(b[i])) {
            return false;
        }
    }
    return true;
}

// ============================================================================
// Property Taxonomy & Contracts (mirrors `src/property.rs` & `src/range_types.rs`)
// ============================================================================

/// Error returned when parsing a property value from a string fails.
pub const ParsePropertyError = error{
    InvalidPropertyValue,
};

/// Classification of a Unicode Character Property according to UAX #44 / UTR #23.
pub enum PropertyKind {
    Enumerated,
    Catalog,
    Binary,
    Numeric,
    Custom,
}

/// Metadata descriptor shared by all `CharProperty` implementations.
pub struct PropertyMeta {
    /// The *abbreviated name* of the property (e.g., `"gc"`, `"Bidi_M"`).
    pub abbr: []const u8,
    /// The *long name* of the property (e.g., `"General_Category"`, `"Bidi_Mirrored"`).
    pub long: []const u8,
    /// The *human-readable* name of the property (e.g., `"General Category"`).
    pub human: []const u8,
    /// UAX #44 property range kind.
    pub kind: PropertyKind,

    pub static fn init(abbr: []const u8, long: []const u8, human: []const u8, kind: PropertyKind): PropertyMeta {
        return PropertyMeta {
            abbr: abbr,
            long: long,
            human: human,
            kind: kind,
        };
    }

    pub fn eql(other: PropertyMeta): bool {
        return std.mem.eql(u8, _.abbr, other.abbr)
            && std.mem.eql(u8, _.long, other.long)
            && std.mem.eql(u8, _.human, other.human)
            && _.kind == other.kind;
    }
}

/// Metadata for a single variant of an `EnumeratedCharProperty`.
pub struct EnumVariantMeta<E> {
    /// Concrete enum variant value.
    pub value: E,
    /// The *abbreviated name* of the property value.
    pub abbr: []const u8,
    /// The *long name* of the property value.
    pub long: []const u8,
    /// The *human-readable* name of the property value.
    pub human: []const u8,
}

/// Binary property canonical names (mirrors `BinaryCharProperty` default methods).
pub fn binaryAbbrName(val: bool): []const u8 {
    return if (val) "Y" else "N";
}

/// Binary property long name (`"Yes"` / `"No"`).
pub fn binaryLongName(val: bool): []const u8 {
    return if (val) "Yes" else "No";
}

/// Binary property human-readable name (`"Yes"` / `"No"`).
pub fn binaryHumanName(val: bool): []const u8 {
    return if (val) "Yes" else "No";
}

/// Parse a binary property string value (case-insensitive:
/// `"y"`, `"yes"`, `"t"`, `"true"` -> `true`;
/// `"n"`, `"no"`, `"f"`, `"false"` -> `false`).
pub fn parseBinaryStr(s: []const u8): !bool {
    if (eqIgnoreAsciiCase(s, "y")
        || eqIgnoreAsciiCase(s, "yes")
        || eqIgnoreAsciiCase(s, "t")
        || eqIgnoreAsciiCase(s, "true"))
    {
        return true;
    }
    if (eqIgnoreAsciiCase(s, "n")
        || eqIgnoreAsciiCase(s, "no")
        || eqIgnoreAsciiCase(s, "f")
        || eqIgnoreAsciiCase(s, "false"))
    {
        return false;
    }
    return ParsePropertyError.InvalidPropertyValue;
}

/// Comptime check mirroring `NumericCharPropertyValue` marker trait.
/// Upstream implements `NumericCharPropertyValue` for `u8` (and numeric integer/float types).
pub fn isNumericPropertyValueType(comptime T: type): bool {
    return T == u8 || T == u16 || T == u32 || T == i32 || T == f64;
}

/// Comptime contract verifier for `CharProperty` types.
pub fn assertCharProperty(comptime P: type) {
    if (!@hasDecl(P, "propAbbrName")) {
        @compileError("CharProperty requires pub fn propAbbrName() []const u8");
    }
    if (!@hasDecl(P, "propLongName")) {
        @compileError("CharProperty requires pub fn propLongName() []const u8");
    }
    if (!@hasDecl(P, "propHumanName")) {
        @compileError("CharProperty requires pub fn propHumanName() []const u8");
    }
}

/// Comptime contract verifier for `PartialCharProperty` types.
pub fn assertPartialCharProperty(comptime P: type) {
    if (!@hasDecl(P, "of")) {
        @compileError("PartialCharProperty requires pub fn of(ch: u32) ?P");
    }
}

/// Comptime contract verifier for `TotalCharProperty` types.
pub fn assertTotalCharProperty(comptime P: type) {
    if (!@hasDecl(P, "of")) {
        @compileError("TotalCharProperty requires pub fn of(ch: u32) P");
    }
    if (!@hasDecl(P, "default")) {
        @compileError("TotalCharProperty requires pub fn default() P");
    }
}

/// Comptime contract verifier for `EnumeratedCharProperty` types.
pub fn assertEnumeratedCharProperty(comptime P: type) {
    assertCharProperty(P);
    if (!@hasDecl(P, "allValues")) {
        @compileError("EnumeratedCharProperty requires pub fn allValues()");
    }
    if (!@hasDecl(P, "abbrName")) {
        @compileError("EnumeratedCharProperty requires pub fn abbrName()");
    }
    if (!@hasDecl(P, "longName")) {
        @compileError("EnumeratedCharProperty requires pub fn longName()");
    }
    if (!@hasDecl(P, "humanName")) {
        @compileError("EnumeratedCharProperty requires pub fn humanName()");
    }
}

/// Comptime contract verifier for `BinaryCharProperty` types.
pub fn assertBinaryCharProperty(comptime P: type) {
    assertCharProperty(P);
    if (!@hasDecl(P, "asBool")) {
        @compileError("BinaryCharProperty requires pub fn asBool() bool");
    }
}

/// Comptime contract verifier for `NumericCharProperty` types.
pub fn assertNumericCharProperty(comptime P: type, comptime NumT: type) {
    assertCharProperty(P);
    if (!isNumericPropertyValueType(NumT)) {
        @compileError("NumericCharProperty value type must satisfy NumericCharPropertyValue");
    }
    if (!@hasDecl(P, "number")) {
        @compileError("NumericCharProperty requires pub fn number() NumT");
    }
}

/// Comptime contract verifier for `CustomCharProperty` types.
pub fn assertCustomCharProperty(comptime P: type) {
    assertCharProperty(P);
    if (!@hasDecl(P, "actual")) {
        @compileError("CustomCharProperty requires pub fn actual() Value");
    }
}

// ============================================================================
// Character Data Tables (mirrors `src/tables.rs`)
// ============================================================================

/// Entry in a direct `(char, V)` lookup table.
pub fn DirectEntry(comptime V: type): type {
    return struct {
        pub ch: u32,
        pub value: V,

        pub static fn init(ch: u32, value: V): @This() {
            return .{ .ch = ch, .value = value };
        }
    };
}

/// Entry in a range `(CharRange, V)` lookup table.
pub fn RangeEntry(comptime V: type): type {
    return struct {
        pub range: CharRange,
        pub value: V,

        pub static fn init(range: CharRange, value: V): @This() {
            return .{ .range = range, .value = value };
        }

        pub static fn closed(start: u32, stop: u32, value: V): @This() {
            return .{ .range = CharRange.closed(start, stop), .value = value };
        }
    };
}

/// Storage kind tag for `CharDataTable`.
pub enum TableKind {
    Direct,
    Range,
}

/// A mapping from Unicode Scalar Values (`u32`) to associated data `V`.
///
/// Mirrors `unic_char_property::tables::CharDataTable<V>`.
/// Supports O(log N) binary search over sorted direct `(char, V)` arrays or
/// sorted non-overlapping `(CharRange, V)` arrays, plus iteration yielding
/// `(CharRange, V)` pairs.
pub fn CharDataTable(comptime V: type): type {
    const D = DirectEntry(V);
    const R = RangeEntry(V);
    return struct {
        const Self = @This();

        pub kind: TableKind,
        pub direct_entries: []const D,
        pub range_entries: []const R,

        /// Default empty table (`CharDataTable::Direct(&[])`).
        pub static fn default(): Self {
            return Self {
                kind: TableKind.Direct,
                direct_entries: &.{},
                range_entries: &.{},
            };
        }

        /// Construct a direct `(char, V)` table (must be sorted by `ch`).
        pub static fn direct(entries: []const D): Self {
            return Self {
                kind: TableKind.Direct,
                direct_entries: entries,
                range_entries: &.{},
            };
        }

        /// Construct a range `(CharRange, V)` table (must be sorted and non-overlapping).
        pub static fn range(entries: []const R): Self {
            return Self {
                kind: TableKind.Range,
                direct_entries: &.{},
                range_entries: entries,
            };
        }

        pub static fn fromRange(entries: []const R): Self {
            return Self.range(entries);
        }

        /// Number of raw entries in the underlying table.
        pub fn len(): usize {
            if (_.kind == TableKind.Direct) {
                return _.direct_entries.len;
            }
            return _.range_entries.len;
        }

        /// Returns `true` if the table has no entries.
        pub fn isEmpty(): bool {
            return _.len() == 0;
        }

        /// Binary search helper for direct tables. Returns entry index or `null`.
        fn binarySearchDirect(needle: u32): usize? {
            let lo: usize = 0;
            let hi: usize = _.direct_entries.len;
            while (lo < hi) {
                const mid = lo + (hi - lo) / 2;
                const k = _.direct_entries[mid].ch;
                if (k == needle) {
                    return mid;
                } else if (k < needle) {
                    lo = mid + 1;
                } else {
                    hi = mid;
                }
            }
            return null;
        }

        /// Binary search helper for range tables. Returns entry index or `null`.
        fn binarySearchRange(needle: u32): usize? {
            let lo: usize = 0;
            let hi: usize = _.range_entries.len;
            while (lo < hi) {
                const mid = lo + (hi - lo) / 2;
                const ord = _.range_entries[mid].range.cmpChar(needle);
                if (ord == Ordering.Equal) {
                    return mid;
                } else if (ord == Ordering.Less) {
                    lo = mid + 1;
                } else {
                    hi = mid;
                }
            }
            return null;
        }

        /// Does this table contain a mapping for `needle`?
        pub fn contains(needle: u32): bool {
            if (_.kind == TableKind.Direct) {
                return _.binarySearchDirect(needle) != null;
            }
            return _.binarySearchRange(needle) != null;
        }

        /// Find the associated data for `needle` in this table.
        pub fn find(needle: u32): V? {
            if (_.kind == TableKind.Direct) {
                if (idx := _.binarySearchDirect(needle)) {
                    return _.direct_entries[idx].value;
                }
                return null;
            }
            if (idx := _.binarySearchRange(needle)) {
                return _.range_entries[idx].value;
            }
            return null;
        }

        /// Find the range and associated data for `needle` in a range table.
        /// Always returns `null` for a `Direct` table (exact upstream semantics).
        pub fn findWithRange(needle: u32): R? {
            if (_.kind == TableKind.Direct) {
                return null;
            }
            if (idx := _.binarySearchRange(needle)) {
                return _.range_entries[idx];
            }
            return null;
        }

        /// Find the associated data for `needle`, or return `default_val` if absent.
        pub fn findOrDefault(needle: u32, default_val: V): V {
            if (val := _.find(needle)) {
                return val;
            }
            return default_val;
        }

        /// Iterate over the entries in this table. Yields `RangeEntry(V)` pairs `(CharRange, V)`.
        pub fn iter(): CharDataTableIter(V) {
            return CharDataTableIter(V).init(_);
        }
    };
}

/// Iterator for `CharDataTable(V)`. Yields `RangeEntry(V)` pairs `(CharRange, V)`.
pub fn CharDataTableIter(comptime V: type): type {
    const Table = CharDataTable(V);
    const R = RangeEntry(V);
    return struct {
        const Self = @This();

        table: Table,
        index: usize,

        pub static fn init(table: Table): Self {
            return Self { table: table, index: 0 };
        }

        /// Advance the iterator and return the next `(CharRange, V)` entry, or `null`.
        pub fn next(*_): R? {
            if (_.table.kind == TableKind.Direct) {
                if (_.index >= _.table.direct_entries.len) {
                    return null;
                }
                const entry = _.table.direct_entries[_.index];
                _.index += 1;
                return R {
                    range: CharRange.single(entry.ch),
                    value: entry.value,
                };
            }
            if (_.index >= _.table.range_entries.len) {
                return null;
            }
            const entry = _.table.range_entries[_.index];
            _.index += 1;
            return entry;
        }

        /// Remaining entries count.
        pub fn remaining(): usize {
            const total = _.table.len();
            if (_.index >= total) {
                return 0;
            }
            return total - _.index;
        }
    };
}

/// Convenience table type for binary character sets (`CharDataTable<()>` in Rust).
pub const CharSetTable = CharDataTable(void);
pub const CharSetDirectEntry = DirectEntry(void);
pub const CharSetRangeEntry = RangeEntry(void);

// ============================================================================
// Comptime Property Builders (mirrors `src/macros.rs` `char_property!`)
// ============================================================================

/// Configuration for generating a Binary Character Property type.
pub struct BinaryPropertyConfig {
    pub abbr: []const u8,
    pub long: []const u8,
    pub human: []const u8,
    pub table: CharSetTable,
}

/// Comptime generator for a Binary Character Property newtype.
///
/// Mirrors the Binary Property arm of `char_property!` in `src/macros.rs`:
/// - `of(ch: u32) -> Self` (`TotalCharProperty`)
/// - `isProp(ch: u32) -> bool`
/// - `asBool() -> bool` (`BinaryCharProperty`)
/// - `abbrName()`, `longName()`, `humanName()`
/// - `propAbbrName()`, `propLongName()`, `propHumanName()` (`CharProperty`)
/// - `fromStr(s)` (`FromStr`, ASCII case-insensitive)
/// - `display()` (`Display` via `humanName`)
/// - `default()` (`false`), `eql()`, `hash()`
pub fn BinaryProperty(comptime cfg: BinaryPropertyConfig): type {
    return struct {
        const Self = @This();

        pub value: bool,

        pub static fn init(val: bool): Self {
            return Self { value: val };
        }

        pub static fn default(): Self {
            return Self { value: false };
        }

        /// Get (struct) property value of the character.
        pub static fn of(ch: u32): Self {
            return Self { value: cfg.table.contains(ch) };
        }

        /// Get optional property value (mirrors blanket `impl<T: TotalCharProperty> PartialCharProperty`).
        pub static fn ofPartial(ch: u32): Self? {
            return Self.of(ch);
        }

        /// Convenience boolean predicate (`pub fn is_prop(char) -> bool`).
        pub static fn isProp(ch: u32): bool {
            return cfg.table.contains(ch);
        }

        pub static fn propAbbrName(): []const u8 { return cfg.abbr; }
        pub static fn propLongName(): []const u8 { return cfg.long; }
        pub static fn propHumanName(): []const u8 { return cfg.human; }

        pub fn asBool(): bool { return _.value; }
        pub fn abbrName(): []const u8 { return binaryAbbrName(_.value); }
        pub fn longName(): []const u8 { return binaryLongName(_.value); }
        pub fn humanName(): []const u8 { return binaryHumanName(_.value); }
        pub fn display(): []const u8 { return _.humanName(); }

        pub fn eql(other: Self): bool { return _.value == other.value; }

        pub fn hash(): u64 {
            return if (_.value) 1 else 0;
        }

        pub static fn fromStr(s: []const u8): !Self {
            const b = try parseBinaryStr(s);
            return Self { value: b };
        }
    };
}

/// Comptime generator for an Enumerated Character Property wrapper.
///
/// Mirrors the Enumerated Property arm of `char_property!` in `src/macros.rs`:
/// - `propAbbrName()`, `propLongName()`, `propHumanName()` (`CharProperty`)
/// - `allValues()`, `abbrName()`, `longName()`, `humanName()` (`EnumeratedCharProperty`)
/// - `fromStr(s)` (ASCII case-insensitive lookup over both abbr and long names)
/// - `display()` (`Display` via `humanName`)
pub fn EnumeratedProperty(
    comptime EnumT: type,
    comptime prop_abbr: []const u8,
    comptime prop_long: []const u8,
    comptime prop_human: []const u8,
    comptime variants: []const EnumVariantMeta(EnumT),
): type {
    return struct {
        const Self = @This();

        pub value: EnumT,

        pub static fn init(val: EnumT): Self {
            return Self { value: val };
        }

        pub static fn propAbbrName(): []const u8 { return prop_abbr; }
        pub static fn propLongName(): []const u8 { return prop_long; }
        pub static fn propHumanName(): []const u8 { return prop_human; }

        /// Exhaustive list of all variant metadata entries.
        pub static fn allVariants(): []const EnumVariantMeta(EnumT) {
            return variants;
        }

        /// Exhaustive list of all property enum values.
        pub static fn allValues(): [variants.len]EnumT {
            let out: [variants.len]EnumT = undefined;
            for (i of 0..variants.len) {
                out[i] = variants[i].value;
            }
            return out;
        }

        fn findMeta(): EnumVariantMeta(EnumT) {
            for (i of 0..variants.len) {
                if (variants[i].value == _.value) {
                    return variants[i];
                }
            }
            return variants[0];
        }

        pub fn abbrName(): []const u8 { return _.findMeta().abbr; }
        pub fn longName(): []const u8 { return _.findMeta().long; }
        pub fn humanName(): []const u8 { return _.findMeta().human; }
        pub fn display(): []const u8 { return _.humanName(); }
        pub fn eql(other: Self): bool { return _.value == other.value; }

        /// Parse from either abbreviated or long name (ASCII case-insensitive).
        pub static fn fromStr(s: []const u8): !Self {
            for (i of 0..variants.len) {
                if (std.mem.eql(u8, s, variants[i].abbr) || std.mem.eql(u8, s, variants[i].long)) {
                    return Self { value: variants[i].value };
                }
            }
            for (i of 0..variants.len) {
                if (eqIgnoreAsciiCase(s, variants[i].abbr) || eqIgnoreAsciiCase(s, variants[i].long)) {
                    return Self { value: variants[i].value };
                }
            }
            return ParsePropertyError.InvalidPropertyValue;
        }
    };
}

/// Comptime generator for a Numeric Character Property wrapper (`NumericCharProperty<NumT>`).
pub fn NumericProperty(
    comptime NumT: type,
    comptime prop_abbr: []const u8,
    comptime prop_long: []const u8,
    comptime prop_human: []const u8,
    comptime default_val: NumT,
    comptime table: CharDataTable(NumT),
): type {
    if (!isNumericPropertyValueType(NumT)) {
        @compileError("NumericProperty requires a valid NumericCharPropertyValue type");
    }
    return struct {
        const Self = @This();

        pub value: NumT,

        pub static fn init(val: NumT): Self { return Self { value: val }; }
        pub static fn default(): Self { return Self { value: default_val }; }
        pub static fn of(ch: u32): Self { return Self { value: table.findOrDefault(ch, default_val) }; }
        pub static fn propAbbrName(): []const u8 { return prop_abbr; }
        pub static fn propLongName(): []const u8 { return prop_long; }
        pub static fn propHumanName(): []const u8 { return prop_human; }
        pub fn number(): NumT { return _.value; }
        pub fn eql(other: Self): bool { return _.value == other.value; }
    };
}

/// Comptime generator for a Custom Character Property wrapper (`CustomCharProperty<ValT>`).
pub fn CustomProperty(
    comptime ValT: type,
    comptime prop_abbr: []const u8,
    comptime prop_long: []const u8,
    comptime prop_human: []const u8,
    comptime table: CharDataTable(ValT),
): type {
    return struct {
        const Self = @This();

        pub value: ValT,

        pub static fn init(val: ValT): Self { return Self { value: val }; }
        pub static fn of(ch: u32): Self? {
            if (v := table.find(ch)) {
                return Self { value: v };
            }
            return null;
        }
        pub static fn propAbbrName(): []const u8 { return prop_abbr; }
        pub static fn propLongName(): []const u8 { return prop_long; }
        pub static fn propHumanName(): []const u8 { return prop_human; }
        pub fn actual(): ValT { return _.value; }
    };
}

/// Namespace mirroring `unic_char_property::tables`.
const _ThisMod = @This();
pub const tables = struct {
    pub const CharDataTable = _ThisMod.CharDataTable;
    pub const CharDataTableIter = _ThisMod.CharDataTableIter;
    pub const DirectEntry = _ThisMod.DirectEntry;
    pub const RangeEntry = _ThisMod.RangeEntry;
    pub const TableKind = _ThisMod.TableKind;
    pub const CharSetTable = _ThisMod.CharSetTable;
};
