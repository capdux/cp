// nan::object_wrap — Nan::ObjectWrap, FunctionTemplate, PrototypeTemplate & InternalFields
const std = @import("std");
import { NanFunctionCallbackFn, NanFunctionCallbackInfo } from "./callbacks.cp";
import { NanValue } from "./value.cp";

pub const MAX_INTERNAL_FIELDS: usize = 8;

/// Internal field pointer table attached to a wrapped V8 object (`v8::Object::SetInternalField`).
pub struct NanInternalFieldStore {
    pub count: usize,
    pub fields: [MAX_INTERNAL_FIELDS]usize,

    pub static fn init(count: usize): NanInternalFieldStore {
        let clamped = if (count > MAX_INTERNAL_FIELDS) MAX_INTERNAL_FIELDS else count;
        return NanInternalFieldStore{
            count: clamped,
            fields: std.mem.zeroes([MAX_INTERNAL_FIELDS]usize),
        };
    }

    pub fn set(*_, idx: usize, ptr: usize): bool {
        if (idx >= _.count) return false;
        _.fields[idx] = ptr;
        return true;
    }

    pub fn get(idx: usize): usize {
        if (idx >= _.count) return 0;
        return _.fields[idx];
    }

    pub fn internalFieldCount(): usize {
        return _.count;
    }
}

/// `Nan::ObjectWrap` base state for C++/CP native objects bound to JS instances.
pub struct NanObjectWrap {
    pub obj_id: u64,
    pub native_ptr: usize,
    pub ref_count: u32,
    pub is_weak: bool,
    pub wrapped: bool,
    pub internal_fields: NanInternalFieldStore,

    pub static fn init(native_ptr: usize): NanObjectWrap {
        return NanObjectWrap{
            obj_id: 0,
            native_ptr: native_ptr,
            ref_count: 0,
            is_weak: false,
            wrapped: false,
            internal_fields: NanInternalFieldStore.init(1),
        };
    }

    pub fn wrap(*_, obj_id: u64) {
        _.obj_id = obj_id;
        _.wrapped = true;
        _.is_weak = true;
        * = _.internal_fields.set(0, _.native_ptr);
    }

    pub fn unwrap(): usize? {
        if (!_.wrapped) return null;
        return _.internal_fields.get(0);
    }

    pub fn refObj(*_) {
        _.ref_count += 1;
        _.is_weak = false;
    }

    pub fn unrefObj(*_) {
        if (_.ref_count > 0) {
            _.ref_count -= 1;
        }
        if (_.ref_count == 0) {
            _.is_weak = true;
        }
    }

    pub fn handle(): NanValue {
        return NanValue.fromObjectId(_.obj_id, .object_val);
    }
}

/// Named method entry attached to a `NanFunctionTemplate` prototype.
pub struct NanMethodEntry {
    pub name: []const u8,
    pub callback: NanFunctionCallbackFn,
}

/// Accessor descriptor entry attached to an instance/prototype template.
pub struct NanAccessorEntry {
    pub name: []const u8,
    pub readable: bool,
    pub writable: bool,
    pub enumerable: bool,
    pub configurable: bool,
}

/// `v8::FunctionTemplate` / `Nan::SetPrototypeMethod` / `Nan::SetMethod` builder.
pub struct NanFunctionTemplate {
    pub class_name: []const u8,
    pub constructor_cb: NanFunctionCallbackFn?,
    pub internal_field_count: usize,
    pub prototype_methods: std.ArrayList(NanMethodEntry),
    pub static_methods: std.ArrayList(NanMethodEntry),
    pub accessors: std.ArrayList(NanAccessorEntry),

    pub static fn init(class_name: []const u8, ctor: NanFunctionCallbackFn?): NanFunctionTemplate {
        return NanFunctionTemplate{
            class_name: class_name,
            constructor_cb: ctor,
            internal_field_count: 0,
            prototype_methods: .empty,
            static_methods: .empty,
            accessors: .empty,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.prototype_methods.deinit(allocator);
        _.static_methods.deinit(allocator);
        _.accessors.deinit(allocator);
    }

    pub fn setInternalFieldCount(*_, count: usize) {
        _.internal_field_count = count;
    }

    /// `Nan::SetPrototypeMethod(tpl, name, cb)`
    pub fn setPrototypeMethod(*_, allocator: std.mem.Allocator, name: []const u8, cb: NanFunctionCallbackFn): !void {
        try _.prototype_methods.append(allocator, NanMethodEntry{ name: name, callback: cb });
    }

    /// `Nan::SetMethod(tpl, name, cb)`
    pub fn setStaticMethod(*_, allocator: std.mem.Allocator, name: []const u8, cb: NanFunctionCallbackFn): !void {
        try _.static_methods.append(allocator, NanMethodEntry{ name: name, callback: cb });
    }

    /// `Nan::SetAccessor(tpl, name, ...)`
    pub fn setAccessor(*_, allocator: std.mem.Allocator, name: []const u8, writable: bool): !void {
        try _.accessors.append(allocator, NanAccessorEntry{
            name: name,
            readable: true,
            writable: writable,
            enumerable: true,
            configurable: true,
        });
    }

    pub fn findPrototypeMethod(name: []const u8): NanFunctionCallbackFn? {
        for (m of _.prototype_methods.items) {
            if (std.mem.eql(u8, m.name, name)) return m.callback;
        }
        return null;
    }

    pub fn findStaticMethod(name: []const u8): NanFunctionCallbackFn? {
        for (m of _.static_methods.items) {
            if (std.mem.eql(u8, m.name, name)) return m.callback;
        }
        return null;
    }

    pub fn invokePrototypeMethod(name: []const u8, this_val: NanValue, args: []const NanValue): NanValue? {
        let cb = _.findPrototypeMethod(name) orelse return null;
        let info = NanFunctionCallbackInfo.init(args, this_val);
        cb(&info);
        if (info.threw_error) return null;
        return info.return_value.get();
    }

    pub fn hasInstance(val: NanValue): bool {
        return val.isObject() and val.obj_id != 0;
    }
}
