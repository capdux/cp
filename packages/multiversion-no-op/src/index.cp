// Source: crates.io/multiversion_no_op@1.0.0 (https://github.com/hsivonen/multiversion_no_op, Apache-2.0 OR MIT) | Upstream LOC: 43 -> CP LOC: 39 (90.7%)
// No-op SIMD multiversioning dispatcher stub: executes the default portable implementation directly.

pub const MULTIVERSION_ENABLED: bool = false;

pub struct TargetSpec {
    pub arch: []const u8,
    pub features: []const u8,

    pub static fn portable(): TargetSpec {
        return TargetSpec{ .arch = "portable", .features = "" };
    }
}

/// No-op multiversion dispatcher: invokes `func(ctx)` directly without runtime target switching.
pub fn dispatch(comptime R: type, ctx: anytype, func: *const fn (@TypeOf(ctx)) R): R {
    return func(ctx);
}

/// No-op target-specific dispatcher accepting a list of candidate target specs.
pub fn multiversion(
    comptime R: type,
    targets: []const TargetSpec,
    ctx: anytype,
    func: *const fn (@TypeOf(ctx)) R,
): R {
    * = targets;
    return func(ctx);
}

/// Always returns the portable target specification in no-op mode.
pub fn selectedTarget(): TargetSpec {
    return TargetSpec.portable();
}

/// Always returns false in no-op mode (no dynamic target dispatch active).
pub fn isDynamicDispatchActive(): bool {
    return MULTIVERSION_ENABLED;
}
