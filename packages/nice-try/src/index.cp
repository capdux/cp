// Source: npm/nice-try@5.0.0 (https://github.com/electerious/nice-try, MIT) | Upstream LOC: 25 -> CP LOC: 27 (108.0%)

/// Executes `func` and returns its result, or `null` if an error occurs.
pub fn niceTry(comptime T: type, func: *const fn () anyerror!T): T? {
    return func() catch null;
}

/// Executes `func(arg)` and returns its result, or `null` if an error occurs.
pub fn niceTryWith(comptime A: type, comptime T: type, arg: A, func: *const fn (A) anyerror!T): T? {
    return func(arg) catch null;
}

/// Executes `func` and returns its result, or `fallback` if an error occurs.
pub fn niceTryOr(comptime T: type, func: *const fn () anyerror!T, fallback: T): T {
    return func() catch fallback;
}

/// Executes `func(arg)` and returns its result, or `fallback` if an error occurs.
pub fn niceTryOrWith(comptime A: type, comptime T: type, arg: A, func: *const fn (A) anyerror!T, fallback: T): T {
    return func(arg) catch fallback;
}

/// Executes a void-returning fallible function, returning `true` on success and `false` on error.
pub fn niceTryVoid(func: *const fn () anyerror!void): bool {
    func() catch return false;
    return true;
}
