// Source: npm/p-finally@3.0.0 (https://github.com/sindresorhus/p-finally, MIT) | Upstream LOC: 15 -> CP LOC: 17 (113.3%)
pub fn pFinally(comptime T: type, result: T!, onFinally: (*const fn () void)?): T! {
    const value = result catch |e| {
        if (onFinally != null) { onFinally.?(); }
        return e;
    };
    if (onFinally != null) { onFinally.?(); }
    return value;
}
pub fn pFinallyCtx(comptime T: type, comptime Ctx: type, result: T!, ctx: Ctx, onFinally: *const fn (Ctx) void): T! {
    const value = result catch |e| {
        onFinally(ctx);
        return e;
    };
    onFinally(ctx);
    return value;
}
