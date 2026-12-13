// nan::callbacks — Nan::FunctionCallbackInfo, ReturnValue, PropertyCallbackInfo & Nan::Callback
const std = @import("std");
import { NanMaybeLocal, NanValue } from "./value.cp";

/// `Nan::ReturnValue<v8::Value>` slot populated by native C++/CP addon callbacks.
pub struct NanReturnValue {
    pub value: NanValue,
    pub is_set: bool,

    pub static fn init(): NanReturnValue {
        return NanReturnValue{
            value: NanValue.undefinedVal(),
            is_set: false,
        };
    }

    pub fn set(*_, val: NanValue) {
        _.value = val;
        _.is_set = true;
    }

    pub fn setBool(*_, v: bool) {
        _.set(NanValue.fromBool(v));
    }

    pub fn setInt32(*_, v: i32) {
        _.set(NanValue.fromInt32(v));
    }

    pub fn setUint32(*_, v: u32) {
        _.set(NanValue.fromUint32(v));
    }

    pub fn setNumber(*_, v: f64) {
        _.set(NanValue.fromNumber(v));
    }

    pub fn setString(*_, s: []const u8) {
        _.set(NanValue.fromString(s));
    }

    pub fn setNull(*_) {
        _.set(NanValue.nullVal());
    }

    pub fn setUndefined(*_) {
        _.set(NanValue.undefinedVal());
    }

    pub fn setEmptyString(*_) {
        _.set(NanValue.fromString(""));
    }

    pub fn get(): NanValue {
        return _.value;
    }
}

/// `Nan::FunctionCallbackInfo<v8::Value>` passed to `NAN_METHOD` handlers.
pub struct NanFunctionCallbackInfo {
    pub args: []const NanValue,
    pub this_val: NanValue,
    pub holder: NanValue,
    pub data: NanValue,
    pub is_construct_call: bool,
    pub return_value: NanReturnValue,
    pub threw_error: bool,
    pub error_message: []const u8,

    pub static fn init(args: []const NanValue, this_val: NanValue): NanFunctionCallbackInfo {
        return NanFunctionCallbackInfo{
            args: args,
            this_val: this_val,
            holder: this_val,
            data: NanValue.undefinedVal(),
            is_construct_call: false,
            return_value: NanReturnValue.init(),
            threw_error: false,
            error_message: "",
        };
    }

    pub fn length(): usize {
        return _.args.len;
    }

    pub fn arg(index: usize): NanValue {
        if (index >= _.args.len) return NanValue.undefinedVal();
        return _.args[index];
    }

    pub fn thisObj(): NanValue {
        return _.this_val;
    }

    pub fn getHolder(): NanValue {
        return _.holder;
    }

    pub fn getData(): NanValue {
        return _.data;
    }

    pub fn isConstructCall(): bool {
        return _.is_construct_call;
    }

    pub fn setReturn(*_, val: NanValue) {
        _.return_value.set(val);
    }

    pub fn throwMsg(*_, msg: []const u8) {
        _.threw_error = true;
        _.error_message = msg;
    }
}

/// `Nan::PropertyCallbackInfo<v8::Value>` passed to `NAN_GETTER` / `NAN_SETTER` / `NAN_PROPERTY_*`.
pub struct NanPropertyCallbackInfo {
    pub property_name: []const u8,
    pub index: u32,
    pub is_indexed: bool,
    pub this_val: NanValue,
    pub holder: NanValue,
    pub data: NanValue,
    pub return_value: NanReturnValue,
    pub should_throw_on_error: bool,

    pub static fn named(prop: []const u8, this_val: NanValue): NanPropertyCallbackInfo {
        return NanPropertyCallbackInfo{
            property_name: prop,
            index: 0,
            is_indexed: false,
            this_val: this_val,
            holder: this_val,
            data: NanValue.undefinedVal(),
            return_value: NanReturnValue.init(),
            should_throw_on_error: false,
        };
    }

    pub static fn indexed(idx: u32, this_val: NanValue): NanPropertyCallbackInfo {
        return NanPropertyCallbackInfo{
            property_name: "",
            index: idx,
            is_indexed: true,
            this_val: this_val,
            holder: this_val,
            data: NanValue.undefinedVal(),
            return_value: NanReturnValue.init(),
            should_throw_on_error: false,
        };
    }

    pub fn setReturn(*_, val: NanValue) {
        _.return_value.set(val);
    }
}

/// Native function callback signature (`Nan::FunctionCallback`).
pub const NanFunctionCallbackFn = *const fn (*NanFunctionCallbackInfo) void;

/// `Nan::Callback` persistent JS/native callable handle with invocation counter.
pub struct NanCallback {
    pub name: []const u8,
    pub handler: NanFunctionCallbackFn?,
    pub call_count: u64,
    pub disposed: bool,

    pub static fn empty(): NanCallback {
        return NanCallback{
            name: "",
            handler: null,
            call_count: 0,
            disposed: false,
        };
    }

    pub static fn init(name: []const u8, handler: NanFunctionCallbackFn): NanCallback {
        return NanCallback{
            name: name,
            handler: handler,
            call_count: 0,
            disposed: false,
        };
    }

    pub fn isEmpty(): bool {
        return _.disposed or _.handler == null;
    }

    pub fn reset(*_) {
        _.handler = null;
        _.disposed = true;
    }

    pub fn resetWith(*_, name: []const u8, handler: NanFunctionCallbackFn) {
        _.name = name;
        _.handler = handler;
        _.disposed = false;
    }

    /// Invoke the callback with `target` and `args`, returning `NanMaybeLocal`.
    pub fn call(*_, target: NanValue, args: []const NanValue): NanMaybeLocal {
        if (_.disposed) return NanMaybeLocal.empty();
        if (h := _.handler) {
            let info = NanFunctionCallbackInfo.init(args, target);
            h(&info);
            _.call_count += 1;
            if (info.threw_error) return NanMaybeLocal.empty();
            return NanMaybeLocal.of(info.return_value.get());
        }
        return NanMaybeLocal.empty();
    }
}

/// `Nan::Call(cb, recv, argc, argv)` helper.
pub fn nanCall(cb: *NanCallback, recv: NanValue, args: []const NanValue): NanMaybeLocal {
    return cb.call(recv, args);
}
