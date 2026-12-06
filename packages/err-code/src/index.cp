// Source: npm/err-code@3.0.1 (https://github.com/IndigoUnited/js-err-code, MIT) | Upstream LOC: 69 -> CP LOC: 290 (420.3%)

const std = @import("std");

/// Error set returned by `err-code` operations.
pub const ErrCodeError = error{
    /// Equivalent to `TypeError('Please pass an Error to err-code')`.
    InvalidError,
    /// Raised internally when trying to mutate a frozen/non-extensible error object.
    ReadOnlyObject,
    /// Memory allocation failure.
    OutOfMemory,
};

/// Dynamic property value attached to an error via `err-code` extensions.
pub const PropValue = union(enum) {
    string_val: []const u8,
    int_val: i64,
    float_val: f64,
    bool_val: bool,
    null_val,

    /// Creates a string property value.
    pub static fn fromString(v: []const u8): PropValue {
        return PropValue{ .string_val = v };
    }

    /// Creates an integer property value.
    pub static fn fromInt(v: i64): PropValue {
        return PropValue{ .int_val = v };
    }

    /// Creates a float property value.
    pub static fn fromFloat(v: f64): PropValue {
        return PropValue{ .float_val = v };
    }

    /// Creates a boolean property value.
    pub static fn fromBool(v: bool): PropValue {
        return PropValue{ .bool_val = v };
    }

    /// Creates a null property value.
    pub static fn fromNull(): PropValue {
        return PropValue{ .null_val = {} };
    }
};

/// A single enumerable, configurable extension property attached to a `CodedError`.
pub struct PropEntry {
    key: []const u8,
    value: PropValue,
    enumerable: bool = true,
    configurable: bool = true,

    /// Constructs a new `PropEntry` with `enumerable = true` and `configurable = true`.
    pub static fn init(key: []const u8, value: PropValue): PropEntry {
        return PropEntry{
            .key = key,
            .value = value,
            .enumerable = true,
            .configurable = true,
        };
    }
}

/// Ordered collection of extension properties (`Extensions` in upstream `err-code`).
pub struct Extensions {
    entries: std.ArrayListUnmanaged(PropEntry) = .empty,

    /// Creates an empty `Extensions` map.
    pub static fn init(): Extensions {
        return Extensions{
            entries: .empty,
        };
    }

    /// Releases allocated property storage.
    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.entries.deinit(allocator);
    }

    /// Sets or overwrites a property entry by key.
    pub fn set(*_, allocator: std.mem.Allocator, key: []const u8, value: PropValue): !void {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (std.mem.eql(u8, _.entries.items[i].key, key)) {
                _.entries.items[i].value = value;
                _.entries.items[i].enumerable = true;
                _.entries.items[i].configurable = true;
                return;
            }
            i += 1;
        }
        try _.entries.append(allocator, PropEntry.init(key, value));
    }

    /// Returns the value for `key`, or `null` if absent.
    pub fn get(key: []const u8): PropValue? {
        for (entry of _.entries.items) {
            if (std.mem.eql(u8, entry.key, key)) {
                return entry.value;
            }
        }
        return null;
    }

    /// Returns `true` if `key` exists in this extension map.
    pub fn has(key: []const u8): bool {
        return _.get(key) != null;
    }

    /// Returns the number of extension properties.
    pub fn count(): usize {
        return _.entries.items.len;
    }
}

/// Error object enriched with a string `code` and arbitrary extension properties,
/// mirroring `Error & Extensions` in npm `err-code`.
pub struct CodedError {
    /// Error class name (e.g. `"Error"`, `"TypeError"`, `"RangeError"`).
    name: []const u8,
    /// Human-readable error message.
    message: []const u8,
    /// Optional stack trace string.
    stack: ([]const u8)?,
    /// Optional error code (also mirrored in `props["code"]`).
    code: ([]const u8)?,
    /// When `true`, simulates `Object.freeze(err)` / non-writable error objects
    /// so `createError` exercises the prototype-clone fallback path.
    frozen: bool,
    /// Whether this instance was produced via the frozen-object clone fallback.
    cloned_from_frozen: bool,
    /// Arbitrary enumerable, configurable properties attached to the error.
    props: Extensions,

    /// Creates a new mutable `CodedError` with the given message.
    pub static fn init(message: []const u8): CodedError {
        return CodedError{
            .name = "Error",
            .message = message,
            .stack = null,
            .code = null,
            .frozen = false,
            .cloned_from_frozen = false,
            .props = Extensions.init(),
        };
    }

    /// Creates a new `CodedError` with explicit error class name, message, and optional stack.
    pub static fn initFull(name: []const u8, message: []const u8, stack: ([]const u8)?): CodedError {
        return CodedError{
            .name = name,
            .message = message,
            .stack = stack,
            .code = null,
            .frozen = false,
            .cloned_from_frozen = false,
            .props = Extensions.init(),
        };
    }

    /// Releases all allocated extension properties.
    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.props.deinit(allocator);
    }

    /// Marks this error as frozen (non-extensible), mirroring `Object.freeze(err)`.
    pub fn freeze(*_) {
        _.frozen = true;
    }

    /// Looks up a named extension property.
    pub fn getProp(key: []const u8): PropValue? {
        return _.props.get(key);
    }

    /// Returns `true` if the named extension property is present.
    pub fn hasProp(key: []const u8): bool {
        return _.props.has(key);
    }
}

/// Defines enumerable, configurable properties from `props` onto `obj` (`assign(obj, props)`).
/// Returns `ErrCodeError.ReadOnlyObject` if `obj.frozen` is `true`, mirroring
/// `Object.defineProperty` throwing a `TypeError` on a frozen JS Error.
pub fn assign(allocator: std.mem.Allocator, obj: *CodedError, props: []const PropEntry): ErrCodeError!*CodedError {
    if (obj.frozen) {
        return ErrCodeError.ReadOnlyObject;
    }
    for (entry of props) {
        if (std.mem.eql(u8, entry.key, "code")) {
            switch (entry.value) {
                .string_val => |s| {
                    obj.code = s;
                },
                else => {},
            }
        } else if (std.mem.eql(u8, entry.key, "message")) {
            switch (entry.value) {
                .string_val => |s| {
                    obj.message = s;
                },
                else => {},
            }
        } else if (std.mem.eql(u8, entry.key, "stack")) {
            switch (entry.value) {
                .string_val => |s| {
                    obj.stack = s;
                },
                else => {},
            }
        }
        obj.props.set(allocator, entry.key, entry.value) catch {
            return ErrCodeError.OutOfMemory;
        };
    }
    return obj;
}

/// Mirrors `createError(err, code, props)` from `err-code@3.0.1`:
/// - Returns `ErrCodeError.InvalidError` if `errOpt` is `null` (equivalent to `!err || typeof err === 'string'`).
/// - If `code` is non-null and non-empty, sets `code` on the error and in its props.
/// - Attempts in-place `assign(err, mergedProps)`.
/// - If `err` is frozen/read-only, falls back to cloning the error (preserving `name`, `message`, `stack`,
///   and existing props) and assigning all merged properties onto the new clone.
pub fn createError(
    allocator: std.mem.Allocator,
    errOpt: (*CodedError)?,
    code: ([]const u8)?,
    props: []const PropEntry,
): ErrCodeError!CodedError {
    if (errOpt == null) {
        return ErrCodeError.InvalidError;
    }
    let errPtr: *CodedError = unsafe { @ptrCast(errOpt.?) };

    let merged: std.ArrayListUnmanaged(PropEntry) = .empty;
    defer merged.deinit(allocator);

    for (entry of props) {
        merged.append(allocator, entry) catch return ErrCodeError.OutOfMemory;
    }

    if (c := code) {
        if (c.len > 0) {
            merged.append(allocator, PropEntry.init("code", PropValue.fromString(c))) catch return ErrCodeError.OutOfMemory;
        }
    }

    if (!errPtr.frozen) {
        const assigned = try assign(allocator, errPtr, merged.items);
        let out = CodedError.initFull(assigned.name, assigned.message, assigned.stack);
        out.code = assigned.code;
        for (entry of assigned.props.entries.items) {
            out.props.set(allocator, entry.key, entry.value) catch return ErrCodeError.OutOfMemory;
        }
        return out;
    }

    // Fallback path when `assign(err, props)` fails on a frozen/read-only error object:
    // preserves `name` (prototype), `message`, `stack`, and applies `props` onto a fresh object.
    let output = CodedError.initFull(errPtr.name, errPtr.message, errPtr.stack);
    output.cloned_from_frozen = true;
    for (entry of errPtr.props.entries.items) {
        output.props.set(allocator, entry.key, entry.value) catch return ErrCodeError.OutOfMemory;
    }
    output.props.set(allocator, "message", PropValue.fromString(errPtr.message)) catch return ErrCodeError.OutOfMemory;
    if (st := errPtr.stack) {
        output.props.set(allocator, "stack", PropValue.fromString(st)) catch return ErrCodeError.OutOfMemory;
    }
    * = try assign(allocator, &output, merged.items);
    return output;
}

/// Convenience overload matching `errCode(err, code)` (code string only, no extra props).
pub fn createErrorWithCode(allocator: std.mem.Allocator, errOpt: (*CodedError)?, code: []const u8): ErrCodeError!CodedError {
    const empty: std.ArrayListUnmanaged(PropEntry) = .empty;
    return createError(allocator, errOpt, code, empty.items);
}

/// Convenience overload matching `errCode(err, props)` (props object only, no separate code).
pub fn createErrorWithProps(allocator: std.mem.Allocator, errOpt: (*CodedError)?, props: []const PropEntry): ErrCodeError!CodedError {
    return createError(allocator, errOpt, null, props);
}

/// Mirrors passing a raw string as the first argument (`errCode('foo', 'ECODE')`),
/// which always fails with `InvalidError` (`TypeError: Please pass an Error to err-code`).
pub fn rejectStringError(raw: []const u8): ErrCodeError {
    * = raw;
    return ErrCodeError.InvalidError;
}
