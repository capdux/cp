// nan::interceptors — Named & Indexed Property Handler Interceptors (NAN_PROPERTY_GETTER/SETTER/QUERY/DELETER/ENUMERATOR)
const std = @import("std");
import { NanPropertyCallbackInfo } from "./callbacks.cp";
import { NanValue } from "./value.cp";

pub const NanPropertyGetterFn = *const fn ([]const u8, *NanPropertyCallbackInfo) void;
pub const NanPropertySetterFn = *const fn ([]const u8, NanValue, *NanPropertyCallbackInfo) void;
pub const NanPropertyQueryFn = *const fn ([]const u8, *NanPropertyCallbackInfo) u8;
pub const NanPropertyDeleterFn = *const fn ([]const u8, *NanPropertyCallbackInfo) bool;

pub const NanIndexGetterFn = *const fn (u32, *NanPropertyCallbackInfo) void;
pub const NanIndexSetterFn = *const fn (u32, NanValue, *NanPropertyCallbackInfo) void;
pub const NanIndexQueryFn = *const fn (u32, *NanPropertyCallbackInfo) u8;
pub const NanIndexDeleterFn = *const fn (u32, *NanPropertyCallbackInfo) bool;

/// Configuration for `Nan::SetNamedPropertyHandler`.
pub struct NanNamedPropertyHandler {
    pub getter: NanPropertyGetterFn?,
    pub setter: NanPropertySetterFn?,
    pub query: NanPropertyQueryFn?,
    pub deleter: NanPropertyDeleterFn?,
    pub data: NanValue,
    pub get_count: u64,
    pub set_count: u64,
    pub query_count: u64,
    pub delete_count: u64,

    pub static fn empty(): NanNamedPropertyHandler {
        return NanNamedPropertyHandler{
            getter: null,
            setter: null,
            query: null,
            deleter: null,
            data: NanValue.undefinedVal(),
            get_count: 0,
            set_count: 0,
            query_count: 0,
            delete_count: 0,
        };
    }

    pub fn invokeGet(*_, prop: []const u8, this_val: NanValue): NanValue? {
        if (g := _.getter) {
            let info = NanPropertyCallbackInfo.named(prop, this_val);
            info.data = _.data;
            g(prop, &info);
            _.get_count += 1;
            if (info.return_value.is_set) return info.return_value.get();
        }
        return null;
    }

    pub fn invokeSet(*_, prop: []const u8, val: NanValue, this_val: NanValue): NanValue? {
        if (s := _.setter) {
            let info = NanPropertyCallbackInfo.named(prop, this_val);
            info.data = _.data;
            s(prop, val, &info);
            _.set_count += 1;
            if (info.return_value.is_set) return info.return_value.get();
        }
        return null;
    }

    pub fn invokeQuery(*_, prop: []const u8, this_val: NanValue): u8? {
        if (q := _.query) {
            let info = NanPropertyCallbackInfo.named(prop, this_val);
            info.data = _.data;
            _.query_count += 1;
            return q(prop, &info);
        }
        return null;
    }

    pub fn invokeDelete(*_, prop: []const u8, this_val: NanValue): bool? {
        if (d := _.deleter) {
            let info = NanPropertyCallbackInfo.named(prop, this_val);
            info.data = _.data;
            _.delete_count += 1;
            return d(prop, &info);
        }
        return null;
    }
}

/// Configuration for `Nan::SetIndexedPropertyHandler`.
pub struct NanIndexedPropertyHandler {
    pub getter: NanIndexGetterFn?,
    pub setter: NanIndexSetterFn?,
    pub query: NanIndexQueryFn?,
    pub deleter: NanIndexDeleterFn?,
    pub data: NanValue,
    pub get_count: u64,
    pub set_count: u64,
    pub query_count: u64,
    pub delete_count: u64,

    pub static fn empty(): NanIndexedPropertyHandler {
        return NanIndexedPropertyHandler{
            getter: null,
            setter: null,
            query: null,
            deleter: null,
            data: NanValue.undefinedVal(),
            get_count: 0,
            set_count: 0,
            query_count: 0,
            delete_count: 0,
        };
    }

    pub fn invokeGet(*_, index: u32, this_val: NanValue): NanValue? {
        if (g := _.getter) {
            let info = NanPropertyCallbackInfo.indexed(index, this_val);
            info.data = _.data;
            g(index, &info);
            _.get_count += 1;
            if (info.return_value.is_set) return info.return_value.get();
        }
        return null;
    }

    pub fn invokeSet(*_, index: u32, val: NanValue, this_val: NanValue): NanValue? {
        if (s := _.setter) {
            let info = NanPropertyCallbackInfo.indexed(index, this_val);
            info.data = _.data;
            s(index, val, &info);
            _.set_count += 1;
            if (info.return_value.is_set) return info.return_value.get();
        }
        return null;
    }

    pub fn invokeQuery(*_, index: u32, this_val: NanValue): u8? {
        if (q := _.query) {
            let info = NanPropertyCallbackInfo.indexed(index, this_val);
            info.data = _.data;
            _.query_count += 1;
            return q(index, &info);
        }
        return null;
    }

    pub fn invokeDelete(*_, index: u32, this_val: NanValue): bool? {
        if (d := _.deleter) {
            let info = NanPropertyCallbackInfo.indexed(index, this_val);
            info.data = _.data;
            _.delete_count += 1;
            return d(index, &info);
        }
        return null;
    }
}
