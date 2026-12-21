const std = @import("std");
import {
    SerovalConstant, ObjectFlag, WellKnownSymbol, ErrorKind,
    TypedArrayTag, BigIntTypedArrayTag, TemporalKind,
} from "./constants.cp";
import { SerovalError } from "./errors.cp";

pub const NO_VAL: usize = 0xFFFFFFFFFFFFFFFF;

pub enum ValueKind: u8 {
    Constant,
    Number,
    String,
    BigInt,
    Date,
    RegExp,
    Array,
    Object,
    Set,
    Map,
    Error,
    AggregateError,
    ArrayBuffer,
    TypedArray,
    BigIntTypedArray,
    DataView,
    WKSymbol,
    Boxed,
    Reference,
    Promise,
    Sequence,
    Stream,
    Temporal,
    OpaqueReference,
    Custom,
}

pub struct PropEntry {
    pub key: []u8,
    pub value_id: usize,
}

pub struct MapPair {
    pub key_id: usize,
    pub value_id: usize,
}

pub struct SerovalValue {
    pub kind: ValueKind = ValueKind.Constant,
    pub constant: SerovalConstant = SerovalConstant.Undefined,
    pub num_val: f64 = 0.0,
    pub str_val: []const u8 = "",
    pub str_val2: []const u8 = "",
    pub owned_str: bool = false,
    pub owned_str2: bool = false,
    pub bytes: []const u8 = "",
    pub owned_bytes: bool = false,
    pub items: std.ArrayList(usize) = .empty,
    pub props: std.ArrayList(PropEntry) = .empty,
    pub map_entries: std.ArrayList(MapPair) = .empty,
    pub object_flag: ObjectFlag = ObjectFlag.None,
    pub null_proto: bool = false,
    pub error_kind: ErrorKind = ErrorKind.Error,
    pub typed_array_tag: TypedArrayTag = TypedArrayTag.Uint8Array,
    pub bigint_typed_array_tag: BigIntTypedArrayTag = BigIntTypedArrayTag.BigInt64Array,
    pub temporal_kind: TemporalKind = TemporalKind.Instant,
    pub symbol_tag: WellKnownSymbol = WellKnownSymbol.Iterator,
    pub byte_offset: usize = 0,
    pub byte_length: usize = 0,
    pub inner_id: usize = NO_VAL,
    pub resolved: bool = true,
    pub is_live_stream: bool = false,
    pub stream_closed: bool = false,
    pub stream_errored: bool = false,
    pub stream_error_id: usize = NO_VAL,
    pub custom_tag: []const u8 = "",
    pub owned_tag: bool = false,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.owned_str && _.str_val.len > 0) unsafe { allocator.free(_.str_val); }
        if (_.owned_str2 && _.str_val2.len > 0) unsafe { allocator.free(_.str_val2); }
        if (_.owned_bytes && _.bytes.len > 0) unsafe { allocator.free(_.bytes); }
        if (_.owned_tag && _.custom_tag.len > 0) unsafe { allocator.free(_.custom_tag); }
        _.items.deinit(allocator);
        let i: usize = 0;
        while (i < _.props.items.len) : (i += 1) {
            unsafe { allocator.free(_.props.items[i].key); }
        }
        _.props.deinit(allocator);
        _.map_entries.deinit(allocator);
    }
}

pub struct ValuePool {
    pub values: std.ArrayList(SerovalValue) = .empty,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.values.items.len) : (i += 1) {
            _.values.items[i].deinit(allocator);
        }
        _.values.deinit(allocator);
    }

    pub fn get(id: usize): *const SerovalValue {
        const slice = _.values.items;
        return &slice[id];
    }

    pub fn getMut(*_, id: usize): *SerovalValue {
        const slice = _.values.items;
        return &slice[id];
    }

    pub fn len(): usize {
        return _.values.items.len;
    }

    pub fn addConstant(*_, allocator: std.mem.Allocator, c: SerovalConstant): !usize {
        const id = _.values.items.len;
        try _.values.append(allocator, SerovalValue{ kind: ValueKind.Constant, constant: c });
        return id;
    }

    pub fn addNull(*_, allocator: std.mem.Allocator): !usize {
        return try _.addConstant(allocator, SerovalConstant.Null);
    }

    pub fn addUndefined(*_, allocator: std.mem.Allocator): !usize {
        return try _.addConstant(allocator, SerovalConstant.Undefined);
    }

    pub fn addBool(*_, allocator: std.mem.Allocator, b: bool): !usize {
        return try _.addConstant(allocator, if (b) SerovalConstant.True else SerovalConstant.False);
    }

    pub fn addNumber(*_, allocator: std.mem.Allocator, n: f64): !usize {
        if (std.math.isNan(n)) return try _.addConstant(allocator, SerovalConstant.NaN);
        if (std.math.isPositiveInf(n)) return try _.addConstant(allocator, SerovalConstant.Infinity);
        if (std.math.isNegativeInf(n)) return try _.addConstant(allocator, SerovalConstant.NegativeInfinity);
        if (n == 0.0) {
            const bits: u64 = @bitCast(n);
            if ((bits >> 63) != 0) return try _.addConstant(allocator, SerovalConstant.NegativeZero);
        }
        const id = _.values.items.len;
        try _.values.append(allocator, SerovalValue{ kind: ValueKind.Number, num_val: n });
        return id;
    }

    pub fn addString(*_, allocator: std.mem.Allocator, s: []const u8): !usize {
        const id = _.values.items.len;
        const dup = if (s.len > 0) try unsafe { allocator.dupe(u8, s) } else &.{};
        try _.values.append(allocator, SerovalValue{
            kind: ValueKind.String,
            str_val: dup,
            owned_str: s.len > 0,
        });
        return id;
    }

    pub fn addBigInt(*_, allocator: std.mem.Allocator, decimal_str: []const u8): !usize {
        const id = _.values.items.len;
        const dup = if (decimal_str.len > 0) try unsafe { allocator.dupe(u8, decimal_str) } else &.{};
        try _.values.append(allocator, SerovalValue{
            kind: ValueKind.BigInt,
            str_val: dup,
            owned_str: decimal_str.len > 0,
        });
        return id;
    }

    pub fn addDate(*_, allocator: std.mem.Allocator, iso_or_empty: []const u8): !usize {
        const id = _.values.items.len;
        const dup = if (iso_or_empty.len > 0) try unsafe { allocator.dupe(u8, iso_or_empty) } else &.{};
        try _.values.append(allocator, SerovalValue{
            kind: ValueKind.Date,
            str_val: dup,
            owned_str: iso_or_empty.len > 0,
        });
        return id;
    }

    pub fn addRegExp(*_, allocator: std.mem.Allocator, source: []const u8, flags: []const u8): !usize {
        const id = _.values.items.len;
        const d1 = if (source.len > 0) try unsafe { allocator.dupe(u8, source) } else &.{};
        const d2 = if (flags.len > 0) try unsafe { allocator.dupe(u8, flags) } else &.{};
        try _.values.append(allocator, SerovalValue{
            kind: ValueKind.RegExp,
            str_val: d1,
            str_val2: d2,
            owned_str: source.len > 0,
            owned_str2: flags.len > 0,
        });
        return id;
    }

    pub fn addArray(*_, allocator: std.mem.Allocator, flag: ObjectFlag): !usize {
        const id = _.values.items.len;
        try _.values.append(allocator, SerovalValue{ kind: ValueKind.Array, object_flag: flag });
        return id;
    }

    pub fn arrayPush(*_, allocator: std.mem.Allocator, arr_id: usize, elem_id: usize): !void {
        try _.values.items[arr_id].items.append(allocator, elem_id);
    }

    pub fn arrayPushHole(*_, allocator: std.mem.Allocator, arr_id: usize): !void {
        try _.values.items[arr_id].items.append(allocator, NO_VAL);
    }

    pub fn addObject(*_, allocator: std.mem.Allocator, null_proto: bool, flag: ObjectFlag): !usize {
        const id = _.values.items.len;
        try _.values.append(allocator, SerovalValue{
            kind: ValueKind.Object,
            null_proto: null_proto,
            object_flag: flag,
        });
        return id;
    }

    pub fn objectSet(*_, allocator: std.mem.Allocator, obj_id: usize, key: []const u8, val_id: usize): !void {
        let props = &_.values.items[obj_id].props;
        let i: usize = 0;
        while (i < props.items.len) : (i += 1) {
            if (std.mem.eql(u8, props.items[i].key, key)) {
                props.items[i].value_id = val_id;
                return;
            }
        }
        try props.append(allocator, PropEntry{
            key: try unsafe { allocator.dupe(u8, key) },
            value_id: val_id,
        });
    }

    pub fn addSet(*_, allocator: std.mem.Allocator): !usize {
        const id = _.values.items.len;
        try _.values.append(allocator, SerovalValue{ kind: ValueKind.Set });
        return id;
    }

    pub fn setAdd(*_, allocator: std.mem.Allocator, set_id: usize, elem_id: usize): !void {
        try _.values.items[set_id].items.append(allocator, elem_id);
    }

    pub fn addMap(*_, allocator: std.mem.Allocator): !usize {
        const id = _.values.items.len;
        try _.values.append(allocator, SerovalValue{ kind: ValueKind.Map });
        return id;
    }

    pub fn mapSet(*_, allocator: std.mem.Allocator, map_id: usize, key_id: usize, val_id: usize): !void {
        try _.values.items[map_id].map_entries.append(allocator, MapPair{ key_id: key_id, value_id: val_id });
    }

    pub fn addError(*_, allocator: std.mem.Allocator, kind: ErrorKind, name: []const u8, message: []const u8): !usize {
        const id = _.values.items.len;
        const dn = if (name.len > 0) try unsafe { allocator.dupe(u8, name) } else &.{};
        const dm = if (message.len > 0) try unsafe { allocator.dupe(u8, message) } else &.{};
        try _.values.append(allocator, SerovalValue{
            kind: ValueKind.Error,
            error_kind: kind,
            str_val: dn,
            str_val2: dm,
            owned_str: name.len > 0,
            owned_str2: message.len > 0,
        });
        return id;
    }

    pub fn addAggregateError(*_, allocator: std.mem.Allocator, name: []const u8, message: []const u8): !usize {
        const id = _.values.items.len;
        const dn = if (name.len > 0) try unsafe { allocator.dupe(u8, name) } else &.{};
        const dm = if (message.len > 0) try unsafe { allocator.dupe(u8, message) } else &.{};
        try _.values.append(allocator, SerovalValue{
            kind: ValueKind.AggregateError,
            error_kind: ErrorKind.Error,
            str_val: dn,
            str_val2: dm,
            owned_str: name.len > 0,
            owned_str2: message.len > 0,
        });
        return id;
    }

    pub fn addArrayBuffer(*_, allocator: std.mem.Allocator, data: []const u8): !usize {
        const id = _.values.items.len;
        const db = if (data.len > 0) try unsafe { allocator.dupe(u8, data) } else &.{};
        try _.values.append(allocator, SerovalValue{
            kind: ValueKind.ArrayBuffer,
            bytes: db,
            owned_bytes: data.len > 0,
            byte_length: data.len,
        });
        return id;
    }

    pub fn addTypedArray(*_, allocator: std.mem.Allocator, tag: TypedArrayTag, buf_id: usize, byte_offset: usize, elem_len: usize): !usize {
        const id = _.values.items.len;
        try _.values.append(allocator, SerovalValue{
            kind: ValueKind.TypedArray,
            typed_array_tag: tag,
            inner_id: buf_id,
            byte_offset: byte_offset,
            byte_length: elem_len,
        });
        return id;
    }

    pub fn addBigIntTypedArray(*_, allocator: std.mem.Allocator, tag: BigIntTypedArrayTag, buf_id: usize, byte_offset: usize, elem_len: usize): !usize {
        const id = _.values.items.len;
        try _.values.append(allocator, SerovalValue{
            kind: ValueKind.BigIntTypedArray,
            bigint_typed_array_tag: tag,
            inner_id: buf_id,
            byte_offset: byte_offset,
            byte_length: elem_len,
        });
        return id;
    }

    pub fn addDataView(*_, allocator: std.mem.Allocator, buf_id: usize, byte_offset: usize, byte_length: usize): !usize {
        const id = _.values.items.len;
        try _.values.append(allocator, SerovalValue{
            kind: ValueKind.DataView,
            inner_id: buf_id,
            byte_offset: byte_offset,
            byte_length: byte_length,
        });
        return id;
    }

    pub fn addWKSymbol(*_, allocator: std.mem.Allocator, sym: WellKnownSymbol): !usize {
        const id = _.values.items.len;
        try _.values.append(allocator, SerovalValue{ kind: ValueKind.WKSymbol, symbol_tag: sym });
        return id;
    }

    pub fn addBoxed(*_, allocator: std.mem.Allocator, inner_id: usize): !usize {
        const id = _.values.items.len;
        try _.values.append(allocator, SerovalValue{ kind: ValueKind.Boxed, inner_id: inner_id });
        return id;
    }

    pub fn addReference(*_, allocator: std.mem.Allocator, ref_key: []const u8): !usize {
        const id = _.values.items.len;
        const dk = if (ref_key.len > 0) try unsafe { allocator.dupe(u8, ref_key) } else &.{};
        try _.values.append(allocator, SerovalValue{
            kind: ValueKind.Reference,
            str_val: dk,
            owned_str: ref_key.len > 0,
        });
        return id;
    }

    pub fn addPromise(*_, allocator: std.mem.Allocator, resolved: bool, inner_id: usize): !usize {
        const id = _.values.items.len;
        try _.values.append(allocator, SerovalValue{
            kind: ValueKind.Promise,
            resolved: resolved,
            inner_id: inner_id,
        });
        return id;
    }

    pub fn addSequence(*_, allocator: std.mem.Allocator): !usize {
        const id = _.values.items.len;
        try _.values.append(allocator, SerovalValue{ kind: ValueKind.Sequence });
        return id;
    }

    pub fn addStream(*_, allocator: std.mem.Allocator, is_live: bool): !usize {
        const id = _.values.items.len;
        try _.values.append(allocator, SerovalValue{
            kind: ValueKind.Stream,
            is_live_stream: is_live,
        });
        return id;
    }

    pub fn addTemporal(*_, allocator: std.mem.Allocator, kind: TemporalKind, iso_str: []const u8): !usize {
        const id = _.values.items.len;
        const ds = if (iso_str.len > 0) try unsafe { allocator.dupe(u8, iso_str) } else &.{};
        try _.values.append(allocator, SerovalValue{
            kind: ValueKind.Temporal,
            temporal_kind: kind,
            str_val: ds,
            owned_str: iso_str.len > 0,
        });
        return id;
    }

    pub fn addOpaqueReference(*_, allocator: std.mem.Allocator, key: []const u8): !usize {
        const id = _.values.items.len;
        const dk = if (key.len > 0) try unsafe { allocator.dupe(u8, key) } else &.{};
        try _.values.append(allocator, SerovalValue{
            kind: ValueKind.OpaqueReference,
            str_val: dk,
            owned_str: key.len > 0,
        });
        return id;
    }

    pub fn addCustom(*_, allocator: std.mem.Allocator, tag: []const u8, payload_id: usize): !usize {
        const id = _.values.items.len;
        const dt = if (tag.len > 0) try unsafe { allocator.dupe(u8, tag) } else &.{};
        try _.values.append(allocator, SerovalValue{
            kind: ValueKind.Custom,
            custom_tag: dt,
            owned_tag: tag.len > 0,
            inner_id: payload_id,
        });
        return id;
    }
}

pub struct ReferenceEntry {
    pub key: []u8,
    pub value_id: usize,
}

pub struct ReferenceMap {
    pub entries: std.ArrayList(ReferenceEntry) = .empty,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            unsafe { allocator.free(_.entries.items[i].key); }
        }
        _.entries.deinit(allocator);
    }

    pub fn set(*_, allocator: std.mem.Allocator, key: []const u8, value_id: usize): !void {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            if (std.mem.eql(u8, _.entries.items[i].key, key)) {
                _.entries.items[i].value_id = value_id;
                return;
            }
        }
        try _.entries.append(allocator, ReferenceEntry{
            key: try unsafe { allocator.dupe(u8, key) },
            value_id: value_id,
        });
    }

    pub fn getByKey(key: []const u8): usize? {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            if (std.mem.eql(u8, _.entries.items[i].key, key)) return _.entries.items[i].value_id;
        }
        return null;
    }

    pub fn getKeyForValue(value_id: usize): ([]const u8)? {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            if (_.entries.items[i].value_id == value_id) return _.entries.items[i].key;
        }
        return null;
    }
}

pub struct PluginInfo {
    pub tag: []const u8,
    pub extends_tag: ([]const u8)? = null,
}

pub struct PluginRegistry {
    pub plugins: std.ArrayList(PluginInfo) = .empty,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.plugins.deinit(allocator);
    }

    pub fn register(*_, allocator: std.mem.Allocator, info: PluginInfo): !void {
        if (_.has(info.tag)) return;
        try _.plugins.append(allocator, info);
    }

    pub fn has(tag: []const u8): bool {
        let i: usize = 0;
        while (i < _.plugins.items.len) : (i += 1) {
            if (std.mem.eql(u8, _.plugins.items[i].tag, tag)) return true;
        }
        return false;
    }
}

fn valuesEqualRec(
    pool_a: *const ValuePool,
    id_a: usize,
    pool_b: *const ValuePool,
    id_b: usize,
    depth: usize,
): bool {
    if (depth > 64) return true;
    if (id_a == NO_VAL && id_b == NO_VAL) return true;
    if (id_a == NO_VAL || id_b == NO_VAL) return false;
    const a = pool_a.get(id_a);
    const b = pool_b.get(id_b);
    if (a.kind != b.kind) return false;

    if (a.kind == ValueKind.Constant) return a.constant == b.constant;
    if (a.kind == ValueKind.Number) return a.num_val == b.num_val;
    if (a.kind == ValueKind.String || a.kind == ValueKind.BigInt ||
        a.kind == ValueKind.Date || a.kind == ValueKind.Reference ||
        a.kind == ValueKind.OpaqueReference) {
        return std.mem.eql(u8, a.str_val, b.str_val);
    }
    if (a.kind == ValueKind.RegExp) {
        return std.mem.eql(u8, a.str_val, b.str_val) && std.mem.eql(u8, a.str_val2, b.str_val2);
    }
    if (a.kind == ValueKind.WKSymbol) return a.symbol_tag == b.symbol_tag;
    if (a.kind == ValueKind.Temporal) {
        return a.temporal_kind == b.temporal_kind && std.mem.eql(u8, a.str_val, b.str_val);
    }
    if (a.kind == ValueKind.ArrayBuffer) return std.mem.eql(u8, a.bytes, b.bytes);
    if (a.kind == ValueKind.TypedArray) {
        return a.typed_array_tag == b.typed_array_tag &&
            a.byte_offset == b.byte_offset &&
            a.byte_length == b.byte_length &&
            valuesEqualRec(pool_a, a.inner_id, pool_b, b.inner_id, depth + 1);
    }
    if (a.kind == ValueKind.BigIntTypedArray) {
        return a.bigint_typed_array_tag == b.bigint_typed_array_tag &&
            a.byte_offset == b.byte_offset &&
            a.byte_length == b.byte_length &&
            valuesEqualRec(pool_a, a.inner_id, pool_b, b.inner_id, depth + 1);
    }
    if (a.kind == ValueKind.DataView) {
        return a.byte_offset == b.byte_offset &&
            a.byte_length == b.byte_length &&
            valuesEqualRec(pool_a, a.inner_id, pool_b, b.inner_id, depth + 1);
    }
    if (a.kind == ValueKind.Boxed) {
        return valuesEqualRec(pool_a, a.inner_id, pool_b, b.inner_id, depth + 1);
    }
    if (a.kind == ValueKind.Promise) {
        return a.resolved == b.resolved &&
            valuesEqualRec(pool_a, a.inner_id, pool_b, b.inner_id, depth + 1);
    }
    if (a.kind == ValueKind.Custom) {
        return std.mem.eql(u8, a.custom_tag, b.custom_tag) &&
            valuesEqualRec(pool_a, a.inner_id, pool_b, b.inner_id, depth + 1);
    }
    if (a.kind == ValueKind.Array || a.kind == ValueKind.Set ||
        a.kind == ValueKind.Sequence || a.kind == ValueKind.Stream) {
        if (a.items.items.len != b.items.items.len) return false;
        let i: usize = 0;
        while (i < a.items.items.len) : (i += 1) {
            if (!valuesEqualRec(pool_a, a.items.items[i], pool_b, b.items.items[i], depth + 1)) return false;
        }
        return true;
    }
    if (a.kind == ValueKind.Map) {
        if (a.map_entries.items.len != b.map_entries.items.len) return false;
        let i: usize = 0;
        while (i < a.map_entries.items.len) : (i += 1) {
            if (!valuesEqualRec(pool_a, a.map_entries.items[i].key_id, pool_b, b.map_entries.items[i].key_id, depth + 1)) return false;
            if (!valuesEqualRec(pool_a, a.map_entries.items[i].value_id, pool_b, b.map_entries.items[i].value_id, depth + 1)) return false;
        }
        return true;
    }
    if (a.kind == ValueKind.Object || a.kind == ValueKind.Error || a.kind == ValueKind.AggregateError) {
        if (a.kind != ValueKind.Object) {
            if (a.error_kind != b.error_kind) return false;
            if (!std.mem.eql(u8, a.str_val, b.str_val)) return false;
            if (!std.mem.eql(u8, a.str_val2, b.str_val2)) return false;
        }
        if (a.null_proto != b.null_proto || a.object_flag != b.object_flag) return false;
        if (a.props.items.len != b.props.items.len) return false;
        let i: usize = 0;
        while (i < a.props.items.len) : (i += 1) {
            if (!std.mem.eql(u8, a.props.items[i].key, b.props.items[i].key)) return false;
            if (!valuesEqualRec(pool_a, a.props.items[i].value_id, pool_b, b.props.items[i].value_id, depth + 1)) return false;
        }
        return true;
    }
    return false;
}

pub fn valuesEqual(pool_a: *const ValuePool, id_a: usize, pool_b: *const ValuePool, id_b: usize): bool {
    return valuesEqualRec(pool_a, id_a, pool_b, id_b, 0);
}
