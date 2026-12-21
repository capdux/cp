// Source: crates.io/toml (https://github.com/toml-rs/toml)
// 1:1 CP port of `toml::map` (`TomlMap`, `TomlMapEntry`, `TomlMapIter`, `TomlMapKeys`, `TomlMapValues`, migrated `delegate_iterator!`).

const std = @import("std");
import { ManagedVec } from "cap:col";
import { Datetime } from "./datetime.cp";

/// Compile-time feature gate mirroring `toml` `preserve_order` feature.
const FEATURE_TOML_PRESERVE_ORDER: bool = true;

/// Compile-time feature gate for `toml::map` operations.
const FEATURE_TOML_MAP: bool = true;

/// Discriminant for `TomlValue` (`toml::Value`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum TomlValueKind: u8 {
    /// UTF-8 string.
    String = 0,
    /// Signed 64-bit integer.
    Integer = 1,
    /// IEEE 754 64-bit floating-point number.
    Float = 2,
    /// Boolean (`true` / `false`).
    Boolean = 3,
    /// RFC 3339 / TOML datetime.
    Datetime = 4,
    /// Ordered array of `TomlValue`s.
    Array = 5,
    /// Key-value table (`TomlMap`).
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

/// Ordered key-value slot stored inside `TomlMap`.
pub struct TomlMapSlot {
    /// Owned UTF-8 key string.
    pub key: []const u8 = "",
    /// Associated `TomlValue`.
    pub value: TomlValue = TomlValue{},
}

/// High-level TOML value mirroring `toml::Value`.
pub struct TomlValue {
    /// Active value variant.
    pub kind: TomlValueKind = .Boolean,
    /// String payload (when `kind == .String`).
    pub str_val: []const u8 = "",
    /// Integer payload (when `kind == .Integer`).
    pub int_val: i64 = 0,
    /// Float payload (when `kind == .Float`).
    pub float_val: f64 = 0.0,
    /// Boolean payload (when `kind == .Boolean`).
    pub bool_val: bool = false,
    /// Datetime payload (when `kind == .Datetime`).
    pub datetime_val: Datetime = Datetime{},
    /// Array payload (when `kind == .Array`).
    pub array_val: ManagedVec<TomlValue> = ManagedVec<TomlValue>.init(std.heap.page_allocator),
    /// Table payload (when `kind == .Table`).
    pub table_val: TomlMap = TomlMap{},

    /// Creates a string `TomlValue`.
    pub static fn fromString(s: []const u8): TomlValue {
        return TomlValue{ kind: .String, str_val: s };
    }

    /// Creates an integer `TomlValue`.
    pub static fn fromInt(v: i64): TomlValue {
        return TomlValue{ kind: .Integer, int_val: v };
    }

    /// Creates a float `TomlValue`.
    pub static fn fromFloat(v: f64): TomlValue {
        return TomlValue{ kind: .Float, float_val: v };
    }

    /// Creates a boolean `TomlValue`.
    pub static fn fromBool(v: bool): TomlValue {
        return TomlValue{ kind: .Boolean, bool_val: v };
    }

    /// Creates a datetime `TomlValue`.
    pub static fn fromDatetime(dt: Datetime): TomlValue {
        return TomlValue{ kind: .Datetime, datetime_val: dt };
    }

    /// Creates an array `TomlValue`.
    pub static fn fromArray(arr: ManagedVec<TomlValue>): TomlValue {
        return TomlValue{ kind: .Array, array_val: arr };
    }

    /// Creates an empty array `TomlValue`.
    pub static fn emptyArray(): TomlValue {
        return TomlValue{ kind: .Array, array_val: ManagedVec<TomlValue>.init(std.heap.page_allocator) };
    }

    /// Creates a table `TomlValue`.
    pub static fn fromTable(tbl: TomlMap): TomlValue {
        return TomlValue{ kind: .Table, table_val: tbl };
    }

    /// Creates an empty table `TomlValue`.
    pub static fn emptyTable(): TomlValue {
        return TomlValue{ kind: .Table, table_val: TomlMap.new() };
    }

    /// Recursively frees all nested array and table allocations.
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

    /// Returns the TOML type name (`"string"`, `"integer"`, `"float"`, `"boolean"`, `"datetime"`, `"array"`, `"table"`).
    pub fn typeName(): []const u8 {
        return _.kind.typeName();
    }

    /// Returns `true` if `self` and `other` have the same TOML type.
    pub fn sameType(other: TomlValue): bool {
        return _.kind == other.kind;
    }

    /// Returns `true` if `kind == .String`.
    pub fn isStr(): bool { return _.kind == .String; }
    /// Returns `true` if `kind == .Integer`.
    pub fn isInteger(): bool { return _.kind == .Integer; }
    /// Returns `true` if `kind == .Float`.
    pub fn isFloat(): bool { return _.kind == .Float; }
    /// Returns `true` if `kind == .Boolean`.
    pub fn isBool(): bool { return _.kind == .Boolean; }
    /// Returns `true` if `kind == .Datetime`.
    pub fn isDatetime(): bool { return _.kind == .Datetime; }
    /// Returns `true` if `kind == .Array`.
    pub fn isArray(): bool { return _.kind == .Array; }
    /// Returns `true` if `kind == .Table`.
    pub fn isTable(): bool { return _.kind == .Table; }

    /// Extracts string payload if `kind == .String`.
    pub fn asStr(): ([]const u8)? {
        if (_.kind == .String) { return _.str_val; }
        return null;
    }

    /// Extracts integer payload if `kind == .Integer`.
    pub fn asInteger(): i64? {
        if (_.kind == .Integer) { return _.int_val; }
        return null;
    }

    /// Extracts float payload if `kind == .Float`.
    pub fn asFloat(): f64? {
        if (_.kind == .Float) { return _.float_val; }
        return null;
    }

    /// Extracts boolean payload if `kind == .Boolean`.
    pub fn asBool(): bool? {
        if (_.kind == .Boolean) { return _.bool_val; }
        return null;
    }

    /// Extracts datetime payload if `kind == .Datetime`.
    pub fn asDatetime(): Datetime? {
        if (_.kind == .Datetime) { return _.datetime_val; }
        return null;
    }

    /// Returns a const pointer to the inner array if `kind == .Array`.
    pub fn asArray(*_): (*const ManagedVec<TomlValue>)? {
        if (_.kind == .Array) { return &_.array_val; }
        return null;
    }

    /// Returns a mutable pointer to the inner array if `kind == .Array`.
    pub fn asArrayMut(*_): (*ManagedVec<TomlValue>)? {
        if (_.kind == .Array) { return &_.array_val; }
        return null;
    }

    /// Returns a const pointer to the inner `TomlMap` if `kind == .Table`.
    pub fn asTable(*_): (*const TomlMap)? {
        if (_.kind == .Table) { return &_.table_val; }
        return null;
    }

    /// Returns a mutable pointer to the inner `TomlMap` if `kind == .Table`.
    pub fn asTableMut(*_): (*TomlMap)? {
        if (_.kind == .Table) { return &_.table_val; }
        return null;
    }

    /// Looks up a child by key (when `Table`).
    pub fn get(*_, key: []const u8): (*const TomlValue)? {
        if (_.kind == .Table) {
            return _.table_val.get(key);
        }
        return null;
    }

    /// Looks up a mutable child by key (when `Table`).
    pub fn getMut(*_, key: []const u8): (*TomlValue)? {
        if (_.kind == .Table) {
            return _.table_val.getMut(key);
        }
        return null;
    }

    /// Looks up an element by index (when `Array`).
    pub fn getIndex(*_, index: usize): (*const TomlValue)? {
        if (_.kind == .Array and index < _.array_val.items.len) {
            return &_.array_val.items[index];
        }
        return null;
    }

    /// Deep structural equality check across all TOML value variants.
    pub fn deepEql(other: TomlValue): bool {
        if (_.kind != other.kind) {
            return false;
        }
        switch (_.kind) {
            .String => return std.mem.eql(u8, _.str_val, other.str_val),
            .Integer => return _.int_val == other.int_val,
            .Float => {
                if (std.math.isNan(_.float_val) and std.math.isNan(other.float_val)) {
                    return true;
                }
                return _.float_val == other.float_val;
            },
            .Boolean => return _.bool_val == other.bool_val,
            .Datetime => return _.datetime_val.eql(other.datetime_val),
            .Array => {
                if (_.array_val.items.len != other.array_val.items.len) {
                    return false;
                }
                let i: usize = 0;
                while (i < _.array_val.items.len) {
                    if (!_.array_val.items[i].deepEql(other.array_val.items[i])) {
                        return false;
                    }
                    i += 1;
                }
                return true;
            },
            .Table => return _.table_val.deepEql(other.table_val),
        }
    }

    /// Deep clones this `TomlValue` using `allocator`.
    pub fn deepClone(allocator: std.mem.Allocator): !TomlValue {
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
                let arr = ManagedVec<TomlValue>.init(allocator);
                errdefer arr.deinit();
                let i: usize = 0;
                while (i < _.array_val.items.len) {
                    let c = try _.array_val.items[i].deepClone(allocator);
                    arr.push(c) catch return error.OutOfMemory;
                    i += 1;
                }
                return TomlValue.fromArray(arr);
            },
            .Table => {
                let tbl = try _.table_val.deepClone(allocator);
                return TomlValue.fromTable(tbl);
            },
        }
    }
}

/// Ordered key-value map mirroring `toml::map::Map<String, Value>` (supports `preserve_order` and sorted modes).
pub struct TomlMap {
    /// Ordered key-value entries.
    pub slots: ManagedVec<TomlMapSlot> = ManagedVec<TomlMapSlot>.init(std.heap.page_allocator),
    /// Whether insertion order is preserved (`true` when `FEATURE_TOML_PRESERVE_ORDER` is enabled).
    pub preserve_order: bool = FEATURE_TOML_PRESERVE_ORDER,

    /// Creates a new empty `TomlMap`.
    pub static fn new(): TomlMap {
        return TomlMap{
            slots: ManagedVec<TomlMapSlot>.init(std.heap.page_allocator),
            preserve_order: FEATURE_TOML_PRESERVE_ORDER,
        };
    }

    /// Creates a new `TomlMap` with pre-allocated capacity.
    pub static fn withCapacity(allocator: std.mem.Allocator, cap: usize): !TomlMap {
        let s = ManagedVec<TomlMapSlot>.init(allocator);
        s.reserve(cap) catch return error.OutOfMemory;
        return TomlMap{
            slots: s,
            preserve_order: FEATURE_TOML_PRESERVE_ORDER,
        };
    }

    /// Recursively frees all entries owned by this map.
    pub fn deinit(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.slots.items.len) {
            _.slots.items[i].value.deinit(allocator);
            i += 1;
        }
        _.slots.deinit();
    }

    /// Clears all entries without freeing capacity.
    pub fn clear(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.slots.items.len) {
            _.slots.items[i].value.deinit(allocator);
            i += 1;
        }
        _.slots.clearRetainingCapacity();
    }

    /// Returns the number of entries in the map.
    pub fn len(): usize {
        return _.slots.items.len;
    }

    /// Returns `true` if the map has no entries.
    pub fn isEmpty(): bool {
        return _.slots.items.len == 0;
    }

    /// Finds the index of `key`, or `null` if absent.
    pub fn indexOf(key: []const u8): usize? {
        let i: usize = 0;
        while (i < _.slots.items.len) {
            if (std.mem.eql(u8, _.slots.items[i].key, key)) {
                return i;
            }
            i += 1;
        }
        return null;
    }

    /// Returns `true` if `key` is present in the map.
    pub fn containsKey(key: []const u8): bool {
        return _.indexOf(key) != null;
    }

    /// Returns a const pointer to the value for `key`, or `null`.
    pub fn get(*_, key: []const u8): (*const TomlValue)? {
        if (idx := _.indexOf(key)) {
            return &_.slots.items[idx].value;
        }
        return null;
    }

    /// Returns a mutable pointer to the value for `key`, or `null`.
    pub fn getMut(*_, key: []const u8): (*TomlValue)? {
        if (idx := _.indexOf(key)) {
            return &_.slots.items[idx].value;
        }
        return null;
    }

    /// Returns a const pointer to the `(key, value)` slot for `key`, or `null`.
    pub fn getKeyValue(*_, key: []const u8): (*const TomlMapSlot)? {
        if (idx := _.indexOf(key)) {
            return &_.slots.items[idx];
        }
        return null;
    }

    /// Inserts `(key, value)` into the map. Returns the previous value if `key` already existed.
    pub fn insert(*_, allocator: std.mem.Allocator, key: []const u8, value: TomlValue): !TomlValue? {
        if (idx := _.indexOf(key)) {
            let old = _.slots.items[idx].value;
            _.slots.items[idx].value = value;
            return old;
        }
        if (_.slots.buf.len == 0) {
            _.slots.alloc = allocator;
        }
        _.slots.push(TomlMapSlot{ key: key, value: value }) catch return error.OutOfMemory;
        if (!_.preserve_order) {
            _.sortKeys();
        }
        return null;
    }

    /// Removes and returns the value associated with `key`, preserving relative order.
    pub fn remove(*_, key: []const u8): TomlValue? {
        if (idx := _.indexOf(key)) {
            if (removed := _.slots.orderedRemove(idx)) {
                return removed.value;
            }
        }
        return null;
    }

    /// Removes and returns the `(key, value)` slot for `key`.
    pub fn removeEntry(*_, key: []const u8): TomlMapSlot? {
        if (idx := _.indexOf(key)) {
            return _.slots.orderedRemove(idx);
        }
        return null;
    }

    /// Moves all entries from `other` into `self` (overwriting duplicate keys).
    pub fn append(*_, allocator: std.mem.Allocator, other: *TomlMap): !void {
        let i: usize = 0;
        while (i < other.slots.items.len) {
            let slot = other.slots.items[i];
            if (old := try _.insert(allocator, slot.key, slot.value)) {
                let mut_old = old;
                mut_old.deinit(allocator);
            }
            i += 1;
        }
        other.slots.clearRetainingCapacity();
    }

    /// Sorts all entries lexicographically by key.
    pub fn sortKeys(*_) {
        let n = _.slots.items.len;
        if (n < 2) {
            return;
        }
        let i: usize = 1;
        while (i < n) {
            let cur = _.slots.items[i];
            let j = i;
            while (j > 0 and std.mem.order(u8, _.slots.items[j - 1].key, cur.key) == .gt) {
                _.slots.items[j] = _.slots.items[j - 1];
                j -= 1;
            }
            _.slots.items[j] = cur;
            i += 1;
        }
    }

    /// Returns an `Entry` handle for in-place inspection or insertion (`toml::map::Map::entry`).
    pub fn entry(*_, key: []const u8): TomlMapEntry {
        if (idx := _.indexOf(key)) {
            return TomlMapEntry{
                is_occupied: true,
                map: _,
                key: key,
                index: idx,
            };
        }
        return TomlMapEntry{
            is_occupied: false,
            map: _,
            key: key,
            index: 0,
        };
    }

    /// Creates a forward/double-ended iterator over `TomlMapSlot`s (migrated `delegate_iterator!`).
    pub fn iter(*_): TomlMapIter {
        return TomlMapIter.new(_.slots.items);
    }

    /// Creates a key-only iterator (migrated `delegate_iterator!`).
    pub fn keys(*_): TomlMapKeys {
        return TomlMapKeys.new(_.slots.items);
    }

    /// Creates a value-only iterator (migrated `delegate_iterator!`).
    pub fn values(*_): TomlMapValues {
        return TomlMapValues.new(_.slots.items);
    }

    /// Deep structural equality comparison (order-independent by key).
    pub fn deepEql(other: TomlMap): bool {
        if (_.slots.items.len != other.slots.items.len) {
            return false;
        }
        let i: usize = 0;
        while (i < _.slots.items.len) {
            let slot = _.slots.items[i];
            if (idx := other.indexOf(slot.key)) {
                if (!slot.value.deepEql(other.slots.items[idx].value)) {
                    return false;
                }
            } else {
                return false;
            }
            i += 1;
        }
        return true;
    }

    /// Deep clones this `TomlMap` using `allocator`.
    pub fn deepClone(allocator: std.mem.Allocator): !TomlMap {
        let out = try TomlMap.withCapacity(allocator, _.slots.items.len);
        errdefer out.deinit(allocator);
        out.preserve_order = _.preserve_order;
        let i: usize = 0;
        while (i < _.slots.items.len) {
            let kdup = try unsafe { allocator.dupe(u8, _.slots.items[i].key) };
            let vdup = try _.slots.items[i].value.deepClone(allocator);
            * = try out.insert(allocator, kdup, vdup);
            i += 1;
        }
        return out;
    }
}

/// Entry API mirroring `toml::map::Entry` (`Occupied` / `Vacant`).
pub struct TomlMapEntry {
    /// `true` if `key` already exists in `map`.
    pub is_occupied: bool = false,
    /// Parent map pointer.
    pub map: *TomlMap,
    /// Lookup key.
    pub key: []const u8 = "",
    /// Slot index when `is_occupied == true`.
    pub index: usize = 0,

    /// Returns the entry's key.
    pub fn keyStr(): []const u8 {
        return _.key;
    }

    /// Ensures a value is in the entry by inserting `default_val` if vacant, returning a mutable pointer.
    pub fn orInsert(*_, allocator: std.mem.Allocator, default_val: TomlValue): !*TomlValue {
        if (_.is_occupied) {
            return &_.map.slots.items[_.index].value;
        }
        if (_.map.slots.buf.len == 0) {
            _.map.slots.alloc = allocator;
        }
        _.map.slots.push(TomlMapSlot{ key: _.key, value: default_val }) catch return error.OutOfMemory;
        _.index = _.map.slots.items.len - 1;
        _.is_occupied = true;
        return &_.map.slots.items[_.index].value;
    }

    /// Replaces the value if occupied and returns the old value, or inserts and returns `null`.
    pub fn insertOrReplace(*_, allocator: std.mem.Allocator, val: TomlValue): !TomlValue? {
        if (_.is_occupied) {
            let old = _.map.slots.items[_.index].value;
            _.map.slots.items[_.index].value = val;
            return old;
        }
        if (_.map.slots.buf.len == 0) {
            _.map.slots.alloc = allocator;
        }
        _.map.slots.push(TomlMapSlot{ key: _.key, value: val }) catch return error.OutOfMemory;
        _.index = _.map.slots.items.len - 1;
        _.is_occupied = true;
        return null;
    }
}

/// Double-ended iterator over `TomlMapSlot`s (migrated `delegate_iterator!` from `toml/src/map.rs`).
pub struct TomlMapIter {
    pub slice: []const TomlMapSlot = [],
    pub front: usize = 0,
    pub back: usize = 0,

    pub static fn new(slice: []const TomlMapSlot): TomlMapIter {
        return TomlMapIter{ slice: slice, front: 0, back: slice.len };
    }

    /// Returns the number of remaining elements (`ExactSizeIterator::len`).
    pub fn len(): usize {
        if (_.back <= _.front) { return 0; }
        return _.back - _.front;
    }

    /// Advances from the front and returns the next slot, or `null`.
    pub fn next(*_): TomlMapSlot? {
        if (_.front >= _.back) { return null; }
        let s = _.slice[_.front];
        _.front += 1;
        return s;
    }

    /// Advances from the back and returns the next slot, or `null` (`DoubleEndedIterator::next_back`).
    pub fn nextBack(*_): TomlMapSlot? {
        if (_.front >= _.back) { return null; }
        _.back -= 1;
        return _.slice[_.back];
    }
}

/// Double-ended key iterator (migrated `delegate_iterator!` for `Keys`).
pub struct TomlMapKeys {
    pub inner: TomlMapIter = TomlMapIter{},

    pub static fn new(slice: []const TomlMapSlot): TomlMapKeys {
        return TomlMapKeys{ inner: TomlMapIter.new(slice) };
    }

    pub fn len(): usize { return _.inner.len(); }

    pub fn next(*_): ([]const u8)? {
        if (slot := _.inner.next()) { return slot.key; }
        return null;
    }

    pub fn nextBack(*_): ([]const u8)? {
        if (slot := _.inner.nextBack()) { return slot.key; }
        return null;
    }
}

/// Double-ended value iterator (migrated `delegate_iterator!` for `Values`).
pub struct TomlMapValues {
    pub inner: TomlMapIter = TomlMapIter{},

    pub static fn new(slice: []const TomlMapSlot): TomlMapValues {
        return TomlMapValues{ inner: TomlMapIter.new(slice) };
    }

    pub fn len(): usize { return _.inner.len(); }

    pub fn next(*_): TomlValue? {
        if (slot := _.inner.next()) { return slot.value; }
        return null;
    }

    pub fn nextBack(*_): TomlValue? {
        if (slot := _.inner.nextBack()) { return slot.value; }
        return null;
    }
}

/// Alias matching `toml::Table` (`Map<String, Value>`).
pub const TomlTable = TomlMap;

/// Alias matching `toml::value::Array` (`Vec<Value>`).
pub type TomlArray = ManagedVec<TomlValue>;
