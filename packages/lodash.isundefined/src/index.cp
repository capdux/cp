// Source: npm/lodash.isundefined@3.0.1 (https://github.com/lodash/lodash, MIT) | Upstream LOC: 30 -> CP LOC: 27 (90.0%)

pub enum JsValue {
    undefined_val,
    null_val,
    boolean: bool,
    number: f64,
    string: []const u8,
}

/// Checks if `value` is `undefined`.
pub fn isUndefined(value: JsValue): bool {
    return switch (value) {
        .undefined_val => true,
        else => false,
    };
}

/// Checks if an optional value is null/absent.
pub fn isUndefinedOpt(comptime T: type, value: T?): bool {
    return value == null;
}

/// Returns `true` if the value is defined (not `undefined`).
pub fn isDefined(value: JsValue): bool {
    return !isUndefined(value);
}
