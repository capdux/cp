// nan::object_store — Isolate-backed V8 Object/Array heap with prototype chain resolution
const std = @import("std");
import { NanMaybeBool, NanMaybeLocal, NanValue } from "./value.cp";
import { NanObjectRecord, PROP_ATTR_NONE } from "./property_ops.cp";

/// Isolate-wide object & array heap supporting prototype chain lookup and cloning.
pub struct NanObjectStore {
    pub objects: std.ArrayList(NanObjectRecord),
    pub next_obj_id: u64,
    pub next_sym_id: u64,

    pub static fn init(): NanObjectStore {
        return NanObjectStore{
            objects: .empty,
            next_obj_id: 1,
            next_sym_id: 1,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (i of 0.._.objects.items.len) {
            _.objects.items[i].deinit(allocator);
        }
        _.objects.deinit(allocator);
    }

    /// Allocate a fresh plain object (`Nan::New<v8::Object>()`).
    pub fn newObject(*_, allocator: std.mem.Allocator): !NanValue {
        let id = _.next_obj_id;
        _.next_obj_id += 1;
        try _.objects.append(allocator, NanObjectRecord.init(id));
        return NanValue.fromObjectId(id, .object_val);
    }

    /// Allocate a fresh array (`Nan::New<v8::Array>(len)`).
    pub fn newArray(*_, allocator: std.mem.Allocator, initial_len: usize): !NanValue {
        let id = _.next_obj_id;
        _.next_obj_id += 1;
        let rec = NanObjectRecord.init(id);
        let i: usize = 0;
        while (i < initial_len) : (i += 1) {
            try rec.elements.append(allocator, NanValue.undefinedVal());
        }
        try _.objects.append(allocator, rec);
        return NanValue{
            kind: .array_val,
            bool_val: true,
            i32_val: @intCast(initial_len),
            u32_val: @intCast(initial_len),
            f64_val: @floatFromInt(initial_len),
            str_val: "",
            obj_id: id,
            ext_ptr: 0,
        };
    }

    /// Allocate a unique `Symbol` value.
    pub fn newSymbol(*_, desc: []const u8): NanValue {
        let id = _.next_sym_id;
        _.next_sym_id += 1;
        return NanValue.fromSymbol(desc, id);
    }

    fn findIndex(obj_id: u64): usize? {
        let i: usize = 0;
        while (i < _.objects.items.len) : (i += 1) {
            if (_.objects.items[i].id == obj_id) return i;
        }
        return null;
    }

    /// `Nan::SetPrototype(obj, proto)`
    pub fn setPrototype(*_, obj_id: u64, proto_id: u64): bool {
        let idx = _.findIndex(obj_id) orelse return false;
        if (obj_id == proto_id) return false;
        _.objects.items[idx].prototype_id = proto_id;
        return true;
    }

    /// `Nan::GetPrototype(obj)`
    pub fn getPrototype(obj_id: u64): u64 {
        let idx = _.findIndex(obj_id) orelse return 0;
        return _.objects.items[idx].prototype_id;
    }

    /// `Nan::Set(obj, key, val)`
    pub fn setProp(*_, allocator: std.mem.Allocator, obj_id: u64, key: []const u8, val: NanValue): !NanMaybeBool {
        let idx = _.findIndex(obj_id) orelse return NanMaybeBool.nothing();
        return try _.objects.items[idx].set(allocator, key, val);
    }

    /// `Nan::DefineOwnProperty(obj, key, val, attribs)`
    pub fn defineProp(*_, allocator: std.mem.Allocator, obj_id: u64, key: []const u8, val: NanValue, attribs: u8): !NanMaybeBool {
        let idx = _.findIndex(obj_id) orelse return NanMaybeBool.nothing();
        return try _.objects.items[idx].defineOwnProperty(allocator, key, val, attribs);
    }

    /// `Nan::Get(obj, key)` traversing up to 16 levels of the prototype chain.
    pub fn getProp(obj_id: u64, key: []const u8): NanMaybeLocal {
        let cur = obj_id;
        let depth: usize = 0;
        while (cur != 0 and depth < 16) : (depth += 1) {
            let idx = _.findIndex(cur) orelse break;
            let rec = _.objects.items[idx];
            if (rec.hasOwnProperty(key).fromMaybe(false)) {
                return rec.get(key);
            }
            cur = rec.prototype_id;
        }
        return NanMaybeLocal.of(NanValue.undefinedVal());
    }

    /// `Nan::Has(obj, key)` traversing the prototype chain.
    pub fn hasProp(obj_id: u64, key: []const u8): NanMaybeBool {
        let cur = obj_id;
        let depth: usize = 0;
        while (cur != 0 and depth < 16) : (depth += 1) {
            let idx = _.findIndex(cur) orelse break;
            let rec = _.objects.items[idx];
            if (rec.hasOwnProperty(key).fromMaybe(false)) {
                return NanMaybeBool.just(true);
            }
            cur = rec.prototype_id;
        }
        return NanMaybeBool.just(false);
    }

    /// `Nan::Delete(obj, key)`
    pub fn deleteProp(*_, obj_id: u64, key: []const u8): NanMaybeBool {
        let idx = _.findIndex(obj_id) orelse return NanMaybeBool.nothing();
        return _.objects.items[idx].deleteProp(key);
    }

    /// `Nan::Set(arr, index, val)`
    pub fn setElement(*_, allocator: std.mem.Allocator, obj_id: u64, index: usize, val: NanValue): !NanMaybeBool {
        let idx = _.findIndex(obj_id) orelse return NanMaybeBool.nothing();
        return try _.objects.items[idx].setIndex(allocator, index, val);
    }

    /// `Nan::Get(arr, index)`
    pub fn getElement(obj_id: u64, index: usize): NanMaybeLocal {
        let idx = _.findIndex(obj_id) orelse return NanMaybeLocal.empty();
        return _.objects.items[idx].getIndex(index);
    }

    /// Array element length (`v8::Array::Length`).
    pub fn arrayLength(obj_id: u64): usize {
        let idx = _.findIndex(obj_id) orelse return 0;
        return _.objects.items[idx].elements.items.len;
    }

    /// Push a value onto an array object.
    pub fn arrayPush(*_, allocator: std.mem.Allocator, obj_id: u64, val: NanValue): !usize {
        let idx = _.findIndex(obj_id) orelse return 0;
        try _.objects.items[idx].elements.append(allocator, val);
        return _.objects.items[idx].elements.items.len;
    }

    /// Pop the last value from an array object.
    pub fn arrayPop(*_, obj_id: u64): NanValue {
        let idx = _.findIndex(obj_id) orelse return NanValue.undefinedVal();
        if (_.objects.items[idx].elements.items.len == 0) return NanValue.undefinedVal();
        return _.objects.items[idx].elements.pop() orelse NanValue.undefinedVal();
    }

    /// Shallow clone (`v8::Object::Clone`).
    pub fn cloneObject(*_, allocator: std.mem.Allocator, src_id: u64): !NanValue? {
        let src_idx = _.findIndex(src_id) orelse return null;
        let new_val = try _.newObject(allocator);
        let dst_idx = _.findIndex(new_val.obj_id) orelse return null;
        _.objects.items[dst_idx].prototype_id = _.objects.items[src_idx].prototype_id;
        for (p of _.objects.items[src_idx].props.items) {
            try _.objects.items[dst_idx].props.append(allocator, p);
        }
        for (el of _.objects.items[src_idx].elements.items) {
            try _.objects.items[dst_idx].elements.append(allocator, el);
        }
        return new_val;
    }

    /// Check if `proto_id` is in the prototype chain of `obj_id`.
    pub fn isPrototypeOf(proto_id: u64, obj_id: u64): bool {
        let cur = _.getPrototype(obj_id);
        let depth: usize = 0;
        while (cur != 0 and depth < 16) : (depth += 1) {
            if (cur == proto_id) return true;
            cur = _.getPrototype(cur);
        }
        return false;
    }

    /// Copy own enumerable properties from `src_id` to `dst_id` (`Object.assign`).
    pub fn assignObject(*_, allocator: std.mem.Allocator, dst_id: u64, src_id: u64): !usize {
        let src_idx = _.findIndex(src_id) orelse return 0;
        let dst_idx = _.findIndex(dst_id) orelse return 0;
        let copied: usize = 0;
        let n = _.objects.items[src_idx].props.items.len;
        let i: usize = 0;
        while (i < n) : (i += 1) {
            let entry = _.objects.items[src_idx].props.items[i];
            if (!entry.is_private and entry.isEnumerable()) {
                let res = try _.objects.items[dst_idx].set(allocator, entry.key, entry.value);
                if (res.fromMaybe(false)) copied += 1;
            }
        }
        return copied;
    }

    /// Freeze an object (`Object.freeze`).
    pub fn freezeObject(*_, obj_id: u64): bool {
        let idx = _.findIndex(obj_id) orelse return false;
        _.objects.items[idx].freeze();
        return true;
    }

    /// Total number of allocated objects in the isolate store.
    pub fn objectCount(): usize {
        return _.objects.items.len;
    }
}
