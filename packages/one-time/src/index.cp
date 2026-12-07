// Source: npm/one-time@1.0.0 (https://github.com/3rd-Eden/one-time, MIT) | Upstream LOC: 85 -> CP LOC: 210 (247.1%)
// Pure CP 1:1 port of one-time (index.js + async.js): run the supplied function exactly once.

const std = @import("std");

/// Extract a readable display name for a function (mirrors `fn.name` dependency).
/// Returns `"anonymous"` when the supplied name is empty.
pub fn extractFnName(raw_name: []const u8): []const u8 {
    const trimmed = std.mem.trim(u8, raw_name, " \t\r\n");
    if (trimmed.len == 0) {
        return "anonymous";
    }
    return trimmed;
}

/// Wrap a single-argument callback to prevent double execution.
///
/// After the first invocation, the cached return value is returned on all
/// subsequent calls and the underlying function pointer is cleared to `null`.
/// Preserves `display_name` for debugging parity with upstream `onetime.displayName`.
pub struct OneTime<Arg, Ret> {
    called: bool,
    value: Ret?,
    callback: (*const fn (Arg): Ret)?,
    display_name: []const u8,

    /// Construct a new one-time wrapper around `callback`.
    pub static fn init(callback: *const fn (Arg): Ret, raw_name: []const u8): OneTime<Arg, Ret> {
        return OneTime<Arg, Ret>{
            called: false,
            value: null,
            callback: callback,
            display_name: extractFnName(raw_name),
        };
    }

    /// Invoke the wrapped callback if not yet called; otherwise return the cached result.
    pub fn call(*_, arg: Arg): Ret {
        if (_.called) {
            return _.value.?;
        }
        _.called = true;
        const cb = _.callback.?;
        const res = cb(arg);
        _.value = res;
        _.callback = null;
        return res;
    }

    /// Returns `true` if the wrapped callback has already been executed.
    pub fn isCalled(): bool {
        return _.called;
    }

    /// Returns the debugging display name of the wrapped function.
    pub fn displayName(): []const u8 {
        return _.display_name;
    }
}

/// Wrap a zero-argument callback to prevent double execution.
pub struct OneTimeVoid<Ret> {
    called: bool,
    value: Ret?,
    callback: (*const fn (): Ret)?,
    display_name: []const u8,

    /// Construct a new zero-argument one-time wrapper.
    pub static fn init(callback: *const fn (): Ret, raw_name: []const u8): OneTimeVoid<Ret> {
        return OneTimeVoid<Ret>{
            called: false,
            value: null,
            callback: callback,
            display_name: extractFnName(raw_name),
        };
    }

    /// Invoke the wrapped callback once and return the cached value thereafter.
    pub fn call(*_): Ret {
        if (_.called) {
            return _.value.?;
        }
        _.called = true;
        const cb = _.callback.?;
        const res = cb();
        _.value = res;
        _.callback = null;
        return res;
    }

    /// Returns `true` if the wrapped callback has already been executed.
    pub fn isCalled(): bool {
        return _.called;
    }

    /// Returns the debugging display name of the wrapped function.
    pub fn displayName(): []const u8 {
        return _.display_name;
    }
}

/// Wrap a stateful callback (receiving `*Ctx` and `Arg`) to prevent double execution.
/// Releases both the callback pointer and context pointer after the first invocation.
pub struct OneTimeCtx<Ctx, Arg, Ret> {
    called: bool,
    value: Ret?,
    ctx: (*Ctx)?,
    callback: (*const fn (*Ctx, Arg): Ret)?,
    display_name: []const u8,

    /// Construct a new stateful one-time wrapper.
    pub static fn init(ctx: *Ctx, callback: *const fn (*Ctx, Arg): Ret, raw_name: []const u8): OneTimeCtx<Ctx, Arg, Ret> {
        return OneTimeCtx<Ctx, Arg, Ret>{
            called: false,
            value: null,
            ctx: ctx,
            callback: callback,
            display_name: extractFnName(raw_name),
        };
    }

    /// Invoke the wrapped callback once with its context, caching the result.
    pub fn call(*_, arg: Arg): Ret {
        if (_.called) {
            return _.value.?;
        }
        _.called = true;
        const cb = _.callback.?;
        const c = _.ctx.?;
        const res = cb(c, arg);
        _.value = res;
        _.callback = null;
        _.ctx = null;
        return res;
    }

    /// Returns `true` if the wrapped callback has already been executed.
    pub fn isCalled(): bool {
        return _.called;
    }

    /// Returns the debugging display name of the wrapped function.
    pub fn displayName(): []const u8 {
        return _.display_name;
    }
}

/// Wrap an async/fallible callback to prevent double execution (1:1 port of `one-time/async.js`).
///
/// Executes the supplied fallible function at most once, caches the resolved value,
/// clears the function reference, and returns the cached value on subsequent invocations.
pub struct OneTimeAsync<Arg, Ret> {
    called: bool,
    value: Ret?,
    callback: (*const fn (Arg): anyerror!Ret)?,
    display_name: []const u8,

    /// Construct a new async/fallible one-time wrapper.
    pub static fn init(callback: *const fn (Arg): anyerror!Ret, raw_name: []const u8): OneTimeAsync<Arg, Ret> {
        return OneTimeAsync<Arg, Ret>{
            called: false,
            value: null,
            callback: callback,
            display_name: extractFnName(raw_name),
        };
    }

    /// Invoke the wrapped async/fallible callback once and return the cached value thereafter.
    pub fn call(*_, arg: Arg): !Ret {
        if (_.called) {
            return _.value.?;
        }
        _.called = true;
        const cb = _.callback.?;
        const res = try cb(arg);
        _.value = res;
        _.callback = null;
        return res;
    }

    /// Returns `true` if the wrapped callback has already been executed.
    pub fn isCalled(): bool {
        return _.called;
    }

    /// Returns the debugging display name of the wrapped function.
    pub fn displayName(): []const u8 {
        return _.display_name;
    }
}

/// Factory function matching `require('one-time')(fn)`.
pub fn one(comptime Arg: type, comptime Ret: type, callback: *const fn (Arg): Ret, raw_name: []const u8): OneTime<Arg, Ret> {
    return OneTime<Arg, Ret>.init(callback, raw_name);
}

/// Factory function for zero-argument callbacks.
pub fn oneVoid(comptime Ret: type, callback: *const fn (): Ret, raw_name: []const u8): OneTimeVoid<Ret> {
    return OneTimeVoid<Ret>.init(callback, raw_name);
}

/// Factory function for stateful callbacks with a context pointer.
pub fn oneCtx(comptime Ctx: type, comptime Arg: type, comptime Ret: type, ctx: *Ctx, callback: *const fn (*Ctx, Arg): Ret, raw_name: []const u8): OneTimeCtx<Ctx, Arg, Ret> {
    return OneTimeCtx<Ctx, Arg, Ret>.init(ctx, callback, raw_name);
}

/// Factory function matching `require('one-time/async')(fn)`.
pub fn oneAsync(comptime Arg: type, comptime Ret: type, callback: *const fn (Arg): anyerror!Ret, raw_name: []const u8): OneTimeAsync<Arg, Ret> {
    return OneTimeAsync<Arg, Ret>.init(callback, raw_name);
}
