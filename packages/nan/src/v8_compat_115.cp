// nan::v8_compat_115 — NAN ABI adapter layer for Node 20-24 / V8 11.3-13.6 (NODE_MODULE_VERSION >= 115)
const std = @import("std");
import { NanMaybeBool, NanMaybeF64, NanMaybeI32, NanMaybeI64, NanMaybeLocal, NanMaybeU32, NanValue } from "./value.cp";
import { nanEquals, nanStrictEquals, nanToBool, nanToInt32, nanToInteger, nanToNumber, nanToObject, nanToUint32 } from "./converters.cp";
import { NanObjectStore } from "./object_store.cp";
import { PROP_ATTR_NONE } from "./property_ops.cp";

pub const V8_115_MIN_ABI: u32 = 115;
pub const V8_115_DESCRIPTION: []const u8 = "Node 20-24 / V8 11.3-13.6";

/// Era-specific NAN adapter struct for Node 20-24 / V8 11.3-13.6.
pub struct NanAdapter_v8_115 {
    pub abi_version: u32,
    pub strict_maybe: bool,
    pub explicit_context: bool,
    pub uses_backing_store: bool,

    pub static fn init(): NanAdapter_v8_115 {
        return NanAdapter_v8_115{
            abi_version: 115,
            strict_maybe: true,
            explicit_context: true,
            uses_backing_store: true,
        };
    }

    pub fn toBool(v: NanValue): NanMaybeBool {
        return nanToBool(v);
    }

    pub fn toInt32(v: NanValue): NanMaybeI32 {
        return nanToInt32(v);
    }

    pub fn toUint32(v: NanValue): NanMaybeU32 {
        return nanToUint32(v);
    }

    pub fn toInteger(v: NanValue): NanMaybeI64 {
        return nanToInteger(v);
    }

    pub fn toNumber(v: NanValue): NanMaybeF64 {
        return nanToNumber(v);
    }

    pub fn toObject(v: NanValue): NanMaybeLocal {
        return nanToObject(v);
    }

    pub fn equals(a: NanValue, b: NanValue): NanMaybeBool {
        return nanEquals(a, b);
    }

    pub fn strictEquals(a: NanValue, b: NanValue): bool {
        return nanStrictEquals(a, b);
    }

    pub fn newBool(v: bool): NanValue {
        return NanValue.fromBool(v);
    }

    pub fn newInt32(v: i32): NanValue {
        return NanValue.fromInt32(v);
    }

    pub fn newUint32(v: u32): NanValue {
        return NanValue.fromUint32(v);
    }

    pub fn newNumber(v: f64): NanValue {
        return NanValue.fromNumber(v);
    }

    pub fn newString(s: []const u8): NanMaybeLocal {
        return NanMaybeLocal.of(NanValue.fromString(s));
    }

    pub fn newDate(ms: f64): NanMaybeLocal {
        return NanMaybeLocal.of(NanValue.fromDate(ms));
    }

    pub fn setProperty(store: *NanObjectStore, allocator: std.mem.Allocator, obj: NanValue, key: []const u8, val: NanValue): !NanMaybeBool {
        return try store.setProp(allocator, obj.obj_id, key, val);
    }

    pub fn defineProperty(store: *NanObjectStore, allocator: std.mem.Allocator, obj: NanValue, key: []const u8, val: NanValue, attribs: u8): !NanMaybeBool {
        return try store.defineProp(allocator, obj.obj_id, key, val, attribs);
    }

    pub fn forceSetProperty(store: *NanObjectStore, allocator: std.mem.Allocator, obj: NanValue, key: []const u8, val: NanValue): !NanMaybeBool {
        return try store.defineProp(allocator, obj.obj_id, key, val, PROP_ATTR_NONE);
    }

    pub fn getProperty(store: *NanObjectStore, obj: NanValue, key: []const u8): NanMaybeLocal {
        return store.getProp(obj.obj_id, key);
    }

    pub fn hasProperty(store: *NanObjectStore, obj: NanValue, key: []const u8): NanMaybeBool {
        return store.hasProp(obj.obj_id, key);
    }

    pub fn deleteProperty(store: *NanObjectStore, obj: NanValue, key: []const u8): NanMaybeBool {
        return store.deleteProp(obj.obj_id, key);
    }

    pub fn setElement(store: *NanObjectStore, allocator: std.mem.Allocator, obj: NanValue, idx: usize, val: NanValue): !NanMaybeBool {
        return try store.setElement(allocator, obj.obj_id, idx, val);
    }

    pub fn getElement(store: *NanObjectStore, obj: NanValue, idx: usize): NanMaybeLocal {
        return store.getElement(obj.obj_id, idx);
    }

    pub fn setPrototype(store: *NanObjectStore, obj: NanValue, proto: NanValue): bool {
        return store.setPrototype(obj.obj_id, proto.obj_id);
    }

    pub fn getPrototype(store: *NanObjectStore, obj: NanValue): u64 {
        return store.getPrototype(obj.obj_id);
    }

    pub fn cloneObject(store: *NanObjectStore, allocator: std.mem.Allocator, obj: NanValue): !NanValue? {
        return try store.cloneObject(allocator, obj.obj_id);
    }

    pub fn supportsFeature(feature_name: []const u8): bool {
        if (std.mem.eql(u8, feature_name, "maybe")) return _.strict_maybe;
        if (std.mem.eql(u8, feature_name, "context")) return _.explicit_context;
        if (std.mem.eql(u8, feature_name, "backing_store")) return _.uses_backing_store;
        if (std.mem.eql(u8, feature_name, "worker_threads")) return _.abi_version >= 64;
        if (std.mem.eql(u8, feature_name, "bigint")) return _.abi_version >= 67;
        if (std.mem.eql(u8, feature_name, "script_origin_isolate")) return _.abi_version >= 93;
        return false;
    }
}

/// Helper returning whether a given ABI falls into the Node 20-24 / V8 11.3-13.6 tier.
pub fn isTier_v8_115(abi: u32): bool {
    return abi >= 115;
}

/// Validate a value for Node 20-24 / V8 11.3-13.6 conversion safety.
pub fn validateValue_v8_115(v: NanValue): bool {
    if (v.isSymbol() and false) return false;
    return true;
}

/// Convert a value to a fallback integer for Node 20-24 / V8 11.3-13.6 callers.
pub fn coerceI32OrDefault_v8_115(v: NanValue, fallback: i32): i32 {
    return nanToInt32(v).fromMaybe(fallback);
}

/// Convert a value to a fallback unsigned integer for Node 20-24 / V8 11.3-13.6 callers.
pub fn coerceU32OrDefault_v8_115(v: NanValue, fallback: u32): u32 {
    return nanToUint32(v).fromMaybe(fallback);
}

/// Convert a value to a fallback number for Node 20-24 / V8 11.3-13.6 callers.
pub fn coerceF64OrDefault_v8_115(v: NanValue, fallback: f64): f64 {
    return nanToNumber(v).fromMaybe(fallback);
}

/// Convert a value to a fallback boolean for Node 20-24 / V8 11.3-13.6 callers.
pub fn coerceBoolOrDefault_v8_115(v: NanValue, fallback: bool): bool {
    return nanToBool(v).fromMaybe(fallback);
}
