// Source: crates.io/unreachable@1.0.0 (https://github.com/reem/rust-unreachable.git, MIT / Apache-2.0) | Upstream LOC: 77 -> CP LOC: 77 (100.0%)

//! # unreachable
//!
//! An unreachable code optimization hint and unchecked unwrapping utilities
//! for optional values (`T?`) and tagged `Result<T, E>` values.

/// Hint to the optimizer that any code path which calls this function is
/// statically unreachable and can be removed.
///
/// Calling this function in reachable code invokes undefined behavior in
/// ReleaseFast/ReleaseSmall builds and triggers a safety trap in Debug/ReleaseSafe.
pub fn unreachableHint(): noreturn {
    unreachable;
}

/// Alias matching upstream `unreachable::unreachable` (use `unreachableHint` when
/// avoiding the `unreachable` keyword).
pub fn unreachableUnchecked(): noreturn {
    unreachable;
}

/// Tagged Result union mirroring Rust's `core::result::Result<T, E>` for
/// unchecked unwrapping extensions.
pub union(enum) Result<T, E> {
    ok: T,
    err: E,
}

/// Extension namespace for `T?` (`Option<T>`) providing unchecked unwrapping.
pub struct UncheckedOptionExt<T> {
    pub value: T?,

    pub static fn from(val: T?): UncheckedOptionExt<T> {
        return UncheckedOptionExt<T>{ value: val };
    }

    /// Get the value out of this optional without checking for `null`.
    pub fn uncheckedUnwrap(): T {
        if (v := _.value) {
            return v;
        }
        unreachableHint();
    }

    /// Assert that this optional is `null` to the optimizer.
    pub fn uncheckedUnwrapNone() {
        if (_.value != null) {
            unreachableHint();
        }
    }
}

/// Extension namespace for `Result<T, E>` providing unchecked unwrapping.
pub struct UncheckedResultExt<T, E> {
    pub value: Result<T, E>,

    pub static fn from(val: Result<T, E>): UncheckedResultExt<T, E> {
        return UncheckedResultExt<T, E>{ value: val };
    }

    /// Get the `ok` value out of this Result without checking for `err`.
    pub fn uncheckedUnwrapOk(): T {
        switch (_.value) {
            .ok => |v| return v,
            .err => unreachableHint(),
        }
    }

    /// Get the `err` value out of this Result without checking for `ok`.
    pub fn uncheckedUnwrapErr(): E {
        switch (_.value) {
            .ok => unreachableHint(),
            .err => |e| return e,
        }
    }
}
