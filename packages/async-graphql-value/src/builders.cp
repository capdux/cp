// Fluent builders & serde-equivalent Seq/Tuple/Map/Struct/Variant serializers & visitors.
// Mirrors crates.io/async-graphql-value serializer.rs, deserializer.rs, and macros.rs.
const std = @import("std");
import { ManagedVec } from "cap:col";

import { Name, Number } from "./name.cp";
import { ConstValue, ConstValueKind, ConstObjectEntry } from "./const_value.cp";
import { Value, ValueKind, ValueObjectEntry } from "./value.cp";

/// Sequence serializer building a `ConstValue.List` (mirrors serde SerializeSeq).
pub struct SerializeSeq {
    alloc: std.mem.Allocator,
    items: std.ArrayListUnmanaged(ConstValue),

    pub static fn init(alloc: std.mem.Allocator): SerializeSeq {
        return SerializeSeq { alloc: alloc, items: .empty };
    }

    pub static fn initCapacity(alloc: std.mem.Allocator, cap: usize): !SerializeSeq {
        let items = ManagedVec<ConstValue>.init(alloc);
        try items.reserve(cap);
        return SerializeSeq { alloc: alloc, items: items };
    }

    pub fn deinit(*_) {
        for (*item of _.items.items) item.deinit(_.alloc);
        _.items.deinit(_.alloc);
    }

    pub fn serializeElement(*_, val: ConstValue): !void {
        try _.items.append(_.alloc, val);
    }

    pub fn pushNull(*_): !void { try _.serializeElement(ConstValue.nullValue()); }
    pub fn pushBool(*_, v: bool): !void { try _.serializeElement(ConstValue.fromBool(v)); }
    pub fn pushI64(*_, v: i64): !void { try _.serializeElement(ConstValue.fromI64(v)); }
    pub fn pushU64(*_, v: u64): !void { try _.serializeElement(ConstValue.fromU64(v)); }
    pub fn pushF64(*_, v: f64): !void { try _.serializeElement(ConstValue.fromF64(v)); }
    pub fn pushStr(*_, s: []const u8): !void { try _.serializeElement(try ConstValue.fromStr(_.alloc, s)); }
    pub fn pushEnum(*_, name: []const u8): !void { try _.serializeElement(try ConstValue.fromEnum(_.alloc, name)); }

    pub fn end(*_): ConstValue {
        let v = ConstValue.emptyList();
        v.list_val = _.items;
        _.items = .empty;
        return v;
    }
}

/// Tuple variant serializer producing `{ <variant>: [ ... ] }` (mirrors serde SerializeTupleVariant).
pub struct SerializeTupleVariant {
    alloc: std.mem.Allocator,
    variant: Name,
    items: std.ArrayListUnmanaged(ConstValue),

    pub static fn init(alloc: std.mem.Allocator, variant_name: []const u8): !SerializeTupleVariant {
        return SerializeTupleVariant {
            alloc: alloc,
            variant: try Name.init(alloc, variant_name),
            items: .empty,
        };
    }

    pub fn deinit(*_) {
        _.variant.deinit(_.alloc);
        for (*item of _.items.items) item.deinit(_.alloc);
        _.items.deinit(_.alloc);
    }

    pub fn serializeField(*_, val: ConstValue): !void {
        try _.items.append(_.alloc, val);
    }

    pub fn end(*_): !ConstValue {
        let list = ConstValue.emptyList();
        list.list_val = _.items;
        _.items = .empty;
        let obj = ConstValue.emptyObject();
        errdefer {
            list.deinit(_.alloc);
            obj.deinit(_.alloc);
        }
        try obj.obj_val.append(_.alloc, ConstObjectEntry { key: _.variant, value: list });
        _.variant = Name.borrowed("");
        return obj;
    }
}

/// Map serializer building a `ConstValue.Object` (mirrors serde SerializeMap).
pub struct SerializeMap {
    alloc: std.mem.Allocator,
    entries: std.ArrayListUnmanaged(ConstObjectEntry),
    pending_key: Name?,

    pub static fn init(alloc: std.mem.Allocator): SerializeMap {
        return SerializeMap { alloc: alloc, entries: .empty, pending_key: null };
    }

    pub fn deinit(*_) {
        if (k := _.pending_key) {
            let mut_k = k;
            mut_k.deinit(_.alloc);
            _.pending_key = null;
        }
        for (*e of _.entries.items) e.deinit(_.alloc);
        _.entries.deinit(_.alloc);
    }

    pub fn serializeKey(*_, key_str: []const u8): !void {
        if (k := _.pending_key) {
            let mut_k = k;
            mut_k.deinit(_.alloc);
        }
        _.pending_key = try Name.init(_.alloc, key_str);
    }

    pub fn serializeValue(*_, val: ConstValue): !void {
        const k = _.pending_key orelse return error.MissingMapKey;
        _.pending_key = null;
        for (*e of _.entries.items) {
            if (e.key.eql(k)) {
                let mut_k = k;
                mut_k.deinit(_.alloc);
                e.value.deinit(_.alloc);
                e.value = val;
                return;
            }
        }
        try _.entries.append(_.alloc, ConstObjectEntry { key: k, value: val });
    }

    pub fn serializeEntry(*_, key_str: []const u8, val: ConstValue): !void {
        try _.serializeKey(key_str);
        try _.serializeValue(val);
    }

    pub fn end(*_): ConstValue {
        if (k := _.pending_key) {
            let mut_k = k;
            mut_k.deinit(_.alloc);
            _.pending_key = null;
        }
        let obj = ConstValue.emptyObject();
        obj.obj_val = _.entries;
        _.entries = .empty;
        return obj;
    }
}

/// Struct serializer building a `ConstValue.Object` (mirrors serde SerializeStruct).
pub struct SerializeStruct {
    alloc: std.mem.Allocator,
    entries: std.ArrayListUnmanaged(ConstObjectEntry),

    pub static fn init(alloc: std.mem.Allocator): SerializeStruct {
        return SerializeStruct { alloc: alloc, entries: .empty };
    }

    pub fn deinit(*_) {
        for (*e of _.entries.items) e.deinit(_.alloc);
        _.entries.deinit(_.alloc);
    }

    pub fn serializeField(*_, key_str: []const u8, val: ConstValue): !void {
        for (*e of _.entries.items) {
            if (e.key.eqlStr(key_str)) {
                e.value.deinit(_.alloc);
                e.value = val;
                return;
            }
        }
        const k = try Name.init(_.alloc, key_str);
        try _.entries.append(_.alloc, ConstObjectEntry { key: k, value: val });
    }

    pub fn fieldNull(*_, k: []const u8): !void { try _.serializeField(k, ConstValue.nullValue()); }
    pub fn fieldBool(*_, k: []const u8, v: bool): !void { try _.serializeField(k, ConstValue.fromBool(v)); }
    pub fn fieldI64(*_, k: []const u8, v: i64): !void { try _.serializeField(k, ConstValue.fromI64(v)); }
    pub fn fieldU64(*_, k: []const u8, v: u64): !void { try _.serializeField(k, ConstValue.fromU64(v)); }
    pub fn fieldF64(*_, k: []const u8, v: f64): !void { try _.serializeField(k, ConstValue.fromF64(v)); }
    pub fn fieldStr(*_, k: []const u8, s: []const u8): !void { try _.serializeField(k, try ConstValue.fromStr(_.alloc, s)); }
    pub fn fieldEnum(*_, k: []const u8, e: []const u8): !void { try _.serializeField(k, try ConstValue.fromEnum(_.alloc, e)); }

    pub fn end(*_): ConstValue {
        let obj = ConstValue.emptyObject();
        obj.obj_val = _.entries;
        _.entries = .empty;
        return obj;
    }
}

/// Struct variant serializer producing `{ <variant>: { ... } }` (mirrors serde SerializeStructVariant).
pub struct SerializeStructVariant {
    alloc: std.mem.Allocator,
    variant: Name,
    fields: SerializeStruct,

    pub static fn init(alloc: std.mem.Allocator, variant_name: []const u8): !SerializeStructVariant {
        return SerializeStructVariant {
            alloc: alloc,
            variant: try Name.init(alloc, variant_name),
            fields: SerializeStruct.init(alloc),
        };
    }

    pub fn deinit(*_) {
        _.variant.deinit(_.alloc);
        _.fields.deinit();
    }

    pub fn serializeField(*_, key_str: []const u8, val: ConstValue): !void {
        try _.fields.serializeField(key_str, val);
    }

    pub fn end(*_): !ConstValue {
        let inner = _.fields.end();
        let obj = ConstValue.emptyObject();
        errdefer {
            inner.deinit(_.alloc);
            obj.deinit(_.alloc);
        }
        try obj.obj_val.append(_.alloc, ConstObjectEntry { key: _.variant, value: inner });
        _.variant = Name.borrowed("");
        return obj;
    }
}

/// Fluent builder for `Value` objects (with variables), mirroring the `value!({ ... })` macro.
pub struct ValueObjectBuilder {
    alloc: std.mem.Allocator,
    entries: std.ArrayListUnmanaged(ValueObjectEntry),

    pub static fn init(alloc: std.mem.Allocator): ValueObjectBuilder {
        return ValueObjectBuilder { alloc: alloc, entries: .empty };
    }

    pub fn deinit(*_) {
        for (*e of _.entries.items) e.deinit(_.alloc);
        _.entries.deinit(_.alloc);
    }

    pub fn field(*_, key_str: []const u8, val: Value): !void {
        const k = try Name.init(_.alloc, key_str);
        try _.entries.append(_.alloc, ValueObjectEntry { key: k, value: val });
    }

    pub fn fieldVar(*_, key_str: []const u8, var_name: []const u8): !void {
        try _.field(key_str, try Value.fromVariable(_.alloc, var_name));
    }

    pub fn fieldNull(*_, key_str: []const u8): !void { try _.field(key_str, Value.nullValue()); }
    pub fn fieldBool(*_, key_str: []const u8, v: bool): !void { try _.field(key_str, Value.fromBool(v)); }
    pub fn fieldI64(*_, key_str: []const u8, v: i64): !void { try _.field(key_str, Value.fromI64(v)); }
    pub fn fieldF64(*_, key_str: []const u8, v: f64): !void { try _.field(key_str, Value.fromF64(v)); }
    pub fn fieldStr(*_, key_str: []const u8, s: []const u8): !void { try _.field(key_str, try Value.fromStr(_.alloc, s)); }
    pub fn fieldEnum(*_, key_str: []const u8, e: []const u8): !void { try _.field(key_str, try Value.fromEnum(_.alloc, e)); }

    pub fn build(*_): Value {
        let obj = Value.emptyObject();
        obj.obj_val = _.entries;
        _.entries = .empty;
        return obj;
    }
}

/// Sequence cursor over a `ConstValue.List` (mirrors serde SeqAccess).
pub struct SeqAccess {
    items: []const ConstValue,
    idx: usize,

    pub static fn init(val: *const ConstValue): !SeqAccess {
        if (val.kind != ConstValueKind.List) return error.ExpectedList;
        return SeqAccess { items: val.list_val.items, idx: 0 };
    }

    pub fn remaining(): usize {
        if (_.idx >= _.items.len) return 0;
        return _.items.len - _.idx;
    }

    pub fn nextElement(*_): (*const ConstValue)? {
        if (_.idx >= _.items.len) return null;
        const item = &_.items[_.idx];
        _.idx += 1;
        return item;
    }
}

/// Key-value cursor over a `ConstValue.Object` (mirrors serde MapAccess).
pub struct MapAccess {
    entries: []const ConstObjectEntry,
    idx: usize,

    pub static fn init(val: *const ConstValue): !MapAccess {
        if (val.kind != ConstValueKind.Object) return error.ExpectedObject;
        return MapAccess { entries: val.obj_val.items, idx: 0 };
    }

    pub fn remaining(): usize {
        if (_.idx >= _.entries.len) return 0;
        return _.entries.len - _.idx;
    }

    pub fn nextEntry(*_): (*const ConstObjectEntry)? {
        if (_.idx >= _.entries.len) return null;
        const entry = &_.entries[_.idx];
        _.idx += 1;
        return entry;
    }
}

/// Extract an enum variant name and optional payload from a `ConstValue` (mirrors serde EnumAccess).
pub struct EnumVariantView {
    variant: []const u8,
    payload: (*const ConstValue)?,

    pub static fn fromConstValue(val: *const ConstValue): !EnumVariantView {
        if (val.kind == ConstValueKind.String) {
            return EnumVariantView { variant: val.str_val, payload: null };
        }
        if (val.kind == ConstValueKind.Enum) {
            return EnumVariantView { variant: val.enum_val.asStr(), payload: null };
        }
        if (val.kind == ConstValueKind.Object) {
            if (val.obj_val.items.len != 1) return error.ExpectedSingleVariantObject;
            return EnumVariantView {
                variant: val.obj_val.items[0].key.asStr(),
                payload: &val.obj_val.items[0].value,
            };
        }
        return error.ExpectedEnumVariant;
    }
}

/// Merge two `ConstValue.Object` instances into a new object (right-hand side overrides matching keys).
pub fn mergeObjects(alloc: std.mem.Allocator, base: *const ConstValue, overlay: *const ConstValue): !ConstValue {
    if (base.kind != ConstValueKind.Object || overlay.kind != ConstValueKind.Object) {
        return error.ExpectedObject;
    }
    let out = try base.clone(alloc);
    errdefer out.deinit(alloc);
    let i: usize = 0;
    while (i < overlay.obj_val.items.len) {
        try out.objectInsert(alloc, overlay.obj_val.items[i].key.asStr(), try overlay.obj_val.items[i].value.clone(alloc));
        i += 1;
    }
    return out;
}

/// Recursively collect all `$variable` names referenced inside a `Value`.
pub fn collectVariableNames(alloc: std.mem.Allocator, val: *const Value, out: *std.ArrayListUnmanaged([]const u8)): !void {
    switch (val.kind) {
        ValueKind.Variable => {
            const name = val.var_name.asStr();
            for (existing of out.items) {
                if (std.mem.eql(u8, existing, name)) return;
            }
            try out.append(alloc, name);
        },
        ValueKind.List => {
            let i: usize = 0;
            while (i < val.list_val.items.len) {
                try collectVariableNames(alloc, &val.list_val.items[i], out);
                i += 1;
            }
        },
        ValueKind.Object => {
            let i: usize = 0;
            while (i < val.obj_val.items.len) {
                try collectVariableNames(alloc, &val.obj_val.items[i].value, out);
                i += 1;
            }
        },
        else => {},
    }
}
