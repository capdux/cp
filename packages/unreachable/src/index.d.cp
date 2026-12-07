// Type definitions for CP

export fn unreachableHint(): noreturn;
export fn unreachableUnchecked(): noreturn;
export union Result {
    ok: T,
    err: E,
}

export class UncheckedOptionExt {
    value: T?,
    fn from(val: T?): UncheckedOptionExt<T>;
    fn uncheckedUnwrap(): T;
    fn uncheckedUnwrapNone();
}

export class UncheckedResultExt {
    value: Result<T, E>,
    fn from(val: Result<T, E>): UncheckedResultExt<T, E>;
    fn uncheckedUnwrapOk(): T;
    fn uncheckedUnwrapErr(): E;
}

