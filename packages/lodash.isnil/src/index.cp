// Source: npm/lodash.isnil@4.0.0 (https://github.com/lodash/lodash, MIT) | Upstream LOC: 33 -> CP LOC: 35 (106.1%)
// Checks whether an optional or dynamic JS-style value is null or undefined.

pub enum NilKind {
    Null,
    Undefined,
    Value,
}

/// Tagged value distinguishing `null`, `undefined`, and present values.
pub fn Nullable(comptime T: type): type {
    return union(enum) {
        null_val: void,
        undefined_val: void,
        value: T,
    };
}

/// Return true if an optional value `T?` is `null`.
pub fn isNil(comptime T: type, value: T?): bool {
    return value == null;
}

/// Return true if a `Nullable(T)` is either `null` or `undefined`.
pub fn isNilTagged(comptime T: type, value: Nullable(T)): bool {
    return switch (value) {
        .null_val, .undefined_val => true,
        .value => false,
    };
}

/// Return true if `kind` represents `null` or `undefined`.
pub fn isNilKind(kind: NilKind): bool {
    return kind == NilKind.Null || kind == NilKind.Undefined;
}
