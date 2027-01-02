// Dynamic runtime Value representation for MiniJinja.
// Ported from `minijinja@3.1.0/src/value/mod.rs`.

const std = @import("std");
import { ManagedVec } from "cap:col";
import { bytesEq } from "cap:bin";
import { MjError, ErrorKind } from "../error.cp";
import { countUtf8Chars } from "../utils.cp";

/// Discriminant for MiniJinja runtime values.
/// Mirrors `minijinja::value::ValueKind`.
pub enum ValueKind {
    Undefined,
    None,
    Bool,
    Number,
    String,
    Bytes,
    Seq,
    Map,
    Object,

    /// Returns the human-readable type name used in error messages.
    pub fn name(): []const u8 {
        switch (_) {
            .Undefined => return "undefined",
            .None => return "none",
            .Bool => return "bool",
            .Number => return "number",
            .String => return "string",
            .Bytes => return "bytes",
            .Seq => return "sequence",
            .Map => return "map",
            .Object => return "object",
        }
    }
}

/// Distinguishes signed integer, unsigned integer, and floating-point numbers.
pub enum NumberKind {
    I64,
    U64,
    F64,
}

/// Distinguishes normal strings from auto-escape-exempt `safe` strings.
pub enum StringType {
    Normal,
    Safe,
}

/// Distinguishes normal undefined values from silent undefined (used by `chainable` / `none`).
pub enum UndefinedType {
    Default,
    Silent,
}

/// Identifies the concrete kind of a dynamic `Object` stored in `ObjectStore`.
pub enum ObjectKind {
    None,
    Merge,
    Namespace,
    Range,
    Cycler,
    Joiner,
    Loop,
    Macro,
    Module,
    Custom,

    pub fn name(): []const u8 {
        switch (_) {
            .None => return "object",
            .Merge => return "merge",
            .Namespace => return "namespace",
            .Range => return "range",
            .Cycler => return "cycler",
            .Joiner => return "joiner",
            .Loop => return "loop",
            .Macro => return "macro",
            .Module => return "module",
            .Custom => return "custom",
        }
    }
}

/// A single key-value entry in a `MapData` container.
pub struct MapEntry {
    key: Value = Value.none(),
    val: Value = Value.none(),
}

/// Heap-allocated sequence storage backing `ValueKind.Seq`.
pub struct SeqData {
    items: ManagedVec<Value>,

    pub static fn create(alloc: std.mem.Allocator): (*SeqData!)! {
        let ptr = unsafe { alloc.create(SeqData) }?;
        ptr.* = SeqData{ items: ManagedVec<Value>.init(alloc) };
        return ptr;
    }

    pub fn push(*_, alloc: std.mem.Allocator, v: Value)! {
        * = alloc;
        _.items.push(v)?;
    }

    pub fn len(): usize {
        return _.items.items.len;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.items.items.len) : (i += 1) {
            _.items.items[i].deinit(alloc);
        }
        _.items.deinit();
    }
}

/// Heap-allocated insertion-ordered map storage backing `ValueKind.Map`.
pub struct MapData {
    entries: ManagedVec<MapEntry>,
    is_kwargs: bool = false,

    pub static fn create(alloc: std.mem.Allocator): (*MapData!)! {
        let ptr = unsafe { alloc.create(MapData) }?;
        ptr.* = MapData{ entries: ManagedVec<MapEntry>.init(alloc), is_kwargs: false };
        return ptr;
    }

    pub static fn createKwargs(alloc: std.mem.Allocator): (*MapData!)! {
        let ptr = unsafe { alloc.create(MapData) }?;
        ptr.* = MapData{ entries: ManagedVec<MapEntry>.init(alloc), is_kwargs: true };
        return ptr;
    }

    pub fn len(): usize {
        return _.entries.items.len;
    }

    /// Finds the index of an entry whose key matches `k` (by string or equality).
    pub fn findStrIndex(k: []const u8): usize? {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            if (ks := _.entries.items[i].key.asStr()) {
                if (bytesEq(ks, k)) return i;
            }
        }
        return null;
    }

    /// Finds the index of an entry matching key `k`.
    pub fn findKeyIndex(k: Value): usize? {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            if (_.entries.items[i].key.basicEql(k)) return i;
        }
        return null;
    }

    /// Inserts or replaces a string-keyed entry (takes ownership of `val`).
    pub fn setStr(*_, alloc: std.mem.Allocator, k: []const u8, val: Value)! {
        if (idx := _.findStrIndex(k)) {
            _.entries.items[idx].val.deinit(alloc);
            _.entries.items[idx].val = val;
            return;
        }
        const key_val = Value.fromStrOwned(alloc, k)?;
        errdefer {
            let kv = key_val;
            kv.deinit(alloc);
        }
        _.entries.push(MapEntry{ key: key_val, val: val })?;
    }

    /// Inserts or replaces a value-keyed entry (takes ownership of `k` and `val`).
    pub fn set(*_, alloc: std.mem.Allocator, k: Value, val: Value)! {
        if (idx := _.findKeyIndex(k)) {
            _.entries.items[idx].key.deinit(alloc);
            _.entries.items[idx].key = k;
            _.entries.items[idx].val.deinit(alloc);
            _.entries.items[idx].val = val;
            return;
        }
        _.entries.push(MapEntry{ key: k, val: val })?;
    }

    /// Looks up a string key and returns a borrowed copy (non-owning shallow view) or `null`.
    pub fn getStr(k: []const u8): Value? {
        if (idx := _.findStrIndex(k)) {
            return _.entries.items[idx].val;
        }
        return null;
    }

    /// Looks up a value key and returns its value or `null`.
    pub fn get(k: Value): Value? {
        if (idx := _.findKeyIndex(k)) {
            return _.entries.items[idx].val;
        }
        return null;
    }

    /// Removes a string-keyed entry if present.
    pub fn removeStr(*_, alloc: std.mem.Allocator, k: []const u8): bool {
        if (idx := _.findStrIndex(k)) {
            _.entries.items[idx].key.deinit(alloc);
            _.entries.items[idx].val.deinit(alloc);
            let i = idx;
            while (i + 1 < _.entries.len) : (i += 1) {
                _.entries.buf[i] = _.entries.buf[i + 1];
            }
            _.entries.len -= 1;
            _.entries.items = _.entries.buf[0.._.entries.len];
            return true;
        }
        return false;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            _.entries.items[i].key.deinit(alloc);
            _.entries.items[i].val.deinit(alloc);
        }
        _.entries.deinit();
    }
}

/// Dynamic runtime value in MiniJinja.
/// Supports `Undefined`, `None`, `Bool`, `Number` (`i64`/`u64`/`f64`), `String` (normal/safe),
/// `Bytes`, `Seq`, `Map` (including `Kwargs`), and `Object` handles.
/// Mirrors `minijinja::Value`.
pub struct Value {
    kind_val: ValueKind = ValueKind.Undefined,
    num_kind: NumberKind = NumberKind.I64,
    str_type: StringType = StringType.Normal,
    undef_type: UndefinedType = UndefinedType.Default,
    bool_val: bool = false,
    i64_val: i64 = 0,
    u64_val: u64 = 0,
    f64_val: f64 = 0.0,
    str_val: []const u8 = "",
    str_owned: bool = false,
    seq_ptr: *SeqData?! = null,
    map_ptr: *MapData?! = null,
    obj_kind: ObjectKind = ObjectKind.None,
    obj_id: usize = 0,

    // --- Constructors ---

    /// Creates a standard `Undefined` value.
    pub static fn undefinedVal(): Value {
        return Value{
            kind_val: ValueKind.Undefined,
            undef_type: UndefinedType.Default,
        };
    }

    /// Creates a silent `Undefined` value (used by `UndefinedBehavior.Chainable`).
    pub static fn silentUndefined(): Value {
        return Value{
            kind_val: ValueKind.Undefined,
            undef_type: UndefinedType.Silent,
        };
    }

    /// Creates a `None` value (`none` in Jinja2).
    pub static fn none(): Value {
        return Value{ kind_val: ValueKind.None };
    }

    /// Creates a boolean `Value`.
    pub static fn fromBool(b: bool): Value {
        return Value{
            kind_val: ValueKind.Bool,
            bool_val: b,
        };
    }

    /// Creates a signed 64-bit integer `Value`.
    pub static fn fromI64(n: i64): Value {
        return Value{
            kind_val: ValueKind.Number,
            num_kind: NumberKind.I64,
            i64_val: n,
        };
    }

    /// Creates an unsigned 64-bit integer `Value`.
    pub static fn fromU64(n: u64): Value {
        return Value{
            kind_val: ValueKind.Number,
            num_kind: NumberKind.U64,
            u64_val: n,
        };
    }

    /// Creates a `usize` integer `Value`.
    pub static fn fromUsize(n: usize): Value {
        return Value.fromI64(n as i64);
    }

    /// Creates a 64-bit floating-point `Value`.
    pub static fn fromF64(f: f64): Value {
        return Value{
            kind_val: ValueKind.Number,
            num_kind: NumberKind.F64,
            f64_val: f,
        };
    }

    /// Creates a borrowed string `Value` (does not free `s` on `deinit`).
    pub static fn fromStr(s: []const u8): Value {
        return Value{
            kind_val: ValueKind.String,
            str_type: StringType.Normal,
            str_val: s,
            str_owned: false,
        };
    }

    /// Creates an owned string `Value` by duplicating `s` with `alloc`.
    pub static fn fromStrOwned(alloc: std.mem.Allocator, s: []const u8): Value! {
        const copy = unsafe { alloc.dupe(u8, s) }?;
        return Value{
            kind_val: ValueKind.String,
            str_type: StringType.Normal,
            str_val: copy,
            str_owned: true,
        };
    }

    /// Creates an owned string `Value` taking ownership of an already-allocated `buf`.
    pub static fn fromStrTake(buf: []u8): Value {
        return Value{
            kind_val: ValueKind.String,
            str_type: StringType.Normal,
            str_val: buf,
            str_owned: true,
        };
    }

    /// Creates a borrowed auto-escape-exempt (`safe`) string `Value`.
    pub static fn fromSafeStr(s: []const u8): Value {
        return Value{
            kind_val: ValueKind.String,
            str_type: StringType.Safe,
            str_val: s,
            str_owned: false,
        };
    }

    /// Creates an owned `safe` string `Value` by duplicating `s` with `alloc`.
    pub static fn fromSafeStrOwned(alloc: std.mem.Allocator, s: []const u8): Value! {
        const copy = unsafe { alloc.dupe(u8, s) }?;
        return Value{
            kind_val: ValueKind.String,
            str_type: StringType.Safe,
            str_val: copy,
            str_owned: true,
        };
    }

    /// Creates an owned `safe` string `Value` taking ownership of `buf`.
    pub static fn fromSafeStrTake(buf: []u8): Value {
        return Value{
            kind_val: ValueKind.String,
            str_type: StringType.Safe,
            str_val: buf,
            str_owned: true,
        };
    }

    /// Creates a borrowed bytes `Value`.
    pub static fn fromBytes(b: []const u8): Value {
        return Value{
            kind_val: ValueKind.Bytes,
            str_val: b,
            str_owned: false,
        };
    }

    /// Creates an owned bytes `Value` by duplicating `b`.
    pub static fn fromBytesOwned(alloc: std.mem.Allocator, b: []const u8): Value! {
        const copy = unsafe { alloc.dupe(u8, b) }?;
        return Value{
            kind_val: ValueKind.Bytes,
            str_val: copy,
            str_owned: true,
        };
    }

    /// Creates a sequence `Value` taking ownership of `seq`.
    pub static fn fromSeqPtr(seq: *SeqData!): Value {
        return Value{
            kind_val: ValueKind.Seq,
            seq_ptr: seq,
        };
    }

    /// Creates an empty sequence `Value`.
    pub static fn emptySeq(alloc: std.mem.Allocator): Value! {
        const seq = SeqData.create(alloc)?;
        return Value.fromSeqPtr(seq);
    }

    /// Creates a map `Value` taking ownership of `map`.
    pub static fn fromMapPtr(map: *MapData!): Value {
        return Value{
            kind_val: ValueKind.Map,
            map_ptr: map,
        };
    }

    /// Creates an empty map `Value`.
    pub static fn emptyMap(alloc: std.mem.Allocator): Value! {
        const map = MapData.create(alloc)?;
        return Value.fromMapPtr(map);
    }

    /// Creates an empty kwargs `Value`.
    pub static fn emptyKwargs(alloc: std.mem.Allocator): Value! {
        const map = MapData.createKwargs(alloc)?;
        return Value.fromMapPtr(map);
    }

    /// Creates a dynamic object handle `Value`.
    pub static fn fromObject(okind: ObjectKind, oid: usize): Value {
        return Value{
            kind_val: ValueKind.Object,
            obj_kind: okind,
            obj_id: oid,
        };
    }

    // --- Kind & Type Predicates ---

    pub fn kind(): ValueKind {
        return _.kind_val;
    }

    pub fn kindName(): []const u8 {
        if (_.kind_val == ValueKind.Object) {
            return ObjectKind.name(_.obj_kind);
        }
        return ValueKind.name(_.kind_val);
    }

    pub fn isUndefined(): bool {
        return _.kind_val == ValueKind.Undefined;
    }

    pub fn isSilentUndefined(): bool {
        return _.kind_val == ValueKind.Undefined && _.undef_type == UndefinedType.Silent;
    }

    pub fn isNone(): bool {
        return _.kind_val == ValueKind.None;
    }

    pub fn isBool(): bool {
        return _.kind_val == ValueKind.Bool;
    }

    pub fn isNumber(): bool {
        return _.kind_val == ValueKind.Number;
    }

    pub fn isInteger(): bool {
        return _.kind_val == ValueKind.Number &&
            (_.num_kind == NumberKind.I64 || _.num_kind == NumberKind.U64);
    }

    pub fn isFloat(): bool {
        return _.kind_val == ValueKind.Number && _.num_kind == NumberKind.F64;
    }

    pub fn isString(): bool {
        return _.kind_val == ValueKind.String;
    }

    pub fn isSafe(): bool {
        return _.kind_val == ValueKind.String && _.str_type == StringType.Safe;
    }

    pub fn isBytes(): bool {
        return _.kind_val == ValueKind.Bytes;
    }

    pub fn isSeq(): bool {
        return _.kind_val == ValueKind.Seq;
    }

    pub fn isMap(): bool {
        return _.kind_val == ValueKind.Map;
    }

    pub fn isKwargs(): bool {
        if (_.kind_val != ValueKind.Map || _.map_ptr == null) return false;
        unsafe {
            return _.map_ptr.?.is_kwargs;
        }
    }

    pub fn isObject(): bool {
        return _.kind_val == ValueKind.Object;
    }

    /// Returns `true` if this value is truthy according to Jinja2/MiniJinja semantics.
    pub fn isTrue(): bool {
        switch (_.kind_val) {
            .Undefined, .None => return false,
            .Bool => return _.bool_val,
            .Number => {
                switch (_.num_kind) {
                    .I64 => return _.i64_val != 0,
                    .U64 => return _.u64_val != 0,
                    .F64 => return _.f64_val != 0.0 && !std.math.isNan(_.f64_val),
                }
            },
            .String, .Bytes => return _.str_val.len > 0,
            .Seq => {
                if (_.seq_ptr == null) return false;
                unsafe {
                    return _.seq_ptr.?.items.items.len > 0;
                }
            },
            .Map => {
                if (_.map_ptr == null) return false;
                unsafe {
                    return _.map_ptr.?.entries.items.len > 0;
                }
            },
            .Object => return true,
        }
    }

    /// Returns the length of a string (UTF-8 chars), bytes, sequence, or map, or `null`.
    pub fn len(): usize? {
        switch (_.kind_val) {
            .String => return countUtf8Chars(_.str_val),
            .Bytes => return _.str_val.len,
            .Seq => {
                if (_.seq_ptr == null) return 0;
                unsafe {
                    return _.seq_ptr.?.items.items.len;
                }
            },
            .Map => {
                if (_.map_ptr == null) return 0;
                unsafe {
                    return _.map_ptr.?.entries.items.len;
                }
            },
            else => return null,
        }
    }

    // --- Extractors ---

    pub fn asBool(): bool? {
        if (_.kind_val == ValueKind.Bool) return _.bool_val;
        return null;
    }

    pub fn asI64(): i64? {
        if (_.kind_val != ValueKind.Number) return null;
        switch (_.num_kind) {
            .I64 => return _.i64_val,
            .U64 => {
                if (_.u64_val <= 9223372036854775807) return _.u64_val as i64;
                return null;
            },
            .F64 => return null,
        }
    }

    pub fn asU64(): u64? {
        if (_.kind_val != ValueKind.Number) return null;
        switch (_.num_kind) {
            .I64 => {
                if (_.i64_val >= 0) return _.i64_val as u64;
                return null;
            },
            .U64 => return _.u64_val,
            .F64 => return null,
        }
    }

    pub fn asUsize(): usize? {
        if (v := _.asU64()) return usize(v);
        return null;
    }

    pub fn asF64(): f64? {
        if (_.kind_val != ValueKind.Number) return null;
        switch (_.num_kind) {
            .I64 => return @floatFromInt(_.i64_val),
            .U64 => return @floatFromInt(_.u64_val),
            .F64 => return _.f64_val,
        }
    }

    pub fn asStr(): ([]const u8)? {
        if (_.kind_val == ValueKind.String) return _.str_val;
        return null;
    }

    pub fn asBytes(): ([]const u8)? {
        if (_.kind_val == ValueKind.Bytes) return _.str_val;
        if (_.kind_val == ValueKind.String) return _.str_val;
        return null;
    }

    pub fn asSeqSlice(): ([]const Value)? {
        if (_.kind_val != ValueKind.Seq || _.seq_ptr == null) return null;
        unsafe {
            return _.seq_ptr.?.items.items;
        }
    }

    pub fn asMapEntries(): ([]const MapEntry)? {
        if (_.kind_val != ValueKind.Map || _.map_ptr == null) return null;
        unsafe {
            return _.map_ptr.?.entries.items;
        }
    }

    /// Basic structural equality used for map keys and value comparison.
    pub fn basicEql(other: Value): bool {
        if (_.kind_val == ValueKind.Undefined && other.kind_val == ValueKind.Undefined) return true;
        if (_.kind_val == ValueKind.None && other.kind_val == ValueKind.None) return true;
        if (_.kind_val == ValueKind.Bool && other.kind_val == ValueKind.Bool) {
            return _.bool_val == other.bool_val;
        }
        if (_.kind_val == ValueKind.Number && other.kind_val == ValueKind.Number) {
            if (_.num_kind == NumberKind.F64 || other.num_kind == NumberKind.F64) {
                const a = _.asF64() ?? return false;
                const b = other.asF64() ?? return false;
                return a == b;
            }
            if (ai := _.asI64()) {
                if (bi := other.asI64()) return ai == bi;
            }
            if (au := _.asU64()) {
                if (bu := other.asU64()) return au == bu;
            }
            return false;
        }
        if (_.kind_val == ValueKind.String && other.kind_val == ValueKind.String) {
            return bytesEq(_.str_val, other.str_val);
        }
        if (_.kind_val == ValueKind.Bytes && other.kind_val == ValueKind.Bytes) {
            return bytesEq(_.str_val, other.str_val);
        }
        if (_.kind_val == ValueKind.Seq && other.kind_val == ValueKind.Seq) {
            const sa = _.asSeqSlice() ?? return false;
            const sb = other.asSeqSlice() ?? return false;
            if (sa.len != sb.len) return false;
            let i: usize = 0;
            while (i < sa.len) : (i += 1) {
                if (!sa[i].basicEql(sb[i])) return false;
            }
            return true;
        }
        if (_.kind_val == ValueKind.Map && other.kind_val == ValueKind.Map) {
            const ma = _.asMapEntries() ?? return false;
            const mb = other.asMapEntries() ?? return false;
            if (ma.len != mb.len) return false;
            let i: usize = 0;
            while (i < ma.len) : (i += 1) {
                let found = false;
                let j: usize = 0;
                while (j < mb.len) : (j += 1) {
                    if (ma[i].key.basicEql(mb[j].key)) {
                        if (!ma[i].val.basicEql(mb[j].val)) return false;
                        found = true;
                        break;
                    }
                }
                if (!found) return false;
            }
            return true;
        }
        if (_.kind_val == ValueKind.Object && other.kind_val == ValueKind.Object) {
            return _.obj_kind == other.obj_kind && _.obj_id == other.obj_id;
        }
        return false;
    }

    /// Deep-clones this `Value`, allocating fresh owned copies of strings, sequences, and maps.
    pub fn clone(alloc: std.mem.Allocator): Value! {
        switch (_.kind_val) {
            .Undefined, .None, .Bool, .Number, .Object => return Value{
                kind_val: _.kind_val,
                num_kind: _.num_kind,
                str_type: _.str_type,
                undef_type: _.undef_type,
                bool_val: _.bool_val,
                i64_val: _.i64_val,
                u64_val: _.u64_val,
                f64_val: _.f64_val,
                obj_kind: _.obj_kind,
                obj_id: _.obj_id,
            },
            .String => {
                if (_.str_type == StringType.Safe) {
                    return Value.fromSafeStrOwned(alloc, _.str_val);
                }
                return Value.fromStrOwned(alloc, _.str_val);
            },
            .Bytes => return Value.fromBytesOwned(alloc, _.str_val),
            .Seq => {
                const new_seq = SeqData.create(alloc)?;
                errdefer {
                    unsafe {
                        new_seq.deinit(alloc);
                        unsafe { alloc.destroy(new_seq); }
                    }
                }
                if (items := _.asSeqSlice()) {
                    let i: usize = 0;
                    while (i < items.len) : (i += 1) {
                        const cloned_item = items[i].clone(alloc)?;
                        unsafe {
                            new_seq.push(alloc, cloned_item)?;
                        }
                    }
                }
                return Value.fromSeqPtr(new_seq);
            },
            .Map => {
                let is_kw = false;
                if (_.map_ptr != null) {
                    unsafe {
                        is_kw = _.map_ptr.?.is_kwargs;
                    }
                }
                const new_map = if (is_kw) MapData.createKwargs(alloc)? else MapData.create(alloc)?;
                errdefer {
                    unsafe {
                        new_map.deinit(alloc);
                        unsafe { alloc.destroy(new_map); }
                    }
                }
                if (entries := _.asMapEntries()) {
                    let i: usize = 0;
                    while (i < entries.len) : (i += 1) {
                        const ck = entries[i].key.clone(alloc)?;
                        const cv = entries[i].val.clone(alloc)?;
                        unsafe {
                            new_map.entries.push(MapEntry{ key: ck, val: cv })?;
                        }
                    }
                }
                return Value.fromMapPtr(new_map);
            },
        }
    }

    /// Frees heap memory owned by this `Value`. Safe to call multiple times (idempotent).
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        switch (_.kind_val) {
            .String, .Bytes => {
                if (_.str_owned && _.str_val.len > 0) {
                    unsafe { alloc.free(_.str_val); }
                }
                _.str_val = "";
                _.str_owned = false;
            },
            .Seq => {
                if (_.seq_ptr != null) {
                    unsafe {
                        const ptr = _.seq_ptr.?;
                        ptr.deinit(alloc);
                        unsafe { alloc.destroy(ptr); }
                    }
                    _.seq_ptr = null;
                }
            },
            .Map => {
                if (_.map_ptr != null) {
                    unsafe {
                        const ptr = _.map_ptr.?;
                        ptr.deinit(alloc);
                        unsafe { alloc.destroy(ptr); }
                    }
                    _.map_ptr = null;
                }
            },
            else => {},
        }
        _.kind_val = ValueKind.Undefined;
    }

    /// Returns a `MjError` when an invalid key type is used in a map.
    pub static fn nonKeyError(): MjError {
        return MjError.new(ErrorKind.NonKey, "value cannot be used as a map key");
    }

    /// Returns `true` if this value is valid as a map key (string, number, bool, none).
    pub fn isValidMapKey(): bool {
        switch (_.kind_val) {
            .String, .Number, .Bool, .None => return true,
            else => return false,
        }
    }
}
