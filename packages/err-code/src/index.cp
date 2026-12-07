// Source: npm/err-code@3.0.1 (https://github.com/IndigoUnited/js-err-code, MIT) | Upstream LOC: 69 -> CP LOC: 79 (114.5%)
const std = @import("std");

pub const ErrCodeError = error{ InvalidError, ReadOnlyObject, OutOfMemory };

pub const PropValue = union(enum) {
    string_val: []const u8,
    int_val: i64,
    float_val: f64,
    bool_val: bool,
    null_val,
};

pub struct PropEntry {
    key: []const u8,
    value: PropValue,
}

pub struct CodedError {
    name: []const u8 = "Error",
    message: []const u8,
    stack: ([]const u8)? = null,
    code: ([]const u8)? = null,
    frozen: bool = false,
    cloned_from_frozen: bool = false,
    props: std.ArrayListUnmanaged(PropEntry) = .empty,

    pub static fn init(message: []const u8): CodedError { return CodedError{ .message = message }; }
    pub fn deinit(*_, a: std.mem.Allocator) { _.props.deinit(a); }
    pub fn setProp(*_, a: std.mem.Allocator, key: []const u8, val: PropValue): !void {
        for (i of 0.._.props.items.len) {
            if (std.mem.eql(u8, _.props.items[i].key, key)) { _.props.items[i].value = val; return; }
        }
        try _.props.append(a, PropEntry{ .key = key, .value = val });
    }
    pub fn getProp(key: []const u8): PropValue? {
        for (e of _.props.items) { if (std.mem.eql(u8, e.key, key)) return e.value; }
        return null;
    }
}

pub fn assign(a: std.mem.Allocator, obj: *CodedError, props: []const PropEntry): ErrCodeError!*CodedError {
    if (obj.frozen) return ErrCodeError.ReadOnlyObject;
    for (e of props) {
        switch (e.value) {
            .string_val => |s| {
                if (std.mem.eql(u8, e.key, "code")) obj.code = s
                else if (std.mem.eql(u8, e.key, "message")) obj.message = s
                else if (std.mem.eql(u8, e.key, "stack")) obj.stack = s;
            },
            else => {},
        }
        obj.setProp(a, e.key, e.value) catch return ErrCodeError.OutOfMemory;
    }
    return obj;
}

pub fn createError(a: std.mem.Allocator, errOpt: (*CodedError)?, code: ([]const u8)?, props: []const PropEntry): ErrCodeError!CodedError {
    if (errOpt == null) return ErrCodeError.InvalidError;
    let errPtr: *CodedError = unsafe { @ptrCast(errOpt.?) };
    let merged: std.ArrayListUnmanaged(PropEntry) = .empty;
    defer merged.deinit(a);
    merged.appendSlice(a, props) catch return ErrCodeError.OutOfMemory;
    if (c := code) {
        if (c.len > 0) merged.append(a, PropEntry{ .key = "code", .value = PropValue{ .string_val = c } }) catch return ErrCodeError.OutOfMemory;
    }
    let out = CodedError{ .name = errPtr.name, .message = errPtr.message, .stack = errPtr.stack, .cloned_from_frozen = errPtr.frozen };
    if (!errPtr.frozen) {
        const assigned = try assign(a, errPtr, merged.items);
        out.code = assigned.code;
        for (e of assigned.props.items) out.setProp(a, e.key, e.value) catch return ErrCodeError.OutOfMemory;
        return out;
    }
    for (e of errPtr.props.items) out.setProp(a, e.key, e.value) catch return ErrCodeError.OutOfMemory;
    out.setProp(a, "message", PropValue{ .string_val = errPtr.message }) catch return ErrCodeError.OutOfMemory;
    if (st := errPtr.stack) out.setProp(a, "stack", PropValue{ .string_val = st }) catch return ErrCodeError.OutOfMemory;
    * = try assign(a, &out, merged.items);
    return out;
}
