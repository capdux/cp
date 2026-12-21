// Source: crates.io/nb@1.1.0 (https://github.com/rust-embedded/nb, MIT OR Apache-2.0) | Upstream LOC: 283 -> CP LOC: 273 (96.5%)
//
// Minimal and reusable non-blocking I/O layer.
//
// The ultimate goal of this package is code reuse. With this package you can
// write core I/O APIs that can then be adapted to operate in either blocking
// or non-blocking manner. Furthermore those APIs are not tied to a particular
// asynchronous model and can be adapted to work with futures or async/await.
//
// # Core idea
//
// The `NbError.wouldBlock()` error variant signals that the operation can't be
// completed right now and would need to block to complete. `WouldBlock` is a
// special error in the sense that it's not fatal; the operation can still be
// completed by retrying again later.
//
// `NbResult<T, E>` is based on the API of `std::io::Result`, which has a
// `WouldBlock` variant in its `ErrorKind`.
//
// We can map `WouldBlock` to different blocking and non-blocking models:
// - In blocking mode: `WouldBlock` means try again right now (busy wait)
// - In futures mode: `WouldBlock` means Pending / NotReady
// - In async/await mode: `WouldBlock` means yield (suspend the generator)
//
// # How to use this package
//
// Application specific errors can be put inside the `Other` variant in the
// `NbError<E>` struct. So in your API instead of returning `BlockingResult<T, MyError>`
// return `NbResult<T, MyError>`.
//
// You can use `Infallible` to signal that some API has no fatal errors but may block.
// Once your API uses `NbResult<T, E>` you can leverage `block` / `blockWith`
// (the CP equivalent of Rust's `nb::block!` macro) to adapt it for blocking
// operation, or handle scheduling yourself.
//
// # Examples
//
// - Hardware Abstraction Layer (HAL) peripherals such as `Serial.read() : NbResult<u8, Error>`,
//   `Serial.write(byte) : NbResult<void, Error>`, and `Timer.wait() : NbResult<void, Infallible>`.
// - Blocking mode: `blockWith(*serial, pollRead)` loops until the peripheral is ready
//   or returns a fatal `BlockingResult.errVal(e)`.
// - Bounded polling: `blockWithLimit(*serial, max_polls, pollRead)` caps busy-wait
//   iterations and returns `NbResult.wouldBlock()` if the budget is exhausted.

const std = @import("std");

/// Error type for operations that can never fail with a fatal error,
/// matching `core::convert::Infallible`.
pub struct Infallible {}

/// Discriminant tag for `NbError<E>`.
pub enum NbErrorKind {
    /// A different kind of error.
    Other,
    /// This operation requires blocking behavior to complete.
    WouldBlock,
}

/// A non-blocking error (`nb::Error<E>`).
///
/// The main use of this type is to add a `WouldBlock` variant to an
/// existing error type `E`.
pub struct NbError<E> {
    kind: NbErrorKind;
    other_val: E?;

    /// Constructs `NbError` with variant `Other(err_val)` (`From<E>`).
    pub static fn from(err_val: E): NbError<E> {
        return NbError<E> { kind: .Other, other_val: err_val };
    }

    /// Alias for `from` matching `Error::Other(e)`.
    pub static fn other(err_val: E): NbError<E> {
        return NbError<E>.from(err_val);
    }

    /// Constructs `NbError` with variant `WouldBlock`.
    pub static fn wouldBlock(): NbError<E> {
        return NbError<E> { kind: .WouldBlock, other_val: null };
    }

    /// Returns `true` if this error is `WouldBlock`.
    pub fn isWouldBlock(): bool {
        return _.kind == .WouldBlock;
    }

    /// Returns `true` if this error is `Other`.
    pub fn isOther(): bool {
        return _.kind == .Other;
    }

    /// Extracts the inner error if `Other`, or `null` if `WouldBlock`.
    pub fn intoOther(): E? {
        return if (_.kind == .Other) _.other_val else null;
    }

    /// Maps an `NbError<E>` to `NbError<T>` by applying `op` to a contained
    /// `Other` value, leaving a `WouldBlock` value untouched.
    pub fn map<T>(op: fn (E) T): NbError<T> {
        if (_.kind == .Other) {
            if (e := _.other_val) { return NbError<T>.from(op(e)); }
        }
        return NbError<T>.wouldBlock();
    }

    /// Maps an `NbError<E>` to `NbError<T>` with an explicit context value.
    pub fn mapWith<T>(ctx: anytype, op: anytype): NbError<T> {
        if (_.kind == .Other) {
            if (e := _.other_val) { return NbError<T>.from(op(ctx, e)); }
        }
        return NbError<T>.wouldBlock();
    }

    /// Structural equality between two `NbError<E>` values (`PartialEq` / `Eq`).
    pub fn eql(rhs: NbError<E>): bool {
        if (_.kind != rhs.kind) { return false; }
        if (_.kind == .WouldBlock) { return true; }
        return std.meta.eql(_.other_val, rhs.other_val);
    }

    /// Formats the error into a newly allocated debug string (`fmt::Debug` / `defmt::Format`).
    pub fn debugString(alloc: std.mem.Allocator): []u8! {
        if (_.kind == .WouldBlock) { return try unsafe { alloc.dupe(u8, "WouldBlock") }; }
        if (e := _.other_val) { return try std.fmt.allocPrint(alloc, "{any}", .{e}); }
        return try unsafe { alloc.dupe(u8, "Other") };
    }
}

/// A standard blocking result (`Result<T, E>`), returned by `block` / `blockWith`.
pub struct BlockingResult<T, E> {
    is_ok: bool;
    ok_val: T?;
    err_val: E?;

    /// Creates an `Ok` blocking result.
    pub static fn ok(val: T): BlockingResult<T, E> {
        return BlockingResult<T, E> { is_ok: true, ok_val: val, err_val: null };
    }

    /// Creates an `Err` blocking result.
    pub static fn errVal(e: E): BlockingResult<T, E> {
        return BlockingResult<T, E> { is_ok: false, ok_val: null, err_val: e };
    }

    /// Returns `true` if `Ok`.
    pub fn isOk(): bool { return _.is_ok; }

    /// Returns `true` if `Err`.
    pub fn isErr(): bool { return !_.is_ok; }

    /// Returns the `Ok` value or `null`.
    pub fn okValue(): T? { return if (_.is_ok) _.ok_val else null; }

    /// Returns the `Err` value or `null`.
    pub fn errValue(): E? { return if (!_.is_ok) _.err_val else null; }

    /// Returns the contained `Ok` value or `fallback`.
    pub fn unwrapOr(fallback: T): T {
        if (_.is_ok) { if (v := _.ok_val) { return v; } }
        return fallback;
    }
}

/// A non-blocking result (`nb::Result<T, E>` = `Result<T, nb::Error<E>>`).
pub struct NbResult<T, E> {
    is_ok: bool;
    ok_val: T?;
    err_val: NbError<E>?;

    /// Creates an `Ok` non-blocking result.
    pub static fn ok(val: T): NbResult<T, E> {
        return NbResult<T, E> { is_ok: true, ok_val: val, err_val: null };
    }

    /// Creates an `Err` non-blocking result from an `NbError<E>`.
    pub static fn errVal(e: NbError<E>): NbResult<T, E> {
        return NbResult<T, E> { is_ok: false, ok_val: null, err_val: e };
    }

    /// Creates an `Err(NbError.WouldBlock)` result.
    pub static fn wouldBlock(): NbResult<T, E> {
        return NbResult<T, E>.errVal(NbError<E>.wouldBlock());
    }

    /// Creates an `Err(NbError.Other(e))` result.
    pub static fn other(e: E): NbResult<T, E> {
        return NbResult<T, E>.errVal(NbError<E>.from(e));
    }

    /// Returns `true` if this result is `Ok`.
    pub fn isOk(): bool { return _.is_ok; }

    /// Returns `true` if this result is `Err`.
    pub fn isErr(): bool { return !_.is_ok; }

    /// Returns `true` if this result is `Err(NbError.WouldBlock)`.
    pub fn isWouldBlock(): bool {
        if (_.is_ok) { return false; }
        if (e := _.err_val) { return e.isWouldBlock(); }
        return false;
    }

    /// Returns the `Ok` value if present.
    pub fn okValue(): T? { return if (_.is_ok) _.ok_val else null; }

    /// Returns the `NbError<E>` value if `Err`.
    pub fn errValue(): NbError<E>? { return if (!_.is_ok) _.err_val else null; }

    /// Maps the `Ok` value using `op`, leaving `Err` unchanged.
    pub fn map<U>(op: fn (T) U): NbResult<U, E> {
        if (_.is_ok) { if (v := _.ok_val) { return NbResult<U, E>.ok(op(v)); } }
        if (e := _.err_val) { return NbResult<U, E>.errVal(e); }
        return NbResult<U, E>.wouldBlock();
    }

    /// Maps the `Other` error value using `op`, leaving `Ok` and `WouldBlock` unchanged.
    pub fn mapErr<F>(op: fn (E) F): NbResult<T, F> {
        if (_.is_ok) { if (v := _.ok_val) { return NbResult<T, F>.ok(v); } }
        if (e := _.err_val) { return NbResult<T, F>.errVal(e.map<F>(op)); }
        return NbResult<T, F>.wouldBlock();
    }

    /// Returns the `Ok` value or `fallback`.
    pub fn unwrapOr(fallback: T): T {
        if (_.is_ok) { if (v := _.ok_val) { return v; } }
        return fallback;
    }
}

/// Turns a non-blocking operation into a blocking operation (CP equivalent of `nb::block!`).
///
/// Continuously calls `op()` until it no longer returns `NbError.WouldBlock`.
/// Returns `BlockingResult.ok(x)` on `Ok(x)` or `BlockingResult.errVal(e)` on `Err(Other(e))`.
pub fn block<T, E>(op: fn () NbResult<T, E>): BlockingResult<T, E> {
    while (true) {
        const res = op();
        if (res.isOk()) { return BlockingResult<T, E>.ok(res.ok_val.?); }
        if (err_obj := res.err_val) {
            if (!err_obj.isWouldBlock()) {
                return BlockingResult<T, E>.errVal(err_obj.other_val.?);
            }
        }
    }
}

/// Stateful variant of `block` (`nb::block!`) passing a mutable context `ctx` on each poll.
pub fn blockWith<T, E>(ctx: anytype, op: anytype): BlockingResult<T, E> {
    while (true) {
        const res = op(ctx);
        if (res.isOk()) { return BlockingResult<T, E>.ok(res.ok_val.?); }
        if (err_obj := res.err_val) {
            if (!err_obj.isWouldBlock()) {
                return BlockingResult<T, E>.errVal(err_obj.other_val.?);
            }
        }
    }
}

/// Bounded variant of `blockWith` retrying at most `max_polls` times,
/// returning `NbResult.wouldBlock()` if the limit is exhausted.
pub fn blockWithLimit<T, E>(
    ctx: anytype,
    max_polls: usize,
    op: anytype,
): NbResult<T, E> {
    let polls: usize = 0;
    while (polls < max_polls) {
        const res = op(ctx);
        if (!res.isWouldBlock()) { return res; }
        polls += 1;
    }
    return NbResult<T, E>.wouldBlock();
}
