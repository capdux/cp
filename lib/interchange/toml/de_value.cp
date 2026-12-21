// Source: crates.io/toml (https://github.com/toml-rs/toml)
// 1:1 CP port of `toml::de::parser::devalue`, `detable`, & `dearray` (`DeValue`, `DeTable`, `DeTableEntry`, `DeValueIndex`, `DeValueSealed`).

const std = @import("std");
import { ManagedVec } from "cap:col";
import { TomlSpan } from "./spanned.cp";
import { Datetime } from "./datetime.cp";
import { IntegerRadix } from "./decoder_scalar.cp";
import { TomlValue, TomlTable, TomlArray } from "./map.cp";

/// Compile-time feature gate for `toml::de` span-preserving IR value types.
const FEATURE_TOML_DE_VALUE: bool = true;

/// Sealed marker trait mirroring `toml::de::parser::devalue::Sealed`.
pub trait DeValueSealed {
    /// Returns an internal sealed discriminant.
    fn deValueSealedId(): u8;
}

/// Trait for indexing into a `DeValue` (`toml::de::parser::devalue::Index`).
pub trait DeValueIndex {
    /// Indexes into `value`, returning a const pointer to the target `DeValue` or `null`.
    fn indexDeValue(value: *DeValue): (*const DeValue)?;
}

/// String key index implementing `DeValueIndex`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct DeKeyIndex {
    pub key: []const u8 = "",

    pub static fn new(key: []const u8): DeKeyIndex {
        return DeKeyIndex{ key: key };
    }
}

impl DeValueSealed for DeKeyIndex {
    pub fn deValueSealedId(): u8 { return 1; }
}

impl DeValueIndex for DeKeyIndex {
    pub fn indexDeValue(value: *DeValue): (*const DeValue)? {
        if (value.kind == .Table) {
            return value.table_val.get(_.key);
        }
        return null;
    }
}

/// Array position index implementing `DeValueIndex`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct DePosIndex {
    pub index: usize = 0,

    pub static fn new(index: usize): DePosIndex {
        return DePosIndex{ index: index };
    }
}

impl DeValueSealed for DePosIndex {
    pub fn deValueSealedId(): u8 { return 2; }
}

impl DeValueIndex for DePosIndex {
    pub fn indexDeValue(value: *DeValue): (*const DeValue)? {
        if (value.kind == .Array and _.index < value.array_val.items.len) {
            return &value.array_val.items[_.index];
        }
        return null;
    }
}

/// Discriminant for `DeValue` (`toml::de::DeValue`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum DeValueKind: u8 {
    /// Decoded UTF-8 string.
    String = 0,
    /// Decoded integer with original radix metadata.
    Integer = 1,
    /// Decoded floating-point number.
    Float = 2,
    /// Decoded boolean.
    Boolean = 3,
    /// Decoded RFC 3339 datetime.
    Datetime = 4,
    /// Array of spanned `DeValue`s.
    Array = 5,
    /// Table of spanned `(DeKey, DeValue)` entries.
    Table = 6,

    /// Returns the human-readable TOML type name.
    pub fn typeName(): []const u8 {
        switch (_) {
            .String => return "string",
            .Integer => return "integer",
            .Float => return "float",
            .Boolean => return "boolean",
            .Datetime => return "datetime",
            .Array => return "array",
            .Table => return "table",
        }
    }
}

/// Entry stored inside a `DeTable`, preserving key span, value span, and declaration flags.
pub struct DeTableEntry {
    /// Decoded key string.
    pub key: []const u8 = "",
    /// Byte span of the key in source.
    pub key_span: TomlSpan = TomlSpan{},
    /// Associated `DeValue`.
    pub value: DeValue = DeValue{},
}

/// Direct deserialization table IR mirroring `toml::de::DeTable`.
pub struct DeTable {
    /// Ordered key-value entries.
    pub entries: ManagedVec<DeTableEntry> = ManagedVec<DeTableEntry>.init(std.heap.page_allocator),
    /// Whether this table was implicitly created as an intermediate parent header.
    pub implicit: bool = false,
    /// Whether this table was created via dotted key syntax.
    pub dotted: bool = false,
    /// Whether this table was defined as an inline table `{ ... }` (immutable to later extension).
    pub is_inline: bool = false,
    /// Whether this table was created as an array-of-tables element.
    pub is_aot_element: bool = false,
    /// Byte span of this table's header or inline braces.
    pub span: TomlSpan = TomlSpan{},

    /// Creates a new empty `DeTable`.
    pub static fn new(): DeTable {
        return DeTable{ entries: ManagedVec<DeTableEntry>.init(std.heap.page_allocator) };
    }

    /// Recursively frees all entries.
    pub fn deinit(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            _.entries.items[i].value.deinit(allocator);
            i += 1;
        }
        _.entries.deinit();
    }

    /// Returns the number of entries.
    pub fn len(): usize { return _.entries.items.len; }

    /// Returns `true` if empty.
    pub fn isEmpty(): bool { return _.entries.items.len == 0; }

    /// Finds the index of `key`, or `null`.
    pub fn indexOf(key: []const u8): usize? {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (std.mem.eql(u8, _.entries.items[i].key, key)) {
                return i;
            }
            i += 1;
        }
        return null;
    }

    /// Returns `true` if `key` exists.
    pub fn containsKey(key: []const u8): bool {
        return _.indexOf(key) != null;
    }

    /// Returns a const pointer to the `DeValue` for `key`.
    pub fn get(*_, key: []const u8): (*const DeValue)? {
        if (idx := _.indexOf(key)) {
            return &_.entries.items[idx].value;
        }
        return null;
    }

    /// Returns a mutable pointer to the `DeValue` for `key`.
    pub fn getMut(*_, key: []const u8): (*DeValue)? {
        if (idx := _.indexOf(key)) {
            return &_.entries.items[idx].value;
        }
        return null;
    }

    /// Appends a new entry without duplicate checking (caller validates).
    pub fn pushEntry(*_, allocator: std.mem.Allocator, key: []const u8, key_span: TomlSpan, value: DeValue): !void {
        if (_.entries.buf.len == 0) {
            _.entries.alloc = allocator;
        }
        try _.entries.push(DeTableEntry{
            key: key,
            key_span: key_span,
            value: value,
        });
    }

    /// Converts this `DeTable` into a high-level `TomlTable`.
    pub fn toTomlTable(allocator: std.mem.Allocator): !TomlTable {
        let out = try TomlTable.withCapacity(allocator, _.entries.items.len);
        errdefer out.deinit(allocator);
        let i: usize = 0;
        while (i < _.entries.items.len) {
            let e = &_.entries.items[i];
            let kdup = try unsafe { allocator.dupe(u8, e.key) };
            let v = try e.value.toTomlValue(allocator);
            * = try out.insert(allocator, kdup, v);
            i += 1;
        }
        return out;
    }
}

/// Direct deserialization value IR mirroring `toml::de::DeValue`.
pub struct DeValue {
    /// Active value variant.
    pub kind: DeValueKind = .Boolean,
    /// Byte span in the original TOML source.
    pub span: TomlSpan = TomlSpan{},
    /// String payload.
    pub str_val: []const u8 = "",
    /// Integer payload.
    pub int_val: i64 = 0,
    /// Original integer radix.
    pub int_radix: IntegerRadix = .Dec,
    /// Float payload.
    pub float_val: f64 = 0.0,
    /// Boolean payload.
    pub bool_val: bool = false,
    /// Datetime payload.
    pub datetime_val: Datetime = Datetime{},
    /// Array payload.
    pub array_val: ManagedVec<DeValue> = ManagedVec<DeValue>.init(std.heap.page_allocator),
    /// Table payload.
    pub table_val: DeTable = DeTable{},
    /// Whether this array was created by `[[array.of.tables]]` (eligible for further `[[...]]` pushes).
    pub is_aot_array: bool = false,

    /// Creates a string `DeValue`.
    pub static fn fromString(s: []const u8, span: TomlSpan): DeValue {
        return DeValue{ kind: .String, span: span, str_val: s };
    }

    /// Creates an integer `DeValue`.
    pub static fn fromInt(v: i64, radix: IntegerRadix, span: TomlSpan): DeValue {
        return DeValue{ kind: .Integer, span: span, int_val: v, int_radix: radix };
    }

    /// Creates a float `DeValue`.
    pub static fn fromFloat(v: f64, span: TomlSpan): DeValue {
        return DeValue{ kind: .Float, span: span, float_val: v };
    }

    /// Creates a boolean `DeValue`.
    pub static fn fromBool(v: bool, span: TomlSpan): DeValue {
        return DeValue{ kind: .Boolean, span: span, bool_val: v };
    }

    /// Creates a datetime `DeValue`.
    pub static fn fromDatetime(dt: Datetime, span: TomlSpan): DeValue {
        return DeValue{ kind: .Datetime, span: span, datetime_val: dt };
    }

    /// Creates an array `DeValue`.
    pub static fn fromArray(arr: ManagedVec<DeValue>, span: TomlSpan, is_aot: bool): DeValue {
        return DeValue{ kind: .Array, span: span, array_val: arr, is_aot_array: is_aot };
    }

    /// Creates a table `DeValue`.
    pub static fn fromTable(tbl: DeTable, span: TomlSpan): DeValue {
        return DeValue{ kind: .Table, span: span, table_val: tbl };
    }

    /// Recursively frees nested arrays and tables.
    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.kind == .Array) {
            let i: usize = 0;
            while (i < _.array_val.items.len) {
                _.array_val.items[i].deinit(allocator);
                i += 1;
            }
            _.array_val.deinit();
        } else if (_.kind == .Table) {
            _.table_val.deinit(allocator);
        }
    }

    /// Returns the human-readable TOML type name.
    pub fn typeName(): []const u8 {
        return _.kind.typeName();
    }

    /// Converts this `DeValue` into a high-level `TomlValue`.
    pub fn toTomlValue(allocator: std.mem.Allocator): !TomlValue {
        switch (_.kind) {
            .String => {
                let dup = try unsafe { allocator.dupe(u8, _.str_val) };
                return TomlValue.fromString(dup);
            },
            .Integer => return TomlValue.fromInt(_.int_val),
            .Float => return TomlValue.fromFloat(_.float_val),
            .Boolean => return TomlValue.fromBool(_.bool_val),
            .Datetime => return TomlValue.fromDatetime(_.datetime_val),
            .Array => {
                let arr = TomlArray.init(allocator);
                let i: usize = 0;
                while (i < _.array_val.items.len) {
                    let v = try _.array_val.items[i].toTomlValue(allocator);
                    try arr.push(v);
                    i += 1;
                }
                return TomlValue.fromArray(arr);
            },
            .Table => {
                let t = try _.table_val.toTomlTable(allocator);
                return TomlValue.fromTable(t);
            },
        }
    }
}

/// Alias matching `toml::de::DeArray`.
pub type DeArray = ManagedVec<DeValue>;
