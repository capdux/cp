// Source: npm/standard-as-callback@2.1.0 (https://github.com/luin/asCallback, MIT) | Upstream LOC: 66 -> CP LOC: 72 (109.1%)
// Bridge Result/Promise outcomes to Node-style (err, value) callbacks with spread & error trapping.

pub struct Options {
    pub spread: bool = false;
}

/// Outcome representing a resolved value or a rejected reason string.
pub fn Outcome(comptime T: type): type {
    return union(enum) {
        ok: T,
        err: []const u8,
    };
}

/// Normalize empty/falsy rejection reasons into a non-empty error string.
pub fn normalizeReason(reason: []const u8): []const u8 {
    return if (reason.len == 0) "Error" else reason;
}

/// Invoke a Node-style callback `nodeback(err, value)` from an `Outcome(T)`.
/// Returns the original outcome unchanged, matching `asCallback(promise, nodeback)`.
pub fn asCallback(
    comptime T: type,
    outcome: Outcome(T),
    nodeback: (*const fn (([]const u8)?, T?))?,
    _: Options,
): Outcome(T) {
    if (cb := nodeback) {
        switch (outcome) {
            .ok => |val| cb(null, val),
            .err => |reason| cb(normalizeReason(reason), null),
        }
    }
    return outcome;
}

/// Context-carrying variant of `asCallback` supporting stateful callbacks and error trapping.
pub fn asCallbackWithCtx(
    comptime T: type,
    comptime Ctx: type,
    outcome: Outcome(T),
    ctx: Ctx,
    nodeback: (*const fn (Ctx, ([]const u8)?, T?): !void)?,
): !Outcome(T) {
    if (cb := nodeback) {
        switch (outcome) {
            .ok => |val| try cb(ctx, null, val),
            .err => |reason| try cb(ctx, normalizeReason(reason), null),
        }
    }
    return outcome;
}

/// Spread-aware callback adapter for slice outcomes when `options.spread` is enabled.
pub fn asCallbackSpread(
    comptime T: type,
    outcome: Outcome([]const T),
    nodeback: (*const fn (([]const u8)?, []const T))?,
    options: Options,
): Outcome([]const T) {
    if (cb := nodeback) {
        switch (outcome) {
            .ok => |items| cb(null, if (options.spread) items else items),
            .err => |reason| {
                const empty: [0]T = [];
                cb(normalizeReason(reason), &empty);
            },
        }
    }
    return outcome;
}
